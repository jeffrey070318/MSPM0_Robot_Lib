/**
 * @file zdt_config.h
 * @brief 张大头闭环步进串口模块编译期配置。
 */
#ifndef DEVICE_ZDT_CONFIG_H
#define DEVICE_ZDT_CONFIG_H

#define ZDT_PLATFORM_CUSTOM    0
#define ZDT_PLATFORM_BSP_USART 1

#ifndef ZDT_COMPILED_PLATFORM
#define ZDT_COMPILED_PLATFORM ZDT_PLATFORM_CUSTOM
#endif

#ifndef ZDT_MAX_MOTORS
#define ZDT_MAX_MOTORS 4U
#endif

#ifndef ZDT_RX_FRAME_CAPACITY
#define ZDT_RX_FRAME_CAPACITY 40U
#endif

#ifndef ZDT_DEFAULT_TIMEOUT_MS
#define ZDT_DEFAULT_TIMEOUT_MS 20U
#endif

#endif
