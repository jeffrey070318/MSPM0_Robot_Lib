/**
 * @file robot_cmd.h
 * @brief 整机状态机、故障分级与模块输出许可仲裁层。
 */
#ifndef ROBOT_CMD_H
#define ROBOT_CMD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    ROBOT_STATE_BOOT = 0,   /* 上电初始化中，所有执行器保持安全停止 */
    ROBOT_STATE_SAFE,       /* 安全待机，等待人工确认或使能 */
    ROBOT_STATE_READY,      /* 必需模块已就绪，允许进入运行态 */
    ROBOT_STATE_ACTIVE,     /* 正常工作态，放行各模块出力 */
    ROBOT_STATE_FAULT,      /* 整机故障锁止，需清除故障并重新确认后恢复 */
} RobotSystemState_e;

typedef enum {
    ROBOT_FAULT_LEVEL_NONE = 0,
    ROBOT_FAULT_LEVEL_WARNING,     /* 仅提示，不中断控制 */
    ROBOT_FAULT_LEVEL_MODULE_STOP, /* 单模块停机降级 */
    ROBOT_FAULT_LEVEL_ROBOT_STOP,  /* 整机立即卸力锁止 */
} RobotFaultLevel_e;

enum {
    ROBOT_FAULT_INIT    = 1U << 0,
    ROBOT_FAULT_CHASSIS = 1U << 1,
    ROBOT_FAULT_IMU     = 1U << 2,
    ROBOT_FAULT_VISION  = 1U << 3,
    ROBOT_FAULT_ZDT     = 1U << 4,
    ROBOT_FAULT_OVERRUN = 1U << 5,
};

/* 整机安全状态快照（发布至 TOPIC_ROBOT_STATUS）。 */
typedef struct {
    RobotSystemState_e state;
    RobotFaultLevel_e fault_level;
    uint32_t faults;
    uint32_t timestamp_ms;
    uint32_t sequence;
    uint8_t mode_index;
    bool init_ok;
    bool chassis_output_allowed;
    bool actuator_output_allowed;
} RobotStatus_t;

/* 通用差速底盘控制指令（发布至 TOPIC_CHASSIS_COMMAND）。 */
typedef struct {
    float vx_mps;           /* 期望前向线速度，单位 m/s，向前为正 */
    float wz_radps;         /* 期望偏航角速度，单位 rad/s，逆时针为正 */
    float open_loop_left;   /* 开环调试左轮归一化输出 [-1, 1] */
    float open_loop_right;  /* 开环调试右轮归一化输出 [-1, 1] */
    bool enabled;
    bool open_loop;
    uint32_t timestamp_ms;
} ChassisCommand_t;

/* 底盘实时反馈快照（发布至 TOPIC_CHASSIS_FEEDBACK）。 */
typedef struct {
    float left_target_counts_s;
    float left_measured_counts_s;
    float right_target_counts_s;
    float right_measured_counts_s;
    float left_output;
    float right_output;
    int32_t left_total_counts;
    int32_t right_total_counts;
    bool enabled;
    bool open_loop;
    uint32_t timestamp_ms;
} ChassisFeedback_t;

bool RobotCmd_Init(bool system_init_ok);
void RobotCmd_Task(uint32_t now_us, float dt_s);
void RobotCmd_ReportFault(uint32_t fault_mask, RobotFaultLevel_e level);
void RobotCmd_ClearFault(uint32_t fault_mask);
void RobotCmd_SetChassisCommand(const ChassisCommand_t *cmd);
void RobotCmd_RequestActive(bool active);
RobotStatus_t RobotCmd_GetStatus(void);

#endif
