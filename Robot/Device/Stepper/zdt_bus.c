/**
 * @file zdt_bus.c
 * @brief ZDT 串口总线解析、异步发送状态管理与查询超时实现。
 */
#include "zdt_bus.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "zdt_motor.h"
#include "zdt_port.h"

#ifndef BSP_HOST_TEST
#include "bsp_time.h"
#endif

#define ZDT_RESPONSE_ERROR_COMMAND 0x00U
#define ZDT_RESPONSE_REACHED       0x9FU
#define ZDT_RESPONSE_ERROR_STATUS  0xEEU

static uint32_t ZdtBusNow(const ZDT_Bus_t *bus)
{
    if (bus->get_time_ms != NULL) {
        return bus->get_time_ms(bus->time_context);
    }
    return bus->last_poll_ms;
}

static ZDT_Motor_t *ZdtBusFindMotor(const ZDT_Bus_t *bus, uint8_t address)
{
    for (uint8_t i = 0U; i < bus->motor_count; ++i) {
        if ((bus->motors[i] != NULL) && (bus->motors[i]->address == address)) {
            return bus->motors[i];
        }
    }
    return NULL;
}

static void ZdtBusEmit(ZDT_Bus_t *bus, const ZDT_Event_t *event)
{
    ZDT_Motor_t *motor = ZdtBusFindMotor(bus, event->address);
    if (motor != NULL) {
        ZDTMotor_AcceptEvent(motor, event);
    }
    if (bus->event_callback != NULL) {
        bus->event_callback(bus->event_context, event);
    }
}

static void ZdtBusResetParser(ZDT_Bus_t *bus)
{
    bus->rx_index = 0U;
    bus->rx_expected_size = 0U;
}

static void ZdtBusStartPotentialFrame(ZDT_Bus_t *bus, uint8_t byte)
{
    if (byte != ZDT_BROADCAST_ADDRESS) {
        bus->rx_frame[0] = byte;
        bus->rx_index = 1U;
    }
}

static void ZdtBusInvalidFrame(ZDT_Bus_t *bus, uint8_t command)
{
    bus->invalid_frame_count++;
    const ZDT_Event_t event = {
        .type = ZDT_EVENT_INVALID_FRAME,
        .address = (bus->rx_index > 0U) ? bus->rx_frame[0] : 0U,
        .command = command,
        .status = 0U,
        .value = 0,
        .timestamp_ms = ZdtBusNow(bus),
    };
    ZdtBusEmit(bus, &event);
}

static bool ZdtBusDecodeSigned16(const uint8_t *data, int32_t *value)
{
    if ((data[0] > 1U) || (value == NULL)) {
        return false;
    }
    const uint16_t mag = (uint16_t) (((uint16_t) data[1] << 8U) | data[2]);
    if (mag > INT16_MAX) {
        return false;
    }
    *value = (data[0] == 0U) ? (int32_t) mag : -(int32_t) mag;
    return true;
}

static bool ZdtBusDecodeSigned32(const uint8_t *data, int32_t *value)
{
    if ((data[0] > 1U) || (value == NULL)) {
        return false;
    }
    const uint32_t mag = ((uint32_t) data[1] << 24U) |
                         ((uint32_t) data[2] << 16U) |
                         ((uint32_t) data[3] << 8U) | data[4];
    if ((data[0] == 0U) && (mag > (uint32_t) INT32_MAX)) {
        return false;
    }
    if (data[0] == 0U) {
        *value = (int32_t) mag;
    } else if (mag == 0x80000000UL) {
        *value = INT32_MIN;
    } else if (mag <= (uint32_t) INT32_MAX) {
        *value = -(int32_t) mag;
    } else {
        return false;
    }
    return true;
}

static void ZdtBusCompletePendingQuery(
    ZDT_Bus_t *bus, uint8_t address, uint8_t command)
{
    if (bus->pending_query.active &&
        (bus->pending_query.address == address) &&
        (bus->pending_query.command == command)) {
        bus->pending_query.active = false;
    }
}

