/**
 * @file ui.c
 * @brief LVGL User Interface implementation
 * 
 * Main screen layout:
 * - Title at top
 * - Large counter display in center
 * - Increment (+) and Decrement (-) buttons
 * - Brightness slider at bottom
 */

#include "ui.h"
#include "backlight.h"
#include "board_config.h"

#include "esp_log.h"
#include "lvgl.h"

extern const lv_img_dsc_t Cat_normal;

static const char *TAG = "ui";

// UI elements
static lv_obj_t *s_counter_label = NULL;
static lv_obj_t *s_brightness_label = NULL;
static lv_obj_t *s_main_screen = NULL;
static lv_obj_t *s_cat_screen = NULL;
static int32_t s_counter_value = 0;

// Styles
static lv_style_t style_title;
static lv_style_t style_counter;
static lv_style_t style_btn;

/**
 * @brief Update counter display
 */
static void update_counter_display(void)
{
    if (s_counter_label) {
        lv_label_set_text_fmt(s_counter_label, "%ld", s_counter_value);
    }
}

/**
 * @brief Update brightness label
 */
static void update_brightness_label(uint8_t value)
{
    if (s_brightness_label) {
        lv_label_set_text_fmt(s_brightness_label, "Brightness: %d%%", value);
    }
}

/**
 * @brief Increment button callback
 */
static void btn_increment_cb(lv_event_t *e)
{
    s_counter_value++;
    update_counter_display();
    ESP_LOGI(TAG, "Counter: %ld", s_counter_value);
}

/**
 * @brief Decrement button callback
 */
static void btn_decrement_cb(lv_event_t *e)
{
    s_counter_value--;
    update_counter_display();
    ESP_LOGI(TAG, "Counter: %ld", s_counter_value);
}

/**
 * @brief Reset button callback
 */
static void btn_reset_cb(lv_event_t *e)
{
    s_counter_value = 0;
    update_counter_display();
    ESP_LOGI(TAG, "Counter reset");
}

/**
 * @brief Brightness slider callback
 */
static void slider_brightness_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    int32_t value = lv_slider_get_value(slider);
    
    backlight_set((uint8_t)value);
    update_brightness_label((uint8_t)value);
    
    ESP_LOGD(TAG, "Brightness: %ld%%", value);
}

static void btn_cat_back_cb(lv_event_t *e)
{
    (void)e;
    if (s_main_screen) {
        lv_screen_load(s_main_screen);
    }
}

static void create_cat_screen(void)
{
    s_cat_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_cat_screen, lv_color_hex(0x1a1a2e), 0);

    lv_obj_t *img = lv_img_create(s_cat_screen);
    lv_img_set_src(img, &Cat_normal);
    lv_obj_center(img);

    lv_obj_t *btn_back = lv_btn_create(s_cat_screen);
    lv_obj_set_size(btn_back, 80, 50);
    lv_obj_align(btn_back, LV_ALIGN_TOP_LEFT, 10, 10);
    lv_obj_add_style(btn_back, &style_btn, 0);
    lv_obj_add_event_cb(btn_back, btn_cat_back_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *label_back = lv_label_create(btn_back);
    lv_label_set_text(label_back, "<");
    lv_obj_center(label_back);
}

static void btn_cat_cb(lv_event_t *e)
{
    (void)e;
    if (!s_cat_screen) {
        create_cat_screen();
    }
    lv_screen_load(s_cat_screen);
}

/**
 * @brief Initialize styles
 */
static void init_styles(void)
{
    // Title style
    lv_style_init(&style_title);
    lv_style_set_text_font(&style_title, &lv_font_montserrat_28);
    lv_style_set_text_color(&style_title, lv_color_white());
    
    // Counter style (large font)
    lv_style_init(&style_counter);
    lv_style_set_text_font(&style_counter, &lv_font_montserrat_48);
    lv_style_set_text_color(&style_counter, lv_palette_main(LV_PALETTE_CYAN));
    
    // Button style
    lv_style_init(&style_btn);
    lv_style_set_radius(&style_btn, 10);
    lv_style_set_bg_color(&style_btn, lv_palette_main(LV_PALETTE_BLUE));
    lv_style_set_text_font(&style_btn, &lv_font_montserrat_28);
}

/**
 * @brief Create the main UI screen
 */
