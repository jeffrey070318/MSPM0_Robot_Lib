/**
 * @file led.h
 * @brief 极性可配的 LED 指示灯设备。
 */
#ifndef DEVICE_LED_H
#define DEVICE_LED_H

#include "bsp_gpio.h"

typedef struct {
    BSP_Gpio_t *gpio;
    BSP_PinLevel_e active_level;
    bool state_on;
    bool initialized;
} Led_Device_t;

bool Led_Init(Led_Device_t *led, BSP_Pin_t pin, BSP_PinLevel_e active_level);
void Led_Deinit(Led_Device_t *led);
void Led_On(Led_Device_t *led);
void Led_Off(Led_Device_t *led);
void Led_Set(Led_Device_t *led, bool on);
void Led_Toggle(Led_Device_t *led);

#endif
