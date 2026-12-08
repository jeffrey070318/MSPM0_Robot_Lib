/**
 * @file photoelectric.c
 * @brief 光电开关输入实现。
 */
#include "photoelectric.h"

#include <string.h>

bool Photoelectric_Init(Photoelectric_Device_t *dev, BSP_Pin_t pin,
    BSP_PinLevel_e active_level)
{
    if (dev == NULL) {
        return false;
    }
    memset(dev, 0, sizeof(*dev));
    BSP_GpioConfig_t cfg = {.pin = pin};
    dev->gpio = BSP_Gpio_Register(&cfg);
    if (dev->gpio == NULL) {
        return false;
    }
    dev->active_level = active_level;
    dev->initialized = true;
    return true;
}

void Photoelectric_Deinit(Photoelectric_Device_t *dev)
{
    if ((dev == NULL) || !dev->initialized) {
        return;
    }
    BSP_Gpio_Unregister(dev->gpio);
    memset(dev, 0, sizeof(*dev));
}

bool Photoelectric_IsTriggered(const Photoelectric_Device_t *dev)
{
    return (dev != NULL) && dev->initialized &&
           (BSP_Gpio_Read(dev->gpio) == dev->active_level);
}
