/**
 * @file cli_task.c
 * @brief 静态命令表串口调试 Shell 实现（内置状态/电机/PID/调度查询命令）。
 */
#include "cli_task.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifndef BSP_HOST_TEST
#include "Robot.h"
#include "Robot_def.h"
#include "bsp_usart.h"
#include "robot_cmd.h"
#if ROBOT_CHASSIS_ACTIVE
#include "chassis_task.h"
#endif
#endif

typedef struct {
    const char *name;
    const char *help;
    Cli_CommandFn_t fn;
} Cli_Entry_t;

static Cli_Entry_t g_cmds[CLI_MAX_COMMANDS];
static uint8_t g_cmd_count;
static char g_line_buf[CLI_LINE_MAX_LEN];
static uint16_t g_line_len;
static Cli_WriteFn_t g_writer;
static void *g_writer_ctx;
static bool g_core_ready;

#ifndef BSP_HOST_TEST
static BSP_Usart_t *g_cli_uart;
#endif

void Cli_Print(const char *str)
{
    if ((str == NULL) || (g_writer == NULL)) {
        return;
    }
    size_t len = strlen(str);
    if (len > 0U) {
        g_writer(g_writer_ctx, str, (uint16_t) len);
    }
}

void Cli_Printf(const char *fmt, ...)
{
    if ((fmt == NULL) || (g_writer == NULL)) {
        return;
    }
    char out[96];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out, sizeof(out), fmt, ap);
    va_end(ap);
    if (n > 0) {
        uint16_t len = ((size_t) n >= sizeof(out))
            ? (uint16_t) (sizeof(out) - 1U)
            : (uint16_t) n;
        g_writer(g_writer_ctx, out, len);
    }
}

bool Cli_ParseFloat(const char *text, float *out)
{
    if ((text == NULL) || (out == NULL) || (*text == '\0')) {
        return false;
    }

    const char *p = text;
    bool neg = false;
    if (*p == '-') {
        neg = true;
        p++;
    } else if (*p == '+') {
        p++;
    }

    bool has_digit = false;
    float value = 0.0f;
    while ((*p >= '0') && (*p <= '9')) {
        has_digit = true;
        value = value * 10.0f + (float) (*p - '0');
        p++;
    }

    if (*p == '.') {
        p++;
        float scale = 0.1f;
        while ((*p >= '0') && (*p <= '9')) {
            has_digit = true;
            value += (float) (*p - '0') * scale;
            scale *= 0.1f;
            p++;
        }
    }

    if (!has_digit || (*p != '\0')) {
        return false;
    }
    *out = neg ? -value : value;
    return true;
}

static void CmdHelp(int argc, char *argv[])
{
    (void) argc;
    (void) argv;
    for (uint8_t i = 0U; i < g_cmd_count; ++i) {
        Cli_Printf("  %-8s %s\r\n", g_cmds[i].name,
            (g_cmds[i].help != NULL) ? g_cmds[i].help : "");
    }
}

#ifndef BSP_HOST_TEST
static void CmdStat(int argc, char *argv[])
{
    (void) argc;
    (void) argv;
    RobotStatus_t st = RobotCmd_GetStatus();
    Cli_Printf("state=%u flt=0x%04X lvl=%u mode=%u allow=%u\r\n",
        (unsigned) st.state, (unsigned) (st.faults & 0xFFFFU),
        (unsigned) st.fault_level, (unsigned) st.mode_index,
        st.chassis_output_allowed ? 1U : 0U);
}

static void CmdEnable(int argc, char *argv[])
{
    (void) argc;
    (void) argv;
    RobotCmd_RequestActive(true);
    Cli_Print("OK active requested\r\n");
}

static void CmdSafe(int argc, char *argv[])
{
    (void) argc;
    (void) argv;
    RobotCmd_RequestActive(false);
    Cli_Print("OK safe requested\r\n");
}

static void CmdClear(int argc, char *argv[])
{
    (void) argc;
    (void) argv;
    RobotCmd_ClearFault(~ROBOT_FAULT_INIT);
    Cli_Print("OK faults cleared\r\n");
}

