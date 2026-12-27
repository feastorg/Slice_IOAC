---
title: "Testing Instructions"
description: "First power-up and first checks for the analog and digital I/O slice."
---

# Testing

The board is not built, so nothing has been measured. If a step fails, switch off, do what it says, and
repeat it before you go on. Values marked "calculated" are mine.

- **Sketch:** steps 1 to 9 need none. Steps 10 to 15 use the one in [`firmware/`](../firmware/). It has not run
  on a board yet. From the repo's root, `pio run -d firmware -t upload` builds it and loads it. Then
  `pio device monitor -d firmware` shows what it prints, at 115200 baud, and sends each character you type.
  Opening the monitor usually resets the Nano: everything is then off.
  - Every second, and after each command, it prints one line. DO is `DO1`, then `DO2`:

    ```text
    D2=1 A2=1 A3=1 A6=467 CH0-7=0 0 0 0 2560 2560 2560 2560 AO=4000 DO=1 0
    ```

    AO is the DAC's code, or `off` while D8 is LOW. At the end it adds `STOP` in a stop, and `NO 12V` while
    A6 is outside 330 to 650. On the desk, with the Nano alone, every input is open, so any values are
    right: only the line has to come. In the board, on USB alone and with nothing connected, it shows D2=0,
    A2=1, A3=1, A6 under 30, the first four codes near 0, the last four near 2560, and `STOP NO 12V`.
  - `a` writes code 0 to both channels of the DAC (U4), then sets D8 HIGH: both analog outputs on, at 0 V. `0`,
    `5` and `9` then write code 0, 2000 or 4000 (0, 5, 10 V) to both. Before `a`, `5` and `9` do nothing.
  - `1` and `2` switch `DO1` (A1) and `DO2` (A0) on, and a second time does nothing. `x` switches everything
    off, at any time. It is the only character that switches them off.
  - The LED is blue for the first second, then red while D2 is LOW, amber while the 12 V is missing, else green.
    Red wins over amber. Without the stop lead red is right.
  - It reads A6 at least every 10 ms, as the README's [Safe state](../README.md#safe-state) says. Outside 330 to
    650 it writes code 0 and sets D8, A0 and A1 LOW.
  - Any LOW on D2 is remembered: 0.5 s later D8, A0 and A1 go LOW, or at the release if that comes sooner. The
    half second lets you see what the hardware does alone.
  - After a stop or a missing 12 V everything stays off until a new `a`, `1` or `2`. What you typed before it
    was over does not count.
- **You need** a Nano, and two 1 × 15 sockets for it, soldered in its place; two bench supplies with a
  current limit and an output switch, one for 12 V and a **second** that goes from 0 to 24 V; a meter that
  reads mA; an oscilloscope; short wires for the terminals and the Nano's socket; 220 Ω, 5 W; two 22 Ω, 25 W
  in metal cases, screwed to a metal plate; 470 Ω, 1 W; 10 kΩ; the **stop lead**, a wire with 1 kΩ and a
  switch in it; a thermometer (infrared, or a probe under insulating tape); and at the end a Loaf with its
  e-stop wired.
- **What can hurt:** nothing protects against reversed polarity on J1. The 220 Ω and the 22 Ω get hot.
  **Never mains on any terminal,** the isolated ones included.
- **Releasing the stop can switch a load on.** The hardware does not remember a stop: every output that the
  Nano still asks for comes back at once. Only a sketch can hold it off. Connect nothing that moves on this
  page, and keep clear of the load when you release the stop.
- **The same when the 12 V returns with USB in:** a load on J6's `12V` always comes back by itself. The
  outputs do too, unless the sketch has seen the loss at A6.
- **"Switch off"** means: the second supply, then USB out, then the 12 V. Wait until +5V reads under 1 V.
- **If something smokes or gets hot: both supplies off at their output switches (in the Loaf, its supply
  too), then USB.**
- **Where to clip.** GND is J1 pins 1, 5 and 10 and the `GND` terminals of J2, J3, J4 and J6. +5V is C8, the
  end nearer the bus socket. The oscilloscope's ground is earthed and goes to GND only, never to a `DI`
  terminal.
- **The second supply must float** in steps 5, 7 and 11. Unplugged, with nothing connected, measure from its
  plus and its minus to the earth pin of its mains plug: both open. If a metal link joins minus to earth,
  take it off.

## Before power

