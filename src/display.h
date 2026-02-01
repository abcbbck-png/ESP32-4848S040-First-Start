/**
 * @file display.h
 * @brief Display driver interface for ST7701S RGB panel
 */

#pragma once

#include "esp_lcd_panel_ops.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the ST7701S RGB display
 * 
 * @param[out] panel_handle Pointer to store the panel handle
 * @return ESP_OK on success
 */
esp_err_t display_init(esp_lcd_panel_handle_t *panel_handle);

/**
 * @brief Get the display panel handle
 * 
 * @return Panel handle or NULL if not initialized
 */
esp_lcd_panel_handle_t display_get_panel(void);

#ifdef __cplusplus
}
#endif
