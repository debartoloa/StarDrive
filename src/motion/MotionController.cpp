#include "MotionController.h"
#include "boards/board_registry.h"
#include <ArduinoJson.h>
#include <math.h>

MotionController::MotionController(ConfigStore& config, StateMachine& fsm)
    : config_(config), fsm_(fsm) {}

bool MotionController::begin() {
    // Safety first: keep TMC2209 drivers disabled (EN = HIGH) before initializing steppers.
    pinMode(PIN_EN_COMMON, OUTPUT);
    digitalWrite(PIN_EN_COMMON, HIGH);
    driversEnabled_ = false;

    engine_.init();

    stepperAz_ = engine_.stepperConnectToPin(PIN_STEP_AZ);
    stepperAlt_ = engine_.stepperConnectToPin(PIN_STEP_ALT);

    if (!stepperAz_ || !stepperAlt_) {
        fsm_.setError("Failed to attach FastAccelStepper to STEP pins");
        return false;
    }

    stepperAz_->setDirectionPin(PIN_DIR_AZ);
    stepperAlt_->setDirectionPin(PIN_DIR_ALT);

    // EN pin is controlled manually via PIN_EN_COMMON, not by FastAccelStepper.
    stepperAz_->setAutoEnable(false);
    stepperAlt_->setAutoEnable(false);

    return true;
}

bool MotionController::setDriversEnabled(bool enabled) {
    if (!enabled) {
        if (stepperAz_) stepperAz_->forceStop();
        if (stepperAlt_) stepperAlt_->forceStop();
        digitalWrite(PIN_EN_COMMON, HIGH);
        driversEnabled_ = false;
        activeMoveId_ = 0;
        fsm_.transitionTo(SystemState::IDLE);
        return true;
    }

    digitalWrite(PIN_EN_COMMON, LOW);
    driversEnabled_ = true;
    return true;
}

void MotionController::applyAxisParams(FastAccelStepper* stepper,
                                       double speedStepsPerSec,
                                       double accelStepsPerSec2) {
    if (!stepper) return;

    const double clampedSpeed = speedStepsPerSec < 0.001 ? 0.001 : speedStepsPerSec;
    uint32_t milliHz = static_cast<uint32_t>(llround(clampedSpeed * 1000.0));
    if (milliHz < 1) milliHz = 1;

    int32_t accel = static_cast<int32_t>(llround(accelStepsPerSec2));
    if (accel < 1) accel = 1;

    stepper->setSpeedInMilliHz(milliHz);
    stepper->setAcceleration(accel);
}

