/**
 * @file ui.c
 * @brief LVGL User Interface implementation
 */

#include "ui.h"

#include "app_settings.h"
#include "fronius_api.h"
#include "wifi_manager.h"

#include "esp_log.h"
#include "lvgl.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "ui";

#define UI_UPDATE_INTERVAL_MS 1000
#define UI_WIFI_SCAN_PLACEHOLDER "Scan to list"
#define UI_WIFI_SCAN_EMPTY_LABEL "No networks found"

static lv_style_t style_title;
static lv_style_t style_card;
static lv_style_t style_value;
static lv_style_t style_label;
static lv_style_t style_muted;

static lv_obj_t *s_wifi_status_label_main = NULL;
static lv_obj_t *s_wifi_status_label_detail = NULL;
static lv_obj_t *s_data_status_label = NULL;
static lv_obj_t *s_pv_value_label = NULL;
static lv_obj_t *s_grid_value_label = NULL;
static lv_obj_t *s_battery_value_label = NULL;
static lv_obj_t *s_day_value_label = NULL;
static lv_obj_t *s_status_value_label = NULL;

static lv_obj_t *s_wifi_dropdown = NULL;
static lv_obj_t *s_wifi_password = NULL;
static lv_obj_t *s_inverter_ip = NULL;
static lv_obj_t *s_keyboard = NULL;
static lv_obj_t *s_scan_status_label = NULL;
static lv_obj_t *s_ota_label = NULL;

static void init_styles(void)
{
    lv_style_init(&style_title);
    lv_style_set_text_font(&style_title, &lv_font_montserrat_24);
    lv_style_set_text_color(&style_title, lv_color_white());

    lv_style_init(&style_card);
    lv_style_set_radius(&style_card, 14);
    lv_style_set_bg_color(&style_card, lv_color_hex(0x2f3640));
    lv_style_set_pad_all(&style_card, 12);

    lv_style_init(&style_value);
    lv_style_set_text_font(&style_value, &lv_font_montserrat_28);
    lv_style_set_text_color(&style_value, lv_palette_lighten(LV_PALETTE_CYAN, 2));

    lv_style_init(&style_label);
    lv_style_set_text_font(&style_label, &lv_font_montserrat_18);
    lv_style_set_text_color(&style_label, lv_color_hex(0xe0e0e0));

    lv_style_init(&style_muted);
    lv_style_set_text_font(&style_muted, &lv_font_montserrat_16);
    lv_style_set_text_color(&style_muted, lv_color_hex(0x9aa0a6));
}

static lv_obj_t *create_status_bar(lv_obj_t *parent, const char *title, lv_obj_t **wifi_label_out)
{
    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_set_size(bar, 460, 50);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x1f252d), 0);
    lv_obj_set_style_radius(bar, 12, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bar, 12, 0);

    lv_obj_t *title_label = lv_label_create(bar);
    lv_obj_add_style(title_label, &style_title, 0);
    lv_label_set_text(title_label, title);

    lv_obj_t *wifi_label = lv_label_create(bar);
    lv_obj_add_style(wifi_label, &style_muted, 0);
    lv_label_set_text(wifi_label, "WiFi: --");

    if (wifi_label_out) {
        *wifi_label_out = wifi_label;
    }

    return bar;
}

