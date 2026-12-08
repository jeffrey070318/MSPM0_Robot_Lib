/**
 * @file Robot_def.h
 * @brief 整机构建模式、调试场景、外设开关与编译期一致性校验唯一入口。
 */
#ifndef ROBOT_DEF_H
#define ROBOT_DEF_H

/* 构建用途：DEBUG 允许台架单测与开环调试；COMPETITION 强制关闭全部测试旁路。 */
#define ROBOT_BUILD_DEBUG       0
#define ROBOT_BUILD_COMPETITION 1

#ifndef ROBOT_BUILD_MODE
#define ROBOT_BUILD_MODE ROBOT_BUILD_DEBUG
#endif
#define ROBOT_IS_COMPETITION (ROBOT_BUILD_MODE == ROBOT_BUILD_COMPETITION)

/* 调试场景（仅 DEBUG 构建生效；COMPETITION 构建忽略）。 */
#define ROBOT_PROFILE_DEFAULT           0u /* 标准闭环框架运行 */
#define ROBOT_PROFILE_CHASSIS_OPEN_LOOP 1u /* 底盘开环验证（跳过速度环 PID） */
#define ROBOT_PROFILE_BENCH             2u /* 单外设台架隔离测试 */

#ifndef ROBOT_DEBUG_PROFILE
#define ROBOT_DEBUG_PROFILE ROBOT_PROFILE_DEFAULT
#endif

/* 台架单测目标（仅当 ROBOT_DEBUG_PROFILE == ROBOT_PROFILE_BENCH 时生效）。 */
#define ROBOT_BENCH_NONE    0u
#define ROBOT_BENCH_GPIO    1u
#define ROBOT_BENCH_PWM     2u
#define ROBOT_BENCH_UART    3u
#define ROBOT_BENCH_OLED    4u
#define ROBOT_BENCH_GRAY    5u
#define ROBOT_BENCH_ENCODER 6u
#define ROBOT_BENCH_MOTOR   7u
#define ROBOT_BENCH_ZDT     8u

#ifndef ROBOT_BENCH_TARGET
#define ROBOT_BENCH_TARGET ROBOT_BENCH_GPIO
#endif

/* 模块细粒度使能开关（支持命令行 -D 单独覆盖）。 */
#ifndef ROBOT_ENABLE_CHASSIS
#define ROBOT_ENABLE_CHASSIS 1u
#endif

#ifndef ROBOT_ENABLE_OLED
#define ROBOT_ENABLE_OLED 1u
#endif

#ifndef ROBOT_ENABLE_VOFA
#define ROBOT_ENABLE_VOFA 0u
#endif

#ifndef ROBOT_ENABLE_CLI
#define ROBOT_ENABLE_CLI 1u
#endif

#ifndef ROBOT_ENABLE_ALARM
#define ROBOT_ENABLE_ALARM 1u
#endif

#ifndef ROBOT_ENABLE_IMU
#define ROBOT_ENABLE_IMU 0u
#endif

#ifndef ROBOT_ENABLE_VISION
#define ROBOT_ENABLE_VISION 0u
#endif

#ifndef ROBOT_ENABLE_ZDT
#define ROBOT_ENABLE_ZDT 0u
#endif

/* 板级外设端口分配：优先采用 board.json 的 role 别名映射，未声明时走默认端口。 */
#ifndef BSP_HOST_TEST
#include "ti_msp_dl_config.h"
#endif

#ifndef ROBOT_CLI_UART_ID
#ifdef BOARD_ROLE_CLI_UART_ID
#define ROBOT_CLI_UART_ID BOARD_ROLE_CLI_UART_ID
#else
#define ROBOT_CLI_UART_ID BSP_UART_1
#endif
#endif

#ifndef ROBOT_VOFA_UART_ID
#ifdef BOARD_ROLE_VOFA_UART_ID
#define ROBOT_VOFA_UART_ID BOARD_ROLE_VOFA_UART_ID
#else
#define ROBOT_VOFA_UART_ID BSP_UART_1
#endif
#endif

#ifndef ROBOT_ZDT_UART_ID
#ifdef BOARD_ROLE_ZDT_UART_ID
#define ROBOT_ZDT_UART_ID BOARD_ROLE_ZDT_UART_ID
#else
#define ROBOT_ZDT_UART_ID BSP_UART_2
#endif
#endif

#ifndef ROBOT_VISION_UART_ID
#ifdef BOARD_ROLE_VISION_UART_ID
#define ROBOT_VISION_UART_ID BOARD_ROLE_VISION_UART_ID
#else
#define ROBOT_VISION_UART_ID BSP_UART_3
#endif
#endif

#ifndef ROBOT_OLED_I2C_ID
#ifdef BOARD_ROLE_OLED_I2C_ID
#define ROBOT_OLED_I2C_ID BOARD_ROLE_OLED_I2C_ID
#else
#define ROBOT_OLED_I2C_ID BSP_I2C_OLED
#endif
#endif

#ifndef ROBOT_IMU_I2C_ID
#ifdef BOARD_ROLE_IMU_I2C_ID
#define ROBOT_IMU_I2C_ID BOARD_ROLE_IMU_I2C_ID
#else
#define ROBOT_IMU_I2C_ID BSP_I2C_SENSOR
#endif
#endif

