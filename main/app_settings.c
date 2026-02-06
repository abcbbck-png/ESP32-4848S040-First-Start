/**
 * @file app_settings.c
 * @brief Application settings storage with NVS
 */

#include "app_settings.h"

#include "esp_log.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "settings";
static const char *NVS_NAMESPACE = "settings";
static const char *NVS_KEY = "cfg";

static app_settings_t s_settings;

static void settings_reset(void)
{
    memset(&s_settings, 0, sizeof(s_settings));
    // Use Default values if needed, e.g.:
    strlcpy(s_settings.wifi_ssid, "mywifi_ssid", sizeof(s_settings.wifi_ssid));
    strlcpy(s_settings.wifi_password, "default_password", sizeof(s_settings.wifi_password));
    strlcpy(s_settings.inverter_ip, "192.168.8.99", sizeof(s_settings.inverter_ip));


}

static esp_err_t settings_save(void)
{
    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = nvs_set_blob(handle, NVS_KEY, &s_settings, sizeof(s_settings));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }
    nvs_close(handle);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save settings: %s", esp_err_to_name(ret));
    }

    return ret;
}

esp_err_t app_settings_init(void)
{
    settings_reset();

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (ret == ESP_OK) {
        size_t size = sizeof(s_settings);
        ret = nvs_get_blob(handle, NVS_KEY, &s_settings, &size);
        nvs_close(handle);
        if (ret == ESP_OK && size == sizeof(s_settings)) {
            ESP_LOGI(TAG, "Loaded settings from NVS");
            return ESP_OK;
        }
    }

    settings_reset();
    ESP_LOGI(TAG, "Using default settings");
    return ESP_OK;
}

const app_settings_t *app_settings_get(void)
{
    return &s_settings;
}

esp_err_t app_settings_update_wifi(const char *ssid, const char *password)
{
    strlcpy(s_settings.wifi_ssid, ssid ? ssid : "", sizeof(s_settings.wifi_ssid));
    strlcpy(s_settings.wifi_password, password ? password : "", sizeof(s_settings.wifi_password));
    return settings_save();
}

esp_err_t app_settings_update_inverter_ip(const char *inverter_ip)
{
    strlcpy(s_settings.inverter_ip, inverter_ip ? inverter_ip : "", sizeof(s_settings.inverter_ip));
    return settings_save();
}

bool app_settings_has_wifi(void)
{
    return s_settings.wifi_ssid[0] != '\0';
}

bool app_settings_has_inverter_ip(void)
{
    return s_settings.inverter_ip[0] != '\0';
}
