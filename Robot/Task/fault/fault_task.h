/**
 * @file fault_task.h
 * @brief 整机状态与故障分级声光指示任务。
 */
#ifndef ROBOT_FAULT_TASK_H
#define ROBOT_FAULT_TASK_H

#include <stdbool.h>
#include <stdint.h>

bool RobotFault_Init(void);
void RobotFault_Task(uint32_t now_us, float dt_s);

#endif
