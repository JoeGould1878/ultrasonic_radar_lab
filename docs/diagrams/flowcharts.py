"""Firmware flowcharts (PLAN D1/D3): ISO 5807 symbols, drawn with matplotlib.

Imported by gen_diagrams.py, which writes the SVG + PNG next to this file:
  flow-scan-task-1       scan_task (1/2): start-up M, events, pause, aim, move, settle, gap, ping
  flow-scan-task-2       scan_task (2/2): map, R line, LOCK, fault tracking
  flow-input-task        input_task loop
  flow-lock-loop         lock_loop_on_reading()
  block-firmware         D1 firmware block diagram: tasks, queue, owners, serial out

scan_task and input_task are DESIGN, "design: implement against this";
main/scan_task.c and main/input_task.c follow them box for box (28/11: the
ping-gap wait, start-up M line and prev_mode boxes added, Joe). They are drawn from main/*.h,
components/*/include/*.h, docs/PLAN.md (serial protocol, Display spec, D-OWN,
D-SCAN, D-ANGLE-TAG, D-GAP) and main/app_config.h. lock_loop_on_reading() is
drawn from the code (components/lock_loop/lock_loop.c, (Lnn) tags).

Names match the headers exactly. A step that needs a value or function that
does not exist yet is drawn dashed orange and starts "TBD:"; the same list is
printed on each chart. Nothing is invented to fill the gap. No chart has a TBD
box now (28/11); the legend keeps the convention for the next gap.

Design: Joe Gould, drafted with Claude (Anthropic).
"""
import gen_diagrams as g
from gen_diagrams import (ACC, BG, INK, LINE, MUTED, NOTE_BG, NOTE_LINE, PANEL, plt,
                          FancyBboxPatch, new_canvas)
from matplotlib.patches import FancyArrowPatch, Polygon, Rectangle

MONO = "DejaVu Sans Mono"
FS = 8.0          # text size inside symbols
EDGE = "#16202b"
FLOW_FILL = "#ffffff"
DESIGN_NOTE = "design: implement against this"


# ------------------------------------------------------------------ symbols
def _text(ax, x, y, s, size=FS, color=INK, weight="normal", ha="center", va="center", family=MONO):
    ax.text(x, y, s, fontsize=size, color=color, ha=ha, va=va, family=family, weight=weight,
            linespacing=1.28)


def _anch(x, y, w, h):
    return dict(x=x, y=y, w=w, h=h, t=(x, y + h / 2), b=(x, y - h / 2), l=(x - w / 2, y), r=(x + w / 2, y))


def _style(tbd):
    if tbd:
        return NOTE_BG, NOTE_LINE, (0, (4, 2.2))
    return FLOW_FILL, EDGE, "-"


def terminator(ax, x, y, w, h, text, tbd=False):
    fc, ec, ls = _style(tbd)
    ax.add_patch(FancyBboxPatch((x - w / 2, y - h / 2), w, h, boxstyle=f"round,pad=0,rounding_size={h / 2}",
                                fc=fc, ec=ec, lw=1.4, ls=ls))
    _text(ax, x, y, text, weight="bold")
    return _anch(x, y, w, h)


def process(ax, x, y, w, h, text, tbd=False):
    fc, ec, ls = _style(tbd)
    ax.add_patch(Rectangle((x - w / 2, y - h / 2), w, h, fc=fc, ec=ec, lw=1.3, ls=ls))
    _text(ax, x, y, text)
    return _anch(x, y, w, h)


def predefined(ax, x, y, w, h, text, tbd=False):
    """Predefined process (ISO 5807): a call into a function that has its own flow."""
    fc, ec, ls = _style(tbd)
    ax.add_patch(Rectangle((x - w / 2, y - h / 2), w, h, fc=fc, ec=ec, lw=1.3, ls=ls))
    for dx in (-w / 2 + 1.6, w / 2 - 1.6):
        ax.plot([x + dx, x + dx], [y - h / 2, y + h / 2], color=ec, lw=1.1)
    _text(ax, x, y, text)
    return _anch(x, y, w, h)


def data(ax, x, y, w, h, text, tbd=False):
    """Input / output (ISO 5807 parallelogram): a serial line, the queue, a hardware read."""
    fc, ec, ls = _style(tbd)
    s = 2.4
    ax.add_patch(Polygon([(x - w / 2 + s, y + h / 2), (x + w / 2, y + h / 2), (x + w / 2 - s, y - h / 2),
                          (x - w / 2, y - h / 2)], closed=True, fc=fc, ec=ec, lw=1.3, ls=ls))
    _text(ax, x, y, text)
    return _anch(x, y, w, h)


def decision(ax, x, y, w, h, text, tbd=False):
    fc, ec, ls = _style(tbd)
    ax.add_patch(Polygon([(x, y + h / 2), (x + w / 2, y), (x, y - h / 2), (x - w / 2, y)], closed=True,
                         fc=fc, ec=ec, lw=1.3, ls=ls))
    _text(ax, x, y, text)
    return _anch(x, y, w, h)


def connector(ax, x, y, label, tbd=False):
    """On-page connector: a circle. The same letter marks where the flow continues."""
    ax.add_patch(plt.Circle((x, y), 2.5, fc=FLOW_FILL, ec=EDGE, lw=1.3))
    _text(ax, x, y, label, size=8, weight="bold", family="DejaVu Sans")
    return _anch(x, y, 5, 5)


def offpage(ax, x, y, label, caption, cap_side="right"):
    """Off-page connector (home plate): the flow continues on another sheet."""
    ax.add_patch(Polygon([(x - 3.4, y + 2.6), (x + 3.4, y + 2.6), (x + 3.4, y - 1.0), (x, y - 3.6),
                          (x - 3.4, y - 1.0)], closed=True, fc=FLOW_FILL, ec=EDGE, lw=1.3))
    _text(ax, x, y + 0.3, label, size=8, weight="bold", family="DejaVu Sans")
    if cap_side == "right":
        _text(ax, x + 5, y, caption, size=7, color=MUTED, ha="left", family="DejaVu Sans")
    else:
        _text(ax, x - 5, y, caption, size=7, color=MUTED, ha="right", family="DejaVu Sans")
    return _anch(x, y, 6.8, 6.2)


