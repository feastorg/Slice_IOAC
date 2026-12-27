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
| Voltage input | ±10 V into 375 kΩ; 5 mV per step; 26 Hz filter. An open input reads +2.56 V |
| Current input | 0-22 mA into 150 Ω; about 4.2 V across the terminals at 20 mA; 6.7 µA per step; 72 Hz filter |
| Analog output | 0-10 V, 2.5 mV per step; loads of 5 kΩ or more at a bus of 11.6 V or more, 10 kΩ from 11.0 V; stable into 100 nF |
| Digital input | on from 4.5 V, off below 1 V; 1.2 mA at 5 V, 7 mA at 24 V; 30 V at most |
| Digital output | 5-24 V loads, 0.5 A each, switched to GND |
| 12V terminal | 100 mA, or 150 mA up to 40 °C; 10 to 11.3 V, after a diode and a resettable fuse |
| Bus supply | 0.2 A at most |

| Accuracy | Worst case at 25 °C | Root sum of squares | Worst case, 25 °C warmer or colder | After a two-point calibration, at 25 °C |
| --- | --- | --- | --- | --- |
| Voltage input, % of 20 V | 0.55 | 0.21 | 0.71 | about 0.15 |
| Current input, % of 16 mA | 0.74 | 0.30 | 1.13 | about 0.15 |
| Analog output, % of 10 V | 2.6 | 0.18, with the DAC's typical errors | 2.9 | about 0.35 |

**The full 0-10 V needs 11.6 V at the slice** into 5 kΩ, or 11.0 V into 10 kΩ. A Loaf may run from
10.8 V, less what cables and connectors drop, and a starting motor pulls it lower. On a lower bus
the top of the range is cut off.

The first three columns add up the datasheet limits (`hardware/sim/check.py`).
The DAC's own limits, 1 % offset and 1 % gain, make most of the output's
worst case. The current input counts U3's input leakage at 1 µA, a typical
figure: its datasheet gives no limit. The last column is an estimate.

### What a wrong connection does

| Fault | What happens |
| --- | --- |
| ±24 V on a voltage input | 0.1 mA flows |
| 24 V on a current input | held at about 30 mA; the transistor (Q11, Q21, Q31 or Q41) runs warm at 0.54 W |
| -24 V on a current input | blocked |
| ±24 V on an analog output | R65 or R75 (470 Ω, 2 W) takes up to 1.7 W, or 1.2 W while that output is at 0 V. It gets very hot: disconnect it at once (below) |
| An analog output shorted to GND | about 21 mA, for as long as it lasts |
| 24 V or -24 V on the 12V terminal | 24 V is blocked; -24 V trips the fuse |
| A digital output shorted to 24 V | U9 limits the current, shuts down when hot and tries again |
| A digital input reversed, up to 30 V | no harm: R88 or R89 takes 0.26 W and is a 0.75 W part |
| Load supply reversed on a digital output | U9's body diode conducts, so the load runs; nothing on the board blocks it. **If that supply shares its 0 V with the Loaf's supply or a laptop, its + on GND shorts it through the bus ground** |
| -24 V straight onto a digital output, with no load | **not survived**: a short through U9's body diode |

R65 and R75 are rated 2 W up to 70 °C, falling to nothing at 155 °C (Yageo
RC_L). By my estimate, with still air and the copper on this board, their pads
end about 115 °C above the air at 1.7 W and 80 °C at 1.2 W, and are most of the
way there in a minute. The resistor itself is hotter than its pads, so 1.7 W
passes its 155 °C limit even in room air. With both outputs faulted at once the
pads end 170 °C or more above the air, which can damage the board. Disconnect the
fault at once.

Fuse a load's supply at its +, for the load: no fuse on the board is in that
path. Check the polarity, and connect its 0 V to J6's GND first and remove it
last, with the supply off.

A load with its own supply cannot feed the 12 V bus: a digital output's drain
connects only to its terminal, and a diode (D83) stands between the bus and
the 12V terminal. In simulation, 24 V on both loads, on the 12V terminal and
on an analog output together lifts a dead bus with 1 kΩ on it by 0.07 V.

The inputs, the analog outputs and the digital outputs share the slice's
ground. The isolation of DI1 and DI2 separates grounds; it is not a safety
barrier.

## Safe state

While the bus E-stop is low, open or unplugged, or the slice has no 5 V, both
analog outputs are at 0 V and both digital outputs are open, whatever the Nano
does, but for one narrow case below. 0 V is the safe level here: a drive that takes 0 V as a command needs its
own stop. The inputs and the 12V terminal stay on.

**From reset to the first DAC write:**

- After power-up and through the bootloader, the Nano's pins float and 100 kΩ
  resistors hold every enable low. The analog outputs are at 0 V, the digital
  outputs open.
