/**
 * @file bsp_iic.c
 * @brief 零动态分配 I2C 主控驱动，采用微秒超时并在异常后复位控制器传输状态。
 */
#include "bsp_iic.h"

#include <string.h>

#include "bsp_time.h"

#define BSP_IIC_MAX_TRANSFER_SIZE 0x0FFFU
#define BSP_IIC_START_DELAY_CYCLES 32U
#define BSP_IIC_FAILURE_MASK                                          \
    (DL_I2C_CONTROLLER_STATUS_ERROR |                                 \
     DL_I2C_CONTROLLER_STATUS_ARBITRATION_LOST)

static BSP_I2c_t g_i2c_pool[BSP_IIC_MAX_INSTANCES];

static BSP_Status_e I2cWaitIdle(BSP_I2c_t *dev, uint32_t start_us)
{
    I2C_Regs *regs = dev->hw->regs;
    for (;;) {
        uint32_t st = DL_I2C_getControllerStatus(regs);
        dev->last_controller_status = st;
        if ((st & BSP_IIC_FAILURE_MASK) != 0U) {
            return BSP_ERROR;
        }
        if ((st & DL_I2C_CONTROLLER_STATUS_IDLE) != 0U) {
            return BSP_OK;
        }
        if ((uint32_t) (BSP_Time_GetUs() - start_us) >= dev->timeout_us) {
            return BSP_TIMEOUT;
        }
    }
}

static BSP_Status_e I2cWaitTransferDone(BSP_I2c_t *dev, uint32_t start_us)
{
    I2C_Regs *regs = dev->hw->regs;
    for (;;) {
        uint32_t st = DL_I2C_getControllerStatus(regs);
        dev->last_controller_status = st;
        if ((st & BSP_IIC_FAILURE_MASK) != 0U) {
            return BSP_ERROR;
        }
        if ((st & DL_I2C_CONTROLLER_STATUS_BUSY) == 0U) {
            return BSP_OK;
        }
        if ((uint32_t) (BSP_Time_GetUs() - start_us) >= dev->timeout_us) {
            return BSP_TIMEOUT;
        }
    }
}

static void I2cRecoverBus(BSP_I2c_t *dev)
{
    I2C_Regs *regs = dev->hw->regs;
    dev->last_controller_status = DL_I2C_getControllerStatus(regs);
    DL_I2C_disableInterrupt(regs, 0xFFFFFFFFU);
    DL_I2C_clearInterruptStatus(regs, 0xFFFFFFFFU);
    DL_I2C_disableControllerReadOnTXEmpty(regs);
    DL_I2C_resetControllerTransfer(regs);
    DL_I2C_flushControllerTXFIFO(regs);
    DL_I2C_flushControllerRXFIFO(regs);
    DL_I2C_enableController(regs);
}

