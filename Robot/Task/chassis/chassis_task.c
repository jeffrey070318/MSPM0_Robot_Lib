/**
 * @file chassis_task.c
 * @brief 两轮差速底盘速度闭环/开环控制任务（通过 TopicBus 接收指令并发布反馈）。
 */
#include "chassis_task.h"

#include <string.h>

#include "Robot_def.h"
#include "bsp_board.h"
#include "bsp_fault.h"
#include "chassis_config.h"
#include "motor.h"
#include "robot_cmd.h"
#include "topic_bus.h"
#include "user_lib.h"

#define CHASSIS_MOTOR_LEFT  0U
#define CHASSIS_MOTOR_RIGHT 1U
#define CHASSIS_MOTOR_COUNT 2U

static Motor_Device_t g_motors[CHASSIS_MOTOR_COUNT];
static TopicSubscriber_t *g_status_sub;
static TopicSubscriber_t *g_cmd_sub;
static TopicPublisher_t *g_fb_pub;
static bool g_initialized;

static bool ChassisInitOneMotor(Motor_Device_t *m, BSP_PwmId_e pwm_id,
    BSP_Pin_t dir_pin, BSP_Pin_t enc_a, BSP_Pin_t enc_b,
    bool drv_rev, bool enc_rev)
{
    Motor_Config_t cfg = {
        .driver = {
            .type = MOTOR_DRIVER_DRV8701E,
            .config.drv8701e = {
                .pwm_id = pwm_id,
                .pwm_period_s = CHASSIS_PWM_PERIOD_S,
                .phase_pin = dir_pin,
                .reverse = drv_rev,
            },
        },
        .encoder = {
            .phase_a = enc_a,
            .phase_b = enc_b,
            .reverse = enc_rev,
        },
        .speed_pid = {
            .kp = CHASSIS_SPEED_KP,
            .ki = CHASSIS_SPEED_KI,
            .kd = CHASSIS_SPEED_KD,
            .output_limit = CHASSIS_SPEED_MAX_OUT,
            .integral_limit = CHASSIS_SPEED_MAX_IOUT,
            .deadband = 0.0f,
            .derivative_lpf_rc = 0.0f,
            .output_lpf_rc = 0.0f,
            .error_period = 0.0f,
            .max_dt_s = 0.1f,
            .derivative_on_measurement = true,
        },
    };
    return Motor_Init(m, &cfg);
}

bool Chassis_Init(void)
{
    if (g_initialized) {
        return true;
    }

    g_status_sub = TopicBus_RegisterSubscriber(
        TOPIC_ROBOT_STATUS, sizeof(RobotStatus_t));
    g_cmd_sub = TopicBus_RegisterSubscriber(
        TOPIC_CHASSIS_COMMAND, sizeof(ChassisCommand_t));
    g_fb_pub = TopicBus_RegisterPublisher(
        TOPIC_CHASSIS_FEEDBACK, sizeof(ChassisFeedback_t));
    if ((g_status_sub == NULL) || (g_cmd_sub == NULL) || (g_fb_pub == NULL)) {
        return false;
    }

    bool left_ok = ChassisInitOneMotor(&g_motors[CHASSIS_MOTOR_LEFT],
        BSP_PWM_MOTOR_L, BSP_Board_PinMotorLDir1(),
        BSP_Board_PinEncoderLA(), BSP_Board_PinEncoderLB(),
        CHASSIS_LEFT_DRIVER_REVERSE != 0u,
        CHASSIS_LEFT_ENCODER_REVERSE != 0u);
    if (!left_ok) {
        return false;
    }

    bool right_ok = ChassisInitOneMotor(&g_motors[CHASSIS_MOTOR_RIGHT],
        BSP_PWM_MOTOR_R, BSP_Board_PinMotorRDir1(),
        BSP_Board_PinEncoderRA(), BSP_Board_PinEncoderRB(),
        CHASSIS_RIGHT_DRIVER_REVERSE != 0u,
        CHASSIS_RIGHT_ENCODER_REVERSE != 0u);
    if (!right_ok) {
        Motor_Deinit(&g_motors[CHASSIS_MOTOR_LEFT]);
        return false;
    }

    Chassis_EmergencyStop();
    (void) BSP_Fault_RegisterSafeStop(Chassis_EmergencyStop);
    g_initialized = true;
    return true;
}

