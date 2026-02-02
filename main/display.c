/**
 * @file display.c
 * @brief ST7701S RGB display driver implementation
 */

#include "display.h"
#include "board_config.h"
#include "timing_config.h"

#include "esp_log.h"
#include "esp_check.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_st7701.h"
#include "esp_lcd_panel_io_additions.h"

static const char *TAG = "display";

static esp_lcd_panel_handle_t s_panel_handle = NULL;

// Manufacturer TXT (ST7701S_HSD3.95IPS...):
//   COLMOD (0x3A) = 0x66 (RGB666)
//   MADCTL (0x36) = 0x08 (BGR)
// RGB peripheral still runs with LCD_BIT_PER_PIXEL=16 (RGB565) on the ESP side.
#define ST7701_TXT_COLMOD_VALUE 0x66
#define ST7701_TXT_MADCTL_VALUE 0x00 // RGB

// ST7701S initialization commands for HSD4.0IPS 480x480 panel
// Based on manufacturer datasheet
static const st7701_lcd_init_cmd_t st7701_init_cmds[] = {
    // Command page selection
    {0xFF, (uint8_t []){0x77, 0x01, 0x00, 0x00, 0x13}, 5, 0},
    {0xEF, (uint8_t []){0x08}, 1, 0},
    {0xFF, (uint8_t []){0x77, 0x01, 0x00, 0x00, 0x10}, 5, 0},
    
    // Display settings (values from Arduino_GFX reference project)
    {0xC0, (uint8_t []){0x3B, 0x00}, 2, 0},       // LNESET
    {0xC1, (uint8_t []){0x0D, 0x02}, 2, 0},       // PORCTRL: VBP=13, VFP=2
    {0xC2, (uint8_t []){0x31, 0x05}, 2, 0},       // INVSET (from reference, was 0x21,0x08)
    {0xCD, (uint8_t []){0x00}, 1, 0},             // 18-bit/pixel mode
    
    // Gamma settings (positive)
    {0xB0, (uint8_t []){0x00, 0x11, 0x18, 0x0E, 0x11, 0x06, 0x07, 0x08, 0x07, 0x22, 0x04, 0x12, 0x0F, 0xAA, 0x31, 0x18}, 16, 0},
    // Gamma settings (negative)
    {0xB1, (uint8_t []){0x00, 0x11, 0x19, 0x0E, 0x12, 0x07, 0x08, 0x08, 0x08, 0x22, 0x04, 0x11, 0x11, 0xA9, 0x32, 0x18}, 16, 0},
    
    // Power control
    {0xFF, (uint8_t []){0x77, 0x01, 0x00, 0x00, 0x11}, 5, 0},
    {0xB0, (uint8_t []){0x60}, 1, 0},
    {0xB1, (uint8_t []){0x30}, 1, 0},
    {0xB2, (uint8_t []){0x87}, 1, 0},
    {0xB3, (uint8_t []){0x80}, 1, 0},
    {0xB5, (uint8_t []){0x49}, 1, 0},
    {0xB7, (uint8_t []){0x85}, 1, 0},
    {0xB8, (uint8_t []){0x21}, 1, 0},
    {0xC1, (uint8_t []){0x78}, 1, 0},
    {0xC2, (uint8_t []){0x78}, 1, 20},  // 20ms delay
    
    // GIP settings
    {0xE0, (uint8_t []){0x00, 0x1B, 0x02}, 3, 0},
    {0xE1, (uint8_t []){0x08, 0xA0, 0x00, 0x00, 0x07, 0xA0, 0x00, 0x00, 0x00, 0x44, 0x44}, 11, 0},
    {0xE2, (uint8_t []){0x11, 0x11, 0x44, 0x44, 0xED, 0xA0, 0x00, 0x00, 0xEC, 0xA0, 0x00, 0x00}, 12, 0},
    {0xE3, (uint8_t []){0x00, 0x00, 0x11, 0x11}, 4, 0},
    {0xE4, (uint8_t []){0x44, 0x44}, 2, 0},
    {0xE5, (uint8_t []){0x0A, 0xE9, 0xD8, 0xA0, 0x0C, 0xEB, 0xD8, 0xA0, 0x0E, 0xED, 0xD8, 0xA0, 0x10, 0xEF, 0xD8, 0xA0}, 16, 0},
    {0xE6, (uint8_t []){0x00, 0x00, 0x11, 0x11}, 4, 0},
    {0xE7, (uint8_t []){0x44, 0x44}, 2, 0},
    {0xE8, (uint8_t []){0x09, 0xE8, 0xD8, 0xA0, 0x0B, 0xEA, 0xD8, 0xA0, 0x0D, 0xEC, 0xD8, 0xA0, 0x0F, 0xEE, 0xD8, 0xA0}, 16, 0},
    {0xEB, (uint8_t []){0x02, 0x00, 0xE4, 0xE4, 0x88, 0x00, 0x40}, 7, 0},
    {0xEC, (uint8_t []){0x3C, 0x00}, 2, 0},
    {0xED, (uint8_t []){0xAB, 0x89, 0x76, 0x54, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x20, 0x45, 0x67, 0x98, 0xBA}, 16, 0},
    
    // Return to normal page
    {0xFF, (uint8_t []){0x77, 0x01, 0x00, 0x00, 0x00}, 5, 0},

    // Pixel format / orientation (matches manufacturer TXT)
    {0x3A, (uint8_t []){ST7701_TXT_COLMOD_VALUE}, 1, 0},
    {0x36, (uint8_t []){ST7701_TXT_MADCTL_VALUE}, 1, 0},
    
    // Sleep out
    {0x11, (uint8_t []){0x00}, 0, 120},  // 120ms delay
    
    // Display on
    {0x29, (uint8_t []){0x00}, 0, 20},   // 20ms delay
};

