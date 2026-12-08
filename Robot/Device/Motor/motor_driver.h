/**
 * @file motor_driver.h
 * @brief 直流电机 H 桥驱动抽象接口（支持 DRV8701E 与 TB6612）。
 */
#ifndef DEVICE_MOTOR_DRIVER_H
#define DEVICE_MOTOR_DRIVER_H

#include "bsp_gpio.h"
#include "bsp_pwm.h"

typedef enum {
    MOTOR_DRIVER_DRV8701E = 0,
    MOTOR_DRIVER_TB6612,
} Motor_DriverType_e;

typedef enum {
    MOTOR_STOP_COAST = 0,
    MOTOR_STOP_BRAKE,
} Motor_StopMode_e;

typedef struct {
    BSP_PwmId_e pwm_id;
    float pwm_period_s;
    BSP_Pin_t phase_pin;
    bool reverse;
} DRV8701E_Config_t;

typedef struct {
    BSP_PwmId_e pwm_id;
    float pwm_period_s;
    BSP_Pin_t in1_pin;
    BSP_Pin_t in2_pin;
    bool reverse;
    Motor_StopMode_e stop_mode;
} TB6612_Config_t;

typedef struct {
    Motor_DriverType_e type;
    union {
        DRV8701E_Config_t drv8701e;
        TB6612_Config_t tb6612;
    } config;
} Motor_DriverConfig_t;

typedef struct {
    BSP_Pwm_t *pwm;
    BSP_Gpio_t *phase;
    bool reverse;
    bool forward;
    bool dir_initialized;
} DRV8701E_Driver_t;

typedef struct {
    BSP_Pwm_t *pwm;
    BSP_Gpio_t *in1;
    BSP_Gpio_t *in2;
    bool reverse;
    Motor_StopMode_e stop_mode;
} TB6612_Driver_t;

typedef struct Motor_Driver Motor_Driver_t;

typedef struct {
    void (*set_output)(Motor_Driver_t *driver, float output);
    void (*stop)(Motor_Driver_t *driver);
    void (*deinit)(Motor_Driver_t *driver);
} Motor_DriverOps_t;

struct Motor_Driver {
    const Motor_DriverOps_t *ops;
    Motor_DriverType_e type;
    union {
        DRV8701E_Driver_t drv8701e;
        TB6612_Driver_t tb6612;
    } ctx;
    bool initialized;
};

bool MotorDriver_Init(Motor_Driver_t *driver, const Motor_DriverConfig_t *config);
void MotorDriver_Deinit(Motor_Driver_t *driver);
/* output 范围 [-1.0, 1.0]，0 表示停机。 */
void MotorDriver_SetOutput(Motor_Driver_t *driver, float output);
void MotorDriver_Stop(Motor_Driver_t *driver);

#endif
