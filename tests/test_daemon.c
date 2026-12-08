#include <assert.h>
#include <stdint.h>

#include "daemon.h"

static uint32_t g_offline_hits;
static void *g_last_owner;

static void OnOffline(void *owner)
{
    g_offline_hits++;
    g_last_owner = owner;
}

int main(void)
{
    Daemon_Init();
    int marker = 42;

    DaemonConfig_t cfg = {
        .reload_count = 3U,
        .init_count = 0U,
        .callback = OnOffline,
        .owner_id = &marker,
    };
    DaemonInstance_t *d = Daemon_Register(&cfg);
    assert(d != NULL);
    assert(!Daemon_IsOnline(d));

    Daemon_Reload(d);
    assert(Daemon_IsOnline(d));

    Daemon_Task();
    Daemon_Task();
    assert(Daemon_IsOnline(d));
    assert(g_offline_hits == 0U);

    /* 第三拍倒计时归零，仅触发一次离线回调。 */
    Daemon_Task();
    assert(!Daemon_IsOnline(d));
    assert(g_offline_hits == 1U);
    assert(g_last_owner == &marker);

    Daemon_Task();
    assert(g_offline_hits == 1U);

    Daemon_Reload(d);
    assert(Daemon_IsOnline(d));
    return 0;
}
