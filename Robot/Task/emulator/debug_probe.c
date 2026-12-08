/**
 * @file debug_probe.c
 * @brief 汇总整机快照到 g_robot_debug 并按需发送 VOFA+ JustFloat DMA 遥测。
 */
#include "debug_probe.h"

#include <string.h>

#include "Robot.h"
#include "Robot_def.h"
#include "topic_bus.h"

#if ROBOT_VOFA_ACTIVE
#include "vofa.h"
static Vofa_Device_t g_vofa;
#endif

volatile RobotDebugProbe_t g_robot_debug;

static TopicSubscriber_t *g_status_sub;
static TopicSubscriber_t *g_chassis_sub;
static bool g_initialized;

bool DebugProbe_Init(void)
{
    memset((void *) &g_robot_debug, 0, sizeof(g_robot_debug));
    g_status_sub = TopicBus_RegisterSubscriber(
        TOPIC_ROBOT_STATUS, sizeof(RobotStatus_t));
    g_chassis_sub = TopicBus_RegisterSubscriber(
        TOPIC_CHASSIS_FEEDBACK, sizeof(ChassisFeedback_t));

#if ROBOT_VOFA_ACTIVE
    (void) Vofa_Init(&g_vofa, ROBOT_VOFA_UART_ID);
#endif

    g_initialized = (g_status_sub != NULL) && (g_chassis_sub != NULL);
    return g_initialized;
}

void DebugProbe_Task(uint32_t now_us, float dt_s)
{
    (void) dt_s;
    if (!g_initialized) {
        return;
    }

    RobotStatus_t st = {0};
    ChassisFeedback_t fb = {0};
    (void) TopicBus_PeekLatest(g_status_sub, &st);
    (void) TopicBus_PeekLatest(g_chassis_sub, &fb);

    g_robot_debug.status.state = st.state;
    g_robot_debug.status.fault_level = st.fault_level;
    g_robot_debug.status.faults = st.faults;
    g_robot_debug.status.uptime_ms = now_us / 1000U;
    g_robot_debug.status.mode_index = st.mode_index;
    g_robot_debug.status.chassis_allowed = st.chassis_output_allowed;

    g_robot_debug.chassis.left_target = fb.left_target_counts_s;
    g_robot_debug.chassis.left_measured = fb.left_measured_counts_s;
    g_robot_debug.chassis.right_target = fb.right_target_counts_s;
    g_robot_debug.chassis.right_measured = fb.right_measured_counts_s;
    g_robot_debug.chassis.left_output = fb.left_output;
    g_robot_debug.chassis.right_output = fb.right_output;
    g_robot_debug.chassis.left_total = fb.left_total_counts;
    g_robot_debug.chassis.right_total = fb.right_total_counts;
    g_robot_debug.chassis.enabled = fb.enabled;
    g_robot_debug.chassis.open_loop = fb.open_loop;

    const RobotScheduler_t *sched = RobotGetScheduler();
    if (sched != NULL) {
        uint32_t max_us = 0U;
        uint32_t overruns = 0U;
        for (uint8_t i = 0U; i < sched->task_count; ++i) {
            if (sched->tasks[i].max_exec_us > max_us) {
                max_us = sched->tasks[i].max_exec_us;
            }
            overruns += sched->tasks[i].overrun_count;
        }
        g_robot_debug.scheduler.loop_count = sched->loop_count;
        g_robot_debug.scheduler.max_task_exec_us = max_us;
        g_robot_debug.scheduler.total_overruns = overruns;
        g_robot_debug.scheduler.task_count = sched->task_count;
    }

#if ROBOT_VOFA_ACTIVE
    float ch[6] = {
        fb.left_target_counts_s,
        fb.left_measured_counts_s,
        fb.right_target_counts_s,
        fb.right_measured_counts_s,
        fb.left_output,
        fb.right_output,
    };
    (void) Vofa_SendJustFloat(&g_vofa, ch, 6U, true);
#endif
}
