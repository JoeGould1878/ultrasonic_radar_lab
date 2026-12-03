"""Generate ultrasonic_radar.kicad_sch + .kicad_pro (PLAN D4, schematic output 2).

    python3 hardware/kicad/gen_kicad_sch.py
    kicad-cli sch erc ultrasonic_radar.kicad_sch            (must be 0 errors)
    kicad-cli sch export netlist ultrasonic_radar.kicad_sch (checked by check_netlist.py)

(kicad-cli on this machine: flatpak run --command=kicad-cli org.kicad.KiCad;
hardware/kicad/README.md has the exact commands.)

Real KiCad parts from KiCad's standard symbol library (Device:R, Device:C,
Device:C_Polarized, Connector_Generic:Conn_01x03/04/05, power:*), embedded in
the file so it opens on any machine. The ESP32-S3 board pins are global labels
(GPIOnn), not an MCU block, and its 5V / 3V3 / GND pins are the power symbols.
Pin positions are read from the library, so every wire ends exactly on a pin.
Values and pins come from circuit.py (values: DESIGN.txt section 6; pins:
main/app_config.h).

File format: KiCad 9 (version 20250114), opens in KiCad 9 and 10.

Credit: the approach (standard-library symbols embedded in a generated
.kicad_sch, pin positions read from the library, global labels for the MCU pins,
PWR_FLAGs, then ERC + a net-by-net netlist check) is from our MC2 project,
../spectrum_visualiser/hardware/kicad/gen_kicad_sch.py. That script reads
KiCad 7's one-line library format with regexes; KiCad 9's library is
multi-line, so this one parses it with kisexpr.py instead. The circuit and the
layout are new.

Written by Claude (Anthropic) for Joe Gould, 3 Dec 2026.
"""
import math
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import circuit  # noqa: E402
import kisexpr as K  # noqa: E402
from kisexpr import Q  # noqa: E402

PROJECT = "ultrasonic_radar"
ROOT = str(uuid.uuid5(uuid.NAMESPACE_URL, f"{PROJECT}/root"))
_n = [0]


def uid():
    _n[0] += 1
    return Q(str(uuid.uuid5(uuid.NAMESPACE_URL, f"{PROJECT}/{_n[0]}")))


def r2(v):
    return round(v * 100) / 100


PINS = circuit.read_pins()
GP = {k: f"GPIO{v}" for k, v in PINS.items()}
VAL = {k: v[0] for k, v in circuit.PARTS.items()}

# ------------------------------------------------------------------ model
symbols, wires, junctions, glabels, llabels, texts, rects = [], [], [], [], [], [], []
used = []
pinpos = {}


def place(lib_id, ref, value, x, y, rot=0, props=None, hide_ref=False):
    if lib_id not in used:
        used.append(lib_id)
    a = math.radians(rot)
    mine = {}
    for (u, num), (px, py) in K.pins(lib_id).items():
        xr = px * math.cos(a) - py * math.sin(a)
        yr = px * math.sin(a) + py * math.cos(a)
        mine[num] = (r2(x + xr), r2(y - yr))
    pinpos[ref] = mine
    symbols.append(dict(lib_id=lib_id, ref=ref, value=value, x=x, y=y, rot=rot,
                        props=props, hide_ref=hide_ref, pins=sorted(mine)))
    return mine


def P(ref, pin):
    return pinpos[ref][str(pin)]


def wire(*pts):
    for a, b in zip(pts, pts[1:]):
        wires.append((a, b))


def junction(pt):
    junctions.append(pt)


def glabel(name, pt, angle, shape):
    glabels.append((name, pt, angle, shape))


def llabel(name, pt, angle=0):
    llabels.append((name, pt, angle))


def text(s, x, y, size=1.27, bold=False):
    texts.append((s, x, y, size, bold))


def rect(x1, y1, x2, y2):
    rects.append((x1, y1, x2, y2))


_pwr = [0]


def power(lib_id, pt, rot=0):
    _pwr[0] += 1
    ref = ("#FLG" if "FLAG" in lib_id else "#PWR") + f"{_pwr[0]:02d}"
    value = lib_id.split(":")[1]
    place(lib_id, ref, value, pt[0], pt[1], rot, hide_ref=True)


def right_of(dx=2.54):
    return lambda s: {"Reference": (s["x"] + dx, s["y"] - 1.27, "left"),
                      "Value": (s["x"] + dx, s["y"] + 1.27, "left")}


def above_below(up, down):
    return lambda s: {"Reference": (s["x"], s["y"] - up, None),
                      "Value": (s["x"], s["y"] + down, None)}


