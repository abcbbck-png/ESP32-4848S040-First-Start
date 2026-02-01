/**
 * @file uart_console.c
 * @brief UART console for timing adjustment
 */

#include "uart_console.h"
#include "timing_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_system.h"
#include <string.h>
#include <stdlib.h>
#include <errno.h>

static const char *TAG = "console";

#define UART_NUM        UART_NUM_0
#define BUF_SIZE        256
#define CMD_MAX_LEN     64

static char s_cmd_buf[CMD_MAX_LEN];
static int s_cmd_pos = 0;

static bool parse_u16_arg(const char *cmd, uint16_t *out)
{
    if (!cmd || !out) {
        return false;
    }
    const char *space = strchr(cmd, ' ');
    if (!space || *(space + 1) == '\0') {
        return false;
    }

    errno = 0;
    char *end = NULL;
    long v = strtol(space + 1, &end, 10);
    if (errno != 0 || end == (space + 1) || (*end != '\0' && *end != '\r' && *end != '\n')) {
        return false;
    }
    if (v < 0) v = 0;
    if (v > 65535) v = 65535;
    *out = (uint16_t)v;
    return true;
}

static void reboot_after_save(void)
{
    printf("Rebooting...\n");
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
}

static void print_help(void)
{
    printf("\n=== Timing Console ===\n");
    printf("Commands:\n");
    printf("  timing      - Show current values\n");
    printf("  hbp <N>     - HSYNC back porch (shift LEFT +) -> save & reboot\n");
    printf("  hfp <N>     - HSYNC front porch -> save & reboot\n");
    printf("  hpw <N>     - HSYNC pulse width -> save & reboot\n");
    printf("  vbp <N>     - VSYNC back porch (shift UP +) -> save & reboot\n");
    printf("  vfp <N>     - VSYNC front porch -> save & reboot\n");
    printf("  vpw <N>     - VSYNC pulse width -> save & reboot\n");
    printf("  reset       - Reset to defaults & reboot\n");
    printf("  help        - This message\n");
    printf("=======================\n\n");
}

static void print_timing(void)
{
    const timing_config_t *cfg = timing_config_get();
    printf("\n--- Current Timing ---\n");
    printf("HSYNC: BP=%3d  FP=%3d  PW=%3d\n", 
           cfg->hsync_back_porch, cfg->hsync_front_porch, cfg->hsync_pulse_width);
    printf("VSYNC: BP=%3d  FP=%3d  PW=%3d\n",
           cfg->vsync_back_porch, cfg->vsync_front_porch, cfg->vsync_pulse_width);
    printf("Custom: %s\n", timing_config_is_custom() ? "YES" : "NO (defaults)");
    printf("----------------------\n\n");
}

static void process_command(const char *cmd)
{
    // Skip empty
    if (strlen(cmd) == 0) return;

    uint16_t value_u16 = 0;

    if (strcmp(cmd, "help") == 0) {
        print_help();
    }
    else if (strcmp(cmd, "timing") == 0) {
        print_timing();
    }
    else if (strncmp(cmd, "hbp", 3) == 0) {
        if (!parse_u16_arg(cmd, &value_u16)) { printf("Usage: hbp <N>\n"); return; }
        timing_config_set_hsync_bp(value_u16);
        timing_config_save();
        reboot_after_save();
    }
    else if (strncmp(cmd, "hfp", 3) == 0) {
        if (!parse_u16_arg(cmd, &value_u16)) { printf("Usage: hfp <N>\n"); return; }
        timing_config_set_hsync_fp(value_u16);
        timing_config_save();
        reboot_after_save();
    }
    else if (strncmp(cmd, "hpw", 3) == 0) {
        if (!parse_u16_arg(cmd, &value_u16)) { printf("Usage: hpw <N>\n"); return; }
        timing_config_set_hsync_pw(value_u16);
        timing_config_save();
        reboot_after_save();
    }
    else if (strncmp(cmd, "vbp", 3) == 0) {
        if (!parse_u16_arg(cmd, &value_u16)) { printf("Usage: vbp <N>\n"); return; }
        timing_config_set_vsync_bp(value_u16);
        timing_config_save();
        reboot_after_save();
    }
    else if (strncmp(cmd, "vfp", 3) == 0) {
        if (!parse_u16_arg(cmd, &value_u16)) { printf("Usage: vfp <N>\n"); return; }
        timing_config_set_vsync_fp(value_u16);
        timing_config_save();
        reboot_after_save();
    }
    else if (strncmp(cmd, "vpw", 3) == 0) {
        if (!parse_u16_arg(cmd, &value_u16)) { printf("Usage: vpw <N>\n"); return; }
        timing_config_set_vsync_pw(value_u16);
        timing_config_save();
        reboot_after_save();
    }
    else if (strcmp(cmd, "reset") == 0) {
        printf("Resetting to defaults...\n");
        timing_config_reset();
        reboot_after_save();
    }
    else {
        printf("Unknown command: %s\n", cmd);
        printf("Type 'help' for commands\n");
    }
}

static void console_task(void *arg)
{
    uint8_t data;
    
    printf("\n");
    print_help();
    printf("> ");
    fflush(stdout);

    while (1) {
        int len = uart_read_bytes(UART_NUM, &data, 1, pdMS_TO_TICKS(100));
        if (len > 0) {
            // Echo
            uart_write_bytes(UART_NUM, (const char*)&data, 1);
            
            if (data == '\r' || data == '\n') {
                printf("\n");
                s_cmd_buf[s_cmd_pos] = '\0';
                process_command(s_cmd_buf);
                s_cmd_pos = 0;
                printf("> ");
                fflush(stdout);
            }
            else if (data == 0x7F || data == 0x08) {  // Backspace
                if (s_cmd_pos > 0) {
                    s_cmd_pos--;
                    printf("\b \b");
                    fflush(stdout);
                }
            }
            else if (s_cmd_pos < CMD_MAX_LEN - 1) {
                s_cmd_buf[s_cmd_pos++] = data;
            }
        }
    }
}

esp_err_t uart_console_init(void)
{
    // UART0 is already initialized for logging, just configure for reading
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    
    ESP_ERROR_CHECK(uart_param_config(UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM, BUF_SIZE, 0, 0, NULL, 0));
    
    xTaskCreate(console_task, "console", 4096, NULL, 5, NULL);
    
    ESP_LOGI(TAG, "UART console started");
    return ESP_OK;
}
