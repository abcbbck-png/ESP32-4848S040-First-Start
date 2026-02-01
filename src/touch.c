/**
 * @file touch.c
 * @brief GT911 touch driver implementation
 */

#include "touch.h"
#include "board_config.h"

#include "esp_log.h"
#include "esp_check.h"
#include "driver/i2c.h"
#include "esp_lcd_touch_gt911.h"

static const char *TAG = "touch";

static esp_lcd_touch_handle_t s_touch_handle = NULL;
static uint16_t s_gt911_x_raw_max = 0;
static uint16_t s_gt911_y_raw_max = 0;
static uint8_t s_gt911_switches = 0;
static esp_lcd_touch_io_gt911_config_t s_tp_gt911_config;


#define GT911_REG_SWITCHES      0x804D
#define GT911_REG_MAX_VALUES    0x8048

static esp_err_t gt911_read_reg(uint8_t addr, uint16_t reg, uint8_t *out, size_t out_len)
{
    uint8_t reg_be[2] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF) };
    return i2c_master_write_read_device(TOUCH_I2C_NUM, addr, reg_be, sizeof(reg_be), out, out_len, pdMS_TO_TICKS(50));
}

static void gt911_process_coordinates(esp_lcd_touch_handle_t tp, uint16_t *x, uint16_t *y, uint16_t *strength,
                                      uint8_t *point_num, uint8_t max_point_num)
{
    (void)tp;
    (void)strength;
    uint8_t n = *point_num;
    if (n > max_point_num) {
        n = max_point_num;
        *point_num = n;
    }

    // If controller reports a different raw coordinate range, scale to display.
    const uint16_t raw_x = s_gt911_x_raw_max ? s_gt911_x_raw_max : LCD_H_RES;
    const uint16_t raw_y = s_gt911_y_raw_max ? s_gt911_y_raw_max : LCD_V_RES;
    if (raw_x == 0 || raw_y == 0) {
        return;
    }

    for (uint8_t i = 0; i < n; i++) {
        // Clamp first
        if (x[i] >= raw_x) x[i] = raw_x - 1;
        if (y[i] >= raw_y) y[i] = raw_y - 1;

        // Scale
        x[i] = (uint32_t)x[i] * (LCD_H_RES - 1) / (raw_x - 1);
        y[i] = (uint32_t)y[i] * (LCD_V_RES - 1) / (raw_y - 1);
    }
}

static esp_err_t i2c_probe(uint8_t addr)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(TOUCH_I2C_NUM, cmd, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(cmd);
    return ret;
}