static void ZdtBusAcceptFrame(ZDT_Bus_t *bus)
{
    const uint8_t address = bus->rx_frame[0];
    const uint8_t command = bus->rx_frame[1];
    const uint8_t size = bus->rx_expected_size;
    if ((size < 4U) || (bus->rx_frame[size - 1U] != ZDT_FRAME_END)) {
        ZdtBusInvalidFrame(bus, command);
        return;
    }

    ZDT_Event_t event = {
        .type = ZDT_EVENT_ACK,
        .address = address,
        .command = command,
        .status = bus->rx_frame[2],
        .value = 0,
        .timestamp_ms = ZdtBusNow(bus),
    };

    if ((command == ZDT_RESPONSE_ERROR_COMMAND) &&
        (bus->rx_frame[2] == ZDT_RESPONSE_ERROR_STATUS)) {
        event.type = ZDT_EVENT_DRIVER_ERROR;
        if (bus->pending_query.active &&
            (bus->pending_query.address == address)) {
            bus->pending_query.active = false;
        }
    } else if ((command == ZDT_CMD_POSITION) &&
               (bus->rx_frame[2] == ZDT_RESPONSE_REACHED)) {
        event.type = ZDT_EVENT_POSITION_REACHED;
    } else if (command == ZDT_CMD_QUERY_SPEED) {
        if (!ZdtBusDecodeSigned16(&bus->rx_frame[2], &event.value)) {
            ZdtBusInvalidFrame(bus, command);
            return;
        }
        event.type = ZDT_EVENT_ACTUAL_SPEED;
        ZdtBusCompletePendingQuery(bus, address, command);
    } else if (command == ZDT_CMD_QUERY_POSITION) {
        if (!ZdtBusDecodeSigned32(&bus->rx_frame[2], &event.value)) {
            ZdtBusInvalidFrame(bus, command);
            return;
        }
        event.type = ZDT_EVENT_ACTUAL_POSITION;
        ZdtBusCompletePendingQuery(bus, address, command);
    } else if (command == ZDT_CMD_QUERY_STATUS) {
        event.type = ZDT_EVENT_MOTOR_STATUS;
        event.value = bus->rx_frame[2];
        ZdtBusCompletePendingQuery(bus, address, command);
    }

    bus->valid_frame_count++;
    ZdtBusEmit(bus, &event);
}

static void ZdtBusConsumeByte(ZDT_Bus_t *bus, uint8_t byte)
{
    if (bus->rx_index == 0U) {
        ZdtBusStartPotentialFrame(bus, byte);
        return;
    }

    if (bus->rx_index >= sizeof(bus->rx_frame)) {
        ZdtBusInvalidFrame(bus, 0U);
        ZdtBusResetParser(bus);
        ZdtBusStartPotentialFrame(bus, byte);
        return;
    }

    bus->rx_frame[bus->rx_index++] = byte;
    if (bus->rx_index == 2U) {
        bus->rx_expected_size = ZDTProtocol_ResponseSize(byte);
        if (bus->rx_expected_size == 0U) {
            ZdtBusInvalidFrame(bus, byte);
            ZdtBusResetParser(bus);
            ZdtBusStartPotentialFrame(bus, byte);
        }
        return;
    }

    if ((bus->rx_expected_size != 0U) &&
        (bus->rx_index >= bus->rx_expected_size)) {
        const uint8_t last_byte = byte;
        ZdtBusAcceptFrame(bus);
        ZdtBusResetParser(bus);
        if (last_byte != ZDT_FRAME_END) {
            ZdtBusStartPotentialFrame(bus, last_byte);
        }
    }
}

