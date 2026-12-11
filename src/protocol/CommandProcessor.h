#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config/ConfigStore.h"
#include "fsm/StateMachine.h"
#include "motion/MotionController.h"
#include "transport/CommandTransport.h"

class CommandProcessor {
public:
    CommandProcessor(ConfigStore& config, StateMachine& fsm, MotionController& motion);

    void sendHello(CommandTransport& transport, int32_t cmdId = -1);
    void processLine(const String& line, CommandTransport& transport);

private:
    void sendAckOk(CommandTransport& transport, int32_t id);
    void sendAckErr(CommandTransport& transport, int32_t id, const char* err);

    ConfigStore& config_;
    StateMachine& fsm_;
    MotionController& motion_;
};
