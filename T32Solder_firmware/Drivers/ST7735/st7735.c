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

static uint8_t chunk_buf[256];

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
    21,                       // 21 commands in list:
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
      
/**
 * @brief Transmit a buffer of data over the SPI bus to the display.
 * @param data Pointer to the data buffer to transmit
 * @param size Number of bytes to transmit
 */
static inline void lcd_spi_transmit(const uint8_t *data, uint32_t size){
    HAL_SPI_Transmit(&ST7735_SPI_PORT, (uint8_t *)data, size, HAL_MAX_DELAY);
}

/**
 * @brief Write a single command byte to the display (DC low).
 * @param cmd Command byte to send
 */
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

/**
 * @brief Write a buffer of data bytes to the display (DC high).
 * @param buf  Pointer to the data buffer
 * @param size Number of bytes to write
 */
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

/**
 * @brief Write a single data byte to the display (DC high).
 * @param data Data byte to send
 */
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

/**
 * @brief Execute a sequence of display initialization commands from a lookup table.
 * @param addr Pointer to the command list array (count byte, then cmd/arg-count/args/delay tuples)
 */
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

/* LCD Low Level Driver*/

/**
 * @brief Set the display rotation (0, 1, 2, or 3).
 * @param rotation Rotation value: 0=0°, 1=90°, 2=180°, 3=270°
 */
void lcd_set_rotation(uint8_t rotation){
    lcd_write_command(ST7735_MADCTL);

    switch(rotation){
        case 0:
            lcd_write_small_data(ST7735_MADCTL_MX | ST7735_MADCTL_MY | ST7735_MADCTL_BGR);
            break;
        case 1:
            lcd_write_small_data(ST7735_MADCTL_MY | ST7735_MADCTL_MV | ST7735_MADCTL_BGR);
            break;
        case 2:
            lcd_write_small_data(ST7735_MADCTL_BGR);
            break;
        case 3:
            lcd_write_small_data(ST7735_MADCTL_MX | ST7735_MADCTL_MV | ST7735_MADCTL_BGR);
            break;
        default:
            lcd_write_small_data(ST7735_MADCTL_MX | ST7735_MADCTL_MY | ST7735_MADCTL_BGR);
            break;
    }
}

/**
 * @brief Set the active drawing window (column and row address range).
 * @param x0 Starting column
 * @param y0 Starting row
 * @param x1 Ending column
 * @param y1 Ending row
 */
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

/**
 * @brief Push a solid RGB565 color for a given number of pixels (bulk fill helper).
 * @param color       16-bit RGB565 color value
 * @param pixel_count Number of pixels to fill
 */
void lcd_push_solid_color(uint16_t color, uint32_t pixel_count){
    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;

    for(size_t i = 0; i < (sizeof(chunk_buf)); i += 2){
        chunk_buf[i] = hi;
        chunk_buf[i + 1] = lo;
    }

    while(pixel_count){
        uint32_t chunk_pixels = (sizeof(chunk_buf) / 2);
        if(chunk_pixels > pixel_count) chunk_pixels = pixel_count;

        lcd_write_data(chunk_buf, chunk_pixels * 2);
        pixel_count -= chunk_pixels;
    }
}

/**
 * @brief Fill a rectangular region defined by start/end coordinates with a solid color.
 * @param x_sta Starting column
 * @param y_sta Starting row
 * @param x_end Ending column
 * @param y_end Ending row
 * @param color 16-bit RGB565 color value
 */
void lcd_fill_area(uint16_t x_sta, uint16_t y_sta, uint16_t x_end, uint16_t y_end, uint16_t color){
    if(x_sta >= ST7735_WIDTH || y_sta >= ST7735_HEIGHT) return;
    if (x_end  >= ST7735_WIDTH)  x_end  = ST7735_WIDTH  - 1;
    if (y_end  >= ST7735_HEIGHT) y_end  = ST7735_HEIGHT - 1;
    if (x_end < x_sta || y_end < y_sta) return;

    lcd_set_address_window(x_sta, y_sta, x_end, y_end);

    uint32_t w = (x_end - x_sta + 1);
    uint32_t h = (y_end - y_sta + 1);
    uint32_t total_pixels = w * h;

    LCD_DC_1();
    lcd_push_solid_color(color, total_pixels);
}

/**
 * @brief Set a single pixel at (x, y) to the specified RGB565 color.
 * @param x     Column position (0..ST7735_WIDTH-1)
 * @param y     Row position (0..ST7735_HEIGHT-1)
 * @param color 16-bit RGB565 color value
 */
