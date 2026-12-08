/**
 * @file bsp_board.h
 * @brief 板级外设资源索引与只读硬件描述符，隔离 SysConfig 宏与业务代码。
 */
#ifndef BSP_BOARD_H
#define BSP_BOARD_H

#include "bsp_def.h"

typedef enum {
    BSP_UART_1 = 0,
    BSP_UART_2,
    BSP_UART_3,
#ifdef __MSPM0G3519__
    BSP_UART_4,
    BSP_UART_5,
    BSP_UART_6,
#endif
    BSP_UART_COUNT
} BSP_UartId_e;

typedef enum {
    BSP_I2C_OLED = 0,
    BSP_I2C_SENSOR,
#ifdef __MSPM0G3519__
    BSP_I2C_AUX,
#endif
    BSP_I2C_COUNT
} BSP_I2cId_e;

typedef enum {
    BSP_PWM_MOTOR_L = 0,
    BSP_PWM_MOTOR_R,
    BSP_PWM_SERVO_1,
    BSP_PWM_SERVO_2,
    BSP_PWM_COUNT
} BSP_PwmId_e;

typedef struct {
    GPIO_Regs *port;
    uint32_t mask;
} BSP_Pin_t;

typedef struct {
    UART_Regs *regs;
    uint8_t rx_dma_channel;
    uint8_t tx_dma_channel;
    IRQn_Type irqn;
    bool present;
} BSP_UartHw_t;

typedef struct {
    I2C_Regs *regs;
    uint32_t bus_speed_hz;
    bool present;
} BSP_I2cHw_t;

typedef struct {
    GPTIMER_Regs *timer;
    uint32_t channel;
    uint32_t clock_hz;
    uint32_t default_period_ticks;
    bool count_up;
    bool present;
} BSP_PwmHw_t;

const BSP_UartHw_t *BSP_Board_GetUartHw(BSP_UartId_e id);
const BSP_I2cHw_t *BSP_Board_GetI2cHw(BSP_I2cId_e id);
const BSP_PwmHw_t *BSP_Board_GetPwmHw(BSP_PwmId_e id);

/* 板级功能引脚映射（若对应引脚在 SysConfig 中移除，返回空描述符）。 */
BSP_Pin_t BSP_Board_PinLedBoard(void);
BSP_Pin_t BSP_Board_PinLed3(void);
BSP_Pin_t BSP_Board_PinLed4(void);
BSP_Pin_t BSP_Board_PinBuzzer(void);
BSP_Pin_t BSP_Board_PinKey1(void);
BSP_Pin_t BSP_Board_PinKey2(void);
BSP_Pin_t BSP_Board_PinKey3(void);
BSP_Pin_t BSP_Board_PinBoardKey(void);
BSP_Pin_t BSP_Board_PinMotorLDir1(void);
BSP_Pin_t BSP_Board_PinMotorLDir2(void);
BSP_Pin_t BSP_Board_PinMotorRDir1(void);
BSP_Pin_t BSP_Board_PinMotorRDir2(void);
BSP_Pin_t BSP_Board_PinEncoderLA(void);
BSP_Pin_t BSP_Board_PinEncoderLB(void);
BSP_Pin_t BSP_Board_PinEncoderRA(void);
BSP_Pin_t BSP_Board_PinEncoderRB(void);
BSP_Pin_t BSP_Board_PinGrayAd0(void);
BSP_Pin_t BSP_Board_PinGrayAd1(void);
BSP_Pin_t BSP_Board_PinGrayAd2(void);
BSP_Pin_t BSP_Board_PinGrayOut(void);

#endif
