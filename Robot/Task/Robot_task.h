/**
 * @file Robot_task.h
 * @brief 裸机协作式周期调度器：按真实微秒时基触发任务、传入实测 dt 并统计超期。
 */
#ifndef ROBOT_TASK_H
#define ROBOT_TASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ROBOT_SCHED_MAX_TASKS 12U

typedef void (*RobotTaskFn_t)(uint32_t now_us, float dt_s);
typedef uint32_t (*RobotNowUsFn_t)(void);

typedef struct {
    const char *name;
    RobotTaskFn_t fn;
    uint32_t period_us;     /* 0 表示每拍主循环立即轮询 */
    uint32_t last_run_us;
    uint32_t last_exec_us;
    uint32_t max_exec_us;
    uint32_t run_count;
    uint32_t overrun_count;
    bool started;
    bool enabled;
} RobotSchedTask_t;

typedef struct {
    RobotSchedTask_t tasks[ROBOT_SCHED_MAX_TASKS];
    uint8_t task_count;
    uint32_t loop_count;
    RobotNowUsFn_t now_us_fn;
} RobotScheduler_t;

static inline void RobotSched_Init(
    RobotScheduler_t *sched, RobotNowUsFn_t now_us_fn)
{
    if (sched == NULL) {
        return;
    }
    memset(sched, 0, sizeof(*sched));
    sched->now_us_fn = now_us_fn;
}

static inline bool RobotSched_Add(RobotScheduler_t *sched, const char *name,
    RobotTaskFn_t fn, uint32_t period_us)
{
    if ((sched == NULL) || (fn == NULL) ||
        (sched->task_count >= ROBOT_SCHED_MAX_TASKS)) {
        return false;
    }
    RobotSchedTask_t *t = &sched->tasks[sched->task_count++];
    memset(t, 0, sizeof(*t));
    t->name = name;
    t->fn = fn;
    t->period_us = period_us;
    t->enabled = true;
    return true;
}

/* 推进一轮协作式调度：到期任务按注册顺序执行，超期时重同步时间基准避免连拍追赶。 */
static inline void RobotSched_Step(RobotScheduler_t *sched)
{
    if ((sched == NULL) || (sched->now_us_fn == NULL)) {
        return;
    }

    sched->loop_count++;
    for (uint8_t i = 0U; i < sched->task_count; ++i) {
        RobotSchedTask_t *t = &sched->tasks[i];
        if (!t->enabled || (t->fn == NULL)) {
            continue;
        }

        uint32_t now_us = sched->now_us_fn();
        uint32_t elapsed_us = 0U;
        if (!t->started) {
            t->started = true;
            t->last_run_us = now_us;
            elapsed_us = t->period_us;
        } else {
            elapsed_us = now_us - t->last_run_us;
            if ((t->period_us != 0U) && (elapsed_us < t->period_us)) {
                continue;
            }
            if ((t->period_us != 0U) && (elapsed_us >= (t->period_us * 2U))) {
                t->overrun_count++;
                t->last_run_us = now_us;
            } else if (t->period_us != 0U) {
                t->last_run_us += t->period_us;
            } else {
                t->last_run_us = now_us;
            }
        }

        float dt_s = (float) elapsed_us * 1.0e-6f;
        uint32_t start_us = sched->now_us_fn();
        t->fn(start_us, dt_s);
        uint32_t exec_us = sched->now_us_fn() - start_us;

        t->last_exec_us = exec_us;
        if (exec_us > t->max_exec_us) {
            t->max_exec_us = exec_us;
        }
        t->run_count++;
    }
}

#endif
