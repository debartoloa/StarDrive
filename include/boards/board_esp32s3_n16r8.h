#pragma once

// Hardware profile: ESP32-S3-DevKitC-1 N16R8 (Dual USB-C: UART + USB OTG)
// PlatformIO env: [env:esp32s3_n16r8]
//
// Safe GPIOs chosen on the left header, avoiding:
// - GPIO0, GPIO3, GPIO45, GPIO46 (strapping / JTAG)
// - GPIO19, GPIO20 (native USB D-/D+)
// - GPIO35, GPIO36, GPIO37 (Octal PSRAM on N16R8)
// - GPIO43, GPIO44 (UART0 TX/RX)

#define BOARD_MODEL_NAME "ESP32-S3-N16R8"
#define BOARD_ENV_NAME   "esp32s3_n16r8"

// Azimuth (AZ) axis
#define PIN_STEP_AZ 4
#define PIN_DIR_AZ  5

// Altitude (ALT) axis
#define PIN_STEP_ALT 6
#define PIN_DIR_ALT  7

// Common TMC2209 Enable (active LOW: LOW = enabled, HIGH = disabled)
#define PIN_EN_COMMON 15

// Onboard RGB LED pin (WS2812 on GPIO38 in N16R8 DevKitC-1)
#define PIN_STATUS_LED 38
#define STATUS_LED_ACTIVE_LOW false
