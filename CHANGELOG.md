# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.1.0] - 2026-12-11

### Added
- Initial PlatformIO firmware architecture for ESP32 (`esp32_devkit_v1` and `esp32c3_supermini`) with extensible `include/boards/board_registry.h`.
- Finite State Machine (`BOOT`, `IDLE`, `MOVING`, `SETTLING`, `TRACKING`, `STOPPING`, `ERROR`).
- Persistent NVS configuration store (`ConfigStore`, namespace `"stardrive"`) with automatic `steps_per_deg` calculation and fine-calibration overrides.
- Abstract `CommandTransport` interface with `UsbSerialTransport` (NDJSON at `115200` baud) and disabled `WifiTransport.h` stub for future `StarFinder-AP` integration.
- `MotionController` powered by `FastAccelStepper` supporting simultaneous `move_rel` (`slew` / `nudge`), `track` in arcsec/s via `setSpeedInMilliHz`, 4 Hz `progress` telemetry, `settle_ms` delay, `arrived` event, `stop`, and safe `PIN_EN_COMMON` control (`HIGH` at boot).
- `OtaManager` safe-state handler and Dual-OTA partition layout (`min_spiffs.csv`), plus embedded `FW_VER=0.1.0` binary signature.
- CLI protocol test suite & simulator (`tests/test_serial_protocol.py`) and complete hardware documentation (`README.md`).
