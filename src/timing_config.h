/**
 * @file timing_config.h
 * @brief Display timing configuration with NVS persistence
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Display timing parameters
 */
typedef struct {
    uint16_t hsync_back_porch;
    uint16_t hsync_front_porch;
    uint16_t hsync_pulse_width;
    uint16_t vsync_back_porch;
    uint16_t vsync_front_porch;
    uint16_t vsync_pulse_width;
} timing_config_t;

/**
 * @brief Initialize timing config (load from NVS or use defaults)
 */
esp_err_t timing_config_init(void);

/**
 * @brief Get current timing configuration
 */
const timing_config_t* timing_config_get(void);

/**
 * @brief Set timing parameter (in RAM, not saved yet)
 */
void timing_config_set_hsync_bp(uint16_t value);
void timing_config_set_hsync_fp(uint16_t value);
void timing_config_set_hsync_pw(uint16_t value);
void timing_config_set_vsync_bp(uint16_t value);
void timing_config_set_vsync_fp(uint16_t value);
void timing_config_set_vsync_pw(uint16_t value);

/**
 * @brief Save current config to NVS
 */
esp_err_t timing_config_save(void);

/**
 * @brief Reset to defaults and save
 */
esp_err_t timing_config_reset(void);

/**
 * @brief Check if config was loaded from NVS (vs defaults)
 */
bool timing_config_is_custom(void);

#ifdef __cplusplus
}
#endif
