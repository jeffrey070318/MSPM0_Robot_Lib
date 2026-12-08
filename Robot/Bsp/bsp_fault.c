/**
 * @file bsp_fault.c
 * @brief 致命异常安全停机分发实现。
 */
#include "bsp_fault.h"

#include <stddef.h>

#include "bsp_def.h"

volatile BSP_FaultReason_e g_bsp_fault_reason = BSP_FAULT_NONE;
volatile uint32_t g_bsp_fault_count;

static BSP_SafeStopFn_t g_safe_stop_hooks[BSP_FAULT_MAX_HOOKS];
static uint8_t g_hook_count;
static volatile bool g_in_fault_trap;

bool BSP_Fault_RegisterSafeStop(BSP_SafeStopFn_t fn)
{
    if (fn == NULL) {
        return false;
    }

    uint32_t primask = BSP_EnterCritical();
    for (uint8_t i = 0U; i < g_hook_count; ++i) {
        if (g_safe_stop_hooks[i] == fn) {
            BSP_ExitCritical(primask);
            return true;
        }
    }
    if (g_hook_count >= BSP_FAULT_MAX_HOOKS) {
        BSP_ExitCritical(primask);
        return false;
    }
    g_safe_stop_hooks[g_hook_count++] = fn;
    BSP_ExitCritical(primask);
    return true;
}

__attribute__((noreturn)) void BSP_Fault_Trap(BSP_FaultReason_e reason)
{
    (void) BSP_EnterCritical();
    g_bsp_fault_reason = reason;
    g_bsp_fault_count++;

    /* 防重入：若停机回调自身再次触发异常，直接锁死不再递归。 */
    if (!g_in_fault_trap) {
        g_in_fault_trap = true;
        for (uint8_t i = 0U; i < g_hook_count; ++i) {
            if (g_safe_stop_hooks[i] != NULL) {
                g_safe_stop_hooks[i]();
            }
        }
    }

    for (;;) {
    }
}
