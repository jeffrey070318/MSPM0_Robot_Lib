# MSPM0_Robot_Lib

面向 MSPM0G3507 / MSPM0G3519 的裸机 C11 核心框架库，内置 JSON 硬件生成器（彻底替代 TI SysConfig），供外部赛题工程通过本地目录、Git Submodule 或 CMake `FetchContent` 直接调用。

## 目录结构

| 目录 | 说明 |
| --- | --- |
| `Robot/` | 完整 BSP、Daemon、TopicBus、Lib、PID、Device 与裸机调度骨架 |
| `tools/board_gen.py` | 解析 `board.json` 与 SDK 芯片头文件，自动校验复用并生成 DriverLib 初始化代码 |
| `cmake/mspm0_robot_lib.cmake` | 一键接入宏 `mspm0_add_robot_firmware()` |
| `openocd/` | MSPM0G3507 / MSPM0G3519 烧录脚本 |
| `tests/` | 纯逻辑主机单元测试 |

## 赛题工程接入示例

```cmake
include("${MSPM0_LIB_DIR}/cmake/mspm0_robot_lib.cmake")

mspm0_add_robot_firmware(
    TARGET      MyCar
    BOARD_JSON  "${CMAKE_CURRENT_SOURCE_DIR}/boards/mspm0g3519.json"
    CONFIG_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/app"
    APP_SOURCES app/app_main.c
)
```

在 `app/app_main.c` 中按需覆写弱钩子 `App_Init()` 与 `App_RegisterTasks(RobotScheduler_t *sched)` 即可扩展赛题任务。
