// ...existing code...
/**
 * @file wifi_manager.c
 * @brief WiFi management utilities
 */

#include "wifi_manager.h"

#include "app_settings.h"
#include "esp_event.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_ip_addr.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "wifi";

#define WIFI_MANAGER_CONNECTED_BIT BIT0
#define WIFI_MANAGER_FAIL_BIT      BIT1
#define WIFI_MANAGER_MAX_RETRY     5

static wifi_manager_status_t s_status;
static wifi_manager_ap_info_t s_scan_results[WIFI_MANAGER_SCAN_MAX_RESULTS];
static size_t s_scan_count;
static bool s_scan_ready;
static bool s_scan_in_progress;
static SemaphoreHandle_t s_mutex;
static EventGroupHandle_t s_wifi_event_group;
static int s_retry_num;
static bool s_wifi_started;

static void status_lock(void)
{
    if (s_mutex) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
    }
}

static void status_unlock(void)
{
    if (s_mutex) {
        xSemaphoreGive(s_mutex);
    }
}

static void status_set_state(wifi_manager_state_t state)
{
    status_lock();
    s_status.state = state;
    status_unlock();
}

static void status_update_ip(const esp_netif_ip_info_t *ip_info)
{
    status_lock();
    if (ip_info) {
        snprintf(s_status.ip_addr, sizeof(s_status.ip_addr), IPSTR, IP2STR(&ip_info->ip));
    } else {
        s_status.ip_addr[0] = '\0';
    }
    status_unlock();
}

static void status_update_rssi_locked(void)
{
    wifi_ap_record_t ap_info;
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        s_status.rssi = ap_info.rssi;
        strlcpy(s_status.ssid, (const char *)ap_info.ssid, sizeof(s_status.ssid));
    }
}

static void status_update_rssi(void)
{
    status_lock();
    status_update_rssi_locked();
    status_unlock();
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "WiFi STA started");
        esp_wifi_connect();
        return;
    }

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_CONNECTED) {
        status_set_state(WIFI_MANAGER_STATUS_CONNECTING);
        status_update_rssi();
        return;
    }

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnected = (const wifi_event_sta_disconnected_t *)event_data;
        uint8_t reason = disconnected ? disconnected->reason : 0;

        status_lock();
        s_status.state = WIFI_MANAGER_STATUS_DISCONNECTED;
        s_status.last_disconnect_reason = reason;
        s_status.ip_addr[0] = '\0';
        status_unlock();

        if (s_status.has_credentials && s_retry_num < WIFI_MANAGER_MAX_RETRY) {
            s_retry_num++;
            ESP_LOGW(TAG, "Disconnected (reason=%u), retry %d/%d", reason, s_retry_num, WIFI_MANAGER_MAX_RETRY);
            esp_wifi_connect();
            status_set_state(WIFI_MANAGER_STATUS_CONNECTING);
        } else {
            ESP_LOGW(TAG, "Disconnected (reason=%u), giving up", reason);
            xEventGroupSetBits(s_wifi_event_group, WIFI_MANAGER_FAIL_BIT);
        }
        return;
    }

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_SCAN_DONE) {
        ESP_LOGI(TAG, "WIFI_EVENT_SCAN_DONE");
        wifi_ap_record_t ap_records[WIFI_MANAGER_SCAN_MAX_RESULTS];
        uint16_t count = WIFI_MANAGER_SCAN_MAX_RESULTS;
        if (esp_wifi_scan_get_ap_records(&count, ap_records) == ESP_OK) {
            status_lock();
            s_scan_count = count;
            for (uint16_t i = 0; i < count; i++) {
                snprintf(s_scan_results[i].ssid, sizeof(s_scan_results[i].ssid), "%s",
                         (const char *)ap_records[i].ssid);
                s_scan_results[i].rssi = ap_records[i].rssi;
                s_scan_results[i].authmode = ap_records[i].authmode;
            }
            s_scan_ready = true;
            s_scan_in_progress = false;
            status_unlock();
        } else {
            status_lock();
            s_scan_ready = false;
            s_scan_in_progress = false;
            status_unlock();
        }
        return;
    }

    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = (const ip_event_got_ip_t *)event_data;
        status_set_state(WIFI_MANAGER_STATUS_CONNECTED);
        status_update_ip(event ? &event->ip_info : NULL);
        status_update_rssi();
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_MANAGER_CONNECTED_BIT);
        ESP_LOGI(TAG, "Got IP: %s", s_status.ip_addr);
        return;
    }
}

