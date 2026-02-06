/**
 * @file main.c
 * @brief Main application entry point
 * 
 * ESP32-S3 4" RGB LCD Demo with LVGL 9
 * - ST7701S display (480x480)
 * - GT911 touch controller
 * - Counter with buttons
 * - Brightness slider
 */

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"

#include "esp_lcd_panel_rgb.h"

#include "lvgl.h"

#include "board_config.h"
#include "display.h"
#include "touch.h"
#include "backlight.h"
#include "ui.h"
#include "timing_config.h"
#include "uart_console.h"
#include "app_settings.h"
#include "wifi_manager.h"
#include "fronius_api.h"
#include "ota_server.h"

static const char *TAG = "main";

// LVGL mutex for thread safety
static SemaphoreHandle_t s_lvgl_mutex = NULL;

// Display and touch handles
static esp_lcd_panel_handle_t s_panel_handle = NULL;
static esp_lcd_touch_handle_t s_touch_handle = NULL;

// LVGL display
static lv_display_t *s_disp = NULL;
static lv_indev_t *s_indev = NULL;

/**
 * @brief LVGL flush callback
 */
static void lvgl_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    esp_lcd_panel_draw_bitmap(s_panel_handle, 
                              area->x1, area->y1, 
                              area->x2 + 1, area->y2 + 1, 
                              px_map);
    
    lv_display_flush_ready(disp);
}

/**
 * @brief LVGL touch read callback
 */
