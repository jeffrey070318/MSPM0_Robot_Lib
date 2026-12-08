/**
 * @file electromagnet.h
 * @brief 开关量电磁铁控制。
 */
#ifndef DEVICE_ELECTROMAGNET_H
#define DEVICE_ELECTROMAGNET_H

#include "bsp_gpio.h"

typedef struct {
    BSP_Gpio_t *gpio;
    BSP_PinLevel_e active_level;
    bool initialized;
} Electromagnet_Device_t;

bool Electromagnet_Init(Electromagnet_Device_t *dev, BSP_Pin_t pin,
    BSP_PinLevel_e active_level);
void Electromagnet_Deinit(Electromagnet_Device_t *dev);
void Electromagnet_On(Electromagnet_Device_t *dev);
void Electromagnet_Off(Electromagnet_Device_t *dev);

#endif
