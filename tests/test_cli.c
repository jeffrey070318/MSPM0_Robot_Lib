#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "cli_task.h"

static char g_capture[256];
static size_t g_capture_len;
static float g_custom_val;
static int g_custom_hits;

static void CaptureWriter(void *ctx, const char *data, uint16_t len)
{
    (void) ctx;
    for (uint16_t i = 0U; i < len; ++i) {
        if (g_capture_len < (sizeof(g_capture) - 1U)) {
            g_capture[g_capture_len++] = data[i];
            g_capture[g_capture_len] = '\0';
        }
    }
}

static void CmdGain(int argc, char *argv[])
{
    float v = 0.0f;
    if ((argc == 2) && Cli_ParseFloat(argv[1], &v)) {
        g_custom_val = v;
        g_custom_hits++;
        Cli_Print("GAIN_OK\r\n");
    }
}

int main(void)
{
    Cli_CoreInit();
    Cli_SetWriter(CaptureWriter, NULL);

    /* 轻量浮点解析覆盖正负小数与非法串拦截。 */
    float x = 0.0f;
    assert(Cli_ParseFloat("-0.125", &x) && (fabsf(x - (-0.125f)) < 1e-5f));
    assert(Cli_ParseFloat("+42", &x) && (fabsf(x - 42.0f) < 1e-5f));
    assert(!Cli_ParseFloat("12.3a", &x));
    assert(!Cli_ParseFloat("", &x));

    assert(Cli_Register("gain", "set custom gain", CmdGain));
    /* 不允许同名重复注册。 */
    assert(!Cli_Register("gain", "dup", CmdGain));

    /* 验证退格编辑 + 字节流分片输入 + 自定义命令触发。 */
    const char *input = "gaix\bn -2.5\r\n";
    Cli_FeedBytes((const uint8_t *) input, (uint16_t) strlen(input));
    assert(g_custom_hits == 1);
    assert(fabsf(g_custom_val - (-2.5f)) < 1e-5f);
    assert(strstr(g_capture, "GAIN_OK") != NULL);

    /* 未知命令返回 false 并打印 unknown。 */
    g_capture_len = 0U;
    g_capture[0] = '\0';
    assert(!Cli_ExecLine("nonexistent"));
    assert(strstr(g_capture, "unknown:") != NULL);
    return 0;
}
