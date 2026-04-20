#pragma once

// ================================================================
// HAXX Mesh Sniffer v1.0 — Hardware & Tuning Configuration
// Target: Heltec WiFi LoRa 32 V4 Touchscreen (ESP32-S3)
// ================================================================

// ────────────────────────────────────────────────────────────────
// Primary SPI Bus (FSPI / SPI2) — SX1262 Radio
// ────────────────────────────────────────────────────────────────
#define RADIO_CS_PIN    8
#define RADIO_SCK_PIN   9
#define RADIO_MOSI_PIN  10
#define RADIO_MISO_PIN  11
#define RADIO_IRQ_PIN   14
#define RADIO_RST_PIN   12
#define RADIO_BUSY_PIN  13

// ────────────────────────────────────────────────────────────────
// Secondary SPI Bus (HSPI / SPI3) — Display ST7789
// SD card will use this bus too once wired (SD CS TBD)
// Confirmed from Meshtastic firmware variant source.
// ────────────────────────────────────────────────────────────────
#define SD_CS_PIN       3       // TBD — SD not wired yet
#define SD_SCK_PIN      17      // shared with display
#define SD_MOSI_PIN     33      // shared with display
#define SD_MISO_PIN     6       // dedicated SD MISO (display is write-only, no MISO needed there)
#define SD_SPI_FREQ     4000000UL

// ────────────────────────────────────────────────────────────────
// Display — ST7789 320×240 on HSPI
// Confirmed from Meshtastic firmware variant source.
// These must match the -DTFT_* defines in platformio.ini.
// ────────────────────────────────────────────────────────────────
#define TFT_CS_PIN      15
#define TFT_DC_PIN      16
#define TFT_RST_PIN     18
#define TFT_BL_PIN      21
// VEXT: drive LOW to enable power to the display/touch circuit
#define VEXT_PIN        36
// Heltec V3 board variant pre-defines DISPLAY_WIDTH=128 / DISPLAY_HEIGHT=64
// for its OLED. Override those with our TFT dimensions.
#undef  DISPLAY_WIDTH
#undef  DISPLAY_HEIGHT
#define DISPLAY_WIDTH   320     // logical landscape width (after rotation)
#define DISPLAY_HEIGHT  240     // logical landscape height

// Touch controller — CHSC6X/CST816S (I2C)
// Confirmed from Meshtastic firmware variant source.
#define TOUCH_SDA_PIN   47
#define TOUCH_SCL_PIN   48
#define TOUCH_INT_PIN   -1      // INT not connected on this board
#define TOUCH_RST_PIN   44
#define TOUCH_I2C_ADDR  0x2E    // confirmed from Meshtastic variant

// ────────────────────────────────────────────────────────────────
// GPS — Quectel L76K on UART1
// ────────────────────────────────────────────────────────────────
#define GPS_UART_NUM    1
#define GPS_RX_PIN      39      // ESP32 RX ← L76K TX  (confirmed from Meshtastic flash log)
#define GPS_TX_PIN      38      // ESP32 TX → L76K RX  (confirmed from Meshtastic flash log)
#define GPS_BAUD        9600
#define GPS_EN_PIN      34      // Drive LOW to power L76K (active LOW)

// ────────────────────────────────────────────────────────────────
// I2C Touch Bus — separate from the old OLED bus
// Confirmed from Meshtastic firmware variant source.
// ────────────────────────────────────────────────────────────────
#define I2C_SDA_PIN     47
#define I2C_SCL_PIN     48

// ────────────────────────────────────────────────────────────────
// Battery ADC — Heltec WiFi LoRa 32 V4
// GPIO37 (ADC_CTRL) must be HIGH to enable the 100k/390k voltage divider.
// Set HIGH before reading, LOW after to save power.
// Multiplier: (100+390)/100 = 4.9×
// ────────────────────────────────────────────────────────────────
#define BATTERY_ADC_PIN     1
#define BATTERY_ADC_EN_PIN  37
#define BATTERY_FULL_MV     4200
#define BATTERY_EMPTY_MV    3300

