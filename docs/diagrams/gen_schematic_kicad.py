"""KiCad-style schematic of the whole build, for the report (PLAN D4, output 1).

    . .venv/bin/activate && python docs/diagrams/gen_schematic_kicad.py
    -> docs/diagrams/schematic-kicad.svg + .png

Drawn to look like a KiCad Eeschema sheet: green wires, dark-red part bodies,
power symbols (+5V, +3V3, GND) instead of drawn rails, reference + value on
every part, junction dots, global labels for the ESP32-S3 pins (no MCU block),
page frame and title block. It is a drawing; the real KiCad project (ERC +
netlist check) is hardware/kicad/. Both read their values and pins from
hardware/kicad/circuit.py (values: DESIGN.txt section 6; pins:
main/app_config.h), so they show the same circuit.

Credit: the look, the colours and the symbol shapes (R, C, polarised C, GND,
power arrow, global label, connector, page frame, title block) are ported from
our MC2 project, ../spectrum_visualiser/docs/diagrams/gen_schematic_kicad.py,
which writes SVG by hand and renders the PNG with Playwright. This one draws the
same shapes with matplotlib (already in requirements.txt, as gen_diagrams.py
here does), which writes both the SVG and the PNG. Circuit and layout are new.

Written by Claude (Anthropic) for Joe Gould, 3 Dec 2026.
"""
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.patches import Circle, Polygon, Rectangle  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "hardware", "kicad"))
import circuit  # noqa: E402

plt.rcParams["svg.fonttype"] = "none"
plt.rcParams["font.family"] = "DejaVu Sans"
plt.rcParams["svg.hashsalt"] = "ultrasonic-radar"

W, H = 1600, 900
WIRE, BODY, FILL, PIN, REF, NOTE, LBL = "#008400", "#840000", "#FFFFC2", "#840000", "#006464", "#0000C2", "#000000"
PT = 0.72  # SVG px -> points at 100 dpi

PINS = circuit.read_pins()
GP = {k: f"GPIO{v}" for k, v in PINS.items()}
VAL = {k: v[0].replace("u", "µ") for k, v in circuit.PARTS.items()}

fig = plt.figure(figsize=(W / 100, H / 100), dpi=100)
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, W)
ax.set_ylim(H, 0)
ax.axis("off")


# ---------------------------------------------------------------- primitives
def text(x, y, s, size=12, color=REF, anchor="start", weight="normal", rot=0):
    ha = {"start": "left", "middle": "center", "end": "right"}[anchor]
    ax.text(x, y, s, fontsize=size * PT, color=color, ha=ha, va="baseline", fontweight=weight, rotation=rot)


def line(x1, y1, x2, y2, color=WIRE, w=1.6):
    ax.plot([x1, x2], [y1, y2], color=color, lw=w * PT, solid_capstyle="round")


def wire(*pts):
    ax.plot([p[0] for p in pts], [p[1] for p in pts], color=WIRE, lw=1.6 * PT,
            solid_capstyle="round", solid_joinstyle="round")


def junction(x, y):
    ax.add_patch(Circle((x, y), 3.2, color=WIRE, zorder=3))


def box(x, y, w, h, fill=FILL, edge=BODY, lw=1.4, dash=False):
    ax.add_patch(Rectangle((x, y), w, h, facecolor=fill, edgecolor=edge, lw=lw * PT,
                           linestyle=(0, (7, 4)) if dash else "-", zorder=2))


def poly(pts, fill="none", edge=BODY, lw=1.4, closed=True):
    ax.add_patch(Polygon(pts, closed=closed, facecolor=fill, edgecolor=edge, lw=lw * PT, zorder=2))


# ---------------------------------------------------------------- symbols (ported from MC2)
def R_v(x, y, ref, val, side="right"):        # pins (x, y-30) (x, y+30)
    line(x, y - 30, x, y - 18, PIN); line(x, y + 18, x, y + 30, PIN)
    box(x - 6, y - 18, 12, 36)
    if side == "right":
        text(x + 12, y - 2, ref); text(x + 12, y + 13, val)
    else:
        text(x - 12, y - 2, ref, anchor="end"); text(x - 12, y + 13, val, anchor="end")