esp_err_t display_init(esp_lcd_panel_handle_t *panel_handle)
{
    esp_err_t ret = ESP_OK;
    
    ESP_LOGI(TAG, "Initialize 3-wire SPI panel IO for ST7701S");
    
    // Configure 3-wire SPI for LCD initialization commands
    spi_line_config_t line_config = {
        .cs_io_type = IO_TYPE_GPIO,
        .cs_gpio_num = LCD_SPI_CS,
        .scl_io_type = IO_TYPE_GPIO,
        .scl_gpio_num = LCD_SPI_SCK,
        .sda_io_type = IO_TYPE_GPIO,
        .sda_gpio_num = LCD_SPI_SDA,
        .io_expander = NULL,
    };
    
    esp_lcd_panel_io_3wire_spi_config_t io_config = ST7701_PANEL_IO_3WIRE_SPI_CONFIG(line_config, 0);
    esp_lcd_panel_io_handle_t io_handle = NULL;
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_io_3wire_spi(&io_config, &io_handle), err, TAG, "Failed to create panel IO");
    
    ESP_LOGI(TAG, "Configure RGB panel");
    
    // Get timing from NVS (or defaults)
    const timing_config_t *timing = timing_config_get();
    
    // Calculate PCLK based on timing
    uint32_t h_total = LCD_H_RES + timing->hsync_back_porch + timing->hsync_front_porch + timing->hsync_pulse_width;
#if (LCD_USE_LINE_TIME_PCLK)
    uint32_t pclk_hz = (h_total * 1000000UL) / LCD_LINE_TIME_US;
#else
    uint32_t v_total = LCD_V_RES + timing->vsync_back_porch + timing->vsync_front_porch + timing->vsync_pulse_width;
    uint32_t pclk_hz = h_total * v_total * LCD_REFRESH_HZ;
