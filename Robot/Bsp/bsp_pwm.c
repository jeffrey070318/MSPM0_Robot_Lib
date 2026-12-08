/**
 * @file bsp_pwm.c
 * @brief 静态池 PWM 驱动实现。
 */
#include "bsp_pwm.h"

#include <string.h>

#define BSP_PWM_MAX_LOAD_TICKS 65535U

static BSP_Pwm_t g_pwm_pool[BSP_PWM_MAX_INSTANCES];

static float PwmClampDuty(float duty)
{
    if (!(duty >= 0.0f)) {
        return 0.0f;
    }
    if (duty > 1.0f) {
        return 1.0f;
    }
    return duty;
}

static uint32_t PwmPeriodToTicks(uint32_t clock_hz, float period_s)
{
    if ((clock_hz == 0U) || !(period_s > 0.0f)) {
        return 1U;
    }
    float ticks = period_s * (float) clock_hz;
    if (ticks < 2.0f) {
        return 1U;
    }
    if (ticks > (float) BSP_PWM_MAX_LOAD_TICKS) {
        return BSP_PWM_MAX_LOAD_TICKS;
    }
    return (uint32_t) (ticks + 0.5f);
}

static uint32_t PwmDutyToCompare(const BSP_Pwm_t *pwm, float duty)
{
    float span = (float) pwm->period_ticks + 1.0f;
    float active = span * (pwm->hw->count_up ? duty : (1.0f - duty));
    if (active <= 1.0f) {
        return 0U;
    }
    if (active >= span) {
        return pwm->period_ticks;
    }
    return (uint32_t) (active + 0.5f) - 1U;
}

static void PwmApplyCompare(const BSP_Pwm_t *pwm)
{
    float effective_duty = pwm->running ? pwm->duty_ratio : 0.0f;
    uint32_t compare = PwmDutyToCompare(pwm, effective_duty);
    DL_Timer_setCaptureCompareValue(
        pwm->hw->timer, compare, (DL_TIMER_CC_INDEX) pwm->hw->channel);
}

static bool PwmAnyPeerRunning(GPTIMER_Regs *timer, const BSP_Pwm_t *except)
{
    for (uint8_t i = 0U; i < BSP_PWM_MAX_INSTANCES; ++i) {
        const BSP_Pwm_t *cand = &g_pwm_pool[i];
        if (cand->in_use && (cand != except) &&
            (cand->hw->timer == timer) && cand->running) {
            return true;
        }
    }
    return false;
}

BSP_Pwm_t *BSP_Pwm_Register(const BSP_PwmConfig_t *config)
{
    if ((config == NULL) || !(config->period_s > 0.0f)) {
        return NULL;
    }
    const BSP_PwmHw_t *hw = BSP_Board_GetPwmHw(config->id);
    if ((hw == NULL) || (hw->timer == NULL) || (hw->clock_hz == 0U)) {
        return NULL;
    }

    uint32_t primask = BSP_EnterCritical();
    BSP_Pwm_t *free_slot = NULL;
    for (uint8_t i = 0U; i < BSP_PWM_MAX_INSTANCES; ++i) {
        if (g_pwm_pool[i].in_use) {
            if ((g_pwm_pool[i].hw->timer == hw->timer) &&
                (g_pwm_pool[i].hw->channel == hw->channel)) {
                BSP_ExitCritical(primask);
                return NULL;
            }
        } else if (free_slot == NULL) {
            free_slot = &g_pwm_pool[i];
        }
    }

    if (free_slot == NULL) {
        BSP_ExitCritical(primask);
        return NULL;
    }

    memset(free_slot, 0, sizeof(*free_slot));
    free_slot->hw = hw;
    free_slot->id = config->id;
    free_slot->period_ticks = hw->default_period_ticks;
    free_slot->duty_ratio = PwmClampDuty(config->initial_duty);
    free_slot->running = false;
    free_slot->in_use = true;
    BSP_ExitCritical(primask);

    BSP_Pwm_SetPeriod(free_slot, config->period_s);
    if (config->start_immediately) {
        BSP_Pwm_Start(free_slot);
    } else {
        BSP_Pwm_Stop(free_slot);
    }
    return free_slot;
}

void BSP_Pwm_Unregister(BSP_Pwm_t *pwm)
{
    if ((pwm == NULL) || !pwm->in_use) {
        return;
    }
    BSP_Pwm_Stop(pwm);
    uint32_t primask = BSP_EnterCritical();
    memset(pwm, 0, sizeof(*pwm));
    BSP_ExitCritical(primask);
}

void BSP_Pwm_Start(BSP_Pwm_t *pwm)
{
    if ((pwm == NULL) || !pwm->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    pwm->running = true;
    PwmApplyCompare(pwm);
    DL_Timer_startCounter(pwm->hw->timer);
    BSP_ExitCritical(primask);
}

void BSP_Pwm_Stop(BSP_Pwm_t *pwm)
{
    if ((pwm == NULL) || !pwm->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    pwm->running = false;
    PwmApplyCompare(pwm);
    if (!PwmAnyPeerRunning(pwm->hw->timer, pwm)) {
        DL_Timer_stopCounter(pwm->hw->timer);
    }
    BSP_ExitCritical(primask);
}

void BSP_Pwm_SetDuty(BSP_Pwm_t *pwm, float duty_ratio)
{
    if ((pwm == NULL) || !pwm->in_use) {
        return;
    }
    float clamped = PwmClampDuty(duty_ratio);
    uint32_t primask = BSP_EnterCritical();
    pwm->duty_ratio = clamped;
    PwmApplyCompare(pwm);
    BSP_ExitCritical(primask);
}

void BSP_Pwm_SetPeriod(BSP_Pwm_t *pwm, float period_s)
{
    if ((pwm == NULL) || !pwm->in_use || !(period_s > 0.0f)) {
        return;
    }
    uint32_t ticks = PwmPeriodToTicks(pwm->hw->clock_hz, period_s);
    uint32_t primask = BSP_EnterCritical();
    pwm->period_ticks = ticks;
    pwm->period_s = period_s;
    DL_Timer_setLoadValue(pwm->hw->timer, ticks);
    PwmApplyCompare(pwm);

    /* 同定时器共享 LOAD 寄存器，同步重算所有已注册通道的比较值。 */
    for (uint8_t i = 0U; i < BSP_PWM_MAX_INSTANCES; ++i) {
        BSP_Pwm_t *peer = &g_pwm_pool[i];
        if (peer->in_use && (peer != pwm) &&
            (peer->hw->timer == pwm->hw->timer)) {
            peer->period_ticks = ticks;
            peer->period_s = period_s;
            PwmApplyCompare(peer);
        }
    }
    BSP_ExitCritical(primask);
}
