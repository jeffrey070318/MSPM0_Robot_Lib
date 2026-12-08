/**
 * @file bsp_encoder_decode.h
 * @brief 正交 AB 相四倍频状态转移解码（纯逻辑，可直接主机单测）。
 */
#ifndef BSP_ENCODER_DECODE_H
#define BSP_ENCODER_DECODE_H

#include <stdint.h>

/* prev_state / curr_state 低 2 位为 (A << 1) | B；返回 +1 / -1 / 0。 */
int8_t BSP_Encoder_DecodeTransition(uint8_t prev_state, uint8_t curr_state);

#endif
