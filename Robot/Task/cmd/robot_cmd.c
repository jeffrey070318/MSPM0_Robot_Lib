/**
 * @file robot_cmd.c
 * @brief 整机状态机、按键交互与底盘指令仲裁实现。
 */
#include "robot_cmd.h"

#include <stddef.h>
#include <string.h>

#include "Robot_def.h"
#include "topic_bus.h"

#ifndef BSP_HOST_TEST
#include "bsp_board.h"
#include "key.h"
#endif

static TopicPublisher_t *g_status_pub;
static TopicPublisher_t *g_chassis_cmd_pub;

static RobotStatus_t g_status;
static ChassisCommand_t g_user_chassis_cmd;
static uint32_t g_warning_faults;
static uint32_t g_module_faults;
static uint32_t g_robot_faults;
static bool g_requested_active;
static bool g_initialized;

#ifndef BSP_HOST_TEST
static Key_Device_t g_key_enable;
static Key_Device_t g_key_mode;
static Key_Device_t g_key_reset;
#endif

static void CmdRecomputeFaultLevel(void)
{
    g_status.faults = g_warning_faults | g_module_faults | g_robot_faults;
    if (g_robot_faults != 0U) {
        g_status.fault_level = ROBOT_FAULT_LEVEL_ROBOT_STOP;
    } else if (g_module_faults != 0U) {
        g_status.fault_level = ROBOT_FAULT_LEVEL_MODULE_STOP;
    } else if (g_warning_faults != 0U) {
        g_status.fault_level = ROBOT_FAULT_LEVEL_WARNING;
    } else {
        g_status.fault_level = ROBOT_FAULT_LEVEL_NONE;
    }
}

bool RobotCmd_Init(bool system_init_ok)
{
    memset(&g_status, 0, sizeof(g_status));
    memset(&g_user_chassis_cmd, 0, sizeof(g_user_chassis_cmd));
    g_warning_faults = 0U;
    g_module_faults = 0U;
    g_robot_faults = 0U;
    g_requested_active = false;

    g_status_pub =
        TopicBus_RegisterPublisher(TOPIC_ROBOT_STATUS, sizeof(RobotStatus_t));
    g_chassis_cmd_pub = TopicBus_RegisterPublisher(
        TOPIC_CHASSIS_COMMAND, sizeof(ChassisCommand_t));
    if ((g_status_pub == NULL) || (g_chassis_cmd_pub == NULL)) {
        g_initialized = false;
        return false;
    }

#ifndef BSP_HOST_TEST
    /* 按键初始化失败不阻塞整机，但记录为初始化告警便于排查。 */
    bool k1 = Key_Init(&g_key_enable, BSP_Board_PinKey1(), BSP_PIN_LOW, 20U, 800U);
    bool k2 = Key_Init(&g_key_mode, BSP_Board_PinKey2(), BSP_PIN_LOW, 20U, 800U);
    bool k3 = Key_Init(&g_key_reset, BSP_Board_PinKey3(), BSP_PIN_LOW, 20U, 800U);
    if (!k1 || !k2 || !k3) {
        g_warning_faults |= ROBOT_FAULT_INIT;
    }
#endif

    g_status.init_ok = system_init_ok;
    g_status.state = system_init_ok ? ROBOT_STATE_SAFE : ROBOT_STATE_FAULT;
    if (!system_init_ok) {
        g_robot_faults |= ROBOT_FAULT_INIT;
    }
    CmdRecomputeFaultLevel();

    g_initialized = true;
    (void) TopicBus_Publish(g_status_pub, &g_status);
    return true;
}

void RobotCmd_ReportFault(uint32_t fault_mask, RobotFaultLevel_e level)
{
    if (fault_mask == 0U) {
        return;
    }
    if (level == ROBOT_FAULT_LEVEL_ROBOT_STOP) {
        g_robot_faults |= fault_mask;
    } else if (level == ROBOT_FAULT_LEVEL_MODULE_STOP) {
        g_module_faults |= fault_mask;
    } else if (level == ROBOT_FAULT_LEVEL_WARNING) {
        g_warning_faults |= fault_mask;
    }
    CmdRecomputeFaultLevel();
}

