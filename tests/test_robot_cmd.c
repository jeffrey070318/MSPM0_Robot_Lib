#include <assert.h>
#include <stdint.h>

#include "robot_cmd.h"
#include "topic_bus.h"

int main(void)
{
    TopicBus_Init();
    assert(RobotCmd_Init(true));

    TopicSubscriber_t *cmd_sub = TopicBus_RegisterSubscriber(
        TOPIC_CHASSIS_COMMAND, sizeof(ChassisCommand_t));
    assert(cmd_sub != NULL);

    /* 默认处于 SAFE 态，即便下发速度指令也必须强制清零。 */
    ChassisCommand_t req = {.vx_mps = 0.5f, .wz_radps = 0.2f, .enabled = true};
    RobotCmd_SetChassisCommand(&req);
    RobotCmd_Task(10000U, 0.01f);

    RobotStatus_t st = RobotCmd_GetStatus();
    ChassisCommand_t out_cmd = {0};
    assert(st.state == ROBOT_STATE_SAFE);
    assert(!st.chassis_output_allowed);
    assert(TopicBus_ReadLatest(cmd_sub, &out_cmd));
    assert(!out_cmd.enabled);
    assert(out_cmd.vx_mps == 0.0f);

    /* 请求激活后放行输出；WARNING 级别不阻断控制。 */
    RobotCmd_RequestActive(true);
    RobotCmd_ReportFault(ROBOT_FAULT_IMU, ROBOT_FAULT_LEVEL_WARNING);
    RobotCmd_Task(20000U, 0.01f);
    st = RobotCmd_GetStatus();
    assert(st.state == ROBOT_STATE_ACTIVE);
    assert(st.chassis_output_allowed);
    assert(TopicBus_ReadLatest(cmd_sub, &out_cmd));
    assert(out_cmd.enabled);
    assert(out_cmd.vx_mps == 0.5f);

    /* MODULE_STOP 仅封禁底盘出力，整机仍可保持提示。 */
    RobotCmd_ReportFault(ROBOT_FAULT_CHASSIS, ROBOT_FAULT_LEVEL_MODULE_STOP);
    RobotCmd_Task(30000U, 0.01f);
    st = RobotCmd_GetStatus();
    assert(!st.chassis_output_allowed);
    assert(TopicBus_ReadLatest(cmd_sub, &out_cmd));
    assert(!out_cmd.enabled);

    /* ROBOT_STOP 立即锁止整机到 FAULT；清除后回落 SAFE 等待重新确认。 */
    RobotCmd_ReportFault(ROBOT_FAULT_OVERRUN, ROBOT_FAULT_LEVEL_ROBOT_STOP);
    RobotCmd_Task(40000U, 0.01f);
    assert(RobotCmd_GetStatus().state == ROBOT_STATE_FAULT);

    RobotCmd_ClearFault(ROBOT_FAULT_OVERRUN | ROBOT_FAULT_CHASSIS | ROBOT_FAULT_IMU);
    RobotCmd_Task(50000U, 0.01f);
    assert(RobotCmd_GetStatus().state == ROBOT_STATE_SAFE);
    return 0;
}