def arrow(ax, pts, label=None, at=None, ha="left", va="center", head=True):
    """Orthogonal flow line through pts, arrowhead on the last segment."""
    if len(pts) > 2:
        xs, ys = zip(*pts[:-1])
        ax.plot(xs, ys, color=EDGE, lw=1.3, solid_capstyle="butt")
    if head:
        ax.add_patch(FancyArrowPatch(pts[-2], pts[-1], arrowstyle="-|>", mutation_scale=11, lw=1.3,
                                     color=EDGE, shrinkA=0, shrinkB=0))
    else:
        ax.plot([pts[-2][0], pts[-1][0]], [pts[-2][1], pts[-1][1]], color=EDGE, lw=1.3)
    if label:
        ax.text(at[0], at[1], label, fontsize=7.4, color=ACC, ha=ha, va=va, weight="bold",
                family="DejaVu Sans", bbox=dict(boxstyle="round,pad=0.15", fc=BG, ec="none"))


def join(ax, x, y):
    """Where two flow lines meet."""
    ax.plot([x], [y], "o", color=EDGE, ms=3.4)


def tbd_panel(ax, x, y, w, items):
    h = 6.4 + 3.1 * len(items)
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0,rounding_size=1", fc=NOTE_BG,
                                ec=NOTE_LINE, lw=1.0, ls=(0, (4, 2.2))))
    ax.text(x + 1.4, y + h - 1.3, "TBD list: needed here, not defined in any header, app_config.h or PLAN",
            fontsize=8, weight="bold", color=INK, va="top", family="DejaVu Sans")
    for i, t in enumerate(items):
        ax.text(x + 1.4, y + h - 5.4 - 3.1 * i, t, fontsize=7.2, color=INK, va="top", family=MONO)
    return h


def legend_flow(ax, x, y):
    """ISO 5807 legend: one sample of every symbol used on the charts."""
    w, h = 62, 76
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0,rounding_size=1", fc=PANEL, ec=LINE,
                                lw=1.0))
    ax.text(x + 1.5, y + h - 1.4, "Legend (ISO 5807 flowchart)", fontsize=9, weight="bold", color=INK,
            va="top", family="DejaVu Sans")
    rows = [
        (terminator, "start / end (return)", 7.0),
        (process, "process: a step in this task", 7.0),
        (predefined, "predefined process: a call\ninto a component or a\nmain/*.h function", 9.4),
        (data, "input / output: serial line,\nqueue, servo or sensor", 8.2),
        (decision, "decision: every exit is\nlabelled", 8.2),
    ]
    yy = y + h - 9.0
    for fn, txt, step in rows:
        if fn is decision:
            fn(ax, x + 8, yy, 11, 6.4, "")
        elif fn is terminator:
            fn(ax, x + 8, yy, 11, 4.6, "")
        else:
            fn(ax, x + 8, yy, 11, 4.4, "")
        ax.text(x + 16, yy, txt, fontsize=7.6, color=INK, va="center", family="DejaVu Sans", linespacing=1.2)
        yy -= step
    connector(ax, x + 7, yy, "A")
    ax.text(x + 16, yy, "on-page connector (same\nletter = same point)", fontsize=7.6, color=INK, va="center",
            family="DejaVu Sans", linespacing=1.2)
    yy -= 8.4
    offpage(ax, x + 7, yy, "1", "")
    ax.text(x + 16, yy, "off-page connector (flow\ncontinues on another sheet)", fontsize=7.6, color=INK,
            va="center", family="DejaVu Sans", linespacing=1.2)
    yy -= 8.0
    process(ax, x + 8, yy, 11, 4.4, "", tbd=True)
    ax.text(x + 16, yy, "TBD: needed, but no name\nor value exists yet", fontsize=7.6, color=INK, va="center",
            family="DejaVu Sans", linespacing=1.2)


def sheet(w, h, title, subtitle):
    fig, ax = new_canvas(w, h, title, subtitle)
    return fig, ax




