/**
 * @file bench_task.h
 * @brief 单外设隔离台架自检任务（仅在 ROBOT_PROFILE_BENCH 下编入固件）。
 */
#ifndef ROBOT_BENCH_TASK_H
#define ROBOT_BENCH_TASK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t run_count;
    uint32_t error_count;
    int32_t value_a;
    int32_t value_b;
    float metric_a;
    float metric_b;
    bool init_ok;
} BenchProbe_t;

extern volatile BenchProbe_t g_bench_probe;

bool Bench_Init(void);
void Bench_Task(uint32_t now_us, float dt_s);

#endif
