/**
 * @file cli_task.h
 * @brief 零动态分配静态命令表串口调试 Shell（供现场免烧录调参、查态与单测）。
 */
#ifndef ROBOT_CLI_TASK_H
#define ROBOT_CLI_TASK_H

#include <stdbool.h>
#include <stdint.h>

#define CLI_MAX_COMMANDS 16U
#define CLI_LINE_MAX_LEN 80U
#define CLI_MAX_ARGS     6U

typedef void (*Cli_CommandFn_t)(int argc, char *argv[]);
typedef void (*Cli_WriteFn_t)(void *ctx, const char *data, uint16_t len);

/* 初始化 CLI 核心（可配合 Cli_SetWriter 在主机单测中运行）。 */
void Cli_CoreInit(void);
void Cli_SetWriter(Cli_WriteFn_t writer, void *ctx);

/* 注册自定义串口命令（静态池，建议在 App_Init 中调用）。 */
bool Cli_Register(const char *name, const char *help, Cli_CommandFn_t fn);

/* 轻量格式化输出（不使用浮点 printf，避免链接 10 KB _printf_float）。 */
void Cli_Print(const char *str);
void Cli_Printf(const char *fmt, ...);

/* 轻量浮点解析工具，供自定义调参命令解析小数参数。 */
bool Cli_ParseFloat(const char *text, float *out);

/* 喂入字节流或直接执行整行命令。 */
void Cli_FeedBytes(const uint8_t *bytes, uint16_t len);
bool Cli_ExecLine(const char *line);

#ifndef BSP_HOST_TEST
bool Cli_Init(void);
void Cli_Task(uint32_t now_us, float dt_s);
#endif

#endif
