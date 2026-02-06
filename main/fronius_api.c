/**
 * @file fronius_api.c
 * @brief Fronius Solar API client
 */

#include "fronius_api.h"

#include "app_settings.h"
#include "wifi_manager.h"

#include "cJSON.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define FRONIUS_POLL_INTERVAL_MS 5000
#define FRONIUS_HTTP_BUFFER_SIZE 4096
#define FRONIUS_TASK_STACK_SIZE 6144
#define FRONIUS_TASK_PRIORITY 5

#define FRONIUS_KEY_BODY "Body"
#define FRONIUS_KEY_DATA "Data"
#define FRONIUS_KEY_SITE "Site"
#define FRONIUS_KEY_PV_POWER "P_PV"
#define FRONIUS_KEY_GRID_POWER "P_Grid"
#define FRONIUS_KEY_DAY_ENERGY "E_Day"
#define FRONIUS_KEY_INVERTERS "Inverters"
#define FRONIUS_KEY_BATTERY "Battery"
#define FRONIUS_KEY_BATTERY_SOC "SOC"
#define FRONIUS_KEY_BATTERY_SOC_REL "SOCRel"
#define FRONIUS_KEY_STATUS_CODE "StatusCode"

static const char *TAG = "fronius";

static fronius_data_t s_data;
static SemaphoreHandle_t s_mutex;

static void data_lock(void)
{
    if (s_mutex) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
    }
}

static void data_unlock(void)
{
    if (s_mutex) {
        xSemaphoreGive(s_mutex);
    }
}

static void fronius_set_error(const char *message)
{
    data_lock();
    s_data.valid = false;
    snprintf(s_data.error, sizeof(s_data.error), "%s", message ? message : "Error");
    data_unlock();
}

static float json_get_number(cJSON *obj, const char *key, float default_value)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsNumber(item)) {
        return (float)item->valuedouble;
    }
    return default_value;
}

static void fronius_status_text(int status_code, char *out_text, size_t text_len)
{
    if (status_code < 0) {
        if (out_text && text_len > 0) {
            snprintf(out_text, text_len, "N/A");
        }
        return;
    }

    const char *text = "Unknown";
    switch (status_code) {
        case 0: text = "Startup"; break;
        case 1: text = "Idle"; break;
        case 2: text = "Standby"; break;
        case 3: text = "Starting"; break;
        case 4: text = "Grid"; break;
        case 5: text = "Power"; break;
        case 6: text = "Shutdown"; break;
        case 7: text = "Running"; break;
        default: text = "Unknown"; break;
    }
    if (out_text && text_len > 0) {
        snprintf(out_text, text_len, "%s (%d)", text, status_code);
    }
}

static bool fronius_valid_ip(const char *ip)
{
    if (!ip || ip[0] == '\0') {
        return false;
    }

    for (const char *p = ip; *p; ++p) {
        if (!isdigit((unsigned char)*p) && *p != '.') {
            return false;
        }
    }

    return true;
}

static esp_err_t fronius_http_get(const char *url, char *buffer, size_t buffer_size)
{
    if (!url || !buffer || buffer_size == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = 5000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
        esp_http_client_cleanup(client);
        return err;
    }

    int header_len = esp_http_client_fetch_headers(client);
    int status_code = esp_http_client_get_status_code(client);
    if (header_len < 0 || status_code != 200) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return ESP_FAIL;
    }

    err = ESP_OK;
    int total_read = 0;
    while (total_read < (int)(buffer_size - 1)) {
        int read = esp_http_client_read(client, buffer + total_read, buffer_size - 1 - total_read);
        if (read < 0) {
            err = ESP_FAIL;
            break;
        }
        if (read == 0) {
            break;
        }
        total_read += read;
    }

    buffer[total_read] = '\0';
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    return err;
}

