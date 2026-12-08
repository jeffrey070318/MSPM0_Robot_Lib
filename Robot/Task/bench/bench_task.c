/**
 * @file bench_task.c
 * @brief 覆盖 GPIO/PWM/UART/OLED/Gray/Encoder/Motor/ZDT 的单外设台架测试实现。
 */
#include "bench_task.h"

#include <string.h>

#include "Robot_def.h"
#include "bsp_board.h"
#include "led.h"

#if ROBOT_BENCH_TARGET == ROBOT_BENCH_PWM
#include "servo.h"
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_UART
#include "bsp_usart.h"
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_OLED
#include "oled.h"
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_GRAY
#include "gray_sensor.h"
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ENCODER
#include "bsp_encoder.h"
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_MOTOR
#include "chassis_config.h"
#include "motor.h"
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ZDT
#include "zdt.h"
#endif

volatile BenchProbe_t g_bench_probe;

static Led_Device_t g_heartbeat_led;
static uint32_t g_heartbeat_ms;

#if ROBOT_BENCH_TARGET == ROBOT_BENCH_PWM
static Servo_Device_t g_bench_servo;
static float g_bench_angle;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_UART
static BSP_Usart_t *g_bench_uart;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_OLED
static Oled_Device_t g_bench_oled;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_GRAY
static GraySensor_Device_t g_bench_gray;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ENCODER
static BSP_Encoder_t *g_bench_enc_l;
static BSP_Encoder_t *g_bench_enc_r;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_MOTOR
static Motor_Device_t g_bench_motor;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ZDT
static ZDT_Bus_t g_bench_zdt_bus;
static ZDT_Motor_t g_bench_zdt_motor;
#endif

bool Bench_Init(void)
{
    memset((void *) &g_bench_probe, 0, sizeof(g_bench_probe));
    (void) Led_Init(&g_heartbeat_led, BSP_Board_PinLedBoard(), BSP_PIN_HIGH);
    g_heartbeat_ms = 0U;

    bool ok = false;
#if ROBOT_BENCH_TARGET == ROBOT_BENCH_GPIO
    ok = true;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_PWM
    ok = Servo_Init(&g_bench_servo, BSP_PWM_SERVO_1, 0.0005f, 0.0025f);
    g_bench_angle = 90.0f;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_UART
    BSP_UsartConfig_t ucfg = {.id = BSP_UART_1, .rx_chunk_size = 32U};
    g_bench_uart = BSP_Usart_Register(&ucfg);
    ok = (g_bench_uart != NULL);
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_OLED
    ok = (Oled_Init(&g_bench_oled, ROBOT_OLED_I2C_ID, OLED_DEFAULT_I2C_ADDR) == BSP_OK);
    if (ok) {
        Oled_Clear(&g_bench_oled);
        Oled_ShowString(&g_bench_oled, 0U, 0U, "MSPM0 BENCH OLED");
    }
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_GRAY
    GraySensor_Config_t gcfg = {
        .ad0 = BSP_Board_PinGrayAd0(),
        .ad1 = BSP_Board_PinGrayAd1(),
        .ad2 = BSP_Board_PinGrayAd2(),
        .out = BSP_Board_PinGrayOut(),
        .active_level = BSP_PIN_HIGH,
        .order = GRAY_ORDER_CH1_LEFT,
        .settle_us = 5U,
    };
    ok = GraySensor_Init(&g_bench_gray, &gcfg);
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ENCODER
    BSP_EncoderConfig_t lcfg = {
        .phase_a = BSP_Board_PinEncoderLA(),
        .phase_b = BSP_Board_PinEncoderLB(),
        .reverse = false,
    };
    BSP_EncoderConfig_t rcfg = {
        .phase_a = BSP_Board_PinEncoderRA(),
        .phase_b = BSP_Board_PinEncoderRB(),
        .reverse = false,
    };
    g_bench_enc_l = BSP_Encoder_Register(&lcfg);
    g_bench_enc_r = BSP_Encoder_Register(&rcfg);
    ok = (g_bench_enc_l != NULL) && (g_bench_enc_r != NULL);
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_MOTOR
    Motor_Config_t mcfg = {
        .driver = {
            .type = MOTOR_DRIVER_DRV8701E,
            .config.drv8701e = {
                .pwm_id = BSP_PWM_MOTOR_L,
                .pwm_period_s = CHASSIS_PWM_PERIOD_S,
                .phase_pin = BSP_Board_PinMotorLDir1(),
                .reverse = CHASSIS_LEFT_DRIVER_REVERSE != 0u,
            },
        },
        .encoder = {
            .phase_a = BSP_Board_PinEncoderLA(),
            .phase_b = BSP_Board_PinEncoderLB(),
            .reverse = CHASSIS_LEFT_ENCODER_REVERSE != 0u,
        },
        .speed_pid = {
            .kp = CHASSIS_SPEED_KP,
            .ki = CHASSIS_SPEED_KI,
            .kd = CHASSIS_SPEED_KD,
            .output_limit = 0.4f,
            .integral_limit = 0.2f,
            .max_dt_s = 0.1f,
            .derivative_on_measurement = true,
        },
    };
    ok = Motor_Init(&g_bench_motor, &mcfg);
    if (ok) {
        Motor_Enable(&g_bench_motor);
    }
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ZDT
    ok = (ZDTBus_InitWithBspUart(&g_bench_zdt_bus, ROBOT_ZDT_UART_ID, 20U) == ZDT_OK);
    if (ok) {
        ZDT_MotorConfig_t zcfg = {.address = 1U, .invert_direction = false};
        ok = (ZDTMotor_Register(&g_bench_zdt_motor, &g_bench_zdt_bus, &zcfg) == ZDT_OK);
    }
#endif

    g_bench_probe.init_ok = ok;
    return ok;
}

