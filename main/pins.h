// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// 320x240 landscape, SPI write-only. MADCTL includes the BGR and rotation bits.
#define LCD_CLK 12
#define LCD_MOSI 11
#define LCD_CS 10
#ifdef WOLF_GENERIC
#define LCD_DC 13
#define LCD_BACKLIGHT 21
#else
#define LCD_DC 46
#define LCD_BACKLIGHT 45
#endif
#define LCD_BACKLIGHT_ON 1
#define LCD_RESET -1
#define LCD_HZ 40000000
#define LCD_MADCTL 0xA8
#ifdef WOLF_GENERIC
#define LCD_INVERT 0
#else
#define LCD_INVERT 1
#endif

// Separate microSD socket. SDMMC uses CLK / CMD / D0. SPI uses CLK / MOSI / MISO / CS.
#define SD_CLK 38
#define SD_CMD 40
#define SD_D0 39

#define I2C_SDA 16
#define I2C_SCL 15
#define PAD_ADDR 0x20
#define I2S_BCLK_PIN 5
#define I2S_WS_PIN 7
#define I2S_DATA_PIN 8

#ifdef WOLF_GENERIC
// Example for a bare S3 dev board. Check every pin against your schematic.
#define USE_SD_SPI 1
#define SD_CS 41
#define USE_EXPANDER 0
// Menu, Down, Volume, Up, Left, Right, Start, B, A, L, R. Use -1 for unused.
#define BUTTON_PINS { 42, 2, 14, 1, 16, 17, 18, 9, 4, 15, 47 }
#define USE_ES8311 0
#define ENABLE_AUDIO 1   // Plain I2S DAC or amp, e.g. MAX98357A
#else
// Freenove FNK0104B plus a separate MCP23017 controller.
#define USE_SD_SPI 0
#define USE_EXPANDER 1
#define ENABLE_AUDIO 1
#define USE_ES8311 1
#define I2S_MCLK_PIN 4
#define AMP_ENABLE 1
#define AMP_ON 0
#endif
