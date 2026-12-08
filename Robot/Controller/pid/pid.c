/**
 * @file pid.c
 * @brief 显式周期纯 C PID 控制器实现。
 */
#include "pid.h"

#include <stddef.h>

#include "user_lib.h"

bool PID_ConfigValid(const PID_Config_t *config)
{
    if (config == NULL) {
        return false;
    }
    return UL_IsFinite(config->kp) && UL_IsFinite(config->ki) &&
           UL_IsFinite(config->kd) && UL_IsFinite(config->output_limit) &&
           UL_IsFinite(config->integral_limit) && UL_IsFinite(config->deadband) &&
           UL_IsFinite(config->derivative_lpf_rc) &&
           UL_IsFinite(config->output_lpf_rc) &&
           UL_IsFinite(config->error_period) && UL_IsFinite(config->max_dt_s) &&
           (config->output_limit >= 0.0f) && (config->integral_limit >= 0.0f) &&
           (config->deadband >= 0.0f) && (config->derivative_lpf_rc >= 0.0f) &&
           (config->output_lpf_rc >= 0.0f) && (config->error_period >= 0.0f) &&
           (config->max_dt_s >= 0.0f);
}

bool PID_Init(PID_Controller_t *pid, const PID_Config_t *config)
{
    if ((pid == NULL) || !PID_ConfigValid(config)) {
        if (pid != NULL) {
            pid->initialized = false;
            pid->status = PID_STATUS_BAD_CONFIG;
        }
        return false;
    }

    pid->config = *config;
    pid->initialized = true;
    PID_Reset(pid);
    return true;
}

bool PID_SetGains(PID_Controller_t *pid, float kp, float ki, float kd)
{
    if ((pid == NULL) || !pid->initialized || !UL_IsFinite(kp) ||
        !UL_IsFinite(ki) || !UL_IsFinite(kd)) {
        return false;
    }
    pid->config.kp = kp;
    pid->config.ki = ki;
    pid->config.kd = kd;
    return true;
}

void PID_Reset(PID_Controller_t *pid)
{
    if (pid == NULL) {
        return;
    }
    pid->has_history = false;
    pid->saturated = false;
    pid->status = PID_STATUS_OK;
    pid->setpoint = 0.0f;
    pid->measurement = 0.0f;
    pid->error = 0.0f;
    pid->p_out = 0.0f;
    pid->i_out = 0.0f;
    pid->d_out = 0.0f;
    pid->output = 0.0f;
    pid->last_error = 0.0f;
    pid->last_measurement = 0.0f;
    pid->last_d_filtered = 0.0f;
    pid->last_output = 0.0f;
}

static float PidStepCore(PID_Controller_t *pid, float setpoint,
    float measurement, bool use_external_rate, float measure_rate, float dt_s)
{
    if ((pid == NULL) || !pid->initialized) {
        return 0.0f;
    }
    if (!UL_IsFinite(setpoint) || !UL_IsFinite(measurement) ||
        !UL_IsFinite(dt_s) || !(dt_s > 0.0f) ||
        (use_external_rate && !UL_IsFinite(measure_rate)) ||
        ((pid->config.max_dt_s > 0.0f) && (dt_s > pid->config.max_dt_s))) {
        PID_Reset(pid);
        pid->status = PID_STATUS_BAD_INPUT;
        return 0.0f;
    }

    float raw_error = setpoint - measurement;
    if (pid->config.error_period > 0.0f) {
        raw_error = UL_WrapPeriodic(raw_error, pid->config.error_period);
    }
    float error = UL_Deadband(raw_error, pid->config.deadband);

    float raw_d = 0.0f;
    if (use_external_rate) {
        raw_d = -measure_rate;
    } else if (pid->has_history) {
        if (pid->config.derivative_on_measurement) {
            float dm = measurement - pid->last_measurement;
            if (pid->config.error_period > 0.0f) {
                dm = UL_WrapPeriodic(dm, pid->config.error_period);
            }
            raw_d = -dm / dt_s;
        } else {
            raw_d = (error - pid->last_error) / dt_s;
        }
    }

    float d_term = pid->config.kd * raw_d;
    if (pid->config.derivative_lpf_rc > 0.0f) {
        d_term = pid->has_history
            ? UL_LowPass(pid->last_d_filtered, d_term, dt_s,
                  pid->config.derivative_lpf_rc)
            : d_term;
    }

    float p_term = pid->config.kp * error;
    float i_step = pid->config.ki * error * dt_s;
    float cand_i = UL_ClampSym(pid->i_out + i_step, pid->config.integral_limit);
    float cand_out = p_term + cand_i + d_term;

    /* 输出已饱和时禁止同向积分继续累积。 */
    if (((cand_out > pid->config.output_limit) && (i_step > 0.0f)) ||
        ((cand_out < -pid->config.output_limit) && (i_step < 0.0f))) {
        cand_i = pid->i_out;
        cand_out = p_term + cand_i + d_term;
    }

    float limited = UL_ClampSym(cand_out, pid->config.output_limit);
    bool saturated = (limited != cand_out);

    if (pid->config.output_lpf_rc > 0.0f) {
        limited = pid->has_history
            ? UL_LowPass(pid->last_output, limited, dt_s,
                  pid->config.output_lpf_rc)
            : limited;
        limited = UL_ClampSym(limited, pid->config.output_limit);
    }

    pid->status = PID_STATUS_OK;
    pid->saturated = saturated;
    pid->setpoint = setpoint;
    pid->measurement = measurement;
    pid->error = error;
    pid->p_out = p_term;
    pid->i_out = cand_i;
    pid->d_out = d_term;
    pid->output = limited;
    pid->last_error = error;
    pid->last_measurement = measurement;
    pid->last_d_filtered = d_term;
    pid->last_output = limited;
    pid->has_history = true;
    return pid->output;
}

float PID_Update(PID_Controller_t *pid, float setpoint, float measurement,
    float dt_s)
{
    return PidStepCore(pid, setpoint, measurement, false, 0.0f, dt_s);
}

float PID_UpdateExternal(PID_Controller_t *pid, float setpoint,
    float measurement, float measure_rate, float dt_s)
{
    return PidStepCore(pid, setpoint, measurement, true, measure_rate, dt_s);
}
