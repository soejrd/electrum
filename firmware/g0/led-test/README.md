# Panel LED and power test

First firmware for the panel STM32G0B1: a dim RGB walk over the 26 LEDs and power
readings as text. Load it with the [Seed flasher](../../seed/g0-flasher/README.md).

- **Brightness:** level 8 of 255, adjustable to a hard cap of 24, one colour channel
  at a time. Calculated LED current with all 26 lit: about 17 mA at level 8 and 25 mA
  at the cap, of which 13 mA is the LEDs' own idle current (datasheet typicals).
- **Readings each pass:** USB input voltage, panel 3.3 V, Seed 3.3 V, eFuse fault pin,
  chip temperature, the current the USB-C source advertises, and the volume pot.
  The board has no current sensor; the mA figure is calculated. Use an inline USB
  meter for a real current measurement.
- **LEDs stay off** unless USB input is 4.40–5.40 V, Seed 3.3 V is 3.0–3.6 V and the
  eFuse reports no fault. This is a bench check, not the product's source admission.
- **Not driven:** PB12 (main eFuse enable), encoders, matrix, OLED. The temporary
  10 kΩ from `3V3_P` to `EFUSE_EN` must stay fitted.
- **Way back:** the first 2 s after power-up only listen for `md-boot`, which restarts
  into ST's ROM loader; the command also works later. Option bytes are not touched.

Build: `make GCC_PATH=/tmp/md-arm-gnu/bin` (symlink as in `firmware/CLAUDE.md`).

**Status, 12 December 2026:** compiles (about 6 KB); not yet run on the board.
