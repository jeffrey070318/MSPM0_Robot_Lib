/**
 * @file gray_sensor.c
 * @brief 8 路多路复用灰度传感器实现（使用真实微秒延时并保证注册失败零泄漏）。
 */
#include "gray_sensor.h"

#include <string.h>

#include "bsp_time.h"

#define GRAY_SENSOR_DEFAULT_SETTLE_US 5U

static void GrayWriteAddress(GraySensor_Device_t *dev, uint8_t ch)
{
    for (uint8_t bit = 0U; bit < 3U; ++bit) {
        BSP_Gpio_Write(dev->addr_gpio[bit],
            ((ch & (1U << bit)) != 0U) ? BSP_PIN_HIGH : BSP_PIN_LOW);
    }
}

static float GrayChannelWeight(const GraySensor_Device_t *dev, uint8_t ch)
{
    static const float k_weights[GRAY_SENSOR_CHANNEL_COUNT] = {
        -0.70f, -0.50f, -0.30f, -0.10f,
         0.10f,  0.30f,  0.50f,  0.70f,
    };
    uint8_t idx = (dev->order == GRAY_ORDER_CH1_RIGHT)
        ? (uint8_t) (GRAY_SENSOR_CHANNEL_COUNT - 1U - ch)
        : ch;
    return k_weights[idx];
}

bool GraySensor_Init(GraySensor_Device_t *dev, const GraySensor_Config_t *config)
{
    if ((dev == NULL) || (config == NULL)) {
        return false;
    }

    memset(dev, 0, sizeof(*dev));
    const BSP_Pin_t addr_pins[3] = {config->ad0, config->ad1, config->ad2};
    for (uint8_t i = 0U; i < 3U; ++i) {
        BSP_GpioConfig_t gcfg = {.pin = addr_pins[i]};
        dev->addr_gpio[i] = BSP_Gpio_Register(&gcfg);
        if (dev->addr_gpio[i] == NULL) {
            for (uint8_t j = 0U; j < i; ++j) {
                BSP_Gpio_Unregister(dev->addr_gpio[j]);
            }
            memset(dev, 0, sizeof(*dev));
            return false;
        }
    }

    BSP_GpioConfig_t out_cfg = {.pin = config->out};
    dev->out_gpio = BSP_Gpio_Register(&out_cfg);
    if (dev->out_gpio == NULL) {
        for (uint8_t j = 0U; j < 3U; ++j) {
            BSP_Gpio_Unregister(dev->addr_gpio[j]);
        }
        memset(dev, 0, sizeof(*dev));
        return false;
    }

    dev->active_level = config->active_level;
    dev->order = config->order;
    dev->settle_us = (config->settle_us == 0U)
        ? GRAY_SENSOR_DEFAULT_SETTLE_US
        : config->settle_us;
    dev->initialized = true;
    GrayWriteAddress(dev, 0U);
    return true;
}

void GraySensor_Deinit(GraySensor_Device_t *dev)
{
    if ((dev == NULL) || !dev->initialized) {
        return;
    }
    BSP_Gpio_Unregister(dev->out_gpio);
    for (uint8_t i = 0U; i < 3U; ++i) {
        BSP_Gpio_Unregister(dev->addr_gpio[i]);
    }
    memset(dev, 0, sizeof(*dev));
}

BSP_Status_e GraySensor_Update(GraySensor_Device_t *dev)
{
    if ((dev == NULL) || !dev->initialized) {
        return BSP_INVALID_ARG;
    }

    GraySensor_Sample_t next = {0};
    for (uint8_t ch = 0U; ch < GRAY_SENSOR_CHANNEL_COUNT; ++ch) {
        GrayWriteAddress(dev, ch);
        BSP_Time_DelayUs(dev->settle_us);

        uint8_t active = (BSP_Gpio_Read(dev->out_gpio) == dev->active_level)
            ? 1U
            : 0U;
        next.channel[ch] = active;
        if (active != 0U) {
            next.raw_bits |= (uint8_t) (1U << ch);
            next.active_count++;
            next.offset += GrayChannelWeight(dev, ch);
        }
    }

    if (next.active_count > 0U) {
        next.offset /= (float) next.active_count;
    }
    next.line_lost = (next.active_count == 0U);
    next.all_active = (next.active_count == GRAY_SENSOR_CHANNEL_COUNT);
    dev->sample = next;
    return BSP_OK;
}
