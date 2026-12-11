#pragma once

#ifndef FW_VERSION_STR
#define FW_VERSION_STR "0.1.0"
#endif

static constexpr const char* FW_VERSION = FW_VERSION_STR;

// Linker-protected binary signature so pre-OTA inspectors or `strings` can
// extract the firmware version directly from compiled .bin files.
extern const char FW_VERSION_SIGNATURE[];

inline const char* getFwVersionSignature() {
    return FW_VERSION_SIGNATURE;
}