// ────────────────────────────────────────────────────────────────
// Meshtastic Channel 0 (LongFast) — public default AES-128 key
// PSK "AQ==" (0x01) expands to this well-known key per Meshtastic spec.
// Used to decrypt Channel 0 packets so we can read portnum and payload.
// ────────────────────────────────────────────────────────────────
#define DEFAULT_CHANNEL_KEY { \
    0xd4,0xf1,0xbb,0x3a,0x20,0x29,0x07,0x59, \
    0xf0,0xbc,0xff,0xab,0xcf,0x4e,0x69,0x01 }

// ────────────────────────────────────────────────────────────────
// LoRa / Meshtastic Parameters
// ────────────────────────────────────────────────────────────────
#define SLOT_0_FREQ         906.875f    // MHz
#define SLOT_9_FREQ         902.875f    // MHz
#define DEFAULT_SF          11
#define DEFAULT_BW          250.0f      // kHz
#define DEFAULT_CR          5
#define DEFAULT_SYNC_WORD   0x2B        // Meshtastic sync word
#define DEFAULT_PREAMBLE    16          // symbols

#define DEFAULT_DWELL       30000       // ms per slot in scan mode
#define DWELL_MIN           5000
#define DWELL_MAX           120000
#define DWELL_STEP          5000

// ────────────────────────────────────────────────────────────────
// Signal colour thresholds (dBm)
// ────────────────────────────────────────────────────────────────
#define RSSI_GOOD           -90
#define RSSI_MARGINAL       -110
// below RSSI_MARGINAL → weak / red

// ────────────────────────────────────────────────────────────────
// Buffer sizes
// ────────────────────────────────────────────────────────────────
#define PACKET_BUFFER_SIZE  500
#define NODE_RECORD_MAX     100
#define ROLLING_WINDOW_MS   60000       // 60-second rolling window
#define ROLLING_SLOTS       120         // timestamps stored (2× window in seconds)
#define SD_RETRY_BUFFER     10
#define PACKET_QUEUE_SIZE   20

// ────────────────────────────────────────────────────────────────
// FreeRTOS task pinning
// ────────────────────────────────────────────────────────────────
#define GPS_TASK_CORE       0
#define GPS_TASK_PRIORITY   2
#define GPS_TASK_STACK      4096

#define RADIO_TASK_CORE     1
#define RADIO_TASK_PRIORITY 3
#define RADIO_TASK_STACK    8192

// ────────────────────────────────────────────────────────────────
// Display / UI
// ────────────────────────────────────────────────────────────────
#define STATUS_BAR_H        32          // px, top of every panel (2 lines × 14px + padding)
#define PANEL_COUNT         4           // Session / Packets / Nodes / Scan
#define PANEL_DOT_H         10          // px, bottom indicator row
#define CONTENT_Y           (STATUS_BAR_H + 1)
#define CONTENT_H           (DISPLAY_HEIGHT - STATUS_BAR_H - PANEL_DOT_H - 1)

#define DISPLAY_REFRESH_MS  1000        // max period between full redraws
#define TOUCH_POLL_MS       50          // touch I2C poll interval
#define SWIPE_THRESHOLD     40          // px horizontal to register swipe
#define SCROLL_THRESHOLD    30          // px vertical scroll (panel 2)
#define MOVING_SPEED_MPH    2.0f        // below this → don't show heading

// Node list rows (panel 2)
#define NODE_ROW_H          17          // px per node row
#define NODE_ROWS_VISIBLE   ((CONTENT_H - 14) / NODE_ROW_H)  // minus header row

// ────────────────────────────────────────────────────────────────
// USER / PRG button (BOOT button, active LOW)
// ────────────────────────────────────────────────────────────────
#define USER_BTN_PIN        0

// ────────────────────────────────────────────────────────────────
// Backlight brightness levels (8-bit PWM duty: 0 = off, 255 = full)
// Cycles on each USER button press: off → dim → med → bright → full
// ────────────────────────────────────────────────────────────────
#define BL_PWM_FREQ         5000    // Hz
#define BL_PWM_BITS         8       // resolution
#define BL_LEDC_CHANNEL     0       // LEDC channel (0-15, must be unused)
#define BL_LEVEL_COUNT      5
#define BL_LEVELS           { 0, 64, 128, 192, 255 }
#define BL_DEFAULT_IDX      4       // start at full brightness

// ────────────────────────────────────────────────────────────────
// Serial
// ────────────────────────────────────────────────────────────────
#define SERIAL_BAUD         115200
