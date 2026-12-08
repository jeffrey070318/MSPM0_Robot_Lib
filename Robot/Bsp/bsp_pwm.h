/**
 * @file bsp_pwm.h
 * @brief 静态对象池 PWM 封装，自动保护同定时器共享通道与 16 位计数上限。
 */
#ifndef BSP_PWM_H
#define BSP_PWM_H

#include "bsp_board.h"

#define BSP_PWM_MAX_INSTANCES 8U

typedef struct {
    const BSP_PwmHw_t *hw;
    BSP_PwmId_e id;
    uint32_t period_ticks;
    float period_s;
    float duty_ratio;
    bool running;
    bool in_use;
} BSP_Pwm_t;

typedef struct {
    BSP_PwmId_e id;
    float period_s;
    float initial_duty;
    bool start_immediately;
} BSP_PwmConfig_t;

BSP_Pwm_t *BSP_Pwm_Register(const BSP_PwmConfig_t *config);
void BSP_Pwm_Unregister(BSP_Pwm_t *pwm);
void BSP_Pwm_Start(BSP_Pwm_t *pwm);
void BSP_Pwm_Stop(BSP_Pwm_t *pwm);
/* 占空比范围 [0.0, 1.0]，内部限幅并屏蔽 NaN。 */
void BSP_Pwm_SetDuty(BSP_Pwm_t *pwm, float duty_ratio);
/* 设置周期（单位 s），内部限幅到 16 位定时器计数范围并同步同定时器通道。 */
void BSP_Pwm_SetPeriod(BSP_Pwm_t *pwm, float period_s);

#endif