void lcd_draw_pixel(uint16_t x, uint16_t y, uint16_t color){
	if ((x < 0) || (x >= ST7735_WIDTH) || (y < 0) || (y >= ST7735_HEIGHT))	return;

    lcd_set_address_window(x, y, x, y);
    uint8_t data[2] = {color >> 8, color & 0xFF};
    lcd_write_data(data, sizeof(data));
}

/* Drawing Primitives */

/**
 * @brief Draw a line between two points using Bresenham's algorithm.
 * @param x0, y0 Start point coordinates
 * @param x1, y1 End point coordinates
 * @param color   16-bit RGB565 color value
 */
void lcd_draw_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color){
    // Fast horizontal line
    if (y0 == y1) {
        if (x1 < x0) {
            uint16_t t = x0; x0 = x1; x1 = t;
        }
        lcd_fill_area(x0, y0, x1, y0, color);
        return;
    }

    // Fast vertical line
    if (x0 == x1) {
        if (y1 < y0) {
            uint16_t t = y0; y0 = y1; y1 = t;
        }
        lcd_fill_area(x0, y0, x0, y1, color);
        return;
    }

    // --- Bresenham fallback for general lines ---

    uint16_t swap;
    uint16_t steep = ABS((int16_t)y1 - (int16_t)y0) > ABS((int16_t)x1 - (int16_t)x0);

    if (steep) {
        swap = x0; x0 = y0; y0 = swap;
        swap = x1; x1 = y1; y1 = swap;
    }

    if (x0 > x1) {
        swap = x0; x0 = x1; x1 = swap;
        swap = y0; y0 = y1; y1 = swap;
    }

    int16_t dx = (int16_t)x1 - (int16_t)x0;
    int16_t dy = ABS((int16_t)y1 - (int16_t)y0);

    int16_t err = dx / 2;
    int16_t ystep = (y0 < y1) ? 1 : -1;

    for (; x0 <= x1; x0++) {
        if (steep) {
            lcd_draw_pixel(y0, x0, color);
        } else {
            lcd_draw_pixel(x0, y0, color);
        }
        err -= dy;
        if (err < 0) {
            y0 += ystep;
            err += dx;
        }
    }
}

/**
 * @brief Draw a rectangle outline between two corner points.
 * @param x1, y1 Top-left corner
 * @param x2, y2 Bottom-right corner
 * @param color   16-bit RGB565 color value
 */
void lcd_draw_rectangle(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color){
	lcd_draw_line(x1, y1, x2, y1, color);
	lcd_draw_line(x1, y1, x1, y2, color);
	lcd_draw_line(x1, y2, x2, y2, color);
	lcd_draw_line(x2, y1, x2, y2, color);
}

/**
 * @brief Fill a rectangular area with a solid RGB565 color.
 * @param x, y Top-left corner
 * @param w, h  Rectangle size
 * @param color   16-bit RGB565 color value
 */
void lcd_fill_rectangle(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color){
    if (x >= ST7735_WIDTH || y >= ST7735_HEIGHT) return;

    uint16_t x_end = x + w - 1;
    uint16_t y_end = y + h - 1;

    if (x_end >= ST7735_WIDTH)  x_end = ST7735_WIDTH  - 1;
    if (y_end >= ST7735_HEIGHT) y_end = ST7735_HEIGHT - 1;

    lcd_fill_area(x, y, x_end, y_end, color);
}

/**
 * @brief Fill the entire screen with a solid RGB565 color.
 * @param color  16-bit RGB565 color value
 */
void lcd_fill_screen(uint16_t color){
    lcd_fill_rectangle(0, 0, ST7735_WIDTH, ST7735_HEIGHT, color);
}

/**
 * @brief Draw a circle outline using the midpoint circle algorithm.
 * @param x0, y0 Center point coordinates
 * @param r       Radius in pixels
 * @param color   16-bit RGB565 color value
 */
