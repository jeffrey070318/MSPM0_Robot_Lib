/**
 * @file Robot.c
 * @brief 裸机总控装配：按 Robot_def.h 初始化启用模块并装填协作式周期调度表。
 */
#include "Robot.h"

#include "Robot_def.h"
#include "bsp_def.h"
#include "bsp_init.h"
#include "bsp_time.h"
#include "daemon.h"
#include "debug_probe.h"
#include "fault_task.h"
#include "robot_cmd.h"
#include "topic_bus.h"

#if ROBOT_CHASSIS_ACTIVE
#include "chassis_task.h"
#endif

#if ROBOT_OLED_ACTIVE
#include "oled_task.h"
#endif

#if ROBOT_CLI_ACTIVE
#include "cli_task.h"
#endif

#if ROBOT_IMU_ACTIVE
#include "jy901s.h"
static JY901S_Device_t g_imu;
static TopicPublisher_t *g_imu_pub;
#endif

#if ROBOT_VISION_ACTIVE
#include "vision.h"
static Vision_Device_t g_vision;
static TopicPublisher_t *g_vision_pub;
#endif

#if ROBOT_ZDT_ACTIVE
#include "zdt.h"
static ZDT_Bus_t g_zdt_bus;
static ZDT_Motor_t g_zdt_motor;
static TopicPublisher_t *g_zdt_pub;
#endif

#if ROBOT_BENCH_ACTIVE
#include "bench_task.h"
#endif

static RobotScheduler_t g_scheduler;

__attribute__((weak)) bool App_Init(void)
{
    return true;
}

__attribute__((weak)) void App_RegisterTasks(RobotScheduler_t *sched)
{
    (void) sched;
}

#if !ROBOT_BENCH_ACTIVE
static void DaemonSchedTask(uint32_t now_us, float dt_s)
{
    (void) now_us;
    (void) dt_s;
    Daemon_Task();
}
#endif

#if ROBOT_IMU_ACTIVE
static void ImuSchedTask(uint32_t now_us, float dt_s)
{
    (void) dt_s;
    uint32_t now_ms = now_us / 1000U;
    if (JY901S_ReadAll(&g_imu, now_ms) == BSP_OK) {
        (void) TopicBus_Publish(g_imu_pub, &g_imu.sample);
        RobotCmd_ClearFault(ROBOT_FAULT_IMU);
    } else if (!JY901S_IsOnline(&g_imu)) {
        RobotCmd_ReportFault(ROBOT_FAULT_IMU, ROBOT_FAULT_LEVEL_WARNING);
    }
}
#endif

#if ROBOT_VISION_ACTIVE
static void VisionSchedTask(uint32_t now_us, float dt_s)
{
    (void) dt_s;
    uint32_t now_ms = now_us / 1000U;
    (void) Vision_Poll(&g_vision, now_ms);
    Vision_Data_t latest = {0};
    if (Vision_GetLatest(&g_vision, now_ms, 150U, &latest)) {
        (void) TopicBus_Publish(g_vision_pub, &latest);
        RobotCmd_ClearFault(ROBOT_FAULT_VISION);
    } else if (!Vision_IsOnline(&g_vision)) {
        RobotCmd_ReportFault(ROBOT_FAULT_VISION, ROBOT_FAULT_LEVEL_WARNING);
    }
}
#endif

#if ROBOT_ZDT_ACTIVE
static void ZdtSchedTask(uint32_t now_us, float dt_s)
{
    (void) dt_s;
    ZDTBus_PollBspUart(&g_zdt_bus, now_us / 1000U);
    ZDT_MotorStatus_t st = {0};
    if (ZDTMotor_GetStatus(&g_zdt_motor, &st)) {
        (void) TopicBus_Publish(g_zdt_pub, &st);
    }
}
#endif

