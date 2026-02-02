/**
 * @file timing_config.c
 * @brief Display timing configuration with NVS persistence
 */

#include "timing_config.h"
#include "board_config.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "timing";
static const char *NVS_NAMESPACE = "timing";
static const char *NVS_KEY = "cfg";

// Default values from board_config.h
static const timing_config_t s_defaults = {
    .hsync_back_porch = LCD_HSYNC_BACK_PORCH,
    .hsync_front_porch = LCD_HSYNC_FRONT_PORCH,
    .hsync_pulse_width = LCD_HSYNC_PULSE_WIDTH,
    .vsync_back_porch = LCD_VSYNC_BACK_PORCH,
    .vsync_front_porch = LCD_VSYNC_FRONT_PORCH,
    .vsync_pulse_width = LCD_VSYNC_PULSE_WIDTH,
};

static timing_config_t s_config;
static bool s_is_custom = false;

esp_err_t timing_config_init(void)
{
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS needs erase, using defaults");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Start with defaults
    s_config = s_defaults;
    s_is_custom = false;

    // Try to load from NVS
    nvs_handle_t handle;
    ret = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (ret == ESP_OK) {
        size_t size = sizeof(timing_config_t);
        ret = nvs_get_blob(handle, NVS_KEY, &s_config, &size);
        if (ret == ESP_OK && size == sizeof(timing_config_t)) {
            s_is_custom = true;
            ESP_LOGI(TAG, "Loaded custom timing from NVS");
        } else {
            s_config = s_defaults;
            ESP_LOGI(TAG, "Using default timing");
        }
        nvs_close(handle);
    } else {
        ESP_LOGI(TAG, "No saved timing, using defaults");
    }

    ESP_LOGI(TAG, "Timing: HBP=%d HFP=%d HPW=%d | VBP=%d VFP=%d VPW=%d",
             s_config.hsync_back_porch, s_config.hsync_front_porch, s_config.hsync_pulse_width,
             s_config.vsync_back_porch, s_config.vsync_front_porch, s_config.vsync_pulse_width);

    return ESP_OK;
}

const timing_config_t* timing_config_get(void)
{
    return &s_config;
}

void timing_config_set_hsync_bp(uint16_t value) { s_config.hsync_back_porch = value; }
void timing_config_set_hsync_fp(uint16_t value) { s_config.hsync_front_porch = value; }
void timing_config_set_hsync_pw(uint16_t value) { s_config.hsync_pulse_width = value; }
void timing_config_set_vsync_bp(uint16_t value) { s_config.vsync_back_porch = value; }
void timing_config_set_vsync_fp(uint16_t value) { s_config.vsync_front_porch = value; }
void timing_config_set_vsync_pw(uint16_t value) { s_config.vsync_pulse_width = value; }

esp_err_t timing_config_save(void)
{
    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = nvs_set_blob(handle, NVS_KEY, &s_config, sizeof(timing_config_t));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }
    nvs_close(handle);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "Timing saved to NVS");
        s_is_custom = true;
    } else {
        ESP_LOGE(TAG, "Failed to save timing: %s", esp_err_to_name(ret));
    }
    return ret;
}

esp_err_t timing_config_reset(void)
{
    s_config = s_defaults;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (ret == ESP_OK) {
        nvs_erase_key(handle, NVS_KEY);
        nvs_commit(handle);
        nvs_close(handle);
    }

    s_is_custom = false;
    ESP_LOGI(TAG, "Timing reset to defaults");
    return ESP_OK;
}

bool timing_config_is_custom(void)
{
    return s_is_custom;
}