# --------------------------------------------------------- scan_task, sheet 1
def scan_task_1(cfg):
    fig, ax = sheet(268, 240, f"scan_task (1/2): start-up, events, pause, aim, move, settle, gap, ping.  {DESIGN_NOTE}",
                    "main/scan_task.h, main/scan_calc.h, main/app_config.h, docs/PLAN.md (D-OWN, D-SCAN, "
                    "D-ANGLE-TAG, D-GAP). scan_task owns mode_fsm and is the only caller of serial_out. "
                    "main/scan_task.c implements this box for box.")
    c1, c2, c3, c4 = 34, 96, 160, 228

    # ---- column 1: start-up M line, drain the event queue, apply it to mode_fsm
    terminator(ax, c1, 226, 42, 7, "scan_task\nloop forever")
    su = data(ax, c1, 214, 60, 9, "serial_out_mode(t_ms, fsm.mode,\nfsm.paused, fsm.fault)  [start-up M]")
    arrow(ax, [(c1, 222.5), su["t"]])
    arrow(ax, [su["b"], (c1, 207.5)], head=False)
    connector(ax, c1, 205, "A")
    d1 = decision(ax, c1, 191, 60, 14, "event waiting in\nthe event queue?\n(APP_INPUT_EVT_QUEUE_LEN)")
    arrow(ax, [(c1, 202.5), d1["t"]])
    h1 = predefined(ax, c1, 175, 54, 8, "changed =\nmode_fsm_handle(&fsm, evt)")
    arrow(ax, [d1["b"], h1["t"]], "yes", (c1 + 1.5, 181.4))
    d2 = decision(ax, c1, 162, 46, 11, "changed?")
    arrow(ax, [h1["b"], d2["t"]])
    m1 = data(ax, c1, 147, 56, 9, "serial_out_mode(t_ms, fsm.mode,\nfsm.paused, fsm.fault)  [M line]")
    arrow(ax, [d2["b"], m1["t"]], "yes", (c1 + 1.5, 154.4))
    dm = decision(ax, c1, 131, 50, 13, "fsm.mode !=\nprev_mode?")
    arrow(ax, [m1["b"], dm["t"]])
    rp = process(ax, c1, 111, 56, 22, "new plan from the current angle:\n"
                 "SWEEP: sweep_plan_init(&plan,\n  .., angle); sweep_plan_full(&plan)\n"
                 "LOCK: lock_loop_init(&ll, .., angle)\nMANUAL: sweep_plan_init(&plan,\n"
                 "  .., angle); sweep_plan_manual(\n  &plan, angle)\nprev_mode = fsm.mode")
    arrow(ax, [dm["b"], rp["t"]], "yes", (c1 + 1.5, 122.6))
    arrow(ax, [rp["b"], (c1, 97.5)])
    connector(ax, c1, 95, "A")
    arrow(ax, [d2["l"], (6.5, 162)], "no", (14.5, 163.8), ha="center", va="bottom")
    connector(ax, 4, 162, "A")
    arrow(ax, [dm["l"], (6.5, 131)], "no", (11.5, 132.8), ha="center", va="bottom")
    connector(ax, 4, 131, "A")

    # ---- paused? (spine of column 2); D1 'no' comes straight across
    d3 = decision(ax, c2, 191, 54, 14, "fsm.paused?")
    arrow(ax, [d1["r"], d3["l"]], "no", (c1 + 44, 192.8), ha="center", va="bottom")

    # ---- column 4: paused branch
    de = decision(ax, c4, 191, 52, 14, "just entered\npause?")
    arrow(ax, [d3["r"], de["l"]], "yes", (c2 + 40, 192.8), ha="center", va="bottom")
    sr = process(ax, c4, 174, 52, 9, "servo_release();\nwas_paused = true")
    arrow(ax, [de["b"], sr["t"]], "yes", (c4 + 1.5, 181))
    d4 = decision(ax, c4, 155, 58, 15, "APP_PAUSE_HEARTBEAT_MS\nsince the last\nM line? (1000 ms)")
    arrow(ax, [sr["b"], d4["t"]])
    arrow(ax, [de["r"], (259, 191), (259, 166), (c4, 166)], "no", (257, 192.8), ha="center", va="bottom")
    join(ax, c4, 166)
    mh = data(ax, c4, 135, 56, 10, "serial_out_mode(t_ms, fsm.mode,\nfsm.paused, fsm.fault)\n[M line, heartbeat]")
    arrow(ax, [d4["b"], mh["t"]], "yes", (c4 + 1.5, 143))
    dl = process(ax, c4, 119, 50, 8, f"vTaskDelay(APP_PAUSE_POLL_MS)\n({cfg['APP_PAUSE_POLL_MS']} ms)")
    arrow(ax, [mh["b"], dl["t"]])
    arrow(ax, [d4["r"], (262, 155), (262, 119), (dl["r"][0], 119)], "no", (258, 156.8), ha="center", va="bottom")
    arrow(ax, [dl["b"], (c4, 108.5)])
    connector(ax, c4, 106, "A")

    # ---- aim: which plan gives the next angle
    d5 = decision(ax, c2, 175, 54, 14, "fsm.mode ==\nMODE_LOCK?")
    arrow(ax, [d3["b"], d5["t"]], "no", (c2 + 1.5, 181.4))
    r1 = process(ax, c3, 175, 56, 8, "angle =\nlock_loop_next_angle(&ll)")
    arrow(ax, [d5["r"], r1["l"]], "yes", (c2 + 34, 176.8), ha="center", va="bottom")
    d6 = decision(ax, c2, 159, 54, 14, "fsm.mode ==\nMODE_MANUAL?")
    arrow(ax, [d5["b"], d6["t"]], "no", (c2 + 1.5, 165.4))
    r2 = process(ax, c3, 159, 56, 18, "target_deg =\nscan_calc_manual_target(\nstick x, angle, dt) (note);\n"
                 "sweep_plan_manual(&plan,\ntarget_deg); angle =\nsweep_plan_next(&plan,\n"
                 "APP_MANUAL_MAX_STEP_DEG)")
    arrow(ax, [d6["r"], r2["l"]], "yes", (c2 + 34, 160.8), ha="center", va="bottom")
    p6 = process(ax, c2, 144, 62, 9, "angle = sweep_plan_next(&plan,\nAPP_SWEEP_STEP_DEG)")
    arrow(ax, [d6["b"], p6["t"]], "no", (c2 + 1.5, 150.4))
    arrow(ax, [r1["r"], (193, 175), (193, 135), (c2, 135)])
    ax.plot([r2["r"][0], 193], [159, 159], color=EDGE, lw=1.3)
    join(ax, 193, 159)
    arrow(ax, [p6["b"], (c2, 131)], head=False)
    join(ax, c2, 135)

    # ---- move, settle, wait out the gap, ping (D-SCAN: stop and ping; D-ANGLE-TAG; D-GAP)
    mv = predefined(ax, c2, 127, 62, 8, "servo_set_deg(angle)\nmove")
    arrow(ax, [(c2, 135), mv["t"]])
    st = process(ax, c2, 116, 62, 8, f"vTaskDelay(APP_SERVO_SETTLE_MS)\nsettle ({cfg['APP_SERVO_SETTLE_MS']} ms)")
    arrow(ax, [mv["b"], st["t"]])
    wg = process(ax, c2, 104, 62, 10, f"wait out the ping gap: until the\nlast t_ping + APP_US_PING_GAP_MS\n"
                 f"({cfg['APP_US_PING_GAP_MS']} ms, D-GAP): scan_calc_gap_wait_us()")
    arrow(ax, [st["b"], wg["t"]])
    pg = predefined(ax, c2, 91, 62, 10, "t_ping = now;\nhcsr04_ping(&res)\n(angle is tagged after settling)")
    arrow(ax, [wg["b"], pg["t"]])

    # ---- the three outcomes of the ping
    d7 = decision(ax, c2, 76, 56, 14, "res.status ==\nREADING_FAILED?")
    arrow(ax, [pg["b"], d7["t"]])
    f1 = process(ax, c3, 76, 58, 12, "FAILED: echo never started\nor stuck high (sensor or\nwiring fault); dist_cm unused")
    arrow(ax, [d7["r"], f1["l"]], "yes", (c2 + 35, 77.8), ha="center", va="bottom")
    d8 = decision(ax, c2, 58, 56, 14, "res.status ==\nREADING_NO_ECHO?")
    arrow(ax, [d7["b"], d8["t"]], "no", (c2 + 1.5, 65))
    n1 = process(ax, c3, 58, 58, 12, "NO_ECHO: no echo before\nAPP_US_TIMEOUT_US: nothing\nin range; dist_cm unused")
    arrow(ax, [d8["r"], n1["l"]], "yes", (c2 + 35, 59.8), ha="center", va="bottom")
    ok = process(ax, c2, 43, 58, 8, "READING_OK:\ndist_cm = res.dist_cm")
    arrow(ax, [d8["b"], ok["t"]], "no (READING_OK)", (c2 + 1.5, 48.6))
    rd = process(ax, c2, 29, 58, 12, "r = reading_t{ t_ms = t_ping,\nangle_deg = angle, dist_cm,\n"
                 "status = res.status,\nmode = fsm.mode }")
    arrow(ax, [ok["b"], rd["t"]])
    arrow(ax, [f1["r"], (196, 76), (196, 36.5), (c2, 36.5)])
    ax.plot([n1["r"][0], 196], [58, 58], color=EDGE, lw=1.3)
    join(ax, 196, 58)
    join(ax, c2, 36.5)
    offpage(ax, c2, 8.5, "2", "to sheet 2 (scan_task 2/2)")
    arrow(ax, [rd["b"], (c2, 12.4)])

    legend_flow(ax, 2, 2)
    notes = ["was_paused: local flag, set when",
             "servo_release() runs, cleared on every",
             "loop with !fsm.paused. servo_set_deg()",
             "re-enables the pulses on resume.",
             "prev_mode: the mode the plan was made",
             "for. Pause / fault changes keep the plan",
             "(and a lock); only a mode change makes a",
             "new one, from the servo's angle (Joe 28/11).",
             "Gap: move + settle happen INSIDE the 60 ms,",
             "as S1 models it (Joe 28/11).",
             "APP_MANUAL_MAX_STEP_DEG =",
             "APP_JOY_RATE_DEG_PER_S * APP_US_PING_GAP_MS",
             "/ 1000 (derived, 5.4 deg).",
             "",
             "D-JOY map (Joe 28/11). x = the stick from",
             "scan_task_set_stick(), -1..+1, dead zone",
             "applied; dt = time since the last ping:",
             "rate (APP_JOY_MODE_RATE 1): target_deg =",
             "  angle + x * APP_JOY_RATE_DEG_PER_S * dt.",
             "  A released stick holds the angle.",
             "position (APP_JOY_MODE_RATE 0): x mapped",
             "  onto APP_SWEEP_MIN_DEG..MAX_DEG.",
             "Either way: clamped to the arc, and the",
             "step per ping is limited by sweep_plan_next."]
    nh = 8.4 + 3.3 * len(notes)
    ax.add_patch(FancyBboxPatch((201, 2), 66, nh, boxstyle="round,pad=0,rounding_size=1", fc=PANEL, ec=LINE, lw=1.0))
    ax.text(202.4, nh - 1.4, "Notes (design)", fontsize=8, weight="bold", color=INK, va="top", family="DejaVu Sans")
    for k, t in enumerate(notes):
        ax.text(202.4, nh - 5.5 - 3.3 * k, t, fontsize=6.9, color=INK, va="top", family=MONO)
    return fig



