/**
 * @file user_lib.c
 * @brief 通用纯数学与信号处理实现。
 */
#include "user_lib.h"

#include <math.h>

bool UL_IsFinite(float value)
{
    return isfinite(value) != 0;
}

float UL_Abs(float value)
{
    return (value < 0.0f) ? -value : value;
}

float UL_Clamp(float value, float min_val, float max_val)
{
    if (!UL_IsFinite(value)) {
        return 0.0f;
    }
    if (value < min_val) {
        return min_val;
    }
    if (value > max_val) {
        return max_val;
    }
    return value;
}

float UL_ClampSym(float value, float abs_limit)
{
    if (!(abs_limit >= 0.0f)) {
        return 0.0f;
    }
    return UL_Clamp(value, -abs_limit, abs_limit);
}

float UL_Deadband(float value, float deadband)
{
    if (!UL_IsFinite(value)) {
        return 0.0f;
    }
    return (UL_Abs(value) <= deadband) ? 0.0f : value;
}

float UL_Ramp(float current, float target, float max_delta)
{
    if (!UL_IsFinite(current) || !UL_IsFinite(target) || !(max_delta > 0.0f)) {
        return UL_IsFinite(target) ? target : 0.0f;
    }
    float diff = target - current;
    if (diff > max_delta) {
        return current + max_delta;
    }
    if (diff < -max_delta) {
        return current - max_delta;
    }
    return target;
}

float UL_LowPass(float prev, float input, float dt_s, float rc_s)
{
    if (!UL_IsFinite(input)) {
        return UL_IsFinite(prev) ? prev : 0.0f;
    }
    if (!(rc_s > 0.0f) || !(dt_s > 0.0f)) {
        return input;
    }
    float alpha = dt_s / (rc_s + dt_s);
    return prev + alpha * (input - prev);
}

float UL_WrapPeriodic(float value, float period)
{
    if (!UL_IsFinite(value) || !(period > 0.0f)) {
        return 0.0f;
    }
    float half = 0.5f * period;
    float wrapped = fmodf(value + half, period);
    if (wrapped < 0.0f) {
        wrapped += period;
    }
    return wrapped - half;
}

float UL_WrapAngleRad(float angle_rad)
{
    return UL_WrapPeriodic(angle_rad, UL_TWO_PI);
}

float UL_WrapAngleDeg(float angle_deg)
{
    return UL_WrapPeriodic(angle_deg, 360.0f);
}

float UL_SmoothStep(float ratio)
{
    float x = UL_Clamp(ratio, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

uint8_t UL_ChecksumSum8(const uint8_t *data, size_t len)
{
    if (data == NULL) {
        return 0U;
    }
    uint8_t sum = 0U;
    for (size_t i = 0U; i < len; ++i) {
        sum = (uint8_t) (sum + data[i]);
    }
    return sum;
}