def pin_names(ref, names, dx=2.54):
    for i, nm in enumerate(names, 1):
        x, y = P(ref, i)
        text(nm, x + 5.08 + dx, y + 0.4, 1.0)


# ================================================================= circuit
# --- HC-SR04 (J1) + ECHO divider (R1/R2) + C3
place("Connector_Generic:Conn_01x04", "J1", VAL["J1"], 105.41, 50.8, props=above_below(5.08, 8.89))
pin_names("J1", ["VCC", "TRIG", "ECHO", "GND"])
wire(P("J1", 1), (96.52, 48.26), (96.52, 43.18))
power("power:+5V", (96.52, 43.18))
wire(P("J1", 4), (96.52, 55.88), (96.52, 60.96))
power("power:GND", (96.52, 60.96))
wire(P("J1", 2), (68.58, 50.8), (68.58, 45.72), (58.42, 45.72))
glabel(GP["APP_PIN_US_TRIG"], (58.42, 45.72), 180, "input")
place("Device:R", "R1", VAL["R1"], 86.36, 53.34, rot=270, props=above_below(2.54, 3.81))
wire(P("J1", 3), P("R1", 1))
llabel("ECHO_5V", (91.44, 53.34))
N_ECHO = (76.2, 53.34)
wire(P("R1", 2), N_ECHO)
place("Device:R", "R2", VAL["R2"], 76.2, 59.69, props=right_of())
wire(N_ECHO, P("R2", 1))
power("power:GND", P("R2", 2))
wire(N_ECHO, (58.42, 53.34))
junction(N_ECHO)
glabel(GP["APP_PIN_US_ECHO"], (58.42, 53.34), 180, "output")
place("Device:C", "C3", VAL["C3"], 116.84, 52.07, props=right_of())
power("power:+5V", P("C3", 1))
power("power:GND", P("C3", 2))

# --- SG90 (J2) + C1 bulk + C2
place("Connector_Generic:Conn_01x03", "J2", VAL["J2"], 190.5, 50.8, props=above_below(5.08, 6.35))
pin_names("J2", ["GND (brown)", "+5V (red)", "PWM (orange)"])
wire(P("J2", 1), (181.61, 48.26))
power("power:GND", (181.61, 48.26), rot=270)
wire(P("J2", 2), (149.86, 50.8))
power("power:+5V", (149.86, 50.8))
place("Device:C_Polarized", "C1", VAL["C1"], 154.94, 54.61, props=right_of())
place("Device:C", "C2", VAL["C2"], 167.64, 54.61, props=right_of())
for c in ("C1", "C2"):
    junction(P(c, 1))
    power("power:GND", P(c, 2))
wire(P("J2", 3), (175.26, 53.34), (175.26, 68.58), (144.78, 68.58))
glabel(GP["APP_PIN_SERVO"], (144.78, 68.58), 180, "input")

# --- Joystick module (J3) on 3V3
place("Connector_Generic:Conn_01x05", "J3", VAL["J3"], 276.86, 50.8, props=above_below(7.62, 8.89))
pin_names("J3", ["GND", "5V pin", "VRX", "VRY", "SW"], dx=1.27)
wire(P("J3", 1), (264.16, 45.72))
power("power:GND", (264.16, 45.72), rot=270)
wire(P("J3", 2), (256.54, 48.26), (256.54, 40.64))
power("power:+3V3", (256.54, 40.64))
for pin, key in ((3, "APP_PIN_JOY_X"), (4, "APP_PIN_JOY_Y"), (5, "APP_PIN_JOY_SW")):
    x, y = P("J3", pin)
    wire((x, y), (238.76, y))
    glabel(GP[key], (238.76, y), 180, "output")

# --- board supply: the ESP32-S3 board's 5V / 3V3 / GND pins drive these nets
for x, lib in ((30.48, "power:+5V"), (45.72, "power:+3V3")):
    power(lib, (x, 116.84))
    wire((x, 116.84), (x, 121.92))
    power("power:PWR_FLAG", (x, 121.92), rot=180)
power("power:GND", (60.96, 124.46))
wire((60.96, 124.46), (60.96, 119.38))
power("power:PWR_FLAG", (60.96, 119.38))

