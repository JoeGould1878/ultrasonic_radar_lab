"""Check KiCad's exported netlist net by net against circuit.nets() (PLAN D4).

    flatpak run --command=kicad-cli org.kicad.KiCad sch export netlist \
        -o ultrasonic_radar.net ultrasonic_radar.kicad_sch
    python3 hardware/kicad/check_netlist.py      (exit 1 on any difference)

Prints a Markdown table (net -> pins) that is pasted into README.md, so the
README shows exactly what KiCad produced. The local net between J1 ECHO and R1
is named ECHO_5V by a label on the sheet.

Written by Claude (Anthropic) for Joe Gould, 3 Dec 2026. No code adapted.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import circuit  # noqa: E402
import kisexpr as K  # noqa: E402


def main():
    net = K.parse(open(os.path.join(HERE, "ultrasonic_radar.net")).read())
    got = {}
    for n in K.find(K.find(net, "nets")[0], "net"):
        name = str(K.find(n, "name")[0][1]).lstrip("/")
        got[name] = sorted((str(K.find(nd, "ref")[0][1]), str(K.find(nd, "pin")[0][1]))
                           for nd in K.find(n, "node"))
    want = circuit.nets()
    ok = True
    print("| Net | Pins (KiCad netlist) | Expected | OK |")
    print("| --- | --- | --- | --- |")
    for name in sorted(set(got) | set(want)):
        g, w = got.get(name), want.get(name)
        fmt = lambda v: ", ".join(f"{r}.{p}" for r, p in v) if v else "(missing)"
        good = g == w
        ok &= good
        print(f"| {name} | {fmt(g)} | {fmt(w)} | {'yes' if good else '**NO**'} |")
    print(f"\n{len(got)} nets in the netlist, {len(want)} expected: {'all match' if ok else 'MISMATCH'}")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
