#pragma once

#include <Arduino.h>

enum class SystemState {
    BOOT,
    IDLE,
    MOVING,
    SETTLING,
    TRACKING,
    STOPPING,
    ERROR
};

const char* stateToString(SystemState state);

class StateMachine {
public:
    StateMachine() = default;

    SystemState state() const { return state_; }
    const char* stateStr() const { return stateToString(state_); }
    const String& lastError() const { return lastError_; }

    bool transitionTo(SystemState next, const char* reason = nullptr);
    void setError(const String& err);
    void clearError();

private:
    bool isTransitionAllowed(SystemState from, SystemState to) const;

    SystemState state_ = SystemState::BOOT;
    String lastError_;
};