# ================================================================= annotation
rect(20.32, 30.48, 125.73, 81.28)
text("HC-SR04 (J1, 5 V version) + ECHO divider", 21.59, 34.29, 1.5, True)
text("V(GPIO) = 5 x 1.915k / 2.915k = 3.29 V (R2 || 45k pull-down). 1 % parts. DESIGN 6.2", 21.59, 74.93, 1.1)
text("TRIG straight from GPIO (V_OH >= 2.64 V > TTL 2.0 V). C3 at the sensor. DESIGN 6.3", 21.59, 77.47, 1.1)
rect(130.81, 30.48, 214.63, 81.28)
text("SG90 servo (J2) + bulk capacitor", 132.08, 34.29, 1.5, True)
text("C1 470u 16 V + C2 100n at the servo plug, not at the board.", 132.08, 74.93, 1.1)
text("Servo peak ~600 mA (Kjell datasheet), avg 26 mA in SWEEP. DESIGN 6.5", 132.08, 77.47, 1.1)
rect(219.71, 30.48, 284.48, 81.28)
text("Joystick module (J3) on 3V3", 220.98, 34.29, 1.5, True)
text("Its '5V' pin goes to +3V3: wipers stay <= 3.3 V", 220.98, 72.39, 1.1)
text("(5 V would exceed the 3.6 V pin limit). SW: pressed", 220.98, 74.93, 1.1)
text("= GND, GPIO internal pull-up 45k. DESIGN 6.4", 220.98, 77.47, 1.1)
rect(20.32, 99.06, 87.63, 137.16)
text("ESP32-S3 board (U2) power pins", 21.59, 102.87, 1.5, True)
text("+5V = board 5V pin = PC USB VBUS (500 mA port).", 21.59, 130.81, 1.1)
text("+3V3 = board 3V3 regulator output. All GND one net.", 21.59, 133.35, 1.1)
rect(92.71, 99.06, 165.1, 152.4)
text("U2 pin use (main/app_config.h, PROPOSED until D6)", 93.98, 102.87, 1.5, True)
rows = [("Net", "U2 pin", "Goes to"), ("+5V", "5V (USB)", "J1 VCC, J2 red, C1-C3"),
        ("+3V3", "3V3", "J3 '5V' pin"), ("GND", "GND", "J1, J2, J3, R2, C1-C3"),
        (GP["APP_PIN_US_TRIG"], f"{GP['APP_PIN_US_TRIG']} out", "J1 TRIG"),
        (GP["APP_PIN_US_ECHO"], f"{GP['APP_PIN_US_ECHO']} in, pull-down", "R1/R2 node"),
        (GP["APP_PIN_SERVO"], f"{GP['APP_PIN_SERVO']} LEDC 50 Hz", "J2 PWM"),
        (GP["APP_PIN_JOY_X"], f"{GP['APP_PIN_JOY_X']} ADC1", "J3 VRX"),
        (GP["APP_PIN_JOY_Y"], f"{GP['APP_PIN_JOY_Y']} ADC1", "J3 VRY"),
        (GP["APP_PIN_JOY_SW"], f"{GP['APP_PIN_JOY_SW']} in, pull-up", "J3 SW")]
for i, r in enumerate(rows):
    yy = 107.95 + i * 4.06
    for x, s in zip((93.98, 107.95, 133.35), r):
        text(s, x, yy, 1.1, i == 0)
rect(170.18, 99.06, 284.48, 152.4)
text("Notes", 171.45, 102.87, 1.5, True)
for i, s in enumerate([
        "1. Every value has its calculation in docs/CDIO/DESIGN.txt section 6.",
        "2. C1 is polarised: + to +5V. 16 V rating (rail max 5.25 V).",
        "3. 5 V dip at a servo start ~0.3 V (600 mA x ~0.5 ohm USB path):",
        "   SPICE in sim/spice/servo_supply.cir; B1 checks for brown-out.",
        "4. Wi-Fi (X1) adds up to 355 mA peaks on the same 5 V (WROOM-1 Table 6-4).",
        "5. Global labels GPIOnn are the ESP32-S3 board pins (no MCU symbol).",
        "6. Kit checked 3 Dec 2026 (B4): HC-SR04 5 V, SG90, joystick module."]):
    text(s, 171.45, 107.95 + i * 4.06, 1.1)

# ================================================================= write
def eff(size=1.27, bold=False, justify=None, hide=False):
    e = ["effects", ["font", ["size", str(size), str(size)]] + ([["bold", "yes"]] if bold else [])]
    if justify:
        e.append(["justify", justify])
    if hide:
        e.append(["hide", "yes"])
    return e


def at(x, y, a=0):
    return ["at", str(r2(x)), str(r2(y)), str(a)]