static lv_obj_t *create_metric_card(lv_obj_t *parent, const char *icon, const char *label, lv_obj_t **value_label_out)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 210, 140);
    lv_obj_add_style(card, &style_card, 0);

    lv_obj_t *label_line = lv_label_create(card);
    lv_obj_add_style(label_line, &style_label, 0);
    lv_label_set_text_fmt(label_line, "%s  %s", icon, label);
    lv_obj_align(label_line, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_t *value_label = lv_label_create(card);
    lv_obj_add_style(value_label, &style_value, 0);
    lv_label_set_text(value_label, "--");
    lv_obj_align(value_label, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    if (value_label_out) {
        *value_label_out = value_label;
    }

    return card;
}

static void update_wifi_labels(const wifi_manager_status_t *status)
{
    if (!status) {
        return;
    }

    char text[128];
    if (status->state == WIFI_MANAGER_STATUS_CONNECTED) {
        snprintf(text, sizeof(text), "WiFi: %s %s", status->ssid, status->ip_addr);
    } else if (status->state == WIFI_MANAGER_STATUS_CONNECTING) {
        snprintf(text, sizeof(text), "WiFi: Connecting...");
    } else if (!status->has_credentials) {
        snprintf(text, sizeof(text), "WiFi: Not configured");
    } else {
        snprintf(text, sizeof(text), "WiFi: Disconnected (%u)", status->last_disconnect_reason);
    }

    if (s_wifi_status_label_main) {
        lv_label_set_text(s_wifi_status_label_main, text);
    }
    if (s_wifi_status_label_detail) {
        lv_label_set_text(s_wifi_status_label_detail, text);
    }

    if (s_ota_label) {
        if (status->state == WIFI_MANAGER_STATUS_CONNECTED && status->ip_addr[0] != '\0') {
            lv_label_set_text_fmt(s_ota_label, "OTA: http://%s/", status->ip_addr);
        } else {
            lv_label_set_text(s_ota_label, "OTA: connect to WiFi");
        }
    }
}

static void update_scan_results(void)
{
    if (!wifi_manager_scan_ready() || !s_wifi_dropdown) {
        return;
    }

    wifi_manager_ap_info_t results[WIFI_MANAGER_SCAN_MAX_RESULTS];
    size_t count = wifi_manager_get_scan_results(results, WIFI_MANAGER_SCAN_MAX_RESULTS);
    char options[600] = { 0 };

    if (count == 0) {
        snprintf(options, sizeof(options), UI_WIFI_SCAN_EMPTY_LABEL);
    } else {
        size_t offset = 0;
        for (size_t i = 0; i < count && offset < sizeof(options); i++) {
            int written = snprintf(options + offset, sizeof(options) - offset, "%s%s", results[i].ssid,
                                   (i + 1 < count) ? "\n" : "");
            if (written < 0 || (size_t)written >= sizeof(options) - offset) {
                break;
            }
            offset += (size_t)written;
        }
    }

    if (options[0] == '\0') {
        snprintf(options, sizeof(options), UI_WIFI_SCAN_EMPTY_LABEL);
    }
    lv_dropdown_set_options(s_wifi_dropdown, options);

    const app_settings_t *settings = app_settings_get();
    if (count > 0 && settings && settings->wifi_ssid[0] != '\0') {
        for (size_t i = 0; i < count; i++) {
            if (strcmp(results[i].ssid, settings->wifi_ssid) == 0) {
                lv_dropdown_set_selected(s_wifi_dropdown, (uint16_t)i);
                break;
            }
        }
    }

    if (s_scan_status_label) {
        if (count == 0) {
            lv_label_set_text(s_scan_status_label, "No networks found");
        } else {
            lv_label_set_text_fmt(s_scan_status_label, "Scan complete (%u)", (unsigned)count);
        }
    }
}

static void update_fronius_labels(const fronius_data_t *data)
{
    if (!data) {
        return;
    }

    if (s_pv_value_label) {
        lv_label_set_text_fmt(s_pv_value_label, "%.0f W", data->pv_power_w);
    }

    if (s_grid_value_label) {
        const char *direction = data->grid_power_w >= 0.0f ? "Import" : "Export";
        lv_label_set_text_fmt(s_grid_value_label, "%s %.0f W", direction, fabsf(data->grid_power_w));
    }

    if (s_battery_value_label) {
        if (data->battery_soc >= 0.0f) {
            lv_label_set_text_fmt(s_battery_value_label, "%.0f %%", data->battery_soc);
        } else {
            lv_label_set_text(s_battery_value_label, "N/A");
        }
    }

    if (s_day_value_label) {
        lv_label_set_text_fmt(s_day_value_label, "%.2f kWh", data->day_energy_kwh);
    }

    if (s_status_value_label) {
        if (data->inverter_status >= 0) {
            lv_label_set_text(s_status_value_label, data->inverter_status_text);
        } else {
            lv_label_set_text(s_status_value_label, "N/A");
        }
    }

    if (s_data_status_label) {
        if (data->valid) {
            lv_label_set_text(s_data_status_label, "Live data updated");
        } else {
            lv_label_set_text(s_data_status_label, data->error);
        }
    }
}

static bool ui_is_placeholder_ssid(const char *ssid)
{
    if (!ssid) {
        return true;
    }
    return strcmp(ssid, UI_WIFI_SCAN_PLACEHOLDER) == 0 || strcmp(ssid, UI_WIFI_SCAN_EMPTY_LABEL) == 0;
}

static void ui_update_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    wifi_manager_status_t wifi_status;
    fronius_data_t data;

    wifi_manager_get_status(&wifi_status);
    fronius_api_get_data(&data);

    update_wifi_labels(&wifi_status);
    update_fronius_labels(&data);
    update_scan_results();
}

