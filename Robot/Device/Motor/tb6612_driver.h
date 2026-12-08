/**
 * @file tb6612_driver.h
 * @brief TB6612 单 PWM + 双方向引脚驱动实现声明。
 */
#ifndef DEVICE_TB6612_DRIVER_H
#define DEVICE_TB6612_DRIVER_H

#include "motor_driver.h"

bool TB6612_Init(Motor_Driver_t *driver, const TB6612_Config_t *config);

#endif
