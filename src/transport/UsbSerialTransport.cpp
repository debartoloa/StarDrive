#include "UsbSerialTransport.h"

void UsbSerialTransport::begin() {
    Serial.begin(BAUD_RATE);
    rxBuffer_.reserve(MAX_LINE_BYTES);

#if defined(ARDUINO_USB_CDC_ON_BOOT) && (ARDUINO_USB_CDC_ON_BOOT == 1)
    // Wait briefly for native USB CDC enumeration without blocking headless boot.
    const uint32_t startMs = millis();
    while (!Serial && (millis() - startMs) < 1500) {
        delay(10);
    }
#endif
}

void UsbSerialTransport::sendJson(const JsonDocument& doc) {
    serializeJson(doc, Serial);
    Serial.print('\n');
}

bool UsbSerialTransport::pollLine(String& outLine) {
    while (Serial.available() > 0) {
        const int ch = Serial.read();
        if (ch < 0) {
            break;
        }
        const char c = static_cast<char>(ch);

        if (c == '\r') {
            continue;
        }

        if (c == '\n') {
            if (overflowed_) {
                overflowed_ = false;
                rxBuffer_.clear();
                continue;
            }
            if (rxBuffer_.length() == 0) {
                continue;
            }
            outLine = rxBuffer_;
            rxBuffer_.clear();
            return true;
        }

        if (overflowed_) {
            continue;
        }

        if (rxBuffer_.length() >= MAX_LINE_BYTES) {
            overflowed_ = true;
            rxBuffer_.clear();
            continue;
        }

        rxBuffer_ += c;
    }
    return false;
}
