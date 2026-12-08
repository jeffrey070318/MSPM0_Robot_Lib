/**
 * @file electromagnet.c
 * @brief 开关量电磁铁控制实现。
 */
#include "electromagnet.h"

#include <string.h>

bool Electromagnet_Init(Electromagnet_Device_t *dev, BSP_Pin_t pin,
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
    Electromagnet_Off(dev);
    return true;
}

void Electromagnet_Deinit(Electromagnet_Device_t *dev)
{
    if ((dev == NULL) || !dev->initialized) {
        return;
    }
    Electromagnet_Off(dev);
    BSP_Gpio_Unregister(dev->gpio);
    memset(dev, 0, sizeof(*dev));
}

void Electromagnet_On(Electromagnet_Device_t *dev)
{
    if ((dev != NULL) && dev->initialized) {
        BSP_Gpio_Write(dev->gpio, dev->active_level);
    }
}

void Electromagnet_Off(Electromagnet_Device_t *dev)
{
    if ((dev != NULL) && dev->initialized) {
        BSP_PinLevel_e idle =
            (dev->active_level == BSP_PIN_HIGH) ? BSP_PIN_LOW : BSP_PIN_HIGH;
        BSP_Gpio_Write(dev->gpio, idle);
    }
}
