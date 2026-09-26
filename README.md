# ESP32-S3 board with onboard USB-UART and IMU

A small 2-layer ESP32-S3 dev board where the programming circuit and the motion sensor are
designed in at chip level instead of plugged in as breakout modules. You plug in USB-C, it
enumerates as a serial port, and esptool can flash it without touching a button.

![Top layer](docs/images/pcb_top.png)

| | |
|---|---|
| MCU | ESP32-S3-WROOM-1-N8R2 |
| USB-UART | WCH CH340C (internal oscillator, no crystal) with DTR/RTS auto-reset |
| IMU | TDK ICM-42688-P, 6-axis, I2C at 0x68 |
| Power | USB-C (sink, 5.1k Rd on each CC pin) > 500 mA PTC > AP2112K-3.3 LDO |
| User I/O | BOOT/USER button on GPIO0, power LED, status LED on GPIO2 |
| Board | 65 x 45 mm, 2 layers, 1.6 mm FR-4 |
| Tools | KiCad 7 |

Started as a hardware design assignment. The original problem statement is in
[`assignment/problem_statement.pdf`](assignment/problem_statement.pdf).

## Repo layout

```
assignment/          problem statement
hardware/            KiCad project (.kicad_pro / .kicad_sch / .kicad_pcb) + project symbol lib
hardware/fabrication gerbers, drill file, pick-and-place
hardware/bom         BOM as csv and xlsx
docs/                design report, schematic PDF, layer plots, DRC report, images
docs/design_notes.md the write-up (auto-reset, CC resistors, IMU placement, routing)
firmware/bringup     Arduino sketch for first power-up testing
```

To open it: install KiCad (7 or newer), open `hardware/esp32s3_imu.kicad_pro`.
The ICM-42688-P symbol isn't in the stock library, so it lives in `hardware/esp32s3_imu.kicad_sym`.

## Status

- Schematic and layout done, KiCad DRC clean (0 violations, 0 unconnected), see `docs/drc_report.txt`
- Schematic netlist cross-checked against the PCB, every pad matches
- Gerbers exported
- Not fabricated yet, so the bring-up section below is the plan, not results

## Design summary

**Programming path.** CH340C runs from 3.3 V (V3 tied to VCC) so its TX/RX/DTR/RTS swing
0 to 3.3 V, since the ESP32-S3 isn't 5 V tolerant. It sits directly behind the connector
with UD+/UD- facing it, so the USB pair is a short straight run.

**Auto-reset.** Two MMBT3904s cross-coupled on DTR#/RTS#, same idea as the Espressif
dev kits. Q1 pulls EN low, Q2 pulls GPIO0 low, and nothing happens when both lines are at
the same level, so opening a serial monitor doesn't reset the chip. 10k/1 uF on EN gives a
~10 ms rise, which is what makes the timing work. Full explanation in the design notes.

**USB-C.** Separate 5.1k pull-downs on CC1 and CC2. Without them a C-to-C cable won't
give you 5 V. TVS diodes (TPD1E10B06) sit on D+ and D-.

**IMU.** ICM-42688-P on I2C, AP_CS tied to VDDIO for I2C mode, AD0 pulled low (0x68).
R12 is an unpopulated footprint if you need 0x69. Decoupling is 100 nF + 2.2 uF on VDD
and 10 nF on VDDIO, all within ~2 mm of the pins. The package is rotated 180 degrees so the
I2C pins face the module; the silkscreen arrows next to U5 show the real axis directions.

### Pin map

| Function | GPIO | Module pin |
|---|---|---|
| UART0 TX / RX (to CH340C) | 43 / 44 | 37 / 36 |
| I2C SDA | 17 | 10 |
| I2C SCL | 18 | 11 |
| IMU INT1 | 16 | 9 |
| IMU INT2 | 8 | 12 |
| Status LED | 2 | 38 |
| BOOT / USER button | 0 | 27 |

## Layout

![Bottom layer](docs/images/pcb_bottom.png)

- Bottom layer is a ground pour with stitching vias, top has a ground pour too
- Clearance rule 0.15 mm (6 mil), signals 0.2 mm, +5V/VBUS 0.5 mm, +3V3 0.3 mm
- USB D+ / D-: 9.707 mm / 9.706 mm, no vias on the main path
- Nothing on either copper layer under the module antenna
- No tracks or vias under the IMU (rule areas)
- C5/R6 are next to EN and Q2 is next to IO0. EN and IO0 are on opposite corners of the
  WROOM module, so the two transistors sit at their own pins rather than in one cluster

The USB pair, CC lines, VBUS and the ground escapes around the connector and IMU were
routed by hand first; the rest of the low-speed nets were routed with Freerouting and
then cleaned up and checked with DRC.

More detail, including the routing problems I ran into, is in
[`docs/design_notes.md`](docs/design_notes.md).

## Bring-up plan

1. Check +5V, +3V3 and GND for shorts before powering.
2. Plug USB-C, try a C-to-C cable too (tests the CC resistors). 3V3 should read 3.25 to 3.35 V.
3. CH340 should show up as a COM port (VID 1A86, PID 7523).
4. `esptool.py --chip esp32s3 flash_id` should work with no button press.
   If it doesn't, hold BOOT and replug to separate a firmware problem from an auto-reset problem.
5. Flash `firmware/bringup`. It blinks the status LED, prints the button state,
   checks WHO_AM_I (expects 0x47) and streams accel/gyro data.

## What I'd change in rev B

- Test points on 3V3, GND, TX, RX, EN, IO0
- Fiducials for assembly
- Move to 4 layers if the budget allows, mainly to get rid of the few bottom-layer crossings
- Maybe drop the CH340C and use the S3's native USB, it would save three parts
