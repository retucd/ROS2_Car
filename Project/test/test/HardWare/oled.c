#include "oled.h"
#include "spi.h"
#include "oledfont.h"

static void OLED_RES_Clr(void)
{
    HAL_GPIO_WritePin(OLED_RES_GPIO_Port, OLED_RES_Pin, GPIO_PIN_RESET);
}

static void OLED_RES_Set(void)
{
    HAL_GPIO_WritePin(OLED_RES_GPIO_Port, OLED_RES_Pin, GPIO_PIN_SET);
}

static void OLED_DC_Clr(void)
{
    HAL_GPIO_WritePin(OLED_DC_GPIO_Port, OLED_DC_Pin, GPIO_PIN_RESET);
}

static void OLED_DC_Set(void)
{
    HAL_GPIO_WritePin(OLED_DC_GPIO_Port, OLED_DC_Pin, GPIO_PIN_SET);
}

static void OLED_CS_Clr(void)
{
    HAL_GPIO_WritePin(OLED_CS_GPIO_Port, OLED_CS_Pin, GPIO_PIN_RESET);
}

static void OLED_CS_Set(void)
{
    HAL_GPIO_WritePin(OLED_CS_GPIO_Port, OLED_CS_Pin, GPIO_PIN_SET);
}

static uint8_t OLED_ReverseByte(uint8_t dat)
{
    dat = (dat >> 4) | (dat << 4);
    dat = ((dat & 0xCC) >> 2) | ((dat & 0x33) << 2);
    dat = ((dat & 0xAA) >> 1) | ((dat & 0x55) << 1);
    return dat;
}

static uint8_t OLED_PageFromPixel(uint8_t y)
{
    return y / 8;
}

static uint8_t OLED_CompatPage(uint8_t y)
{
    if (y > 7)
    {
        y = y / 8;
    }

    if (y > 7)
    {
        y = 7;
    }

    return y;
}

void OLED_WR_Byte(uint8_t dat, uint8_t cmd)
{
    if (cmd == OLED_CMD)
    {
        OLED_DC_Clr();
    }
    else
    {
        OLED_DC_Set();
    }

    OLED_CS_Clr();
    HAL_SPI_Transmit(&hspi1, &dat, 1, HAL_MAX_DELAY);
    OLED_CS_Set();
}

void OLED_Display_On(void)
{
    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x14, OLED_CMD);
    OLED_WR_Byte(0xAF, OLED_CMD);
}

void OLED_Display_Off(void)
{
    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x10, OLED_CMD);
    OLED_WR_Byte(0xAE, OLED_CMD);
}

void OLED_Set_Pos(uint8_t x, uint8_t y)
{
    y = OLED_CompatPage(y);

    if (x > 127)
    {
        x = 127;
    }

    OLED_WR_Byte(0xB0 + y, OLED_CMD);
    OLED_WR_Byte(((x & 0xF0) >> 4) | 0x10, OLED_CMD);
    OLED_WR_Byte(x & 0x0F, OLED_CMD);
}

void OLED_Clear(void)
{
    uint8_t i;
    uint8_t n;

    for (i = 0; i < 8; i++)
    {
        OLED_Set_Pos(0, i);

        for (n = 0; n < 128; n++)
        {
            OLED_WR_Byte(0x00, OLED_DATA);
        }
    }
}

static uint32_t OLED_Pow(uint8_t m, uint8_t n)
{
    uint32_t result = 1;

    while (n--)
    {
        result *= m;
    }

    return result;
}

static void OLED_WriteAsciiPage(uint8_t x,
                                uint8_t page,
                                const unsigned char *font,
                                uint8_t width,
                                uint8_t bytes_per_col,
                                uint8_t page_index,
                                uint8_t size)
{
    uint8_t i;
    uint8_t dat;

    if (page > 7 || x > 127)
    {
        return;
    }

    OLED_Set_Pos(x, page);

    for (i = 0; i < width; i++)
    {
        if ((x + i) > 127)
        {
            break;
        }

        dat = OLED_ReverseByte(font[i * bytes_per_col + page_index]);

        if (size == 12 && page_index == 1)
        {
            dat &= 0x0F;
        }

        OLED_WR_Byte(dat, OLED_DATA);
    }
}

void OLED_ShowChar(uint8_t x, uint8_t y, uint8_t chr, uint8_t size)
{
    uint8_t c;
    uint8_t page;

    if (chr < ' ' || chr > '~')
    {
        chr = ' ';
    }

    c = chr - ' ';
    page = OLED_PageFromPixel(y);

    if (size == 12)
    {
        OLED_WriteAsciiPage(x, page,     asc2_1206[c], 6, 2, 0, size);
        OLED_WriteAsciiPage(x, page + 1, asc2_1206[c], 6, 2, 1, size);
    }
    else if (size == 16)
    {
        OLED_WriteAsciiPage(x, page,     asc2_1608[c], 8, 2, 0, size);
        OLED_WriteAsciiPage(x, page + 1, asc2_1608[c], 8, 2, 1, size);
    }
    else if (size == 24)
    {
        OLED_WriteAsciiPage(x, page,     asc2_2412[c], 12, 3, 0, size);
        OLED_WriteAsciiPage(x, page + 1, asc2_2412[c], 12, 3, 1, size);
        OLED_WriteAsciiPage(x, page + 2, asc2_2412[c], 12, 3, 2, size);
    }
}

void OLED_ShowString(uint8_t x, uint8_t y, uint8_t *chr, uint8_t size)
{
    uint8_t j = 0;
    uint8_t step;
    uint8_t line_height;

    if (size == 12)
    {
        step = 6;
    }
    else if (size == 16)
    {
        step = 8;
    }
    else if (size == 24)
    {
        step = 12;
    }
    else
    {
        step = 8;
        size = 16;
    }

    line_height = ((size + 7) / 8) * 8;

    while (chr[j] != '\0')
    {
        OLED_ShowChar(x, y, chr[j], size);

        x += step;

        if (x > (128 - step))
        {
            x = 0;
            y += line_height;
        }

        if (y > 63)
        {
            y = 0;
        }

        j++;
    }
}

