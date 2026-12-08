/**
 * @file bsp_iic.h
 * @brief 静态对象池同步 I2C 驱动（零动态内存分配、真实微秒超时与错误复位）。
 */
#ifndef BSP_IIC_H
#define BSP_IIC_H

#include "bsp_board.h"

#define BSP_IIC_MAX_INSTANCES     8U
#define BSP_IIC_DEFAULT_TIMEOUT_US 5000U

typedef struct {
    BSP_I2cId_e bus_id;
    uint8_t dev_addr_7bit; /* 7 位器件地址，不左移 */
    uint32_t timeout_us;   /* 0 表示采用默认值 BSP_IIC_DEFAULT_TIMEOUT_US */
} BSP_I2cConfig_t;

typedef struct {
    const BSP_I2cHw_t *hw;
    BSP_I2cId_e bus_id;
    uint8_t dev_addr_7bit;
    uint32_t timeout_us;
    uint32_t last_controller_status;
    bool in_use;
} BSP_I2c_t;

BSP_I2c_t *BSP_I2c_Register(const BSP_I2cConfig_t *config);
void BSP_I2c_Unregister(BSP_I2c_t *i2c);

BSP_Status_e BSP_I2c_Transmit(
    BSP_I2c_t *i2c, const uint8_t *data, uint16_t size);
BSP_Status_e BSP_I2c_Receive(BSP_I2c_t *i2c, uint8_t *data, uint16_t size);

/* 寄存器读写：reg_addr_size 仅允许 1 或 2 字节，全程零堆分配。 */
BSP_Status_e BSP_I2c_WriteMem(BSP_I2c_t *i2c, uint16_t reg_addr,
    uint8_t reg_addr_size, const uint8_t *data, uint16_t size);
BSP_Status_e BSP_I2c_ReadMem(BSP_I2c_t *i2c, uint16_t reg_addr,
    uint8_t reg_addr_size, uint8_t *data, uint16_t size);

uint32_t BSP_I2c_GetLastStatus(const BSP_I2c_t *i2c);

#endif
