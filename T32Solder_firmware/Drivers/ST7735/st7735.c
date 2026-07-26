/**
 ******************************************************************************
 * @file    st7735.c
 * @brief   1.44" 128x128 ST7735 Display Driver Library
 * @author  aditmekka
 * @version 1.0
 * @date    July 2026
 * @license MIT License (Free to use with attribution)
 *
 * @copyright
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND.
 ******************************************************************************
 */

#include "st7735.h"

static inline void LCD_DC_0(void){ HAL_GPIO_WritePin(SPI2_DC_GPIO_Port, SPI2_DC_Pin, GPIO_PIN_RESET); }
static inline void LCD_DC_1(void){ HAL_GPIO_WritePin(SPI2_DC_GPIO_Port, SPI2_DC_Pin, GPIO_PIN_SET); }
static inline void LCD_RST_0(void){ HAL_GPIO_WritePin(SPI2_RST_GPIO_Port, SPI2_RST_Pin, GPIO_PIN_RESET); }
static inline void LCD_RST_1(void){ HAL_GPIO_WritePin(SPI2_RST_GPIO_Port, SPI2_RST_Pin, GPIO_PIN_SET); }

#ifdef USE_CS
static inline void LCD_CS_0(void){ HAL_GPIO_WritePin(SPI2_CS_GPIO_Port, SPI2_CS_Pin, GPIO_PIN_RESET); }
static inline void LCD_CS_1(void){ HAL_GPIO_WritePin(SPI2_CS_GPIO_Port, SPI2_CS_Pin, GPIO_PIN_SET); }
#endif

#define DELAY 0x80

static const uint8_t
  init_cmds[] = {             // Init for 7735R, part 1 (red or green tab)
    15,                       // 15 commands in list:
    ST7735_SWRESET,   DELAY,  //  1: Software reset, 0 args, w/delay
      150,                    //     150 ms delay
    ST7735_SLPOUT ,   DELAY,  //  2: Out of sleep mode, 0 args, w/delay
      255,                    //     500 ms delay
    ST7735_FRMCTR1, 3      ,  //  3: Frame rate ctrl - normal mode, 3 args:
      0x01, 0x2C, 0x2D,       //     Rate = fosc/(1x2+40) * (LINE+2C+2D)
    ST7735_FRMCTR2, 3      ,  //  4: Frame rate control - idle mode, 3 args:
      0x01, 0x2C, 0x2D,       //     Rate = fosc/(1x2+40) * (LINE+2C+2D)
    ST7735_FRMCTR3, 6      ,  //  5: Frame rate ctrl - partial mode, 6 args:
      0x01, 0x2C, 0x2D,       //     Dot inversion mode
      0x01, 0x2C, 0x2D,       //     Line inversion mode
    ST7735_INVCTR , 1      ,  //  6: Display inversion ctrl, 1 arg, no delay:
      0x07,                   //     No inversion
    ST7735_PWCTR1 , 3      ,  //  7: Power control, 3 args, no delay:
      0xA2,
      0x02,                   //     -4.6V
      0x84,                   //     AUTO mode
    ST7735_PWCTR2 , 1      ,  //  8: Power control, 1 arg, no delay:
      0xC5,                   //     VGH25 = 2.4C VGSEL = -10 VGH = 3 * AVDD
    ST7735_PWCTR3 , 2      ,  //  9: Power control, 2 args, no delay:
      0x0A,                   //     Opamp current small
      0x00,                   //     Boost frequency
    ST7735_PWCTR4 , 2      ,  // 10: Power control, 2 args, no delay:
      0x8A,                   //     BCLK/2, Opamp current small & Medium low
      0x2A,  
    ST7735_PWCTR5 , 2      ,  // 11: Power control, 2 args, no delay:
      0x8A, 0xEE,
    ST7735_VMCTR1 , 1      ,  // 12: Power control, 1 arg, no delay:
      0x0E,
    ST7735_INVOFF , 0      ,  // 13: Don't invert display, no args, no delay
    ST7735_MADCTL , 1      ,  // 14: Memory access control (directions), 1 arg:
      ST7735_ROTATION,        //     row addr/col addr, bottom to top refresh
    ST7735_COLMOD , 1      ,  // 15: set color mode, 1 arg, no delay:
      0x05,
    ST7735_CASET  , 4      ,  //  1: Column addr set, 4 args, no delay:
      0x00, 0x00,             //     XSTART = 0
      0x00, 0x7F,             //     XEND = 127
    ST7735_RASET  , 4      ,  //  2: Row addr set, 4 args, no delay:
      0x00, 0x00,             //     XSTART = 0
      0x00, 0x7F,             //     XEND = 127
    ST7735_GMCTRP1, 16      , //  1: Gamma Adjustments (pos. polarity), 16 args, no delay:
      0x02, 0x1c, 0x07, 0x12,
      0x37, 0x32, 0x29, 0x2d,
      0x29, 0x25, 0x2B, 0x39,
      0x00, 0x01, 0x03, 0x10,
    ST7735_GMCTRN1, 16      , //  2: Gamma Adjustments (neg. polarity), 16 args, no delay:
      0x03, 0x1d, 0x07, 0x06,
      0x2E, 0x2C, 0x29, 0x2D,
      0x2E, 0x2E, 0x37, 0x3F,
      0x00, 0x00, 0x02, 0x10,
    ST7735_NORON  ,    DELAY, //  3: Normal display on, no args, w/delay
      10,                     //     10 ms delay
    ST7735_DISPON ,    DELAY, //  4: Main screen turn on, no args w/delay
      100 };
      
