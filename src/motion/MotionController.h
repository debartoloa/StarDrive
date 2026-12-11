#pragma once

#include <Arduino.h>
#include <FastAccelStepper.h>
#include "config/ConfigStore.h"
#include "fsm/StateMachine.h"
#include "transport/CommandTransport.h"

class MotionController {
public:
    static constexpr uint32_t PROGRESS_INTERVAL_MS = 250; // 4 Hz

    MotionController(ConfigStore& config, StateMachine& fsm);

    bool begin();

    bool setDriversEnabled(bool enabled);
    bool driversEnabled() const { return driversEnabled_; }

    bool moveRel(int32_t cmdId, double dAzDeg, double dAltDeg, bool isNudge, String& errOut);
    bool startTracking(double rateAzArcsec, double rateAltArcsec, String& errOut);
    void stopTracking();
    void stop(bool emergency);

    void update(CommandTransport& transport);

private:
    int32_t azDirSign() const { return config_.get().inv_az ? -1 : 1; }
    int32_t altDirSign() const { return config_.get().inv_alt ? -1 : 1; }

    void applyAxisParams(FastAccelStepper* stepper, double speedStepsPerSec, double accelStepsPerSec2);
    void emitProgress(CommandTransport& transport);
    void emitArrived(CommandTransport& transport);

    ConfigStore& config_;
    StateMachine& fsm_;

    FastAccelStepperEngine engine_;
    FastAccelStepper* stepperAz_ = nullptr;
    FastAccelStepper* stepperAlt_ = nullptr;

    bool driversEnabled_ = false;
    int32_t activeMoveId_ = 0;
    int32_t targetAzSteps_ = 0;
    int32_t targetAltSteps_ = 0;

    uint32_t lastProgressMs_ = 0;
    uint32_t settleStartMs_ = 0;
};
