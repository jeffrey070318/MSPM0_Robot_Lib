/**
 * @file bsp_gpio.c
 * @brief 静态池 GPIO 驱动实现（零动态分配，支持反注册回收槽位）。
 */
#include "bsp_gpio.h"

#include <string.h>

static BSP_Gpio_t g_gpio_pool[BSP_GPIO_MAX_INSTANCES];

static bool GpioIsSinglePin(uint32_t mask)
{
    return (mask != 0U) && ((mask & (mask - 1U)) == 0U);
}

BSP_Gpio_t *BSP_Gpio_Register(const BSP_GpioConfig_t *config)
{
    if ((config == NULL) || (config->pin.port == NULL) ||
        !GpioIsSinglePin(config->pin.mask)) {
        return NULL;
    }

    uint32_t primask = BSP_EnterCritical();
    BSP_Gpio_t *free_slot = NULL;
    for (uint8_t i = 0U; i < BSP_GPIO_MAX_INSTANCES; ++i) {
        if (g_gpio_pool[i].in_use) {
            if ((g_gpio_pool[i].port == config->pin.port) &&
                (g_gpio_pool[i].pin_mask == config->pin.mask)) {
                BSP_ExitCritical(primask);
                return NULL;
            }
        } else if (free_slot == NULL) {
            free_slot = &g_gpio_pool[i];
        }
    }

    if (free_slot == NULL) {
        BSP_ExitCritical(primask);
        return NULL;
    }

    free_slot->port = config->pin.port;
    free_slot->pin_mask = config->pin.mask;
    free_slot->irq_callback = config->irq_callback;
    free_slot->irq_context = config->irq_context;
    free_slot->in_use = true;
    BSP_ExitCritical(primask);
    return free_slot;
}

void BSP_Gpio_Unregister(BSP_Gpio_t *gpio)
{
    if (gpio == NULL) {
        return;
    }

    uint32_t primask = BSP_EnterCritical();
    memset(gpio, 0, sizeof(*gpio));
    BSP_ExitCritical(primask);
}

void BSP_Gpio_Set(BSP_Gpio_t *gpio)
{
    if ((gpio != NULL) && gpio->in_use && (gpio->port != NULL)) {
        DL_GPIO_setPins(gpio->port, gpio->pin_mask);
    }
}

void BSP_Gpio_Reset(BSP_Gpio_t *gpio)
{
    if ((gpio != NULL) && gpio->in_use && (gpio->port != NULL)) {
        DL_GPIO_clearPins(gpio->port, gpio->pin_mask);
    }
}

void BSP_Gpio_Write(BSP_Gpio_t *gpio, BSP_PinLevel_e level)
{
    if (level == BSP_PIN_HIGH) {
        BSP_Gpio_Set(gpio);
    } else {
        BSP_Gpio_Reset(gpio);
    }
}

void BSP_Gpio_Toggle(BSP_Gpio_t *gpio)
{
    if ((gpio != NULL) && gpio->in_use && (gpio->port != NULL)) {
        DL_GPIO_togglePins(gpio->port, gpio->pin_mask);
    }
}

BSP_PinLevel_e BSP_Gpio_Read(const BSP_Gpio_t *gpio)
{
    if ((gpio == NULL) || !gpio->in_use || (gpio->port == NULL)) {
        return BSP_PIN_LOW;
    }
    return (DL_GPIO_readPins(gpio->port, gpio->pin_mask) != 0U)
        ? BSP_PIN_HIGH
        : BSP_PIN_LOW;
}

uint32_t BSP_Gpio_PinMaskFromIidx(uint32_t iidx)
{
    if ((iidx < (uint32_t) DL_GPIO_IIDX_DIO0) ||
        (iidx > (uint32_t) DL_GPIO_IIDX_DIO31)) {
        return 0U;
    }
    return 1UL << (iidx - (uint32_t) DL_GPIO_IIDX_DIO0);
}

void BSP_Gpio_DispatchIrq(GPIO_Regs *port, uint32_t pin_mask)
{
    if ((port == NULL) || (pin_mask == 0U)) {
        return;
    }

    for (uint8_t i = 0U; i < BSP_GPIO_MAX_INSTANCES; ++i) {
        BSP_Gpio_t *gpio = &g_gpio_pool[i];
        if (gpio->in_use && (gpio->port == port) &&
            (gpio->pin_mask == pin_mask)) {
            if (gpio->irq_callback != NULL) {
                gpio->irq_callback(gpio, gpio->irq_context);
            }
            return;
        }
    }
}
