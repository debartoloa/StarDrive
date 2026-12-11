#include <Arduino.h>
#include "boards/board_registry.h"
#include "version.h"
#include "fsm/StateMachine.h"
#include "config/ConfigStore.h"
#include "transport/UsbSerialTransport.h"
#include "motion/MotionController.h"
#include "protocol/CommandProcessor.h"
#include "ota/OtaManager.h"

extern const char __attribute__((used)) FW_VERSION_SIGNATURE[] = "FW_VER=" FW_VERSION_STR;

namespace {
StateMachine gFsm;
ConfigStore gConfig;
UsbSerialTransport gTransport;
MotionController gMotion(gConfig, gFsm);
CommandProcessor gProcessor(gConfig, gFsm, gMotion);

uint32_t gLastLedToggleMs = 0;
bool gLedOn = false;

void writeStatusLed(bool on) {
#if STATUS_LED_ACTIVE_LOW
    digitalWrite(PIN_STATUS_LED, on ? LOW : HIGH);
#else
    digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
#endif
}

void updateStatusLed() {
    uint32_t intervalMs = 1000;
    switch (gFsm.state()) {
        case SystemState::IDLE:     intervalMs = 1000; break;
        case SystemState::MOVING:   intervalMs = 100;  break;
        case SystemState::SETTLING: intervalMs = 200;  break;
        case SystemState::TRACKING: intervalMs = 500;  break;
        case SystemState::STOPPING: intervalMs = 150;  break;
        case SystemState::ERROR:    intervalMs = 60;   break;
        default:                    intervalMs = 1000; break;
    }

    const uint32_t now = millis();
    if ((now - gLastLedToggleMs) >= intervalMs) {
        gLastLedToggleMs = now;
        gLedOn = !gLedOn;
        writeStatusLed(gLedOn);
    }
}
} // namespace

void setup() {
    // Safety first: keep TMC2209 drivers disabled immediately at power-on.
    pinMode(PIN_EN_COMMON, OUTPUT);
    digitalWrite(PIN_EN_COMMON, HIGH);

    pinMode(PIN_STATUS_LED, OUTPUT);
    writeStatusLed(false);

    // Retain binary firmware signature in linked image.
    volatile const char* volatile sig = getFwVersionSignature();
    (void)sig;

    gConfig.load();
    gTransport.begin();

    if (gMotion.begin()) {
        gFsm.transitionTo(SystemState::IDLE);
    }
    OtaManager::begin(gMotion);

    gProcessor.sendHello(gTransport);
}

void loop() {
    String line;
    while (gTransport.pollLine(line)) {
        gProcessor.processLine(line, gTransport);
    }

    gMotion.update(gTransport);
    OtaManager::handle();
    updateStatusLed();
}
