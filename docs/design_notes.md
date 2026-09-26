# Design notes

Covers the four write-up points from the assignment plus the numbers behind a few choices.
The full report with every figure is `design_report.pdf` in this folder.

## 1. Auto-reset: how DTR/RTS drive EN and GPIO0

The S3 samples GPIO0 when EN goes high. GPIO0 = 1 boots from flash, GPIO0 = 0 enters
the UART download mode. To flash without buttons the host has to:

1. hold EN low
2. pull GPIO0 low
3. let EN go high while GPIO0 is still low
4. release GPIO0

The CH340C gives us DTR# and RTS#. Each goes into a transistor the "wrong" way round:

- Q1: base from DTR# (through 10k), emitter on RTS#, collector on EN
- Q2: base from RTS# (through 10k), emitter on DTR#, collector on GPIO0

A transistor only conducts when its base is high and its emitter is low, so:

| DTR# | RTS# | Q1 | Q2 | EN | GPIO0 |
|---|---|---|---|---|---|
| 1 | 1 | off | off | 1 | 1 |
| 0 | 0 | off | off | 1 | 1 |
| 1 | 0 | on | off | 0 | 1 |
| 0 | 1 | off | on | 1 | 0 |

The second row is the reason for the transistors. Plenty of terminal programs assert
both lines when they open the port. Wired directly, that would hold the chip in reset
or throw it into the bootloader every time. Here it does nothing.

What esptool actually does:

1. DTR# = 1, RTS# = 0: Q1 on, EN low, chip in reset. Waits ~100 ms.
2. DTR# = 0, RTS# = 1: Q1 off, Q2 on, GPIO0 low.
3. EN now charges up through R6 (10k) into C5 (1 uF), tau = 10 ms. By the time it
   crosses the enable threshold GPIO0 has been low for a while, so the chip lands in
   download mode.
4. After ~50 ms both lines go high, GPIO0 is released, flashing starts.

The RC matters more than it looks. Step 2 is really two separate USB control transfers,
so for a moment both lines can be low. A slow EN edge rides over that glitch. Too small a
cap and you get the classic "Failed to connect" because EN rises before GPIO0 is pulled down.

Base current is (3.3 - 0.7) / 10k = 0.26 mA, plenty to saturate an MMBT3904 pulling
against a 10k (or the internal pull-up on GPIO0).

## 2. USB-C CC resistors

A Type-C source keeps VBUS off until it sees a pull-down (Rd) on CC. The spec value
is 5.1k +/- 10%. No Rd means a C-to-C cable gives you nothing. A USB-A to C cable still
works because it has a 56k pull-up inside it, which is why this mistake often goes
unnoticed on hobby boards.

Each CC pin gets its own resistor. Only one CC wire goes through the cable, depending on
which way the plug is turned, and the other pin can carry VCONN on e-marked cables.
One shared resistor ties CC1 and CC2 together and some chargers won't accept that.

The resistor also forms a divider with the source's pull-up, which tells the sink how
much current is on offer:

| Source Rp (to 5 V) | V on CC | Meaning |
|---|---|---|
| 56k | 0.42 V | default USB (500 mA) |
| 22k | 0.94 V | 1.5 A |
| 10k | 1.69 V | 3.0 A |

This board peaks around 370 mA, so default USB power is enough and I don't read CC.
1% parts keep us well inside the tolerance.

## 3. IMU placement and orientation

- **Short bus.** U5 sits directly above module pins 9 to 12. The package is rotated
  180 degrees so its SCL/SDA pins face the module, and I picked GPIO8/18/17/16 so the
  order of pins on the module matches the IMU (INT2, SCL, SDA, INT1). No crossings.
- **Stress.** MEMS parts read board flex as offset, so it's away from the USB-C
  connector, the button, the mounting holes and the board edges.
- **Heat.** ~32 mm from the LDO, which is the main heat source.
- **Noise / RF.** Outside the antenna keep-out, and rule areas keep every track and via
  out from under the package on both layers.
- **Decoupling.** C8 100 nF (1.3 mm) and C9 2.2 uF (2.3 mm) on VDD, C10 10 nF (1.2 mm)
  on VDDIO, per TDK's reference circuit.
- **Orientation.** Because of the 180 degree rotation the sensor's +X points toward the
  USB end, +Y toward the bottom edge, +Z out of the board. The silkscreen next to U5
  ("U5 IMU AXES") shows those real directions so nobody has to work out the mapping in
  firmware. To confirm on a real board: flat on the bench, Z reads +1 g; USB end pointing
  down, X reads +1 g.

## 4. Routing conflicts and what I did

| Problem | Fix |
|---|---|
| USB-C duplicate data pads are interleaved (D-, D+, D-, D+), so joining them on one layer means crossing | Main pair leaves from A6/A7 straight to the CH340C with no vias. The duplicate pads B6 and B7 each drop through a small via and join their net on the bottom. The two joins don't cross each other. |
| The two VBUS pads are on opposite sides of the data pads | Joined with a short 0.5 mm trace on the bottom, under the connector body |
| EN and GPIO0 are at opposite corners of the module, ~24 mm apart | Split the network: EN parts at EN, IO0 parts at IO0. The long runs are DTR/RTS, which are driven outputs. EN and IO0 are high-impedance RC nodes and those are the ones kept short. |
| DTR/RTS have to reach both corners and end up crossing TX/RX | The crossings go on the bottom layer. They're slow signals, and there are stitching vias either side so the ground plane stays connected. |
| The IMU area ends up boxed in by other routes | +3V3 gets there through short bottom segments |
| In its default orientation the IMU's I2C pins face away from the MCU | Rotated it 180 degrees and chose GPIOs in matching order, then redrew the axis arrows |

## USB routing and impedance

CH340C is Full-Speed USB, 12 Mbit/s, edges of 4 to 20 ns. A 4 ns edge is about 650 mm
long in FR-4, so anything under ~100 mm is electrically short and the pair here is 9.7 mm.
Proper 90 ohm differential on a 1.6 mm 2-layer board would need ~1 mm wide traces, which
isn't practical (and the assignment didn't ask for a stackup). So instead: equal length
(9.707 vs 9.706 mm, a small bump on D+ makes up for the 45 degree jog on D-), 0.3 mm
traces, no vias on the main path, TVS pads right on the trace so there are no stubs, and
solid ground underneath.

## Power budget

| Load | Current |
|---|---|
| ESP32-S3 Wi-Fi TX peak | ~350 mA |
| CH340C | ~12 mA |
| ICM-42688-P | ~0.9 mA |
| LEDs | ~2.6 mA |
| **Peak total** | **~370 mA** (AP2112K is rated 600 mA) |

LDO dissipation at peak is (5 - 3.3) x 0.37 = 0.63 W, but that's only during TX bursts.
Average is closer to 0.17 W. Dropout margin: 4.75 V (min VBUS) - 0.1 V (fuse) - 3.3 V
leaves 1.35 V against ~0.4 V needed.

## Design rules used

- Clearance 0.15 mm, min track 0.15 mm
- Signals 0.2 mm, USB 0.3 mm, +3V3 0.3 mm, +5V / VBUS 0.5 mm
- Pour clearance 0.2 mm, copper to edge 0.3 mm
- Vias 0.6 / 0.3 mm, 0.45 / 0.2 mm for the USB-C and IMU escapes
- Stitching roughly every 3.5 mm, tighter along the edges
