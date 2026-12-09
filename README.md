# Analog I/O Conditioning (IOAC)

IOAC is planned as a slice for basic analog signal interfacing and light
mixed I/O: two to four protected analog inputs (±10 V range, with
dividers, TVS and RC filtering), one or two buffered analog outputs from
filtered PWM,
two opto-isolated digital inputs and two protected digital outputs. It is
for reading slow analog sensors and generating analog control signals,
not for fast acquisition. The plan is in [`plan.md`](plan.md).

The board does not carry that circuit yet. Today it holds only the slice
core: the bus socket, the Nano, the 12 V to 5 V buck, the status LED, the
E-stop input and the SW1 DIP switch on the bus lines.

**Board:** S, 70 × 100 mm · **MCU:** Arduino Nano ·
**Generation:** G3 · details in [`slice.yaml`](slice.yaml)

**Site:** [schematic, board renders, fab outputs and case](https://feastorg.github.io/hardware/Slice_IOAC/)

## Connections

None beyond the bus socket (J1) yet: IOAC's own circuit is not designed
([#5](https://github.com/feastorg/Slice_IOAC/issues/5)).

## Status

- Built: not yet built. The silkscreen title still reads the template's
  `BREAD Slice / Template / SLC_TEMP / R3 04-2025`
  ([#11](https://github.com/feastorg/Slice_IOAC/issues/11)).
- Tested: no bench records yet.
- Known issues:
  [#5](https://github.com/feastorg/Slice_IOAC/issues/5) (IOAC r2: the
  template r4 changes and a layout review),
  [#11](https://github.com/feastorg/Slice_IOAC/issues/11) (silk title,
  the unused HV Relay netclass, and D2's value).

## Use

Firmware: none yet (`firmware/` holds a placeholder). A sketch must read
the e-stop (D2 on a Nano) with no internal pull-up, as
[Slice firmware](https://github.com/feastorg/bread-infra/blob/main/spec/slice/firmware.md#e-stop-input)
requires of a G3 board. Bus E_STOP reaches D2 through R1 (1k), and R2
(100k) pulls D2 low, so an open line reads as a stop.

SW1 connects the bus I2C, INT and SYNC lines to the Nano (A4, A5, D3 and
D4), one switch each.