esp_err_t wifi_manager_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    if (!s_mutex) {
        return ESP_ERR_NO_MEM;
    }

    s_wifi_event_group = xEventGroupCreate();
    if (!s_wifi_event_group) {
        return ESP_ERR_NO_MEM;
    }

    memset(&s_status, 0, sizeof(s_status));
    s_status.state = WIFI_MANAGER_STATUS_DISCONNECTED;

    ESP_ERROR_CHECK(esp_netif_init());
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    esp_netif_t *netif = esp_netif_create_default_wifi_sta();
    if (!netif) {
        return ESP_FAIL;
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    s_retry_num = 0;
    s_wifi_started = false;

    ESP_LOGI(TAG, "WiFi manager initialized");
    return ESP_OK;
}

esp_err_t wifi_manager_connect(void)
{
    const app_settings_t *settings = app_settings_get();
    if (!settings || settings->wifi_ssid[0] == '\0') {
        status_lock();
        s_status.has_credentials = false;
        s_status.state = WIFI_MANAGER_STATUS_DISCONNECTED;
        s_status.ssid[0] = '\0';
        status_unlock();
        ESP_LOGW(TAG, "WiFi credentials not configured");
        return ESP_ERR_INVALID_STATE;
    }

    wifi_config_t wifi_config = { 0 };
    strlcpy((char *)wifi_config.sta.ssid, settings->wifi_ssid, sizeof(wifi_config.sta.ssid));
    strlcpy((char *)wifi_config.sta.password, settings->wifi_password, sizeof(wifi_config.sta.password));
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set WiFi config: %s", esp_err_to_name(err));
        return err;
    }

    status_lock();
    s_status.has_credentials = true;
    s_status.last_disconnect_reason = 0;
    s_status.state = WIFI_MANAGER_STATUS_CONNECTING;
    strlcpy(s_status.ssid, settings->wifi_ssid, sizeof(s_status.ssid));
    status_unlock();

    s_retry_num = 0;
    xEventGroupClearBits(s_wifi_event_group, WIFI_MANAGER_CONNECTED_BIT | WIFI_MANAGER_FAIL_BIT);

    if (!s_wifi_started) {
        err = esp_wifi_start();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_wifi_start failed: %s", esp_err_to_name(err));
            return err;
        }
        s_wifi_started = true;
    }

    ESP_LOGI(TAG, "Connecting to WiFi SSID: %s", settings->wifi_ssid);
    return esp_wifi_connect();
}

esp_err_t wifi_manager_request_scan(void)
{
    status_lock();
    if (s_scan_in_progress) {
        status_unlock();
        return ESP_ERR_INVALID_STATE;
    }
    s_scan_in_progress = true;
    s_scan_ready = false;
    status_unlock();

     

    wifi_scan_config_t scan_cfg = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };

    ESP_LOGI(TAG, "Starting WiFi scan");
    esp_err_t scan_err = esp_wifi_scan_start(&scan_cfg, false);
    if (scan_err != ESP_OK) {
        ESP_LOGE(TAG, "WiFi scan start failed: %s", esp_err_to_name(scan_err));
        status_lock();
        s_scan_in_progress = false;
        s_scan_ready = false;
        status_unlock();
    }
    return scan_err;
}

bool wifi_manager_scan_ready(void)
{
    bool ready;
    status_lock();
    ready = s_scan_ready;
    status_unlock();
    return ready;
}

size_t wifi_manager_get_scan_results(wifi_manager_ap_info_t *results, size_t max_results)
{
    if (!results || max_results == 0) {
        return 0;
    }

    status_lock();
    size_t count = (s_scan_count < max_results) ? s_scan_count : max_results;
    for (size_t i = 0; i < count; i++) {
        results[i] = s_scan_results[i];
    }
    s_scan_ready = false;
    status_unlock();

    return count;
}

void wifi_manager_get_status(wifi_manager_status_t *status)
{
    if (!status) {
        return;
    }
    status_lock();
    status_update_rssi_locked();
    *status = s_status;
    status_unlock();
}
// ...existing code...