def R_h(x, y, ref, val):                      # pins (x-30, y) (x+30, y)
    line(x - 30, y, x - 18, y, PIN); line(x + 18, y, x + 30, y, PIN)
    box(x - 18, y - 6, 36, 12)
    text(x, y - 12, ref, anchor="middle"); text(x, y + 22, val, anchor="middle")


def C_v(x, y, ref, val, pol=False):           # pins (x, y-20) (x, y+20); + on top
    line(x, y - 20, x, y - 4, PIN); line(x, y + 4, x, y + 20, PIN)
    if pol:
        box(x - 11, y - 6, 22, 3.5, fill="none")
        box(x - 11, y + 2.5, 22, 3.5, fill=BODY)
        text(x - 18, y - 6, "+", 11, BODY, "middle")
    else:
        line(x - 11, y - 4, x + 11, y - 4, BODY, 2.2); line(x - 11, y + 4, x + 11, y + 4, BODY, 2.2)
    text(x + 16, y - 2, ref); text(x + 16, y + 13, val)


def GND(x, y, dirn="down"):
    if dirn == "down":
        line(x, y, x, y + 10, BODY, 1.4)
        poly([(x - 9, y + 10), (x + 9, y + 10), (x, y + 19)])
        text(x, y + 32, "GND", 10, BODY, "middle")
    else:  # left
        line(x, y, x - 10, y, BODY, 1.4)
        poly([(x - 10, y - 9), (x - 10, y + 9), (x - 19, y)])
        text(x - 24, y + 4, "GND", 10, BODY, "end")


def PWR(x, y, name):                          # connection at (x, y), arrow up
    line(x, y, x, y - 12, BODY, 1.4)
    poly([(x - 7, y - 7), (x, y - 15), (x + 7, y - 7)], closed=False)
    text(x, y - 21, name, 10.5, BODY, "middle")


def GLABEL(x, y, name, side="left"):          # pointed end touches the wire at (x, y)
    w = 9 + 7.3 * len(name)
    if side == "right":
        poly([(x, y), (x + 9, y - 9), (x + 9 + w, y - 9), (x + 9 + w, y + 9), (x + 9, y + 9)], fill="#FFFFFF", lw=1.2)
        text(x + 13, y + 4.5, name, 12, LBL)
    else:
        poly([(x, y), (x - 9, y - 9), (x - 9 - w, y - 9), (x - 9 - w, y + 9), (x - 9, y + 9)], fill="#FFFFFF", lw=1.2)
        text(x - 13, y + 4.5, name, 12, LBL, "end")


def CONN(jx, y0, ref, val, names, sub=None):
    """Connector body at x = jx, pin ends at (jx - 20, y0 + 30 i), pin 1 first."""
    n = len(names)
    box(jx, y0 - 15, 64, 30 * n)
    for i, nm in enumerate(names):
        yy = y0 + i * 30
        line(jx - 20, yy, jx, yy, PIN)
        text(jx - 10, yy - 5, str(i + 1), 9.5, "#A90000", "middle")
        text(jx + 6, yy + 4, nm, 11, REF)
    text(jx + 32, y0 - 23, ref, anchor="middle")
    text(jx + 32, y0 + 30 * n + 3, val, anchor="middle")
    if sub:
        text(jx + 32, y0 + 30 * n + 19, sub, 10, NOTE, "middle")


def section(x, y, w, h, title):
    box(x, y, w, h, fill="none", edge=NOTE, lw=1, dash=True)
    text(x + 10, y + 20, title, 13, NOTE, weight="bold")


def notes(x, y, lines_, size=11.5, dy=17):
    for i, s in enumerate(lines_):
        text(x, y + i * dy, s, size, NOTE)


# ---------------------------------------------------------------- page frame
box(0, 0, W, H, fill="#FFFFFF", edge="#FFFFFF")
box(10, 10, W - 20, H - 20, fill="none", lw=1)
box(30, 30, W - 60, H - 60, fill="none", lw=1)
for i in range(6):
    xz = 30 + (W - 60) * (i + 0.5) / 6
    text(xz, 24, str(i + 1), 11, BODY, "middle"); text(xz, H - 15, str(i + 1), 11, BODY, "middle")
    if i:
        xx = 30 + (W - 60) * i / 6
        line(xx, 10, xx, 30, BODY, 1); line(xx, H - 30, xx, H - 10, BODY, 1)
