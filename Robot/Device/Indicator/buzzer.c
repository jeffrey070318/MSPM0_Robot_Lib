/**
 * @file buzzer.c
 * @brief 非阻塞有源蜂鸣器实现。
 */
#include "buzzer.h"

#include <string.h>

static void BuzzerApply(Buzzer_Device_t *b, bool on)
{
    b->output_on = on;
    BSP_PinLevel_e level = on
        ? b->active_level
        : (b->active_level == BSP_PIN_HIGH ? BSP_PIN_LOW : BSP_PIN_HIGH);
    BSP_Gpio_Write(b->gpio, level);
}

bool Buzzer_Init(
    Buzzer_Device_t *buzzer, BSP_Pin_t pin, BSP_PinLevel_e active_level)
{
    if (buzzer == NULL) {
        return false;
    }
    memset(buzzer, 0, sizeof(*buzzer));
    BSP_GpioConfig_t cfg = {.pin = pin};
    buzzer->gpio = BSP_Gpio_Register(&cfg);
    if (buzzer->gpio == NULL) {
        return false;
    }
    buzzer->active_level = active_level;
    buzzer->initialized = true;
    Buzzer_Off(buzzer);
    return true;
}

void Buzzer_Deinit(Buzzer_Device_t *buzzer)
{
    if ((buzzer == NULL) || !buzzer->initialized) {
        return;
    }
    Buzzer_Off(buzzer);
    BSP_Gpio_Unregister(buzzer->gpio);
    memset(buzzer, 0, sizeof(*buzzer));
}

void Buzzer_On(Buzzer_Device_t *buzzer)
{
    if ((buzzer == NULL) || !buzzer->initialized) {
        return;
    }
    buzzer->remaining_beeps = 0U;
    BuzzerApply(buzzer, true);
}

void Buzzer_Off(Buzzer_Device_t *buzzer)
{
    if ((buzzer == NULL) || !buzzer->initialized) {
        return;
    }
    buzzer->remaining_beeps = 0U;
    buzzer->elapsed_ms = 0U;
    BuzzerApply(buzzer, false);
}

void Buzzer_StartPattern(
    Buzzer_Device_t *buzzer, uint16_t on_ms, uint16_t off_ms, uint8_t count)
{
    if ((buzzer == NULL) || !buzzer->initialized || (on_ms == 0U) ||
        (count == 0U)) {
        Buzzer_Off(buzzer);
        return;
    }
    buzzer->on_ms = on_ms;
    buzzer->off_ms = off_ms;
    buzzer->remaining_beeps = count;
    buzzer->elapsed_ms = 0U;
    BuzzerApply(buzzer, true);
}

void Buzzer_Update(Buzzer_Device_t *buzzer, uint16_t dt_ms)
{
    if ((buzzer == NULL) || !buzzer->initialized ||
        (buzzer->remaining_beeps == 0U) || (dt_ms == 0U)) {
        return;
    }

    uint32_t next = (uint32_t) buzzer->elapsed_ms + dt_ms;
    buzzer->elapsed_ms = (next > 65535U) ? 65535U : (uint16_t) next;

    if (buzzer->output_on) {
        if (buzzer->elapsed_ms >= buzzer->on_ms) {
            buzzer->elapsed_ms = 0U;
            BuzzerApply(buzzer, false);
            if (buzzer->remaining_beeps != 0xFFU) {
                buzzer->remaining_beeps--;
            }
        }
    } else if (buzzer->elapsed_ms >= buzzer->off_ms) {
        buzzer->elapsed_ms = 0U;
        BuzzerApply(buzzer, true);
    }
}