- What the DAC (U4) holds at that moment is not known: neither after power-up,
  because its shutdown pin is low then, nor after a reset of the Nano alone.
- So firmware writes 0 to both channels first, and raises AO_EN after that.

**During a stop** the DAC gets no clock (U8 blocks it), so every write to it
is lost. The ADC still works.

**After a stop** the outputs return by themselves if their enables are still
high. So firmware drops AO_EN, DO1_ON and DO2_ON when it sees a stop. After the
release it writes 0 to both DAC channels, then raises AO_EN.

One narrow case is left. Microchip's text (DS22250A, 4.2.4) can be read to say
that a write alone wakes the DAC while its shutdown pin is low. On that reading,
a write whose last clock comes just before the stop, and whose DAC_CS rises just
after it, holds its value through the stop. That window is a few microseconds
per write. Test it on the bench ([Bench checks](#bench-checks)).

A glitch on the stop line that starts and ends within one HIGH phase of the DAC's
clock adds a clock edge. It can shift that write by a bit and give a wrong output
until the next write, so firmware repeats its writes instead of writing once.

**When the 12 V is missing,** the Nano can still run from USB, and the hardware alone does not switch the
outputs off ([below](#if-the-12-v-fails-while-usb-is-in)). A6 shows it. So firmware:

- reads A6 at least every 10 ms. 330 to 650 counts are a good bus, about 8.5 to 16.7 V at +5V = 5.0 V.
  Anything else counts as missing;
- then writes 0 to both DAC channels, and drops AO_EN, DO1_ON and DO2_ON;
- refuses every command that switches an output on while A6 is outside the window, and switches nothing on by
  itself when the 12 V returns: only on a new command, and then as after a stop.

At 12 V A6 reads about 467 counts. When the bus goes it leaves the window after 1.4 ms (simulated), so the
outputs are off about 12 ms after the bus has fallen below about 8.5 V. A gap shorter than that can go unseen:
the outputs then dip and come back.

R94 and R95 stand in series so that one short does not put 12 V on the Nano. With 12 V on the bus, any one of the
three resistors open or shorted, or C82 shorted, reads as missing or too high. With one 100 kΩ
shorted, a bus of 5 to 9.9 V would read as good, but at 12 V A6 then reads about 786, so the sketch never starts.
None of them can switch an output on.

**An open joint at A6 itself is different:** the pin floats and can read as a good bus. So before each reading the
sketch converts the ADC's internal 0 V channel (MUX 1111) and A6 in turn, four times, and uses the last value. A
floating A6 should then read near 0: I conclude that from the ADC's sampling capacitor, and it is not tested. With
C82 connected this changes nothing. Steps 10 and 13 of the [power-up page](docs/testing.md) find an open joint when
the board is new.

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
| D9 | DAC_CS | DAC (U4, MCP4922) select, active LOW; its clock passes U8 and stops in a stop |
| D10 | ADC_CS | ADC (U3, ADS7844) select, active LOW |
| D11, D12, D13 | MOSI, MISO, SCK | SPI for both |
| A0 | DO2_ON | digital output 2, HIGH = on |
| A1 | DO1_ON | digital output 1, HIGH = on |
| A2 | DI2 | digital input 2, LOW = on |
| A3 | DI1 | digital input 1, LOW = on |
| A4, A5 | I2C_DAT, I2C_CLK | bus I2C, through JP2 and JP1 |
| A6 | 12V_SENS | the bus 12 V × 0.19 (R94, R95, R96): 2.28 V at 12 V |

| ADC channel | Reads |
| --- | --- |
| CH0, CH1, CH2, CH3 | loop current of AI1, AI2, AI3, AI4: code × 6.667 µA |
| CH4, CH5, CH6, CH7 | voltage of AI4, AI3, AI2, AI1: (code - 2048) × 5 mV |

DAC channel A drives AO1 and B drives AO2: code × 2.5 mV. Both converters use
the 4.096 V reference U5; set the DAC to 1x gain and unbuffered reference.
Use SPI mode 0 at 1 MHz.

## Use

- **4-20 mA:** close the SW1 switch with the input's number. The input then
  sinks the loop current to GND: wire the transmitter between its supply's +
  and AIx, and the supply's 0 V to the GND beside it. Leave the switch open for
  ±10 V. The Nano cannot read SW1.
  The board does not mark SW1's ON side: I have not confirmed it on the CTS
  204-4ST. Check with a meter that the closed position joins the pads across
  the switch.
- The 12V terminal can feed a loop only for a transmitter that works on 5.5 V.
- **Two-wire proximity switch:** its leakage, near 1 mA, can hold a digital input
  on. Use a three-wire one, or a resistor across the input.
- **Digital input from a contact:** wire J6's 12V to DIx+ through the contact, and
  DIx- to GND.
- **Digital output:** wire the load from its supply's + to DOx, and the supply's
  0 V to J6's GND. Return the load current there, not through the bus: on the
  bus ground it can shift a current input by up to 0.7 of a step. **Fit a diode across
  any coil above 0.2 H at 0.5 A** (0.8 H at 0.25 A), and across a coil that switches often. U9 clamps a
  coil at 42 V and takes its energy at every switch-off, 150 mJ at the most for a single one: 0.5 A in
  0.5 H on 24 V is 146 mJ, by calculation and without the coil's resistance.

The 5 V buck starts at about 7.6 V on the bus (8.1 V at most) and stops at about 6.7 V (7.4 V at most), so it
stays off while only USB feeds the Slice. D85 keeps USB off the 12 V: on USB alone this Slice puts under
0.5 V on the bus, across 1 kΩ. Unplug USB before you switch the Loaf off all the same: other Slices may lack this
diode, and then put about 4 V there.

### If the 12 V fails while USB is in

The Nano goes on. A sketch that reads A6 switches every output off, and keeps it off ([Safe state](#safe-state)).
**Without that rule** what the sketch has switched on stays on, as long as the stop line is fed. Simulated, not
measured:

| | On USB alone | When the 12 V returns |
| --- | --- | --- |
| Analog output | **not 0 V:** up to about 3.4 V if 10 V is set, 1.3 V if 5 V is set | back at the set value at once |
| Digital output, load with its own supply | stays as it was | stays as it was |
| Load on J6's 12V terminal | off | on again by itself |
| Current input | its loop opens: 0 mA | reads again |

The analog outputs do not reach 0 V because the DAC runs from USB and feeds the output amplifier (U7) through its
inputs. U7 is made for 4.5 V and more, so its output in that state is not certain. A stop, D8 LOW or code 0
takes the outputs to 0 V. J6's 12V terminal has no switch: a load on it always comes back with the 12 V.

**With any other sketch take USB out before you switch the 12 V on again.** Pressing the stop helps only if the
sketch remembers it. If the controller that feeds the stop line goes off with the 12 V, all outputs go to their
safe state. They can come back by themselves with it, unless the sketch remembers the stop.

Firmware: `firmware/` holds a sketch for the bench, not a product. It prints the inputs once a second, and switches
the outputs on single characters from the serial monitor (`x`: everything off), for steps 10 to 15 of
[Testing](docs/testing.md). It has not run on hardware. Any other sketch must read the e-stop (D2) with no
internal pull-up, as
[Slice firmware](https://github.com/feastorg/bread-infra/blob/main/spec/slice/firmware.md#e-stop-input)
requires of a G3 board, and follow the rules for the first DAC write, for a stop and for a missing 12 V
in [Safe state](#safe-state).

## Status

- Built: not yet built. The silkscreen title reads
  `BREAD Slice / Analog I/O / Conditioning / SLC_IOAC / G3 r1 12-2026`.
- Assembly: solder by hand the Nano (A1), D1, J1 to J6 and SW1. The other
  132 parts have JLC numbers. 14 of them sit on the bottom side: the 5 V
  regulator's nine, the four of the 12 V sense, and C7, the LED's capacitor. 28 small parts in the dense rows
  have no reference on the silkscreen; the fab drawing has them all.
- Assembly: snap the JLC panel's rails off and sand the edge before soldering the
  hand parts; a break-off tab sits partly in front of D1.
- Tested: no bench records. The circuit is checked in simulation, with
  simplified models: `python3 hardware/sim/check.py`.
- Known limits: build option B (12 V to the Nano's VIN) is not offered.
- [`plan.md`](plan.md) is the first plan. The board differs from it: 4-20 mA is
  added, and the outputs come from a DAC instead of filtered PWM.

### Bench checks

The first power-up is in [Testing](docs/testing.md). These checks come after it, as they need more
preparation or can cost the board:

1. A stop while firmware writes 10 V to both channels without a pause: 0 V every time, over some
   thousand stops.
2. Each input at -10, 0 and 10 V and at 4, 12 and 20 mA; the outputs at 0, 5 and 10 V into 5 kΩ.
   Compare with the accuracy table.
3. 24 V on a current input for ten minutes: temperature of Q11. Then -24 V on an analog output at
   0 V and at 10 V, watching R65: stop at 140 °C.
4. A digital output into a short from a 24 V supply limited to 5 A: it must cut off and recover.
5. The output's step into 100 nF: it settles, and does not go on swinging.

## Parts with no direct replacement

U3 (ADS7844E) comes from one maker, and JLC had 192 on 2026-12-23. It reads
eight channels against an external reference at 5 V. U4 (MCP4922) also comes
from one maker; its shutdown pin is what lets the e-stop switch it. U9
(NCV8402AD) holds two self-protected switches in one SO-8.
