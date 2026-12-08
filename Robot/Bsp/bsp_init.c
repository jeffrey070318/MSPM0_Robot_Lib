/**
 * @file bsp_init.c
 * @brief 启动硬件 1 ms/1 us 时基并配置 GPIO 组中断优先级。
 */
#include "bsp_init.h"

#include "bsp_def.h"
#include "bsp_time.h"

void BSP_Init(void)
{
    BSP_Time_Init(CPUCLK_FREQ);

    /* GPIOA/B（及 G3519 的 GPIOC）共用 GROUP1 中断，设为次高优先级保障编码器计数。 */
    NVIC_ClearPendingIRQ(GPIOA_INT_IRQn);
    NVIC_ClearPendingIRQ(GPIOB_INT_IRQn);
    NVIC_SetPriority(GPIOA_INT_IRQn, 1U);
    NVIC_SetPriority(GPIOB_INT_IRQn, 1U);
    NVIC_EnableIRQ(GPIOA_INT_IRQn);
    NVIC_EnableIRQ(GPIOB_INT_IRQn);
#ifdef GPIOC_INT_IRQn
    NVIC_ClearPendingIRQ(GPIOC_INT_IRQn);
    NVIC_SetPriority(GPIOC_INT_IRQn, 1U);
    NVIC_EnableIRQ(GPIOC_INT_IRQn);
#endif
}
