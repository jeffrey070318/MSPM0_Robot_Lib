/**
 * @file Robot.h
 * @brief 整机裸机框架唯一启动与主循环入口。
 */
#ifndef ROBOT_H
#define ROBOT_H

#include "Robot_task.h"

void RobotInit(void);
void RobotLoop(void);
const RobotScheduler_t *RobotGetScheduler(void);

/* 赛题应用层可选覆写的弱钩子：在基础模块初始化完成后、开中断前调用。 */
bool App_Init(void);
void App_RegisterTasks(RobotScheduler_t *sched);

#endif
