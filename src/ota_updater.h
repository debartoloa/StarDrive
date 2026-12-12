#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "motion/MotionController.h"
#include "transport/CommandTransport.h"

class OtaUpdater {
public:
    static constexpr const char* GITHUB_RAW_BASE =
        "https://raw.githubusercontent.com/debartoloa/StarDrive/main/firmware_builds/";

    static String defaultMetadataUrl();
    static String defaultFirmwareUrl();

    // Checks GitHub ota_version.json for the active board profile.
    // Returns false and populates errOut if Wi-Fi is disconnected or the check fails.
    static bool checkForUpdate(JsonDocument& resultDoc, String& errOut);

    // Stops motors, disables TMC2209 drivers (EN=HIGH), streams firmware.bin,
    // verifies SHA-256 (when provided), emits NDJSON ota_progress events, and
    // restarts ESP32 only after Update.end(true) succeeds.
    static bool performUpdate(const String& url,
                              const String& expectedSha256,
                              MotionController& motion,
                              CommandTransport& transport,
                              int32_t cmdId,
                              String& errOut);
};
