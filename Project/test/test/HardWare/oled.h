#ifndef __OLED_H
#define __OLED_H

#include "main.h"

#define OLED_CMD   0
#define OLED_DATA  1

void OLED_WR_Byte(uint8_t dat, uint8_t cmd);
void OLED_Display_On(void);
void OLED_Display_Off(void);
void OLED_Init(void);
void OLED_Clear(void);

/* 低层定位函数：y 可以传 page(0~7)，也兼容像素坐标(>7 时自动 /8) */
void OLED_Set_Pos(uint8_t x, uint8_t y);

/* 下面这些显示函数的 y 都按像素坐标用：0~63 */
void OLED_ShowChar(uint8_t x, uint8_t y, uint8_t chr, uint8_t size);
void OLED_ShowString(uint8_t x, uint8_t y, uint8_t *chr, uint8_t size);
void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t len, uint8_t size);
void OLED_ShowChinese(uint8_t x, uint8_t y, uint8_t no);
void OLED_ShowFloat(uint8_t x, uint8_t y, float num, uint8_t int_len, uint8_t frac_len, uint8_t size);
void OLED_DrawBMP(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t BMP[]);

#endif
