/**
 * @file backlight.h
 * @brief LCD backlight control with PWM
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize backlight PWM
 * 
 * @return ESP_OK on success
 */
esp_err_t backlight_init(void);

/**
 * @brief Set backlight brightness
 * 
 * @param brightness Brightness level 0-100 (percent)
 */
void backlight_set(uint8_t brightness);

/**
 * @brief Get current backlight brightness
 * 
 * @return Current brightness level 0-100
 */
uint8_t backlight_get(void);

/**
 * @brief Turn backlight on (restore last brightness)
 */
void backlight_on(void);

/**
 * @brief Turn backlight off
 */
void backlight_off(void);

#ifdef __cplusplus
}
#endif