bool MotionController::moveRel(int32_t cmdId,
                               double dAzDeg,
                               double dAltDeg,
                               bool isNudge,
                               String& errOut) {
    if (!driversEnabled_) {
        errOut = "Drivers disabled; send enable=true first";
        return false;
    }
    if (!stepperAz_ || !stepperAlt_) {
        errOut = "Steppers not initialized";
        return false;
    }
    if (fsm_.state() == SystemState::ERROR) {
        errOut = "System in ERROR state; stop or disable/enable to recover";
        return false;
    }

    // Stop any ongoing tracking or previous motion cleanly before starting new move.
    if (stepperAz_->isRunning()) stepperAz_->forceStop();
    if (stepperAlt_->isRunning()) stepperAlt_->forceStop();

    const MechanicalConfig& cfg = config_.get();
    const double stepsPerDegAz = config_.stepsPerDegAz();
    const double stepsPerDegAlt = config_.stepsPerDegAlt();

    const int32_t stepsAz = static_cast<int32_t>(llround(dAzDeg * stepsPerDegAz)) * azDirSign();
    const int32_t stepsAlt = static_cast<int32_t>(llround(dAltDeg * stepsPerDegAlt)) * altDirSign();

    activeMoveId_ = cmdId;
    targetAzSteps_ = stepperAz_->getCurrentPosition() + stepsAz;
    targetAltSteps_ = stepperAlt_->getCurrentPosition() + stepsAlt;

    if (stepsAz == 0 && stepsAlt == 0) {
        settleStartMs_ = millis();
        fsm_.transitionTo(SystemState::SETTLING);
        return true;
    }

    // Nudge uses a gentle speed cap without aggressive ramp for Plate Solver micro-corrections.
    double maxDegPerSec = static_cast<double>(cfg.max_speed_deg_s);
    double accelDegPerSec2 = static_cast<double>(cfg.accel_deg_s2);
    if (isNudge) {
        const double nudgeCap = maxDegPerSec * 0.25;
        maxDegPerSec = nudgeCap < 0.5 ? nudgeCap : 0.5;
        if (maxDegPerSec < 0.05) maxDegPerSec = 0.05;
        accelDegPerSec2 = maxDegPerSec * 4.0;
    }

    const double absDegAz = fabs(dAzDeg);
    const double absDegAlt = fabs(dAltDeg);
    const double maxAxisDeg = absDegAz > absDegAlt ? absDegAz : absDegAlt;

    double speedAzDegS = maxDegPerSec;
    double speedAltDegS = maxDegPerSec;
    double accelAzDegS2 = accelDegPerSec2;
    double accelAltDegS2 = accelDegPerSec2;

    if (maxAxisDeg > 0.0) {
        const double ratioAz = absDegAz / maxAxisDeg;
        const double ratioAlt = absDegAlt / maxAxisDeg;
        speedAzDegS = maxDegPerSec * ratioAz;
        speedAltDegS = maxDegPerSec * ratioAlt;
        accelAzDegS2 = accelDegPerSec2 * ratioAz;
        accelAltDegS2 = accelDegPerSec2 * ratioAlt;
    }

    if (stepsAz != 0) {
        applyAxisParams(stepperAz_, speedAzDegS * stepsPerDegAz, accelAzDegS2 * stepsPerDegAz);
    }
    if (stepsAlt != 0) {
        applyAxisParams(stepperAlt_, speedAltDegS * stepsPerDegAlt, accelAltDegS2 * stepsPerDegAlt);
    }

    if (stepsAz != 0) {
        const int8_t res = stepperAz_->moveTo(targetAzSteps_);
        if (res != MOVE_OK) {
            errOut = "Failed to start AZ move";
            return false;
        }
    }
    if (stepsAlt != 0) {
        const int8_t res = stepperAlt_->moveTo(targetAltSteps_);
        if (res != MOVE_OK) {
            stepperAz_->forceStop();
            errOut = "Failed to start ALT move";
            return false;
        }
    }

    lastProgressMs_ = millis();
    fsm_.transitionTo(SystemState::MOVING);
    return true;
}

bool MotionController::startTracking(double rateAzArcsec,
                                     double rateAltArcsec,
                                     String& errOut) {
    if (!driversEnabled_) {
        errOut = "Drivers disabled; send enable=true first";
        return false;
    }
    if (!stepperAz_ || !stepperAlt_) {
        errOut = "Steppers not initialized";
        return false;
    }
    if (fsm_.state() == SystemState::MOVING || fsm_.state() == SystemState::SETTLING) {
        errOut = "Cannot start tracking while slewing";
        return false;
    }

    const MechanicalConfig& cfg = config_.get();
    const double stepsPerDegAz = config_.stepsPerDegAz();
    const double stepsPerDegAlt = config_.stepsPerDegAlt();

    const double rateAzDegS = rateAzArcsec / 3600.0;
    const double rateAltDegS = rateAltArcsec / 3600.0;

    if (fabs(rateAzDegS) > cfg.max_speed_deg_s || fabs(rateAltDegS) > cfg.max_speed_deg_s) {
        errOut = "Tracking rate exceeds max_speed_deg_s";
        return false;
    }

    const double stepsPerSecAz = fabs(rateAzDegS) * stepsPerDegAz;
    const double stepsPerSecAlt = fabs(rateAltDegS) * stepsPerDegAlt;

    const double signedAz = rateAzDegS * static_cast<double>(azDirSign());
    const double signedAlt = rateAltDegS * static_cast<double>(altDirSign());

    if (stepsPerSecAz < 0.001) {
        stepperAz_->stopMove();
    } else {
        applyAxisParams(stepperAz_, stepsPerSecAz, static_cast<double>(cfg.accel_deg_s2) * stepsPerDegAz);
        if (signedAz >= 0.0) {
            stepperAz_->runForward();
        } else {
            stepperAz_->runBackward();
        }
    }

    if (stepsPerSecAlt < 0.001) {
        stepperAlt_->stopMove();
    } else {
        applyAxisParams(stepperAlt_, stepsPerSecAlt, static_cast<double>(cfg.accel_deg_s2) * stepsPerDegAlt);
        if (signedAlt >= 0.0) {
            stepperAlt_->runForward();
        } else {
            stepperAlt_->runBackward();
        }
    }

    fsm_.transitionTo(SystemState::TRACKING);
    return true;
}

