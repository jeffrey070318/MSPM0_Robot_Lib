/**
 * @file zdt_port.c
 * @brief ZDT 发送适配器：支持自定义回调与 BSP_Usart 异步 DMA 发送。
 */
#include "zdt_port.h"

#include <stddef.h>

#ifndef BSP_HOST_TEST
#include "bsp_usart.h"

static ZDT_IO_Status_e ZdtBspUsartWrite(
    void *context, const uint8_t *data, uint16_t size)
{
    BSP_Usart_t *usart = (BSP_Usart_t *) context;
    if ((usart == NULL) || (data == NULL) || (size == 0U)) {
        return ZDT_IO_ERROR;
    }

    BSP_Status_e st = BSP_Usart_Send(usart, data, size, BSP_UART_TX_DMA);
    if (st == BSP_OK) {
        return ZDT_IO_PENDING;
    }
    return (st == BSP_BUSY) ? ZDT_IO_BUSY : ZDT_IO_ERROR;
}
#endif

ZDT_Result_e ZDTPort_Resolve(
    const ZDT_BusConfig_t *config, ZDT_Transport_t *transport)
{
    if ((config == NULL) || (transport == NULL)) {
        return ZDT_ERROR_ARGUMENT;
    }

    if (config->port_kind == ZDT_PORT_CUSTOM) {
        if (config->custom_write == NULL) {
            return ZDT_ERROR_ARGUMENT;
        }
        transport->write = config->custom_write;
        transport->write_context = config->custom_write_context;
        return ZDT_OK;
    }

#ifndef BSP_HOST_TEST
    if (config->port_kind == ZDT_PORT_BSP_USART) {
        if (config->port_handle == NULL) {
            return ZDT_ERROR_ARGUMENT;
        }
        transport->write = ZdtBspUsartWrite;
        transport->write_context = config->port_handle;
        return ZDT_OK;
    }
#endif

    return ZDT_ERROR_UNSUPPORTED_PLATFORM;
}
