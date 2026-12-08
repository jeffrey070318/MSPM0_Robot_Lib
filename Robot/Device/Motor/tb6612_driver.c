/**
 * @file tb6612_driver.c
 * @brief TB6612 H 桥驱动（支持滑行/刹车停机，失败时回滚已登记资源）。
 */
#include "tb6612_driver.h"

#include "user_lib.h"

static void Tb6612Stop(Motor_Driver_t *driver)
{
    TB6612_Driver_t *ctx = &driver->ctx.tb6612;
    BSP_Pwm_SetDuty(ctx->pwm, 0.0f);
    if (ctx->stop_mode == MOTOR_STOP_BRAKE) {
        BSP_Gpio_Set(ctx->in1);
        BSP_Gpio_Set(ctx->in2);
    } else {
        BSP_Gpio_Reset(ctx->in1);
        BSP_Gpio_Reset(ctx->in2);
    }
}

static void Tb6612SetOutput(Motor_Driver_t *driver, float output)
{
    TB6612_Driver_t *ctx = &driver->ctx.tb6612;
    if (!UL_IsFinite(output) || (output == 0.0f)) {
        Tb6612Stop(driver);
        return;
    }

    bool forward = (output > 0.0f) != ctx->reverse;
    BSP_Pwm_SetDuty(ctx->pwm, 0.0f);
    BSP_Gpio_Write(ctx->in1, forward ? BSP_PIN_HIGH : BSP_PIN_LOW);
    BSP_Gpio_Write(ctx->in2, forward ? BSP_PIN_LOW : BSP_PIN_HIGH);
    BSP_Pwm_Start(ctx->pwm);
    BSP_Pwm_SetDuty(ctx->pwm, UL_Clamp(UL_Abs(output), 0.0f, 1.0f));
}

static void Tb6612Deinit(Motor_Driver_t *driver)
{
    TB6612_Driver_t *ctx = &driver->ctx.tb6612;
    BSP_Pwm_Unregister(ctx->pwm);
    BSP_Gpio_Unregister(ctx->in2);
    BSP_Gpio_Unregister(ctx->in1);
    ctx->pwm = NULL;
    ctx->in1 = NULL;
    ctx->in2 = NULL;
}

static const Motor_DriverOps_t g_tb6612_ops = {
    .set_output = Tb6612SetOutput,
    .stop = Tb6612Stop,
    .deinit = Tb6612Deinit,
};

bool TB6612_Init(Motor_Driver_t *driver, const TB6612_Config_t *config)
{
    if ((driver == NULL) || (config == NULL) || !(config->pwm_period_s > 0.0f)) {
        return false;
    }

    TB6612_Driver_t *ctx = &driver->ctx.tb6612;
    BSP_GpioConfig_t in1_cfg = {.pin = config->in1_pin};
    BSP_GpioConfig_t in2_cfg = {.pin = config->in2_pin};
    ctx->in1 = BSP_Gpio_Register(&in1_cfg);
    if (ctx->in1 == NULL) {
        return false;
    }
    ctx->in2 = BSP_Gpio_Register(&in2_cfg);
    if (ctx->in2 == NULL) {
        BSP_Gpio_Unregister(ctx->in1);
        ctx->in1 = NULL;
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
        BSP_Gpio_Unregister(ctx->in2);
        BSP_Gpio_Unregister(ctx->in1);
        ctx->in1 = NULL;
        ctx->in2 = NULL;
        return false;
    }

    ctx->reverse = config->reverse;
    ctx->stop_mode = config->stop_mode;
    driver->ops = &g_tb6612_ops;
    Tb6612Stop(driver);
    return true;
}
