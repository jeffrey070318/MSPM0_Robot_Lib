/**
 * @file bsp_flash.h
 * @brief MSPM0G3507 参数区 Flash 擦写接口（关中断保护 + 64 位硬件 ECC 写入）。
 */
#ifndef BSP_FLASH_H
#define BSP_FLASH_H

#include "bsp_def.h"

#define BSP_FLASH_PAGE_SIZE 1024U
#define BSP_FLASH_WORD_SIZE 8U /* MSPM0 硬件 ECC 最小编程粒度为 64 位（8 字节） */

#ifndef BSP_FLASH_TOTAL_SIZE
#ifdef __MSPM0G3519__
#define BSP_FLASH_TOTAL_SIZE 0x00080000U
#else
#define BSP_FLASH_TOTAL_SIZE 0x00020000U
#endif
#endif

#ifndef BSP_FLASH_STORAGE_PAGE_COUNT
#define BSP_FLASH_STORAGE_PAGE_COUNT 8U
#endif

#ifndef BSP_FLASH_STORAGE_START_ADDR
#define BSP_FLASH_STORAGE_START_ADDR                                  \
    (BSP_FLASH_TOTAL_SIZE - (BSP_FLASH_STORAGE_PAGE_COUNT * BSP_FLASH_PAGE_SIZE))
#endif

#define BSP_FLASH_STORAGE_SIZE                                        \
    (BSP_FLASH_STORAGE_PAGE_COUNT * BSP_FLASH_PAGE_SIZE)
#define BSP_FLASH_STORAGE_END_ADDR                                    \
    (BSP_FLASH_STORAGE_START_ADDR + BSP_FLASH_STORAGE_SIZE)

/* 擦除起始地址所在扇区及连续 sector_count 个 1 KB 扇区，全程关中断。 */
BSP_Status_e BSP_Flash_EraseSectors(uint32_t address, uint16_t sector_count);

/* 按 64 位硬件 ECC 写入数据；address 须 8 字节对齐，byte_len 须为 8 的整数倍。 */
BSP_Status_e BSP_Flash_Write(
    uint32_t address, const void *data, uint32_t byte_len);

/* 从保留参数区读取任意字节长度数据。 */
BSP_Status_e BSP_Flash_Read(uint32_t address, void *out, uint32_t byte_len);

#endif
