/**
 * @file vofa.c
 * @brief VOFA+ JustFloat 帧打包与发送实现。
 */
#include "vofa.h"

#include <string.h>

bool Vofa_Init(Vofa_Device_t *vofa, BSP_UartId_e uart_id)
{
    if (vofa == NULL) {
        return false;
    }
    memset(vofa, 0, sizeof(*vofa));

    BSP_Usart_t *existing = BSP_Usart_Get(uart_id);
    if (existing != NULL) {
        vofa->usart = existing;
    } else {
        BSP_UsartConfig_t cfg = {
            .id = uart_id,
            .rx_chunk_size = 16U,
        };
        vofa->usart = BSP_Usart_Register(&cfg);
    }

    if (vofa->usart == NULL) {
        return false;
    }
    vofa->initialized = true;
    return true;
}

void Vofa_Deinit(Vofa_Device_t *vofa)
{
    if (vofa != NULL) {
        memset(vofa, 0, sizeof(*vofa));
    }
}

BSP_Status_e Vofa_SendJustFloat(
    Vofa_Device_t *vofa, const float *channels, uint8_t count, bool use_dma)
{
    if ((vofa == NULL) || !vofa->initialized || (channels == NULL) ||
        (count == 0U) || (count > VOFA_MAX_CHANNELS)) {
        return BSP_INVALID_ARG;
    }

    uint8_t frame[4U * VOFA_MAX_CHANNELS + 4U];
    uint16_t payload_bytes = (uint16_t) count * (uint16_t) sizeof(float);
    memcpy(frame, channels, payload_bytes);
    frame[payload_bytes + 0U] = 0x00U;
    frame[payload_bytes + 1U] = 0x00U;
    frame[payload_bytes + 2U] = 0x80U;
    frame[payload_bytes + 3U] = 0x7FU;

    return BSP_Usart_Send(vofa->usart, frame, (uint16_t) (payload_bytes + 4U),
        use_dma ? BSP_UART_TX_DMA : BSP_UART_TX_BLOCKING);
}