static void CmdMotor(int argc, char *argv[])
{
    float left = 0.0f;
    float right = 0.0f;
    if ((argc != 3) || !Cli_ParseFloat(argv[1], &left) ||
        !Cli_ParseFloat(argv[2], &right)) {
        Cli_Print("usage: motor <left -1..1> <right -1..1>\r\n");
        return;
    }
    ChassisCommand_t cmd = {
        .open_loop_left = left,
        .open_loop_right = right,
        .open_loop = true,
        .enabled = true,
    };
    RobotCmd_SetChassisCommand(&cmd);
    Cli_Print("OK open-loop cmd set\r\n");
}

static void CmdSpeed(int argc, char *argv[])
{
    float vx = 0.0f;
    float wz = 0.0f;
    if ((argc != 3) || !Cli_ParseFloat(argv[1], &vx) ||
        !Cli_ParseFloat(argv[2], &wz)) {
        Cli_Print("usage: speed <vx_mps> <wz_radps>\r\n");
        return;
    }
    ChassisCommand_t cmd = {
        .vx_mps = vx,
        .wz_radps = wz,
        .open_loop = false,
        .enabled = true,
    };
    RobotCmd_SetChassisCommand(&cmd);
    Cli_Print("OK speed cmd set\r\n");
}

#if ROBOT_CHASSIS_ACTIVE
static void CmdPid(int argc, char *argv[])
{
    float kp = 0.0f;
    float ki = 0.0f;
    float kd = 0.0f;
    if ((argc != 4) || !Cli_ParseFloat(argv[1], &kp) ||
        !Cli_ParseFloat(argv[2], &ki) || !Cli_ParseFloat(argv[3], &kd)) {
        Cli_Print("usage: pid <kp> <ki> <kd>\r\n");
        return;
    }
    if (Chassis_SetSpeedPid(kp, ki, kd)) {
        Cli_Print("OK pid updated\r\n");
    } else {
        Cli_Print("ERR pid invalid\r\n");
    }
}
#endif

static void CmdSched(int argc, char *argv[])
{
    (void) argc;
    (void) argv;
    const RobotScheduler_t *s = RobotGetScheduler();
    if (s == NULL) {
        return;
    }
    for (uint8_t i = 0U; i < s->task_count; ++i) {
        const RobotSchedTask_t *t = &s->tasks[i];
        Cli_Printf("  %-8s max=%luus ovr=%lu runs=%lu\r\n",
            (t->name != NULL) ? t->name : "?",
            (unsigned long) t->max_exec_us,
            (unsigned long) t->overrun_count,
            (unsigned long) t->run_count);
    }
}
#endif

void Cli_CoreInit(void)
{
    memset(g_cmds, 0, sizeof(g_cmds));
    memset(g_line_buf, 0, sizeof(g_line_buf));
    g_cmd_count = 0U;
    g_line_len = 0U;
    g_core_ready = true;

    (void) Cli_Register("help", "list commands", CmdHelp);
#ifndef BSP_HOST_TEST
    (void) Cli_Register("stat", "show robot status", CmdStat);
    (void) Cli_Register("enable", "enter ACTIVE state", CmdEnable);
    (void) Cli_Register("safe", "enter SAFE state", CmdSafe);
    (void) Cli_Register("clear", "clear recoverable faults", CmdClear);
    (void) Cli_Register("motor", "open-loop motor <L> <R>", CmdMotor);
    (void) Cli_Register("speed", "closed-loop speed <vx> <wz>", CmdSpeed);
#if ROBOT_CHASSIS_ACTIVE
    (void) Cli_Register("pid", "tune chassis pid <kp> <ki> <kd>", CmdPid);
#endif
    (void) Cli_Register("sched", "show task timing stats", CmdSched);
#endif
}

void Cli_SetWriter(Cli_WriteFn_t writer, void *ctx)
{
    g_writer = writer;
    g_writer_ctx = ctx;
}

