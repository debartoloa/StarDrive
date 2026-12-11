#pragma once

#include "CommandTransport.h"

class UsbSerialTransport : public CommandTransport {
public:
    static constexpr uint32_t BAUD_RATE = 115200;
    static constexpr size_t MAX_LINE_BYTES = 512;

    void begin() override;
    void sendJson(const JsonDocument& doc) override;
    bool pollLine(String& outLine) override;
    const char* name() const override { return "usb_serial"; }

private:
    String rxBuffer_;
    bool overflowed_ = false;
};