/* 调度周期配置（单位 us / ms）。 */
#define ROBOT_PERIOD_CHASSIS_US 5000u   /* 200 Hz 底盘控制环 */
#define ROBOT_PERIOD_CMD_US     10000u  /* 100 Hz 状态仲裁与按键扫描 */
#define ROBOT_PERIOD_DAEMON_US  10000u  /* 100 Hz 离线守护 */
#define ROBOT_PERIOD_FAULT_US   10000u  /* 100 Hz 故障声光提示 */
#define ROBOT_PERIOD_CLI_US     20000u  /* 50 Hz 串口命令行调试 */
#define ROBOT_PERIOD_DEBUG_US   20000u  /* 50 Hz 调试观察树与 VOFA */
#define ROBOT_PERIOD_OLED_US    20000u  /* 50 Hz 按页增量刷屏（整屏约 160 ms） */
#define ROBOT_PERIOD_BENCH_US   10000u  /* 100 Hz 台架测试基准节拍 */

/* 最终生效配置，业务与构建系统只消费以下 *_ACTIVE 宏。 */
#define ROBOT_BENCH_ACTIVE                                           \
    (!ROBOT_IS_COMPETITION && (ROBOT_DEBUG_PROFILE == ROBOT_PROFILE_BENCH))

#define ROBOT_CHASSIS_ACTIVE                                         \
    (!ROBOT_BENCH_ACTIVE &&                                          \
     (ROBOT_IS_COMPETITION || (ROBOT_ENABLE_CHASSIS != 0u)))

#define ROBOT_CHASSIS_OPEN_LOOP_ACTIVE                               \
    (!ROBOT_IS_COMPETITION && ROBOT_CHASSIS_ACTIVE &&                \
     (ROBOT_DEBUG_PROFILE == ROBOT_PROFILE_CHASSIS_OPEN_LOOP))

#define ROBOT_OLED_ACTIVE                                            \
    (!ROBOT_BENCH_ACTIVE && (ROBOT_ENABLE_OLED != 0u))

#define ROBOT_VOFA_ACTIVE                                            \
    (!ROBOT_IS_COMPETITION && !ROBOT_BENCH_ACTIVE &&                 \
     (ROBOT_ENABLE_VOFA != 0u))

#define ROBOT_CLI_ACTIVE                                             \
    (!ROBOT_IS_COMPETITION && !ROBOT_BENCH_ACTIVE &&                 \
     !ROBOT_VOFA_ACTIVE && (ROBOT_ENABLE_CLI != 0u))

#define ROBOT_ALARM_ACTIVE                                           \
    (!ROBOT_BENCH_ACTIVE &&                                          \
     (ROBOT_IS_COMPETITION || (ROBOT_ENABLE_ALARM != 0u)))

#define ROBOT_IMU_ACTIVE                                             \
    (!ROBOT_BENCH_ACTIVE && (ROBOT_ENABLE_IMU != 0u))

#define ROBOT_VISION_ACTIVE                                          \
    (!ROBOT_BENCH_ACTIVE && (ROBOT_ENABLE_VISION != 0u))

#define ROBOT_ZDT_ACTIVE                                             \
    (!ROBOT_BENCH_ACTIVE && (ROBOT_ENABLE_ZDT != 0u))

/* 编译期配置一致性检查。 */
#if (ROBOT_BUILD_MODE != ROBOT_BUILD_DEBUG) &&                       \
    (ROBOT_BUILD_MODE != ROBOT_BUILD_COMPETITION)
#error "Invalid ROBOT_BUILD_MODE"
#endif

#if (ROBOT_DEBUG_PROFILE > ROBOT_PROFILE_BENCH)
#error "Invalid ROBOT_DEBUG_PROFILE"
#endif

#if ROBOT_BENCH_ACTIVE &&                                            \
    ((ROBOT_BENCH_TARGET == ROBOT_BENCH_NONE) ||                     \
     (ROBOT_BENCH_TARGET > ROBOT_BENCH_ZDT))
#error "ROBOT_PROFILE_BENCH requires a valid ROBOT_BENCH_TARGET"
#endif

#if ((ROBOT_ENABLE_CHASSIS != 0u) && (ROBOT_ENABLE_CHASSIS != 1u)) || \
    ((ROBOT_ENABLE_OLED != 0u) && (ROBOT_ENABLE_OLED != 1u)) ||      \
    ((ROBOT_ENABLE_VOFA != 0u) && (ROBOT_ENABLE_VOFA != 1u)) ||      \
    ((ROBOT_ENABLE_CLI != 0u) && (ROBOT_ENABLE_CLI != 1u)) ||        \
    ((ROBOT_ENABLE_ALARM != 0u) && (ROBOT_ENABLE_ALARM != 1u)) ||    \
    ((ROBOT_ENABLE_IMU != 0u) && (ROBOT_ENABLE_IMU != 1u)) ||        \
    ((ROBOT_ENABLE_VISION != 0u) && (ROBOT_ENABLE_VISION != 1u)) ||  \
    ((ROBOT_ENABLE_ZDT != 0u) && (ROBOT_ENABLE_ZDT != 1u))
#error "Robot feature switches must be 0u or 1u"
#endif

#endif
