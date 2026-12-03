"""Circuit simulation for D4 (PLAN D4d; DESIGN.txt 6.9; REFLECTIONS Q4).

    . .venv/bin/activate && python sim/spice/run_spice.py      (needs ngspice on PATH)

Runs the two ngspice netlists next to this file, one case per run, changing one
.param at a time, and writes to docs/evidence/sim/:
  spice_summary.txt      question -> method -> result -> assumptions -> hardware check
  spice_results.csv      one row per case (every number in the summary)
  spice_echo_edges.png   Q1: GPIO 9 voltage and edges
  spice_servo_step.png   Q2: 5 V rail at a 2 deg step, C1 none / 470 / 1000 uF
  spice_servo_cases.png  Q2: lowest 5 V and 3V3 in every case
  spice_plugin.png       Q2: current from the PC when the USB cable is plugged in

Questions:
  Q1 (echo_divider.cir) Is GPIO 9 <= 3.3 V (always < 3.6 V) with R1 1k / R2 2k,
     and how slow is the edge: does the divider cost range resolution?
  Q2 (servo_supply.cir) How far does the board's 5 V dip when the SG90 starts,
     with and without C1, and how close is that to a brown-out?
Assumptions: in each .cir header (every ASSUMED value), and in spice_summary.txt.
Hardware must confirm: B2 (meter on ECHO at GPIO 9), B1 (brown-out log and the
5V pin during moves), T-POWER (current per mode).

Servo move times come from main/app_config.h (sim/appcfg.py), so a change to
the step or the servo speed changes the evidence:
  2 deg step     = APP_SWEEP_STEP_DEG x APP_SERVO_SPEED_MS_PER_DEG
  start-up move  = 90 deg (from an end stop to APP_SERVO_PARK_DEG, the worst case)

Written by Claude (Anthropic) for Joe Gould, 3 Dec 2026. No code adapted.
"""
from __future__ import annotations

import csv
import math
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from appcfg import EVIDENCE_SIM, parse_config  # noqa: E402

# categorical order (fixed): slot 1 blue, 2 orange, 3 aqua, 4 yellow
COL = ["#257de0", "#f47230", "#00b894", "#f2a600"]
INK, GRID, REF = "#1f1f1f", "#d9d9d9", "#6b6b6b"
plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 10, "axes.edgecolor": REF,
                     "axes.labelcolor": INK, "xtick.color": REF, "ytick.color": REF,
                     "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.6,
                     "axes.spines.top": False, "axes.spines.right": False, "lines.linewidth": 2})

VIH, VIL, VPIN_MAX, VMID = 2.475, 0.825, 3.6, 1.65   # WROOM-1 v1.8 Table 6-3 at VDD 3.3 V
BROWNOUT = 2.44                                      # sdkconfig level 7 (ESP-IDF Kconfig)
C_SOUND = 343.0                                      # m/s at 20 C


def run(cir: str, params: dict, tstop: str | None = None) -> np.ndarray:
    """Run one case of a netlist with some .param values replaced; return the wrdata columns."""
    text = (HERE / cir).read_text()
    for k, v in params.items():
        text, n = re.subn(rf"^\.param {k}=\S+$", f".param {k}={v}", text, flags=re.M)
        if n != 1:
            sys.exit(f"{cir}: no .param {k}")
    if tstop:
        text = re.sub(r"^tran 1u 40m 0 2u uic$", f"tran 1u {tstop} 0 2u uic", text, flags=re.M)
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / cir).write_text(text)
        r = subprocess.run(["ngspice", "-b", cir], cwd=d, capture_output=True, text=True)
        out = Path(d) / cir.replace(".cir", ".txt")
        if r.returncode or not out.exists() or "rror" in r.stdout + r.stderr:
            sys.exit(f"ngspice failed on {cir} {params}:\n{r.stdout[-2000:]}\n{r.stderr[-2000:]}")
        return np.loadtxt(out, skiprows=1)


