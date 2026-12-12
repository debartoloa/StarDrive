#pragma once

#if defined(BOARD_PROFILE_ESP32_DEVKIT_V1)
    #include "board_esp32_devkit_v1.h"
#elif defined(BOARD_PROFILE_C3_SUPERMINI)
    #include "board_esp32c3_supermini.h"
#elif defined(BOARD_PROFILE_ESP32S3_N16R8)
    #include "board_esp32s3_n16r8.h"
#else
    #error "No board profile defined! Pass -DBOARD_PROFILE_ESP32_DEVKIT_V1, -DBOARD_PROFILE_C3_SUPERMINI, or -DBOARD_PROFILE_ESP32S3_N16R8 in platformio.ini."
#endif

// Compile-time validation of required board profile definitions
#ifndef BOARD_MODEL_NAME
    #error "Board profile must define BOARD_MODEL_NAME"
#endif
#ifndef BOARD_ENV_NAME
    #error "Board profile must define BOARD_ENV_NAME"
#endif
#if !defined(PIN_STEP_AZ) || !defined(PIN_DIR_AZ)
    #error "Board profile must define PIN_STEP_AZ and PIN_DIR_AZ"
#endif
#if !defined(PIN_STEP_ALT) || !defined(PIN_DIR_ALT)
    #error "Board profile must define PIN_STEP_ALT and PIN_DIR_ALT"
#endif
#ifndef PIN_EN_COMMON
    #error "Board profile must define PIN_EN_COMMON"
#endif
#ifndef PIN_STATUS_LED
    #error "Board profile must define PIN_STATUS_LED"
#endif
#ifndef STATUS_LED_ACTIVE_LOW
    #define STATUS_LED_ACTIVE_LOW false
#endif
