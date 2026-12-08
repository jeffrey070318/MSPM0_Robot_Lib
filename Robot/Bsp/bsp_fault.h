/**
 * @file bsp_fault.h
 * @brief 致命故障与 HardFault 安全停机钩子（崩溃前立即切断电机等执行器输出）。
 */
#ifndef BSP_FAULT_H
#define BSP_FAULT_H

#include <stdbool.h>
#include <stdint.h>

#define BSP_FAULT_MAX_HOOKS 4U

typedef enum {
    BSP_FAULT_NONE = 0,
    BSP_FAULT_HARDFAULT = 1,
    BSP_FAULT_NMI = 2,
    BSP_FAULT_ASSERT = 3,
} BSP_FaultReason_e;

typedef void (*BSP_SafeStopFn_t)(void);

extern volatile BSP_FaultReason_e g_bsp_fault_reason;
extern volatile uint32_t g_bsp_fault_count;

/* 注册致命异常安全停机回调（如底盘紧急停机），仅允许无阻塞寄存器操作。 */
bool BSP_Fault_RegisterSafeStop(BSP_SafeStopFn_t fn);

/* 关中断、执行全部安全停机回调并锁死，便于 SWD 查明现场。 */
__attribute__((noreturn)) void BSP_Fault_Trap(BSP_FaultReason_e reason);

#endif
