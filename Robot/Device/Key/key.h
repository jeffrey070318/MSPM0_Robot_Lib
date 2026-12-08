/**
 * @file key.h
 * @brief 带软件消抖与短按/长按边沿判定的按键设备。
 */
#ifndef DEVICE_KEY_H
#define DEVICE_KEY_H

#include "bsp_gpio.h"

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_SHORT_PRESS,
    KEY_EVENT_LONG_PRESS,
} Key_Event_e;

typedef struct {
    BSP_Gpio_t *gpio;
    BSP_PinLevel_e active_level;
    uint16_t debounce_ms;
    uint16_t long_press_ms;
    bool raw_pressed;
    bool debounced_pressed;
    bool long_press_reported;
    uint16_t stable_ms;
    uint16_t hold_ms;
    bool initialized;
} Key_Device_t;

bool Key_Init(Key_Device_t *key, BSP_Pin_t pin, BSP_PinLevel_e active_level,
    uint16_t debounce_ms, uint16_t long_press_ms);
void Key_Deinit(Key_Device_t *key);

/* 按固定周期（如 10 ms）更新消抖状态，返回本拍触发的边沿事件。 */
Key_Event_e Key_Update(Key_Device_t *key, uint16_t dt_ms);
bool Key_IsPressed(const Key_Device_t *key);

#endif
