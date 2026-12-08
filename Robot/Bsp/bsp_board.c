/**
 * @file bsp_board.c
 * @brief 将 SysConfig 生成宏收口为统一的板级硬件描述表。
 */
#include "bsp_board.h"

static const BSP_UartHw_t g_uart_hw[BSP_UART_COUNT] = {
    [BSP_UART_1] = {
#if defined(UART1_INST) && defined(DMA_CH0_CHAN_ID) && defined(DMA_CH1_CHAN_ID)
        .regs = UART1_INST,
        .rx_dma_channel = DMA_CH0_CHAN_ID,
        .tx_dma_channel = DMA_CH1_CHAN_ID,
        .irqn = UART1_INST_INT_IRQN,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_UART_2] = {
#if defined(UART2_INST) && defined(DMA_CH2_CHAN_ID) && defined(DMA_CH3_CHAN_ID)
        .regs = UART2_INST,
        .rx_dma_channel = DMA_CH2_CHAN_ID,
        .tx_dma_channel = DMA_CH3_CHAN_ID,
        .irqn = UART2_INST_INT_IRQN,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_UART_3] = {
#if defined(UART3_INST) && defined(DMA_CH4_CHAN_ID) && defined(DMA_CH5_CHAN_ID)
        .regs = UART3_INST,
        .rx_dma_channel = DMA_CH4_CHAN_ID,
        .tx_dma_channel = DMA_CH5_CHAN_ID,
        .irqn = UART3_INST_INT_IRQN,
        .present = true,
#else
        .present = false,
#endif
    },
#ifdef __MSPM0G3519__
    [BSP_UART_4] = {
#if defined(UART4_INST) && defined(DMA_CH6_CHAN_ID) && defined(DMA_CH7_CHAN_ID)
        .regs = UART4_INST,
        .rx_dma_channel = DMA_CH6_CHAN_ID,
        .tx_dma_channel = DMA_CH7_CHAN_ID,
        .irqn = UART4_INST_INT_IRQN,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_UART_5] = {
#if defined(UART5_INST) && defined(DMA_CH8_CHAN_ID) && defined(DMA_CH9_CHAN_ID)
        .regs = UART5_INST,
        .rx_dma_channel = DMA_CH8_CHAN_ID,
        .tx_dma_channel = DMA_CH9_CHAN_ID,
        .irqn = UART5_INST_INT_IRQN,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_UART_6] = {
#if defined(UART6_INST) && defined(DMA_CH10_CHAN_ID) && defined(DMA_CH11_CHAN_ID)
        .regs = UART6_INST,
        .rx_dma_channel = DMA_CH10_CHAN_ID,
        .tx_dma_channel = DMA_CH11_CHAN_ID,
        .irqn = UART6_INST_INT_IRQN,
        .present = true,
#else
        .present = false,
#endif
    },
#endif
};

static const BSP_I2cHw_t g_i2c_hw[BSP_I2C_COUNT] = {
    [BSP_I2C_OLED] = {
#ifdef OLED_I2C_INST
        .regs = OLED_I2C_INST,
        .bus_speed_hz = OLED_I2C_BUS_SPEED_HZ,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_I2C_SENSOR] = {
#ifdef MPU_I2C_INST
        .regs = MPU_I2C_INST,
        .bus_speed_hz = MPU_I2C_BUS_SPEED_HZ,
        .present = true,
#else
        .present = false,
#endif
    },
#ifdef __MSPM0G3519__
    [BSP_I2C_AUX] = {
#ifdef AUX_I2C_INST
        .regs = AUX_I2C_INST,
        .bus_speed_hz = AUX_I2C_BUS_SPEED_HZ,
        .present = true,
#else
        .present = false,
#endif
    },
#endif
};

static const BSP_PwmHw_t g_pwm_hw[BSP_PWM_COUNT] = {
    [BSP_PWM_MOTOR_L] = {
#ifdef MOTOR_PWM_INST
        .timer = MOTOR_PWM_INST,
        .channel = GPIO_MOTOR_PWM_C0_IDX,
        .clock_hz = MOTOR_PWM_INST_CLK_FREQ,
        .default_period_ticks = 4000U,
        .count_up = false,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_PWM_MOTOR_R] = {
#ifdef MOTOR_PWM_INST
        .timer = MOTOR_PWM_INST,
        .channel = GPIO_MOTOR_PWM_C1_IDX,
        .clock_hz = MOTOR_PWM_INST_CLK_FREQ,
        .default_period_ticks = 4000U,
        .count_up = false,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_PWM_SERVO_1] = {
#ifdef SERVO_PWM_1_INST
        .timer = SERVO_PWM_1_INST,
        .channel = GPIO_SERVO_PWM_1_C0_IDX,
        .clock_hz = SERVO_PWM_1_INST_CLK_FREQ,
        .default_period_ticks = 20000U,
        .count_up = true,
        .present = true,
#else
        .present = false,
#endif
    },
    [BSP_PWM_SERVO_2] = {
#ifdef SERVO_PWM_2_INST
        .timer = SERVO_PWM_2_INST,
        .channel = GPIO_SERVO_PWM_2_C0_IDX,
        .clock_hz = SERVO_PWM_2_INST_CLK_FREQ,
        .default_period_ticks = 20000U,
        .count_up = true,
        .present = true,
#else
        .present = false,
#endif
    },
};