for i, ch in enumerate("ABCD"):
    yz = 30 + (H - 60) * (i + 0.5) / 4
    text(20, yz + 4, ch, 11, BODY, "middle"); text(W - 20, yz + 4, ch, 11, BODY, "middle")
    if i:
        yy = 30 + (H - 60) * i / 4
        line(10, yy, 30, yy, BODY, 1); line(W - 30, yy, W - 10, yy, BODY, 1)

# ---------------------------------------------------------------- HC-SR04 + ECHO divider
section(50, 50, 560, 370, "HC-SR04 (J1, 5 V version) + ECHO divider")
jx = 440
CONN(jx, 150, "J1", VAL["J1"], ["VCC", "TRIG", "ECHO", "GND"])
wire((jx - 20, 150), (395, 150), (395, 120)); PWR(395, 120, "+5V")
wire((jx - 20, 180), (170, 180)); GLABEL(170, 180, GP["APP_PIN_US_TRIG"])
wire((jx - 20, 210), (330, 210)); R_h(300, 210, "R1", VAL["R1"])
text(338, 204, "ECHO_5V", 10.5, LBL)
wire((270, 210), (170, 210)); junction(240, 210); GLABEL(170, 210, GP["APP_PIN_US_ECHO"])
wire((240, 210), (240, 240)); R_v(240, 270, "R2", VAL["R2"]); GND(240, 300)
wire((jx - 20, 240), (395, 240), (395, 270)); GND(395, 270)
PWR(545, 175, "+5V"); C_v(545, 195, "C3", VAL["C3"]); GND(545, 215)
notes(66, 362, ["R1/R2: V(GPIO) = 5 V x 1.915k / 2.915k = 3.29 V (R2 || 45k pull-down); 1.7 mA;",
                "edge ~11 ns with 12 pF = no range cost. 1 % parts: max 3.47 V < 3.6 V.  DESIGN 6.2",
                "TRIG straight from the GPIO (V_OH >= 2.64 V > TTL 2.0 V). C3 at the sensor.  6.3"], 11)

# ---------------------------------------------------------------- SG90 + C1/C2
section(630, 50, 460, 370, "SG90 servo (J2) + bulk capacitor")
jx = 990
CONN(jx, 150, "J2", VAL["J2"], ["GND", "+5V", "PWM"], sub="brown / red / orange")
wire((jx - 20, 150), (945, 150)); GND(945, 150, "left")
wire((jx - 20, 180), (700, 180)); PWR(700, 180, "+5V")
for x, ref, pol in ((770, "C1", True), (860, "C2", False)):
    junction(x, 180); C_v(x, 200, ref, VAL[ref], pol); GND(x, 220)
wire((jx - 20, 210), (930, 210), (930, 300), (720, 300)); GLABEL(720, 300, GP["APP_PIN_SERVO"])
notes(646, 345, ["C1 470µ 16 V + C2 100n at the servo plug, not at the board.",
                 "SG90 peak ~600 mA (Kjell datasheet; 360 mA measured by a",
                 "seller). Dip ~0.3 V on a ~0.5 ohm USB path.  DESIGN 6.5"], 11)

# ---------------------------------------------------------------- joystick
section(1110, 50, 440, 370, "Joystick module (J3) on 3V3")
jx = 1440
CONN(jx, 140, "J3", VAL["J3"], ["GND", "5V", "VRX", "VRY", "SW"])
wire((jx - 20, 140), (1390, 140)); GND(1390, 140, "left")
wire((jx - 20, 170), (1300, 170), (1300, 120)); PWR(1300, 120, "+3V3")
text(1126, 300, "J3's '5V' pin is wired to +3V3, not +5V.", 11, NOTE, weight="bold")
for i, key in enumerate(("APP_PIN_JOY_X", "APP_PIN_JOY_Y", "APP_PIN_JOY_SW")):
    yy = 200 + 30 * i
    wire((jx - 20, yy), (1230, yy)); GLABEL(1230, yy, GP[key])