# --------------------------------------------------------- scan_task, sheet 2
def scan_task_2(cfg):
    fig, ax = sheet(292, 240, f"scan_task (2/2): map, R line, LOCK, fault tracking.  {DESIGN_NOTE}",
                    "Continues from sheet 1 (connector 2). main/scan_task.h, serial_out.h, mode_fsm.h, "
                    "lock_loop.h, scan_map.h, docs/PLAN.md (serial protocol, D-GAP). scan_task is the only "
                    "caller of serial_out and mode_fsm.")
    m, s = 52, 142
    offpage(ax, m, 226, "2", "from sheet 1 (scan_task 1/2)")
    up = predefined(ax, m, 213, 72, 9, "scan_map_update(&map, r.angle_deg,\nr.dist_cm, r.status, r.t_ms)")
    arrow(ax, [(m, 222.4), up["t"]])
    ex = predefined(ax, m, 198, 72, 9, "scan_map_expire(&map, now_ms,\nAPP_EXPIRE_MS)")
    arrow(ax, [up["b"], ex["t"]])
    rl = data(ax, m, 184, 66, 8, "serial_out_reading(&r)  [R line]")
    arrow(ax, [ex["b"], rl["t"]])
    d9 = decision(ax, m, 168, 58, 14, "fsm.mode ==\nMODE_LOCK?")
    arrow(ax, [rl["b"], d9["t"]])
    lk = predefined(ax, s, 168, 72, 14, "st = lock_loop_on_reading(&ll,\n&map, now_ms, r.angle_deg,\nr.dist_cm, r.status)")
    arrow(ax, [d9["r"], lk["l"]], "yes", (m + 36, 169.8), ha="center", va="bottom")
    dt = decision(ax, s, 150, 76, 16, "st != prev_st, or\nlock_loop_pass_done(&ll)?\n(a pass has ended)")
    arrow(ax, [lk["b"], dt["t"]])
    tl = data(ax, s, 133, 72, 10, "serial_out_track(t_ms,\nlock_loop_track(&ll));  prev_st = st\n[T line]")
    arrow(ax, [dt["b"], tl["t"]], "yes", (s + 1.5, 140.4))
    arrow(ax, [tl["b"], (s, 125), (m, 125)])
    arrow(ax, [dt["r"], (190, 150), (190, 125), (s, 125)], "no", (186, 151.8), ha="center", va="bottom", head=False)
    join(ax, s, 125)
    join(ax, m, 125)
    d10 = decision(ax, m, 112, 58, 14, "r.status ==\nREADING_FAILED?")
    arrow(ax, [d9["b"], (m, 125)], "no", (m + 1.5, 150), head=False)
    arrow(ax, [(m, 125), d10["t"]])
    fr = process(ax, s, 112, 50, 9, "failed_run++;\nok_run = 0")
    arrow(ax, [d10["r"], fr["l"]], "yes", (m + 36, 113.8), ha="center", va="bottom")
    d11 = decision(ax, s, 95, 70, 15, "failed_run >=\nAPP_FAULT_FAILED_RUN?")
    arrow(ax, [fr["b"], d11["t"]])
    fl = process(ax, s, 78, 66, 8, "evt = MODE_EVT_SENSOR_FAULT")
    arrow(ax, [d11["b"], fl["t"]], "yes", (s + 1.5, 85))
    ok = process(ax, m, 96, 58, 10, "failed_run = 0;\nok_run++")
    arrow(ax, [d10["b"], ok["t"]], "no", (m + 1.5, 104))
    d13 = decision(ax, m, 80, 58, 14, "ok_run >=\nAPP_FAULT_FAILED_RUN?")
    arrow(ax, [ok["b"], d13["t"]])
    eo = process(ax, m, 63, 58, 8, "evt = MODE_EVT_SENSOR_OK")
    arrow(ax, [d13["b"], eo["t"]], "yes", (m + 1.5, 70))
    hd = predefined(ax, m, 48, 66, 8, "changed =\nmode_fsm_handle(&fsm, evt)")
    arrow(ax, [eo["b"], hd["t"]])
    arrow(ax, [fl["b"], (s, 48), (hd["r"][0], 48)])
    d12 = decision(ax, m, 32, 46, 11, "changed?")
    arrow(ax, [hd["b"], d12["t"]])
    ml = data(ax, s, 32, 66, 9, "serial_out_mode(t_ms, fsm.mode,\nfsm.paused, fsm.fault)  [M line]")
    arrow(ax, [d12["r"], ml["l"]], "yes", (m + 30, 33.8), ha="center", va="bottom")
    arrow(ax, [d12["b"], (m, 17)], "no", (m + 1.5, 24), head=False)
    arrow(ax, [ml["b"], (s, 17), (m, 17)], head=False)
    arrow(ax, [d11["r"], (190, 95), (190, 17), (s, 17)], "no", (176, 96.8), ha="center", va="bottom", head=False)
    join(ax, s, 17)
    arrow(ax, [d13["l"], (8, 80), (8, 17), (m, 17)], "no", (13, 81.8), ha="center", va="bottom", head=False)
    join(ax, m, 17)
    offpage(ax, m, 5, "A", "to sheet 1, connector A (top of the loop; the ping gap is waited out there,")
    _text(ax, m + 5, 1.6, "before the next ping: move + settle fall inside the gap, Joe 28/11)", size=7,
          color=MUTED, ha="left", family="DejaVu Sans")
    arrow(ax, [(m, 17), (m, 8.6)])

    legend_flow(ax, 214, 2)
    ax.add_patch(FancyBboxPatch((200, 102), 90, 44, boxstyle="round,pad=0,rounding_size=1", fc=PANEL, ec=LINE, lw=1.0))
    ax.text(201.4, 144.6, "Notes (design)", fontsize=8, weight="bold", color=INK, va="top", family="DejaVu Sans")
    for k, t in enumerate(["T line: at every pass end and on every tracker",
                           "state change, not every ping (PLAN, Joe 28/11).",
                           "Pass end = lock_loop_pass_done(&ll), true if",
                           "the last lock_loop_on_reading() ended a pass.",
                           "Fault: APP_FAULT_FAILED_RUN FAILED in a row ->",
                           "MODE_EVT_SENSOR_FAULT; as many non-FAILED in a",
                           "row -> MODE_EVT_SENSOR_OK (3 each, T-FAULT).",
                           "SENSOR events are no-ops in mode_fsm when the",
                           "fault flag already has that value.",
                           "Fault counting: scan_calc_fault_step()."]):
        ax.text(201.4, 139.4 - 3.5 * k, t, fontsize=6.9, color=INK, va="top", family=MONO)
    return fig


