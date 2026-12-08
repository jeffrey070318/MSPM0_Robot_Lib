/**
 * @file led.c
 * @brief LED 指示灯实现。
 */
#include "led.h"

#include <string.h>

bool Led_Init(Led_Device_t *led, BSP_Pin_t pin, BSP_PinLevel_e active_level)
{
    if (led == NULL) {
        return false;
    }
    memset(led, 0, sizeof(*led));
    BSP_GpioConfig_t cfg = {.pin = pin};
    led->gpio = BSP_Gpio_Register(&cfg);
    if (led->gpio == NULL) {
        return false;
    }
    led->active_level = active_level;
    led->initialized = true;
    Led_Off(led);
    return true;
}

void Led_Deinit(Led_Device_t *led)
{
    if ((led == NULL) || !led->initialized) {
        return;
    }
    Led_Off(led);
    BSP_Gpio_Unregister(led->gpio);
    memset(led, 0, sizeof(*led));
}

void Led_Set(Led_Device_t *led, bool on)
{
    if ((led == NULL) || !led->initialized) {
        return;
    }
    led->state_on = on;
    BSP_PinLevel_e level = on
        ? led->active_level
        : (led->active_level == BSP_PIN_HIGH ? BSP_PIN_LOW : BSP_PIN_HIGH);
    BSP_Gpio_Write(led->gpio, level);
}

void Led_On(Led_Device_t *led)
{
    Led_Set(led, true);
}

void Led_Off(Led_Device_t *led)
{
    Led_Set(led, false);
}

void Led_Toggle(Led_Device_t *led)
{
    if ((led != NULL) && led->initialized) {
        Led_Set(led, !led->state_on);
    }
}