notes(1126, 345, ["On 3V3 the pot wipers stay <= 3.3 V (5 V would exceed",
                  "the 3.6 V pin limit; the 12 dB ADC reads 0-2.9 V).",
                  "SW: pressed = GND, internal 45k pull-up.  DESIGN 6.4"], 11)

# ---------------------------------------------------------------- pin table
section(50, 440, 560, 420, "ESP32-S3 board (U2) pin use · main/app_config.h, PROPOSED until D6")
rows = [("Net", "U2 pin", "Goes to"), ("+5V", "5V (= PC USB VBUS)", "J1 VCC, J2 red, C1-C3"),
        ("+3V3", "3V3 (board regulator)", "J3 '5V' pin"), ("GND", "GND", "J1, J2, J3, R2, C1-C3"),
        (GP["APP_PIN_US_TRIG"], "output", "J1 TRIG"),
        (GP["APP_PIN_US_ECHO"], "input, pull-down, both edges", "R1 / R2 node"),
        (GP["APP_PIN_SERVO"], "LEDC PWM 50 Hz", "J2 PWM (orange)"),
        (GP["APP_PIN_JOY_X"], "ADC1", "J3 VRX"), (GP["APP_PIN_JOY_Y"], "ADC1", "J3 VRY"),
        (GP["APP_PIN_JOY_SW"], "input, pull-up", "J3 SW")]
for i, r in enumerate(rows):
    yy = 476 + i * 29
    for c, s in zip((64, 160, 400), r):
        text(c, yy + 18, s, 11.5, NOTE, weight="bold" if i == 0 else "normal")
    line(60, yy + 26, 598, yy + 26, NOTE, 0.6)
notes(64, 790, ["Global labels on this sheet are U2 pins; U2's 5V / 3V3 / GND",
                "pins are the power symbols. Freenove ESP32-S3-WROOM board."])

# ---------------------------------------------------------------- parts + values
section(630, 440, 920, 290, "Parts and where each value is calculated (docs/CDIO/DESIGN.txt)")
for i, (ref, (val, what, sec)) in enumerate(circuit.PARTS.items()):
    yy = 492 + i * 26
    text(646, yy, ref, 11.5, NOTE, weight="bold")
    text(690, yy, val.replace("u", "µ"), 11.5, NOTE)
    text(770, yy, what, 11.5, NOTE)
    text(1180, yy, f"section {sec}", 11.5, NOTE)
notes(646, 712, ["Budget: 95-155 mA average per mode, ~700 mA peak at a servo start, +355 mA Wi-Fi TX peaks (X1).  6.7"], 11)

# ---------------------------------------------------------------- title block
bx, by, bw, bh = 1040, 750, 530, 120
box(bx, by, bw, bh, fill="#FFFFFF", lw=1.2)
for yy in (by + 26, by + 52, by + 90):
    line(bx, yy, bx + bw, yy, BODY, 1)
line(bx + 300, by + 52, bx + 300, by + 90, BODY, 1)
text(bx + 8, by + 18, "Ultrasonic sonar · Mini-Challenge 3 (CDIO) · ESP32-S3", 11, BODY)
text(bx + 8, by + 45, "Title: Full schematic (D4)", 13, LBL, weight="bold")
text(bx + 8, by + 76, "Drawn: Joe Gould, with Claude (Anthropic)", 11, BODY)
text(bx + 308, by + 76, "Date: 2026-12-03     Rev: 1", 11, BODY)
text(bx + 8, by + 110, "Size: A4  Sheet: 1/1  Source: docs/diagrams/gen_schematic_kicad.py", 10.5, BODY)
notes(646, 770, ["Drawn in KiCad style for the report; the KiCad project",
                 "(ERC 0 errors, netlist checked net by net) is hardware/kicad/.",
                 "Both read values and pins from hardware/kicad/circuit.py."], 11, 18)

for ext in ("svg", "png"):
    out = os.path.join(HERE, f"schematic-kicad.{ext}")
    fig.savefig(out, facecolor="#FFFFFF", dpi=150 if ext == "png" else 100,
                metadata={"Date": None} if ext == "svg" else None)
    print("wrote", os.path.relpath(out, ROOT))
