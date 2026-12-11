#include "StateMachine.h"

const char* stateToString(SystemState state) {
    switch (state) {
        case SystemState::BOOT:     return "BOOT";
        case SystemState::IDLE:     return "IDLE";
        case SystemState::MOVING:   return "MOVING";
        case SystemState::SETTLING: return "SETTLING";
        case SystemState::TRACKING: return "TRACKING";
        case SystemState::STOPPING: return "STOPPING";
        case SystemState::ERROR:    return "ERROR";
        default:                    return "UNKNOWN";
    }
}

bool StateMachine::isTransitionAllowed(SystemState from, SystemState to) const {
    if (from == to) {
        return true;
    }
    // Fault / emergency recovery paths are always reachable.
    if (to == SystemState::ERROR || to == SystemState::IDLE) {
        return true;
    }

    switch (from) {
        case SystemState::BOOT:
            return to == SystemState::IDLE;
        case SystemState::IDLE:
            return to == SystemState::MOVING ||
                   to == SystemState::SETTLING ||
                   to == SystemState::TRACKING;
        case SystemState::MOVING:
            return to == SystemState::SETTLING ||
                   to == SystemState::STOPPING;
        case SystemState::SETTLING:
            return to == SystemState::MOVING ||
                   to == SystemState::STOPPING;
        case SystemState::TRACKING:
            return to == SystemState::MOVING ||
                   to == SystemState::STOPPING;
        case SystemState::STOPPING:
            return to == SystemState::IDLE;
        case SystemState::ERROR:
            return to == SystemState::IDLE;
        default:
            return false;
    }
}

bool StateMachine::transitionTo(SystemState next, const char* reason) {
    if (!isTransitionAllowed(state_, next)) {
        return false;
    }
    state_ = next;
    if (next == SystemState::ERROR && reason != nullptr) {
        lastError_ = reason;
    } else if (next != SystemState::ERROR) {
        lastError_ = "";
    }
    return true;
}

void StateMachine::setError(const String& err) {
    state_ = SystemState::ERROR;
    lastError_ = err;
}

void StateMachine::clearError() {
    if (state_ == SystemState::ERROR) {
        state_ = SystemState::IDLE;
        lastError_ = "";
    }
}