def cross(t, v, level, rising, after=0.0):
    """First time v crosses level (linear interpolation), after time `after`."""
    s = (v >= level) if rising else (v <= level)
    idx = np.where((t > after) & s)[0]
    i = idx[0]
    return t[i - 1] + (level - v[i - 1]) * (t[i] - t[i - 1]) / (v[i] - v[i - 1])


# ======================================================================= Q1
ECHO_CASES = [  # (name, params changed from the .cir defaults, what it tests)
    ("nominal", {}, "5.0 V, 1k/2k, pull-down on, 12 pF, 100 ns sensor edge"),
    ("no pull-down", {"RPD": "1e12"}, "internal pull-down off"),
    ("1% high", {"VECHO": "5.25", "R1V": "990", "R2V": "2020"}, "USB max 5.25 V, R1 -1 %, R2 +1 %"),
    ("1% low", {"VECHO": "4.5", "R1V": "1010", "R2V": "1980"}, "rail sagged to 4.5 V, R1 +1 %, R2 -1 %"),
    ("5% high", {"VECHO": "5.25", "R1V": "950", "R2V": "2100"}, "5 % resistors at 5.25 V"),
    ("stray 0 pF", {"CSTRAY": "0"}, "pin capacitance only (2 pF)"),
    ("stray 50 pF", {"CSTRAY": "50p"}, "long jumper / cable"),
    ("stray 100 pF", {"CSTRAY": "100p"}, "1 m of cable to the sensor"),
    ("sensor edge 10 ns", {"TR": "10n"}, "fast sensor output"),
    ("sensor edge 1 us", {"TR": "1u"}, "slow sensor output"),
]


def echo_case(params):
    d = run("echo_divider.cir", params)
    t, src, gpio = d[:, 0], d[:, 1], d[:, 3]
    vecho = float(params.get("VECHO", 5.0))
    t_src_r, t_src_f = cross(t, src, vecho / 2, True), cross(t, src, vecho / 2, False, 5e-6)
    t_r_mid, t_f_mid = cross(t, gpio, VMID, True), cross(t, gpio, VMID, False, 5e-6)
    t_r_vih, t_f_vil = cross(t, gpio, VIH, True), cross(t, gpio, VIL, False, 5e-6)
    i10, i90 = cross(t, gpio, 0.1 * gpio.max(), True), cross(t, gpio, 0.9 * gpio.max(), True)
    width_err = (t_f_mid - t_r_mid) - (t_src_f - t_src_r)
    return dict(vmax=gpio.max(), rise_10_90_ns=(i90 - i10) * 1e9,
                delay_vih_ns=(t_r_vih - t_src_r) * 1e9, delay_vil_ns=(t_f_vil - t_src_f) * 1e9,
                width_err_ns=width_err * 1e9, range_err_mm=width_err * C_SOUND / 2 * 1e3), (t, src, gpio)


# ======================================================================= Q2
def servo_cases(cfg):
    step_ms = cfg["APP_SWEEP_STEP_DEG"] * cfg["APP_SERVO_SPEED_MS_PER_DEG"]
    park_ms = 90 * cfg["APP_SERVO_SPEED_MS_PER_DEG"]
    s, p = f"{step_ms:g}m", f"{park_ms:g}m"
    long_stop = f"{20 + park_ms + 20:g}m"
    cases = []
    for c in ("none", "470u", "1000u"):
        cases.append((f"step, C1 {c}", {"TON": s, "C1V": "1p" if c == "none" else c,
                                         "ESR1": "0.1" if c == "1000u" else "0.15"}, None,
                      f"{cfg['APP_SWEEP_STEP_DEG']:g} deg step ({step_ms:g} ms drive)"))
    for c in ("none", "470u"):
        cases.append((f"step, C1 {c}, no board cap", {"TON": s, "CBRD": "1p", "C1V": "1p" if c == "none" else c},
                      None, "first model: the board's own 5 V input capacitor left out"))
    for r in ("0.25", "1.0"):
        cases.append((f"step, Rsrc {r}", {"TON": s, "RSRC": r}, None, f"USB path {r} ohm, C1 470u"))
    for c in ("none", "470u"):
        cases.append((f"start-up move, C1 {c}", {"TON": p, "C1V": "1p" if c == "none" else c}, long_stop,
                      f"90 deg move at start-up ({park_ms:g} ms)"))
    cases.append(("stall 100 ms", {"TON": "100m", "CM": "1"}, "140m", "end stop: motor never turns, C1 470u"))
    cases.append(("step + Wi-Fi, 4.75 V port", {"TON": s, "VUSB": "4.75", "RWIFI": f"{4.75/0.355:.2f}"}, None,
                  "worst case X1: low port, 355 mA TX burst at the same time"))
    cases.append(("step + Wi-Fi, 4.75 V, LDO 0.2 V", {"TON": s, "VUSB": "4.75", "RWIFI": f"{4.75/0.355:.2f}",
                                                       "DROP": "0.2"}, None, "same with a low-dropout regulator"))
    cases.append(("stall + Wi-Fi, 4.75 V port", {"TON": "100m", "CM": "1", "VUSB": "4.75",
                                                   "RWIFI": f"{4.75/0.355:.2f}"}, "140m",
                  "worst of all: stall + TX on a 4.75 V port"))
    return cases


