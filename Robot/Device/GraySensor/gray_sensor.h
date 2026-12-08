/**
 * @file gray_sensor.h
 * @brief 8 路多路复用数字灰度循迹传感器驱动（静态零分配、失败完整回滚 GPIO）。
 */
#ifndef DEVICE_GRAY_SENSOR_H
#define DEVICE_GRAY_SENSOR_H

#include "bsp_gpio.h"

#define GRAY_SENSOR_CHANNEL_COUNT 8U

typedef enum {
    GRAY_ORDER_CH1_LEFT = 0,
    GRAY_ORDER_CH1_RIGHT,
} GraySensor_Order_e;

typedef struct {
    BSP_Pin_t ad0;
    BSP_Pin_t ad1;
    BSP_Pin_t ad2;
    BSP_Pin_t out;
    BSP_PinLevel_e active_level;
    GraySensor_Order_e order;
    uint16_t settle_us; /* 多路选通切换后稳定等待时间（us），0 默认为 5 us */
} GraySensor_Config_t;

typedef struct {
    uint8_t raw_bits;
    uint8_t active_count;
    float offset; /* 归一化横向偏差 [-0.70, +0.70]，左负右正 */
    bool line_lost;
    bool all_active;
    uint8_t channel[GRAY_SENSOR_CHANNEL_COUNT];
} GraySensor_Sample_t;

typedef struct {
    BSP_Gpio_t *addr_gpio[3];
    BSP_Gpio_t *out_gpio;
    BSP_PinLevel_e active_level;
    GraySensor_Order_e order;
    uint16_t settle_us;
    GraySensor_Sample_t sample;
    bool initialized;
} GraySensor_Device_t;

bool GraySensor_Init(GraySensor_Device_t *dev, const GraySensor_Config_t *config);
void GraySensor_Deinit(GraySensor_Device_t *dev);
BSP_Status_e GraySensor_Update(GraySensor_Device_t *dev);

#endif