static void lvgl_touch_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    esp_lcd_touch_point_data_t touch_point_data[1];
    uint8_t touch_cnt = 0;
    static uint32_t s_touch_err_log_ts_ms = 0;
    uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000);
    
    // Read touch data
    esp_err_t r1 = esp_lcd_touch_read_data(s_touch_handle);
    if (r1 != ESP_OK) {
        if (now_ms - s_touch_err_log_ts_ms > 1000) {
            s_touch_err_log_ts_ms = now_ms;
            ESP_LOGW(TAG, "Touch read_data failed: %s", esp_err_to_name(r1));
        }
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    
    // Get touch data using new API
    esp_err_t ret = esp_lcd_touch_get_data(s_touch_handle, touch_point_data, &touch_cnt, 1);
    
    if (ret == ESP_OK && touch_cnt > 0) {
        data->point.x = touch_point_data[0].x;
        data->point.y = touch_point_data[0].y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        if (ret != ESP_OK && now_ms - s_touch_err_log_ts_ms > 1000) {
            s_touch_err_log_ts_ms = now_ms;
            ESP_LOGW(TAG, "Touch get_data failed: %s", esp_err_to_name(ret));
        }
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

/**
 * @brief LVGL tick timer callback
 */
static void lvgl_tick_cb(void *arg)
{
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

/**
 * @brief Initialize LVGL library and drivers
 */
static esp_err_t lvgl_init(void)
{
    ESP_LOGI(TAG, "Initialize LVGL");
    
    // Initialize LVGL library
    lv_init();
    
    // Create LVGL display
    s_disp = lv_display_create(LCD_H_RES, LCD_V_RES);
    if (!s_disp) {
        ESP_LOGE(TAG, "Failed to create LVGL display");
        return ESP_FAIL;
    }
    
    // Allocate draw buffers in Internal RAM
    // This avoids PSRAM bandwidth conflicts with RGB DMA
    size_t buf_size = LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(lv_color16_t);
    void *buf1 = heap_caps_malloc(buf_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    void *buf2 = NULL;  // Single buffer like reference
    
    if (!buf1) {
        ESP_LOGE(TAG, "Failed to allocate draw buffer from internal RAM");
        // Fallback to PSRAM if internal RAM not available
        buf1 = heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
        if (!buf1) {
            ESP_LOGE(TAG, "Failed to allocate draw buffer");
            return ESP_ERR_NO_MEM;
        }
        ESP_LOGW(TAG, "Using PSRAM for draw buffer (internal RAM insufficient)");
    }
    
    ESP_LOGI(TAG, "Draw buffer size: %u bytes (internal RAM)", buf_size);
    
    // Set draw buffer (single buffer like reference project)
    lv_display_set_buffers(s_disp, buf1, buf2, buf_size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    
    // Set flush callback
    lv_display_set_flush_cb(s_disp, lvgl_flush_cb);
    
    // Create touch input device
    s_indev = lv_indev_create();
    if (!s_indev) {
        ESP_LOGE(TAG, "Failed to create LVGL input device");
        return ESP_FAIL;
    }
    
    lv_indev_set_type(s_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_indev, lvgl_touch_cb);
    lv_indev_set_display(s_indev, s_disp);
    
    // Create LVGL tick timer
    const esp_timer_create_args_t tick_timer_args = {
        .callback = lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&tick_timer_args, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, LVGL_TICK_PERIOD_MS * 1000));
    
    ESP_LOGI(TAG, "LVGL initialized");
    return ESP_OK;
}

/**
 * @brief LVGL task - handles UI rendering
 */
static void lvgl_task(void *arg)
{
    ESP_LOGI(TAG, "LVGL task started");
    
    while (1) {
        if (xSemaphoreTake(s_lvgl_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            uint32_t time_till_next = lv_timer_handler();
            xSemaphoreGive(s_lvgl_mutex);
            
            // Sleep until next LVGL task
            if (time_till_next > 500) {
                time_till_next = 500;
            }
            vTaskDelay(pdMS_TO_TICKS(time_till_next));
        } else {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}

/**
 * @brief Lock LVGL mutex
 */
bool lvgl_lock(uint32_t timeout_ms)
{
    return xSemaphoreTake(s_lvgl_mutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

/**
 * @brief Unlock LVGL mutex
 */
void lvgl_unlock(void)
{
    xSemaphoreGive(s_lvgl_mutex);
}

void app_main(void)
{
    ESP_LOGI(TAG, "=================================");
    ESP_LOGI(TAG, "ESP32-S3 Fronius Monitor");
    ESP_LOGI(TAG, "Display: ST7701S 480x480");
    ESP_LOGI(TAG, "Touch: GT911");
    ESP_LOGI(TAG, "=================================");
    
    // Initialize timing config from NVS (MUST be before display_init!)
    ESP_ERROR_CHECK(timing_config_init());
   
     // Load application settings
    ESP_ERROR_CHECK(app_settings_init());

    // Small delay to let system stabilize
    vTaskDelay(pdMS_TO_TICKS(100));
   
    // Start UART console for timing adjustment
    ESP_ERROR_CHECK(uart_console_init());

   // Small delay to let system stabilize
    vTaskDelay(pdMS_TO_TICKS(100));

    // Initialize WiFi and API polling
    ESP_ERROR_CHECK(wifi_manager_init());
    
    
    
    ESP_ERROR_CHECK(fronius_api_start());
    ESP_ERROR_CHECK(ota_server_start());
    
    // Create LVGL mutex
    s_lvgl_mutex = xSemaphoreCreateMutex();
    assert(s_lvgl_mutex);
    
    // Initialize backlight (start with display off)
    ESP_ERROR_CHECK(backlight_init());
    backlight_off();
    
    // Initialize display
    ESP_ERROR_CHECK(display_init(&s_panel_handle));
    
    // Initialize touch
    ESP_ERROR_CHECK(touch_init(&s_touch_handle));
    
    // Initialize LVGL
    ESP_ERROR_CHECK(lvgl_init());
    
    // Initialize UI (with LVGL lock)
    if (lvgl_lock(1000)) {
        ESP_ERROR_CHECK(ui_init());
        lvgl_unlock();
    }
    
    // Turn on backlight
    backlight_on();
    
    // Create LVGL task
    xTaskCreatePinnedToCore(lvgl_task, "lvgl", LVGL_TASK_STACK_SIZE, NULL, 
                           LVGL_TASK_PRIORITY, NULL, 1);
    
    ESP_LOGI(TAG, "Application started successfully!");
}
