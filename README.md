# Analog I/O Conditioning (IOAC)

IOAC is a general analog and digital I/O slice for slow signals: four inputs
that each read ±10 V or a 4-20 mA loop, two 0-10 V outputs, two isolated
5-24 V digital inputs and two protected low-side outputs. It is for sensors,
transmitters and drives with standard control signals, not for fast
acquisition. The bus E-stop puts every output in its safe state in hardware.

**Board:** S, 70 × 100 mm, 2 layers · **MCU:** Arduino Nano, socketed ·
**Generation:** G3 · details in [`slice.yaml`](slice.yaml)

**Site:** [schematic, board renders, fab outputs and case](https://feastorg.github.io/hardware/Slice_IOAC/)

## Connections

Five 4-way screw terminals on the front edge, listed from the top edge down.
The same labels are on the board, beside each terminal.

| Ref | Terminals | What they carry |
| --- | --- | --- |
| J2 | AI1, GND, AI2, GND | analog inputs 1 and 2 |
| J3 | AI3, GND, AI4, GND | analog inputs 3 and 4 |
| J4 | AO1, GND, AO2, GND | analog outputs 1 and 2 |
| J5 | DI1+, DI1-, DI2+, DI2- | digital inputs, isolated from the board and from each other |
| J6 | DO1, DO2, GND, 12V | digital outputs, the return for their loads, and a supply for sensors |

## Ratings

Designed, not measured. Each figure comes from the datasheets of the parts
named, or from the simulation in `hardware/sim`.

| | |
| --- | --- |
| Voltage input | ±10 V into 375 kΩ (to a 2 V level inside); 5 mV per step; 26 Hz filter |
| Current input | 0-25 mA into 150 Ω; about 4.2 V across the terminals at 20 mA; 6.7 µA per step; 72 Hz filter |
| Analog output | 0-10 V, 2.5 mV per step; loads of 5 kΩ or more at a bus of 11.6 V or more, 10 kΩ from 11.0 V; stable into 100 nF |
| Digital input | on from 4.5 V, off below 1 V; 1.2 mA at 5 V, 7 mA at 24 V; 30 V at most |
| Digital output | 5-24 V loads, 0.5 A each, switched to GND |
| 12V terminal | 150 mA; 10 to 11.3 V, after a diode and a resettable fuse |
| Bus supply | 0.2 A at most |

| Accuracy at 25 °C | Worst case | Root sum of squares | After a two-point calibration |
| --- | --- | --- | --- |
| Voltage input, % of 20 V | 0.45 | 0.19 | about 0.15 |
| Current input, % of 16 mA | 0.74 | 0.30 | about 0.15 |
| Analog output, % of 10 V | 2.6 | 0.18, with the DAC's typical errors | about 0.35 |

The first two columns add up the datasheet limits (`hardware/sim/check.py`).
The DAC's own limits, 1 % offset and 1 % gain, make most of the output's
worst case. The last column is an estimate.

### What a wrong connection does

| Fault | What happens |
| --- | --- |
| ±24 V on a voltage input | 0.1 mA flows |
| 24 V on a current input | held at about 30 mA; the transistor (Q11, Q21, Q31 or Q41) runs warm at 0.54 W |
| -24 V on a current input | blocked |
| ±24 V on an analog output | the 470 Ω 2 W resistor (R65 or R75) takes up to 1.7 W and gets hot; one output at a time |
| An analog output shorted to GND | about 21 mA, for as long as it lasts |
| 24 V or -24 V on the 12V terminal | 24 V is blocked; -24 V trips the fuse |
| A digital output shorted to 24 V | U9 limits the current, shuts down when hot and tries again |
| A digital input reversed, up to 30 V | no harm |
| Load supply reversed on a digital output | the output conducts, so the load runs; nothing on the board blocks it |

A load with its own supply cannot feed the 12 V bus: a digital output's drain
connects only to its terminal, and a diode (D83) stands between the bus and
the 12V terminal. In simulation, 24 V on both loads, on the 12V terminal and
on an analog output together lifts a dead bus with 1 kΩ on it by 2 mV.

The inputs, the analog outputs and the digital outputs share the slice's
ground. The isolation of DI1 and DI2 separates grounds; it is not a safety
barrier.

## Safe state

While the bus E-stop is low, open or unplugged, or the slice has no 5 V, both
analog outputs are at 0 V and both digital outputs are open, whatever the Nano
does. 0 V is the safe level here: a drive that takes 0 V as a command needs its
own stop. The inputs and the 12V terminal stay on.

**From reset to the first DAC write:**

- After power-up and through the bootloader, the Nano's pins float and 100 kΩ
  resistors hold every enable low. The analog outputs are at 0 V, the digital
  outputs open.
- When firmware raises AO_EN after power-up, the outputs still stay at 0 V
  until the first valid write to the DAC (U4 powers up shut down).
- After a reset of the Nano alone, assume that U4 keeps its last value. The
  outputs go to 0 V at the reset, and **can go back to that value when AO_EN
  rises**. Firmware must write 0 to both channels before it raises AO_EN.

**The outputs return by themselves when the stop is released**, if their
enables are still high. Firmware must drop AO_EN, DO1_ON and DO2_ON when it
sees a stop.

This is a stop function with one channel and no redundancy.

For bench use without a backplane, close JP5 ("BENCH"), and open it before the
slice goes into a Loaf.

## Nano pin map

| Pin | Net | Purpose |
| --- | --- | --- |
| D2 | ESTOP_SNS | E-stop, LOW = stop, from the buffer U2 through R3 (1 kΩ) |
| D3 | INT | bus INT, through JP3 |
| D4 | SYNC | bus SYNC, through JP4 |
| D5 | LED | status LED (WS2812B, D1) |
| D8 | AO_EN | HIGH lets the DAC drive both analog outputs |
| D9 | DAC_CS | DAC (U4, MCP4922) select, active LOW |
| D10 | ADC_CS | ADC (U3, ADS7844) select, active LOW |
| D11, D12, D13 | MOSI, MISO, SCK | SPI for both |
| A0 | DO2_ON | digital output 2, HIGH = on |
| A1 | DO1_ON | digital output 1, HIGH = on |
| A2 | DI2 | digital input 2, LOW = on |
| A3 | DI1 | digital input 1, LOW = on |
| A4, A5 | I2C_DAT, I2C_CLK | bus I2C, through JP2 and JP1 |

| ADC channel | Reads |
| --- | --- |
| CH0, CH1, CH2, CH3 | loop current of AI1, AI2, AI3, AI4: code × 6.667 µA |
| CH4, CH5, CH6, CH7 | voltage of AI4, AI3, AI2, AI1: (code - 2048) × 5 mV |

DAC channel A drives AO1 and B drives AO2: code × 2.5 mV. Both converters use
the 4.096 V reference U5; set the DAC to 1x gain and unbuffered reference.
SPI at 2 MHz or less.

## Use

- **4-20 mA:** close the SW1 switch with the input's number. The input then
  sinks the loop current to GND: wire the transmitter between its supply's +
  and AIx. Leave the switch open for ±10 V. The Nano cannot read SW1.
- The 12V terminal can feed a loop only for a transmitter that works on 5.5 V.
- **Digital input from a contact:** wire J6's 12V to DIx+ through the contact, and
  DIx- to GND.
- **Digital output:** wire the load from its supply's + to DOx, and the supply's
  0 V to J6's GND. Fit a diode across a coil that switches often: U9 clamps a
  coil at 42 V and takes its energy each time.

Firmware: none yet (`firmware/` holds a placeholder). A sketch must read the
e-stop (D2) with no internal pull-up, as
[Slice firmware](https://github.com/feastorg/bread-infra/blob/main/spec/slice/firmware.md#e-stop-input)
requires of a G3 board.

## Status

- Built: not yet built. The silkscreen title reads
  `BREAD Slice / Analog I/O / Conditioning / SLC_IOAC / G3 r1 12-2026`.
- Assembly: solder by hand the Nano (A1), D1, J1 to J6 and SW1. The other
  124 parts have JLC numbers. Seven of them sit on the bottom side: the 5 V
  regulator's six and C7, the LED's capacitor. 26 small parts in the dense rows
  have no reference on the silkscreen; the fab drawing has them all.
- Assembly: snap the JLC panel's rails off and sand the edge before soldering the
  hand parts; a break-off tab sits partly in front of D1.
- Tested: no bench records. The circuit is checked in simulation, with
  simplified models: `python3 hardware/sim/check.py`.
- Known limits: build option B (12 V to the Nano's VIN) is not offered.
- [`plan.md`](plan.md) is the first plan. The board differs from it: 4-20 mA is
  added, and the outputs come from a DAC instead of filtered PWM.

### First bench checks

1. 12 V in, no Nano: 5 V, 4.096 V at U5, both analog outputs at 0 V.
2. Each safe-state case above, with a load on every output: E-stop low, open
   and unplugged; Nano held in reset; reset with the DAC at 10 V.
3. Each input at -10, 0 and 10 V and at 4, 12 and 20 mA; the outputs at 0, 5
   and 10 V into 5 kΩ. Compare with the accuracy table.
4. 24 V on a current input for ten minutes, and -24 V on an analog output:
   temperature of Q11 and R65.
5. A digital output into a short from a 24 V supply limited to 5 A: it must cut
   off and recover.
6. The output's step into 100 nF.

## Parts with no direct replacement

U3 (ADS7844E) comes from one maker, and JLC had 192 on 2026-12-23. It reads
eight channels against an external reference at 5 V. U4 (MCP4922) also comes
from one maker; its shutdown pin is what lets the e-stop switch it. U9
(NCV8402AD) holds two self-protected switches in one SO-8.
