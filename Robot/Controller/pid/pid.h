/**
 * @file pid.h
 * @brief 显式周期纯 C PID 控制器（无硬件/RTOS 依赖，支持微分先行、滤波与抗饱和）。
 */
#ifndef ROBOT_PID_H
#define ROBOT_PID_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    PID_STATUS_OK = 0,
    PID_STATUS_BAD_CONFIG,
    PID_STATUS_BAD_INPUT,
} PID_Status_e;

typedef struct {
    float kp;
    float ki;
    float kd;
    float output_limit;      /* 输出绝对值上限，须 >= 0 */
    float integral_limit;    /* 积分输出绝对值上限，须 >= 0 */
    float deadband;          /* 误差死区，须 >= 0 */
    float derivative_lpf_rc; /* 微分一阶低通时间常数（s），0 表示关闭 */
    float output_lpf_rc;     /* 输出一阶低通时间常数（s），0 表示关闭 */
    float error_period;      /* 周期折回跨度（如 2*pi / 360），0 表示线性 */
    float max_dt_s;          /* 最大允许采样周期（s），0 表示不限制 */
    bool derivative_on_measurement;
} PID_Config_t;

typedef struct {
    PID_Config_t config;
    bool initialized;
    bool has_history;
    bool saturated;
    PID_Status_e status;
    float setpoint;
    float measurement;
    float error;
    float p_out;
    float i_out;
    float d_out;
    float output;
    float last_error;
    float last_measurement;
    float last_d_filtered;
    float last_output;
} PID_Controller_t;

bool PID_ConfigValid(const PID_Config_t *config);
bool PID_Init(PID_Controller_t *pid, const PID_Config_t *config);
bool PID_SetGains(PID_Controller_t *pid, float kp, float ki, float kd);
void PID_Reset(PID_Controller_t *pid);

/* 标准位置式 PID：dt_s 为采样周期（单位 s），异常输入清零输出并记录状态。 */
float PID_Update(PID_Controller_t *pid, float setpoint, float measurement,
    float dt_s);

/* 外部微分源 PID：适用于陀螺仪角速度等直接测得变化率的场景（D = -kd * measure_rate）。 */
float PID_UpdateExternal(PID_Controller_t *pid, float setpoint,
    float measurement, float measure_rate, float dt_s);

#endif