void lcd_draw_circle(uint16_t x0, uint16_t y0, uint8_t r, uint16_t color){
	int16_t f = 1 - r;
	int16_t ddF_x = 1;
	int16_t ddF_y = -2 * r;
	int16_t x = 0;
	int16_t y = r;

	lcd_draw_pixel(x0, y0 + r, color);
	lcd_draw_pixel(x0, y0 - r, color);
	lcd_draw_pixel(x0 + r, y0, color);
	lcd_draw_pixel(x0 - r, y0, color);

	while (x < y) {
		if (f >= 0) {
			y--;
			ddF_y += 2;
			f += ddF_y;
		}
		x++;
		ddF_x += 2;
		f += ddF_x;

		lcd_draw_pixel(x0 + x, y0 + y, color);
		lcd_draw_pixel(x0 - x, y0 + y, color);
		lcd_draw_pixel(x0 + x, y0 - y, color);
		lcd_draw_pixel(x0 - x, y0 - y, color);

		lcd_draw_pixel(x0 + y, y0 + x, color);
		lcd_draw_pixel(x0 - y, y0 + x, color);
		lcd_draw_pixel(x0 + y, y0 - x, color);
		lcd_draw_pixel(x0 - y, y0 - x, color);
	}
}

/**
 * @brief Draw a filled circle using the midpoint circle algorithm with horizontal spans.
 * @param x0, y0 Center point coordinates
 * @param r       Radius in pixels
 * @param color   16-bit RGB565 color value
 */
void lcd_draw_filled_circle(int16_t x0, int16_t y0, int16_t r, uint16_t color){

	int16_t f = 1 - r;
	int16_t ddF_x = 1;
	int16_t ddF_y = -2 * r;
	int16_t x = 0;
	int16_t y = r;

	lcd_draw_pixel(x0, y0 + r, color);
	lcd_draw_pixel(x0, y0 - r, color);
	lcd_draw_pixel(x0 + r, y0, color);
	lcd_draw_pixel(x0 - r, y0, color);
	lcd_draw_line(x0 - r, y0, x0 + r, y0, color);

	while (x < y) {
		if (f >= 0) {
			y--;
			ddF_y += 2;
			f += ddF_y;
		}
		x++;
		ddF_x += 2;
		f += ddF_x;

		lcd_draw_line(x0 - x, y0 + y, x0 + x, y0 + y, color);
		lcd_draw_line(x0 + x, y0 - y, x0 - x, y0 - y, color);

		lcd_draw_line(x0 + y, y0 + x, x0 - y, y0 + x, color);
		lcd_draw_line(x0 + y, y0 - x, x0 - y, y0 - x, color);
	}
}

/**
 * @brief Draw a triangle outline connecting three points.
 * @param x1, y1 Vertex 1
 * @param x2, y2 Vertex 2
 * @param x3, y3 Vertex 3
 * @param color   16-bit RGB565 color value
 */
void lcd_draw_triangle(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t x3, uint16_t y3, uint16_t color){
	lcd_draw_line(x1, y1, x2, y2, color);
	lcd_draw_line(x2, y2, x3, y3, color);
	lcd_draw_line(x3, y3, x1, y1, color);
}

/**
 * @brief Draw a filled triangle using line-span fill algorithm.
 * @param x1, y1 Vertex 1
 * @param x2, y2 Vertex 2
 * @param x3, y3 Vertex 3
 * @param color   16-bit RGB565 color value
 */
void lcd_draw_filled_triangle(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t x3, uint16_t y3, uint16_t color){

	int16_t deltax = 0, deltay = 0, x = 0, y = 0, xinc1 = 0, xinc2 = 0,
			yinc1 = 0, yinc2 = 0, den = 0, num = 0, numadd = 0, numpixels = 0,
			curpixel = 0;

	deltax = ABS(x2 - x1);
	deltay = ABS(y2 - y1);
	x = x1;
	y = y1;

	if (x2 >= x1) {
		xinc1 = 1;
		xinc2 = 1;
	}
	else {
		xinc1 = -1;
		xinc2 = -1;
	}

	if (y2 >= y1) {
		yinc1 = 1;
		yinc2 = 1;
	}
	else {
		yinc1 = -1;
		yinc2 = -1;
	}

	if (deltax >= deltay) {
		xinc1 = 0;
		yinc2 = 0;
		den = deltax;
		num = deltax / 2;
		numadd = deltay;
		numpixels = deltax;
	}
	else {
		xinc2 = 0;
		yinc1 = 0;
		den = deltay;
		num = deltay / 2;
		numadd = deltax;
		numpixels = deltay;
	}

	for (curpixel = 0; curpixel <= numpixels; curpixel++) {
		lcd_draw_line(x, y, x3, y3, color);

		num += numadd;
		if (num >= den) {
			num -= den;
			x += xinc1;
			y += yinc1;
		}
		x += xinc2;
		y += yinc2;
	}
}

/**
 * @brief Initialize the ST7735 display: reset and run the full command sequence.
 */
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