static esp_err_t fronius_parse_powerflow(const char *payload)
{
    cJSON *root = cJSON_Parse(payload);
    if (!root) {
        return ESP_FAIL;
    }

    cJSON *body = cJSON_GetObjectItemCaseSensitive(root, FRONIUS_KEY_BODY);
    cJSON *data = body ? cJSON_GetObjectItemCaseSensitive(body, FRONIUS_KEY_DATA) : NULL;
    cJSON *site = data ? cJSON_GetObjectItemCaseSensitive(data, FRONIUS_KEY_SITE) : NULL;

    float pv_power = site ? json_get_number(site, FRONIUS_KEY_PV_POWER, 0.0f) : 0.0f;
    float grid_power = site ? json_get_number(site, FRONIUS_KEY_GRID_POWER, 0.0f) : 0.0f;
    float day_energy_wh = site ? json_get_number(site, FRONIUS_KEY_DAY_ENERGY, 0.0f) : 0.0f;

    float battery_soc = -1.0f;
    int inverter_status = -1;

    cJSON *inverters = data ? cJSON_GetObjectItemCaseSensitive(data, FRONIUS_KEY_INVERTERS) : NULL;
    if (cJSON_IsObject(inverters) && inverters->child) {
        cJSON *inv = inverters->child;
        battery_soc = json_get_number(inv, FRONIUS_KEY_BATTERY_SOC, battery_soc);
        inverter_status = (int)json_get_number(inv, FRONIUS_KEY_STATUS_CODE, inverter_status);
    }

    cJSON *battery = data ? cJSON_GetObjectItemCaseSensitive(data, FRONIUS_KEY_BATTERY) : NULL;
    if (cJSON_IsObject(battery)) {
        battery_soc = json_get_number(battery, FRONIUS_KEY_BATTERY_SOC, battery_soc);
        if (battery_soc < 0.0f) {
            battery_soc = json_get_number(battery, FRONIUS_KEY_BATTERY_SOC_REL, battery_soc);
        }
    }

    data_lock();
    s_data.valid = true;
    s_data.pv_power_w = pv_power;
    s_data.grid_power_w = grid_power;
    s_data.day_energy_kwh = day_energy_wh / 1000.0f;
    s_data.battery_soc = battery_soc;
    s_data.inverter_status = inverter_status;
    s_data.error[0] = '\0';
    fronius_status_text(inverter_status, s_data.inverter_status_text, sizeof(s_data.inverter_status_text));
    data_unlock();

    cJSON_Delete(root);
    return ESP_OK;
}

static void fronius_task(void *arg)
{
    (void)arg;
    char url[128];
    char buffer[FRONIUS_HTTP_BUFFER_SIZE];

    while (1) {
        wifi_manager_status_t wifi_status;
        wifi_manager_get_status(&wifi_status);
        const app_settings_t *settings = app_settings_get();

        if (!settings || settings->inverter_ip[0] == '\0') {
            fronius_set_error("Set inverter IP");
            vTaskDelay(pdMS_TO_TICKS(FRONIUS_POLL_INTERVAL_MS));
            continue;
        }

        if (!fronius_valid_ip(settings->inverter_ip)) {
            fronius_set_error("Invalid inverter IP");
            vTaskDelay(pdMS_TO_TICKS(FRONIUS_POLL_INTERVAL_MS));
            continue;
        }

        if (wifi_status.state != WIFI_MANAGER_STATUS_CONNECTED) {
            fronius_set_error("WiFi disconnected");
            vTaskDelay(pdMS_TO_TICKS(FRONIUS_POLL_INTERVAL_MS));
            continue;
        }

        snprintf(url, sizeof(url), "http://%s/solar_api/v1/GetPowerFlowRealtimeData.fcgi", settings->inverter_ip);
        esp_err_t err = fronius_http_get(url, buffer, sizeof(buffer));
        if (err == ESP_OK) {
            err = fronius_parse_powerflow(buffer);
        }

        if (err != ESP_OK) {
            fronius_set_error("API request failed");
        }

        vTaskDelay(pdMS_TO_TICKS(FRONIUS_POLL_INTERVAL_MS));
    }
}

esp_err_t fronius_api_start(void)
{
    if (!s_mutex) {
        s_mutex = xSemaphoreCreateMutex();
    }
    if (!s_mutex) {
        return ESP_ERR_NO_MEM;
    }

    memset(&s_data, 0, sizeof(s_data));
    s_data.inverter_status = -1;
    snprintf(s_data.error, sizeof(s_data.error), "Waiting for data");

    if (xTaskCreate(fronius_task, "fronius", FRONIUS_TASK_STACK_SIZE, NULL, FRONIUS_TASK_PRIORITY, NULL) != pdPASS) {
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Fronius API task started");
    return ESP_OK;
}

void fronius_api_get_data(fronius_data_t *out_data)
{
    if (!out_data) {
        return;
    }
    data_lock();
    *out_data = s_data;
    data_unlock();
}
