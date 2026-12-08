/**
 * @file vofa.h
 * @brief VOFA+ JustFloat 协议发送模块（支持任意串口异步 DMA 发送）。
 */
#ifndef DEVICE_VOFA_H
#define DEVICE_VOFA_H

#include "bsp_usart.h"

#define VOFA_MAX_CHANNELS 16U

typedef struct {
    BSP_Usart_t *usart;
    bool initialized;
} Vofa_Device_t;

bool Vofa_Init(Vofa_Device_t *vofa, BSP_UartId_e uart_id);
void Vofa_Deinit(Vofa_Device_t *vofa);
BSP_Status_e Vofa_SendJustFloat(
    Vofa_Device_t *vofa, const float *channels, uint8_t count, bool use_dma);

#endif