void MotionController::stopTracking() {
    if (stepperAz_) stepperAz_->stopMove();
    if (stepperAlt_) stepperAlt_->stopMove();
    fsm_.transitionTo(SystemState::STOPPING);
}

void MotionController::stop(bool emergency) {
    activeMoveId_ = 0;
    if (emergency) {
        if (stepperAz_) stepperAz_->forceStop();
        if (stepperAlt_) stepperAlt_->forceStop();
        fsm_.transitionTo(SystemState::IDLE);
    } else {
        if (stepperAz_) stepperAz_->stopMove();
        if (stepperAlt_) stepperAlt_->stopMove();
        const bool running = (stepperAz_ && stepperAz_->isRunning()) ||
                             (stepperAlt_ && stepperAlt_->isRunning());
        fsm_.transitionTo(running ? SystemState::STOPPING : SystemState::IDLE);
    }
}

void MotionController::emitProgress(CommandTransport& transport) {
    const int32_t remAzSteps = (targetAzSteps_ - (stepperAz_ ? stepperAz_->getCurrentPosition() : 0)) * azDirSign();
    const int32_t remAltSteps = (targetAltSteps_ - (stepperAlt_ ? stepperAlt_->getCurrentPosition() : 0)) * altDirSign();

    const double remAzDeg = static_cast<double>(remAzSteps) / config_.stepsPerDegAz();
    const double remAltDeg = static_cast<double>(remAltSteps) / config_.stepsPerDegAlt();

    JsonDocument doc;
    doc["evt"] = "progress";
    doc["id"] = activeMoveId_;
    doc["state"] = fsm_.stateStr();
    doc["rem_az"] = serialized(String(remAzDeg, 4));
    doc["rem_alt"] = serialized(String(remAltDeg, 4));
    transport.sendJson(doc);
}

void MotionController::emitArrived(CommandTransport& transport) {
    JsonDocument doc;
    doc["evt"] = "arrived";
    doc["id"] = activeMoveId_;
    doc["state"] = fsm_.stateStr();
    doc["settled_ms"] = config_.get().settle_ms;
    transport.sendJson(doc);
}

void MotionController::update(CommandTransport& transport) {
    const uint32_t now = millis();
    const bool azRunning = stepperAz_ && stepperAz_->isRunning();
    const bool altRunning = stepperAlt_ && stepperAlt_->isRunning();

    switch (fsm_.state()) {
        case SystemState::MOVING:
            if (!azRunning && !altRunning) {
                settleStartMs_ = now;
                fsm_.transitionTo(SystemState::SETTLING);
            } else if ((now - lastProgressMs_) >= PROGRESS_INTERVAL_MS) {
                lastProgressMs_ = now;
                emitProgress(transport);
            }
            break;

        case SystemState::SETTLING:
            if ((now - settleStartMs_) >= config_.get().settle_ms) {
                fsm_.transitionTo(SystemState::IDLE);
                emitArrived(transport);
                activeMoveId_ = 0;
            }
            break;

        case SystemState::STOPPING:
            if (!azRunning && !altRunning) {
                fsm_.transitionTo(SystemState::IDLE);
            }
            break;

        default:
            break;
    }
}
