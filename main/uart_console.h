/**
 * @file uart_console.h
 * @brief UART console for timing adjustment
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start UART console task
 * 
 * Commands:
 *   timing      - Show current timing values
 *   hbp <N>     - Set HSYNC_BACK_PORCH (shift left)
 *   hfp <N>     - Set HSYNC_FRONT_PORCH
 *   hpw <N>     - Set HSYNC_PULSE_WIDTH
 *   vbp <N>     - Set VSYNC_BACK_PORCH (shift up)
 *   vfp <N>     - Set VSYNC_FRONT_PORCH
 *   vpw <N>     - Set VSYNC_PULSE_WIDTH
 *
 * All timing set commands auto-save to NVS and reboot immediately.
 *   reset       - Reset to defaults and reboot
 *   help        - Show commands
 */
esp_err_t uart_console_init(void);

#ifdef __cplusplus
}
#endif