static void keyboard_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_READY) {
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_keyboard_set_textarea(s_keyboard, NULL);
    }
}

static void textarea_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *ta = lv_event_get_target(e);

    if (code == LV_EVENT_FOCUSED) {
        lv_keyboard_set_textarea(s_keyboard, ta);
        lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

static void scan_button_cb(lv_event_t *e)
{
    (void)e;
    esp_err_t err = wifi_manager_request_scan();
    if (s_scan_status_label) {
        if (err == ESP_OK) {
            lv_label_set_text(s_scan_status_label, "Scanning...");
        } else {
            lv_label_set_text(s_scan_status_label, "Scan busy");
        }
    }
}

static void save_button_cb(lv_event_t *e)
{
    (void)e;
    char ssid[APP_SETTINGS_SSID_MAX_LEN + 1] = { 0 };
    lv_dropdown_get_selected_str(s_wifi_dropdown, ssid, sizeof(ssid));

    if (ui_is_placeholder_ssid(ssid)) {
        ssid[0] = '\0';
    }

    const char *password = lv_textarea_get_text(s_wifi_password);
    const char *inverter_ip = lv_textarea_get_text(s_inverter_ip);

    app_settings_update_wifi(ssid, password);
    app_settings_update_inverter_ip(inverter_ip);
    wifi_manager_connect();

    if (s_scan_status_label) {
        lv_label_set_text(s_scan_status_label, "Settings saved");
    }

    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(s_keyboard, NULL);
}

static void create_overview_tab(lv_obj_t *tab)
{
    create_status_bar(tab, "Overview", &s_wifi_status_label_main);

    lv_obj_t *grid = lv_obj_create(tab);
    lv_obj_set_size(grid, 460, 330);
    lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START);

    create_metric_card(grid, LV_SYMBOL_POWER, "PV Power", &s_pv_value_label);
    create_metric_card(grid, LV_SYMBOL_UP, "Grid", &s_grid_value_label);
    create_metric_card(grid, LV_SYMBOL_BATTERY_FULL, "Battery", &s_battery_value_label);

    s_data_status_label = lv_label_create(tab);
    lv_obj_add_style(s_data_status_label, &style_muted, 0);
    lv_label_set_text(s_data_status_label, "Waiting for data");
    lv_obj_align(s_data_status_label, LV_ALIGN_BOTTOM_MID, 0, -20);
}

static void create_detail_tab(lv_obj_t *tab)
{
    create_status_bar(tab, "Details", &s_wifi_status_label_detail);

    lv_obj_t *grid = lv_obj_create(tab);
    lv_obj_set_size(grid, 460, 330);
    lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START);

    create_metric_card(grid, LV_SYMBOL_REFRESH, "Daily Energy", &s_day_value_label);
    create_metric_card(grid, LV_SYMBOL_SETTINGS, "Inverter", &s_status_value_label);

    s_ota_label = lv_label_create(tab);
    lv_obj_add_style(s_ota_label, &style_muted, 0);
    lv_label_set_text(s_ota_label, "OTA: connect to WiFi");
    lv_obj_align(s_ota_label, LV_ALIGN_BOTTOM_MID, 0, -20);
}

