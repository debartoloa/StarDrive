#!/usr/bin/env python3
"""
StarDrive Release Build & Packaging Pipeline

Compiles all supported PlatformIO environments and exports complete
ESP32 Web Flasher (ESP Web Tools) + OTA artifacts into:
  firmware_builds/<env_name>/
    - firmware.bin
    - bootloader.bin
    - partitions.bin
    - boot_app0.bin
    - manifest.json
    - ota_version.json

Usage:
  python StarDrive/scripts/build_releases.py
  python StarDrive/scripts/build_releases.py --skip-build
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Dict, List, Optional

REPO_RAW_BASE = "https://raw.githubusercontent.com/debartoloa/StarDrive/main/firmware_builds"

BOARDS: List[Dict[str, object]] = [
    {
        "env": "esp32_devkit_v1",
        "name": "StarDrive (ESP32 DevKit V1)",
        "chipFamily": "ESP32",
        "esptool_chip": "esp32",
        "bootloader_offset": 0x1000,
    },
    {
        "env": "esp32c3_supermini",
        "name": "StarDrive (ESP32-C3 Super Mini)",
        "chipFamily": "ESP32-C3",
        "esptool_chip": "esp32c3",
        "bootloader_offset": 0x0,
    },
    {
        "env": "esp32s3_n16r8",
        "name": "StarDrive (ESP32-S3 N16R8)",
        "chipFamily": "ESP32-S3",
        "esptool_chip": "esp32s3",
        "bootloader_offset": 0x0,
    },
]


def read_fw_version(project_dir: Path) -> str:
    ini_text = (project_dir / "platformio.ini").read_text(encoding="utf-8")
    match = re.search(r'FW_VERSION_STR=\\"([0-9]+\.[0-9]+\.[0-9]+)\\"', ini_text)
    if not match:
        raise RuntimeError("Could not detect FW_VERSION_STR in platformio.ini")
    return match.group(1)


def find_boot_app0() -> Optional[Path]:
    home = Path.home()
    candidates = [
        home / ".platformio" / "packages" / "framework-arduinoespressif32" / "tools" / "partitions" / "boot_app0.bin",
    ]
    pio_core = os.environ.get("PLATFORMIO_CORE_DIR")
    if pio_core:
        candidates.insert(0, Path(pio_core) / "packages" / "framework-arduinoespressif32" / "tools" / "partitions" / "boot_app0.bin")

    for path in candidates:
        if path.is_file():
            return path
    return None


def find_esptool_cmd() -> List[str]:
    home = Path.home()
    candidates = [
        home / ".platformio" / "packages" / "tool-esptoolpy" / "esptool.py",
    ]
    pio_core = os.environ.get("PLATFORMIO_CORE_DIR")
    if pio_core:
        candidates.insert(0, Path(pio_core) / "packages" / "tool-esptoolpy" / "esptool.py")

    for path in candidates:
        if path.is_file():
            return [sys.executable, str(path)]

    esptool_bin = shutil.which("esptool.py") or shutil.which("esptool")
    if esptool_bin:
        return [esptool_bin]

    return [sys.executable, "-m", "esptool"]


def build_merged_bin(out_dir: Path, chip: str, target_offset: int) -> Path:
    merged_path = out_dir / "firmware_merged.bin"
    cmd = [
        *find_esptool_cmd(),
        "--chip", chip,
        "merge_bin",
        "--target-offset", hex(target_offset),
        "-o", str(merged_path),
        hex(target_offset), str(out_dir / "bootloader.bin"),
        "0x8000", str(out_dir / "partitions.bin"),
        "0xe000", str(out_dir / "boot_app0.bin"),
        "0x10000", str(out_dir / "firmware.bin"),
    ]
    res = subprocess.run(cmd, check=False, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(
            f"esptool merge_bin failed for {chip} (exit {res.returncode}):\n{res.stdout}\n{res.stderr}"
        )
    return merged_path


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def run_pio_build(project_dir: Path, env_name: str) -> None:
    print(f"\n=== Building {env_name} ===")
    res = subprocess.run(["pio", "run", "-d", str(project_dir), "-e", env_name], check=False)
    if res.returncode != 0:
        raise RuntimeError(f"PlatformIO build failed for {env_name} (exit {res.returncode})")


def package_board(project_dir: Path, fw_version: str, board: Dict[str, object], boot_app0: Path) -> None:
    env_name = str(board["env"])
    display_name = str(board["name"])
    chip_family = str(board["chipFamily"])
    esptool_chip = str(board["esptool_chip"])
    bootloader_offset = int(board["bootloader_offset"])

    build_dir = project_dir / ".pio" / "build" / env_name
    out_dir = project_dir / "firmware_builds" / env_name
    out_dir.mkdir(parents=True, exist_ok=True)

    for artifact in ("firmware.bin", "bootloader.bin", "partitions.bin"):
        src = build_dir / artifact
        if not src.is_file():
            raise FileNotFoundError(f"Missing build artifact: {src}")
        shutil.copy2(src, out_dir / artifact)

    shutil.copy2(boot_app0, out_dir / "boot_app0.bin")

    # Verify embedded firmware signature matches expected version
    fw_bytes = (out_dir / "firmware.bin").read_bytes()
    expected_sig = f"FW_VER={fw_version}".encode("ascii")
    if expected_sig not in fw_bytes:
        raise RuntimeError(f"Embedded signature {expected_sig!r} missing in {out_dir / 'firmware.bin'}")

    fw_sha256 = sha256_file(out_dir / "firmware.bin")
    merged_path = build_merged_bin(out_dir, esptool_chip, bootloader_offset)

    # ESP Web Tools / ESP32 Web Flasher manifest.json
    manifest = {
        "name": display_name,
        "version": fw_version,
        "builds": [
            {
                "chipFamily": chip_family,
                "parts": [
                    {"path": "bootloader.bin", "offset": bootloader_offset},
                    {"path": "partitions.bin", "offset": 0x8000},
                    {"path": "boot_app0.bin", "offset": 0xE000},
                    {"path": "firmware.bin", "offset": 0x10000},
                ],
            }
        ],
    }
    (out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    # GitHub OTA metadata JSON
    ota_meta = {
        "version": fw_version,
        "board": env_name,
        "firmware_url": f"{REPO_RAW_BASE}/{env_name}/firmware.bin",
        "sha256": fw_sha256,
    }
    (out_dir / "ota_version.json").write_text(json.dumps(ota_meta, indent=2) + "\n", encoding="utf-8")

    print(
        f"[OK] {env_name}: fw={len(fw_bytes)} B | merged={merged_path.stat().st_size} B "
        f"(offset {hex(bootloader_offset)}) | chipFamily={chip_family} | "
        f"FW_VER={fw_version} | sha256={fw_sha256[:12]}..."
    )


def main() -> int:
    parser = argparse.ArgumentParser(description="Build and package StarDrive ESP32 Web Flasher & OTA releases")
    parser.add_argument("--skip-build", action="store_true", help="Package existing .pio/build artifacts without rebuilding")
    args = parser.parse_args()

    project_dir = Path(__file__).resolve().parent.parent
    fw_version = read_fw_version(project_dir)
    boot_app0 = find_boot_app0()
    if boot_app0 is None:
        raise FileNotFoundError("Could not locate boot_app0.bin in PlatformIO framework-arduinoespressif32 package")

    print(f"StarDrive Release Packager — FW v{fw_version}")
    print(f"Project dir : {project_dir}")
    print(f"boot_app0   : {boot_app0}")

    if not args.skip_build:
        for board in BOARDS:
            run_pio_build(project_dir, str(board["env"]))

    print("\n=== Packaging firmware_builds/ ===")
    for board in BOARDS:
        package_board(project_dir, fw_version, board, boot_app0)

    print(f"\nAll {len(BOARDS)} board release bundles written to {project_dir / 'firmware_builds'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
