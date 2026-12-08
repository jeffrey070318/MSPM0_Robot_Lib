/**
 * @file bsp_time.c
 * @brief Cortex-M0+ 无锁双读 64 位微秒时基实现。
 */
#include "bsp_time.h"

#include "bsp_def.h"

static volatile uint32_t g_time_ms;
static uint32_t g_ticks_per_us = 80U;
static uint32_t g_ticks_per_ms = 80000U;

void BSP_Time_Init(uint32_t cpu_freq_hz)
{
    if (cpu_freq_hz < 1000000U) {
        cpu_freq_hz = CPUCLK_FREQ;
    }

    uint32_t primask = BSP_EnterCritical();
    g_time_ms = 0U;
    g_ticks_per_us = cpu_freq_hz / 1000000U;
    g_ticks_per_ms = cpu_freq_hz / 1000U;
    if (g_ticks_per_us == 0U) {
        g_ticks_per_us = 1U;
    }

    SysTick->CTRL = 0U;
    SysTick->LOAD = g_ticks_per_ms - 1U;
    SysTick->VAL = 0U;
    NVIC_SetPriority(SysTick_IRQn, 0U);
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk |
                    SysTick_CTRL_ENABLE_Msk;
    BSP_ExitCritical(primask);
}

void BSP_Time_OnSysTick(void)
{
    g_time_ms++;
}

uint32_t BSP_Time_GetMs(void)
{
    return g_time_ms;
}

uint64_t BSP_Time_GetUs64(void)
{
    /* 无锁双读：利用 tick_new - tick_old 为 0/1 精确捕捉 SysTick 重载边界，免关全局中断。 */
    const uint32_t reload = g_ticks_per_ms - 1U;
    for (;;) {
        uint32_t tick_old = g_time_ms;
        uint32_t val_old = SysTick->VAL;
        uint32_t tick_new = g_time_ms;
        uint32_t val_new = SysTick->VAL;
        uint32_t diff = tick_new - tick_old;

        if (diff == 0U) {
            if (val_new <= val_old) {
                return (uint64_t) tick_new * 1000ULL +
                       (uint64_t) ((reload - val_old) / g_ticks_per_us);
            }
            /* VAL 刚翻转但 SysTick_Handler 尚未执行，重试一次即可对齐。 */
            continue;
        }
        if (diff == 1U) {
            return (uint64_t) tick_new * 1000ULL +
                   (uint64_t) ((reload - val_new) / g_ticks_per_us);
        }
    }
}

uint32_t BSP_Time_GetUs(void)
{
    return (uint32_t) BSP_Time_GetUs64();
}

float BSP_Time_GetDeltaS(uint32_t *last_us)
{
    if (last_us == NULL) {
        return 0.0f;
    }
    uint32_t now_us = BSP_Time_GetUs();
    uint32_t diff_us = now_us - *last_us;
    *last_us = now_us;
    return (float) diff_us * 1.0e-6f;
}

void BSP_Time_DelayUs(uint32_t us)
{
    if (us == 0U) {
        return;
    }
    uint64_t start = BSP_Time_GetUs64();
    while ((BSP_Time_GetUs64() - start) < (uint64_t) us) {
    }
}

void BSP_Time_DelayMs(uint32_t ms)
{
    while (ms > 0U) {
        BSP_Time_DelayUs(1000U);
        ms--;
    }
}
