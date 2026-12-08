/**
 * @file user_lib.h
 * @brief 通用纯数学与信号处理工具库（无硬件和平台依赖）。
 */
#ifndef USER_LIB_H
#define USER_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UL_PI          3.14159265359f
#define UL_TWO_PI      6.28318530718f
#define UL_DEG_TO_RAD  0.01745329252f
#define UL_RAD_TO_DEG  57.2957795131f
#define UL_RPM_TO_RADS 0.10471975512f

bool UL_IsFinite(float value);
float UL_Abs(float value);
float UL_Clamp(float value, float min_val, float max_val);
float UL_ClampSym(float value, float abs_limit);
float UL_Deadband(float value, float deadband);
float UL_Ramp(float current, float target, float max_delta);
float UL_LowPass(float prev, float input, float dt_s, float rc_s);
float UL_WrapPeriodic(float value, float period);
float UL_WrapAngleRad(float angle_rad);
float UL_WrapAngleDeg(float angle_deg);
float UL_SmoothStep(float ratio);
uint8_t UL_ChecksumSum8(const uint8_t *data, size_t len);

#endif
