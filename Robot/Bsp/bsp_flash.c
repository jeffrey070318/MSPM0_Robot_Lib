/**
 * @file bsp_flash.c
 * @brief MSPM0G3507 单 Bank Flash 安全擦写实现。
 */
#include "bsp_flash.h"

#include <string.h>

static bool FlashRangeValid(uint32_t address, uint32_t byte_len)
{
    if ((byte_len == 0U) || (address < BSP_FLASH_STORAGE_START_ADDR) ||
        (address >= BSP_FLASH_STORAGE_END_ADDR)) {
        return false;
    }
    return byte_len <= (BSP_FLASH_STORAGE_END_ADDR - address);
}

BSP_Status_e BSP_Flash_EraseSectors(uint32_t address, uint16_t sector_count)
{
    uint32_t page_addr = address & ~(BSP_FLASH_PAGE_SIZE - 1U);
    if ((sector_count == 0U) || (address < BSP_FLASH_STORAGE_START_ADDR) ||
        (address >= BSP_FLASH_STORAGE_END_ADDR)) {
        return BSP_INVALID_ARG;
    }

    uint32_t max_pages =
        (BSP_FLASH_STORAGE_END_ADDR - page_addr) / BSP_FLASH_PAGE_SIZE;
    if ((uint32_t) sector_count > max_pages) {
        return BSP_INVALID_ARG;
    }

    /* 单 Bank Flash 擦除期间禁止取指，全程关中断避免触发 Flash 中断向量。 */
    uint32_t primask = BSP_EnterCritical();
    BSP_Status_e result = BSP_OK;
    for (uint16_t i = 0U; i < sector_count; ++i) {
        uint32_t cur_addr = page_addr + (uint32_t) i * BSP_FLASH_PAGE_SIZE;
        DL_FlashCTL_executeClearStatus(FLASHCTL);
        DL_FlashCTL_unprotectSector(
            FLASHCTL, cur_addr, DL_FLASHCTL_REGION_SELECT_MAIN);
        if (DL_FlashCTL_eraseMemoryFromRAM(FLASHCTL, cur_addr,
                DL_FLASHCTL_COMMAND_SIZE_SECTOR) !=
            DL_FLASHCTL_COMMAND_STATUS_PASSED) {
            result = BSP_ERROR;
            break;
        }
    }
    BSP_ExitCritical(primask);
    return result;
}

BSP_Status_e BSP_Flash_Write(
    uint32_t address, const void *data, uint32_t byte_len)
{
    if ((data == NULL) || ((address % BSP_FLASH_WORD_SIZE) != 0U) ||
        ((byte_len % BSP_FLASH_WORD_SIZE) != 0U) ||
        !FlashRangeValid(address, byte_len)) {
        return BSP_INVALID_ARG;
    }

    const uint8_t *src = (const uint8_t *) data;
    uint32_t primask = BSP_EnterCritical();
    BSP_Status_e result = BSP_OK;

    for (uint32_t offset = 0U; offset < byte_len; offset += BSP_FLASH_WORD_SIZE) {
        uint32_t word_pair[2];
        memcpy(word_pair, &src[offset], sizeof(word_pair));

        uint32_t target_addr = address + offset;
        DL_FlashCTL_executeClearStatus(FLASHCTL);
        DL_FlashCTL_unprotectSector(
            FLASHCTL, target_addr, DL_FLASHCTL_REGION_SELECT_MAIN);
        if (DL_FlashCTL_programMemoryFromRAM64WithECCGenerated(
                FLASHCTL, target_addr, word_pair) !=
            DL_FLASHCTL_COMMAND_STATUS_PASSED) {
            result = BSP_ERROR;
            break;
        }
    }

    BSP_ExitCritical(primask);
    return result;
}

BSP_Status_e BSP_Flash_Read(uint32_t address, void *out, uint32_t byte_len)
{
    if ((out == NULL) || !FlashRangeValid(address, byte_len)) {
        return BSP_INVALID_ARG;
    }
    memcpy(out, (const void *) (uintptr_t) address, byte_len);
    return BSP_OK;
}
