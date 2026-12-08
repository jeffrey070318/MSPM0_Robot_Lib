/**
 * @file servo.h
 * @brief 标准 50 Hz 舵机控制封装。
 */
#ifndef DEVICE_SERVO_H
#define DEVICE_SERVO_H

#include "bsp_pwm.h"

#define SERVO_PERIOD_S       0.020f
#define SERVO_MIN_ANGLE_DEG  0.0f
#define SERVO_MAX_ANGLE_DEG  180.0f

typedef struct {
    BSP_Pwm_t *pwm;
    float min_pulse_s;
    float max_pulse_s;
    float angle_deg;
    bool initialized;
} Servo_Device_t;

bool Servo_Init(Servo_Device_t *servo, BSP_PwmId_e pwm_id,
    float min_pulse_s, float max_pulse_s);
void Servo_Deinit(Servo_Device_t *servo);
bool Servo_SetAngle(Servo_Device_t *servo, float angle_deg);
void Servo_Stop(Servo_Device_t *servo);

#endif