static void create_settings_tab(lv_obj_t *tab)
{
    lv_obj_t *title = lv_label_create(tab);
    lv_obj_add_style(title, &style_title, 0);
    lv_label_set_text(title, "Settings");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    lv_obj_t *container = lv_obj_create(tab);
    lv_obj_set_size(container, 460, 330);
    lv_obj_align(container, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_bg_opa(container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(container, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(container, 12, 0);

    lv_obj_t *wifi_label = lv_label_create(container);
    lv_obj_add_style(wifi_label, &style_label, 0);
    lv_label_set_text(wifi_label, "WiFi Network");

    lv_obj_t *wifi_row = lv_obj_create(container);
    lv_obj_set_size(wifi_row, 460, 50);
    lv_obj_set_style_bg_opa(wifi_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(wifi_row, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(wifi_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wifi_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    s_wifi_dropdown = lv_dropdown_create(wifi_row);
    lv_obj_set_width(s_wifi_dropdown, 320);

    lv_obj_t *scan_btn = lv_btn_create(wifi_row);
    lv_obj_set_size(scan_btn, 100, 40);
    lv_obj_add_event_cb(scan_btn, scan_button_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *scan_label = lv_label_create(scan_btn);
    lv_label_set_text(scan_label, "Scan");
    lv_obj_center(scan_label);

    s_scan_status_label = lv_label_create(container);
    lv_obj_add_style(s_scan_status_label, &style_muted, 0);
    lv_label_set_text(s_scan_status_label, "");

    lv_obj_t *pass_label = lv_label_create(container);
    lv_obj_add_style(pass_label, &style_label, 0);
    lv_label_set_text(pass_label, "WiFi Password");

    s_wifi_password = lv_textarea_create(container);
    lv_obj_set_width(s_wifi_password, 460);
    lv_textarea_set_password_mode(s_wifi_password, true);
    lv_textarea_set_one_line(s_wifi_password, true);
    lv_obj_add_event_cb(s_wifi_password, textarea_event_cb, LV_EVENT_FOCUSED, NULL);

    lv_obj_t *ip_label = lv_label_create(container);
    lv_obj_add_style(ip_label, &style_label, 0);
    lv_label_set_text(ip_label, "Fronius Inverter IP");

    s_inverter_ip = lv_textarea_create(container);
    lv_obj_set_width(s_inverter_ip, 460);
    lv_textarea_set_one_line(s_inverter_ip, true);
    lv_obj_add_event_cb(s_inverter_ip, textarea_event_cb, LV_EVENT_FOCUSED, NULL);

    lv_obj_t *save_btn = lv_btn_create(container);
    lv_obj_set_size(save_btn, 160, 45);
    lv_obj_add_event_cb(save_btn, save_button_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *save_label = lv_label_create(save_btn);
    lv_label_set_text(save_label, "Save");
    lv_obj_center(save_label);

   

    const app_settings_t *settings = app_settings_get();
    if (settings) {
        if (settings->wifi_ssid[0] != '\0') {
            lv_dropdown_set_options(s_wifi_dropdown, settings->wifi_ssid);
        } else {
            lv_dropdown_set_options(s_wifi_dropdown, UI_WIFI_SCAN_PLACEHOLDER);
        }
        lv_textarea_set_text(s_wifi_password, settings->wifi_password);
        lv_textarea_set_text(s_inverter_ip, settings->inverter_ip);
    }

    s_keyboard = lv_keyboard_create(tab);
    lv_keyboard_set_mode(s_keyboard, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_obj_add_event_cb(s_keyboard, keyboard_event_cb, LV_EVENT_READY, NULL);
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(s_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
}

esp_err_t ui_init(void)
{
    ESP_LOGI(TAG, "Initialize UI");

    init_styles();

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x181c22), 0);

    lv_obj_t *tabview = lv_tabview_create(scr);
    lv_obj_set_size(tabview, 480, 480);
    lv_tabview_set_tab_bar_size(tabview, 45);

    lv_obj_t *tab_overview = lv_tabview_add_tab(tabview, "Overview");
    lv_obj_t *tab_details = lv_tabview_add_tab(tabview, "Details");
    lv_obj_t *tab_settings = lv_tabview_add_tab(tabview, "Settings");

    create_overview_tab(tab_overview);
    create_detail_tab(tab_details);
    create_settings_tab(tab_settings);

    lv_timer_create(ui_update_timer_cb, UI_UPDATE_INTERVAL_MS, NULL);

    ESP_LOGI(TAG, "UI initialized");
    return ESP_OK;
}
