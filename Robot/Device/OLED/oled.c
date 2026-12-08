/**
 * @file oled.c
 * @brief SSD1306 OLED 实现（修复旧版画线终点笔误与 vsprintf 缓冲区溢出风险）。
 */
#include "oled.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "oledfont.h"

#define OLED_CTRL_CMD  0x00U
#define OLED_CTRL_DATA 0x40U

static BSP_Status_e OledWriteCmd(Oled_Device_t *oled, uint8_t cmd)
{
    uint8_t buf[2] = {OLED_CTRL_CMD, cmd};
    return BSP_I2c_Transmit(oled->i2c, buf, 2U);
}

static BSP_Status_e OledSetPagePos(Oled_Device_t *oled, uint8_t col, uint8_t page)
{
    uint8_t cmds[4] = {
        OLED_CTRL_CMD,
        (uint8_t) (0xB0U + (page & 0x07U)),
        (uint8_t) (((col & 0xF0U) >> 4U) | 0x10U),
        (uint8_t) (col & 0x0FU),
    };
    /* SSD1306 连续命令帧仅需一个控制字节 0x00 后跟全部命令字节。 */
    return BSP_I2c_Transmit(oled->i2c, cmds, (uint16_t) sizeof(cmds));
}

BSP_Status_e Oled_Init(
    Oled_Device_t *oled, BSP_I2cId_e bus_id, uint8_t dev_addr_7bit)
{
    if (oled == NULL) {
        return BSP_INVALID_ARG;
    }

    memset(oled, 0, sizeof(*oled));
    BSP_I2cConfig_t cfg = {
        .bus_id = bus_id,
        .dev_addr_7bit = (dev_addr_7bit == 0U) ? OLED_DEFAULT_I2C_ADDR : dev_addr_7bit,
        .timeout_us = 15000U, /* 100 kHz I2C 单页 129 B 约需 11.6 ms */
    };
    oled->i2c = BSP_I2c_Register(&cfg);
    if (oled->i2c == NULL) {
        return BSP_ERROR;
    }

    static const uint8_t init_seq[] = {
        0xAEU, 0x20U, 0x10U, 0xB0U, 0xC8U, 0x00U, 0x10U, 0x40U,
        0x81U, 0xFFU, 0xA1U, 0xA6U, 0xA8U, 0x3FU, 0xA4U, 0xD3U,
        0x00U, 0xD5U, 0xF0U, 0xD9U, 0x22U, 0xDAU, 0x12U, 0xDBU,
        0x20U, 0x8DU, 0x14U, 0xAFU,
    };

    for (uint32_t i = 0U; i < sizeof(init_seq); ++i) {
        BSP_Status_e st = OledWriteCmd(oled, init_seq[i]);
        if (st != BSP_OK) {
            BSP_I2c_Unregister(oled->i2c);
            oled->i2c = NULL;
            return st;
        }
    }

    oled->dirty_pages = 0xFFU;
    oled->initialized = true;
    return BSP_OK;
}

void Oled_Deinit(Oled_Device_t *oled)
{
    if ((oled == NULL) || !oled->initialized) {
        return;
    }
    BSP_I2c_Unregister(oled->i2c);
    memset(oled, 0, sizeof(*oled));
}

void Oled_Fill(Oled_Device_t *oled, Oled_Pen_e pen)
{
    if (oled == NULL) {
        return;
    }
    if (pen == OLED_PEN_CLEAR) {
        memset(oled->gram, 0x00, sizeof(oled->gram));
    } else if (pen == OLED_PEN_WRITE) {
        memset(oled->gram, 0xFF, sizeof(oled->gram));
    } else {
        for (uint8_t x = 0U; x < OLED_WIDTH; ++x) {
            for (uint8_t p = 0U; p < OLED_PAGE_COUNT; ++p) {
                oled->gram[x][p] = (uint8_t) ~oled->gram[x][p];
            }
        }
    }
    oled->dirty_pages = 0xFFU;
}

void Oled_Clear(Oled_Device_t *oled)
{
    Oled_Fill(oled, OLED_PEN_CLEAR);
}

void Oled_DrawPoint(Oled_Device_t *oled, int16_t x, int16_t y, Oled_Pen_e pen)
{
    if ((oled == NULL) || (x < 0) || (x >= (int16_t) OLED_WIDTH) ||
        (y < 0) || (y >= (int16_t) OLED_HEIGHT)) {
        return;
    }

    uint8_t page = (uint8_t) (y >> 3);
    uint8_t mask = (uint8_t) (1U << (y & 7));
    if (pen == OLED_PEN_WRITE) {
        oled->gram[x][page] |= mask;
    } else if (pen == OLED_PEN_INVERT) {
        oled->gram[x][page] ^= mask;
    } else {
        oled->gram[x][page] &= (uint8_t) ~mask;
    }
    oled->dirty_pages |= (uint8_t) (1U << page);
}

