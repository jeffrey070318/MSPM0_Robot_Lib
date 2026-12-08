#include <assert.h>
#include <math.h>
#include <stdint.h>

#include "Robot_task.h"

static uint32_t g_fake_us;
static uint32_t g_fast_runs;
static uint32_t g_slow_runs;
static float g_last_slow_dt;

static uint32_t FakeNowUs(void)
{
    return g_fake_us;
}

static void FastTask(uint32_t now_us, float dt_s)
{
    (void) now_us;
    (void) dt_s;
    g_fast_runs++;
    g_fake_us += 100U;
}

static void SlowTask(uint32_t now_us, float dt_s)
{
    (void) now_us;
    g_slow_runs++;
    g_last_slow_dt = dt_s;
    g_fake_us += 200U;
}

int main(void)
{
    RobotScheduler_t sched;
    RobotSched_Init(&sched, FakeNowUs);
    assert(RobotSched_Add(&sched, "fast", FastTask, 0U));
    assert(RobotSched_Add(&sched, "slow", SlowTask, 5000U));

    /* 首次步进两个任务均立即执行一次。 */
    RobotSched_Step(&sched);
    assert(g_fast_runs == 1U);
    assert(g_slow_runs == 1U);
    assert(sched.tasks[0].max_exec_us == 100U);
    assert(sched.tasks[1].max_exec_us == 200U);

    /* 未到 5 ms 周期时仅 0 周期任务执行。 */
    g_fake_us = 3000U;
    RobotSched_Step(&sched);
    assert(g_fast_runs == 2U);
    assert(g_slow_runs == 1U);

    /* 到达 5 ms 正常触发。 */
    g_fake_us = 5200U;
    RobotSched_Step(&sched);
    assert(g_slow_runs == 2U);
    assert(sched.tasks[1].overrun_count == 0U);

    /* 大幅跳变超期后记录 overrun 并重同步，不连续补跑多拍。 */
    g_fake_us = 25000U;
    RobotSched_Step(&sched);
    assert(g_slow_runs == 3U);
    assert(sched.tasks[1].overrun_count == 1U);
    assert(g_last_slow_dt > 0.015f);

    g_fake_us = 26000U;
    RobotSched_Step(&sched);
    assert(g_slow_runs == 3U);
    return 0;
}
