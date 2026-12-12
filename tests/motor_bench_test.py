#!/usr/bin/env python3
"""
StarDrive Hardware Motor Bench Test CLI

Collaudo fisico sul banco dei due motori stepper (Azimuth e Altitudine)
collegati all'ESP32 con firmware StarDrive (NDJSON a 115200 baud).

Modalità supportate:
  - --auto         : Esegue la sequenza automatica (Test 1 Nudge, Test 2 Slew, Test 3 Track)
  - --interactive  : Menu rapido da tastiera per comandi manuali sul banco
  - --mock         : Simulazione software senza hardware collegato
  - --port <PORT>  : Porta seriale esplicita (es. COM3 o /dev/ttyUSB0).
                     Se omessa (senza --mock), tenta il rilevamento automatico.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import time
from typing import Any, Dict, List, Optional

# Allow importing MockStarDrive / SerialTransportClient from sibling script
_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)

from test_serial_protocol import MockStarDrive, SerialTransportClient  # noqa: E402


def autodetect_serial_port() -> Optional[str]:
    """Rileva automaticamente una porta USB seriale probabile per ESP32."""
    try:
        from serial.tools import list_ports  # type: ignore
    except ImportError:
        return None

    ports = list(list_ports.comports())
    if not ports:
        return None

    keywords = ("cp210", "ch340", "ch910", "esp32", "usb serial", "jtag", "silicon labs", "wch")
    for p in ports:
        desc = f"{p.description or ''} {p.manufacturer or ''} {p.hwid or ''}".lower()
        if any(k in desc for k in keywords):
            return p.device

    return ports[0].device


class BenchController:
    def __init__(self, client: Any, is_mock: bool = False) -> None:
        self.client = client
        self.is_mock = is_mock
        self._next_id = 1
        self.drivers_enabled = False
        self.tracking_active = False
        self.original_max_speed: Optional[float] = None
        self.original_accel: Optional[float] = None
        self.current_speed_deg_s: float = 15.0
        self.board_name: str = "unknown"
        self.fw_version: str = "unknown"

    def _id(self) -> int:
        val = self._next_id
        self._next_id += 1
        return val

    def send_cmd(self, payload: Dict[str, Any]) -> int:
        cmd_id = payload.get("id")
        if cmd_id is None:
            cmd_id = self._id()
            payload["id"] = cmd_id
        self.client.send_line(json.dumps(payload))
        return int(cmd_id)

    def wait_for_event(
        self,
        predicate: Any,
        timeout_s: float = 10.0,
        verbose_progress: bool = False,
    ) -> List[Dict[str, Any]]:
        events: List[Dict[str, Any]] = []
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            evt = self.client.read_event(timeout_s=0.25)
            if evt is None:
                continue
            events.append(evt)
            if verbose_progress and evt.get("evt") == "progress":
                rem_az = evt.get("rem_az", 0.0)
                rem_alt = evt.get("rem_alt", 0.0)
                print(f"    [progress] id={evt.get('id')} rem_az={rem_az:+.4f}° rem_alt={rem_alt:+.4f}°")
            if predicate(evt):
                return events
        raise TimeoutError(f"Timeout in attesa evento (ricevuti: {events})")

    def emergency_stop_and_disable(self) -> None:
        """Arresto immediato di emergenza e disabilitazione sicura dei driver."""
        print("\n[SICUREZZA] Invio STOP immediato (emergency: true) e disabilitazione driver...")
        try:
            self.send_cmd({"cmd": "stop", "emergency": True})
            self.wait_for_event(lambda e: e.get("evt") == "ack", timeout_s=2.0)
        except Exception as exc:
            print(f"  Avviso stop: {exc}")
        try:
            self.send_cmd({"cmd": "enable", "enabled": False})
            self.wait_for_event(lambda e: e.get("evt") == "ack", timeout_s=2.0)
            self.drivers_enabled = False
            self.tracking_active = False
        except Exception as exc:
            print(f"  Avviso disable: {exc}")

    def handshake(self) -> None:
        # Svuota eventuale evento hello di boot già presente nel buffer
        boot = self.client.read_event(timeout_s=0.4)
        if boot and boot.get("evt") == "hello":
            print(f"[BOOT] hello: board={boot.get('board')} fw={boot.get('fw')} state={boot.get('state')}")

        cmd_id = self.send_cmd({"cmd": "ping"})
        evts = self.wait_for_event(
            lambda e: e.get("evt") == "hello" and (e.get("id") == cmd_id or "id" not in e),
            timeout_s=3.0,
        )
        hello = evts[-1]
        self.fw_version = str(hello.get("fw", "unknown"))
        self.board_name = str(hello.get("board", "unknown"))
        print(f"[HANDSHAKE] Connesso a {self.board_name} — FW v{self.fw_version} (stato: {hello.get('state')})")

        cfg_id = self.send_cmd({"cmd": "get_config"})
        ack = self.wait_for_event(
            lambda e: e.get("evt") == "ack" and e.get("id") == cfg_id,
            timeout_s=3.0,
        )[-1]
        if ack.get("ok") and "config" in ack:
            cfg = ack["config"]
            self.original_max_speed = float(cfg.get("max_speed_deg_s", 2.0))
            self.original_accel = float(cfg.get("accel_deg_s2", 1.2))
            self.current_speed_deg_s = self.original_max_speed
            print(
                f"[CONFIG] steps/deg AZ={cfg.get('steps_per_deg_az', 0):.3f} | "
                f"ALT={cfg.get('steps_per_deg_alt', 0):.3f} | "
                f"max_speed={self.original_max_speed:.2f} °/s | "
                f"accel={self.original_accel:.2f} °/s² | "
                f"settle={cfg.get('settle_ms')} ms"
            )

    def set_enable(self, enabled: bool) -> bool:
        cmd_id = self.send_cmd({"cmd": "enable", "enabled": enabled})
        ack = self.wait_for_event(
            lambda e: e.get("evt") == "ack" and e.get("id") == cmd_id,
            timeout_s=3.0,
        )[-1]
        if not ack.get("ok"):
            print(f"[ERRORE] enable={enabled} rifiutato: {ack.get('err')}")
            return False
        self.drivers_enabled = enabled
        if not enabled:
            self.tracking_active = False
        print(f"[DRIVER] TMC2209 {'ABILITATI (EN=LOW)' if enabled else 'DISABILITATI (EN=HIGH, motori liberi)'}")
        return True

    def set_motion_profile(self, speed_deg_s: float, accel_deg_s2: Optional[float] = None) -> bool:
        payload: Dict[str, Any] = {"cmd": "config", "max_speed_deg_s": speed_deg_s}
        if accel_deg_s2 is not None:
            payload["accel_deg_s2"] = accel_deg_s2
        cmd_id = self.send_cmd(payload)
        ack = self.wait_for_event(
            lambda e: e.get("evt") == "ack" and e.get("id") == cmd_id,
            timeout_s=3.0,
        )[-1]
        if not ack.get("ok"):
            print(f"[ERRORE] config max_speed_deg_s={speed_deg_s} fallita: {ack.get('err')}")
            return False
        self.current_speed_deg_s = speed_deg_s
        return True

    def restore_motion_profile(self) -> None:
        if self.original_max_speed is not None:
            try:
                self.set_motion_profile(self.original_max_speed, self.original_accel)
            except Exception:
                pass

    def move_and_wait(
        self,
        d_az: float,
        d_alt: float,
        mode: str = "slew",
        label: str = "",
        timeout_s: float = 30.0,
    ) -> None:
        tag = f" [{label}]" if label else ""
        print(f"  -> move_rel{tag}: d_az={d_az:+.2f}°, d_alt={d_alt:+.2f}°, mode={mode}, speed={self.current_speed_deg_s:.2f} °/s")
        cmd_id = self.send_cmd({"cmd": "move_rel", "d_az": d_az, "d_alt": d_alt, "mode": mode})
        evts = self.wait_for_event(
            lambda e: e.get("id") == cmd_id and (
                e.get("evt") == "arrived" or (e.get("evt") == "ack" and e.get("ok") is False)
            ),
            timeout_s=timeout_s,
            verbose_progress=True,
        )
        last = evts[-1]
        if last.get("evt") == "ack" and not last.get("ok"):
            raise RuntimeError(f"move_rel rifiutato: {last.get('err')}")
        print(f"    [arrived] id={cmd_id} state={last.get('state')} settled_ms={last.get('settled_ms')}")

    def stop(self, emergency: bool = False) -> None:
        cmd_id = self.send_cmd({"cmd": "stop", "emergency": emergency})
        ack = self.wait_for_event(
            lambda e: e.get("evt") == "ack" and e.get("id") == cmd_id,
            timeout_s=3.0,
        )[-1]
        self.tracking_active = False
        if ack.get("ok"):
            print(f"[STOP] {'EMERGENZA (immediato)' if emergency else 'Decelerazione controllata'}")
        else:
            print(f"[ERRORE] stop fallito: {ack.get('err')}")

    def set_tracking(self, enabled: bool, rate_az: float = 15.0, rate_alt: float = 5.0) -> bool:
        payload: Dict[str, Any] = {"cmd": "track", "enabled": enabled}
        if enabled:
            payload["rate_az_arcsec"] = rate_az
            payload["rate_alt_arcsec"] = rate_alt
        cmd_id = self.send_cmd(payload)
        ack = self.wait_for_event(
            lambda e: e.get("evt") == "ack" and e.get("id") == cmd_id,
            timeout_s=3.0,
        )[-1]
        if not ack.get("ok"):
            print(f"[ERRORE] track={enabled} rifiutato: {ack.get('err')}")
            return False
        self.tracking_active = enabled
        if enabled:
            print(f"[TRACK] Attivo: rate_az={rate_az:+.1f}\"/s, rate_alt={rate_alt:+.1f}\"/s")
        else:
            print("[TRACK] Fermato")
        return True

    def pause(self, seconds: float) -> None:
        if self.is_mock:
            time.sleep(min(seconds, 0.15))
        else:
            time.sleep(seconds)


def run_auto_suite(bench: BenchController) -> None:
    print("\n=== AVVIO COLLAUDO AUTOMATICO MOTORE (StarDrive) ===")
    try:
        bench.handshake()

        # Verifica ciclo enable/disable iniziale
        print("\n[PRE-CHECK] Verifica sblocco/blocco driver TMC2209...")
        assert bench.set_enable(True), "Impossibile abilitare i driver"
        assert bench.set_enable(False), "Impossibile disabilitare i driver"
        assert bench.set_enable(True), "Impossibile riabilitare i driver"

        # Test 1 — Movimento Piano (15.0 °/s, ampia rotazione visibile)
        print("\n--- TEST 1: Movimento Piano (15.0 °/s, +45° / -45°) ---")
        bench.set_motion_profile(15.0, accel_deg_s2=180.0)
        bench.move_and_wait(45.0, 45.0, mode="slew", label="Avanti +45° AZ/ALT")
        bench.pause(0.5)
        bench.move_and_wait(-45.0, -45.0, mode="slew", label="Ritorno -45° AZ/ALT")

        # Test 2 — Movimento Veloce (90.0 °/s, un quarto di giro/s)
        print("\n--- TEST 2: Movimento Veloce (90.0 °/s, +90° / -90°) ---")
        bench.set_motion_profile(90.0, accel_deg_s2=180.0)
        bench.move_and_wait(90.0, 0.0, mode="slew", label="AZ Avanti +90°")
        bench.pause(1.0)
        bench.move_and_wait(-90.0, 0.0, mode="slew", label="AZ Indietro -90°")
        bench.pause(1.0)
        bench.move_and_wait(0.0, 90.0, mode="slew", label="ALT Avanti +90°")
        bench.pause(1.0)
        bench.move_and_wait(0.0, -90.0, mode="slew", label="ALT Indietro -90°")

        # Test 3 — Inseguimento Siderale (track)
        print("\n--- TEST 3: Inseguimento Siderale (track) per 5s ---")
        bench.set_tracking(True, rate_az=15.0, rate_alt=5.0)
        if bench.is_mock:
            print("  (modalità --mock: attesa abbreviata)")
            time.sleep(0.25)
        else:
            for sec in range(5, 0, -1):
                print(f"  Rotazione continua attiva... {sec}s rimanenti")
                time.sleep(1.0)
        bench.stop(emergency=False)
        bench.set_enable(False)
        bench.restore_motion_profile()

        print("\n=== COLLAUDO AUTOMATICO COMPLETATO CON SUCCESSO ===")
    except KeyboardInterrupt:
        print("\n[INTERRUZIONE] Ctrl+C rilevato durante il collaudo!")
        bench.emergency_stop_and_disable()
        bench.restore_motion_profile()
        sys.exit(130)


def run_interactive_menu(bench: BenchController) -> None:
    bench.handshake()
    speed_slow = 15.0
    speed_fast = 90.0
    step_deg = 90.0
    is_fast = False
    active_axis = "AZ"
    bench.set_motion_profile(speed_slow, accel_deg_s2=180.0)

    def print_menu() -> None:
        spd_label = f"VELOCE ({speed_fast:.1f} °/s)" if is_fast else f"PIANO ({speed_slow:.1f} °/s)"
        en_label = "ABILITATI" if bench.drivers_enabled else "DISABILITATI"
        tr_label = "ON" if bench.tracking_active else "OFF"
        print(
            "\n------------------------------------------------------------\n"
            f" StarDrive Banco Test | {bench.board_name} FW v{bench.fw_version}\n"
            f" Driver EN: {en_label} | Velocità: {spd_label} | Asse: {active_axis} | Track: {tr_label}\n"
            "------------------------------------------------------------\n"
            f"  1 / 2     : Azimuth Avanti / Indietro (+{step_deg:.0f}° / -{step_deg:.0f}°)\n"
            f"  3 / 4     : Altitudine Avanti / Indietro (+{step_deg:.0f}° / -{step_deg:.0f}°)\n"
            "  g         : Giro completo (+360° e ritorno -360°) sull'asse attivo\n"
            "  s         : Commuta velocità PIANO (15.0 °/s) <-> VELOCE (90.0 °/s)\n"
            "  t         : Avvia / Ferma rotazione continua lenta (track)\n"
            "  e         : Abilita / Sblocca motori (EN)\n"
            "  x / INVIO : STOP immediato (emergency: true)\n"
            "  q         : Esci in sicurezza\n"
            "------------------------------------------------------------"
        )

    print_menu()
    try:
        while True:
            raw = input("Comando > ")
            key = raw.strip().lower()

            if key in ("", "x"):
                bench.stop(emergency=True)
            elif key == "1":
                active_axis = "AZ"
                if not bench.drivers_enabled:
                    bench.set_enable(True)
                bench.move_and_wait(step_deg, 0.0, mode="slew", label=f"AZ +{step_deg:.0f}°")
            elif key == "2":
                active_axis = "AZ"
                if not bench.drivers_enabled:
                    bench.set_enable(True)
                bench.move_and_wait(-step_deg, 0.0, mode="slew", label=f"AZ -{step_deg:.0f}°")
            elif key == "3":
                active_axis = "ALT"
                if not bench.drivers_enabled:
                    bench.set_enable(True)
                bench.move_and_wait(0.0, step_deg, mode="slew", label=f"ALT +{step_deg:.0f}°")
            elif key == "4":
                active_axis = "ALT"
                if not bench.drivers_enabled:
                    bench.set_enable(True)
                bench.move_and_wait(0.0, -step_deg, mode="slew", label=f"ALT -{step_deg:.0f}°")
            elif key == "g":
                if not bench.drivers_enabled:
                    bench.set_enable(True)
                if active_axis == "AZ":
                    bench.move_and_wait(360.0, 0.0, mode="slew", label="AZ Giro +360°", timeout_s=60.0)
                    bench.pause(0.5)
                    bench.move_and_wait(-360.0, 0.0, mode="slew", label="AZ Ritorno -360°", timeout_s=60.0)
                else:
                    bench.move_and_wait(0.0, 360.0, mode="slew", label="ALT Giro +360°", timeout_s=60.0)
                    bench.pause(0.5)
                    bench.move_and_wait(0.0, -360.0, mode="slew", label="ALT Ritorno -360°", timeout_s=60.0)
            elif key == "s":
                is_fast = not is_fast
                new_spd = speed_fast if is_fast else speed_slow
                bench.set_motion_profile(new_spd, accel_deg_s2=180.0)
                print(f"[VELOCITA] Impostata su {'VELOCE' if is_fast else 'PIANO'} ({new_spd:.1f} °/s)")
            elif key == "t":
                if bench.tracking_active:
                    bench.set_tracking(False)
                else:
                    if not bench.drivers_enabled:
                        bench.set_enable(True)
                    bench.set_tracking(True, rate_az=15.0, rate_alt=5.0)
            elif key == "e":
                bench.set_enable(not bench.drivers_enabled)
            elif key == "q":
                break
            else:
                print(f"Comando non riconosciuto: '{key}'")
                print_menu()
    except (KeyboardInterrupt, EOFError):
        print("\n[INTERRUZIONE] Uscita dal menu interattivo...")
    finally:
        bench.emergency_stop_and_disable()
        bench.restore_motion_profile()


def main() -> int:
    parser = argparse.ArgumentParser(description="StarDrive Motor Bench Test CLI")
    parser.add_argument("--port", type=str, default=None, help="Porta seriale (es. COM3 o /dev/ttyUSB0)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--mock", action="store_true", help="Usa simulatore software senza hardware")
    mode_group = parser.add_mutually_exclusive_group()
    mode_group.add_argument("--auto", action="store_true", help="Esegue sequenza automatica di collaudo")
    mode_group.add_argument("--interactive", action="store_true", help="Apre menu interattivo da tastiera")
    args = parser.parse_args()

    is_mock = bool(args.mock)
    if is_mock:
        client: Any = MockStarDrive()
        print("[MOCK] Modalità simulazione attiva (nessun hardware collegato).")
    else:
        port = args.port or autodetect_serial_port()
        if not port:
            print(
                "[ERRORE] Nessuna porta seriale ESP32 rilevata.\n"
                "Collega la scheda (su ESP32-S3 N16R8 usa la porta USB-C 'UART'),\n"
                "specifica --port COMx oppure usa --mock per simulare.",
                file=sys.stderr,
            )
            return 1
        print(f"[SERIALE] Apertura porta {port} @ {args.baud} baud...")
        client = SerialTransportClient(port, baud=args.baud)

    bench = BenchController(client, is_mock=is_mock)
    try:
        if args.interactive:
            run_interactive_menu(bench)
        else:
            run_auto_suite(bench)
    finally:
        if hasattr(client, "close"):
            client.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