void Oled_DrawLine(Oled_Device_t *oled, uint8_t x1, uint8_t y1,
    uint8_t x2, uint8_t y2, Oled_Pen_e pen)
{
    if (oled == NULL) {
        return;
    }

    int16_t cx = (int16_t) x1;
    int16_t cy = (int16_t) y1;
    int16_t dx = (x2 >= x1) ? (int16_t) (x2 - x1) : (int16_t) (x1 - x2);
    int16_t dy = (y2 >= y1) ? (int16_t) (y2 - y1) : (int16_t) (y1 - y2);
    int16_t sx = (x1 < x2) ? 1 : -1;
    int16_t sy = (y1 < y2) ? 1 : -1;
    int16_t err = dx - dy;

    for (;;) {
        Oled_DrawPoint(oled, cx, cy, pen);
        if ((cx == (int16_t) x2) && (cy == (int16_t) y2)) {
            break;
        }
        int16_t e2 = (int16_t) (err * 2);
        if (e2 > -dy) {
            err = (int16_t) (err - dy);
            cx = (int16_t) (cx + sx);
        }
        if (e2 < dx) {
            err = (int16_t) (err + dx);
            cy = (int16_t) (cy + sy);
        }
    }
}

void Oled_ShowChar(Oled_Device_t *oled, uint8_t row, uint8_t col, char ch)
{
    if ((oled == NULL) || (row > 4U) || (col > 20U)) {
        return;
    }
    if ((ch < ' ') || (ch > '~')) {
        ch = ' ';
    }

    uint8_t x = (uint8_t) (col * 6U);
    uint8_t y0 = (uint8_t) (row * 12U);
    uint8_t y = y0;
    uint8_t idx = (uint8_t) (ch - ' ');

    for (uint8_t t = 0U; t < 12U; ++t) {
        uint8_t bits = asc2_1206[idx][t];
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            Oled_DrawPoint(oled, (int16_t) x, (int16_t) y,
                ((bits & 0x80U) != 0U) ? OLED_PEN_WRITE : OLED_PEN_CLEAR);
            bits <<= 1U;
            y++;
            if ((uint8_t) (y - y0) == 12U) {
                y = y0;
                x++;
                break;
            }
        }
    }
}

void Oled_ShowString(Oled_Device_t *oled, uint8_t row, uint8_t col, const char *str)
{
    if ((oled == NULL) || (str == NULL)) {
        return;
    }
    while ((*str != '\0') && (row <= 4U)) {
        Oled_ShowChar(oled, row, col, *str++);
        col++;
        if (col > 20U) {
            col = 0U;
            row++;
        }
    }
}

void Oled_Printf(Oled_Device_t *oled, uint8_t row, uint8_t col, const char *fmt, ...)
{
    if ((oled == NULL) || (fmt == NULL) || (row > 4U) || (col > 20U)) {
        return;
    }

    char line_buf[32];
    va_list ap;
    va_start(ap, fmt);
    (void) vsnprintf(line_buf, sizeof(line_buf), fmt, ap);
    va_end(ap);

    uint8_t max_chars = (uint8_t) (21U - col);
    if (max_chars < sizeof(line_buf)) {
        line_buf[max_chars] = '\0';
    }
    Oled_ShowString(oled, row, col, line_buf);
}

BSP_Status_e Oled_RefreshPage(Oled_Device_t *oled, uint8_t page)
{
    if ((oled == NULL) || !oled->initialized || (page >= OLED_PAGE_COUNT)) {
        return BSP_INVALID_ARG;
    }

    BSP_Status_e st = OledSetPagePos(oled, 0U, page);
    if (st != BSP_OK) {
        return st;
    }

    uint8_t payload[OLED_WIDTH + 1U];
    payload[0] = OLED_CTRL_DATA;
    for (uint8_t x = 0U; x < OLED_WIDTH; ++x) {
        payload[x + 1U] = oled->gram[x][page];
    }

    st = BSP_I2c_Transmit(oled->i2c, payload, (uint16_t) sizeof(payload));
    if (st == BSP_OK) {
        oled->dirty_pages &= (uint8_t) ~(1U << page);
    }
    return st;
}

BSP_Status_e Oled_RefreshNextDirtyPage(Oled_Device_t *oled)
{
    if ((oled == NULL) || !oled->initialized) {
        return BSP_INVALID_ARG;
    }
    for (uint8_t page = 0U; page < OLED_PAGE_COUNT; ++page) {
        if ((oled->dirty_pages & (1U << page)) != 0U) {
            return Oled_RefreshPage(oled, page);
        }
    }
    return BSP_OK;
}

BSP_Status_e Oled_RefreshAll(Oled_Device_t *oled)
{
    if ((oled == NULL) || !oled->initialized) {
        return BSP_INVALID_ARG;
    }
    for (uint8_t page = 0U; page < OLED_PAGE_COUNT; ++page) {
        BSP_Status_e st = Oled_RefreshPage(oled, page);
        if (st != BSP_OK) {
            return st;
        }
    }
    return BSP_OK;
}
