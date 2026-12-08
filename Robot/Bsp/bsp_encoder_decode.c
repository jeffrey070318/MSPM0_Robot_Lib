/**
 * @file bsp_encoder_decode.c
 * @brief 正交四倍频格雷码查表解码实现。
 */
#include "bsp_encoder_decode.h"

int8_t BSP_Encoder_DecodeTransition(uint8_t prev_state, uint8_t curr_state)
{
    static const int8_t transition_table[16] = {
         0, -1,  1,  0,
         1,  0,  0, -1,
        -1,  0,  0,  1,
         0,  1, -1,  0,
    };

    uint8_t index = (uint8_t) (((prev_state & 0x03U) << 2U) | (curr_state & 0x03U));
    return transition_table[index];
}
