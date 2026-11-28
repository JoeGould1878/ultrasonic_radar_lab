# B3 — joystick (`bringup/03_joystick`)

**Untested on hardware** (written 28 Nov, kit not here). The first run is the evidence.

Uses the real `components/joystick` (ADC1 oneshot, 12 bit) and `components/button` (pull-up, debounce).

## Wiring (PROPOSED, `main/app_config.h`)

VCC → **3.3 V** (not 5 V: the pots would leave the ADC range); GND → GND; VRx → GPIO 4; VRy → GPIO 5; SW → GPIO 6 (to GND when pressed; internal pull-up). Camera ribbon unplugged. **Leave the stick at rest during power-up**: the centre is measured then.

## Build, flash, log

```bash
get_idf
cd bringup/03_joystick
idf.py set-target esp32s3        # once
idf.py build flash -p /dev/ttyACM0
idf.py -p /dev/ttyACM0 monitor | tee ../../docs/evidence/logs/<date>_B3_joystick.txt     # Ctrl+] to exit
```

Lines: `J,t_ms,raw_x,raw_y,x,y` every 50 ms; `R,t_us,level` for every raw change of the switch pin (read every 1 ms, so bounce shows); `B,t_ms,DOWN|UP|SHORT|LONG`; `S,t_ms,minx,maxx,miny,maxy` once a second. Type `h` for the commands (`r`, `d`, `c`).

## What to measure, and what it sets

1. **Raw counts at rest and at the extremes.** At rest read `J`; the start-up centre is printed as `# centre`. Type `r`, push the stick to full left, full right, full up, full down (and the corners), and read the `S` line: the min and max raw counts. Expect roughly 0 … 4095; note if a side stops short (the normalisation scales each side on its own, but a stick that only reaches 3000 on one side is worth knowing). Note which direction makes **x positive**: the firmware assumes positive x = larger angle.
2. **Centre drift** → `APP_JOY_DEADZONE`. Type `d` with the stick at rest: 10 s of readings, prints min / max / mean and the spread in counts. The dead zone (a fraction of full scale; `0.10` ≈ 200 counts each side) must be wider than that spread, otherwise the servo creeps in MANUAL. Also run `d` after pushing the stick and letting it spring back (it often rests off the start-up centre).
3. **Switch: bounce and press length** → `APP_BUTTON_DEBOUNCE_MS`, `APP_JOY_LONG_PRESS_MS`. Press and release 10 times quickly: count the `R` edges per press (more than 2 = bounce) and the longest time between the first and last edge of one press. `APP_BUTTON_DEBOUNCE_MS` (30 ms) must be longer than that. Then 5 short presses → `B,…,SHORT`; 5 presses held about 1 s → `LONG` (`APP_JOY_LONG_PRESS_MS` is 800). A button held while powering up gives one spurious event on release: known, see `button.h`.
4. **Check the module** (B4): does the switch exist, which pins are labelled VRx / VRy / SW.

Sets: `APP_JOY_DEADZONE`, `APP_BUTTON_DEBOUNCE_MS`, `APP_JOY_LONG_PRESS_MS`, and the stick sign for D-JOY (T-JOY). Add a decision-log line citing the log file for each value changed.