void RobotCmd_ClearFault(uint32_t fault_mask)
{
    g_warning_faults &= ~fault_mask;
    g_module_faults &= ~fault_mask;
    g_robot_faults &= ~fault_mask;
    CmdRecomputeFaultLevel();
}

void RobotCmd_SetChassisCommand(const ChassisCommand_t *cmd)
{
    if (cmd != NULL) {
        g_user_chassis_cmd = *cmd;
    }
}

void RobotCmd_RequestActive(bool active)
{
    g_requested_active = active;
}

RobotStatus_t RobotCmd_GetStatus(void)
{
    return g_status;
}

void RobotCmd_Task(uint32_t now_us, float dt_s)
{
    if (!g_initialized) {
        return;
    }

    uint32_t now_ms = now_us / 1000U;
    uint16_t dt_ms = (dt_s > 0.0f) ? (uint16_t) (dt_s * 1000.0f + 0.5f) : 10U;
    if (dt_ms == 0U) {
        dt_ms = 1U;
    }

#ifndef BSP_HOST_TEST
    /* KEY1 短按切换运行/待机；KEY2 切换赛题模式索引；KEY3 清除可恢复故障。 */
    if (Key_Update(&g_key_enable, dt_ms) == KEY_EVENT_SHORT_PRESS) {
        g_requested_active = !g_requested_active;
    }
    if (Key_Update(&g_key_mode, dt_ms) == KEY_EVENT_SHORT_PRESS) {
        if (g_status.state != ROBOT_STATE_ACTIVE) {
            g_status.mode_index = (uint8_t) ((g_status.mode_index + 1U) % 4U);
        }
    }
    if (Key_Update(&g_key_reset, dt_ms) == KEY_EVENT_SHORT_PRESS) {
        if (g_status.init_ok) {
            g_robot_faults &= ~ROBOT_FAULT_INIT;
            RobotCmd_ClearFault(~ROBOT_FAULT_INIT);
            g_requested_active = false;
        }
    }
#else
    (void) dt_ms;
#endif

    CmdRecomputeFaultLevel();

    if (!g_status.init_ok ||
        (g_status.fault_level == ROBOT_FAULT_LEVEL_ROBOT_STOP)) {
        g_status.state = ROBOT_STATE_FAULT;
        g_requested_active = false;
    } else if (g_status.state == ROBOT_STATE_FAULT) {
        g_status.state = ROBOT_STATE_SAFE;
    } else if (g_status.state == ROBOT_STATE_BOOT) {
        g_status.state = ROBOT_STATE_READY;
    } else if (g_requested_active) {
        g_status.state = ROBOT_STATE_ACTIVE;
    } else {
        g_status.state = ROBOT_STATE_SAFE;
    }

    bool active = (g_status.state == ROBOT_STATE_ACTIVE);
    g_status.chassis_output_allowed =
        active && ((g_module_faults & ROBOT_FAULT_CHASSIS) == 0U);
    g_status.actuator_output_allowed = active;
    g_status.timestamp_ms = now_ms;
    g_status.sequence++;
    (void) TopicBus_Publish(g_status_pub, &g_status);

    ChassisCommand_t cmd = g_user_chassis_cmd;
    cmd.timestamp_ms = now_ms;
#if ROBOT_CHASSIS_OPEN_LOOP_ACTIVE
    cmd.open_loop = true;
#endif
    if (!g_status.chassis_output_allowed) {
        cmd.enabled = false;
        cmd.vx_mps = 0.0f;
        cmd.wz_radps = 0.0f;
        cmd.open_loop_left = 0.0f;
        cmd.open_loop_right = 0.0f;
    }
    (void) TopicBus_Publish(g_chassis_cmd_pub, &cmd);
}
