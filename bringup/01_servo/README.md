# B1 — servo (`bringup/01_servo`)

**Untested on hardware** (written 28 Nov, kit not here). The first run is the evidence.

Uses the real `components/servo` (LEDC, 50 Hz, 14-bit). The servo stays limp until your first command.

## Wiring (PROPOSED, `main/app_config.h`)

SG90 signal → GPIO 14; red → 5 V; brown → GND; **470–1000 µF across 5 V/GND at the servo**; common ground with the ESP32. Camera ribbon unplugged.

## Build, flash, log

```bash
get_idf
cd bringup/01_servo
idf.py set-target esp32s3        # once
idf.py build flash -p /dev/ttyACM0
idf.py -p /dev/ttyACM0 monitor | tee ../../docs/evidence/logs/<date>_B1_servo.txt     # Ctrl+] to exit
```

Type a command and Enter in the monitor (`h` lists them). Every command is echoed as `# cmd: …` so it stays in the log next to its result. Lines: `A,t_ms,deg,us` (angle), `U,t_ms,-1.0,us` (raw pulse), `S,…` (sweep), `T,t_us,from,to` (timed step), `# …` (comments).

## What to measure, and what it sets

1. **Brown-out on start.** Read `# reset reason:` in the banner after every power-up and after the first `sweep`. `BROWN-OUT` → add or enlarge the capacitor, or power the servo from the 5 V pin rather than USB through a long cable. Note it in the log.
2. **Slow sweep.** `sweep` goes 0 → 180 → 0 at 1° per 50 ms. Watch for buzzing, jitter, a horn that stalls at the ends.
3. **Calibration against a protractor** → `APP_SERVO_MIN_US`, `APP_SERVO_MAX_US`.
   - `u 1500`, then `+` `-` (±10 µs) and `.` `,` (±1 µs) until the horn is at **0°** on the protractor; type `mark0`.
   - Repeat for **180°**; type `mark180`. It prints `# CALIBRATION: APP_SERVO_MIN_US … APP_SERVO_MAX_US …`.
   - Check `a 90`, `a 15`, `a 165` on the protractor (the radar uses 15°–165°). Note which side 0° is on: it must match the bench tape marks (PLAN, Display spec).
   - Put the two numbers in `main/app_config.h` (marked MEASURE) and add a decision-log line citing the log file.
4. **Time a 2° step + settle** → `APP_SERVO_SETTLE_MS` (S1 assumed 20 ms; `APP_SERVO_SPEED_MS_PER_DEG`). The SG90 has no feedback, so use video: film the horn and the on-board LED (GPIO 2) at 240 fps. `t 90` makes 10 moves of 2° (90→92→90→…); the LED is on from the command for 300 ms. Count frames from LED-on to the horn stopping: that is step + settle. Keep the frame counts in the log as `# …` lines. Repeat at 15° and 165°. The `T,t_us,…` lines give the command times.

Record in the log: date, supply (USB / bench), servo model (SG90 or MG90S: B4), capacitor.
