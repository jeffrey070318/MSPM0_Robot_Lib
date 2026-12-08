/**
 * @file main.c
 * @brief 裸机启动入口：完成 SysConfig 硬件初始化后移交 Robot 框架调度。
 */
#include "ti_msp_dl_config.h"
#include "Robot.h"

int main(void)
{
    SYSCFG_DL_init();
    DL_SYSCTL_disableSleepOnExit();

    RobotInit();

    for (;;) {
        RobotLoop();
    }
}
