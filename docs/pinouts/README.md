# Pinout & Schemi Hardware — StarDrive

Questa cartella raccoglie i diagrammi di pinout delle schede ESP32 supportate dal firmware, insieme ai riferimenti hardware per driver TMC2209, basetta di espansione STEP/DIR e motore NEMA 17.

---

## Indice dei File

| File | Componente / Modello | Profilo Firmware Associato |
| :--- | :--- | :--- |
| [`esp32_devkit_v1_pinout.png`](./esp32_devkit_v1_pinout.png) | **ESP32 DevKit V1** (30 pin, CP2102) | `esp32_devkit_v1` (`include/boards/board_esp32_devkit_v1.h`) |
| [`esp32c3_supermini_pinout.png`](./esp32c3_supermini_pinout.png) | **Nologo ESP32-C3 Super Mini** (USB CDC) | `esp32c3_supermini` (`include/boards/board_esp32c3_supermini.h`) |
| [`esp32s3_n16r8_pinout.png`](./esp32s3_n16r8_pinout.png) | **ESP32-S3-DevKitC-1 N16R8** (Dual USB-C) | `esp32s3_n16r8` (`include/boards/board_esp32s3_n16r8.h`) |
| [`tmc2209_v2_driver_pinout.png`](./tmc2209_v2_driver_pinout.png) | **Modulo Driver TMC2209 V2.0** | `ConfigStore` (`microsteps = 16` default) |
| [`stepper_driver_expansion_board.png`](./stepper_driver_expansion_board.png) | **Basetta di Espansione STEP/DIR** (4.3 × 4.3 cm) | Collegamento EN / STEP / DIR + DIP switch |
| [`nema17_stepper_motor_dimensions_wiring.png`](./nema17_stepper_motor_dimensions_wiring.png) | **Motore Stepper NEMA 17** (200 step/giro) | Fasi A+/A-/B+/B- e quote meccaniche |

---

## 1. Schede ESP32 Supportate

### ESP32 DevKit V1 (`esp32_devkit_v1`)
![ESP32 DevKit V1 Pinout](./esp32_devkit_v1_pinout.png)

- **AZ:** `STEP = GPIO 25`, `DIR = GPIO 33`
- **ALT:** `STEP = GPIO 26`, `DIR = GPIO 27`
- **Enable comune:** `GPIO 32`
- **Status LED:** `GPIO 2` (attivo `HIGH`)

---

### Nologo ESP32-C3 Super Mini (`esp32c3_supermini`)
![ESP32-C3 Super Mini Pinout](./esp32c3_supermini_pinout.png)

- **AZ:** `STEP = GPIO 4`, `DIR = GPIO 5`
- **ALT:** `STEP = GPIO 6`, `DIR = GPIO 7`
- **Enable comune:** `GPIO 10`
- **Status LED:** `GPIO 8` (attivo `LOW`)
- **USB:** CDC nativo (`ARDUINO_USB_MODE=1`, `ARDUINO_USB_CDC_ON_BOOT=1`)

---

### ESP32-S3-DevKitC-1 N16R8 (`esp32s3_n16r8`)
![ESP32-S3 N16R8 Pinout](./esp32s3_n16r8_pinout.png)

- **AZ:** `STEP = GPIO 4`, `DIR = GPIO 5`
- **ALT:** `STEP = GPIO 6`, `DIR = GPIO 7`
- **Enable comune:** `GPIO 15`
- **Status LED:** `GPIO 38` (`RGB_LED`)
- **USB:** Usa la porta USB-C nativa **`USB`** (`ARDUINO_USB_MODE=1`, `ARDUINO_USB_CDC_ON_BOOT=1`) per il collegamento seriale NDJSON a `115200` baud e il flash.
- **Note GPIO:** `GPIO 35/36/37` sono riservati alla PSRAM Octal interna della variante N16R8 e non devono essere utilizzati.

---

## 2. Driver TMC2209 V2.0 & Basetta di Espansione

### Pinout TMC2209 V2.0
![TMC2209 V2.0 Pinout](./tmc2209_v2_driver_pinout.png)

Tabella Microstepping (con `MS1` / `MS2` su TMC2209):

| Microstep | `MS1` | `MS2` | Note |
| :--- | :---: | :---: | :--- |
| 1/8 | LOW | LOW | |
| **1/16** | **HIGH** | **HIGH** | **Impostazione predefinita StarDrive (`microsteps = 16`)** |
| 1/32 | HIGH | LOW | |
| 1/64 | LOW | HIGH | |

> **Attenzione:** Prima di inserire il modulo TMC2209 sulla basetta, allinea correttamente i pin **`EN`** e **`GND`/`VIO`** rispetto alla serigrafia della basetta (un inserimento ruotato di 180° danneggia il driver).

### Basetta di Espansione STEP/DIR (4.3 × 4.3 cm)
![Stepper Driver Expansion Board](./stepper_driver_expansion_board.png)

- **Header logica (`S` / `V` / `G`):**
  - `S`: segnali **`DIR`**, **`STEP`**, **`EN`** dall'ESP32
  - `V`: tensione logica **3.3V** dall'ESP32 (`VIO`)
  - `G`: massa logica **GND** comune con ESP32
- **DIP Switch `1 / 2 / 3` (`MS1 / MS2 / MS3`):**
  - Per **1/16 microstep** su TMC2209, porta **`MS1 = ON (HIGH)`** e **`MS2 = ON (HIGH)`** (`MS3` non utilizzato su TMC2209).
- **Morsettiera alimentazione (`VIN / GND`):** collegare l'alimentazione motori (**5V** nel setup attuale; sulla basetta è stampato `12-24V` come range massimo supportato dal condensatore da 35V).

---

## 3. Motore Stepper NEMA 17 (200 step/giro)
![NEMA 17 Dimensions and Wiring](./nema17_stepper_motor_dimensions_wiring.png)

- **Quote meccaniche:** flangia `42.3 × 42.3 mm`, interasse fori `31 ± 0.2 mm` (`4 × M3`), albero `Ø 5 mm` con spianatura `4.5 mm`.
- **Cablaggio connettore PH-6 -> Dupont 4 pin:**
  - Pin 1 (`BLK`): **A+** → `M1A` / `1A`
  - Pin 4 (`BLU`): **A-** → `M1B` / `1B`
  - Pin 3 (`GRN`): **B+** → `M2A` / `2A`
  - Pin 6 (`RED`): **B-** → `M2B` / `2B`