1. **Look.** Lay the board on something that does not conduct, with the Nano out of its socket. JP5, "OPEN
   IN LOAF", is open and stays open. D1 shines out over the nearest board edge, and its pin 1 is at the end
   nearer the bus socket.
2. **SW1, meter on ohms.** Each switch joins the two pads opposite each other: under 1 Ω one way, open the
   other. Write down which way is closed, as the board does not show it. Leave all four **open**.
3. **Measure.** A climbing reading can take a minute. Parts without a name on the board are on the fab
   drawing.

   | Red lead | Black lead | Good | If not |
   | --- | --- | --- | --- |
   | J1 pin 2 (12V) | GND | climbs above 10 kΩ | near 0: a short near J1, SW1, D50 or D83. Under 10 kΩ, but not near 0: a short behind D85, see the next row |
   | D85 (back), the end with the band | GND | climbs above 10 kΩ | near 0: a short at C1 or U1 |
   | +5V | GND | climbs above 1 kΩ | near 0: a short near U1, L1 or D1 |
   | U1 pin 1 (back, at `*`), on the pin itself | +5V | under 1 Ω | solder it: without it +5V can rise far above 5 V |
   | C57, the end toward J2 | GND | climbs above 10 kΩ | near 0: a short at U7, D61 or D71 |
   | J6 `12V` | GND | above 10 kΩ | near 0: D84 |
   | `DI1-`, then `DI2-` | GND | open | not isolated: look for solder at U10, U11 |

## First power

Off the Loaf, J2 to J6 empty, Nano out. 12 V supply: minus to J1 pin 1 ("GND"), plus to J1 pin 2 ("12V"),
**limit 0.1 A**. Put the wires on with the output off, and check the polarity with the meter first. Pin 3,
beside the plus, is the bus clock: 12 V must not touch it.

4. Set 6 V and switch on: +5V stays near 0 V. Raise it slowly to 12 V: +5V comes at 7.1 to 8.1 V and reads
   4.9 to 5.1 V. The supply shows under 20 mA (calculated). Lower it: +5V goes at 6.1 to 7.4 V. At 12 V
   again: C52, the end nearer the bus socket, reads 4.08 to 4.11 V, C57 11.5 to 12 V, and `AO1` and `AO2`
   under 0.05 V. The Nano's hole A6, the 6th on the terminals' side from the end away from "USB", reads 2.24
   to 2.33 V at 12.0 V.
   - +5V above 5.3 V: the 12 V off at once, then check U1's pin 1. Supply at its limit: back to step 3.
   - +5V missing or late: D85, R92, R93, U1 and L1. C52 wrong: U5, R50, R51. An output not at 0 V: U4, U7,
     R61, R71. A6 wrong: R94, R95, R96, C82.

## Functions, without the Nano

Wires in the Nano's socket stand in for the sketch, put in or taken out only when switched off. Count the
holes from the end away from "USB". On the terminals' side the Nano's hole 5V is the 4th, A3 the 9th (DI1),
A2 the 10th (DI2), A1 the 11th (DO1) and A0 the 12th (DO2).

5. **Voltage inputs.** Second supply at 10 V, limit 20 mA: plus to `AI1`, minus to the `GND` beside it. C11,
   the end nearer the bus socket, reads 3.99 to 4.07 V. With `AI1` open it reads 2.52 to 2.58 V. Switch off,
   swap the two wires, switch on: −10 V gives 0.03 to 0.07 V. The same for `AI2` at C21, `AI3` at C31 and
   `AI4` at C41.
   - Wrong at one input: its three resistors at that capacitor. Wrong at all: back to C52 in step 4.
6. **Current inputs.** Switch off. SW1 switch 1 closed, and the meter in mA. In a row: second supply's plus,
   470 Ω, meter, `AI1`; minus to `GND`. Limit 30 mA. Switch on at 0 V and raise it to 20.0 mA, at about 14 V
   (calculated). Switch off, put the meter back on volts and a wire in its place, and switch on: C12, the
   end toward J2, reads 2.9 to 3.1 V. Then switch off, open the switch, and do the same for `AI2` and C22,
   `AI3` and C32, `AI4` and C42.
   - No current: the switch is on its other side, or D12, or Q11. In both cases leave all four switches open
     and take the wires off.
7. **Digital inputs.** Second supply, limit 20 mA: plus to `DI1+`, minus to `DI1-`, no wire to GND. The hole
   A3 reads over 4.5 V at 1 V, and under 1.5 V from 4.5 V up to 24 V. The hole A2 does not move. Then `DI2`
   and the hole A2.
   - Always high: D81 or D82 is turned round, or the wires are. Then switch off and take the wires off.
