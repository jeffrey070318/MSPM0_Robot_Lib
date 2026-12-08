/**
 * @file motor_driver.c
 * @brief 直流电机驱动分发层。
 */
#include "motor_driver.h"

#include <string.h>

#include "drv8701e_driver.h"
#include "tb6612_driver.h"

bool MotorDriver_Init(Motor_Driver_t *driver, const Motor_DriverConfig_t *config)
{
    if ((driver == NULL) || (config == NULL)) {
        return false;
    }

    memset(driver, 0, sizeof(*driver));
    driver->type = config->type;

    bool ok = false;
    switch (config->type) {
    case MOTOR_DRIVER_DRV8701E:
        ok = DRV8701E_Init(driver, &config->config.drv8701e);
        break;
    case MOTOR_DRIVER_TB6612:
        ok = TB6612_Init(driver, &config->config.tb6612);
        break;
    default:
        ok = false;
        break;
    }

    if (!ok) {
        memset(driver, 0, sizeof(*driver));
        return false;
    }
    driver->initialized = true;
    return true;
}

void MotorDriver_Deinit(Motor_Driver_t *driver)
{
    if ((driver == NULL) || !driver->initialized) {
        return;
    }
    if ((driver->ops != NULL) && (driver->ops->deinit != NULL)) {
        driver->ops->deinit(driver);
    }
    memset(driver, 0, sizeof(*driver));
}

void MotorDriver_SetOutput(Motor_Driver_t *driver, float output)
{
    if ((driver != NULL) && driver->initialized &&
        (driver->ops != NULL) && (driver->ops->set_output != NULL)) {
        driver->ops->set_output(driver, output);
    }
}

void MotorDriver_Stop(Motor_Driver_t *driver)
{
    if ((driver != NULL) && driver->initialized &&
        (driver->ops != NULL) && (driver->ops->stop != NULL)) {
        driver->ops->stop(driver);
    }
}
