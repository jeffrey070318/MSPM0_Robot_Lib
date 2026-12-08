/**
 * @file zdt_bus.h
 * @brief ZDT 串口总线调度器（帧解析、异步 TX 保护、查询超时管理及 BSP UART 绑定）。
 */
#ifndef DEVICE_ZDT_BUS_H
#define DEVICE_ZDT_BUS_H

#include "zdt_protocol.h"

#ifndef BSP_HOST_TEST
#include "bsp_usart.h"
#endif

struct ZDT_Motor;

typedef struct {
    bool active;
    uint8_t address;
    uint8_t command;
    uint32_t started_ms;
} ZDT_PendingQuery_t;

typedef struct ZDT_Bus {
    ZDT_Transport_t transport;
    ZDT_Protocol_e protocol;
    struct ZDT_Motor *motors[ZDT_MAX_MOTORS];
    uint8_t motor_count;
    uint8_t rx_frame[ZDT_RX_FRAME_CAPACITY];
    uint8_t rx_index;
    uint8_t rx_expected_size;
    uint8_t tx_frame[ZDT_X_MAX_FRAME_SIZE];
    uint8_t tx_size;
    volatile bool tx_busy;
    ZDT_PendingQuery_t pending_query;
    ZDT_GetTimeMsFn get_time_ms;
    void *time_context;
    ZDT_EventFn event_callback;
    void *event_context;
    uint32_t response_timeout_ms;
    uint32_t last_poll_ms;
    uint32_t received_byte_count;
    uint32_t valid_frame_count;
    uint32_t invalid_frame_count;
    uint32_t timeout_count;
    uint32_t tx_error_count;
#ifndef BSP_HOST_TEST
    BSP_Usart_t *bsp_usart;
#endif
    bool initialized;
} ZDT_Bus_t;

ZDT_Result_e ZDTBus_Register(ZDT_Bus_t *bus, const ZDT_BusConfig_t *config);
ZDT_Result_e ZDTBus_AttachMotor(ZDT_Bus_t *bus, struct ZDT_Motor *motor);
ZDT_Result_e ZDTBus_SendFrame(ZDT_Bus_t *bus, const ZDT_Frame_t *frame);
ZDT_Result_e ZDTBus_Request(
    ZDT_Bus_t *bus, uint8_t address, ZDT_Command_e command);
ZDT_Result_e ZDTBus_TriggerSync(ZDT_Bus_t *bus);
ZDT_Result_e ZDTBus_StopAll(ZDT_Bus_t *bus);
void ZDTBus_FeedRx(ZDT_Bus_t *bus, const uint8_t *data, uint16_t size);
void ZDTBus_OnTxComplete(ZDT_Bus_t *bus);
void ZDTBus_OnTxError(ZDT_Bus_t *bus);
void ZDTBus_Poll(ZDT_Bus_t *bus, uint32_t now_ms);

#ifndef BSP_HOST_TEST
/* 一键绑定板级异步串口：自动挂接 DMA TX 完成回调，并在 Poll 时拉取 RX 环形缓冲。 */
ZDT_Result_e ZDTBus_InitWithBspUart(ZDT_Bus_t *bus, BSP_UartId_e uart_id,
    uint32_t response_timeout_ms);
void ZDTBus_PollBspUart(ZDT_Bus_t *bus, uint32_t now_ms);
#endif

#endif
