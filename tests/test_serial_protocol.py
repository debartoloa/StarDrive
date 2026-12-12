#!/usr/bin/env python3
"""
StarDrive Serial Protocol CLI Test & Simulator

Supports:
  1. --mock (default): Runs automated protocol verification against an in-memory
     StarDrive simulator matching the ESP32 v0.1.0 NDJSON firmware.
  2. --port <PORT> [--baud 115200]: Runs the same protocol test suite against
     a real ESP32 connected over USB serial.
  3. --interactive: Opens an interactive NDJSON shell (mock or real port).
"""

from __future__ import annotations

import argparse
import json
import sys
import time
from dataclasses import dataclass, asdict
from typing import Any, Dict, List, Optional


@dataclass
class MockConfig:
    motor_steps_rev: int = 200
    microsteps: int = 16
    teeth_motor_az: int = 20
    teeth_wheel_az: int = 200
    teeth_motor_alt: int = 20
    teeth_wheel_alt: int = 200
    steps_per_deg_override_az: float = 0.0
    steps_per_deg_override_alt: float = 0.0
    max_speed_deg_s: float = 2.0
    accel_deg_s2: float = 1.2
    inv_az: bool = False
    inv_alt: bool = False
    settle_ms: int = 300

    def steps_per_deg_az(self) -> float:
        if self.steps_per_deg_override_az > 0.0:
            return self.steps_per_deg_override_az
        ratio = self.teeth_wheel_az / self.teeth_motor_az
        return (self.motor_steps_rev * self.microsteps * ratio) / 360.0

    def steps_per_deg_alt(self) -> float:
        if self.steps_per_deg_override_alt > 0.0:
            return self.steps_per_deg_override_alt
        ratio = self.teeth_wheel_alt / self.teeth_motor_alt
        return (self.motor_steps_rev * self.microsteps * ratio) / 360.0

    def to_dict(self) -> Dict[str, Any]:
        d = asdict(self)
        d["steps_per_deg_az"] = self.steps_per_deg_az()
        d["steps_per_deg_alt"] = self.steps_per_deg_alt()
        return d


class MockStarDrive:
    """In-memory simulator of StarDrive v0.1.0 firmware."""

    def __init__(self, board_name: str = "ESP32-DevKit-V1") -> None:
        self.fw = "0.2.0"
        self.board = board_name
        self.state = "IDLE"
        self.drivers_enabled = False
        self.cfg = MockConfig()
        self.outbox: List[Dict[str, Any]] = [
            {"evt": "hello", "fw": self.fw, "board": self.board, "state": self.state}
        ]

    def send_line(self, line: str) -> None:
        try:
            msg = json.loads(line)
        except json.JSONDecodeError as exc:
            self.outbox.append({"evt": "ack", "id": -1, "ok": False, "err": str(exc)})
            return

        if not isinstance(msg, dict):
            self.outbox.append({"evt": "ack", "id": -1, "ok": False, "err": "JSON payload must be an object"})
            return

        cmd_id = msg.get("id", -1)
        cmd = msg.get("cmd")
        if not cmd:
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Missing 'cmd' field"})
            return

        if cmd == "ping":
            self.outbox.append(
                {"evt": "hello", "id": cmd_id, "fw": self.fw, "board": self.board, "state": self.state}
            )
        elif cmd == "get_config":
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True, "config": self.cfg.to_dict()})
        elif cmd == "config":
            for key in (
                "motor_steps_rev",
                "microsteps",
                "teeth_motor_az",
                "teeth_wheel_az",
                "teeth_motor_alt",
                "teeth_wheel_alt",
                "steps_per_deg_override_az",
                "steps_per_deg_override_alt",
                "max_speed_deg_s",
                "accel_deg_s2",
                "inv_az",
                "inv_alt",
                "settle_ms",
            ):
                if key in msg:
                    setattr(self.cfg, key, msg[key])
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True, "config": self.cfg.to_dict()})
        elif cmd == "enable":
            if not isinstance(msg.get("enabled"), bool):
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Missing boolean 'enabled' field"})
                return
            self.drivers_enabled = msg["enabled"]
            if not self.drivers_enabled:
                self.state = "IDLE"
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True})
        elif cmd == "stop":
            self.state = "IDLE"
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True})
        elif cmd == "move_rel":
            if "d_az" not in msg or "d_alt" not in msg:
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Missing 'd_az' or 'd_alt' field"})
                return
            mode = msg.get("mode", "slew")
            if mode not in ("slew", "nudge"):
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Invalid 'mode' (expected 'slew' or 'nudge')"})
                return
            if not self.drivers_enabled:
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Drivers disabled; send enable=true first"})
                return

            d_az = float(msg["d_az"])
            d_alt = float(msg["d_alt"])
            self.state = "MOVING"
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True})

            # Simulate 4 Hz progress frames (250 ms steps)
            speed = self.cfg.max_speed_deg_s if mode == "slew" else min(self.cfg.max_speed_deg_s * 0.25, 0.5)
            total_s = max(abs(d_az), abs(d_alt)) / max(speed, 0.05)
            ticks = max(1, int(total_s / 0.25))
            for i in range(1, ticks + 1):
                frac = max(0.0, 1.0 - (i / ticks))
                self.outbox.append(
                    {
                        "evt": "progress",
                        "id": cmd_id,
                        "state": "MOVING",
                        "rem_az": round(d_az * frac, 4),
                        "rem_alt": round(d_alt * frac, 4),
                    }
                )
            self.state = "IDLE"
            self.outbox.append(
                {
                    "evt": "arrived",
                    "id": cmd_id,
                    "state": "IDLE",
                    "settled_ms": self.cfg.settle_ms,
                }
            )
        elif cmd == "track":
            if not isinstance(msg.get("enabled"), bool):
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Missing boolean 'enabled' field"})
                return
            if not msg["enabled"]:
                self.state = "IDLE"
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True})
                return
            if not self.drivers_enabled:
                self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Drivers disabled; send enable=true first"})
                return
            self.state = "TRACKING"
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": True})
        else:
            self.outbox.append({"evt": "ack", "id": cmd_id, "ok": False, "err": "Unknown command"})

    def read_event(self, timeout_s: float = 1.0) -> Optional[Dict[str, Any]]:
        if self.outbox:
            return self.outbox.pop(0)
        return None


