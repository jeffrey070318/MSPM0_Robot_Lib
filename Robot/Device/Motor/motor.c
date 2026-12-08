/**
 * @file motor.c
 * @brief 直流编码电机速度闭环与开环控制实现。
 */
#include "motor.h"

#include <string.h>

#include "user_lib.h"

bool Motor_Init(Motor_Device_t *motor, const Motor_Config_t *config)
{
    if ((motor == NULL) || (config == NULL) ||
        !(config->speed_pid.output_limit > 0.0f) ||
        (config->speed_pid.output_limit > 1.0f)) {
        return false;
    }

    memset(motor, 0, sizeof(*motor));
    if (!PID_Init(&motor->speed_pid, &config->speed_pid)) {
        return false;
    }
    if (!MotorDriver_Init(&motor->driver, &config->driver)) {
        return false;
    }
    motor->encoder = BSP_Encoder_Register(&config->encoder);
    if (motor->encoder == NULL) {
        MotorDriver_Deinit(&motor->driver);
        memset(motor, 0, sizeof(*motor));
        return false;
    }

    motor->mode = MOTOR_MODE_SPEED;
    motor->enabled = false;
    motor->initialized = true;
    MotorDriver_Stop(&motor->driver);
    return true;
}

void Motor_Deinit(Motor_Device_t *motor)
{
    if ((motor == NULL) || !motor->initialized) {
        return;
    }
    MotorDriver_Stop(&motor->driver);
    BSP_Encoder_Unregister(motor->encoder);
    MotorDriver_Deinit(&motor->driver);
    memset(motor, 0, sizeof(*motor));
}

void Motor_Enable(Motor_Device_t *motor)
{
    if ((motor == NULL) || !motor->initialized) {
        return;
    }
    motor->target_counts_s = 0.0f;
    motor->measured_counts_s = 0.0f;
    motor->control_output = 0.0f;
    motor->enabled = true;
    PID_Reset(&motor->speed_pid);
    (void) BSP_Encoder_SampleDelta(motor->encoder);
    MotorDriver_Stop(&motor->driver);
}

void Motor_Stop(Motor_Device_t *motor)
{
    if ((motor == NULL) || !motor->initialized) {
        return;
    }
    motor->target_counts_s = 0.0f;
    motor->control_output = 0.0f;
    motor->enabled = false;
    PID_Reset(&motor->speed_pid);
    MotorDriver_Stop(&motor->driver);
}

void Motor_SetOpenLoop(Motor_Device_t *motor, float output)
{
    if ((motor == NULL) || !motor->initialized) {
        return;
    }
    motor->mode = MOTOR_MODE_OPEN_LOOP;
    motor->control_output = UL_ClampSym(output, 1.0f);
    if (motor->enabled) {
        MotorDriver_SetOutput(&motor->driver, motor->control_output);
    }
}

void Motor_SetTargetSpeed(Motor_Device_t *motor, float counts_per_second)
{
    if ((motor == NULL) || !motor->initialized) {
        return;
    }
    motor->mode = MOTOR_MODE_SPEED;
    motor->target_counts_s = UL_IsFinite(counts_per_second)
        ? counts_per_second
        : 0.0f;
}

#define MOTOR_STALL_OUTPUT_MIN 0.55f
#define MOTOR_STALL_SPEED_MAX  15.0f
#define MOTOR_STALL_TIME_S     0.60f

bool Motor_Update(Motor_Device_t *motor, float dt_s)
{
    if ((motor == NULL) || !motor->initialized || (motor->encoder == NULL)) {
        return false;
    }

    int16_t delta = BSP_Encoder_SampleDelta(motor->encoder);
    if (!(dt_s > 0.0f)) {
        motor->control_output = 0.0f;
        motor->stall_timer_s = 0.0f;
        motor->stalled = false;
        PID_Reset(&motor->speed_pid);
        MotorDriver_Stop(&motor->driver);
        return false;
    }

    motor->measured_counts_s = (float) delta / dt_s;
    if (!motor->enabled) {
        motor->control_output = 0.0f;
        motor->stall_timer_s = 0.0f;
        motor->stalled = false;
        MotorDriver_Stop(&motor->driver);
        return true;
    }

    if (motor->mode == MOTOR_MODE_SPEED) {
        motor->control_output = PID_Update(
            &motor->speed_pid, motor->target_counts_s,
            motor->measured_counts_s, dt_s);
        MotorDriver_SetOutput(&motor->driver, motor->control_output);
    } else {
        MotorDriver_SetOutput(&motor->driver, motor->control_output);
    }

    /* 轻量堵转检测：高占空比但编码器几乎静止持续超时，仅置标志不武断锁死。 */
    if ((UL_Abs(motor->control_output) >= MOTOR_STALL_OUTPUT_MIN) &&
        (UL_Abs(motor->measured_counts_s) <= MOTOR_STALL_SPEED_MAX)) {
        motor->stall_timer_s += dt_s;
        if (motor->stall_timer_s >= MOTOR_STALL_TIME_S) {
            motor->stalled = true;
        }
    } else {
        motor->stall_timer_s = 0.0f;
        motor->stalled = false;
    }
    return true;
}