# ------------------------------------------------------------------ input_task
def input_task(cfg):
    fig, ax = sheet(304, 176, f"input_task loop.  {DESIGN_NOTE}",
                    "main/input_task.h, components/joystick, components/button, docs/PLAN.md (D-OWN, D-JOY). "
                    "input_task posts events and the stick position; it never calls mode_fsm or serial_out.")
    m, s = 52, 134
    terminator(ax, m, 164, 62, 7, f"input_task loop\nevery APP_INPUT_POLL_MS ({cfg['APP_INPUT_POLL_MS']} ms)")
    arrow(ax, [(m, 160.5), (m, 157.5)], head=False)
    connector(ax, m, 155, "A")
    jy = data(ax, m, 141, 72, 11, "joystick_read(&js)\njs.x, js.y in -1..+1; dead zone\nAPP_JOY_DEADZONE already applied")
    arrow(ax, [(m, 152.5), jy["t"]])
    bt = predefined(ax, m, 124, 66, 8, "evt = button_poll(&btn, now_ms)")
    arrow(ax, [jy["b"], bt["t"]])
    d1 = decision(ax, m, 108, 62, 14, "evt ==\nBUTTON_EVT_SHORT?")
    arrow(ax, [bt["b"], d1["t"]])
    b1 = predefined(ax, s, 108, 66, 9, "scan_task_post_event(\nMODE_EVT_NEXT)")
    arrow(ax, [d1["r"], b1["l"]], "yes", (m + 34, 109.8), ha="center", va="bottom")
    d2 = decision(ax, m, 90, 62, 14, "evt ==\nBUTTON_EVT_LONG?")
    arrow(ax, [d1["b"], d2["t"]], "no", (m + 1.5, 98))
    b2 = predefined(ax, s, 90, 66, 9, "scan_task_post_event(\nMODE_EVT_PAUSE_TOGGLE)")
    arrow(ax, [d2["r"], b2["l"]], "yes", (m + 34, 91.8), ha="center", va="bottom")
    arrow(ax, [b1["r"], (190, 108), (190, 74), (m, 74)])
    ax.plot([b2["r"][0], 190], [90, 90], color=EDGE, lw=1.3)
    join(ax, 190, 90)
    arrow(ax, [d2["b"], (m, 77)], "no", (m + 1.5, 80), head=False)
    join(ax, m, 74)
    sm = predefined(ax, m, 60, 80, 11, "scan_task_set_stick(APP_JOY_X_SIGN * js.x)\n(every poll, whatever the mode;\nscan_task ignores it outside MANUAL)")
    arrow(ax, [(m, 77), (m, 74)], head=False)
    arrow(ax, [(m, 74), sm["t"]])
    dl = process(ax, m, 42, 66, 8, f"vTaskDelay(APP_INPUT_POLL_MS)")
    arrow(ax, [sm["b"], dl["t"]])
    arrow(ax, [dl["b"], (m, 35.5)])
    connector(ax, m, 33.0, "A")

    legend_flow(ax, 232, 2)
    # design note
    ax.add_patch(FancyBboxPatch((206, 84), 94, 40, boxstyle="round,pad=0,rounding_size=1", fc=PANEL,
                                ec=LINE, lw=1.0))
    ax.text(207.4, 84 + 38.6, "Notes (design)", fontsize=8, weight="bold", color=INK, va="top",
            family="DejaVu Sans")
    for i, t in enumerate(["D-OWN: input_task knows neither the mode nor the",
                           "servo angle (only scan_task touches the servo),",
                           "so it hands over the stick x, -1..+1 after the",
                           "dead zone, every poll. scan_task does the D-JOY",
                           "mapping (rate or position, see scan_task 1/2).",
                           "x is a C11 _Atomic float. A full event queue",
                           "drops the press: counter + ESP_LOGW in",
                           "scan_task_post_event."]):
        ax.text(207.4, 84 + 33.6 - 3.2 * i, t, fontsize=7.2, color=INK, va="top", family=MONO)
    return fig