class SerialTransportClient:
    """Wrapper over pyserial for real ESP32 hardware testing."""

    def __init__(self, port: str, baud: int = 115200) -> None:
        import serial  # type: ignore

        self.ser = serial.Serial(port, baudrate=baud, timeout=0.1)
        self.ser.dtr = True
        time.sleep(1.2)  # Allow ESP32 ROM boot / USB-CDC reset to settle
        self.ser.reset_input_buffer()

    def send_line(self, line: str) -> None:
        self.ser.write((line.strip() + "\n").encode("utf-8"))
        self.ser.flush()

    def read_event(self, timeout_s: float = 2.0) -> Optional[Dict[str, Any]]:
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            raw = self.ser.readline()
            if not raw:
                continue
            text = raw.decode("utf-8", errors="replace").strip()
            if not text:
                continue
            if not text.startswith("{"):
                print(f"[BOOT/LOG] {text}")
                continue
            try:
                return json.loads(text)
            except json.JSONDecodeError:
                print(f"[BOOT/LOG] {text}")
                continue
        return None

    def close(self) -> None:
        self.ser.close()


def drain_until(client: Any, predicate: Any, timeout_s: float = 5.0) -> List[Dict[str, Any]]:
    events: List[Dict[str, Any]] = []
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        evt = client.read_event(timeout_s=0.5)
        if evt is None:
            continue
        events.append(evt)
        if predicate(evt):
            return events
    raise AssertionError(f"Timed out waiting for matching event; received: {events}")


