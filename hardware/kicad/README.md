# KiCad schematic (PLAN D4, output 2)

`ultrasonic_radar.kicad_sch`: the full circuit. HC-SR04 (5 V version) with the 1 k / 2 k ECHO divider and C3, the SG90 with C1 (470 µF bulk) and C2, and the joystick module powered from 3V3. The ESP32-S3 board is not a symbol. Its GPIOs are global labels (`GPIO21`, `GPIO9` …), and its 5V / 3V3 / GND pins are the `+5V` / `+3V3` / `GND` power symbols, each with a `PWR_FLAG`. Every value is calculated in `docs/CDIO/DESIGN.txt` section 6. The pins come from `main/app_config.h` (still PROPOSED until D6). File format: KiCad 9 (20250114), so it opens in KiCad 9 and 10.

- `gen_kicad_sch.py` writes the schematic (and `.kicad_pro` if it is missing) from KiCad's standard symbol library: `Device:R`, `Device:C`, `Device:C_Polarized`, `Connector_Generic:Conn_01x03/04/05`, `power:*`. The symbols are embedded, so the file opens on any machine. Re-running it gives a byte-identical file. **If you edit the schematic in KiCad, don't re-run the script**, because it would overwrite your edits.
- `circuit.py`: part values and pins, shared with `docs/diagrams/gen_schematic_kicad.py` so the two schematics can't drift; `nets()` is the expected netlist.
- `kisexpr.py`: a small S-expression reader for the KiCad 9 library format.
- `check_netlist.py`: compares KiCad's exported netlist with `circuit.nets()` and exits 1 on any difference.
- `ultrasonic_radar.pdf` / `.png`: exported by KiCad (PDF), PNG rendered from it with `pdftoppm -r 150`.
- `erc_report.txt`: the ERC run below.
- Approach credited to our MC2 project (`../spectrum_visualiser/hardware/kicad/gen_kicad_sch.py`; see the script header).

## Commands (KiCad 10.0.8 is a Flatpak here)

```bash
KC="flatpak run --command=kicad-cli org.kicad.KiCad"
python3 gen_kicad_sch.py
$KC sch erc --severity-all -o erc_report.txt ultrasonic_radar.kicad_sch
$KC sch export netlist -o ultrasonic_radar.net ultrasonic_radar.kicad_sch
python3 check_netlist.py
$KC sch export pdf -o ultrasonic_radar.pdf ultrasonic_radar.kicad_sch
pdftoppm -png -r 150 -singlefile ultrasonic_radar.pdf ultrasonic_radar
```

(The Flatpak can't see `/tmp`; keep the outputs in this folder.)

## ERC (3 Dec 2026, kicad-cli 10.0.8): 0 errors, 5 warnings

The 5 warnings are all `isolated_pin_label` ("Label connected to only one pin") on `GPIO21`, `GPIO14`, `GPIO4`, `GPIO5` and `GPIO6`. They are expected. The other end of each of these nets is a pin on the ESP32-S3 board, which is drawn as a global label rather than a symbol. `GPIO9` doesn't warn because it joins R1 and R2. Exclusions: none.

## Netlist check, net by net (`check_netlist.py` output)

The pins are `ref.pin`. J1 is the HC-SR04: 1 VCC, 2 TRIG, 3 ECHO, 4 GND. J2 is the SG90: 1 GND brown, 2 +5V red, 3 PWM orange. J3 is the joystick module: 1 GND, 2 "5V", 3 VRX, 4 VRY, 5 SW. On C1 (polarised), pin 1 is +.

| Net | Pins (KiCad netlist) | Expected | OK |
| --- | --- | --- | --- |
| +3V3 | J3.2 | J3.2 | yes |
| +5V | C1.1, C2.1, C3.1, J1.1, J2.2 | C1.1, C2.1, C3.1, J1.1, J2.2 | yes |
| ECHO_5V | J1.3, R1.1 | J1.3, R1.1 | yes |
| GND | C1.2, C2.2, C3.2, J1.4, J2.1, J3.1, R2.2 | C1.2, C2.2, C3.2, J1.4, J2.1, J3.1, R2.2 | yes |
| GPIO14 | J2.3 | J2.3 | yes |
| GPIO21 | J1.2 | J1.2 | yes |
| GPIO4 | J3.3 | J3.3 | yes |
| GPIO5 | J3.4 | J3.4 | yes |
| GPIO6 | J3.5 | J3.5 | yes |
| GPIO9 | R1.2, R2.1 | R1.2, R2.1 | yes |

10 nets in the netlist, 10 expected: all match

What each net means:
- `+5V`: the board 5V pin, which comes from the PC's USB. It feeds the sensor (J1.1), the servo (J2.2), C1, C2 and C3.
- `+3V3`: the board 3V3 pin, going only to the joystick's "5V" pin (J3.2), so the pots stay at or below 3.3 V (DESIGN 6.4).
- `GND`: one net for everything, including the bottom of the divider (R2.2).
- `ECHO_5V`: the sensor's 5 V ECHO into R1. It never reaches a GPIO.
- `GPIO9`: the divider midpoint, R1.2 / R2.1, about 3.29 V when ECHO is high (DESIGN 6.2).
- `GPIO21` TRIG, `GPIO14` servo PWM, `GPIO4`/`GPIO5` VRX/VRY (ADC1), `GPIO6` SW: one connector pin each.
- `PWR_FLAG`s are not in the netlist, which is normal (they only tell ERC that the board drives the power nets).
