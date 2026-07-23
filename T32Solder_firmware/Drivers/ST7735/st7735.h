/**
 ******************************************************************************
 * @file    st7735.h
 * @brief   ST7735 1.44 128x128 Display driver on STM32 HAL
 * @author  aditmekka
 * @version 1.0
 * @date    July 2026
 * @license MIT License (Free to use with attribution)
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

#ifndef __ST7735_H
#define __ST7735_H

#include "main.h"

#define X_SHIFT 0
#define Y_SHIFT 0
#define WIDTH  128
#define HEIGHT 128

#define COLOR_ORDER CMD_MADCTL_RGB

#define LCD_HANDLE hspi2
extern SPI_HandleTypeDef LCD_HANDLE;

#define LCD_DC      SPI2_DC_Pin
#define LCD_RST     SPI2_RST_Pin
//#define LCD_CS      SPI2_CS_Pin

#ifndef LCD_ROTATION
#define LCD_ROTATION 0
#endif

#endif