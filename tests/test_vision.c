#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "user_lib.h"
#include "vision.h"

static void BuildFrame(
    uint8_t out[9], uint8_t valid, int16_t x_mm, int16_t err_mm, uint8_t score)
{
    out[0] = VISION_FRAME_HEADER;
    out[1] = valid;
    out[2] = (uint8_t) ((uint16_t) x_mm & 0xFFU);
    out[3] = (uint8_t) (((uint16_t) x_mm >> 8U) & 0xFFU);
    out[4] = (uint8_t) ((uint16_t) err_mm & 0xFFU);
    out[5] = (uint8_t) (((uint16_t) err_mm >> 8U) & 0xFFU);
    out[6] = score;
    out[7] = UL_ChecksumSum8(&out[1], 6U);
    out[8] = VISION_FRAME_TAIL;
}

int main(void)
{
    Vision_Device_t dev;
    Vision_ParserInit(&dev);

    /* 坏帧中间嵌入下一帧完整报文：验证滑窗重同步不会漏帧。 */
    uint8_t stream[13];
    stream[0] = VISION_FRAME_HEADER;
    stream[1] = 0xFFU;
    stream[2] = 0x12U;
    stream[3] = 0x34U;
    BuildFrame(&stream[4], 1U, -125, 35, 92U);

    Vision_FeedBytes(&dev, stream, sizeof(stream), 100U);
    assert(dev.invalid_frames == 1U);
    assert(dev.valid_frames == 1U);

    Vision_Data_t latest = {0};
    assert(Vision_GetLatest(&dev, 150U, 100U, &latest));
    assert(latest.target_valid);
    assert(latest.x_mm == -125);
    assert(latest.error_mm == 35);
    assert(latest.score == 92U);

    /* 超时后返回 false。 */
    assert(!Vision_GetLatest(&dev, 250U, 100U, &latest));
    return 0;
}
