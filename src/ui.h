/**
 * @file ui.h
 * @brief User interface definitions
 */

#pragma once

#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the LVGL UI
 * 
 * Creates the main screen with:
 * - Counter display
 * - Increment/Decrement buttons
 * - Brightness slider
 * 
 * @return ESP_OK on success
 */
esp_err_t ui_init(void);

/**
 * @brief Get the current counter value
 * 
 * @return Counter value
 */
int32_t ui_get_counter(void);

#ifdef __cplusplus
}
#endif
