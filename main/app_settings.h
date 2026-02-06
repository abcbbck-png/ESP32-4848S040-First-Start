/**
 * @file app_settings.h
 * @brief Application settings storage
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define APP_SETTINGS_SSID_MAX_LEN 32
#define APP_SETTINGS_PASSWORD_MAX_LEN 64
#define APP_SETTINGS_IP_MAX_LEN 64

typedef struct {
    char wifi_ssid[APP_SETTINGS_SSID_MAX_LEN + 1];
    char wifi_password[APP_SETTINGS_PASSWORD_MAX_LEN + 1];
    char inverter_ip[APP_SETTINGS_IP_MAX_LEN + 1];
} app_settings_t;

/**
 * @brief Initialize settings storage and load saved values
 *
 * @return ESP_OK on success
 */
esp_err_t app_settings_init(void);

/**
 * @brief Get the current settings
 *
 * @return Pointer to settings structure
 */
const app_settings_t *app_settings_get(void);

/**
 * @brief Update WiFi credentials and persist to NVS
 *
 * @param ssid WiFi SSID
 * @param password WiFi password
 * @return ESP_OK on success
 */
esp_err_t app_settings_update_wifi(const char *ssid, const char *password);

/**
 * @brief Update inverter IP address and persist to NVS
 *
 * @param inverter_ip Inverter IP address
 * @return ESP_OK on success
 */
esp_err_t app_settings_update_inverter_ip(const char *inverter_ip);

/**
 * @brief Check if WiFi credentials are configured
 */
bool app_settings_has_wifi(void);

/**
 * @brief Check if inverter IP is configured
 */
bool app_settings_has_inverter_ip(void);

#ifdef __cplusplus
}
#endif