/* 将可选前缀（寄存器地址）与正文合为单次硬件 TX 事务，避免动态拼接缓冲。 */
static BSP_Status_e I2cTxSegments(BSP_I2c_t *dev, const uint8_t *prefix,
    uint8_t prefix_len, const uint8_t *data, uint16_t size, bool stop_en)
{
    uint32_t total = (uint32_t) prefix_len + (uint32_t) size;
    if ((total == 0U) || (total > BSP_IIC_MAX_TRANSFER_SIZE)) {
        return BSP_INVALID_ARG;
    }

    I2C_Regs *regs = dev->hw->regs;
    uint32_t start_us = BSP_Time_GetUs();
    BSP_Status_e st = I2cWaitIdle(dev, start_us);
    if (st != BSP_OK) {
        I2cRecoverBus(dev);
        return st;
    }

    DL_I2C_flushControllerTXFIFO(regs);

    /* 先向硬件 TX FIFO 预装首批字节再发起 START。 */
    uint32_t sent = 0U;
    while ((sent < total) && !DL_I2C_isControllerTXFIFOFull(regs)) {
        uint8_t byte = (sent < prefix_len) ? prefix[sent] : data[sent - prefix_len];
        DL_I2C_transmitControllerData(regs, byte);
        sent++;
    }

    DL_I2C_startControllerTransferAdvanced(regs, dev->dev_addr_7bit,
        DL_I2C_CONTROLLER_DIRECTION_TX, (uint16_t) total,
        DL_I2C_CONTROLLER_START_ENABLE,
        stop_en ? DL_I2C_CONTROLLER_STOP_ENABLE : DL_I2C_CONTROLLER_STOP_DISABLE,
        DL_I2C_CONTROLLER_ACK_DISABLE);
    delay_cycles(BSP_IIC_START_DELAY_CYCLES);

    while (sent < total) {
        while (DL_I2C_isControllerTXFIFOFull(regs)) {
            uint32_t ctrl = DL_I2C_getControllerStatus(regs);
            dev->last_controller_status = ctrl;
            if ((ctrl & BSP_IIC_FAILURE_MASK) != 0U) {
                I2cRecoverBus(dev);
                return BSP_ERROR;
            }
            if ((uint32_t) (BSP_Time_GetUs() - start_us) >= dev->timeout_us) {
                I2cRecoverBus(dev);
                return BSP_TIMEOUT;
            }
        }
        uint8_t byte = (sent < prefix_len) ? prefix[sent] : data[sent - prefix_len];
        DL_I2C_transmitControllerData(regs, byte);
        sent++;
    }

    st = I2cWaitTransferDone(dev, start_us);
    if (st != BSP_OK) {
        I2cRecoverBus(dev);
    }
    return st;
}

static BSP_Status_e I2cRxBuffer(
    BSP_I2c_t *dev, uint8_t *data, uint16_t size, bool wait_idle)
{
    if ((data == NULL) || (size == 0U) || (size > BSP_IIC_MAX_TRANSFER_SIZE)) {
        return BSP_INVALID_ARG;
    }

    I2C_Regs *regs = dev->hw->regs;
    uint32_t start_us = BSP_Time_GetUs();
    if (wait_idle) {
        BSP_Status_e st = I2cWaitIdle(dev, start_us);
        if (st != BSP_OK) {
            I2cRecoverBus(dev);
            return st;
        }
    }

    DL_I2C_flushControllerRXFIFO(regs);
    DL_I2C_startControllerTransferAdvanced(regs, dev->dev_addr_7bit,
        DL_I2C_CONTROLLER_DIRECTION_RX, size, DL_I2C_CONTROLLER_START_ENABLE,
        DL_I2C_CONTROLLER_STOP_ENABLE, DL_I2C_CONTROLLER_ACK_DISABLE);
    delay_cycles(BSP_IIC_START_DELAY_CYCLES);

    for (uint16_t i = 0U; i < size; ++i) {
        while (DL_I2C_isControllerRXFIFOEmpty(regs)) {
            uint32_t ctrl = DL_I2C_getControllerStatus(regs);
            dev->last_controller_status = ctrl;
            if ((ctrl & BSP_IIC_FAILURE_MASK) != 0U) {
                I2cRecoverBus(dev);
                return BSP_ERROR;
            }
            if ((uint32_t) (BSP_Time_GetUs() - start_us) >= dev->timeout_us) {
                I2cRecoverBus(dev);
                return BSP_TIMEOUT;
            }
        }
        data[i] = DL_I2C_receiveControllerData(regs);
    }

    BSP_Status_e st = I2cWaitTransferDone(dev, start_us);
    if (st != BSP_OK) {
        I2cRecoverBus(dev);
    }
    return st;
}

BSP_I2c_t *BSP_I2c_Register(const BSP_I2cConfig_t *config)
{
    if ((config == NULL) || (config->dev_addr_7bit > 0x7FU)) {
        return NULL;
    }
    const BSP_I2cHw_t *hw = BSP_Board_GetI2cHw(config->bus_id);
    if ((hw == NULL) || (hw->regs == NULL)) {
        return NULL;
    }

    for (uint8_t i = 0U; i < BSP_IIC_MAX_INSTANCES; ++i) {
        if (!g_i2c_pool[i].in_use) {
            BSP_I2c_t *dev = &g_i2c_pool[i];
            memset(dev, 0, sizeof(*dev));
            dev->hw = hw;
            dev->bus_id = config->bus_id;
            dev->dev_addr_7bit = config->dev_addr_7bit;
            dev->timeout_us = (config->timeout_us != 0U)
                ? config->timeout_us
                : BSP_IIC_DEFAULT_TIMEOUT_US;
            dev->in_use = true;
            return dev;
        }
    }
    return NULL;
}

