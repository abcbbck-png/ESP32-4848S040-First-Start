/**
 * @file fronius_api.h
 * @brief Fronius Solar API client
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool valid;
    float pv_power_w;
    float grid_power_w;
    float battery_soc;
    float day_energy_kwh;
    int inverter_status;
    char inverter_status_text[32];
    char error[64];
} fronius_data_t;

/**
 * @brief Start the Fronius API polling task
 */
esp_err_t fronius_api_start(void);

/**
 * @brief Get the latest Fronius data
 */
void fronius_api_get_data(fronius_data_t *out_data);

#ifdef __cplusplus
}
#endif
