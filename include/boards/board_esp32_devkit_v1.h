#pragma once

// Hardware profile: ESP32 DevKit V1 (30-pin, CP2102 USB-UART)
// PlatformIO env: [env:esp32_devkit_v1]

#define BOARD_MODEL_NAME "ESP32-DevKit-V1"
#define BOARD_ENV_NAME   "esp32_devkit_v1"

// Azimuth (AZ) axis
#define PIN_STEP_AZ 25
#define PIN_DIR_AZ  33

// Altitude (ALT) axis
#define PIN_STEP_ALT 26
#define PIN_DIR_ALT  27

// Common TMC2209 Enable (active LOW: LOW = enabled, HIGH = disabled)
#define PIN_EN_COMMON 32

// Onboard status LED
#define PIN_STATUS_LED 2
#define STATUS_LED_ACTIVE_LOW false