static void create_main_screen(void)
{
    // Get active screen
    lv_obj_t *scr = lv_screen_active();
    s_main_screen = scr;
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x222831), 0);
    
    // ===== Title =====
    lv_obj_t *title = lv_label_create(scr);
    lv_obj_add_style(title, &style_title, 0);
    lv_label_set_text(title, "ESP32-S3 Counter Demo");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);
    
    // ===== Counter display =====
    s_counter_label = lv_label_create(scr);
    lv_obj_add_style(s_counter_label, &style_counter, 0);
    lv_label_set_text(s_counter_label, "0");
    lv_obj_align(s_counter_label, LV_ALIGN_CENTER, 0, -60);
    
    // ===== Button container =====
    lv_obj_t *btn_container = lv_obj_create(scr);
    lv_obj_set_size(btn_container, 460, 80);
    lv_obj_align(btn_container, LV_ALIGN_CENTER, 0, 40);
    lv_obj_set_flex_flow(btn_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_container, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(btn_container, 0, 0);
    
    // Decrement button (-)
    lv_obj_t *btn_dec = lv_btn_create(btn_container);
    lv_obj_add_style(btn_dec, &style_btn, 0);
    lv_obj_set_size(btn_dec, 100, 60);
    lv_obj_add_event_cb(btn_dec, btn_decrement_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *label_dec = lv_label_create(btn_dec);
    lv_label_set_text(label_dec, "-");
    lv_obj_center(label_dec);
    
    // Reset button
    lv_obj_t *btn_reset = lv_btn_create(btn_container);
    lv_obj_set_style_bg_color(btn_reset, lv_palette_main(LV_PALETTE_ORANGE), 0);
    lv_obj_set_style_radius(btn_reset, 10, 0);
    lv_obj_set_size(btn_reset, 100, 60);
    lv_obj_add_event_cb(btn_reset, btn_reset_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *label_reset = lv_label_create(btn_reset);
    lv_label_set_text(label_reset, "RST");
    lv_obj_set_style_text_font(label_reset, &lv_font_montserrat_20, 0);
    lv_obj_center(label_reset);

    // Cat button
    lv_obj_t *btn_cat = lv_btn_create(btn_container);
    lv_obj_set_style_bg_color(btn_cat, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_obj_set_style_radius(btn_cat, 10, 0);
    lv_obj_set_size(btn_cat, 100, 60);
    lv_obj_add_event_cb(btn_cat, btn_cat_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *label_cat = lv_label_create(btn_cat);
    lv_label_set_text(label_cat, "CAT");
    lv_obj_set_style_text_font(label_cat, &lv_font_montserrat_20, 0);
    lv_obj_center(label_cat);
    
    // Increment button (+)
    lv_obj_t *btn_inc = lv_btn_create(btn_container);
    lv_obj_add_style(btn_inc, &style_btn, 0);
    lv_obj_set_size(btn_inc, 100, 60);
    lv_obj_add_event_cb(btn_inc, btn_increment_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t *label_inc = lv_label_create(btn_inc);
    lv_label_set_text(label_inc, "+");
    lv_obj_center(label_inc);
    
    // ===== Brightness section =====
    s_brightness_label = lv_label_create(scr);
    lv_obj_set_style_text_color(s_brightness_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_brightness_label, &lv_font_montserrat_18, 0);
    update_brightness_label(backlight_get());
    lv_obj_align(s_brightness_label, LV_ALIGN_BOTTOM_MID, 0, -100);
    
    // Brightness slider
    lv_obj_t *slider = lv_slider_create(scr);
    lv_obj_set_size(slider, 350, 30);
    lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -50);
    lv_slider_set_range(slider, 5, 100);  // Min 5% to keep display visible
    lv_slider_set_value(slider, backlight_get(), LV_ANIM_OFF);
    lv_obj_add_event_cb(slider, slider_brightness_cb, LV_EVENT_VALUE_CHANGED, NULL);
    
    // Style the slider
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x404040), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_palette_main(LV_PALETTE_YELLOW), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_palette_main(LV_PALETTE_YELLOW), LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 5, LV_PART_KNOB);
}

esp_err_t ui_init(void)
{
    ESP_LOGI(TAG, "Initialize UI");
    
    init_styles();
    create_main_screen();
    
    ESP_LOGI(TAG, "UI initialized");
    return ESP_OK;
}

int32_t ui_get_counter(void)
{
    return s_counter_value;
}
