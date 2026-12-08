#include <assert.h>
#include <stdint.h>

#include "bsp_encoder_decode.h"

int main(void)
{
    /* 正向四倍频序列：00 -> 10 -> 11 -> 01 -> 00。 */
    assert(BSP_Encoder_DecodeTransition(0U, 2U) == 1);
    assert(BSP_Encoder_DecodeTransition(2U, 3U) == 1);
    assert(BSP_Encoder_DecodeTransition(3U, 1U) == 1);
    assert(BSP_Encoder_DecodeTransition(1U, 0U) == 1);

    /* 反向四倍频序列：00 -> 01 -> 11 -> 10 -> 00。 */
    assert(BSP_Encoder_DecodeTransition(0U, 1U) == -1);
    assert(BSP_Encoder_DecodeTransition(1U, 3U) == -1);
    assert(BSP_Encoder_DecodeTransition(3U, 2U) == -1);
    assert(BSP_Encoder_DecodeTransition(2U, 0U) == -1);

    /* 同时双相跳变非法，返回 0。 */
    assert(BSP_Encoder_DecodeTransition(0U, 3U) == 0);
    assert(BSP_Encoder_DecodeTransition(2U, 1U) == 0);
    return 0;
}
