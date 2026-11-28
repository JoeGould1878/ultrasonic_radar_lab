#!/usr/bin/env python3
"""
Protocol round trip (I3): the firmware's line formatter -> tools/radar_model.py.

host_tests/proto_sample.c is built from the real components/proto_fmt and writes
one sample of every R / M / T line type (plus one ESP-IDF style log line). This
test parses every line with radar_model.parse_line and checks:
  - 0 bad lines (BadLine), and the log line is ignored (None);
  - every line type, mode, status, paused / fault and T state is present;
  - the values, against an expectation written here independently of the C code.

Implementation: Claude (Anthropic), for Joe Gould. No code adapted.

RUN   cd host_tests && make roundtrip          (builds the sample, runs this)
      python tools/test_proto_roundtrip.py      (after `make -C host_tests build/proto_sample`)
"""
from __future__ import annotations

import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from radar_model import BadLine, ModeMsg, Reading, TrackMsg, parse_line  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
SAMPLE = ROOT / "host_tests" / "build" / "proto_sample"
MODES = ("SWEEP", "LOCK", "MANUAL")
STATUSES = ("OK", "NOECHO", "FAIL")
ANGLES = (0.0, 15.0, 17.0, 90.0, 92.5, 163.0, 165.0, 180.0)


def sample_lines() -> list[str]:
    run = subprocess.run([str(SAMPLE)], capture_output=True, text=True, check=False)
    assert run.returncode == 0, f"proto_sample failed: {run.stderr.strip()}"
    assert run.stdout.endswith("\n"), "last line has no newline"
    return run.stdout.splitlines(keepends=True)


def main() -> int:
    lines = sample_lines()
    bad, ignored, msgs = [], [], []
    for ln in lines:
        assert ln.count("\n") == 1 and ln.endswith("\n"), f"not exactly one line: {ln!r}"
        try:
            m = parse_line(ln)
        except BadLine as e:
            bad.append((ln, str(e)))
            continue
        (ignored if m is None else msgs).append(ln if m is None else m)
    assert not bad, f"{len(bad)} bad line(s): {bad[:3]}"
    assert ignored == ["I (1234) scan_task: not a protocol line\n"], f"ignored lines: {ignored}"

    readings = [m for m in msgs if isinstance(m, Reading)]
    modes = [m for m in msgs if isinstance(m, ModeMsg)]
    tracks = [m for m in msgs if isinstance(m, TrackMsg)]
    assert len(readings) == 3 * 3 * 8 + 1 and len(modes) == 12 and len(tracks) == 5, \
        (len(readings), len(modes), len(tracks))
    assert msgs == readings + modes + tracks, "sample order changed"

    # R: 3 modes x 3 statuses x 8 angles, t_ms +60, dist 3.0 + 18.5 i (OK only; D-PROTO-NULL)
    k, t = 0, 1000
    for mode in MODES:
        for status in STATUSES:
            for i, a in enumerate(ANGLES):
                r = readings[k]
                assert (r.t_ms, r.mode, r.angle, r.status) == (t, mode, a, status), (k, r)
                if status == "OK":
                    assert r.dist is not None and abs(r.dist - (3.0 + 18.5 * i)) < 1e-9, (k, r)
                else:
                    assert r.dist is None, (k, r)       # '-' never becomes a number
                k, t = k + 1, t + 60
    assert readings[-1] == Reading(4294967295, "SWEEP", 90.0, 150.0, "OK")

    # M: 3 modes x paused x fault
    k = 0
    for mode in MODES:
        for p in (False, True):
            for f in (False, True):
                m = modes[k]
                assert (m.mode, m.paused, m.fault) == (mode, p, f), (k, m)
                k += 1
    assert [m.t_ms for m in modes] == [t + 1000 * j for j in range(12)]

    # T: SEARCH ('-' x4, edge 0), CAND, LOCK, LOCK at an arc end (edge 1), SEARCH
    assert tracks[0] == TrackMsg(5230, "SEARCH", None, None, None, None, False)
    assert tracks[1] == TrackMsg(9000, "CAND", 90.0, 82.0, 98.0, 52.3, False)
    assert tracks[2] == TrackMsg(13500, "LOCK", 90.0, 82.0, 98.0, 52.3, False)
    assert tracks[3] == TrackMsg(18000, "LOCK", 17.0, 15.0, 19.0, 52.3, True)
    assert tracks[4] == TrackMsg(22500, "SEARCH", None, None, None, None, False)

    n_proto = len(msgs)
    print(f"proto round trip: {len(lines)} lines written by proto_fmt, {n_proto} protocol lines parsed "
          f"({len(readings)} R, {len(modes)} M, {len(tracks)} T), 0 bad, {len(ignored)} log line ignored")
    return 0


if __name__ == "__main__":
    sys.exit(main())