# ------------------------------------------------------------------ lock_loop
def lock_loop_flow(cfg):
    fig, ax = sheet(304, 204, "lock_loop_on_reading(): pass end, lock, loss, resweep timer, resweep_turned",
                    "components/lock_loop/lock_loop.c at 749592d, (Lnn) = line in the .c. Called by scan_task "
                    "after every ping in MODE_LOCK; returns ll->track.state. Drawn from the code, not a design.")
    sp, op, fx, rx = 96, 190, 36, 270
    t0 = terminator(ax, sp, 190.5, 92, 8, "lock_loop_on_reading(ll, map, now_ms,\nangle_deg, dist_cm, status)")
    d1 = decision(ax, sp, 174, 92, 18, "ll->track.state == TRACK_LOCKED\n&& ll->kind != LOCK_PLAN_RESWEEP?\n(L110)")
    arrow(ax, [t0["b"], d1["t"]])
    # fast lost branch
    p1 = predefined(ax, op, 174, 72, 10, "target_track_on_ping(&ll->track,\nangle_deg, dist_cm, status)\n(L111)")
    arrow(ax, [d1["r"], p1["l"]], "yes", (sp + 54, 175.8), ha="center", va="bottom")
    d2 = decision(ax, op, 159, 66, 14, "returned\n!= TRACK_LOCKED?")
    arrow(ax, [p1["b"], d2["t"]])
    gf = predefined(ax, op, 143, 62, 9, "go_full(ll, LOCK_PLAN_FULL)\nfast lost  (L112)")
    arrow(ax, [d2["b"], gf["t"]], "yes", (op + 1.5, 150.6))
    te = terminator(ax, op, 130, 50, 6, "return ll->track.state")
    arrow(ax, [gf["b"], te["t"]])
    arrow(ax, [d2["l"], (sp, 159)], "no (still locked)", (sp + 30, 160.8), ha="center", va="bottom")
    # pass end?
    d3 = decision(ax, sp, 146, 92, 17, "sweep_plan_take_pass_done(&ll->plan)?\n(L115)  true = a pass has ended")
    arrow(ax, [d1["b"], (sp, 159)], "no", (sp + 1.5, 164), head=False)
    join(ax, sp, 159)
    arrow(ax, [(sp, 159), d3["t"]])
    t1 = terminator(ax, 20, 146, 40, 6, "return ll->track.state")
    arrow(ax, [d3["l"], t1["r"]], "no", (46, 147.8), ha="center", va="bottom")
    d4 = decision(ax, sp, 121, 92, 18, "ll->kind == LOCK_PLAN_RESWEEP\n&& !ll->resweep_turned?\n(L119)")
    arrow(ax, [d3["b"], d4["t"]], "yes", (sp + 1.5, 133))
    rt = process(ax, op, 121, 66, 10, "ll->resweep_turned = true\nturnaround: only a leg, no\non_pass (L120-121)")
    arrow(ax, [d4["r"], rt["l"]], "yes", (sp + 54, 122.8), ha="center", va="bottom")
    t2 = terminator(ax, op, 106, 50, 6, "return ll->track.state")
    arrow(ax, [rt["b"], t2["t"]])
    pp = predefined(ax, sp, 102, 92, 12, "max_age = max_age_ms(ll)   (L123)\nst = target_track_on_pass(&ll->track,\nmap, now_ms, max_age)   (L125)")
    arrow(ax, [d4["b"], pp["t"]], "no", (sp + 1.5, 110.2))
    d5 = decision(ax, sp, 85, 46, 14, "ll->kind ?\n(L126)")
    arrow(ax, [pp["b"], d5["t"]])

    # FULL column
    arrow(ax, [d5["l"], (fx, 85), (fx, 74)], "LOCK_PLAN_FULL", (fx + 24, 86.8), ha="center", va="bottom")
    fa = process(ax, fx, 70, 56, 8, "ll->last_full_ms = now_ms\n(L128)")
    df = decision(ax, fx, 54, 48, 15, "st ==\nTRACK_LOCKED?\n(L129)")
    arrow(ax, [fa["b"], df["t"]])
    fl = process(ax, fx, 36, 44, 12, "ll->locked_at_ms\n= now_ms;\ngo_sector(ll)  (L130-131)")
    arrow(ax, [df["b"], fl["t"]], "yes", (fx + 1.5, 45.4))
    # SECTOR column
    d7 = decision(ax, sp, 64, 56, 15, "st !=\nTRACK_LOCKED?\n(L135)")
    arrow(ax, [d5["b"], d7["t"]], "LOCK_PLAN_SECTOR", (sp + 1.5, 74.2))
    s1 = predefined(ax, 168, 64, 52, 9, "go_full(ll, LOCK_PLAN_FULL)\n(L136)")
    arrow(ax, [d7["r"], s1["l"]], "yes", (sp + 36, 65.8), ha="center", va="bottom")
    d8 = decision(ax, sp, 44, 84, 18, "resweep_ms > 0 &&\nnow_ms - last_full_ms >= resweep_ms?\n(L137)")
    arrow(ax, [d7["b"], d8["t"]], "no", (sp + 1.5, 53.5))
    s2 = predefined(ax, 168, 44, 52, 12, "go_full(ll, LOCK_PLAN_RESWEEP)\n(L138) sets resweep_turned\n= at_arc_end() (L63)")
    arrow(ax, [d8["r"], s2["l"]], "yes", (sp + 48, 45.8), ha="center", va="bottom")
    s3 = process(ax, sp, 22, 64, 12, "sweep_plan_recentre(&ll->plan,\nll->track.target.centre_deg);\nuse_limits(ll)   (L140-141)")
    arrow(ax, [d8["b"], s3["t"]], "no", (sp + 1.5, 33.5))
    # RESWEEP column
    arrow(ax, [d5["r"], (rx, 85), (rx, 74)], "LOCK_PLAN_RESWEEP", (rx - 70, 86.8), ha="center", va="bottom")
    ra = process(ax, rx, 70, 46, 8, "ll->last_full_ms = now_ms\n(L145)")
    dr = decision(ax, rx, 54, 48, 15, "st ==\nTRACK_LOCKED?\n(L146)")
    arrow(ax, [ra["b"], dr["t"]])
    rg = predefined(ax, rx, 36, 40, 8, "go_sector(ll)\n(L147)")
    arrow(ax, [dr["b"], rg["t"]], "yes", (rx + 1.5, 45.4))
    rn = predefined(ax, 224, 54, 34, 11, "go_full(ll,\nLOCK_PLAN_FULL)\n(L149)")
    arrow(ax, [dr["l"], rn["r"]], "no", (rn["r"][0] + 3, 55.8), ha="center", va="bottom")

    # bus into the final return
    bus = 13
    ax.plot([8, rx], [bus, bus], color=EDGE, lw=1.3)
    arrow(ax, [df["l"], (8, 54), (8, bus)], "no", (10.5, 55.8), ha="center", va="bottom", head=False)
    for x0, y0 in [(fx, 30), (sp, 16), (rx, 32), (224, 48.5)]:
        arrow(ax, [(x0, y0), (x0, bus)], head=False)
        join(ax, x0, bus)
    arrow(ax, [s1["r"], (202, 64), (202, bus)], head=False)
    ax.plot([s2["r"][0], 202], [44, 44], color=EDGE, lw=1.3)
    join(ax, 202, 44)
    join(ax, 202, bus)
    tf = terminator(ax, sp, 5, 50, 6, "return ll->track.state")
    arrow(ax, [(sp, bus), tf["t"]])

    legend_flow(ax, 232, 112)
    ax.add_patch(FancyBboxPatch((232, 90), 66, 18, boxstyle="round,pad=0,rounding_size=1", fc=NOTE_BG,
                                ec=NOTE_LINE, lw=1.0))
    ax.text(233.4, 106.6, "Not used by default (D-SC8)", fontsize=8, weight="bold", color=INK, va="top",
            family="DejaVu Sans")
    for k, t in enumerate([f"APP_LOCK_RESWEEP_S = {cfg['APP_LOCK_RESWEEP_S']}: resweep_ms = 0,",
                           "so the L137 test is false and the",
                           "RESWEEP column never runs. Kept for",
                           "resweep_ms > 0."]):
        ax.text(233.4, 102.4 - 3.1 * k, t, fontsize=6.9, color=INK, va="top", family=MONO)
    return fig



