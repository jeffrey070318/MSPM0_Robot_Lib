/**
 * @file debug_probe.h
 * @brief 集中分层调试观察树（供 SWD Live Watch / EmberProbe 与 VOFA 遥测共用）。
 */
#ifndef ROBOT_DEBUG_PROBE_H
#define ROBOT_DEBUG_PROBE_H

#include <stdbool.h>
#include <stdint.h>

#include "robot_cmd.h"

typedef struct {
    struct {
        RobotSystemState_e state;
        RobotFaultLevel_e fault_level;
        uint32_t faults;
        uint32_t uptime_ms;
        uint8_t mode_index;
        bool chassis_allowed;
    } status;

    struct {
        float left_target;
        float left_measured;
        float right_target;
        float right_measured;
        float left_output;
        float right_output;
        int32_t left_total;
        int32_t right_total;
        bool enabled;
        bool open_loop;
    } chassis;

    struct {
        uint32_t loop_count;
        uint32_t max_task_exec_us;
        uint32_t total_overruns;
        uint8_t task_count;
    } scheduler;
} RobotDebugProbe_t;

extern volatile RobotDebugProbe_t g_robot_debug;

bool DebugProbe_Init(void);
void DebugProbe_Task(uint32_t now_us, float dt_s);

#endif