doc = ["kicad_sch", ["version", "20250114"], ["generator", Q("eeschema")],
       ["generator_version", Q("9.0")], ["uuid", Q(ROOT)], ["paper", Q("A4")],
       ["title_block", ["title", Q("Ultrasonic sonar - full schematic (D4)")],
        ["date", Q("2026-12-03")], ["rev", Q("1")],
        ["company", Q("Mini-Challenge 3 (CDIO) - Joe Gould")],
        ["comment", "1", Q("HC-SR04 + divider, SG90 + bulk cap, joystick on 3V3")],
        ["comment", "2", Q("Generated by hardware/kicad/gen_kicad_sch.py (Claude, Anthropic)")]],
       ["lib_symbols"] + [K.embedded(l) for l in used]]
for (x, y) in junctions:
    doc.append(["junction", at(x, y)[:3], ["diameter", "0"], ["color", "0", "0", "0", "0"], ["uuid", uid()]])
for (a, b) in wires:
    doc.append(["wire", ["pts", ["xy", str(a[0]), str(a[1])], ["xy", str(b[0]), str(b[1])]],
                ["stroke", ["width", "0"], ["type", "default"]], ["uuid", uid()]])
for (x1, y1, x2, y2) in rects:
    doc.append(["rectangle", ["start", str(x1), str(y1)], ["end", str(x2), str(y2)],
                ["stroke", ["width", "0"], ["type", "dash"]], ["fill", ["type", "none"]], ["uuid", uid()]])
for (s, x, y, size, bold) in texts:
    doc.append(["text", Q(s), ["exclude_from_sim", "no"], at(x, y), eff(size, bold, "left"), ["uuid", uid()]])
for (name, (x, y), ang) in llabels:
    doc.append(["label", Q(name), at(x, y, ang), eff(justify="left bottom"), ["uuid", uid()]])
for (name, (x, y), ang, shape) in glabels:
    j = "left" if ang == 0 else "right"
    doc.append(["global_label", Q(name), ["shape", shape], at(x, y, ang), ["fields_autoplaced", "yes"],
                eff(justify=j), ["uuid", uid()],
                ["property", Q("Intersheetrefs"), Q("${INTERSHEET_REFS}"), at(x, y), eff(justify=j, hide=True)]])
for s in symbols:
    is_pwr = s["lib_id"].startswith("power:")
    sym = ["symbol", ["lib_id", Q(s["lib_id"])], at(s["x"], s["y"], s["rot"]), ["unit", "1"],
           ["exclude_from_sim", "no"], ["in_bom", "no" if is_pwr else "yes"],
           ["on_board", "no" if is_pwr else "yes"], ["dnp", "no"], ["uuid", uid()]]
    if is_pwr:
        x, y, rot = s["x"], s["y"], s["rot"]
        off = {0: (0, -3.81), 180: (0, 3.81), 270: (-6.35, 0), 90: (6.35, 0)}[rot]
        if "GND" in s["lib_id"] and rot == 0:
            off = (0, 3.81)
        if "FLAG" in s["lib_id"]:
            off = (0, -3.81) if rot == 0 else (0, 3.81)
        pp = {"Reference": (x, y + 6.35, None), "Value": (x + off[0], y + off[1], None)}
    else:
        pp = s["props"](s)
    for k in ("Reference", "Value"):
        x, y, j = pp[k]
        val = s["ref"] if k == "Reference" else s["value"]
        ang = 90 if (not is_pwr and s["rot"] in (90, 270)) else 0  # read horizontally
        sym.append(["property", Q(k), Q(val), at(x, y, ang),
                    eff(justify=j, hide=(k == "Reference" and s["hide_ref"]))])
    for k, v in (("Footprint", ""), ("Datasheet", "~"), ("Description", "")):
        sym.append(["property", Q(k), Q(v), at(s["x"], s["y"]), eff(hide=True)])
    for n in s["pins"]:
        sym.append(["pin", Q(n), ["uuid", uid()]])
    sym.append(["instances", ["project", Q(PROJECT), ["path", Q("/" + ROOT),
                                                     ["reference", Q(s["ref"])], ["unit", "1"]]]])
    doc.append(sym)
doc.append(["sheet_instances", ["path", Q("/"), ["page", Q("1")]]])
doc.append(["embedded_fonts", "no"])

with open(os.path.join(HERE, f"{PROJECT}.kicad_sch"), "w") as f:
    f.write(K.dump(doc) + "\n")
pro = os.path.join(HERE, f"{PROJECT}.kicad_pro")
if not os.path.exists(pro):
    with open(pro, "w") as f:
        f.write('{\n  "meta": {\n    "filename": "%s.kicad_pro",\n    "version": 1\n  }\n}\n' % PROJECT)
print(f"wrote {PROJECT}.kicad_sch: {len(symbols)} symbols, {len(wires)} wires")