void Chassis_EmergencyStop(void)
{
    for (uint8_t i = 0U; i < CHASSIS_MOTOR_COUNT; ++i) {
        Motor_Stop(&g_motors[i]);
    }
}

bool Chassis_SetSpeedPid(float kp, float ki, float kd)
{
    if (!g_initialized) {
        return false;
    }
    bool ok = true;
    for (uint8_t i = 0U; i < CHASSIS_MOTOR_COUNT; ++i) {
        ok = PID_SetGains(&g_motors[i].speed_pid, kp, ki, kd) && ok;
    }
    return ok;
}

void Chassis_Task(uint32_t now_us, float dt_s)
{
    if (!g_initialized) {
        return;
    }

    RobotStatus_t st = {0};
    ChassisCommand_t cmd = {0};
    bool has_st = TopicBus_PeekLatest(g_status_sub, &st);
    bool has_cmd = TopicBus_PeekLatest(g_cmd_sub, &cmd);

    bool allow_run = has_st && has_cmd && st.chassis_output_allowed && cmd.enabled;
    if (!allow_run) {
        Chassis_EmergencyStop();
    } else {
        for (uint8_t i = 0U; i < CHASSIS_MOTOR_COUNT; ++i) {
            if (!g_motors[i].enabled) {
                Motor_Enable(&g_motors[i]);
            }
        }

        if (cmd.open_loop) {
            Motor_SetOpenLoop(&g_motors[CHASSIS_MOTOR_LEFT], cmd.open_loop_left);
            Motor_SetOpenLoop(&g_motors[CHASSIS_MOTOR_RIGHT], cmd.open_loop_right);
        } else {
            const float half_track = 0.5f * CHASSIS_TRACK_WIDTH_M;
            const float counts_per_m =
                (CHASSIS_ENCODER_PPR * CHASSIS_ENCODER_QUAD * CHASSIS_GEAR_RATIO) /
                (UL_TWO_PI * CHASSIS_WHEEL_RADIUS_M);
            const float left_mps = cmd.vx_mps - cmd.wz_radps * half_track;
            const float right_mps = cmd.vx_mps + cmd.wz_radps * half_track;
            Motor_SetTargetSpeed(
                &g_motors[CHASSIS_MOTOR_LEFT], left_mps * counts_per_m);
            Motor_SetTargetSpeed(
                &g_motors[CHASSIS_MOTOR_RIGHT], right_mps * counts_per_m);
        }
    }

    for (uint8_t i = 0U; i < CHASSIS_MOTOR_COUNT; ++i) {
        (void) Motor_Update(&g_motors[i], dt_s);
    }

    ChassisFeedback_t fb = {
        .left_target_counts_s = g_motors[CHASSIS_MOTOR_LEFT].target_counts_s,
        .left_measured_counts_s = g_motors[CHASSIS_MOTOR_LEFT].measured_counts_s,
        .right_target_counts_s = g_motors[CHASSIS_MOTOR_RIGHT].target_counts_s,
        .right_measured_counts_s = g_motors[CHASSIS_MOTOR_RIGHT].measured_counts_s,
        .left_output = g_motors[CHASSIS_MOTOR_LEFT].control_output,
        .right_output = g_motors[CHASSIS_MOTOR_RIGHT].control_output,
        .left_total_counts = BSP_Encoder_GetTotal(g_motors[CHASSIS_MOTOR_LEFT].encoder),
        .right_total_counts = BSP_Encoder_GetTotal(g_motors[CHASSIS_MOTOR_RIGHT].encoder),
        .enabled = allow_run,
        .open_loop = allow_run && cmd.open_loop,
        .timestamp_ms = now_us / 1000U,
    };
    (void) TopicBus_Publish(g_fb_pub, &fb);
}
