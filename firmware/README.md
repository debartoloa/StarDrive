# Firmware Precompilati — StarDrive

Questa cartella contiene i binari `.bin` compilati e pronti al flash per tutte le schede ESP32 supportate dal progetto.

I file vengono **esportati e sovrascritti automaticamente** al termine di ogni compilazione PlatformIO tramite lo script [`scripts/export_firmware.py`](../scripts/export_firmware.py).

---

## Elenco Binari (`v0.2.0`)

| File Binario | Scheda Target | Environment PlatformIO | Note USB |
| :--- | :--- | :--- | :--- |
| `stardrive_esp32_devkit_v1.bin` | **ESP32 DevKit V1** (30 pin, CP2102) | `esp32_devkit_v1` | Porta USB-UART (CP2102) |
| `stardrive_esp32c3_supermini.bin` | **Nologo ESP32-C3 Super Mini** | `esp32c3_supermini` | USB CDC nativo |
| `stardrive_esp32s3_n16r8.bin` | **ESP32-S3-DevKitC-1 N16R8** | `esp32s3_n16r8` | Porta USB-C nativa **`USB`** (CDC) |

> **Nota:** Tutti i binari incorporano la firma della versione firmware (`FW_VER=0.2.0`) direttamente nel file `.bin`, estraibile anche senza flashare la scheda (es. `strings stardrive_esp32_devkit_v1.bin | grep FW_VER=`).

## Rigenerare tutti i Firmware prima del Commit

```bash
pio run -d StarDrive
```

Per compilare un singolo target:

```bash
pio run -d StarDrive -e esp32_devkit_v1
pio run -d StarDrive -e esp32c3_supermini
pio run -d StarDrive -e esp32s3_n16r8
```
