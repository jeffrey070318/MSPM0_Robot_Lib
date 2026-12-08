/**
 * @file bsp_gpio.h
 * @brief 静态对象池 GPIO 封装与端口级边沿中断分发。
 */
#ifndef BSP_GPIO_H
#define BSP_GPIO_H

#include "bsp_board.h"

#ifdef __MSPM0G3519__
#define BSP_GPIO_MAX_INSTANCES 40U
#else
#define BSP_GPIO_MAX_INSTANCES 24U
#endif

typedef struct BSP_Gpio BSP_Gpio_t;
typedef void (*BSP_GpioIrqCallback_t)(BSP_Gpio_t *gpio, void *context);

struct BSP_Gpio {
    GPIO_Regs *port;
    uint32_t pin_mask;
    BSP_GpioIrqCallback_t irq_callback;
    void *irq_context;
    bool in_use;
};

typedef struct {
    BSP_Pin_t pin;
    BSP_GpioIrqCallback_t irq_callback;
    void *irq_context;
} BSP_GpioConfig_t;

/* 登记单个 GPIO 引脚（要求单 bit 掩码且未重复登记）；池满或参数无效返回 NULL。 */
BSP_Gpio_t *BSP_Gpio_Register(const BSP_GpioConfig_t *config);
void BSP_Gpio_Unregister(BSP_Gpio_t *gpio);

void BSP_Gpio_Set(BSP_Gpio_t *gpio);
void BSP_Gpio_Reset(BSP_Gpio_t *gpio);
void BSP_Gpio_Write(BSP_Gpio_t *gpio, BSP_PinLevel_e level);
void BSP_Gpio_Toggle(BSP_Gpio_t *gpio);
BSP_PinLevel_e BSP_Gpio_Read(const BSP_Gpio_t *gpio);

/* 中断服务入口调用：根据端口与中断索引派发给已登记的回调。 */
uint32_t BSP_Gpio_PinMaskFromIidx(uint32_t iidx);
void BSP_Gpio_DispatchIrq(GPIO_Regs *port, uint32_t pin_mask);

#endif
