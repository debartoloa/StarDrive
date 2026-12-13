# StarDrive (`v0.2.0`)

<p align="center">
  <img src="./docs/assets/stardrive_logo.jpg" alt="StarDrive Logo" width="220">
</p>

Firmware ESP32 in PlatformIO (C++ / Arduino framework) per pilotare **2 motori stepper NEMA 17 (200 step/giro)** tramite **2 driver TMC2209** su basette di espansione STEP/DIR (alimentazione motori 5V), collegato via USB seriale NDJSON (`115200` baud) a **StarFinder** (Raspberry Pi).

---

## Architettura e Struttura del Progetto

```text
StarDrive/
├── docs/
│   ├── assets/                        # Logo e asset grafici di progetto (stardrive_logo.jpg)
│   └── pinouts/                       # Immagini pinout board, TMC2209, basetta e NEMA 17 + README
├── firmware/                          # Binari .bin precompilati e nominati per ogni scheda
├── firmware_builds/                   # Bundle completi ESP32 Web Flasher + OTA (manifest.json, ota_version.json, bootloader, partitions, boot_app0, firmware)
├── include/
│   ├── boards/
│   │   ├── board_registry.h           # Selettore profilo hardware via macro -DBOARD_PROFILE_*
│   │   ├── board_esp32_devkit_v1.h    # Profilo ESP32 DevKit V1 (30 pin, CP2102)
│   │   ├── board_esp32c3_supermini.h  # Profilo Nologo ESP32-C3 Super Mini (USB CDC)
│   │   └── board_esp32s3_n16r8.h      # Profilo ESP32-S3-DevKitC-1 N16R8 (16MB Flash / 8MB PSRAM)
│   └── version.h                      # Versione firmware (0.1.0) e firma binaria FW_VER=0.1.0
├── src/
│   ├── config/                        # ConfigStore NVS ("stardrive") + calcolo steps/deg
│   ├── fsm/                           # Macchina a Stati Finiti (BOOT, IDLE, MOVING, SETTLING, TRACKING, STOPPING, ERROR)
│   ├── motion/                        # MotionController basato su FastAccelStepper
│   ├── ota/                           # OtaManager (messa in sicurezza attuatori + predisposizione OTA)
│   ├── protocol/                      # CommandProcessor NDJSON (ArduinoJson v7)
│   ├── transport/                     # CommandTransport astratto, UsbSerialTransport, stub WifiTransport.h
│   └── main.cpp                       # Setup sicuro (EN=HIGH al boot) e loop principale
├── scripts/
│   ├── build_releases.py              # Pipeline build & packaging per ESP32 Web Flasher + OTA (firmware_builds/)
│   └── export_firmware.py             # Esportazione automatica post-build in firmware/stardrive_<env>.bin
├── tests/
│   ├── motor_bench_test.py            # Collaudo hardware motori sul banco (--auto / --interactive / --mock)
│   └── test_serial_protocol.py        # Test CLI (simulatore mock + porta seriale reale)
├── platformio.ini                     # Ambienti multi-board + partizioni Dual-OTA (min_spiffs.csv)
├── CHANGELOG.md
├── README.md
└── .gitignore
```

---

## Pinout Hardware Supportati

> Tutte le immagini di riferimento dei pinout (ESP32, TMC2209 V2.0, basetta STEP/DIR e motore NEMA 17) sono raccolte nella cartella [**`docs/pinouts/`**](./docs/pinouts/README.md).

### 1. `esp32_devkit_v1` — ESP32 DevKit V1 (30 pin, CP2102)
Environment PlatformIO: `[env:esp32_devkit_v1]` (`board = esp32dev`)

| Segnale | GPIO | Funzione |
| :--- | :---: | :--- |
| `PIN_STEP_AZ` | **GPIO 25** | Impulsi STEP asse Azimuth |
| `PIN_DIR_AZ` | **GPIO 33** | Direzione DIR asse Azimuth |
| `PIN_STEP_ALT` | **GPIO 26** | Impulsi STEP asse Altitudine |
| `PIN_DIR_ALT` | **GPIO 27** | Direzione DIR asse Altitudine |
| `PIN_EN_COMMON` | **GPIO 32** | Enable comune TMC2209 (attivo LOW, `HIGH` al boot) |
| `PIN_STATUS_LED` | **GPIO 2** | LED di stato onboard (attivo HIGH) |

### 2. `esp32c3_supermini` — Nologo ESP32-C3 Super Mini (USB CDC)
Environment PlatformIO: `[env:esp32c3_supermini]` (`board = esp32-c3-devkitm-1`)

