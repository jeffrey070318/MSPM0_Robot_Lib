/**
 * @file daemon.c
 * @brief 静态池离线看门狗实现（无动态分配，中断喂狗安全）。
 */
#include "daemon.h"

#include <stddef.h>
#include <string.h>

#include "bsp_def.h"

static DaemonInstance_t g_daemon_pool[DAEMON_MAX_COUNT];
static uint8_t g_daemon_count;

void Daemon_Init(void)
{
    uint32_t primask = BSP_EnterCritical();
    memset(g_daemon_pool, 0, sizeof(g_daemon_pool));
    g_daemon_count = 0U;
    BSP_ExitCritical(primask);
}

DaemonInstance_t *Daemon_Register(const DaemonConfig_t *config)
{
    if (config == NULL) {
        return NULL;
    }

    uint32_t primask = BSP_EnterCritical();
    if (g_daemon_count >= DAEMON_MAX_COUNT) {
        BSP_ExitCritical(primask);
        return NULL;
    }

    DaemonInstance_t *ins = &g_daemon_pool[g_daemon_count++];
    ins->reload_count = (config->reload_count == 0U) ? 100U : config->reload_count;
    ins->count = config->init_count;
    ins->callback = config->callback;
    ins->owner_id = config->owner_id;
    ins->offline_notified = (config->init_count == 0U);
    ins->in_use = true;
    BSP_ExitCritical(primask);
    return ins;
}

void Daemon_Reload(DaemonInstance_t *instance)
{
    if ((instance == NULL) || !instance->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    instance->count = instance->reload_count;
    instance->offline_notified = false;
    BSP_ExitCritical(primask);
}

bool Daemon_IsOnline(const DaemonInstance_t *instance)
{
    return (instance != NULL) && instance->in_use && (instance->count > 0U);
}

void Daemon_Task(void)
{
    for (uint8_t i = 0U; i < g_daemon_count; ++i) {
        DaemonInstance_t *ins = &g_daemon_pool[i];
        if (!ins->in_use) {
            continue;
        }

        bool trigger_callback = false;
        uint32_t primask = BSP_EnterCritical();
        if (ins->count > 0U) {
            ins->count--;
            if (ins->count == 0U) {
                ins->offline_notified = true;
                trigger_callback = true;
            }
        }
        BSP_ExitCritical(primask);

        if (trigger_callback && (ins->callback != NULL)) {
            ins->callback(ins->owner_id);
        }
    }
}