def servo_case(params, tstop):
    d = run("servo_supply.cir", params, tstop)
    t, v5, vs, v33, iusb, im = (d[:, i] for i in range(6))
    iusb = -iusb  # ngspice: source branch current is negative when it delivers
    w = t > 19e-3  # after the plug-in has settled, before the move at 20 ms
    before = v5[(t > 18e-3) & (t < 19.9e-3)].mean()
    return dict(v5_before=before, v5_min=v5[w].min(), v5_max=v5[w].max(), v5_plugin_max=v5[t < 5e-3].max(),
                t_min_ms=(t[w][np.argmin(v5[w])] - 20e-3) * 1e3, dip=before - v5[w].min(), vs_min=vs[w].min(),
                v33_min=v33[w].min(), i_motor_peak=im.max(), i_usb_peak_move=iusb[w].max(),
                i_usb_plugin_peak=iusb[t < 5e-3].max(),
                v5_min_fast=v5[(t > 20e-3) & (t < 20.2e-3)].min()), (t, v5, vs, v33, iusb, im)


# ======================================================================= main
def main():
    if not shutil.which("ngspice"):
        sys.exit("ngspice not on PATH (sudo apt install ngspice)")
    ver = subprocess.run(["ngspice", "--version"], capture_output=True, text=True).stdout
    ver = re.search(r"ngspice-[\d.]+", ver).group(0)
    cfg = parse_config(needed=["APP_SWEEP_STEP_DEG", "APP_SERVO_SPEED_MS_PER_DEG", "APP_SERVO_PARK_DEG"])
    EVIDENCE_SIM.mkdir(parents=True, exist_ok=True)
    rows, echo_res, echo_wave, servo_res, servo_wave = [], {}, {}, {}, {}

    for name, prm, what in ECHO_CASES:
        r, w = echo_case(prm)
        echo_res[name], echo_wave[name] = r, w
        rows.append(dict(question="Q1 echo", case=name, what=what, **{k: f"{v:.4g}" for k, v in r.items()}))
    for name, prm, tstop, what in servo_cases(cfg):
        r, w = servo_case(prm, tstop)
        servo_res[name], servo_wave[name] = r, w
        rows.append(dict(question="Q2 servo", case=name, what=what, **{k: f"{v:.4g}" for k, v in r.items()}))

    keys = ["question", "case", "what"] + sorted({k for r in rows for k in r} - {"question", "case", "what"})
    with open(EVIDENCE_SIM / "spice_results.csv", "w", newline="") as f:
        wr = csv.DictWriter(f, keys)
        wr.writeheader()
        wr.writerows(rows)

    plot_echo(echo_wave)
    plot_step(servo_wave, servo_res)
    plot_cases(servo_res)
    plot_plugin(servo_wave, servo_res)
    write_summary(ver, cfg, echo_res, servo_res)
    for n in ("spice_summary.txt", "spice_results.csv", "spice_echo_edges.png", "spice_servo_step.png",
              "spice_servo_cases.png", "spice_plugin.png"):
        print("wrote docs/evidence/sim/" + n)


