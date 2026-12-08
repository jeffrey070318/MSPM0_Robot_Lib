/**
 * @file bsp_def.h
 * @brief BSP 层通用状态码、引脚电平与裸机原子临界区原语。
 */
#ifndef BSP_DEF_H
#define BSP_DEF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef BSP_HOST_TEST
#include "ti_msp_dl_config.h"
#endif

typedef enum {
    BSP_OK = 0,
    BSP_ERROR,
    BSP_BUSY,
    BSP_TIMEOUT,
    BSP_INVALID_ARG,
} BSP_Status_e;

typedef enum {
    BSP_PIN_LOW = 0,
    BSP_PIN_HIGH = 1,
} BSP_PinLevel_e;

/* 仅用于保护极短共享状态临界区，禁止在临界区内执行等待或总线轮询。 */
static inline uint32_t BSP_EnterCritical(void)
{
#ifdef BSP_HOST_TEST
    return 0U;
#else
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
#endif
}

static inline void BSP_ExitCritical(uint32_t primask)
{
#ifdef BSP_HOST_TEST
    (void) primask;
#else
    __set_PRIMASK(primask);
#endif
}

#endif
