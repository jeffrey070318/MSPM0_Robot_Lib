/**
 * @file servo.c
 * @brief 50 Hz PWM 舵机驱动实现。
 */
#include "servo.h"

#include <string.h>

#include "user_lib.h"

bool Servo_Init(Servo_Device_t *servo, BSP_PwmId_e pwm_id,
    float min_pulse_s, float max_pulse_s)
{
    if ((servo == NULL) || !(min_pulse_s > 0.0f) ||
        !(max_pulse_s > min_pulse_s) || !(max_pulse_s < SERVO_PERIOD_S)) {
        return false;
    }

    memset(servo, 0, sizeof(*servo));
    BSP_PwmConfig_t cfg = {
        .id = pwm_id,
        .period_s = SERVO_PERIOD_S,
        .initial_duty = 0.0f,
        .start_immediately = false,
    };
    servo->pwm = BSP_Pwm_Register(&cfg);
    if (servo->pwm == NULL) {
        return false;
    }

    servo->min_pulse_s = min_pulse_s;
    servo->max_pulse_s = max_pulse_s;
    servo->angle_deg = SERVO_MIN_ANGLE_DEG;
    servo->initialized = true;
    return true;
}

void Servo_Deinit(Servo_Device_t *servo)
{
    if ((servo == NULL) || !servo->initialized) {
        return;
    }
    BSP_Pwm_Unregister(servo->pwm);
    memset(servo, 0, sizeof(*servo));
}

bool Servo_SetAngle(Servo_Device_t *servo, float angle_deg)
{
    if ((servo == NULL) || !servo->initialized || !UL_IsFinite(angle_deg)) {
        return false;
    }
    float clamped = UL_Clamp(angle_deg, SERVO_MIN_ANGLE_DEG, SERVO_MAX_ANGLE_DEG);
    float ratio = clamped / SERVO_MAX_ANGLE_DEG;
    float pulse_s = servo->min_pulse_s +
        ratio * (servo->max_pulse_s - servo->min_pulse_s);
    BSP_Pwm_SetDuty(servo->pwm, pulse_s / SERVO_PERIOD_S);
    BSP_Pwm_Start(servo->pwm);
    servo->angle_deg = clamped;
    return true;
}

void Servo_Stop(Servo_Device_t *servo)
{
    if ((servo != NULL) && servo->initialized) {
        BSP_Pwm_Stop(servo->pwm);
    }
}
