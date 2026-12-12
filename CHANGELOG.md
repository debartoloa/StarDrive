# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.2.0] - 2026-12-12

### Added
- Added `src/ota_updater.h` / `src/ota_updater.cpp` with safe HTTPS/HTTP OTA updates (`ota_check` and `ota_update` NDJSON commands), incremental SHA-256 verification, `ota_progress` events, and mandatory motor stop + `PIN_EN_COMMON = HIGH` before any download/flash write.
- Added `BOARD_ENV_NAME` macro across all board profiles (`esp32_devkit_v1`, `esp32c3_supermini`, `esp32s3_n16r8`) and validation in `include/boards/board_registry.h`.
- Added release packaging pipeline `scripts/build_releases.py` producing `firmware_builds/<env>/` bundles (`firmware.bin`, `firmware_merged.bin` via `esptool.py merge_bin`, `bootloader.bin`, `partitions.bin`, `boot_app0.bin`, ESP Web Tools `manifest.json`, and `ota_version.json` with SHA-256).
- Added hardware motor bench test CLI (`tests/motor_bench_test.py`) supporting `--auto`, `--interactive`, `--port` auto-detection, and `--mock` simulation.

### Changed
- Raised `ConfigStore` limits to `max_speed_deg_s` up to `180.0 °/s` and `accel_deg_s2` up to `180.0 °/s²`.
- Updated `tests/motor_bench_test.py` for clearly visible bench motion: `15.0 °/s` (PIANO), `90.0 °/s` (VELOCE), `±90°` interactive steps, `g` full-turn (`±360°`) test, and `--auto` sequence (`±45°` slow, `±90°` fast).

### Fixed
- `SerialTransportClient` (`tests/test_serial_protocol.py`, shared by `tests/motor_bench_test.py`): wait `1.2s` after opening the serial port and call `reset_input_buffer()`; ignore empty lines and non-JSON boot/ROM log lines (printing them with `[BOOT/LOG]` prefix) instead of raising `JSONDecodeError`.
- `esp32s3_n16r8` (`platformio.ini`): switched to native USB CDC (`-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`) and removed `qio_opi`/`qio`/`-DBOARD_HAS_PSRAM` flags to prevent bootloops; set `ser.dtr = True` in `SerialTransportClient` and accepted `hello` responses without `id` in `motor_bench_test.py`.

## [0.1.1] - 2026-12-11

### Added
- Added `esp32s3_n16r8` hardware profile (`include/boards/board_esp32s3_n16r8.h`, `BOARD_MODEL_NAME = "ESP32-S3-N16R8"`) for ESP32-S3-DevKitC-1 N16R8 (16MB Flash / 8MB Octal PSRAM) in `platformio.ini`, `board_registry.h`, `tests/test_serial_protocol.py`, and `README.md`.
- Added `docs/pinouts/` with renamed PNG pinout diagrams for all supported ESP32 boards, TMC2209 V2.0 driver, STEP/DIR expansion board, and NEMA 17 motor, plus `docs/pinouts/README.md`.
- Added automatic post-build firmware export (`scripts/export_firmware.py`) into `firmware/` with distinct board-named binaries (`stardrive_<env>.bin`) and `firmware/README.md`.

## [0.1.0] - 2026-12-11

### Added
- Initial PlatformIO firmware architecture for ESP32 (`esp32_devkit_v1` and `esp32c3_supermini`) with extensible `include/boards/board_registry.h`.
- Finite State Machine (`BOOT`, `IDLE`, `MOVING`, `SETTLING`, `TRACKING`, `STOPPING`, `ERROR`).
- Persistent NVS configuration store (`ConfigStore`, namespace `"stardrive"`) with automatic `steps_per_deg` calculation and fine-calibration overrides.
- Abstract `CommandTransport` interface with `UsbSerialTransport` (NDJSON at `115200` baud) and disabled `WifiTransport.h` stub for future `StarFinder-AP` integration.
- `MotionController` powered by `FastAccelStepper` supporting simultaneous `move_rel` (`slew` / `nudge`), `track` in arcsec/s via `setSpeedInMilliHz`, 4 Hz `progress` telemetry, `settle_ms` delay, `arrived` event, `stop`, and safe `PIN_EN_COMMON` control (`HIGH` at boot).
- `OtaManager` safe-state handler and Dual-OTA partition layout (`min_spiffs.csv`), plus embedded `FW_VER=0.1.0` binary signature.
- CLI protocol test suite & simulator (`tests/test_serial_protocol.py`) and complete hardware documentation (`README.md`).