def save(fig, name):
    fig.savefig(EVIDENCE_SIM / name, dpi=130, facecolor="white")
    plt.close(fig)


def plot_echo(W):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2), sharey=True)
    sel = [("nominal", COL[0], "-"), ("stray 100 pF", COL[1], "--"), ("sensor edge 1 us", COL[2], ":")]
    def start(name, rising):  # when this case's sensor edge starts (each case has its own TR)
        t, src, _ = W[name]
        return 2e-6 if rising else t[np.where((t > 5e-6) & (src < src.max() - 1e-3))[0][0]]

    for ax, (rising, title) in zip(axs, ((True, "rising edge"), (False, "falling edge"))):
        t, src, _ = W["nominal"]
        t0 = start("nominal", rising)
        m = (t > t0 - 0.2e-6) & (t < t0 + 1.4e-6)
        ax.plot((t[m] - t0) * 1e9, src[m], color=REF, lw=1.2, label="sensor ECHO (5 V), nominal")
        for name, c, ls in sel:
            t, _, g = W[name]
            t0 = start(name, rising)
            m = (t > t0 - 0.2e-6) & (t < t0 + 1.4e-6)
            ax.plot((t[m] - t0) * 1e9, g[m], color=c, ls=ls, label=f"GPIO 9, {name}")
        for lvl, lab in ((VPIN_MAX, "3.6 V pin limit"), (VIH, "V_IH 2.475 V"), (VIL, "V_IL 0.825 V")):
            ax.axhline(lvl, color=REF, lw=0.8, ls="-.")
            ax.text(1180, lvl + 0.06, lab, color=INK, fontsize=8, ha="right")
        ax.set_title(title, color=INK)
        ax.set_xlabel("ns from the sensor's edge starting")
    axs[0].set_ylabel("V")
    h, lab = axs[0].get_legend_handles_labels()
    fig.legend(h, lab, loc="lower center", ncol=4, fontsize=8, frameon=False)
    fig.suptitle("Q1  ECHO through R1 1k / R2 2k: GPIO 9 stays under 3.6 V; the pulse width changes "
                 "by under 25 ns in every case", color=INK, fontsize=10.5)
    fig.tight_layout(rect=(0, 0.07, 1, 1))
    save(fig, "spice_echo_edges.png")


def plot_step(W, R):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.4))
    names = [("step, C1 none", "no C1", COL[0], "-"), ("step, C1 470u", "C1 470 uF", COL[1], "--"),
             ("step, C1 1000u", "C1 1000 uF", COL[2], ":"),
             ("step, C1 none, no board cap", "no C1 and no board cap (first model)", COL[3], "-.")]
    for ax, (a, b, title) in zip(axs, ((19.5e-3, 30e-3, "whole 2 deg step (driver on 0-4 ms)"),
                                      (23.95e-3, 24.06e-3, "zoom: the driver switching off at 4 ms"))):
        for name, lab, c, ls in names:
            t, v5 = W[name][0], W[name][1]
            m = (t > a) & (t < b)
            ax.plot((t[m] - 20e-3) * 1e3, v5[m], color=c, ls=ls,
                    label=f"{lab}: {R[name]['v5_min']:.2f}-{R[name]['v5_max']:.2f} V")
        ax.set_title(title, color=INK)
        ax.set_xlabel("ms after the servo starts")
    axs[0].set_ylabel("board 5V pin (V)")
    axs[1].legend(fontsize=8, frameon=False, loc="upper right")
    fig.suptitle("Q2  5 V rail at a servo step (5.0 V port, 0.5 ohm USB path): ~0.25 V I x R dip with any "
                 "capacitor; ringing only when there is none", color=INK, fontsize=10)
    fig.tight_layout()
    save(fig, "spice_servo_step.png")


