/**
 * @file bsp_usart_state.c
 * @brief 串口发送完成状态机与环形缓冲实现。
 */
#include "bsp_usart_state.h"

#include <stddef.h>

void BSP_UsartTxState_Reset(BSP_UsartTxState_t *state)
{
    if (state == NULL) {
        return;
    }
    state->active = false;
    state->data_loaded = false;
    state->eot_seen = false;
}

void BSP_UsartTxState_Begin(BSP_UsartTxState_t *state)
{
    if (state == NULL) {
        return;
    }
    state->active = true;
    state->data_loaded = false;
    state->eot_seen = false;
}

bool BSP_UsartTxState_OnDataLoaded(BSP_UsartTxState_t *state)
{
    if ((state == NULL) || !state->active) {
        return false;
    }
    state->data_loaded = true;
    return state->eot_seen;
}

bool BSP_UsartTxState_OnEot(BSP_UsartTxState_t *state)
{
    if ((state == NULL) || !state->active) {
        return false;
    }
    state->eot_seen = true;
    return state->data_loaded;
}

void BSP_UsartRxRing_Init(
    BSP_UsartRxRing_t *ring, uint8_t *buffer, uint16_t capacity)
{
    if (ring == NULL) {
        return;
    }
    ring->buffer = buffer;
    ring->capacity = capacity;
    BSP_UsartRxRing_Reset(ring);
}

void BSP_UsartRxRing_Reset(BSP_UsartRxRing_t *ring)
{
    if (ring == NULL) {
        return;
    }
    ring->head = 0U;
    ring->tail = 0U;
    ring->count = 0U;
    ring->drop_count = 0U;
}

uint16_t BSP_UsartRxRing_Write(
    BSP_UsartRxRing_t *ring, const uint8_t *data, uint16_t size)
{
    if ((ring == NULL) || (ring->buffer == NULL) ||
        (ring->capacity == 0U) || (data == NULL)) {
        return 0U;
    }

    uint16_t written = 0U;
    while ((written < size) && (ring->count < ring->capacity)) {
        ring->buffer[ring->head] = data[written];
        ring->head++;
        if (ring->head >= ring->capacity) {
            ring->head = 0U;
        }
        ring->count++;
        written++;
    }
    ring->drop_count += (uint32_t) (size - written);
    return written;
}

uint16_t BSP_UsartRxRing_Read(
    BSP_UsartRxRing_t *ring, uint8_t *data, uint16_t capacity)
{
    if ((ring == NULL) || (ring->buffer == NULL) ||
        (ring->capacity == 0U) || (data == NULL)) {
        return 0U;
    }

    uint16_t read_cnt = 0U;
    while ((read_cnt < capacity) && (ring->count > 0U)) {
        data[read_cnt] = ring->buffer[ring->tail];
        ring->tail++;
        if (ring->tail >= ring->capacity) {
            ring->tail = 0U;
        }
        ring->count--;
        read_cnt++;
    }
    return read_cnt;
}

uint16_t BSP_UsartRxRing_Count(const BSP_UsartRxRing_t *ring)
{
    return (ring != NULL) ? ring->count : 0U;
}