ZDT_Result_e ZDTBus_Register(ZDT_Bus_t *bus, const ZDT_BusConfig_t *config)
{
    if ((bus == NULL) || (config == NULL)) {
        return ZDT_ERROR_ARGUMENT;
    }
    if (config->protocol != ZDT_PROTOCOL_X42S_X_FIRMWARE) {
        return ZDT_ERROR_UNSUPPORTED_PROTOCOL;
    }

    ZDT_Transport_t transport = {0};
    ZDT_Result_e res = ZDTPort_Resolve(config, &transport);
    if (res != ZDT_OK) {
        return res;
    }

    memset(bus, 0, sizeof(*bus));
    bus->transport = transport;
    bus->protocol = config->protocol;
    bus->get_time_ms = config->get_time_ms;
    bus->time_context = config->time_context;
    bus->event_callback = config->event_callback;
    bus->event_context = config->event_context;
    bus->response_timeout_ms = (config->response_timeout_ms != 0U)
        ? config->response_timeout_ms
        : ZDT_DEFAULT_TIMEOUT_MS;
    bus->initialized = true;
    return ZDT_OK;
}

ZDT_Result_e ZDTBus_AttachMotor(ZDT_Bus_t *bus, ZDT_Motor_t *motor)
{
    if ((bus == NULL) || (motor == NULL) || !bus->initialized ||
        (motor->address == ZDT_BROADCAST_ADDRESS)) {
        return ZDT_ERROR_ARGUMENT;
    }
    if (ZdtBusFindMotor(bus, motor->address) != NULL) {
        return ZDT_ERROR_DUPLICATE_ADDRESS;
    }
    if (bus->motor_count >= ZDT_MAX_MOTORS) {
        return ZDT_ERROR_NO_SLOT;
    }
    bus->motors[bus->motor_count++] = motor;
    return ZDT_OK;
}

ZDT_Result_e ZDTBus_SendFrame(ZDT_Bus_t *bus, const ZDT_Frame_t *frame)
{
    if ((bus == NULL) || !bus->initialized) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    if ((frame == NULL) || (frame->size == 0U) ||
        (frame->size > sizeof(frame->data))) {
        return ZDT_ERROR_ARGUMENT;
    }
    if (bus->tx_busy) {
        return ZDT_BUSY;
    }

    memcpy(bus->tx_frame, frame->data, frame->size);
    bus->tx_size = frame->size;
    bus->tx_busy = true;

    ZDT_IO_Status_e st = bus->transport.write(
        bus->transport.write_context, bus->tx_frame, bus->tx_size);
    switch (st) {
    case ZDT_IO_OK:
        bus->tx_busy = false;
        return ZDT_OK;
    case ZDT_IO_PENDING:
        return ZDT_PENDING;
    case ZDT_IO_BUSY:
        bus->tx_busy = false;
        return ZDT_BUSY;
    default:
        bus->tx_busy = false;
        bus->tx_error_count++;
        return ZDT_ERROR_IO;
    }
}

ZDT_Result_e ZDTBus_Request(
    ZDT_Bus_t *bus, uint8_t address, ZDT_Command_e command)
{
    if ((bus == NULL) || !bus->initialized) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    if (bus->pending_query.active) {
        return ZDT_BUSY;
    }

    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildQuery(address, command, &frame);
    if (res != ZDT_OK) {
        return res;
    }
    res = ZDTBus_SendFrame(bus, &frame);
    if ((res == ZDT_OK) || (res == ZDT_PENDING)) {
        bus->pending_query.active = true;
        bus->pending_query.address = address;
        bus->pending_query.command = (uint8_t) command;
        bus->pending_query.started_ms = ZdtBusNow(bus);
    }
    return res;
}

ZDT_Result_e ZDTBus_TriggerSync(ZDT_Bus_t *bus)
{
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildSync(ZDT_BROADCAST_ADDRESS, &frame);
    return (res == ZDT_OK) ? ZDTBus_SendFrame(bus, &frame) : res;
}

ZDT_Result_e ZDTBus_StopAll(ZDT_Bus_t *bus)
{
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildStop(ZDT_BROADCAST_ADDRESS, false, &frame);
    return (res == ZDT_OK) ? ZDTBus_SendFrame(bus, &frame) : res;
}

void ZDTBus_FeedRx(ZDT_Bus_t *bus, const uint8_t *data, uint16_t size)
{
    if ((bus == NULL) || !bus->initialized || (data == NULL) || (size == 0U)) {
        return;
    }
    bus->received_byte_count += size;
    for (uint16_t i = 0U; i < size; ++i) {
        ZdtBusConsumeByte(bus, data[i]);
    }
}

