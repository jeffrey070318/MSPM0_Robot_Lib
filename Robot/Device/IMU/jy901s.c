/**
 * @file jy901s.c
 * @brief JY901S I2C 驱动实现，修复旧版忽略 I2C 超时/总线忙返回值的缺陷。
 */
#include "jy901s.h"

#include <string.h>

#define JY901S_REG_ACC   0x34U
#define JY901S_REG_GYRO  0x35U
#define JY901S_REG_ANGLE 0x36U
#define JY901S_REG_MAG   0x37U

#define JY901S_ACC_SCALE   (16.0f * 9.80665f / 32768.0f)
#define JY901S_GYRO_SCALE  (2000.0f / 32768.0f)
#define JY901S_ANGLE_SCALE (180.0f / 32768.0f)

static int16_t CombineI16(uint8_t lo, uint8_t hi)
{
    return (int16_t) (((uint16_t) hi << 8U) | (uint16_t) lo);
}

bool JY901S_Init(JY901S_Device_t *imu, BSP_I2cId_e bus_id,
    uint8_t dev_addr_7bit, uint16_t offline_ticks)
{
    if (imu == NULL) {
        return false;
    }

    memset(imu, 0, sizeof(*imu));
    BSP_I2cConfig_t cfg = {
        .bus_id = bus_id,
        .dev_addr_7bit = (dev_addr_7bit == 0U) ? JY901S_DEFAULT_I2C_ADDR : dev_addr_7bit,
        .timeout_us = 3000U,
    };
    imu->i2c = BSP_I2c_Register(&cfg);
    if (imu->i2c == NULL) {
        return false;
    }

    if (offline_ticks > 0U) {
        DaemonConfig_t dcfg = {
            .reload_count = offline_ticks,
            .init_count = 0U,
            .callback = NULL,
            .owner_id = imu,
        };
        imu->daemon = Daemon_Register(&dcfg);
    }

    imu->initialized = true;
    return true;
}

void JY901S_Deinit(JY901S_Device_t *imu)
{
    if ((imu == NULL) || !imu->initialized) {
        return;
    }
    BSP_I2c_Unregister(imu->i2c);
    memset(imu, 0, sizeof(*imu));
}

BSP_Status_e JY901S_ReadAll(JY901S_Device_t *imu, uint32_t now_ms)
{
    if ((imu == NULL) || !imu->initialized) {
        return BSP_INVALID_ARG;
    }

    uint8_t acc_buf[6];
    uint8_t gyro_buf[6];
    uint8_t angle_buf[6];
    uint8_t mag_buf[6];

    BSP_Status_e st = BSP_I2c_ReadMem(imu->i2c, JY901S_REG_ACC, 1U, acc_buf, 6U);
    if (st == BSP_OK) {
        st = BSP_I2c_ReadMem(imu->i2c, JY901S_REG_GYRO, 1U, gyro_buf, 6U);
    }
    if (st == BSP_OK) {
        st = BSP_I2c_ReadMem(imu->i2c, JY901S_REG_ANGLE, 1U, angle_buf, 6U);
    }
    if (st == BSP_OK) {
        st = BSP_I2c_ReadMem(imu->i2c, JY901S_REG_MAG, 1U, mag_buf, 6U);
    }

    if (st != BSP_OK) {
        imu->error_count++;
        return st;
    }

    imu->sample.ax = (float) CombineI16(acc_buf[0], acc_buf[1]) * JY901S_ACC_SCALE;
    imu->sample.ay = (float) CombineI16(acc_buf[2], acc_buf[3]) * JY901S_ACC_SCALE;
    imu->sample.az = (float) CombineI16(acc_buf[4], acc_buf[5]) * JY901S_ACC_SCALE;

    imu->sample.gx = (float) CombineI16(gyro_buf[0], gyro_buf[1]) * JY901S_GYRO_SCALE;
    imu->sample.gy = (float) CombineI16(gyro_buf[2], gyro_buf[3]) * JY901S_GYRO_SCALE;
    imu->sample.gz = (float) CombineI16(gyro_buf[4], gyro_buf[5]) * JY901S_GYRO_SCALE;

    imu->sample.roll = (float) CombineI16(angle_buf[0], angle_buf[1]) * JY901S_ANGLE_SCALE;
    imu->sample.pitch = (float) CombineI16(angle_buf[2], angle_buf[3]) * JY901S_ANGLE_SCALE;
    imu->sample.yaw = (float) CombineI16(angle_buf[4], angle_buf[5]) * JY901S_ANGLE_SCALE;

    imu->sample.mx = (float) CombineI16(mag_buf[0], mag_buf[1]);
    imu->sample.my = (float) CombineI16(mag_buf[2], mag_buf[3]);
    imu->sample.mz = (float) CombineI16(mag_buf[4], mag_buf[5]);

    imu->sample.timestamp_ms = now_ms;
    imu->sample.valid = true;
    Daemon_Reload(imu->daemon);
    return BSP_OK;
}

bool JY901S_IsOnline(const JY901S_Device_t *imu)
{
    if ((imu == NULL) || !imu->initialized) {
        return false;
    }
    return (imu->daemon != NULL) ? Daemon_IsOnline(imu->daemon) : imu->sample.valid;
}
