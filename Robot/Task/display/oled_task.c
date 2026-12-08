/**
 * @file oled_task.c
 * @brief 低开销 OLED 状态页渲染（每 200 ms 重绘显存，每拍仅刷新 1 个脏页）。
 */
#include "oled_task.h"

#include "Robot_def.h"
#include "oled.h"
#include "robot_cmd.h"
#include "topic_bus.h"

#define OLED_REDRAW_INTERVAL_MS 200U
#define OLED_RETRY_INTERVAL_MS  1000U

static Oled_Device_t g_oled;
static TopicSubscriber_t *g_status_sub;
static TopicSubscriber_t *g_chassis_sub;
static uint32_t g_last_redraw_ms;
static uint32_t g_last_retry_ms;
static bool g_oled_online;

static const char *StateToText(RobotSystemState_e state)
{
    switch (state) {
    case ROBOT_STATE_SAFE:
        return "SAFE  ";
    case ROBOT_STATE_READY:
        return "READY ";
    case ROBOT_STATE_ACTIVE:
        return "ACTIVE";
    case ROBOT_STATE_FAULT:
        return "FAULT ";
    default:
        return "BOOT  ";
    }
}

bool OledTask_Init(void)
{
    g_status_sub = TopicBus_RegisterSubscriber(
        TOPIC_ROBOT_STATUS, sizeof(RobotStatus_t));
    g_chassis_sub = TopicBus_RegisterSubscriber(
        TOPIC_CHASSIS_FEEDBACK, sizeof(ChassisFeedback_t));
    g_oled_online =
        (Oled_Init(&g_oled, ROBOT_OLED_I2C_ID, OLED_DEFAULT_I2C_ADDR) == BSP_OK);
    if (g_oled_online) {
        Oled_Clear(&g_oled);
    }
    g_last_redraw_ms = 0U;
    g_last_retry_ms = 0U;
    return true;
}

void OledTask_Step(uint32_t now_us, float dt_s)
{
    (void) dt_s;
    uint32_t now_ms = now_us / 1000U;

    /* 未接屏时每秒仅尝试重连一次，避免持续占满 I2C 超时。 */
    if (!g_oled_online) {
        if ((uint32_t) (now_ms - g_last_retry_ms) < OLED_RETRY_INTERVAL_MS) {
            return;
        }
        g_last_retry_ms = now_ms;
        g_oled_online =
            (Oled_Init(&g_oled, ROBOT_OLED_I2C_ID, OLED_DEFAULT_I2C_ADDR) == BSP_OK);
        if (!g_oled_online) {
            return;
        }
        Oled_Clear(&g_oled);
    }

    if ((uint32_t) (now_ms - g_last_redraw_ms) >= OLED_REDRAW_INTERVAL_MS) {
        g_last_redraw_ms = now_ms;

        RobotStatus_t st = {0};
        ChassisFeedback_t fb = {0};
        (void) TopicBus_PeekLatest(g_status_sub, &st);
        (void) TopicBus_PeekLatest(g_chassis_sub, &fb);

        Oled_Printf(&g_oled, 0U, 0U, "ST:%s M:%u",
            StateToText(st.state), (unsigned) st.mode_index);
        Oled_Printf(&g_oled, 1U, 0U, "FLT:%04X T:%lus",
            (unsigned) (st.faults & 0xFFFFU),
            (unsigned long) (now_ms / 1000U));
        Oled_Printf(&g_oled, 2U, 0U, "L:%ld R:%ld",
            (long) fb.left_measured_counts_s,
            (long) fb.right_measured_counts_s);
        Oled_Printf(&g_oled, 3U, 0U, "OUT:%d/%d%%",
            (int) (fb.left_output * 100.0f),
            (int) (fb.right_output * 100.0f));
    }

    /* 每拍只发送一个改动页，控制单拍阻塞上限。 */
    if (Oled_RefreshNextDirtyPage(&g_oled) != BSP_OK) {
        g_oled_online = false;
        g_last_retry_ms = now_ms;
    }
}