void ZDTBus_OnTxComplete(ZDT_Bus_t *bus)
{
    if ((bus != NULL) && bus->initialized) {
        bus->tx_busy = false;
    }
}

void ZDTBus_OnTxError(ZDT_Bus_t *bus)
{
    if ((bus == NULL) || !bus->initialized) {
        return;
    }
    bus->tx_busy = false;
    bus->tx_error_count++;

    const uint8_t addr = bus->pending_query.active ? bus->pending_query.address : 0U;
    const uint8_t cmd = bus->pending_query.active ? bus->pending_query.command : 0U;
    bus->pending_query.active = false;

    const ZDT_Event_t event = {
        .type = ZDT_EVENT_TX_ERROR,
        .address = addr,
        .command = cmd,
        .status = 0U,
        .value = 0,
        .timestamp_ms = ZdtBusNow(bus),
    };
    ZdtBusEmit(bus, &event);
}

void ZDTBus_Poll(ZDT_Bus_t *bus, uint32_t now_ms)
{
    if ((bus == NULL) || !bus->initialized) {
        return;
    }
    bus->last_poll_ms = now_ms;
    if (!bus->pending_query.active ||
        ((uint32_t) (now_ms - bus->pending_query.started_ms) <=
            bus->response_timeout_ms)) {
        return;
    }

    const ZDT_Event_t event = {
        .type = ZDT_EVENT_QUERY_TIMEOUT,
        .address = bus->pending_query.address,
        .command = bus->pending_query.command,
        .status = 0U,
        .value = 0,
        .timestamp_ms = now_ms,
    };
    bus->pending_query.active = false;
    bus->timeout_count++;
    ZdtBusEmit(bus, &event);
}

#ifndef BSP_HOST_TEST
static uint32_t ZdtBspTimeMs(void *ctx)
{
    (void) ctx;
    return BSP_Time_GetMs();
}

static void ZdtBspTxDoneCb(void *ctx)
{
    ZDTBus_OnTxComplete((ZDT_Bus_t *) ctx);
}

ZDT_Result_e ZDTBus_InitWithBspUart(
    ZDT_Bus_t *bus, BSP_UartId_e uart_id, uint32_t response_timeout_ms)
{
    if (bus == NULL) {
        return ZDT_ERROR_ARGUMENT;
    }

    BSP_UsartConfig_t ucfg = {
        .id = uart_id,
        .rx_chunk_size = 32U,
        .rx_cb = NULL,
        .tx_done_cb = ZdtBspTxDoneCb,
        .cb_context = bus,
    };
    BSP_Usart_t *usart = BSP_Usart_Register(&ucfg);
    if (usart == NULL) {
        return ZDT_ERROR_IO;
    }

    ZDT_BusConfig_t bcfg = {
        .port_kind = ZDT_PORT_BSP_USART,
        .protocol = ZDT_PROTOCOL_X42S_X_FIRMWARE,
        .port_handle = usart,
        .get_time_ms = ZdtBspTimeMs,
        .response_timeout_ms = response_timeout_ms,
    };
    ZDT_Result_e res = ZDTBus_Register(bus, &bcfg);
    if (res != ZDT_OK) {
        BSP_Usart_Unregister(usart);
        return res;
    }
    bus->bsp_usart = usart;
    return ZDT_OK;
}

void ZDTBus_PollBspUart(ZDT_Bus_t *bus, uint32_t now_ms)
{
    if ((bus == NULL) || !bus->initialized || (bus->bsp_usart == NULL)) {
        return;
    }
    uint8_t buf[32];
    for (;;) {
        uint16_t n = BSP_Usart_Read(bus->bsp_usart, buf, (uint16_t) sizeof(buf));
        if (n == 0U) {
            break;
        }
        ZDTBus_FeedRx(bus, buf, n);
        if (n < (uint16_t) sizeof(buf)) {
            break;
        }
    }
    ZDTBus_Poll(bus, now_ms);
}
#endif
