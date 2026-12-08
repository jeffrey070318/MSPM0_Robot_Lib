/**
 * @file chassis_config.h
 * @brief 通用差速底盘机械、编码器、方向与速度环参数配置区。
 */
#ifndef ROBOT_CHASSIS_CONFIG_H
#define ROBOT_CHASSIS_CONFIG_H

/* 机械尺寸（单位 m）：车轮有效半径与左右轮接地点中心距。 */
#define CHASSIS_WHEEL_RADIUS_M  0.065f
#define CHASSIS_TRACK_WIDTH_M   0.225f

/* 电机驱动 PWM 周期（20 kHz）与编码器换算参数。 */
#define CHASSIS_PWM_PERIOD_S    0.00005f
#define CHASSIS_ENCODER_PPR     11.0f
#define CHASSIS_ENCODER_QUAD    4.0f
#define CHASSIS_GEAR_RATIO      21.6f

/* 速度环 PID：输入单位 counts/s，输出归一化 [-1.0, 1.0]。 */
#define CHASSIS_SPEED_KP        0.0007f
#define CHASSIS_SPEED_KI        0.0002f
#define CHASSIS_SPEED_KD        0.0f
#define CHASSIS_SPEED_MAX_OUT   1.0f
#define CHASSIS_SPEED_MAX_IOUT  0.5f

/* 方向极性（0 正向 / 1 反向），实车须保证正速度指令对应正编码器增量。 */
#define CHASSIS_LEFT_DRIVER_REVERSE   0u
#define CHASSIS_LEFT_ENCODER_REVERSE  1u
#define CHASSIS_RIGHT_DRIVER_REVERSE  1u
#define CHASSIS_RIGHT_ENCODER_REVERSE 0u

#endif