def plot_cases(R):
    names = list(R)
    fig, ax = plt.subplots(figsize=(11, 5))
    y = np.arange(len(names))
    ax.barh(y + 0.2, [R[n]["v5_min"] for n in names], 0.38, color=COL[0], label="lowest 5V pin")
    ax.barh(y - 0.2, [R[n]["v33_min"] for n in names], 0.38, color=COL[1], label="lowest 3V3 (regulator model)")
    for i, n in enumerate(names):
        ax.text(R[n]["v5_min"] + 0.03, i + 0.2, f"{R[n]['v5_min']:.2f}", va="center", fontsize=8, color=INK)
        ax.text(R[n]["v33_min"] + 0.03, i - 0.2, f"{R[n]['v33_min']:.2f}", va="center", fontsize=8, color=INK)
    for x, lab in ((BROWNOUT, "brown-out 2.44 V"), (4.4, "AMS1117 needs 4.4 V in")):
        ax.axvline(x, color=REF, ls="-.", lw=0.9)
        ax.text(x + 0.03, -0.75, lab, fontsize=8, color=INK)
    ax.set_yticks(y, names)
    ax.set_xlim(0, 5.6)
    ax.set_xlabel("V")
    ax.grid(axis="y", visible=False)
    ax.set_ylim(len(names) - 0.4, -1.0)
    fig.legend(loc="lower center", ncol=2, fontsize=8, frameon=False)
    ax.set_title("Q2  lowest rail voltage in each case: no case gets near a brown-out", color=INK)
    fig.tight_layout(rect=(0, 0.05, 1, 1))
    save(fig, "spice_servo_cases.png")


def plot_plugin(W, R):
    fig, ax = plt.subplots(figsize=(8, 4))
    for (name, lab), c, ls in zip((("step, C1 none", "board cap only, no C1"), ("step, C1 470u", "C1 470 uF"),
                                   ("step, C1 1000u", "C1 1000 uF")), COL, ("-", "--", ":")):
        t, iusb = W[name][0], W[name][4]
        m = t < 3e-3
        ax.plot(t[m] * 1e3, iusb[m], color=c, ls=ls, label=f"{lab}: peak {R[name]['i_usb_plugin_peak']:.1f} A")
    ax.set_xlabel("ms after the USB cable is plugged in")
    ax.set_ylabel("current from the PC (A)")
    ax.legend(fontsize=8, frameon=False)
    ax.set_title("Q2  plug-in inrush: C1 is charged through the cable (0.5 ohm)", color=INK)
    fig.tight_layout()
    save(fig, "spice_plugin.png")


