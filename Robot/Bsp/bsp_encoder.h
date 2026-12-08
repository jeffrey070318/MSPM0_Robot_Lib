/**
 * @file bsp_encoder.h
 * @brief 静态对象池四倍频编码器驱动，自动挂接 BSP GPIO 边沿中断回调。
 */
#ifndef BSP_ENCODER_H
#define BSP_ENCODER_H

#include "bsp_gpio.h"

#define BSP_ENCODER_MAX_INSTANCES 4U

typedef struct {
    BSP_Pin_t phase_a;
    BSP_Pin_t phase_b;
    bool reverse;
} BSP_EncoderConfig_t;

typedef struct {
    BSP_Gpio_t *gpio_a;
    BSP_Gpio_t *gpio_b;
    volatile int32_t total_count;
    volatile uint32_t invalid_transitions;
    volatile uint8_t last_state;
    int32_t last_sample_count;
    int16_t delta_count;
    bool reverse;
    bool in_use;
} BSP_Encoder_t;

BSP_Encoder_t *BSP_Encoder_Register(const BSP_EncoderConfig_t *config);
void BSP_Encoder_Unregister(BSP_Encoder_t *enc);
void BSP_Encoder_Reset(BSP_Encoder_t *enc);
void BSP_Encoder_SetReverse(BSP_Encoder_t *enc, bool reverse);

/* 采样本周期相对脉冲增量（counts），用于控制周期测速。 */
int16_t BSP_Encoder_SampleDelta(BSP_Encoder_t *enc);
int32_t BSP_Encoder_GetTotal(const BSP_Encoder_t *enc);
int16_t BSP_Encoder_GetLastDelta(const BSP_Encoder_t *enc);
uint32_t BSP_Encoder_GetInvalidCount(const BSP_Encoder_t *enc);

#endif
