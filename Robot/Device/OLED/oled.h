/**
 * @file oled.h
 * @brief SSD1306 128x64 I2C OLED 驱动（支持安全格式化、Bresenham 画线与按页增量刷新）。
 */
#ifndef DEVICE_OLED_H
#define DEVICE_OLED_H

#include "bsp_iic.h"

#define OLED_DEFAULT_I2C_ADDR 0x3CU
#define OLED_WIDTH            128U
#define OLED_HEIGHT           64U
#define OLED_PAGE_COUNT       8U

typedef enum {
    OLED_PEN_CLEAR = 0,
    OLED_PEN_WRITE = 1,
    OLED_PEN_INVERT = 2,
} Oled_Pen_e;

typedef struct {
    BSP_I2c_t *i2c;
    uint8_t gram[OLED_WIDTH][OLED_PAGE_COUNT];
    uint8_t dirty_pages; /* bit0..7 标记对应页是否改动，供增量按页刷新 */
    bool initialized;
} Oled_Device_t;

BSP_Status_e Oled_Init(
    Oled_Device_t *oled, BSP_I2cId_e bus_id, uint8_t dev_addr_7bit);
void Oled_Deinit(Oled_Device_t *oled);
void Oled_Clear(Oled_Device_t *oled);
void Oled_Fill(Oled_Device_t *oled, Oled_Pen_e pen);
void Oled_DrawPoint(Oled_Device_t *oled, int16_t x, int16_t y, Oled_Pen_e pen);
void Oled_DrawLine(Oled_Device_t *oled, uint8_t x1, uint8_t y1,
    uint8_t x2, uint8_t y2, Oled_Pen_e pen);
void Oled_ShowChar(Oled_Device_t *oled, uint8_t row, uint8_t col, char ch);
void Oled_ShowString(Oled_Device_t *oled, uint8_t row, uint8_t col, const char *str);
void Oled_Printf(Oled_Device_t *oled, uint8_t row, uint8_t col, const char *fmt, ...);

/* 裸机防阻塞推荐：每拍仅刷 1 页（~12 ms @ 100 kHz I2C）；或按需全屏刷新。 */
BSP_Status_e Oled_RefreshPage(Oled_Device_t *oled, uint8_t page);
BSP_Status_e Oled_RefreshNextDirtyPage(Oled_Device_t *oled);
BSP_Status_e Oled_RefreshAll(Oled_Device_t *oled);

#endif
