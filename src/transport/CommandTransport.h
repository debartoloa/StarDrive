#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

class CommandTransport {
public:
    virtual ~CommandTransport() = default;

    virtual void begin() = 0;
    virtual void sendJson(const JsonDocument& doc) = 0;
    virtual bool pollLine(String& outLine) = 0;
    virtual const char* name() const = 0;
};
