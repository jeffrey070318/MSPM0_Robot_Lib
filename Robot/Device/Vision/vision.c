/**
 * @file vision.c
 * @brief 9 字节视觉协议解析实现（修复错帧后漏同步中间帧头的问题）。
 */
#include "vision.h"

#include <string.h>

#include "user_lib.h"

#define VISION_POLL_CHUNK 32U

static bool VisionFrameValid(const uint8_t *f)
{
    if ((f[0] != VISION_FRAME_HEADER) || (f[8] != VISION_FRAME_TAIL) ||
        (f[1] > 1U) || (f[6] > 100U)) {
        return false;
    }
    return UL_ChecksumSum8(&f[1], 6U) == f[7];
}

static int16_t VisionReadI16LE(const uint8_t *p)
{
    uint16_t raw = (uint16_t) p[0] | ((uint16_t) p[1] << 8U);
    return (int16_t) raw;
}

static void VisionAcceptFrame(Vision_Device_t *dev, uint32_t now_ms)
{
    bool valid = (dev->frame[1] == 1U);
    dev->latest.target_valid = valid;
    dev->latest.received_ms = now_ms;
    if (valid) {
        dev->latest.x_mm = VisionReadI16LE(&dev->frame[2]);
        dev->latest.error_mm = VisionReadI16LE(&dev->frame[4]);
        dev->latest.score = dev->frame[6];
    } else {
        dev->latest.x_mm = 0;
        dev->latest.error_mm = 0;
        dev->latest.score = 0U;
    }
    dev->has_latest = true;
    dev->valid_frames++;
    Daemon_Reload(dev->daemon);
}

static void VisionResyncAfterInvalid(Vision_Device_t *dev)
{
    /* 在 frame[1..SIZE-1] 中寻找下一个可能的帧头并前移，避免丢失紧邻的合法帧。 */
    for (uint8_t pos = 1U; pos < VISION_FRAME_SIZE; ++pos) {
        if (dev->frame[pos] == VISION_FRAME_HEADER) {
            uint8_t remain = (uint8_t) (VISION_FRAME_SIZE - pos);
            memmove(dev->frame, &dev->frame[pos], remain);
            dev->frame_index = remain;
            return;
        }
    }
    dev->frame_index = 0U;
}

static void VisionConsumeByte(Vision_Device_t *dev, uint8_t byte, uint32_t now_ms)
{
    if (dev->frame_index == 0U) {
        if (byte == VISION_FRAME_HEADER) {
            dev->frame[0] = byte;
            dev->frame_index = 1U;
        }
        return;
    }

    dev->frame[dev->frame_index++] = byte;
    if (dev->frame_index < VISION_FRAME_SIZE) {
        return;
    }

    if (VisionFrameValid(dev->frame)) {
        VisionAcceptFrame(dev, now_ms);
        dev->frame_index = 0U;
    } else {
        dev->invalid_frames++;
        VisionResyncAfterInvalid(dev);
    }
}

void Vision_ParserInit(Vision_Device_t *dev)
{
    if (dev == NULL) {
        return;
    }
    memset(dev, 0, sizeof(*dev));
    dev->initialized = true;
}

void Vision_FeedBytes(
    Vision_Device_t *dev, const uint8_t *bytes, uint16_t len, uint32_t now_ms)
{
    if ((dev == NULL) || !dev->initialized || (bytes == NULL) || (len == 0U)) {
        return;
    }
    dev->rx_bytes += len;
    for (uint16_t i = 0U; i < len; ++i) {
        VisionConsumeByte(dev, bytes[i], now_ms);
    }
}

#ifndef BSP_HOST_TEST
bool Vision_Init(
    Vision_Device_t *dev, BSP_UartId_e uart_id, uint16_t offline_ticks)
{
    if (dev == NULL) {
        return false;
    }
    Vision_ParserInit(dev);

    BSP_Usart_t *existing = BSP_Usart_Get(uart_id);
    if (existing != NULL) {
        dev->usart = existing;
    } else {
        BSP_UsartConfig_t cfg = {
            .id = uart_id,
            .rx_chunk_size = 18U,
        };
        dev->usart = BSP_Usart_Register(&cfg);
    }
    if (dev->usart == NULL) {
        dev->initialized = false;
        return false;
    }

    if (offline_ticks > 0U) {
        DaemonConfig_t dcfg = {
            .reload_count = offline_ticks,
            .init_count = 0U,
            .callback = NULL,
            .owner_id = dev,
        };
        dev->daemon = Daemon_Register(&dcfg);
    }
    return true;
}

void Vision_Deinit(Vision_Device_t *dev)
{
    if (dev != NULL) {
        memset(dev, 0, sizeof(*dev));
    }
}

BSP_Status_e Vision_Poll(Vision_Device_t *dev, uint32_t now_ms)
{
    if ((dev == NULL) || !dev->initialized || (dev->usart == NULL)) {
        return BSP_INVALID_ARG;
    }

    uint8_t buf[VISION_POLL_CHUNK];
    for (;;) {
        uint16_t n = BSP_Usart_Read(dev->usart, buf, (uint16_t) sizeof(buf));
        if (n == 0U) {
            return BSP_OK;
        }
        Vision_FeedBytes(dev, buf, n, now_ms);
        if (n < (uint16_t) sizeof(buf)) {
            return BSP_OK;
        }
    }
}
#endif

bool Vision_GetLatest(const Vision_Device_t *dev, uint32_t now_ms,
    uint32_t timeout_ms, Vision_Data_t *out)
{
    if ((dev == NULL) || (out == NULL) || !dev->initialized ||
        !dev->has_latest ||
        ((uint32_t) (now_ms - dev->latest.received_ms) > timeout_ms)) {
        return false;
    }
    *out = dev->latest;
    return true;
}

bool Vision_IsOnline(const Vision_Device_t *dev)
{
    if ((dev == NULL) || !dev->initialized) {
        return false;
    }
    return (dev->daemon != NULL) ? Daemon_IsOnline(dev->daemon) : dev->has_latest;
}
