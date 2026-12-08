/**
 * @file vision.h
 * @brief 串口视觉定长帧解析器（9 字节协议，支持错帧滑窗重同步与 Daemon 在线监控）。
 */
#ifndef DEVICE_VISION_H
#define DEVICE_VISION_H

#include "daemon.h"

#ifndef BSP_HOST_TEST
#include "bsp_usart.h"
#endif

#define VISION_FRAME_HEADER 0xAAU
#define VISION_FRAME_TAIL   0x55U
#define VISION_FRAME_SIZE   9U

typedef struct {
    int16_t x_mm;
    int16_t error_mm;
    uint8_t score;
    bool target_valid;
    uint32_t received_ms;
} Vision_Data_t;

typedef struct {
#ifndef BSP_HOST_TEST
    BSP_Usart_t *usart;
#endif
    DaemonInstance_t *daemon;
    Vision_Data_t latest;
    uint8_t frame[VISION_FRAME_SIZE];
    uint8_t frame_index;
    bool has_latest;
    bool initialized;
    uint32_t rx_bytes;
    uint32_t valid_frames;
    uint32_t invalid_frames;
} Vision_Device_t;

/* 仅初始化纯协议解析状态（不绑定硬件串口，便于主机测试与自定义输入）。 */
void Vision_ParserInit(Vision_Device_t *dev);
void Vision_FeedBytes(
    Vision_Device_t *dev, const uint8_t *bytes, uint16_t len, uint32_t now_ms);

#ifndef BSP_HOST_TEST
/* 绑定板级硬件串口并登记看门狗（offline_ticks == 0 时不登记 Daemon）。 */
bool Vision_Init(
    Vision_Device_t *dev, BSP_UartId_e uart_id, uint16_t offline_ticks);
void Vision_Deinit(Vision_Device_t *dev);
BSP_Status_e Vision_Poll(Vision_Device_t *dev, uint32_t now_ms);
#endif

bool Vision_GetLatest(const Vision_Device_t *dev, uint32_t now_ms,
    uint32_t timeout_ms, Vision_Data_t *out);
bool Vision_IsOnline(const Vision_Device_t *dev);

#endif
