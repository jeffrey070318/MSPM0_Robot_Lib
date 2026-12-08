#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "zdt.h"

static uint8_t g_last_tx[32];
static uint16_t g_last_tx_size;
static ZDT_IO_Status_e g_next_io_status = ZDT_IO_PENDING;
static uint32_t g_now_ms;

static ZDT_IO_Status_e FakeWrite(
    void *ctx, const uint8_t *data, uint16_t size)
{
    (void) ctx;
    memcpy(g_last_tx, data, size);
    g_last_tx_size = size;
    return g_next_io_status;
}

static uint32_t FakeNowMs(void *ctx)
{
    (void) ctx;
    return g_now_ms;
}

int main(void)
{
    ZDT_Bus_t bus;
    ZDT_BusConfig_t bcfg = {
        .port_kind = ZDT_PORT_CUSTOM,
        .protocol = ZDT_PROTOCOL_X42S_X_FIRMWARE,
        .custom_write = FakeWrite,
        .get_time_ms = FakeNowMs,
        .response_timeout_ms = 20U,
    };
    assert(ZDTBus_Register(&bus, &bcfg) == ZDT_OK);

    ZDT_Motor_t motor;
    ZDT_MotorConfig_t mcfg = {.address = 1U, .invert_direction = true};
    assert(ZDTMotor_Register(&motor, &bus, &mcfg) == ZDT_OK);

    /* 异步发帧返回 PENDING，未完成前重入返回 BUSY，TX 错误后自动解锁。 */
    assert(ZDTMotor_SetVelocity(&motor, 300, 100U, false) == ZDT_PENDING);
    assert(g_last_tx_size == 9U);
    assert(g_last_tx[0] == 1U);
    assert(g_last_tx[1] == ZDT_CMD_VELOCITY);
    assert(g_last_tx[2] == 1U); /* invert_direction=true 反转正速度方向 */
    assert((g_last_tx[3] == 0x00U) && (g_last_tx[4] == 0x64U));
    assert((g_last_tx[5] == 0x01U) && (g_last_tx[6] == 0x2CU));
    assert(g_last_tx[8] == ZDT_FRAME_END);

    assert(ZDTMotor_Stop(&motor, false) == ZDT_BUSY);
    ZDTBus_OnTxError(&bus);
    assert(!bus.tx_busy);
    assert(bus.tx_error_count == 1U);

    /* 查询速度并回喂合法响应帧，校验解析值与时间戳新鲜度。 */
    g_now_ms = 100U;
    assert(ZDTMotor_RequestActualSpeed(&motor) == ZDT_PENDING);
    ZDTBus_OnTxComplete(&bus);

    const uint8_t speed_reply[6] = {0x01U, 0x35U, 0x01U, 0x01U, 0x2CU, 0x6BU};
    g_now_ms = 105U;
    ZDTBus_FeedRx(&bus, speed_reply, sizeof(speed_reply));

    ZDT_MotorStatus_t st = {0};
    assert(ZDTMotor_GetStatus(&motor, &st));
    assert(st.online);
    assert(st.speed_valid);
    assert(st.actual_speed_rpm == -300);
    assert(ZDTMotor_IsFresh(&motor, 120U, 20U));
    assert(!ZDTMotor_IsFresh(&motor, 130U, 20U));

    /* 查询超时后自动标记离线。 */
    g_now_ms = 200U;
    assert(ZDTMotor_RequestStatus(&motor) == ZDT_PENDING);
    ZDTBus_OnTxComplete(&bus);
    ZDTBus_Poll(&bus, 225U);
    assert(ZDTMotor_GetStatus(&motor, &st));
    assert(!st.online);
    assert(bus.timeout_count == 1U);
    return 0;
}