8. **The hardware stop, without firmware.** Second supply at 12 V, limit 0.3 A: plus to the 220 Ω, the 220 Ω
   to `DO1`, minus to J6 `GND`. A wire in the socket from A1 to 5V: the output is asked to be on. No stop
   lead. Switch on: **nothing across the 220 Ω,** and `DO1` reads 12 V.
   - Switch off. The stop lead, closed, to J1 pin 6 ("ESTOP"), the sixth from the top: pin 9 has 12 V. Its
     other end goes into the hole 5V together with the A1 wire: twist the two ends together first. Switch
     on: `DO1` reads under 0.1 V and 0.05 A flows. Raise the second supply slowly to 24 V: 0.10 to 0.12 A,
     and the resistor gets hot. Open the lead: off at once. Back to 12 V, and close it: **on again by
     itself.**
   - On without the stop lead: the stop does not work. Check U2, U8 and JP5, and go no further. Never on: J1
     pin 6 should read about 4.9 V. Then check U8 and U9.
   - Switch off, and repeat with `DO2` and the wire at A0. Then switch off and take everything off.
9. **The `12V` terminal.** The 220 Ω from J6 `12V` to `GND`, the second supply not connected. Switch on:
   10.5 to 11.4 V. 0 V: D83 or F1. Then switch off and take the 220 Ω off.

## USB and 12 V together

10. Put the Nano in, its USB socket over the word "USB", all wires out of the socket first. Load the test
    sketch, the 12 V off: +5V reads 4.3 to 5.0 V. The LED is red, with and without the 12 V, as the stop
    lead is not in yet. The line ends in `STOP NO 12V`, and in `STOP` with the 12 V on.
    - **USB must not reach the 12 V.** USB out, nothing on J2 to J6, SW1 all open. Take the 12 V supply's
      two wires off at the supply, and leave them in J1. Clip the stop lead (1 kΩ), closed, between their
      free ends. USB in, at room temperature: under 0.5 V across it, while +5V reads as before and the
      sketch prints under 30 for A6. About 4 V: D85 is shorted or bridged. In between: it is warm or leaks
      too much, so let it cool and measure again.
    - USB out, the lead off, and the wires back on the supply, polarity checked. Then USB in again, 12 V
      limit 0.3 A. Oscilloscope on +5V, single shot, trigger at 5.3 V. Switch the 12 V on with USB in: the
      peak stays under 5.5 V, and +5V then reads 4.9 to 5.1 V. This once: normally the 12 V comes first.
      Switch the 12 V off, wait 10 s, and repeat with the trigger halfway between the two readings of +5V:
      it must fire, or the first result proves nothing. With the 12 V on, A6 prints 440 to 490.
    - Above 5.5 V: check R92 and R93, and until then never have USB and 12 V on together.

## Functions and e-stop, with the sketch

From here on: 12 V on first, then USB, then the second supply. The stop lead goes from +5V to J1 pin 6. The
holes of the Nano's socket are taken now, so take +5V from the Nano's 6-pin ICSP header with a socket wire,
not a clip: VCC, the pin that reads under 1 Ω to C8 with everything off. Closed, the LED is green.

11. **The ADC.** Nothing on the terminals: the last four codes read 2530 to 2590. Then `AI1` as in step 5:
    the eighth code (CH7) reads 4018 to 4078 at 10 V and 18 to 78 at −10 V. `AI2`, `AI3` and `AI4` are the
    seventh, sixth and fifth. 20 mA into `AI1` as in step 6, but with the meter left in the row, gives 2940
    to 3060 in the first code; `AI2` to `AI4` are the second to fourth. Then switch off, SW1 all open, and
    take the wires off.
12. **Analog outputs.** 10 kΩ from `AO1` to `GND`. Before `a`, both outputs read under 0.05 V. Send `a`:
    under 0.3 V. `5`: 4.7 to 5.3 V on both. `9`: 9.7 to 10.3 V. Move the 10 kΩ to `AO2`, switched off, and
    repeat.
    - Stops short of 9.7 V: the 12 V reads under 11 V at the board. One output wrong: U7 and its resistors.
