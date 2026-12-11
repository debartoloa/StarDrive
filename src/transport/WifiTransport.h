#pragma once

#include "CommandTransport.h"

// Future wireless transport stub for connecting to the StarFinder-AP HotSpot.
// Disabled by default in v0.1.0 (USB Serial only). Enable via -DSTARDRIVE_ENABLE_WIFI=1.
#ifndef STARDRIVE_ENABLE_WIFI
#define STARDRIVE_ENABLE_WIFI 0
#endif

#if STARDRIVE_ENABLE_WIFI
// Placeholder for future Wi-Fi / WebSocket / TCP NDJSON implementation.
class WifiTransport : public CommandTransport {
public:
    explicit WifiTransport(const char* ssid = "StarFinder-AP",
                           const char* host = "192.168.4.1",
                           uint16_t port = 3333)
        : ssid_(ssid), host_(host), port_(port) {}

    void begin() override {}
    void sendJson(const JsonDocument& doc) override { (void)doc; }
    bool pollLine(String& outLine) override {
        (void)outLine;
        return false;
    }
    const char* name() const override { return "wifi_stub"; }

private:
    const char* ssid_;
    const char* host_;
    uint16_t port_;
};
#endif
