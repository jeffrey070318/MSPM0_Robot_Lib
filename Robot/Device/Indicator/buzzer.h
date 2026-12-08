/**
 * @file buzzer.h
 * @brief 极性可配的有源蜂鸣器设备，支持非阻塞节奏鸣叫提示。
 */
#ifndef DEVICE_BUZZER_H
#define DEVICE_BUZZER_H

#include "bsp_gpio.h"

typedef struct {
    BSP_Gpio_t *gpio;
    BSP_PinLevel_e active_level;
    uint16_t on_ms;
    uint16_t off_ms;
    uint16_t elapsed_ms;
    uint8_t remaining_beeps; /* 0xFF 表示持续周期报警，0 表示静音 */
    bool output_on;
    bool initialized;
} Buzzer_Device_t;

bool Buzzer_Init(
    Buzzer_Device_t *buzzer, BSP_Pin_t pin, BSP_PinLevel_e active_level);
void Buzzer_Deinit(Buzzer_Device_t *buzzer);
void Buzzer_On(Buzzer_Device_t *buzzer);
void Buzzer_Off(Buzzer_Device_t *buzzer);

/* 触发有限次鸣叫（count = 0xFF 表示持续周期鸣叫，需显式调用 Buzzer_Off 停止）。 */
void Buzzer_StartPattern(
    Buzzer_Device_t *buzzer, uint16_t on_ms, uint16_t off_ms, uint8_t count);
void Buzzer_Update(Buzzer_Device_t *buzzer, uint16_t dt_ms);

#endif