esp_err_t touch_init(esp_lcd_touch_handle_t *touch_handle)
{
    esp_err_t ret = ESP_OK;
    
    ESP_LOGI(TAG, "Initialize I2C bus for touch");
    
    // I2C configuration
    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = TOUCH_I2C_SDA,
        .scl_io_num = TOUCH_I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = TOUCH_I2C_CLK_HZ,
    };
    
    ESP_GOTO_ON_ERROR(i2c_param_config(TOUCH_I2C_NUM, &i2c_conf), err, TAG, "I2C config failed");
    ret = i2c_driver_install(TOUCH_I2C_NUM, I2C_MODE_MASTER, 0, 0, 0);
    if (ret == ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "I2C driver already installed, continue");
        ret = ESP_OK;
    }
    ESP_GOTO_ON_ERROR(ret, err, TAG, "I2C driver install failed");
    
    ESP_LOGI(TAG, "Initialize GT911 touch panel");
    
    // Panel IO configuration for I2C
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_i2c_config_t io_config = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();

    // Try reading known GT911 registers; fall back to alternate address on comm failure.
    uint8_t gt911_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS;
    uint8_t switches = 0;
    ret = gt911_read_reg(gt911_addr, GT911_REG_SWITCHES, &switches, 1);
    if (ret != ESP_OK) {
        gt911_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP;
        ret = gt911_read_reg(gt911_addr, GT911_REG_SWITCHES, &switches, 1);
    }
    if (ret != ESP_OK) {
        // As a last resort, keep the old ACK-probe message to help wiring diagnosis.
        if (i2c_probe(ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS) != ESP_OK && i2c_probe(ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP) != ESP_OK) {
            ESP_LOGE(TAG, "GT911 not found on I2C (tried 0x%02X and 0x%02X). Check SDA/SCL pins, pull-ups, power, or INT/RST wiring.",
                     ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP);
        } else {
            ESP_LOGE(TAG, "GT911 ACKs on I2C but register read failed; check pull-ups/clock speed/noise.");
        }
        return ESP_ERR_NOT_FOUND;
    }
    s_gt911_switches = switches;
    io_config.dev_addr = gt911_addr;
    ESP_LOGI(TAG, "GT911 detected at I2C address 0x%02X (switches=0x%02X)", gt911_addr, switches);

    // Read raw max X/Y if available
    uint8_t max_xy[4] = {0};
    if (gt911_read_reg(gt911_addr, GT911_REG_MAX_VALUES, max_xy, sizeof(max_xy)) == ESP_OK) {
        s_gt911_x_raw_max = (uint16_t)(max_xy[1] << 8) | max_xy[0];
        s_gt911_y_raw_max = (uint16_t)(max_xy[3] << 8) | max_xy[2];
        ESP_LOGI(TAG, "GT911 raw max: x=%u y=%u", (unsigned)s_gt911_x_raw_max, (unsigned)s_gt911_y_raw_max);
    } else {
        s_gt911_x_raw_max = 0;
        s_gt911_y_raw_max = 0;
        ESP_LOGW(TAG, "GT911 raw max read failed; using display resolution");
    }

    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_io_i2c((esp_lcd_i2c_bus_handle_t)TOUCH_I2C_NUM, &io_config, &io_handle), 
                      err, TAG, "Failed to create I2C panel IO");
    
    // GT911 specific configuration
    // Must outlive esp_lcd_touch_new_i2c_gt911(), since the driver reads driver_data.
    s_tp_gt911_config = (esp_lcd_touch_io_gt911_config_t){
        .dev_addr = gt911_addr,
    };
    
    // Touch configuration
    esp_lcd_touch_config_t tp_cfg = {
        // IMPORTANT: esp_lcd_touch applies mirror/swap after process_coordinates().
        // Since gt911_process_coordinates() scales into display coordinates, x_max/y_max
        // must match the scaled range, not the raw controller range.
        .x_max = (LCD_H_RES > 0 ? (LCD_H_RES - 1) : 0),
        .y_max = (LCD_V_RES > 0 ? (LCD_V_RES - 1) : 0),
        .rst_gpio_num = TOUCH_RST_GPIO,
        .int_gpio_num = TOUCH_INT_GPIO,
        .levels = {
            .reset = 0,
            // Uses switches bit0 to decide rising/falling edge.
            // If falling edge -> interrupt is active LOW.
            .interrupt = (s_gt911_switches & 0x01) ? 0 : 1,
        },
        .flags = {
            .swap_xy = (TOUCH_SWAP_XY != 0),
            .mirror_x = (TOUCH_MIRROR_X != 0),
            .mirror_y = (TOUCH_MIRROR_Y != 0),
        },
        .process_coordinates = gt911_process_coordinates,
        .driver_data = &s_tp_gt911_config,
    };
    
    ESP_GOTO_ON_ERROR(esp_lcd_touch_new_i2c_gt911(io_handle, &tp_cfg, &s_touch_handle), 
                      err, TAG, "Failed to create GT911 touch");
    
    if (touch_handle) {
        *touch_handle = s_touch_handle;
    }
    
    ESP_LOGI(TAG, "Touch initialized successfully");
    return ESP_OK;

err:
    return ret;
}

esp_lcd_touch_handle_t touch_get_handle(void)
{
    return s_touch_handle;
}
