# ESP32-4848S040 Fronius Monitor

[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.5-orange?logo=espressif)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/)
[![ESP32-S3](https://img.shields.io/badge/ESP32--S3-N16R8-blue?logo=espressif)](https://www.espressif.com/)
[![LVGL](https://img.shields.io/badge/LVGL-9.x-green?logo=lvgl)](https://lvgl.io/)
[![License](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A complete **ready-to-use** ESP-IDF project for the **ESP32-S3 4.0" 480×480 RGB LCD** development board (ESP32-4848S040). Built with **ESP-IDF framework** and LVGL 9 to present live data from a Fronius Symo Gen24 inverter, plus WiFi provisioning and OTA updates.

<p align="center">
  <img src="docs/ui-preview.png" alt="Fronius UI Preview" height="400">
  <img src="docs/preview.jpg" alt="Demo Preview" height="400">
  <img src="docs/preview2.jpg" alt="Demo Preview" height="400">
</p>

## Features

- **ESP-IDF** — Native framework without Arduino abstraction for optimal performance
- **ST7701S RGB Display** — 480×480 16-bit color, 60Hz refresh
- **GT911 Capacitive Touch** — Touch I2C controller  
- **LVGL 9** — Modern embedded GUI library
- **Fronius Solar API** — Live PV, grid, battery SOC, and daily energy data
- **WiFi Provisioning** — Scan and store WiFi credentials and inverter IP (NVS)
- **Web OTA Updates** — Upload firmware via browser on the local network
- **Runtime Timing Adjustment** — UART console for display tuning without recompilation
- **Persistent Settings** — NVS storage for timing parameters and user settings
- **Clean Architecture** — Modular source files, easy to extend

## Hardware

| Component | Specification |
|-----------|--------------|
| MCU | ESP32-S3-WROOM-1U-N16R8 |
| Flash | 16MB QIO @ 80MHz |
| PSRAM | 8MB Octal @ 80MHz |
| Display | 4.0" IPS LCD, 480×480, RGB565 |
| Display Driver | ST7701S (3-wire SPI init + RGB interface) |
| Touch Controller | GT911 (I2C @ 400kHz) |
| Backlight | PWM controlled (GPIO38) |

### Pin Mapping

<details>
<summary>Click to expand pinout</summary>

**RGB Data Bus:**
| Signal | GPIO |
|--------|------|
| R0-R4 | 11, 12, 13, 14, 0 |
| G0-G5 | 8, 20, 3, 46, 9, 10 |
| B0-B4 | 4, 5, 6, 7, 15 |

**Control Signals:**
| Signal | GPIO |
|--------|------|
| DE | 18 |
| VSYNC | 17 |
| HSYNC | 16 |
| PCLK | 21 |

**3-Wire SPI (ST7701S Init):**
| Signal | GPIO |
|--------|------|
| CS | 39 |
| SCK | 48 |
| SDA | 47 |

**Touch (I2C):**
| Signal | GPIO |
|--------|------|
| SDA | 19 |
| SCL | 45 |

**Backlight:**
| Signal | GPIO |
|--------|------|
| PWM | 38 |

</details>

## Quick Start

### Prerequisites

- [ESP-IDF v5.5+](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/index.html) (installed and environment exported)

### Build & Flash

```bash
# Clone the repository
git clone https://github.com/abcbbck-png/ESP32-4848S040-First-Start.git
cd ESP32-4848S040-First-Start

# Build the project
idf.py set-target esp32s3
idf.py build

# Upload to device
idf.py -p /dev/ttyUSB0 flash

# Monitor serial output
idf.py -p /dev/ttyUSB0 monitor
```

### First-Time Setup

1. Open the **Settings** tab on the display.
2. Tap **Scan** to list WiFi networks, select your SSID, and enter the password.
3. Enter the inverter IP address (e.g., `192.168.1.50`) and press **Save**.
4. The live dashboard will begin updating once WiFi connects.

> **Security note:** WiFi credentials and inverter settings are stored in NVS. Enable NVS encryption in ESP-IDF for production deployments to protect sensitive data.

### OTA Updates

When connected to WiFi, open a browser to `http://<device-ip>/` to upload a new firmware `.bin` file.

> OTA uploads require the token configured in `main/ota_server.c` (`OTA_UPLOAD_TOKEN`). Update this value for production deployments or integrate your own authentication mechanism.

## Project Structure

```
├── main/
│   ├── main.c              # Application entry, LVGL task
│   ├── display.c/h         # ST7701S RGB panel driver
│   ├── touch.c/h           # GT911 touch driver
│   ├── backlight.c/h       # PWM backlight control
│   ├── ui.c/h              # LVGL dashboards + settings UI
│   ├── timing_config.c/h   # NVS-backed timing parameters
│   ├── uart_console.c/h    # Runtime timing adjustment
│   ├── app_settings.c/h    # Saved WiFi + inverter settings
│   ├── wifi_manager.c/h    # WiFi connection + scan handling
│   ├── fronius_api.c/h     # Fronius Solar API client
│   ├── ota_server.c/h      # Web OTA server
│   └── board_config.h      # Hardware pin definitions
├── managed_components/     # ESP Component Registry deps
│   ├── espressif__esp_lcd_st7701/
│   ├── espressif__esp_lcd_touch_gt911/
│   └── lvgl__lvgl/
├── CMakeLists.txt          # Project CMake
├── sdkconfig.defaults      # ESP-IDF defaults
├── partitions.csv          # Flash partition table
└── lv_conf.h               # LVGL configuration
```

## UART Console Commands

Connect at **115200 baud** to adjust display timing on-the-fly:

| Command | Description |
|---------|-------------|
| `help` | Show available commands |
| `timing` | Display current timing values |
| `hbp <value>` | Set HSYNC back porch (shift LEFT +) → save & reboot |
| `hfp <value>` | Set HSYNC front porch → save & reboot |
| `hpw <value>` | Set HSYNC pulse width → save & reboot |
| `vbp <value>` | Set VSYNC back porch (shift UP +) → save & reboot |
| `vfp <value>` | Set VSYNC front porch → save & reboot |
| `vpw <value>` | Set VSYNC pulse width → save & reboot |
| `reset` | Reset to defaults & reboot |

> **Tip:** If you see horizontal shifting or tearing, try adjusting porch values. The default configuration (all zeros) works for most panels.

## Configuration

### Display Timing

Edit [board_config.h](main/board_config.h) for compile-time defaults:

```c
#define LCD_HSYNC_BACK_PORCH    0
#define LCD_HSYNC_FRONT_PORCH   0
#define LCD_VSYNC_BACK_PORCH    0
#define LCD_VSYNC_FRONT_PORCH   0
```

### LVGL Settings

Key settings in [lv_conf.h](lv_conf.h):

```c
#define LV_COLOR_DEPTH          16
#define LV_USE_DRAW_SW          1
#define LV_DRAW_BUF_STRIDE_ALIGN 4
```

### Build Configuration

Adjust in [sdkconfig.defaults](sdkconfig.defaults) or via `idf.py menuconfig`.

## Using as a Base Project

Recommended workflow for building your own application:

1. **Replace the UI** — Modify `main/ui.c` with your own screens and logic
2. **Add custom modules** — Create new `.c/.h` files in `main/` and register them in `main/CMakeLists.txt`
3. **Add ESP-IDF components** — Declare new dependencies in `main/idf_component.yml`
4. **SDK-level settings** — Configure only via `sdkconfig.defaults` (avoid editing `sdkconfig` directly)

> The project structure is intentionally modular — display, touch, and backlight drivers are decoupled from application logic.


## Resources

- [ESP-IDF LCD RGB Panel Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/lcd/index.html)
- [LVGL Documentation](https://docs.lvgl.io/9.0/)


## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details.

---

<p align="center">
  Made with ❤️ for the ESP32 community
</p>
