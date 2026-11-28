# B2 — HC-SR04 (`bringup/02_hcsr04`)

**Untested on hardware** (written 28 Nov, kit not here). The first run is the evidence.

Uses the real `components/hcsr04` (ECHO edge interrupt + `esp_timer`, D-ECHO). The rules for OK / NOECHO / FAIL are in `components/hcsr04/include/hcsr04.h`.

## Wiring (PROPOSED, `main/app_config.h`)

VCC → 5 V; GND → GND; TRIG → GPIO 21; ECHO → 1 kΩ → GPIO 9, with 2 kΩ GPIO 9 → GND (a 5 V ECHO must not reach the GPIO). **Before powering the sensor:** check the module version (HC-SR04P / 3.3 V needs no divider) and measure the ECHO voltage at the GPIO side of the divider: it must be ≤ 3.3 V. Camera ribbon unplugged. (The sensor can be on the servo or on the bench: this project does not move the servo.)

## Build, flash, log

```bash
get_idf
cd bringup/02_hcsr04
idf.py set-target esp32s3        # once
idf.py build flash -p /dev/ttyACM0
idf.py -p /dev/ttyACM0 monitor | tee ../../docs/evidence/logs/<date>_B2_hcsr04.txt     # Ctrl+] to exit
```

It pings every `APP_US_PING_GAP_MS` (60 ms) and prints `P,t_ms,echo_us,cm,status`. `cm` is `-` when status is NOECHO or FAIL (never `0`). Type `h` for the commands.

## What to measure, and what it sets

1. **Distance table (T-DIST data).** Fix the target (flat board, square on) at 10, 25, 50, 75, 100, 125, 150 cm by tape. At each: type `m <tape_cm>` (e.g. `m 50`): 10 labelled pings `D,t_ms,tape_cm,i,echo_us,cm,status`, then a summary line (mean, error, sd). Enter repeats the last distance. Keep the distance and target in the file name or a `# …` note. `echo_us` is raw, so the error can be redone at any temperature. Sets `APP_US_TEMP_C` (measure the lab temperature) and the ±2 cm SC2 numbers.
2. **Unplug ECHO → must log FAIL, not a distance.** With the sensor running, pull the ECHO wire. Expect `FAIL` on every ping (and `-` in `cm`). Also try TRIG unplugged (FAIL: the echo never starts). If you see OK or `0`, stop and fix the driver.
3. **Nothing in range** (point at the open room, or the ceiling): expect `NOECHO`, `echo_us` 0, `cm` `-`. Note how long the call takes in the `t_ms` spacing.
4. **Too close / too far:** a target at 1–2 cm → NOECHO (below `APP_US_MIN_RANGE_CM`); a target at 160–170 cm → NOECHO (above `APP_US_MAX_RANGE_CM`, still timed).
5. **Timing guesses to confirm** (MEASURE, `hcsr04.h`): `HCSR04_RISE_TIMEOUT_US` 2000 (does ECHO always rise within 2 ms of the TRIG pulse?) and `HCSR04_BUSY_WAIT_US` 45000. If a normal ping prints FAIL, the rise timeout is too short: look at the `echo_us` and raise it.
6. **Check with a scope or meter** that TRIG is a 10 µs pulse and ECHO stays ≤ 3.3 V.
7. **Dropouts:** over a long free-run at one distance, count the NOECHO among the OK lines. That rate feeds D-BRIDGE.

Sets: `APP_US_*` (temperature, timeout, range), and gives T-DIST data. Add a decision-log line citing the log file for each value changed.