bool Cli_Register(const char *name, const char *help, Cli_CommandFn_t fn)
{
    if (!g_core_ready || (name == NULL) || (*name == '\0') || (fn == NULL)) {
        return false;
    }
    for (uint8_t i = 0U; i < g_cmd_count; ++i) {
        if (strcmp(g_cmds[i].name, name) == 0) {
            return false;
        }
    }
    if (g_cmd_count >= CLI_MAX_COMMANDS) {
        return false;
    }
    g_cmds[g_cmd_count].name = name;
    g_cmds[g_cmd_count].help = help;
    g_cmds[g_cmd_count].fn = fn;
    g_cmd_count++;
    return true;
}

bool Cli_ExecLine(const char *line)
{
    if (!g_core_ready || (line == NULL)) {
        return false;
    }

    char copy[CLI_LINE_MAX_LEN];
    size_t len = strlen(line);
    if (len >= sizeof(copy)) {
        len = sizeof(copy) - 1U;
    }
    memcpy(copy, line, len);
    copy[len] = '\0';

    char *argv[CLI_MAX_ARGS];
    int argc = 0;
    char *p = copy;
    while (*p != '\0') {
        while ((*p == ' ') || (*p == '\t') || (*p == '\r') || (*p == '\n')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (argc < (int) CLI_MAX_ARGS) {
            argv[argc++] = p;
        }
        while ((*p != '\0') && (*p != ' ') && (*p != '\t') &&
               (*p != '\r') && (*p != '\n')) {
            p++;
        }
        if (*p != '\0') {
            *p++ = '\0';
        }
    }

    if (argc == 0) {
        return true;
    }

    for (uint8_t i = 0U; i < g_cmd_count; ++i) {
        if (strcmp(g_cmds[i].name, argv[0]) == 0) {
            g_cmds[i].fn(argc, argv);
            return true;
        }
    }

    Cli_Printf("unknown: %s\r\n", argv[0]);
    return false;
}

void Cli_FeedBytes(const uint8_t *bytes, uint16_t len)
{
    if (!g_core_ready || (bytes == NULL) || (len == 0U)) {
        return;
    }

    for (uint16_t i = 0U; i < len; ++i) {
        char ch = (char) bytes[i];
        if ((ch == '\r') || (ch == '\n')) {
            if (g_line_len > 0U) {
                g_line_buf[g_line_len] = '\0';
                (void) Cli_ExecLine(g_line_buf);
                g_line_len = 0U;
                Cli_Print("> ");
            }
        } else if ((ch == '\b') || (ch == 0x7F)) {
            if (g_line_len > 0U) {
                g_line_len--;
            }
        } else if ((ch >= ' ') && (ch <= '~')) {
            if (g_line_len < (CLI_LINE_MAX_LEN - 1U)) {
                g_line_buf[g_line_len++] = ch;
            }
        }
    }
}

#ifndef BSP_HOST_TEST
static void CliUartWriter(void *ctx, const char *data, uint16_t len)
{
    BSP_Usart_t *u = (BSP_Usart_t *) ctx;
    if ((u == NULL) || (data == NULL) || (len == 0U)) {
        return;
    }
    /* 优先走阻塞短发保证连续多行帮助信息不丢包，仅在 DEBUG 调试时启用。 */
    (void) BSP_Usart_Send(u, (const uint8_t *) data, len, BSP_UART_TX_BLOCKING);
}

bool Cli_Init(void)
{
    Cli_CoreInit();
    g_cli_uart = BSP_Usart_Get(ROBOT_CLI_UART_ID);
    if (g_cli_uart == NULL) {
        BSP_UsartConfig_t cfg = {
            .id = ROBOT_CLI_UART_ID,
            .rx_chunk_size = 32U,
        };
        g_cli_uart = BSP_Usart_Register(&cfg);
    }
    if (g_cli_uart == NULL) {
        return false;
    }
    Cli_SetWriter(CliUartWriter, g_cli_uart);
    Cli_Print("\r\nMSPM0 Robot CLI ready (type 'help')\r\n> ");
    return true;
}

void Cli_Task(uint32_t now_us, float dt_s)
{
    (void) now_us;
    (void) dt_s;
    if (g_cli_uart == NULL) {
        return;
    }
    uint8_t buf[32];
    uint16_t n = BSP_Usart_Read(g_cli_uart, buf, (uint16_t) sizeof(buf));
    if (n > 0U) {
        Cli_FeedBytes(buf, n);
    }
}
#endif
