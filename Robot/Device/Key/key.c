/**
 * @file key.c
 * @brief 软件消抖与短按/长按按键实现。
 */
#include "key.h"

#include <string.h>

bool Key_Init(Key_Device_t *key, BSP_Pin_t pin, BSP_PinLevel_e active_level,
    uint16_t debounce_ms, uint16_t long_press_ms)
{
    if (key == NULL) {
        return false;
    }

    memset(key, 0, sizeof(*key));
    BSP_GpioConfig_t cfg = {.pin = pin};
    key->gpio = BSP_Gpio_Register(&cfg);
    if (key->gpio == NULL) {
        return false;
    }

    key->active_level = active_level;
    key->debounce_ms = (debounce_ms == 0U) ? 20U : debounce_ms;
    key->long_press_ms = (long_press_ms == 0U) ? 800U : long_press_ms;
    key->initialized = true;
    return true;
}

void Key_Deinit(Key_Device_t *key)
{
    if ((key == NULL) || !key->initialized) {
        return;
    }
    BSP_Gpio_Unregister(key->gpio);
    memset(key, 0, sizeof(*key));
}

Key_Event_e Key_Update(Key_Device_t *key, uint16_t dt_ms)
{
    if ((key == NULL) || !key->initialized || (dt_ms == 0U)) {
        return KEY_EVENT_NONE;
    }

    bool pressed = (BSP_Gpio_Read(key->gpio) == key->active_level);
    if (pressed != key->raw_pressed) {
        key->raw_pressed = pressed;
        key->stable_ms = 0U;
    } else if (key->stable_ms < key->debounce_ms) {
        uint32_t next = (uint32_t) key->stable_ms + dt_ms;
        key->stable_ms = (next > key->debounce_ms) ? key->debounce_ms : (uint16_t) next;
    }

    if (key->stable_ms < key->debounce_ms) {
        return KEY_EVENT_NONE;
    }

    /* 稳定按下：计时并判定长按；稳定抬起：未触发长按则报告短按。 */
    if (key->raw_pressed) {
        if (!key->debounced_pressed) {
            key->debounced_pressed = true;
            key->hold_ms = 0U;
            key->long_press_reported = false;
        } else if (!key->long_press_reported) {
            uint32_t next_hold = (uint32_t) key->hold_ms + dt_ms;
            key->hold_ms = (next_hold > 65535U) ? 65535U : (uint16_t) next_hold;
            if (key->hold_ms >= key->long_press_ms) {
                key->long_press_reported = true;
                return KEY_EVENT_LONG_PRESS;
            }
        }
    } else if (key->debounced_pressed) {
        key->debounced_pressed = false;
        if (!key->long_press_reported) {
            return KEY_EVENT_SHORT_PRESS;
        }
    }

    return KEY_EVENT_NONE;
}

bool Key_IsPressed(const Key_Device_t *key)
{
    return (key != NULL) && key->initialized && key->debounced_pressed;
}
