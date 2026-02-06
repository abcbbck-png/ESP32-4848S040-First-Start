/**
 * @file wifi_manager.h
 * @brief WiFi management utilities
 */

#pragma once

#include "esp_err.h"
#include "esp_wifi_types.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    WIFI_MANAGER_STATUS_DISCONNECTED = 0,
    WIFI_MANAGER_STATUS_CONNECTING,
    WIFI_MANAGER_STATUS_CONNECTED,
} wifi_manager_state_t;

/** Maximum number of scan results returned */
#define WIFI_MANAGER_SCAN_MAX_RESULTS 16

typedef struct {
    wifi_manager_state_t state;
    char ssid[33];
    char ip_addr[16];
    int8_t rssi;
    uint8_t last_disconnect_reason;
    bool has_credentials;
} wifi_manager_status_t;



typedef struct {
    char ssid[33];
    int8_t rssi;
    wifi_auth_mode_t authmode;
} wifi_manager_ap_info_t;

/**
 * @brief Initialize WiFi manager
 *
 * @return ESP_OK on success
 */
esp_err_t wifi_manager_init(void);

/**
 * @brief Connect using stored credentials
 */
esp_err_t wifi_manager_connect(void);

/**
 * @brief Request a WiFi scan
 */
esp_err_t wifi_manager_request_scan(void);

/**
 * @brief Check if scan results are ready
 */
bool wifi_manager_scan_ready(void);

/**
 * @brief Get scan results
 *
 * @param results Output array
 * @param max_results Maximum entries
 * @return Number of entries copied
 */
size_t wifi_manager_get_scan_results(wifi_manager_ap_info_t *results, size_t max_results);

/**
 * @brief Get current WiFi status
 */
void wifi_manager_get_status(wifi_manager_status_t *status);

#ifdef __cplusplus
}
#endif
