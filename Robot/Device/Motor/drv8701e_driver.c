/**
 * @file drv8701e_driver.c
 * @brief DRV8701E H 桥驱动（换向前先拉零占空比，失败时完整回滚 BSP 资源）。
 */
#include "drv8701e_driver.h"

#include "user_lib.h"

static void Drv8701eStop(Motor_Driver_t *driver)
{
    DRV8701E_Driver_t *ctx = &driver->ctx.drv8701e;
    BSP_Pwm_Start(ctx->pwm);
    BSP_Pwm_SetDuty(ctx->pwm, 0.0f);
}

static void Drv8701eSetOutput(Motor_Driver_t *driver, float output)
{
    DRV8701E_Driver_t *ctx = &driver->ctx.drv8701e;
    if (!UL_IsFinite(output) || (output == 0.0f)) {
        Drv8701eStop(driver);
        return;
    }

    bool forward = (output > 0.0f) != ctx->reverse;
    if (!ctx->dir_initialized || (forward != ctx->forward)) {
        BSP_Pwm_SetDuty(ctx->pwm, 0.0f);
        BSP_Gpio_Write(ctx->phase, forward ? BSP_PIN_HIGH : BSP_PIN_LOW);
        ctx->forward = forward;
        ctx->dir_initialized = true;
    }

    BSP_Pwm_Start(ctx->pwm);
    BSP_Pwm_SetDuty(ctx->pwm, UL_Clamp(UL_Abs(output), 0.0f, 1.0f));
}

static void Drv8701eDeinit(Motor_Driver_t *driver)
{
    DRV8701E_Driver_t *ctx = &driver->ctx.drv8701e;
    BSP_Pwm_Unregister(ctx->pwm);
    BSP_Gpio_Unregister(ctx->phase);
    ctx->pwm = NULL;
    ctx->phase = NULL;
}

static const Motor_DriverOps_t g_drv8701e_ops = {
    .set_output = Drv8701eSetOutput,
    .stop = Drv8701eStop,
    .deinit = Drv8701eDeinit,
};

bool DRV8701E_Init(Motor_Driver_t *driver, const DRV8701E_Config_t *config)
{
    if ((driver == NULL) || (config == NULL) || !(config->pwm_period_s > 0.0f)) {
        return false;
    }

    DRV8701E_Driver_t *ctx = &driver->ctx.drv8701e;
    BSP_GpioConfig_t phase_cfg = {
        .pin = config->phase_pin,
        .irq_callback = NULL,
        .irq_context = NULL,
    };
    ctx->phase = BSP_Gpio_Register(&phase_cfg);
    if (ctx->phase == NULL) {
        return false;
    }

    BSP_PwmConfig_t pwm_cfg = {
        .id = config->pwm_id,
        .period_s = config->pwm_period_s,
        .initial_duty = 0.0f,
        .start_immediately = true,
    };
    ctx->pwm = BSP_Pwm_Register(&pwm_cfg);
    if (ctx->pwm == NULL) {
        BSP_Gpio_Unregister(ctx->phase);
        ctx->phase = NULL;
        return false;
    }

    ctx->reverse = config->reverse;
    ctx->dir_initialized = false;
    driver->ops = &g_drv8701e_ops;
    Drv8701eStop(driver);
    return true;
}