def run_test_suite(client: Any) -> None:
    print("[1/8] Checking boot hello / ping...")
    # Drain optional boot hello
    _ = client.read_event(timeout_s=0.5)
    client.send_line(json.dumps({"id": 1, "cmd": "ping"}))
    evts = drain_until(client, lambda e: e.get("evt") == "hello" and e.get("id") == 1)
    hello = evts[-1]
    assert hello["fw"] == "0.2.0", f"Unexpected fw: {hello}"
    assert hello["board"] in ("ESP32-DevKit-V1", "ESP32-C3-SuperMini", "ESP32-S3-N16R8"), f"Unexpected board: {hello}"
    print(f"  OK: board={hello['board']} fw={hello['fw']} state={hello['state']}")

    print("[2/8] Checking get_config defaults...")
    client.send_line(json.dumps({"id": 2, "cmd": "get_config"}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 2)[-1]
    assert ack["ok"] is True
    cfg = ack["config"]
    assert cfg["motor_steps_rev"] == 200
    assert cfg["microsteps"] == 16
    assert abs(cfg["steps_per_deg_az"] - (200 * 16 * 10 / 360.0)) < 1e-3
    assert cfg["settle_ms"] == 300
    print(f"  OK: steps_per_deg_az={cfg['steps_per_deg_az']:.4f}")

    print("[3/8] Checking partial config update & override...")
    client.send_line(json.dumps({"id": 3, "cmd": "config", "settle_ms": 150, "inv_az": True}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 3)[-1]
    assert ack["ok"] is True
    assert ack["config"]["settle_ms"] == 150
    assert ack["config"]["inv_az"] is True
    print("  OK: config updated")

    print("[4/8] Checking safety guard (move_rel while disabled)...")
    client.send_line(json.dumps({"id": 4, "cmd": "move_rel", "d_az": 1.0, "d_alt": 0.5, "mode": "slew"}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 4)[-1]
    assert ack["ok"] is False and "disabled" in ack["err"].lower()
    print(f"  OK: rejected as expected ({ack['err']})")

    print("[5/8] Enabling drivers and executing move_rel (slew)...")
    client.send_line(json.dumps({"id": 5, "cmd": "enable", "enabled": True}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 5)[-1]
    assert ack["ok"] is True

    client.send_line(json.dumps({"id": 6, "cmd": "move_rel", "d_az": -2.0, "d_alt": 1.0, "mode": "slew"}))
    evts = drain_until(client, lambda e: e.get("evt") == "arrived" and e.get("id") == 6, timeout_s=10.0)
    assert any(e.get("evt") == "ack" and e.get("ok") is True for e in evts)
    assert any(e.get("evt") == "progress" and e.get("state") == "MOVING" for e in evts)
    arrived = evts[-1]
    assert arrived["settled_ms"] == 150
    print(f"  OK: received {sum(1 for e in evts if e.get('evt') == 'progress')} progress events + arrived")

    print("[6/8] Executing micro-correction move_rel (nudge)...")
    client.send_line(json.dumps({"id": 7, "cmd": "move_rel", "d_az": 0.15, "d_alt": -0.1, "mode": "nudge"}))
    evts = drain_until(client, lambda e: e.get("evt") == "arrived" and e.get("id") == 7, timeout_s=10.0)
    assert evts[-1]["evt"] == "arrived"
    print("  OK: nudge completed")

    print("[7/8] Testing sidereal tracking & stop...")
    client.send_line(json.dumps({"id": 8, "cmd": "track", "enabled": True, "rate_az_arcsec": 11.2, "rate_alt_arcsec": -4.8}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 8)[-1]
    assert ack["ok"] is True

    client.send_line(json.dumps({"id": 9, "cmd": "stop", "emergency": False}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 9)[-1]
    assert ack["ok"] is True
    print("  OK: tracking started and stopped")

    print("[8/8] Testing error handling & disabling drivers...")
    client.send_line("{bad json")
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("ok") is False)[-1]
    assert ack["ok"] is False

    client.send_line(json.dumps({"id": 10, "cmd": "enable", "enabled": False}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 10)[-1]
    assert ack["ok"] is True

    # Restore default settle_ms/inv_az
    client.send_line(json.dumps({"id": 11, "cmd": "config", "settle_ms": 300, "inv_az": False}))
    ack = drain_until(client, lambda e: e.get("evt") == "ack" and e.get("id") == 11)[-1]
    assert ack["ok"] is True
    print("  OK: all protocol checks passed!")


def run_interactive(client: Any) -> None:
    print("StarDrive interactive NDJSON shell. Type JSON commands or 'quit'.")
    while True:
        evt = client.read_event(timeout_s=0.05)
        while evt is not None:
            print("<-", json.dumps(evt))
            evt = client.read_event(timeout_s=0.05)
        try:
            line = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if line in ("quit", "exit"):
            break
        if not line:
            continue
        client.send_line(line)
        time.sleep(0.1)
        evt = client.read_event(timeout_s=0.2)
        while evt is not None:
            print("<-", json.dumps(evt))
            evt = client.read_event(timeout_s=0.05)


def main() -> int:
    parser = argparse.ArgumentParser(description="StarDrive NDJSON Serial Protocol Test & Simulator")
    parser.add_argument("--mock", action="store_true", help="Run against in-memory mock simulator (default)")
    parser.add_argument("--port", type=str, default=None, help="Serial port (e.g. COM3 or /dev/ttyUSB0)")
    parser.add_argument("--baud", type=int, default=115200, help="Serial baud rate (default: 115200)")
    parser.add_argument("--interactive", action="store_true", help="Interactive NDJSON shell")
    args = parser.parse_args()

    if args.port:
        client: Any = SerialTransportClient(args.port, baud=args.baud)
    else:
        client = MockStarDrive()

    try:
        if args.interactive:
            run_interactive(client)
        else:
            run_test_suite(client)
    finally:
        if hasattr(client, "close"):
            client.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
