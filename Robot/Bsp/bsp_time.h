/**
 * @file bsp_time.h
 * @brief 裸机硬件单调时基（SysTick 1 ms + 无锁双读 64 位 1 us 分辨率）。
 */
#ifndef BSP_TIME_H
#define BSP_TIME_H

#include <stdint.h>

void BSP_Time_Init(uint32_t cpu_freq_hz);
void BSP_Time_OnSysTick(void);

uint32_t BSP_Time_GetMs(void);
/* 无锁 64 位单调微秒计数（免关中断，不会引发编码器等高频中断抖动）。 */
uint64_t BSP_Time_GetUs64(void);
uint32_t BSP_Time_GetUs(void);
float BSP_Time_GetDeltaS(uint32_t *last_us);

/* 微秒/毫秒忙等延时，仅限初始化或极短传感稳定等待，禁止在实时环长阻塞。 */
void BSP_Time_DelayUs(uint32_t us);
void BSP_Time_DelayMs(uint32_t ms);

#endif