const BSP_UartHw_t *BSP_Board_GetUartHw(BSP_UartId_e id)
{
    if ((uint32_t) id >= (uint32_t) BSP_UART_COUNT) {
        return NULL;
    }
    return g_uart_hw[id].present ? &g_uart_hw[id] : NULL;
}

const BSP_I2cHw_t *BSP_Board_GetI2cHw(BSP_I2cId_e id)
{
    if ((uint32_t) id >= (uint32_t) BSP_I2C_COUNT) {
        return NULL;
    }
    return g_i2c_hw[id].present ? &g_i2c_hw[id] : NULL;
}

const BSP_PwmHw_t *BSP_Board_GetPwmHw(BSP_PwmId_e id)
{
    if ((uint32_t) id >= (uint32_t) BSP_PWM_COUNT) {
        return NULL;
    }
    return g_pwm_hw[id].present ? &g_pwm_hw[id] : NULL;
}

BSP_Pin_t BSP_Board_PinLedBoard(void)
{
#ifdef LED_GPIO_BOARD_LED_PIN
    return (BSP_Pin_t) {LED_GPIO_PORT, LED_GPIO_BOARD_LED_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinLed3(void)
{
#ifdef LED_GPIO_LED3_PIN
    return (BSP_Pin_t) {LED_GPIO_PORT, LED_GPIO_LED3_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinLed4(void)
{
#ifdef LED_GPIO_LED4_PIN
    return (BSP_Pin_t) {LED_GPIO_PORT, LED_GPIO_LED4_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinBuzzer(void)
{
#ifdef BUZZER_GPIO_BUZZER_PIN
    return (BSP_Pin_t) {BUZZER_GPIO_PORT, BUZZER_GPIO_BUZZER_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinKey1(void)
{
#ifdef KEY_GPIO_KEY1_PIN
    return (BSP_Pin_t) {KEY_GPIO_KEY1_PORT, KEY_GPIO_KEY1_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinKey2(void)
{
#ifdef KEY_GPIO_KEY2_PIN
    return (BSP_Pin_t) {KEY_GPIO_KEY2_PORT, KEY_GPIO_KEY2_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinKey3(void)
{
#ifdef KEY_GPIO_KEY3_PIN
    return (BSP_Pin_t) {KEY_GPIO_KEY3_PORT, KEY_GPIO_KEY3_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinBoardKey(void)
{
#ifdef BOARD_GPIO_BOARD_KEY_PIN
    return (BSP_Pin_t) {BOARD_GPIO_BOARD_KEY_PORT, BOARD_GPIO_BOARD_KEY_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinMotorLDir1(void)
{
#ifdef MOTOR_GPIO_AIN1_PIN
    return (BSP_Pin_t) {MOTOR_GPIO_AIN1_PORT, MOTOR_GPIO_AIN1_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinMotorLDir2(void)
{
#ifdef MOTOR_GPIO_AIN2_PIN
    return (BSP_Pin_t) {MOTOR_GPIO_AIN2_PORT, MOTOR_GPIO_AIN2_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinMotorRDir1(void)
{
#ifdef MOTOR_GPIO_BIN1_PIN
    return (BSP_Pin_t) {MOTOR_GPIO_BIN1_PORT, MOTOR_GPIO_BIN1_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinMotorRDir2(void)
{
#ifdef MOTOR_GPIO_BIN2_PIN
    return (BSP_Pin_t) {MOTOR_GPIO_BIN2_PORT, MOTOR_GPIO_BIN2_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinEncoderLA(void)
{
#ifdef ENCODER_GPIO_ENC_L_A_PIN
    return (BSP_Pin_t) {ENCODER_GPIO_ENC_L_A_PORT, ENCODER_GPIO_ENC_L_A_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinEncoderLB(void)
{
#ifdef ENCODER_GPIO_ENC_L_B_PIN
    return (BSP_Pin_t) {ENCODER_GPIO_ENC_L_B_PORT, ENCODER_GPIO_ENC_L_B_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinEncoderRA(void)
{
#ifdef ENCODER_GPIO_ENC_R_A_PIN
    return (BSP_Pin_t) {ENCODER_GPIO_ENC_R_A_PORT, ENCODER_GPIO_ENC_R_A_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinEncoderRB(void)
{
#ifdef ENCODER_GPIO_ENC_R_B_PIN
    return (BSP_Pin_t) {ENCODER_GPIO_ENC_R_B_PORT, ENCODER_GPIO_ENC_R_B_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinGrayAd0(void)
{
#ifdef GRAY_SENSOR_GPIO_AD0_PIN
    return (BSP_Pin_t) {GRAY_SENSOR_GPIO_PORT, GRAY_SENSOR_GPIO_AD0_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinGrayAd1(void)
{
#ifdef GRAY_SENSOR_GPIO_AD1_PIN
    return (BSP_Pin_t) {GRAY_SENSOR_GPIO_PORT, GRAY_SENSOR_GPIO_AD1_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinGrayAd2(void)
{
#ifdef GRAY_SENSOR_GPIO_AD2_PIN
    return (BSP_Pin_t) {GRAY_SENSOR_GPIO_PORT, GRAY_SENSOR_GPIO_AD2_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}

BSP_Pin_t BSP_Board_PinGrayOut(void)
{
#ifdef GRAY_SENSOR_GPIO_OUT_PIN
    return (BSP_Pin_t) {GRAY_SENSOR_GPIO_PORT, GRAY_SENSOR_GPIO_OUT_PIN};
#else
    return (BSP_Pin_t) {NULL, 0U};
#endif
}
