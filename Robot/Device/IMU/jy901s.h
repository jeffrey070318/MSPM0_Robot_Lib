/**
 * @file jy901s.h
 * @brief JY901S I2C 九轴姿态传感器驱动（带严格总线错误检测与 Daemon 喂狗）。
 */
#ifndef DEVICE_JY901S_H
#define DEVICE_JY901S_H

#include "bsp_iic.h"
#include "daemon.h"

#define JY901S_DEFAULT_I2C_ADDR 0x50U

typedef struct {
    float ax, ay, az;       /* 加速度，单位 m/s^2 */
    float gx, gy, gz;       /* 角速度，单位 deg/s */
    float roll, pitch, yaw; /* 欧拉角，单位 deg */
    float mx, my, mz;       /* 磁场原始量 */
    uint32_t timestamp_ms;
    bool valid;
} JY901S_Sample_t;

typedef struct {
    BSP_I2c_t *i2c;
    DaemonInstance_t *daemon;
    JY901S_Sample_t sample;
    uint32_t error_count;
    bool initialized;
} JY901S_Device_t;

bool JY901S_Init(JY901S_Device_t *imu, BSP_I2cId_e bus_id,
    uint8_t dev_addr_7bit, uint16_t offline_ticks);
void JY901S_Deinit(JY901S_Device_t *imu);
BSP_Status_e JY901S_ReadAll(JY901S_Device_t *imu, uint32_t now_ms);
bool JY901S_IsOnline(const JY901S_Device_t *imu);

#endif
