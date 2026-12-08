/**
 * @file motor.h
 * @brief 直流编码电机设备抽象（支持速度闭环与开环直驱）。
 */
#ifndef DEVICE_MOTOR_H
#define DEVICE_MOTOR_H

#include "bsp_encoder.h"
#include "motor_driver.h"
#include "pid.h"

typedef enum {
    MOTOR_MODE_SPEED = 0,
    MOTOR_MODE_OPEN_LOOP,
} Motor_ControlMode_e;

typedef struct {
    Motor_DriverConfig_t driver;
    BSP_EncoderConfig_t encoder;
    PID_Config_t speed_pid;
} Motor_Config_t;

typedef struct {
    Motor_Driver_t driver;
    BSP_Encoder_t *encoder;
    PID_Controller_t speed_pid;
    Motor_ControlMode_e mode;
    float target_counts_s;
    float measured_counts_s;
    float control_output;
    float stall_timer_s; /* 持续高出力低速累计时间（s） */
    bool stalled;        /* 堵转告警标志，由上层决定降级策略 */
    bool enabled;
    bool initialized;
} Motor_Device_t;

bool Motor_Init(Motor_Device_t *motor, const Motor_Config_t *config);
void Motor_Deinit(Motor_Device_t *motor);
void Motor_Enable(Motor_Device_t *motor);
void Motor_Stop(Motor_Device_t *motor);
void Motor_SetOpenLoop(Motor_Device_t *motor, float output);
void Motor_SetTargetSpeed(Motor_Device_t *motor, float counts_per_second);
bool Motor_Update(Motor_Device_t *motor, float dt_s);

#endif
