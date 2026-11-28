# Bring-ups

One small, separate ESP-IDF project per part, run before the main firmware so each part is proven on its own. Written 28 Nov, build-only (the kit has not arrived): **untested on hardware**, the first run is the evidence. Each one reuses the real driver components (`EXTRA_COMPONENT_DIRS`) and prints lines that save straight to `docs/evidence/logs/` (`idf.py -p /dev/ttyACM0 monitor | tee docs/evidence/logs/<date>_<test>.txt`). `common/bringup_io.h` is the shared banner and typed-command reader. Build one with `cd bringup/0N_name && idf.py set-target esp32s3 && idf.py build`.

| Folder | Part | Wiring (PROPOSED, `main/app_config.h`) | What it proves / measures |
| --- | --- | --- | --- |
| `01_servo` | SG90 | signal → GPIO 14; red → 5 V; brown → GND; 470–1000 µF across 5 V/GND at the servo | pulse ↔ angle calibration, step + settle time, brown-out on start |
| `02_hcsr04` | HC-SR04 | VCC → 5 V; TRIG → GPIO 21; ECHO → 1 kΩ → GPIO 9, with 2 kΩ GPIO 9 → GND | echo time vs tape measure, noise, FAILED when unplugged |
| `03_joystick` | joystick | VCC → **3.3 V**; VRx → GPIO 4; VRy → GPIO 5; SW → GPIO 6 | raw range, centre, dead-zone, press |

Before powering anything: camera ribbon unplugged; check the HC-SR04 version (HC-SR04P runs at 3.3 V and needs no divider); measure the ECHO pin voltage at the GPIO side of the divider (must be ≤ 3.3 V).
