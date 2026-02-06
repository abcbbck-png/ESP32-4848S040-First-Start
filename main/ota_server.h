/**
 * @file ota_server.h
 * @brief Web-based OTA update server
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the OTA web server
 */
esp_err_t ota_server_start(void);

/**
 * @brief Stop the OTA web server
 */
void ota_server_stop(void);

#ifdef __cplusplus
}
#endif
