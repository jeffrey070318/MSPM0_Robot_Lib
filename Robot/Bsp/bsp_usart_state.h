/**
 * @file bsp_usart_state.h
 * @brief 串口纯逻辑发送完成状态机与字节环形缓冲（无硬件依赖，可直接主机单测）。
 */
#ifndef BSP_USART_STATE_H
#define BSP_USART_STATE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool active;
    bool data_loaded;
    bool eot_seen;
} BSP_UsartTxState_t;

typedef struct {
    uint8_t *buffer;
    uint16_t capacity;
    uint16_t head;
    uint16_t tail;
    uint16_t count;
    uint32_t drop_count;
} BSP_UsartRxRing_t;

void BSP_UsartTxState_Reset(BSP_UsartTxState_t *state);
void BSP_UsartTxState_Begin(BSP_UsartTxState_t *state);
bool BSP_UsartTxState_OnDataLoaded(BSP_UsartTxState_t *state);
bool BSP_UsartTxState_OnEot(BSP_UsartTxState_t *state);

void BSP_UsartRxRing_Init(
    BSP_UsartRxRing_t *ring, uint8_t *buffer, uint16_t capacity);
void BSP_UsartRxRing_Reset(BSP_UsartRxRing_t *ring);
uint16_t BSP_UsartRxRing_Write(
    BSP_UsartRxRing_t *ring, const uint8_t *data, uint16_t size);
uint16_t BSP_UsartRxRing_Read(
    BSP_UsartRxRing_t *ring, uint8_t *data, uint16_t capacity);
uint16_t BSP_UsartRxRing_Count(const BSP_UsartRxRing_t *ring);

#endif