static inline void lcd_spi_transmit(const uint8_t *data, uint32_t size){
    HAL_SPI_Transmit(&ST7735_SPI_PORT, (uint8_t *)data, size, HAL_MAX_DELAY);
}

static void lcd_write_command(uint8_t cmd){
    LCD_DC_0();
    #ifdef USE_CS
    LCD_CS_0();
    #endif

    lcd_spi_transmit(&cmd, sizeof(cmd));

    #ifdef USE_CS
    LCD_CS_1();
    #endif
}

static void lcd_write_data(uint8_t *buf, uint32_t size){
    LCD_DC_1();
    #ifdef USE_CS
    LCD_CS_0();
    #endif

    lcd_spi_transmit(buf, size);

    #ifdef USE_CS
    LCD_CS_1();
    #endif
}

static void lcd_write_small_data(uint8_t data){
    LCD_DC_1();
    #ifdef USE_CS
    LCD_CS_0();
    #endif

    lcd_spi_transmit(&data, 1);

    #ifdef USE_CS
    LCD_CS_1();
    #endif 
}

static void lcd_execute_command_list(const uint8_t *addr){
    uint8_t num_commands, num_args;
    uint16_t ms;

    num_commands = *addr++;
    while(num_commands--) {
        uint8_t cmd = *addr++;
        lcd_write_command(cmd);

        num_args = *addr++;
        // If high bit set, delay follows args
        ms = num_args & DELAY;
        num_args &= ~DELAY;
        if(num_args) {
            lcd_write_data((uint8_t*)addr, num_args);
            addr += num_args;
        }

        if(ms) {
            ms = *addr++;
            if(ms == 255) ms = 500;
            HAL_Delay(ms);
        }
    }
}

void lcd_set_rotation(uint8_t rotation){
    lcd_write_command(ST7735_MADCTL);

    switch(rotation){
        case 0:
            lcd_write_small_data(ST7735_MADCTL_MX | ST7735_MADCTL_MY | ST7735_MADCTL_RGB);
            break;
        case 1:
            lcd_write_small_data(ST7735_MADCTL_MY | ST7735_MADCTL_MV | ST7735_MADCTL_RGB);
            break;
        case 2:
            lcd_write_small_data(ST7735_MADCTL_RGB);
            break;
        case 3:
            lcd_write_small_data(ST7735_MADCTL_MX | ST7735_MADCTL_MV | ST7735_MADCTL_RGB);
            break;
        default:
            lcd_write_small_data(ST7735_MADCTL_MX | ST7735_MADCTL_MY | ST7735_MADCTL_RGB);
            break;
    }
}

void lcd_set_address_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1){
    lcd_write_command(ST7735_CASET);
    uint8_t data[] = { 0x00, x0 + ST7735_XSTART, 0x00, x1 + ST7735_XSTART };
    lcd_write_data(data, sizeof(data));

    // row address set
    lcd_write_command(ST7735_RASET);
    data[1] = y0 + ST7735_YSTART;
    data[3] = y1 + ST7735_YSTART;
    lcd_write_data(data, sizeof(data));

    lcd_write_command(ST7735_RAMWR);
}

void lcd_init(void){
    #ifdef USE_CS
    LCD_CS_0();
    #endif

    LCD_RST_0();
    HAL_Delay(5);
    LCD_RST_1();

    lcd_execute_command_list(init_cmds);

    #ifdef USE_CS
    LCD_CS_1();
    #endif
}

/**
 * @brief Set a single pixel at (x, y) to the specified RGB565 color.
 * @param x     Column position (0..ST7735_WIDTH-1)
 * @param y     Row position (0..ST7735_HEIGHT-1)
 * @param color 16-bit RGB565 color value
 */
void lcd_draw_pixel(uint16_t x, uint16_t y, uint16_t color){
    if (x >= ST7735_WIDTH || y >= ST7735_HEIGHT) {
        return;
    }

    lcd_set_address_window(x, y, x, y);
    uint8_t data[2] = {color >> 8, color & 0xFF};
    lcd_write_data(data, 2);
}

/**
 * @brief Fill a rectangular area with a solid RGB565 color.
 * @param x0, y0  Top-left corner
 * @param x1, y1  Bottom-right corner (inclusive)
 * @param color   16-bit RGB565 color value
 */
void lcd_fill_rectangle(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color){
    if((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT)) return;
    if((x + w - 1) >= ST7735_WIDTH) w = ST7735_WIDTH - x;
    if((y + h - 1) >= ST7735_HEIGHT) h = ST7735_HEIGHT - y;

    #ifdef USE_CS
    LCD_CS_0();
    #endif
    lcd_set_address_window(x, y, x+w-1, y+h-1);

    uint8_t data[] = { color >> 8, color & 0xFF };
    LCD_DC_1();
    for(y = h; y > 0; y--) {
        for(x = w; x > 0; x--) {
            lcd_spi_transmit(data, sizeof(data));
        }
    }

    #ifdef USE_CS
    LCD_CS_1();
    #endif
}

/**
 * @brief Fill the entire screen with a solid RGB565 color.
 * @param color  16-bit RGB565 color value
 */
void lcd_fill_screen(uint16_t color){
    lcd_fill_rectangle(0, 0, ST7735_WIDTH, ST7735_HEIGHT, color);
}

