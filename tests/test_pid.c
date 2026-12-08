#include <assert.h>
#include <math.h>

#include "pid.h"
#include "user_lib.h"

int main(void)
{
    PID_Config_t cfg = {
        .kp = 2.0f,
        .ki = 10.0f,
        .kd = 0.5f,
        .output_limit = 5.0f,
        .integral_limit = 4.0f,
        .deadband = 0.1f,
        .derivative_lpf_rc = 0.0f,
        .output_lpf_rc = 0.0f,
        .error_period = 0.0f,
        .max_dt_s = 0.1f,
        .derivative_on_measurement = true,
    };
    PID_Controller_t pid;
    assert(PID_Init(&pid, &cfg));

    /* 死区内输出为 0。 */
    assert(PID_Update(&pid, 1.0f, 0.95f, 0.01f) == 0.0f);

    /* 阶跃大误差饱和后积分应冻结，不发生积分风暴。 */
    float out1 = PID_Update(&pid, 10.0f, 0.0f, 0.01f);
    assert(out1 == 5.0f);
    assert(pid.saturated);
    assert(pid.i_out == 0.0f);

    /* 超大 dt 触发坏输入保护并清零输出。 */
    assert(PID_Update(&pid, 1.0f, 0.0f, 0.5f) == 0.0f);
    assert(pid.status == PID_STATUS_BAD_INPUT);

    /* 周期折回：目标 +170 deg、测量 -170 deg，最短误差应为 -20 deg。 */
    cfg.kp = 1.0f;
    cfg.ki = 0.0f;
    cfg.kd = 0.0f;
    cfg.output_limit = 100.0f;
    cfg.deadband = 0.0f;
    cfg.error_period = 360.0f;
    assert(PID_Init(&pid, &cfg));
    float wrap_out = PID_Update(&pid, 170.0f, -170.0f, 0.01f);
    assert(fabsf(wrap_out - (-20.0f)) < 1e-4f);

    /* 外部角速度微分：D = -kd * measure_rate。 */
    cfg.kd = 2.0f;
    cfg.error_period = 0.0f;
    assert(PID_Init(&pid, &cfg));
    float ext_out = PID_UpdateExternal(&pid, 0.0f, 0.0f, 3.0f, 0.01f);
    assert(fabsf(ext_out - (-6.0f)) < 1e-4f);
    return 0;
}
