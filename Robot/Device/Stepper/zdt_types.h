/**
 * @file zdt_types.h
 * @brief 张大头闭环步进串口协议公共类型与回调定义。
 */
#ifndef DEVICE_ZDT_TYPES_H
#define DEVICE_ZDT_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "zdt_config.h"

#define ZDT_FRAME_END         0x6BU
#define ZDT_BROADCAST_ADDRESS 0U
#define ZDT_X_MAX_SPEED_RPM   3000U
#define ZDT_X_MAX_FRAME_SIZE  20U

typedef enum {
    ZDT_OK = 0,
    ZDT_PENDING,
    ZDT_BUSY,
    ZDT_ERROR_ARGUMENT,
    ZDT_ERROR_NOT_INITIALIZED,
    ZDT_ERROR_UNSUPPORTED_PLATFORM,
    ZDT_ERROR_UNSUPPORTED_PROTOCOL,
    ZDT_ERROR_IO,
    ZDT_ERROR_TIMEOUT,
    ZDT_ERROR_FRAME,
    ZDT_ERROR_NO_SLOT,
    ZDT_ERROR_DUPLICATE_ADDRESS,
} ZDT_Result_e;

typedef enum {
    ZDT_PROTOCOL_X42S_X_FIRMWARE = 0,
} ZDT_Protocol_e;

typedef enum {
    ZDT_PORT_CUSTOM = ZDT_PLATFORM_CUSTOM,
    ZDT_PORT_BSP_USART = ZDT_PLATFORM_BSP_USART,
} ZDT_PortKind_e;

typedef enum {
    ZDT_IO_OK = 0,
    ZDT_IO_PENDING,
    ZDT_IO_BUSY,
    ZDT_IO_ERROR,
} ZDT_IO_Status_e;

typedef enum {
    ZDT_EVENT_ACK = 0,
    ZDT_EVENT_POSITION_REACHED,
    ZDT_EVENT_ACTUAL_SPEED,
    ZDT_EVENT_ACTUAL_POSITION,
    ZDT_EVENT_MOTOR_STATUS,
    ZDT_EVENT_DRIVER_ERROR,
    ZDT_EVENT_QUERY_TIMEOUT,
    ZDT_EVENT_INVALID_FRAME,
    ZDT_EVENT_TX_ERROR,
} ZDT_EventType_e;

typedef struct {
    uint8_t data[ZDT_X_MAX_FRAME_SIZE];
    uint8_t size;
} ZDT_Frame_t;

typedef struct {
    ZDT_EventType_e type;
    uint8_t address;
    uint8_t command;
    uint8_t status;
    int32_t value;
    uint32_t timestamp_ms;
} ZDT_Event_t;

typedef ZDT_IO_Status_e (*ZDT_WriteFn)(
    void *context, const uint8_t *data, uint16_t size);
typedef uint32_t (*ZDT_GetTimeMsFn)(void *context);
typedef void (*ZDT_EventFn)(void *context, const ZDT_Event_t *event);

typedef struct {
    ZDT_WriteFn write;
    void *write_context;
} ZDT_Transport_t;

typedef struct {
    ZDT_PortKind_e port_kind;
    ZDT_Protocol_e protocol;
    void *port_handle;
    ZDT_WriteFn custom_write;
    void *custom_write_context;
    ZDT_GetTimeMsFn get_time_ms;
    void *time_context;
    ZDT_EventFn event_callback;
    void *event_context;
    uint32_t response_timeout_ms;
} ZDT_BusConfig_t;

#endif
