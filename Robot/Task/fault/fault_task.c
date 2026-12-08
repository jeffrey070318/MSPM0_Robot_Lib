/**
 * @file fault_task.c
 * @brief 订阅整机状态并驱动板载 LED 心跳与蜂鸣器分级报警。
 */
#include "fault_task.h"

#include "bsp_board.h"
#include "buzzer.h"
#include "led.h"
#include "robot_cmd.h"
#include "topic_bus.h"

static TopicSubscriber_t *g_status_sub;
static Led_Device_t g_led_board;
static Buzzer_Device_t g_buzzer;
static RobotSystemState_e g_last_state;
static RobotFaultLevel_e g_last_fault_level;
static uint32_t g_blink_elapsed_ms;
static bool g_initialized;

bool RobotFault_Init(void)
{
    g_status_sub = TopicBus_RegisterSubscriber(
        TOPIC_ROBOT_STATUS, sizeof(RobotStatus_t));
    if (g_status_sub == NULL) {
        return false;
    }

    (void) Led_Init(&g_led_board, BSP_Board_PinLedBoard(), BSP_PIN_HIGH);
    /* 天猛星蜂鸣器默认低电平有效（SysConfig 初始值 SET 为静音）。 */
    (void) Buzzer_Init(&g_buzzer, BSP_Board_PinBuzzer(), BSP_PIN_LOW);

    g_last_state = ROBOT_STATE_BOOT;
    g_last_fault_level = ROBOT_FAULT_LEVEL_NONE;
    g_blink_elapsed_ms = 0U;
    g_initialized = true;
    return true;
}

void RobotFault_Task(uint32_t now_us, float dt_s)
{
    (void) now_us;
    if (!g_initialized) {
        return;
    }

    uint16_t dt_ms = (dt_s > 0.0f) ? (uint16_t) (dt_s * 1000.0f + 0.5f) : 10U;
    if (dt_ms == 0U) {
        dt_ms = 1U;
    }

    RobotStatus_t st = {0};
    if (!TopicBus_PeekLatest(g_status_sub, &st)) {
        st = RobotCmd_GetStatus();
    }

    /* 故障等级变化或切入运行态时更新蜂鸣器提示模式。 */
    if (st.fault_level != g_last_fault_level) {
        g_last_fault_level = st.fault_level;
        if (st.fault_level == ROBOT_FAULT_LEVEL_ROBOT_STOP) {
            Buzzer_StartPattern(&g_buzzer, 120U, 120U, 0xFFU);
        } else if (st.fault_level == ROBOT_FAULT_LEVEL_MODULE_STOP) {
            Buzzer_StartPattern(&g_buzzer, 80U, 220U, 3U);
        } else if (st.fault_level == ROBOT_FAULT_LEVEL_WARNING) {
            Buzzer_StartPattern(&g_buzzer, 50U, 150U, 1U);
        } else {
            Buzzer_Off(&g_buzzer);
        }
    } else if ((st.state != g_last_state) &&
               (st.fault_level == ROBOT_FAULT_LEVEL_NONE)) {
        if (st.state == ROBOT_STATE_ACTIVE) {
            Buzzer_StartPattern(&g_buzzer, 60U, 60U, 2U);
        } else if (st.state == ROBOT_STATE_SAFE) {
            Buzzer_StartPattern(&g_buzzer, 40U, 40U, 1U);
        }
    }
    g_last_state = st.state;

    /* LED 闪烁节奏区分状态：FAULT 快闪 100 ms、ACTIVE 常亮、SAFE 慢闪 500 ms。 */
    if (st.state == ROBOT_STATE_ACTIVE) {
        Led_On(&g_led_board);
        g_blink_elapsed_ms = 0U;
    } else {
        uint32_t period_ms = (st.state == ROBOT_STATE_FAULT) ? 100U : 500U;
        g_blink_elapsed_ms += dt_ms;
        if (g_blink_elapsed_ms >= period_ms) {
            g_blink_elapsed_ms = 0U;
            Led_Toggle(&g_led_board);
        }
    }

    Buzzer_Update(&g_buzzer, dt_ms);
}