#endif
    
    ESP_LOGI(TAG, "PCLK: %lu Hz, H_TOTAL: %lu", pclk_hz, h_total);
    
    // RGB panel configuration
    // Single framebuffer
    esp_lcd_rgb_panel_config_t rgb_config = {
        .clk_src = LCD_CLK_SRC_PLL160M,
        .psram_trans_align = 64,
        .data_width = 16,
        .bits_per_pixel = LCD_BIT_PER_PIXEL,
        .num_fbs = 1,  // Single framebuffer
        .bounce_buffer_size_px = 0,  // No bounce buffer
        .de_gpio_num = LCD_RGB_DE,
        .pclk_gpio_num = LCD_RGB_PCLK,
        .vsync_gpio_num = LCD_RGB_VSYNC,
        .hsync_gpio_num = LCD_RGB_HSYNC,
        .disp_gpio_num = LCD_RGB_DISP,
        .data_gpio_nums = {
            LCD_RGB_B0, LCD_RGB_B1, LCD_RGB_B2, LCD_RGB_B3, LCD_RGB_B4,      // B0-B4
            LCD_RGB_G0, LCD_RGB_G1, LCD_RGB_G2, LCD_RGB_G3, LCD_RGB_G4, LCD_RGB_G5,  // G0-G5
            LCD_RGB_R0, LCD_RGB_R1, LCD_RGB_R2, LCD_RGB_R3, LCD_RGB_R4,      // R0-R4
        },
        .timings = {
            .pclk_hz = pclk_hz,
            .h_res = LCD_H_RES,
            .v_res = LCD_V_RES,
            .hsync_back_porch = timing->hsync_back_porch,
            .hsync_front_porch = timing->hsync_front_porch,
            .hsync_pulse_width = timing->hsync_pulse_width,
            .vsync_back_porch = timing->vsync_back_porch,
            .vsync_front_porch = timing->vsync_front_porch,
            .vsync_pulse_width = timing->vsync_pulse_width,
            .flags = {
                .hsync_idle_low = (LCD_HSYNC_IDLE_LOW != 0),
                .vsync_idle_low = (LCD_VSYNC_IDLE_LOW != 0),
                .de_idle_high = (LCD_DE_IDLE_HIGH != 0),
                .pclk_active_neg = (LCD_PCLK_ACTIVE_NEG != 0),
                .pclk_idle_high = (LCD_PCLK_IDLE_HIGH != 0),
            },
        },
        .flags = {
            .fb_in_psram = true,  // Use PSRAM for framebuffer
        },
    };
    
    // ST7701 vendor configuration
    st7701_vendor_config_t vendor_config = {
        .rgb_config = &rgb_config,
        .init_cmds = st7701_init_cmds,
        .init_cmds_size = sizeof(st7701_init_cmds) / sizeof(st7701_lcd_init_cmd_t),
        .flags = {
            .mirror_by_cmd = 1,
            .enable_io_multiplex = 0,
        },
    };
    
    // Panel device configuration
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = -1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = LCD_BIT_PER_PIXEL,
        .vendor_config = &vendor_config,
    };
    
    ESP_LOGI(TAG, "Create ST7701 panel");
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_st7701(io_handle, &panel_config, &s_panel_handle), err, TAG, "Failed to create ST7701 panel");
    
    ESP_LOGI(TAG, "Reset and init panel");
    ESP_GOTO_ON_ERROR(esp_lcd_panel_reset(s_panel_handle), err, TAG, "Failed to reset panel");
    ESP_GOTO_ON_ERROR(esp_lcd_panel_init(s_panel_handle), err, TAG, "Failed to init panel");
    
    if (panel_handle) {
        *panel_handle = s_panel_handle;
    }
    
    ESP_LOGI(TAG, "Display initialized successfully");
    return ESP_OK;

err:
    if (s_panel_handle) {
        esp_lcd_panel_del(s_panel_handle);
        s_panel_handle = NULL;
    }
    return ret;
}

esp_lcd_panel_handle_t display_get_panel(void)
{
    return s_panel_handle;
}