void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t len, uint8_t size)
{
    uint8_t t;
    uint8_t temp;
    uint8_t enshow = 0;
    uint8_t step;

    if (size == 12)
    {
        step = 6;
    }
    else if (size == 16)
    {
        step = 8;
    }
    else if (size == 24)
    {
        step = 12;
    }
    else
    {
        step = 8;
        size = 16;
    }

    for (t = 0; t < len; t++)
    {
        temp = (num / OLED_Pow(10, len - t - 1)) % 10;

        if (enshow == 0 && t < (len - 1))
        {
            if (temp == 0)
            {
                OLED_ShowChar(x + step * t, y, ' ', size);
                continue;
            }

            enshow = 1;
        }

        OLED_ShowChar(x + step * t, y, temp + '0', size);
    }
}

void OLED_ShowFloat(uint8_t x, uint8_t y, float num, uint8_t int_len, uint8_t frac_len, uint8_t size)
{
    uint8_t step;
    uint8_t i;
    uint32_t scale = 1;
    uint32_t integer_part;
    uint32_t frac_part;

    if (size == 12)
    {
        step = 6;
    }
    else if (size == 16)
    {
        step = 8;
    }
    else if (size == 24)
    {
        step = 12;
    }
    else
    {
        step = 8;
        size = 16;
    }

    if (num < 0)
    {
        OLED_ShowChar(x, y, '-', size);
        x += step;
        num = -num;
    }

    for (i = 0; i < frac_len; i++)
    {
        scale *= 10;
    }

    integer_part = (uint32_t)num;
    frac_part = (uint32_t)((num - integer_part) * scale + 0.5f);

    if (frac_part >= scale)
    {
        integer_part++;
        frac_part = 0;
    }

    OLED_ShowNum(x, y, integer_part, int_len, size);
    OLED_ShowChar(x + int_len * step, y, '.', size);
    OLED_ShowNum(x + (int_len + 1) * step, y, frac_part, frac_len, size);
}

void OLED_ShowChinese(uint8_t x, uint8_t y, uint8_t no)
{
    uint8_t t;
    uint8_t page;

    if ((2 * no + 1) >= 22)
    {
        return;
    }

    page = OLED_PageFromPixel(y);

    if (page <= 7)
    {
        OLED_Set_Pos(x, page);

        for (t = 0; t < 16; t++)
        {
            if ((x + t) > 127)
            {
                break;
            }

            OLED_WR_Byte(Hzk1[2 * no][t], OLED_DATA);
        }
    }

    if ((page + 1) <= 7)
    {
        OLED_Set_Pos(x, page + 1);

        for (t = 0; t < 16; t++)
        {
            if ((x + t) > 127)
            {
                break;
            }

            OLED_WR_Byte(Hzk1[2 * no + 1][t], OLED_DATA);
        }
    }
}

void OLED_DrawBMP(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t BMP[])
{
    uint16_t j = 0;
    uint8_t x;
    uint8_t page;
    uint8_t page_start;
    uint8_t page_end;

    page_start = y0 / 8;
    page_end = (y1 + 7) / 8;

    if (x1 > 128)
    {
        x1 = 128;
    }

    if (page_end > 8)
    {
        page_end = 8;
    }

    for (page = page_start; page < page_end; page++)
    {
        OLED_Set_Pos(x0, page);

        for (x = x0; x < x1; x++)
        {
            OLED_WR_Byte(BMP[j++], OLED_DATA);
        }
    }
}

void OLED_Init(void)
{
    OLED_CS_Set();

    OLED_RES_Set();
    HAL_Delay(100);
    OLED_RES_Clr();
    HAL_Delay(200);
    OLED_RES_Set();
    HAL_Delay(100);

    OLED_WR_Byte(0xAE, OLED_CMD);

    OLED_WR_Byte(0x00, OLED_CMD);
    OLED_WR_Byte(0x10, OLED_CMD);
    OLED_WR_Byte(0x40, OLED_CMD);

    OLED_WR_Byte(0x81, OLED_CMD);
    OLED_WR_Byte(0xCF, OLED_CMD);

    OLED_WR_Byte(0xA1, OLED_CMD);
    OLED_WR_Byte(0xC8, OLED_CMD);

    OLED_WR_Byte(0xA6, OLED_CMD);

    OLED_WR_Byte(0xA8, OLED_CMD);
    OLED_WR_Byte(0x3F, OLED_CMD);

    OLED_WR_Byte(0xD3, OLED_CMD);
    OLED_WR_Byte(0x00, OLED_CMD);

    OLED_WR_Byte(0xD5, OLED_CMD);
    OLED_WR_Byte(0x80, OLED_CMD);

    OLED_WR_Byte(0xD9, OLED_CMD);
    OLED_WR_Byte(0xF1, OLED_CMD);

    OLED_WR_Byte(0xDA, OLED_CMD);
    OLED_WR_Byte(0x12, OLED_CMD);

    OLED_WR_Byte(0xDB, OLED_CMD);
    OLED_WR_Byte(0x40, OLED_CMD);

    OLED_WR_Byte(0x20, OLED_CMD);
    OLED_WR_Byte(0x02, OLED_CMD);

    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x14, OLED_CMD);

    OLED_WR_Byte(0xA4, OLED_CMD);
    OLED_WR_Byte(0xA6, OLED_CMD);
    OLED_WR_Byte(0xAF, OLED_CMD);

    OLED_Clear();
}