void BSP_I2c_Unregister(BSP_I2c_t *i2c)
{
    if (i2c != NULL) {
        memset(i2c, 0, sizeof(*i2c));
    }
}

BSP_Status_e BSP_I2c_Transmit(
    BSP_I2c_t *i2c, const uint8_t *data, uint16_t size)
{
    if ((i2c == NULL) || !i2c->in_use || (data == NULL) || (size == 0U)) {
        return BSP_INVALID_ARG;
    }
    BSP_Status_e st = I2cTxSegments(i2c, NULL, 0U, data, size, true);
    if (st != BSP_OK) {
        st = I2cTxSegments(i2c, NULL, 0U, data, size, true);
    }
    return st;
}

BSP_Status_e BSP_I2c_Receive(BSP_I2c_t *i2c, uint8_t *data, uint16_t size)
{
    if ((i2c == NULL) || !i2c->in_use) {
        return BSP_INVALID_ARG;
    }
    BSP_Status_e st = I2cRxBuffer(i2c, data, size, true);
    if (st != BSP_OK) {
        st = I2cRxBuffer(i2c, data, size, true);
    }
    return st;
}

BSP_Status_e BSP_I2c_WriteMem(BSP_I2c_t *i2c, uint16_t reg_addr,
    uint8_t reg_addr_size, const uint8_t *data, uint16_t size)
{
    if ((i2c == NULL) || !i2c->in_use || (data == NULL) || (size == 0U) ||
        ((reg_addr_size != 1U) && (reg_addr_size != 2U))) {
        return BSP_INVALID_ARG;
    }

    uint8_t addr_buf[2];
    if (reg_addr_size == 1U) {
        addr_buf[0] = (uint8_t) reg_addr;
    } else {
        addr_buf[0] = (uint8_t) (reg_addr >> 8U);
        addr_buf[1] = (uint8_t) reg_addr;
    }
    BSP_Status_e st = I2cTxSegments(i2c, addr_buf, reg_addr_size, data, size, true);
    if (st != BSP_OK) {
        st = I2cTxSegments(i2c, addr_buf, reg_addr_size, data, size, true);
    }
    return st;
}

BSP_Status_e BSP_I2c_ReadMem(BSP_I2c_t *i2c, uint16_t reg_addr,
    uint8_t reg_addr_size, uint8_t *data, uint16_t size)
{
    if ((i2c == NULL) || !i2c->in_use || (data == NULL) || (size == 0U) ||
        ((reg_addr_size != 1U) && (reg_addr_size != 2U))) {
        return BSP_INVALID_ARG;
    }

    uint8_t addr_buf[2];
    if (reg_addr_size == 1U) {
        addr_buf[0] = (uint8_t) reg_addr;
    } else {
        addr_buf[0] = (uint8_t) (reg_addr >> 8U);
        addr_buf[1] = (uint8_t) reg_addr;
    }

    /* 优先使用 Repeated-START；若从机不兼容则回落为带 STOP 的两段式读写。 */
    BSP_Status_e st = I2cTxSegments(i2c, addr_buf, reg_addr_size, NULL, 0U, false);
    if (st == BSP_OK) {
        st = I2cRxBuffer(i2c, data, size, false);
        if (st == BSP_OK) {
            return BSP_OK;
        }
    }

    st = I2cTxSegments(i2c, addr_buf, reg_addr_size, NULL, 0U, true);
    if (st != BSP_OK) {
        return st;
    }
    return I2cRxBuffer(i2c, data, size, true);
}

uint32_t BSP_I2c_GetLastStatus(const BSP_I2c_t *i2c)
{
    return (i2c != NULL) ? i2c->last_controller_status : 0U;
}
