/**
 * @file photoelectric.h
 * @brief 开关量光电传感器输入。
 */
#ifndef DEVICE_PHOTOELECTRIC_H
#define DEVICE_PHOTOELECTRIC_H

#include "bsp_gpio.h"

typedef struct {
    BSP_Gpio_t *gpio;
    BSP_PinLevel_e active_level;
    bool initialized;
} Photoelectric_Device_t;

bool Photoelectric_Init(Photoelectric_Device_t *dev, BSP_Pin_t pin,
    BSP_PinLevel_e active_level);
void Photoelectric_Deinit(Photoelectric_Device_t *dev);
bool Photoelectric_IsTriggered(const Photoelectric_Device_t *dev);

#endif
