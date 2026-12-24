---
title: "Testing Instructions"
description: "Hardware and firmware testing checklist and procedures."
---

Testing procedures for this Slice. Covers manual validation and optional automated checks.

## ✅ Hardware Checklist

- [ ] Visual inspection (solder joints, polarity, orientation)
- [ ] No shorts across power rails
- [ ] All headers and connectors populated

## ⚡ Power-On Verification

1. 12 V in, no Nano: 5 V, 4.096 V at U5, both analog outputs at 0 V.
2. With this Slice alone on the Loaf and nothing on its outputs: USB in, then switch the 12 V
   on, with an oscilloscope on +5V. The peak stays under 5.5 V. This once: normally switch the
   Loaf on first.

## 📟 Functional Tests

| Test        | Method                            | Expected Result                     |
| ----------- | --------------------------------- | ----------------------------------- |
| UART output | Connect USB-Serial, open terminal | Data output at expected baud rate   |
| Input test  | Drive digital/PWM input           | MCU registers or reacts accordingly |
| Output test | Scope or multimeter at output pin | Output toggles or changes as coded  |

## 🔁 Firmware Regression (if present)

```bash
pio run -t test
```

## 📷 Test Setup

<!-- insert annotated image of bench setup under docs/assets/ and insert here -->