13. **Stop.** Oscilloscope: one channel on `AO1`, the other on R83, the end nearer the bus socket (D8). 100
    ms per division, single shot, trigger on `AO1` falling through 5 V. `a`, `9`, then open the stop lead:
    `AO1` falls to 0 V **at once, while R83 stays at 5 V for the half second.** That is the hardware alone.
    If R83 falls sooner, the lead bounced: open it again after a new `a`, `9`. If both fall together every
    time, the hardware did nothing: U8 or U4, and go no further. The LED is red. Close the lead: green, and
    **the outputs stay at 0 V** until a new `a`, `9`. If one comes back by itself, correct the sketch before
    you go on.
    - `a`, `9`, then press the Nano's reset button: 0 V, and it stays there. Take the oscilloscope off.
    - **The 12 V fails.** `a`, `9`, `1`, then the 12 V off, USB still in: `AO1` goes to 0 V, A6 prints
      under 30, and the LED is amber. The 12 V on again: green, and **everything stays off** until a new `a` or
      `1`. `AO1` stays at about 3 V, or jumps back to 10 V: the sketch has missed it. Correct it before
      anything is connected.
14. **In the Loaf.** Switch off, and take the 12 V supply's wires and the stop lead off. The 12 V supply
    feeds the Loaf, limit 0.5 A, plug centre positive: measure it first. Leave the 10 kΩ on. JP5 is open.
    Seat the Slice with the Loaf off, no other Slice in it, and its stop pressed. Loaf on, then USB: red, 0
    V. Release: green, still 0 V. `a`, `9`: 10 V, if the bus has 11.0 V or more. Press: 0 V. Not red with
    the stop pressed: look at JP5.
    - USB out, then the Loaf off and on: 0 V. Then Loaf off, take the Slice out and the 10 kΩ off.

## At its limits

15. **Both digital outputs at 0.5 A.** Everything off, the Slice out of the Loaf. Put back, with socket
    wires: the 12 V supply, limit 0.3 A, minus to J1 pin 1, plus to pin 2, not pin 3, which now leads to the
    Nano; and the stop lead, closed, from the ICSP header's VCC to J1 pin 6. Check them with the meter
    before you switch on. Set the second supply to 11 V before you connect it: a setting left at 24 V would
    put 1.1 A through each 22 Ω. Limit 1.2 A, plus to both 22 Ω, one to `DO1`, the other to `DO2`, minus to
    J6 `GND`. Switch on: 0 A. `1`: 0.5 A. `2`: 1.0 A. The resistors take 5.5 W each: do not touch them. 30
    minutes. `DO1` and `DO2` read under 0.2 V, and U9 stays under 85 °C, which is my own limit. If not:
    second supply off, and check U9's joints.
    - Both off by themselves: a dip in the 12 V or on the stop line that was too short to see. Send `1` and
      `2` again. If it comes back, check the 12 V supply and the stop lead.
    - Then `x`: 0 A. In both cases switch off, let it cool, and take the wires off.

**A board that passes this page is still not ready for** mains, or for stopping anything dangerous by
itself. Not tested, because it can cost the board: 24 V on an analog output or on a current input, and a
short on a digital output (see [what a wrong connection does](../README.md#what-a-wrong-connection-does)).
Also not tested: a stop in the middle of a write to the DAC (README, [Safe state](../README.md#safe-state)),
a coil, INT, SYNC, I2C and the readings away from room temperature.

## Results

| What (step first) | Expected | Read | Date |
| --- | --- | --- | --- |
| Board number, sketch, instruments, SW1's closed side | | | |
| 4: +5V comes, reads, goes | 7.1 to 8.1 V, 4.9 to 5.1 V, 6.1 to 7.4 V | | |
| 4: C52 | 4.08 to 4.11 V | | |
| 4: A6 at 12.0 V | 2.24 to 2.33 V | | |
| 5: C11 to C41 at 10 V / −10 V | 3.99 to 4.07 V / 0.03 to 0.07 V | | |
| 6: C12 to C42 at 20.0 mA | 2.9 to 3.1 V | | |
| 9: `12V` with 220 Ω | 10.5 to 11.4 V | | |
| 10: the 12 V wires on USB alone, 1 kΩ | under 0.5 V | | |
| 10: peak on +5V | under 5.5 V | | |
| 12: `AO1`, `AO2` at 0, 5 and 10 V | under 0.3 V, 4.7 to 5.3 V, 9.7 to 10.3 V | | |
| 15: U9 | under 85 °C | | |
| 7, 8, 11, 13 and 14: as written | yes | | |