| Segnale | GPIO | Funzione |
| :--- | :---: | :--- |
| `PIN_STEP_AZ` | **GPIO 4** | Impulsi STEP asse Azimuth |
| `PIN_DIR_AZ` | **GPIO 5** | Direzione DIR asse Azimuth |
| `PIN_STEP_ALT` | **GPIO 6** | Impulsi STEP asse Altitudine |
| `PIN_DIR_ALT` | **GPIO 7** | Direzione DIR asse Altitudine |
| `PIN_EN_COMMON` | **GPIO 10** | Enable comune TMC2209 (attivo LOW, `HIGH` al boot) |
| `PIN_STATUS_LED` | **GPIO 8** | LED di stato onboard (attivo LOW) |

### 3. `esp32s3_n16r8` — ESP32-S3-DevKitC-1 N16R8 (Dual USB-C)
Environment PlatformIO: `[env:esp32s3_n16r8]` (`board = esp32-s3-devkitc-1`, `16MB Flash / 8MB OPI PSRAM`)

> **Nota porte USB-C:** Questa scheda ha due connettori USB-C: **UART** (bridge seriale) e **USB** (OTG/CDC nativo). L'environment `esp32s3_n16r8` è configurato con USB CDC nativo (`-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`): collega il cavo alla porta USB-C serigrafata **`USB`**.

| Segnale | GPIO | Funzione |
| :--- | :---: | :--- |
| `PIN_STEP_AZ` | **GPIO 4** | Impulsi STEP asse Azimuth |
| `PIN_DIR_AZ` | **GPIO 5** | Direzione DIR asse Azimuth |
| `PIN_STEP_ALT` | **GPIO 6** | Impulsi STEP asse Altitudine |
| `PIN_DIR_ALT` | **GPIO 7** | Direzione DIR asse Altitudine |
| `PIN_EN_COMMON` | **GPIO 15** | Enable comune TMC2209 (attivo LOW, `HIGH` al boot) |
| `PIN_STATUS_LED` | **GPIO 38** | Pin LED RGB onboard (WS2812) |

---

## Schema di Collegamento TMC2209 (Motori 5V)

```text
  Alimentatore 5V ──┬──► VMOT + GND (Basette TMC2209 AZ e ALT)
                    └──► Massa comune (GND) collegata a GND dell'ESP32

  ESP32 3.3V ───────────► VIO (logica 3.3V su entrambi i TMC2209)
  ESP32 GND  ───────────► GND (logica su entrambi i TMC2209)

  ESP32 PIN_EN_COMMON ──┬──► EN (TMC2209 AZ)
                        └──► EN (TMC2209 ALT)

  ESP32 PIN_STEP_AZ   ────► STEP (TMC2209 AZ)
  ESP32 PIN_DIR_AZ    ────► DIR  (TMC2209 AZ)

  ESP32 PIN_STEP_ALT  ────► STEP (TMC2209 ALT)
  ESP32 PIN_DIR_ALT   ────► DIR  (TMC2209 ALT)
```

> **Microstepping TMC2209 (pin MS1 / MS2 in modalità STEP/DIR standalone):**
> Imposta `MS1 = HIGH`, `MS2 = HIGH` per **1/16 microstep** (valore predefinito in `ConfigStore`: `microsteps = 16`).
> Verifica che la tensione logica `VIO` sia **3.3V** e che la massa `GND` tra alimentatore 5V ed ESP32 sia in comune.

---

## Compilazione & Flash (PlatformIO)

Ogni compilazione esporta automaticamente i binari aggiornati in [**`firmware/`**](./firmware/README.md) (`stardrive_<env>.bin`).

```bash
# Compila ed esporta tutti e 3 i firmware in firmware/
pio run -d StarDrive

# Compilazione ESP32 DevKit V1
pio run -d StarDrive -e esp32_devkit_v1

# Compilazione ESP32-C3 Super Mini
pio run -d StarDrive -e esp32c3_supermini

# Compilazione ESP32-S3-DevKitC-1 N16R8
pio run -d StarDrive -e esp32s3_n16r8

# Upload su scheda collegata
pio run -d StarDrive -e esp32_devkit_v1 -t upload
pio run -d StarDrive -e esp32c3_supermini -t upload
pio run -d StarDrive -e esp32s3_n16r8 -t upload
```

---

## Protocollo NDJSON (`115200` baud)

Ogni messaggio è un oggetto JSON su una singola riga terminata da `\n`.