# ------------------------------------------------------------ firmware blocks
def firmware_blocks(cfg):
    fig, ax = sheet(300, 140, "Firmware block diagram (D1, firmware part): tasks, event queue, owners",
                    "From CLAUDE.md layout rules, D-OWN, main/*.h and main/app_config.h. Who owns what: "
                    "only scan_task touches servo, hcsr04, mode_fsm and serial_out; only input_task touches "
                    "joystick and button. Task priorities and pins from app_config.h (pins PROPOSED until D6).")
    pins = g.read_pins()
    TASK_F, COMP_F, HW_F = "#e3f0f5", "#ffffff", "#e9edf1"

    def blk(x, y, w, h, title, sub="", fill=COMP_F, edge=ACC, dashed=False, tsize=8.6):
        ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0,rounding_size=1.2", fc=fill, ec=edge,
                                    lw=1.4, ls=(0, (4, 2.2)) if dashed else "-"))
        if sub:
            ax.text(x + w / 2, y + h - 1.8, title, fontsize=tsize, weight="bold", color=INK, ha="center",
                    va="top", family=MONO)
            ax.text(x + w / 2, y + h - 5.4, sub, fontsize=7.2, color=MUTED, ha="center", va="top", family=MONO,
                    linespacing=1.25)
        else:
            ax.text(x + w / 2, y + h / 2, title, fontsize=tsize, weight="bold", color=INK, ha="center",
                    va="center", family=MONO)

    # main.c
    blk(4, 106, 64, 26, "main.c  app_main()", "start-up order (I10):\nservo_init, hcsr04_init,\njoystick_init, then\nscan_task_start, input_task_start",
        fill=PANEL, edge=LINE)
    # input_task
    ax.add_patch(FancyBboxPatch((4, 28), 64, 70, boxstyle="round,pad=0,rounding_size=2", fc=TASK_F, ec=ACC, lw=1.8))
    ax.text(7, 96, f"input_task   prio {cfg['APP_INPUT_TASK_PRIO']}", fontsize=10, weight="bold", color=INK, va="top",
            family=MONO)
    ax.text(7, 90, f"polls every APP_INPUT_POLL_MS ({cfg['APP_INPUT_POLL_MS']} ms)\nowns: joystick, button\n"
            "never calls mode_fsm or serial_out", fontsize=7.4, color=MUTED, va="top", family=MONO, linespacing=1.3)
    blk(9, 56, 54, 12, "joystick", "x, y, dead zone", tsize=8.6)
    blk(9, 38, 54, 12, "button", "debounce, SHORT / LONG", tsize=8.6)

    # queue
    blk(76, 66, 36, 30, "event queue", f"FreeRTOS queue of mode_evt_t\nlength APP_INPUT_EVT_QUEUE_LEN\n= {cfg['APP_INPUT_EVT_QUEUE_LEN']}\n"
        "MODE_EVT_NEXT,\nMODE_EVT_PAUSE_TOGGLE", fill="#fff7e0", edge=NOTE_LINE, tsize=8.6)
    ax.text(94, 62, "full: drop the event,\ncount it, ESP_LOGW", fontsize=7, color=MUTED, ha="center", va="top",
            family=MONO, linespacing=1.25)
    arrow(ax, [(68, 84), (76, 84)])
    ax.text(72, 86, "post", fontsize=7.4, color=ACC, ha="center", va="bottom", weight="bold", family="DejaVu Sans")
    arrow(ax, [(112, 84), (118, 84)])
    ax.text(115, 86, "drain", fontsize=7.4, color=ACC, ha="center", va="bottom", weight="bold", family="DejaVu Sans")
    ax.text(94, 98, "scan_task_post_event()", fontsize=7, color=ACC, ha="center", va="bottom", family=MONO)

    # stick x
    arrow(ax, [(68, 44), (118, 44)])
    ax.text(93, 46, "scan_task_set_stick(x)", fontsize=7.4, color=ACC, ha="center", va="bottom",
            family=MONO)
    ax.text(93, 41.5, "stick x, -1..+1; shared C11 _Atomic float", fontsize=6.8, color=NOTE_LINE, ha="center", va="top",
            family=MONO)

    # scan_task
    sx, sy, sw, sh = 118, 28, 82, 104
    ax.add_patch(FancyBboxPatch((sx, sy), sw, sh, boxstyle="round,pad=0,rounding_size=2", fc=TASK_F, ec=ACC, lw=1.8))
    ax.text(sx + 3, sy + sh - 2, f"scan_task   prio {cfg['APP_SCAN_TASK_PRIO']}", fontsize=10, weight="bold",
            color=INK, va="top", family=MONO)
    ax.text(sx + 3, sy + sh - 8, "owns: servo, hcsr04, mode_fsm, scan_map, serial_out\n"
            "one loop: events, pause, aim, move, settle, ping, map,\nR / T / M lines, wait out the ping gap",
            fontsize=7.0, color=MUTED, va="top", family=MONO, linespacing=1.3)
    blk(sx + 4, sy + 72, 74, 11, "serial_out", "R, M, T lines (single call each)", tsize=8.6)
    blk(sx + 4, sy + 54, 35, 14, "sweep_plan", "[pure C]", tsize=8.4)
    blk(sx + 43, sy + 54, 35, 14, "lock_loop", "[pure C] + target_track", tsize=8.4)
    blk(sx + 4, sy + 36, 35, 14, "scan_map", "[pure C]", tsize=8.4)
    blk(sx + 43, sy + 36, 35, 14, "mode_fsm", "[pure C]", tsize=8.4)
    blk(sx + 4, sy + 7, 35, 15, "servo", "SG90, LEDC", tsize=8.4)
    blk(sx + 43, sy + 7, 35, 15, "hcsr04", "trig, echo timing", tsize=8.4)

    # hardware row
    blk(4, 4, 64, 14, "Joystick + switch", f"GPIO {pins['APP_PIN_JOY_X']} / {pins['APP_PIN_JOY_Y']} (ADC), "
        f"{pins['APP_PIN_JOY_SW']} (switch)", fill=HW_F, edge=GND_C, tsize=8.4)
    blk(sx + 4, 4, 35, 14, "SG90 servo", f"GPIO {pins['APP_PIN_SERVO']}", fill=HW_F, edge=GND_C, tsize=8.0)
    blk(sx + 43, 4, 35, 14, "HC-SR04", f"TRIG {pins['APP_PIN_US_TRIG']}, ECHO {pins['APP_PIN_US_ECHO']}",
        fill=HW_F, edge=GND_C, tsize=8.0)
    arrow(ax, [(36, 18.6), (36, 28)])
    arrow(ax, [(36, 38), (36, 28)], head=False) if False else None
    arrow(ax, [(sx + 21.5, 35), (sx + 21.5, 18.6)])
    arrow(ax, [(sx + 56.5, 35), (sx + 56.5, 18.6)])
    arrow(ax, [(sx + 64.5, 18.6), (sx + 64.5, 35)])
    # input reads from hardware (arrow up into the input_task components)
    arrow(ax, [(36, 18.6), (36, 27.4)]) if False else None

    # PC side
    arrow(ax, [(sx + sw, 110), (212, 110)])
    ax.text(207, 112, "USB serial", fontsize=7.4, color=ACC, ha="right", va="bottom", weight="bold", family="DejaVu Sans")
    blk(212, 98, 18, 24, "PC", "tools/\nradar_view\n.py", fill=PANEL, edge=LINE, tsize=8.4)
    ax.plot([sx + sw, 206, 206, 210], [100, 100, 80, 80], color=EDGE, lw=1.3, ls=(0, (4, 2.2)))
    ax.add_patch(FancyArrowPatch((209, 80), (212, 80), arrowstyle="-|>", mutation_scale=11, lw=1.3, color=EDGE,
                                 shrinkA=0, shrinkB=0))
    blk(212, 68, 18, 24, "Web page", "ESP32\nWi-Fi\n(X1, later)", fill=PANEL, edge=LINE, dashed=True, tsize=8.0)
    ax.text(221, 66, "same lines over\nWebSocket", fontsize=6.6, color=MUTED, ha="center", va="top", family=MONO,
            linespacing=1.25)

    # rules + legend
    px, py, pw, ph = 226, 4, 70, 62
    ax.add_patch(FancyBboxPatch((px, py), pw, ph, boxstyle="round,pad=0,rounding_size=1", fc=NOTE_BG,
                                ec=NOTE_LINE, lw=1.0))
    ax.text(px + 1.5, py + ph - 1.4, "Layout rules (CLAUDE.md, D-OWN)", fontsize=8.5, weight="bold", color=INK,
            va="top", family="DejaVu Sans")
    rules = ["components/ never include", "from main/.", "",
             "[pure C] components use only the", "C standard library, so they build", "and test on the laptop.", "",
             "Only scan_task calls mode_fsm", "and serial_out; input_task", "posts events instead.", "",
             "Arrow = call or data flow.", "Dashed = later or not specified."]
    for k, t in enumerate(rules):
        ax.text(px + 1.5, py + ph - 6 - 3.7 * k, t, fontsize=7.2, color=INK, va="top", family=MONO)
    return fig


GND_C = "#55606d"


DIAGRAMS = [
    ("flow-scan-task-1", scan_task_1),
    ("flow-scan-task-2", scan_task_2),
    ("flow-input-task", input_task),
    ("flow-lock-loop", lock_loop_flow),
    ("block-firmware", firmware_blocks),
]
