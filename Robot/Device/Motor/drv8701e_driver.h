/**
 * @file drv8701e_driver.h
 * @brief DRV8701E 单 PWM + 相位引脚驱动实现声明。
 */
#ifndef DEVICE_DRV8701E_DRIVER_H
#define DEVICE_DRV8701E_DRIVER_H

#include "motor_driver.h"

bool DRV8701E_Init(Motor_Driver_t *driver, const DRV8701E_Config_t *config);

#endif