void Bench_Task(uint32_t now_us, float dt_s)
{
    uint32_t now_ms = now_us / 1000U;
    if ((uint32_t) (now_ms - g_heartbeat_ms) >= 250U) {
        g_heartbeat_ms = now_ms;
        Led_Toggle(&g_heartbeat_led);
    }

    if (!g_bench_probe.init_ok) {
        return;
    }

    g_bench_probe.run_count++;

#if ROBOT_BENCH_TARGET == ROBOT_BENCH_GPIO
    (void) dt_s;
    g_bench_probe.value_a = (int32_t) g_bench_probe.run_count;
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_PWM
    (void) dt_s;
    if ((g_bench_probe.run_count % 100U) == 0U) {
        g_bench_angle = (g_bench_angle < 90.0f) ? 135.0f : 45.0f;
        (void) Servo_SetAngle(&g_bench_servo, g_bench_angle);
        g_bench_probe.metric_a = g_bench_angle;
    }
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_UART
    (void) dt_s;
    uint8_t buf[32];
    uint16_t n = BSP_Usart_Read(g_bench_uart, buf, (uint16_t) sizeof(buf));
    if (n > 0U) {
        g_bench_probe.value_a += (int32_t) n;
        if (BSP_Usart_Send(g_bench_uart, buf, n, BSP_UART_TX_DMA) != BSP_OK) {
            g_bench_probe.error_count++;
        }
    }
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_OLED
    (void) dt_s;
    if ((g_bench_probe.run_count % 20U) == 0U) {
        Oled_Printf(&g_bench_oled, 2U, 0U, "CNT:%lu",
            (unsigned long) g_bench_probe.run_count);
    }
    if (Oled_RefreshNextDirtyPage(&g_bench_oled) != BSP_OK) {
        g_bench_probe.error_count++;
    }
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_GRAY
    (void) dt_s;
    if (GraySensor_Update(&g_bench_gray) == BSP_OK) {
        g_bench_probe.value_a = (int32_t) g_bench_gray.sample.raw_bits;
        g_bench_probe.value_b = (int32_t) g_bench_gray.sample.active_count;
        g_bench_probe.metric_a = g_bench_gray.sample.offset;
    } else {
        g_bench_probe.error_count++;
    }
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ENCODER
    (void) dt_s;
    (void) BSP_Encoder_SampleDelta(g_bench_enc_l);
    (void) BSP_Encoder_SampleDelta(g_bench_enc_r);
    g_bench_probe.value_a = BSP_Encoder_GetTotal(g_bench_enc_l);
    g_bench_probe.value_b = BSP_Encoder_GetTotal(g_bench_enc_r);
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_MOTOR
    uint32_t phase = (now_ms / 2000U) % 4U;
    float cmd = (phase == 0U) ? 0.20f : (phase == 2U) ? -0.20f : 0.0f;
    Motor_SetOpenLoop(&g_bench_motor, cmd);
    (void) Motor_Update(&g_bench_motor, dt_s);
    g_bench_probe.metric_a = cmd;
    g_bench_probe.metric_b = g_bench_motor.measured_counts_s;
    g_bench_probe.value_a = BSP_Encoder_GetTotal(g_bench_motor.encoder);
#elif ROBOT_BENCH_TARGET == ROBOT_BENCH_ZDT
    (void) dt_s;
    ZDTBus_PollBspUart(&g_bench_zdt_bus, now_ms);
    if ((g_bench_probe.run_count % 50U) == 0U) {
        if (ZDTMotor_RequestStatus(&g_bench_zdt_motor) != ZDT_PENDING) {
            g_bench_probe.error_count++;
        }
    }
    ZDT_MotorStatus_t zs = {0};
    if (ZDTMotor_GetStatus(&g_bench_zdt_motor, &zs)) {
        g_bench_probe.value_a = zs.actual_speed_rpm;
        g_bench_probe.value_b = zs.actual_position;
    }
#endif
}