### Comandi (`Pi -> ESP32`)
- `{"id": 1, "cmd": "ping"}` → Risponde con `hello` (`fw`, `board`, `state`).
- `{"id": 2, "cmd": "get_config"}` → Restituisce i parametri NVS e gli `steps_per_deg` calcolati.
- `{"id": 3, "cmd": "config", "settle_ms": 300, ...}` → Aggiorna parzialmente i parametri in NVS.
- `{"id": 4, "cmd": "move_rel", "d_az": -12.45, "d_alt": 4.12, "mode": "slew|nudge"}` → Spostamento relativo simultaneo (`nudge` usa velocità ridotta senza rampa lunga).
- `{"id": 5, "cmd": "track", "enabled": true, "rate_az_arcsec": 11.2, "rate_alt_arcsec": -4.8}` → Inseguimento siderale continuo Alt/Az.
- `{"id": 6, "cmd": "stop", "emergency": false}` → Decelerazione controllata o arresto immediato (`emergency: true`).
- `{"id": 7, "cmd": "enable", "enabled": true|false}` → Abilita/disabilita i driver TMC2209 (`PIN_EN_COMMON`).
- `{"id": 8, "cmd": "ota_check"}` → Verifica su GitHub (`ota_version.json`) se è disponibile un aggiornamento OTA per la scheda attiva (richiede Wi-Fi connesso).
- `{"id": 9, "cmd": "ota_update", "url": "...", "sha256": "..."}` → Arresta i motori, disabilita `PIN_EN_COMMON`, scarica e verifica lo SHA-256 del nuovo `firmware.bin`, invia eventi `{"evt": "ota_progress", "pct": N}` e riavvia solo dopo `Update.end(true)`.

### Eventi (`ESP32 -> Pi`)
- `{"evt": "hello", "fw": "0.2.0", "board": "<BOARD_MODEL_NAME>", "state": "IDLE"}`
- `{"evt": "ack", "id": 4, "ok": true}` (oppure `"ok": false, "err": "..."`)
- `{"evt": "progress", "id": 4, "state": "MOVING", "rem_az": -3.10, "rem_alt": 0.45}` (emesso a **4 Hz**)
- `{"evt": "arrived", "id": 4, "state": "IDLE", "settled_ms": 300}`
- `{"evt": "ota_progress", "pct": 45}`

---

## Pipeline ESP32 Web Flasher & OTA (`firmware_builds/`)

```bash
# Compila tutti e 3 i target e genera i bundle completi in firmware_builds/<env>/
python StarDrive/scripts/build_releases.py

# Solo ripacchettizzazione dagli artefatti già compilati
python StarDrive/scripts/build_releases.py --skip-build
```

Ogni cartella `firmware_builds/<env>/` contiene:
- **`firmware_merged.bin`** — immagine binaria unificata generata con `esptool.py merge_bin`, pronta per il **flash completo da zero con flasher a file singolo** (include bootloader, tabella partizioni OTA, `boot_app0` e firmware):
  - `esp32_devkit_v1` (ESP32 classico): scrivere all'offset **`0x1000`**.
  - `esp32c3_supermini` (ESP32-C3) ed `esp32s3_n16r8` (ESP32-S3): scrivere all'offset **`0x0`**.
- **`firmware.bin`** — solo l'applicativo principale, da usare per gli **aggiornamenti OTA** oppure con **flasher multi-file** insieme a `bootloader.bin`, `partitions.bin`, `boot_app0.bin` e `manifest.json` (compatibile **ESP Web Tools / ESP32 Web Flasher**).
- **`ota_version.json`** — metadati OTA con `version`, `board`, `firmware_url` e hash `sha256` verificato.

---

## Test CLI

```bash
# Test automatico su simulatore mock (nessun hardware richiesto)
python StarDrive/tests/test_serial_protocol.py --mock

# Test automatico su ESP32 reale via USB
python StarDrive/tests/test_serial_protocol.py --port COM3 --baud 115200

# Shell interattiva NDJSON
python StarDrive/tests/test_serial_protocol.py --mock --interactive
```

### Collaudo Hardware Motori sul Banco (`motor_bench_test.py`)

> **Nota per `esp32s3_n16r8`:** Collega il cavo USB alla porta USB-C serigrafata **`USB`** (USB CDC nativo).

```bash
# Menu interattivo da tastiera su hardware reale (1/2 AZ ±90°, 3/4 ALT ±90°, g giro ±360°, s PIANO 15°/s ↔ VELOCE 90°/s, t track, e enable, x/INVIO STOP)
python StarDrive/tests/motor_bench_test.py --port COMx --interactive

# Sequenza automatica completa di collaudo (Piano 15°/s ±45° -> Veloce 90°/s ±90° -> Track 5s)
python StarDrive/tests/motor_bench_test.py --port COMx --auto

# Simulazione senza hardware collegato
python StarDrive/tests/motor_bench_test.py --mock --auto
```

---

## Come Aggiungere una Nuova Scheda ESP32

1. Crea `include/boards/board_<nome_scheda>.h` definendo `BOARD_MODEL_NAME`, `PIN_STEP_AZ`, `PIN_DIR_AZ`, `PIN_STEP_ALT`, `PIN_DIR_ALT`, `PIN_EN_COMMON`, `PIN_STATUS_LED` e `STATUS_LED_ACTIVE_LOW`.
2. Registra la nuova macro `#elif defined(BOARD_PROFILE_<NOME>)` in `include/boards/board_registry.h`.
3. Aggiungi l'environment `[env:<nome_scheda>]` in `platformio.ini` con `-DBOARD_PROFILE_<NOME>`.
4. Compila con `pio run -d StarDrive -e <nome_scheda>` senza modificare alcun file in `src/`.
