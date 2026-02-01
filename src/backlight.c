/**
 * @file backlight.c
 * @brief LCD backlight control implementation using LEDC PWM
 */

#include "backlight.h"
#include "board_config.h"

#include "esp_log.h"
#include "driver/ledc.h"

static const char *TAG = "backlight";

static uint8_t s_current_brightness = 100;  // Default to 100%

esp_err_t backlight_init(void)
{
    ESP_LOGI(TAG, "Initialize backlight PWM on GPIO %d", LCD_BL_GPIO);
    
    // Configure LEDC timer
    ledc_timer_config_t timer_config = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LCD_BL_PWM_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = LCD_BL_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_config));
    
    // Configure LEDC channel
    ledc_channel_config_t channel_config = {
        .gpio_num = LCD_BL_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LCD_BL_PWM_CHANNEL,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel_config));
    
    // Set initial brightness
    backlight_set(s_current_brightness);
    
    ESP_LOGI(TAG, "Backlight initialized at %d%%", s_current_brightness);
    return ESP_OK;
}

void backlight_set(uint8_t brightness)
{
    if (brightness > 100) {
        brightness = 100;
    }
    
    s_current_brightness = brightness;
    
    // Convert percentage to duty cycle (8-bit resolution = 255 max)
    uint32_t duty = (brightness * 255) / 100;
    
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LCD_BL_PWM_CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LCD_BL_PWM_CHANNEL);
    
    ESP_LOGD(TAG, "Backlight set to %d%% (duty: %lu)", brightness, duty);
}

uint8_t backlight_get(void)
{
    return s_current_brightness;
}

void backlight_on(void)
{
    backlight_set(s_current_brightness > 0 ? s_current_brightness : 100);
}

void backlight_off(void)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LCD_BL_PWM_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LCD_BL_PWM_CHANNEL);
}