void RobotInit(void)
{
    __disable_irq();

    BSP_Init();
    Daemon_Init();
    TopicBus_Init();
    RobotSched_Init(&g_scheduler, BSP_Time_GetUs);

#if ROBOT_BENCH_ACTIVE
    (void) Bench_Init();
    (void) RobotSched_Add(&g_scheduler, "bench", Bench_Task, ROBOT_PERIOD_BENCH_US);
#else
    bool init_ok = true;

#if ROBOT_CHASSIS_ACTIVE
    init_ok = Chassis_Init() && init_ok;
#endif
#if ROBOT_OLED_ACTIVE
    (void) OledTask_Init();
#endif
#if ROBOT_IMU_ACTIVE
    g_imu_pub = TopicBus_RegisterPublisher(TOPIC_IMU_SAMPLE, sizeof(JY901S_Sample_t));
    init_ok = (g_imu_pub != NULL) &&
              JY901S_Init(&g_imu, ROBOT_IMU_I2C_ID, JY901S_DEFAULT_I2C_ADDR, 30U) &&
              init_ok;
#endif
#if ROBOT_VISION_ACTIVE
    g_vision_pub =
        TopicBus_RegisterPublisher(TOPIC_VISION_SAMPLE, sizeof(Vision_Data_t));
    init_ok = (g_vision_pub != NULL) &&
              Vision_Init(&g_vision, ROBOT_VISION_UART_ID, 30U) && init_ok;
#endif
#if ROBOT_ZDT_ACTIVE
    g_zdt_pub =
        TopicBus_RegisterPublisher(TOPIC_ZDT_FEEDBACK, sizeof(ZDT_MotorStatus_t));
    ZDT_MotorConfig_t zcfg = {.address = 1U, .invert_direction = false};
    init_ok = (g_zdt_pub != NULL) &&
              (ZDTBus_InitWithBspUart(&g_zdt_bus, ROBOT_ZDT_UART_ID, 20U) == ZDT_OK) &&
              (ZDTMotor_Register(&g_zdt_motor, &g_zdt_bus, &zcfg) == ZDT_OK) &&
              init_ok;
#endif

#if ROBOT_CLI_ACTIVE
    (void) Cli_Init();
#endif
    init_ok = App_Init() && init_ok;
    init_ok = RobotCmd_Init(init_ok) && init_ok;
    (void) DebugProbe_Init();
#if ROBOT_ALARM_ACTIVE
    (void) RobotFault_Init();
#endif

    /* 按实时优先级装配周期调度表：通信轮询 -> 控制环 -> 仲裁/看护 -> 应用 -> 调试/显示。 */
#if ROBOT_VISION_ACTIVE
    (void) RobotSched_Add(&g_scheduler, "vision", VisionSchedTask, 0U);
#endif
#if ROBOT_ZDT_ACTIVE
    (void) RobotSched_Add(&g_scheduler, "zdt", ZdtSchedTask, 0U);
#endif
#if ROBOT_IMU_ACTIVE
    (void) RobotSched_Add(&g_scheduler, "imu", ImuSchedTask, 5000U);
#endif
#if ROBOT_CHASSIS_ACTIVE
    (void) RobotSched_Add(
        &g_scheduler, "chassis", Chassis_Task, ROBOT_PERIOD_CHASSIS_US);
#endif
    (void) RobotSched_Add(
        &g_scheduler, "cmd", RobotCmd_Task, ROBOT_PERIOD_CMD_US);
    (void) RobotSched_Add(
        &g_scheduler, "daemon", DaemonSchedTask, ROBOT_PERIOD_DAEMON_US);
#if ROBOT_ALARM_ACTIVE
    (void) RobotSched_Add(
        &g_scheduler, "fault", RobotFault_Task, ROBOT_PERIOD_FAULT_US);
#endif
    App_RegisterTasks(&g_scheduler);
#if ROBOT_CLI_ACTIVE
    (void) RobotSched_Add(&g_scheduler, "cli", Cli_Task, ROBOT_PERIOD_CLI_US);
#endif
    (void) RobotSched_Add(
        &g_scheduler, "debug", DebugProbe_Task, ROBOT_PERIOD_DEBUG_US);
#if ROBOT_OLED_ACTIVE
    (void) RobotSched_Add(
        &g_scheduler, "oled", OledTask_Step, ROBOT_PERIOD_OLED_US);
#endif
#endif

    __enable_irq();
}

void RobotLoop(void)
{
    RobotSched_Step(&g_scheduler);
}

const RobotScheduler_t *RobotGetScheduler(void)
{
    return &g_scheduler;
}
