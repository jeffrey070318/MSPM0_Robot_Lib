/**
 * @file daemon.h
 * @brief 静态对象池离线看门狗，统一监控传感器、通信与执行器在线状态。
 */
#ifndef DAEMON_H
#define DAEMON_H

#include <stdbool.h>
#include <stdint.h>

#define DAEMON_MAX_COUNT 16U

typedef void (*DaemonOfflineCallback_t)(void *owner_id);

typedef struct {
    uint16_t reload_count; /* 喂狗重载拍数，与 Daemon_Task 周期相乘即超时时间 */
    uint16_t init_count;   /* 上电初始倒计时；0 表示默认离线，收到真实帧后转在线 */
    DaemonOfflineCallback_t callback;
    void *owner_id;
} DaemonConfig_t;

typedef struct {
    uint16_t reload_count;
    volatile uint16_t count;
    DaemonOfflineCallback_t callback;
    void *owner_id;
    bool offline_notified;
    bool in_use;
} DaemonInstance_t;

void Daemon_Init(void);
DaemonInstance_t *Daemon_Register(const DaemonConfig_t *config);
void Daemon_Reload(DaemonInstance_t *instance);
bool Daemon_IsOnline(const DaemonInstance_t *instance);

/* 由周期调度器固定节拍（如 10 ms）调用，递减各实例计数并触发离线回调。 */
void Daemon_Task(void);

#endif
