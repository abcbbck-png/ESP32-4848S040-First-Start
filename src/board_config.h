/**
 * @file board_config.h
 * @brief Hardware pin definitions for ESP32-S3 4" RGB LCD Panel
 * 
 * Display: ST7701S 480x480 RGB
 * Touch: GT911 I2C
 * Based on manufacturer documentation
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * Display Configuration
 ******************************************************************************/

// LCD Resolution
#define LCD_H_RES               480
#define LCD_V_RES               480
#define LCD_BIT_PER_PIXEL       16

// RGB Panel Timing (60Hz)
// ST7701S driver (esp_lcd_st7701) handles internal timings
// External porch values must be 0 - any non-zero causes drift after ~100 cycles
// Tested: HBP=0, HFP=0, VBP=0, VFP=0 is the only stable configuration
#define LCD_HSYNC_BACK_PORCH    0
#define LCD_HSYNC_FRONT_PORCH   0
#define LCD_HSYNC_PULSE_WIDTH   8
#define LCD_VSYNC_BACK_PORCH    0
#define LCD_VSYNC_FRONT_PORCH   0
#define LCD_VSYNC_PULSE_WIDTH   8

// Reference (ST7701S_HSD040BPN1...txt) specifies Line Time = 32us and Frame Rate = 60Hz.
// Deriving PCLK from line time often reduces occasional horizontal shifting.
#define LCD_USE_LINE_TIME_PCLK  1
#define LCD_LINE_TIME_US        32

#define LCD_REFRESH_HZ          60
#define LCD_H_TOTAL             (LCD_H_RES + LCD_HSYNC_BACK_PORCH + LCD_HSYNC_FRONT_PORCH + LCD_HSYNC_PULSE_WIDTH)
#define LCD_V_TOTAL             (LCD_V_RES + LCD_VSYNC_BACK_PORCH + LCD_VSYNC_FRONT_PORCH + LCD_VSYNC_PULSE_WIDTH)

#if (LCD_USE_LINE_TIME_PCLK)
#define LCD_PCLK_HZ             ((LCD_H_TOTAL * 1000000UL) / (LCD_LINE_TIME_US))
#else
#define LCD_PCLK_HZ             (LCD_H_TOTAL * LCD_V_TOTAL * LCD_REFRESH_HZ)
#endif

// If you still see shifting, try toggling this.
#define LCD_PCLK_ACTIVE_NEG     0

// Optional RGB signal polarities/idle levels (ESP-IDF esp_lcd_panel_rgb.h)
// Leave defaults unless you have a datasheet that specifies otherwise.
#define LCD_HSYNC_IDLE_LOW      0
#define LCD_VSYNC_IDLE_LOW      0
#define LCD_DE_IDLE_HIGH        0
#define LCD_PCLK_IDLE_HIGH      0

// 3-Wire SPI for ST7701S initialization
#define LCD_SPI_CS              39
#define LCD_SPI_SCK             48
#define LCD_SPI_SDA             47

// RGB Data pins (directly from manufacturer example)
// Red: R0-R4 (5 bits)
#define LCD_RGB_R0              11
#define LCD_RGB_R1              12
#define LCD_RGB_R2              13
#define LCD_RGB_R3              14
#define LCD_RGB_R4              0

// Green: G0-G5 (6 bits)  
#define LCD_RGB_G0              8
#define LCD_RGB_G1              20
#define LCD_RGB_G2              3
#define LCD_RGB_G3              46
#define LCD_RGB_G4              9
#define LCD_RGB_G5              10

// Blue: B0-B4 (5 bits)
#define LCD_RGB_B0              4
#define LCD_RGB_B1              5
#define LCD_RGB_B2              6
#define LCD_RGB_B3              7
#define LCD_RGB_B4              15

// RGB Control signals
#define LCD_RGB_DE              18
#define LCD_RGB_VSYNC           17
#define LCD_RGB_HSYNC           16
#define LCD_RGB_PCLK            21
#define LCD_RGB_DISP            -1  // Not used

// Backlight PWM
#define LCD_BL_GPIO             38
#define LCD_BL_PWM_CHANNEL      0
#define LCD_BL_PWM_FREQ_HZ      1000
#define LCD_BL_PWM_RESOLUTION   8   // 8-bit resolution (0-255)

/*******************************************************************************
 * Touch Configuration (GT911)
 ******************************************************************************/

#define TOUCH_I2C_SDA           19
#define TOUCH_I2C_SCL           45
#define TOUCH_I2C_NUM           I2C_NUM_0
#define TOUCH_I2C_CLK_HZ        (400 * 1000)  // 400kHz

#define TOUCH_RST_GPIO          -1  // Not connected
#define TOUCH_INT_GPIO          -1  // Not connected

// Touch transform defaults
#define TOUCH_SWAP_XY           0
#define TOUCH_MIRROR_X          0
#define TOUCH_MIRROR_Y          0

/*******************************************************************************
 * LVGL Configuration
 ******************************************************************************/

#define LVGL_TICK_PERIOD_MS     2
#define LVGL_TASK_STACK_SIZE    (8 * 1024)
#define LVGL_TASK_PRIORITY      5
#define LVGL_DRAW_BUF_LINES     100  // Lines in draw buffer

#ifdef __cplusplus
}
#endif
