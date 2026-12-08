/**
 * @file oled_task.h
 * @brief 非阻塞按页增量刷新的 OLED 状态显示任务。
 */
#ifndef ROBOT_OLED_TASK_H
#define ROBOT_OLED_TASK_H

#include <stdbool.h>
#include <stdint.h>

bool OledTask_Init(void);
void OledTask_Step(uint32_t now_us, float dt_s);

#endif
