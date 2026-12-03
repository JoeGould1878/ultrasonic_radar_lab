"""The D4 circuit in one place: part values and ESP32-S3 pins.

Imported by hardware/kicad/gen_kicad_sch.py (real KiCad project) and
docs/diagrams/gen_schematic_kicad.py (KiCad-style drawing for the report), so
the two schematics cannot show different values or pins.

Values: every one comes from a calculation in docs/CDIO/DESIGN.txt section 6
(the section is named next to each part). Pins: read from main/app_config.h
(APP_PIN_*), still PROPOSED until D6.

Written by Claude (Anthropic) for Joe Gould, 3 Dec 2026. No code adapted.
"""
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CONFIG_H = os.path.join(ROOT, "main", "app_config.h")

# ref: (value, what it is, DESIGN.txt section with its calculation)
PARTS = {
    "R1": ("1k", "ECHO divider, top, 1 %", "6.2"),
    "R2": ("2k", "ECHO divider, bottom, 1 %", "6.2"),
    "C1": ("470u", "servo bulk capacitor, 16 V electrolytic", "6.5"),
    "C2": ("100n", "ceramic at the servo connector", "6.5"),
    "C3": ("100n", "ceramic at the HC-SR04 connector", "6.5"),
    "J1": ("HC-SR04", "ultrasonic sensor, 5 V version (B4)", "6.1"),
    "J2": ("SG90", "micro servo 9g (B4)", "6.5"),
    "J3": ("Joystick", "module GND/5V/VRX/VRY/SW, run from 3V3", "6.4"),
}

PIN_NAMES = ["APP_PIN_US_TRIG", "APP_PIN_US_ECHO", "APP_PIN_SERVO",
             "APP_PIN_JOY_X", "APP_PIN_JOY_Y", "APP_PIN_JOY_SW"]


def read_pins():
    """{APP_PIN_*: gpio number} from app_config.h; fails loudly if one is missing."""
    pins = {}
    for line in open(CONFIG_H):
        m = re.match(r"\s*#define\s+(APP_PIN_\w+)\s+(\d+)\b", line)
        if m:
            pins[m.group(1)] = int(m.group(2))
    missing = [n for n in PIN_NAMES if n not in pins]
    if missing:
        raise SystemExit(f"app_config.h is missing {missing}")
    return pins


def nets(pins=None):
    """Expected nets: {net name: sorted [(ref, pin)]}. The netlist check compares against this.

    GPIO nets are named after the global label (e.g. GPIO9), which is the U2 pin.
    """
    p = pins or read_pins()
    g = lambda k: f"GPIO{p[k]}"
    return {
        "+5V": sorted([("C1", "1"), ("C2", "1"), ("C3", "1"), ("J1", "1"), ("J2", "2")]),
        "+3V3": sorted([("J3", "2")]),
        "GND": sorted([("C1", "2"), ("C2", "2"), ("C3", "2"), ("J1", "4"), ("J2", "1"),
                       ("J3", "1"), ("R2", "2")]),
        "ECHO_5V": sorted([("J1", "3"), ("R1", "1")]),
        g("APP_PIN_US_ECHO"): sorted([("R1", "2"), ("R2", "1")]),
        g("APP_PIN_US_TRIG"): sorted([("J1", "2")]),
        g("APP_PIN_SERVO"): sorted([("J2", "3")]),
        g("APP_PIN_JOY_X"): sorted([("J3", "3")]),
        g("APP_PIN_JOY_Y"): sorted([("J3", "4")]),
        g("APP_PIN_JOY_SW"): sorted([("J3", "5")]),
    }
