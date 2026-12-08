/**
 * @file chassis_task.h
 * @brief 通用两轮差速底盘控制任务接口。
 */
#ifndef ROBOT_CHASSIS_TASK_H
#define ROBOT_CHASSIS_TASK_H

#include <stdbool.h>
#include <stdint.h>

bool Chassis_Init(void);
void Chassis_Task(uint32_t now_us, float dt_s);
void Chassis_EmergencyStop(void);
bool Chassis_SetSpeedPid(float kp, float ki, float kd);

#endif