def write_summary(ver, cfg, E, S):
    n, s = E["nominal"], S
    L = []
    a = L.append
    a("D4d CIRCUIT SIMULATION (ngspice), generated by sim/spice/run_spice.py")
    a(f"Simulator: {ver} (batch). Netlists: sim/spice/echo_divider.cir, sim/spice/servo_supply.cir.")
    a(f"From main/app_config.h: APP_SWEEP_STEP_DEG {cfg['APP_SWEEP_STEP_DEG']:g}, "
      f"APP_SERVO_SPEED_MS_PER_DEG {cfg['APP_SERVO_SPEED_MS_PER_DEG']:g}, APP_SERVO_PARK_DEG {cfg['APP_SERVO_PARK_DEG']:g}.")
    a("Every number below is in spice_results.csv. Nothing here is measured.")
    a("")
    a("Q1  ECHO DIVIDER (R1 1k / R2 2k, GPIO 9)")
    a("Question: is GPIO 9 <= 3.3 V (always < 3.6 V), and does the divider slow the edge enough to cost range?")
    a("Method: transient of the 5 V ECHO pulse through RS 50 ohm, R1, R2 || 45k pull-down, 2 pF pin + stray C;")
    a("        one parameter changed per case. Edge delay = from the sensor's 50 % point to V_IH (rise) / V_IL (fall);")
    a("        width error = GPIO pulse width at 1.65 V minus the sensor's at 50 %.")
    a("Result:")
    a(f"  {'case':<20}{'V max':>8}{'10-90 %':>10}{'to V_IH':>10}{'to V_IL':>10}{'width err':>11}{'range err':>11}")
    for k, r in E.items():
        a(f"  {k:<20}{r['vmax']:>7.3f}V{r['rise_10_90_ns']:>8.1f}ns{r['delay_vih_ns']:>8.1f}ns"
          f"{r['delay_vil_ns']:>8.1f}ns{r['width_err_ns']:>9.2f}ns{r['range_err_mm']:>9.4f}mm")
    worst = max(E.values(), key=lambda r: r["vmax"])["vmax"]
    a(f"  Nominal {n['vmax']:.3f} V. The hand calculation (DESIGN 6.2) gave 3.29 V; the sim also has the assumed 50 ohm")
    a("  sensor output resistance in series with R1: 5 x 1.915k / 2.965k = 3.23 V, so the two agree.")
    a(f"  Highest {worst:.3f} V (5 % resistors at 5.25 V): {VPIN_MAX - worst:.3f} V under the 3.6 V limit,")
    a("  so 1 % resistors are kept (1 % high case leaves more margin). Every case clears V_IH 2.475 V when high.")
    rmax = max(abs(r["range_err_mm"]) for r in E.values())
    a(f"  Range cost: worst |range error| {rmax:.4f} mm over all cases, against 0.17 mm per 1 us timer tick and")
    a("  SC2's +/-20 mm: the divider costs no range resolution. Both edges are delayed alike, so the width barely moves.")
    a("  The edge itself (10-90 %) is set by the sensor's own edge (100 ns assumed): with a 10 ns sensor edge the")
    a(f"  GPIO edge is {E['sensor edge 10 ns']['rise_10_90_ns']:.0f} ns, close to the 17 ns from R_TH x C alone (DESIGN 6.2).")
    a("Assumptions: sensor output = ideal pulse through 50 ohm, 100 ns edges (neither is in the datasheet; 10 ns and")
    a("  1 us also run); ECHO high = the 5 V rail; stray 10 pF (0-100 pF run); pull-down 45k typ (datasheet).")
    a("Hardware must confirm: B2, meter on ECHO at GPIO 9 while the sensor sees a near object (expect ~3.3 V, must")
    a("  be < 3.6 V); B2's tape-measure table shows whether any fixed offset remains (it would be the sensor, not R1/R2).")
    a("")
    a("Q2  SERVO START: 5 V RAIL WITH AND WITHOUT C1")
    a("Question: how far does the board's 5 V dip when the SG90 starts, with and without C1, and is that near a brown-out?")
    a("Method: USB port VUSB behind 0.5 ohm + 1 uH; board load 100 mA + the board's own 10 uF input capacitor;")
    a("        C1 (+ESR, ESL) and C2 at the servo plug, 0.1 ohm from the board; SG90 = driver switch + DC motor model")
    a("        (stall 0.6 A, running 0.2 A, electrical 62 us, mechanical 6.7 ms); 3V3 = min(3.3, 5V - dropout).")
    a("        USB plugged in at t = 0, the servo starts at 20 ms. One parameter changed per case.")
    a("Result (5V min/max and the dip are after the plug-in has settled; 't min' = when the lowest point is):")
    a(f"  {'case':<34}{'5V min':>8}{'5V max':>8}{'dip':>7}{'t min':>8}{'3V3 min':>9}{'I motor':>9}{'I USB':>8}{'plug-in':>9}")
    for k, r in s.items():
        a(f"  {k:<34}{r['v5_min']:>7.3f}V{r['v5_max']:>7.3f}V{r['dip']:>6.3f}V{r['t_min_ms']:>6.2f}ms"
          f"{r['v33_min']:>8.3f}V{r['i_motor_peak']:>8.3f}A{r['i_usb_peak_move']:>7.3f}A{r['i_usb_plugin_peak']:>8.2f}A")
    n0, n4, n10 = s["step, C1 none"], s["step, C1 470u"], s["step, C1 1000u"]
    f0, f4 = s["step, C1 none, no board cap"], s["step, C1 470u, no board cap"]
    a(f"  2 deg step: the 5V pin dips {n0['dip']:.3f} V without C1, {n4['dip']:.3f} V with 470 uF, {n10['dip']:.3f} V with 1000 uF.")
    a("  That dip is I x R of the USB path (the extra ~0.5 A through ~0.5 ohm). It lasts as long as the motor current,")
    a("  which is milliseconds, much longer than R_source x C1 (0.24 ms at 470 uF). C1 cannot remove it, and")
    a(f"  1000 uF gains only {n4['dip'] - n10['dip']:.3f} V over 470 uF (DESIGN 6.5 predicted this).")
    a(f"  Issue found: the first model left out the board's own input capacitor. Without it and without C1, the 1 uH")
    a(f"  cable rings with only C2 (100 nF) when the servo driver switches off: 5V swings {f0['v5_min']:.2f}-{f0['v5_max']:.2f} V at")
    a(f"  t = {f0['t_min_ms']:.2f} ms (dip {f0['dip']:.3f} V, 3V3 down to {f0['v33_min']:.2f} V). With C1 470 uF the same case gives")
    a(f"  {f4['v5_min']:.2f}-{f4['v5_max']:.2f} V: C1's ESR damps the ringing. So C1's job is to keep the rail calm whatever")
    a("  capacitance the board turns out to have, and close to the servo whatever the wire length. It does not")
    a("  'hold up' the rail. The board's capacitor is unknown (no schematic found), so C1 stays.")
    worst = min(s.values(), key=lambda r: r["v33_min"])
    w = s["stall + Wi-Fi, 4.75 V port"]
    a(f"  Worst case of all (stall + Wi-Fi TX on a 4.75 V port): 5V {w['v5_min']:.3f} V, 3V3 {w['v33_min']:.3f} V with an")
    a(f"  AMS1117-class regulator. The lowest 3V3 in any case is {worst['v33_min']:.3f} V and brown-out is {BROWNOUT} V, so no")
    a("  case resets the chip. With Wi-Fi the 5 V falls under the 4.4 V an AMS1117 needs, so 3V3 sags a little during the")
    a("  burst (not with a low-dropout type): small margin, but no reset.")
    a(f"  Plug-in: the PC charges the capacitors through the cable: peak {n0['i_usb_plugin_peak']:.1f} A (board cap only) /")
    a(f"  {n4['i_usb_plugin_peak']:.1f} A (470 uF) / {n10['i_usb_plugin_peak']:.1f} A (1000 uF). The cable resistance sets the peak;")
    a("  a bigger C1 makes the surge last longer (twice the charge at 1000 uF), and it is gone within about a millisecond.")
    a("  Decision for the circuit: C1 stays 470 uF (1000 uF buys about 0.02 V and twice the plug-in charge).")
    a("Assumptions: USB path 0.5 ohm (0.25 / 1.0 run) + 1 uH; port 5.0 V (4.75 V in the worst cases); board load")
    a("  100 mA with a 10 uF input capacitor (left out in the 'no board cap' cases); C1 ESR 0.15 ohm (0.1 for 1000 uF),")
    a("  ESL 10 nH; the motor model in servo_supply.cir (LM, CM and RLOSS are not from any datasheet). NOT modelled:")
    a("  the analog servo's real drive (pulsed in each 20 ms frame, slowing near the target) and the brush commutation")
    a("  noise. Regulator = ideal with a fixed dropout (part unknown).")
    a("Hardware must confirm: B1, watch the log for 'Brownout detector was triggered' during the start-up move and")
    a("  sweeps; meter (or scope) on the board's 5V pin during a sweep (expect >= ~4.7 V on a meter; a scope would")
    a("  show any ringing at the servo's switching edges); T-POWER, the current per mode with a USB meter; read the")
    a("  regulator marking and look for a diode in the 5 V path.")
    (EVIDENCE_SIM / "spice_summary.txt").write_text("\n".join(L) + "\n")


if __name__ == "__main__":
    main()
