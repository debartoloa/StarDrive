#pragma once

// Hardware profile: Nologo ESP32-C3 Super Mini (native USB CDC)
// PlatformIO env: [env:esp32c3_supermini]

#define BOARD_MODEL_NAME "ESP32-C3-SuperMini"
#define BOARD_ENV_NAME   "esp32c3_supermini"

// Azimuth (AZ) axis
#define PIN_STEP_AZ 4
#define PIN_DIR_AZ  5

// Altitude (ALT) axis
#define PIN_STEP_ALT 6
#define PIN_DIR_ALT  7

// Common TMC2209 Enable (active LOW: LOW = enabled, HIGH = disabled)
#define PIN_EN_COMMON 10

// Onboard status LED (GPIO8 on Super Mini is active LOW)
#define PIN_STATUS_LED 8
#define STATUS_LED_ACTIVE_LOW true
