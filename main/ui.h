/**
 * @file ui.h
 * @brief User interface definitions
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the LVGL UI
 *
 * @return ESP_OK on success
 */
esp_err_t ui_init(void);

#ifdef __cplusplus
}
#endif
