/**
 * @file touch.h
 * @brief Touch driver interface for GT911
 */

#pragma once

#include "esp_lcd_touch.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the GT911 touch controller
 * 
 * @param[out] touch_handle Pointer to store the touch handle
 * @return ESP_OK on success
 */
esp_err_t touch_init(esp_lcd_touch_handle_t *touch_handle);

/**
 * @brief Get the touch handle
 * 
 * @return Touch handle or NULL if not initialized
 */
esp_lcd_touch_handle_t touch_get_handle(void);

#ifdef __cplusplus
}
#endif
