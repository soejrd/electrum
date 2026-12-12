# Seed flasher for the panel STM32G0B1

Loads the panel chip through the carrier's USB-C port, without a probe:

    Mac -> USB-C (J1) -> Seed -> panel UART (D13/D14 <-> PA3/PA2) -> ST ROM loader

USB-C data reaches only the Seed. The G0's own USB pins (PA11/PA12) are encoder
inputs, so USB DFU on the G0 is not possible on this board. Its ROM loader also
listens on USART2, PA2/PA3, 8E1 (ST AN2606 Rev 71, table 112), which is the panel UART.

A factory-blank G0 starts in the ROM loader at power-up (AN2606 pattern 11, default
option bytes), so the first load needs no BOOT0 access. Later loads use `boot`, which
asks the running panel firmware to return to the ROM loader. **All panel firmware
must keep that `md-boot` path**; without it only the SWDIO/SWCLK/NRST pads remain.

## Use

Build the [LED test](../../g0/led-test/README.md) first; its image is embedded here.
For another program, such as the [light show](../../g0/light-show/README.md), pass its
`.bin` as `G0_IMAGE`.

```sh
make LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Flash `build/md_g0_flasher.bin` to the Seed like the bench
([steps](../audio-test/README.md)). This replaces the program on the Seed. Then send
commands, one per line, to `/dev/cu.usbmodem*`:

| Command | Effect |
| --- | --- |
| `probe` | Find the ROM loader, print chip ID and whether flash is blank. Changes no flash |
| `flash` | Probe, erase, write, verify and start the embedded image |
| `boot` | Return running panel firmware to the ROM loader, then probe |
| `+` `_` `0` | LED test brightness up, down, off |
| `md-dfu` | Restart the Seed into the Daisy bootloader |

Panel text appears with the prefix `panel|`.

- Keep the 10 kΩ from `3V3_P` to `EFUSE_EN` fitted, also after panel firmware drives
  PB12. The ROM loader does not drive PB12 high, so without the resistor the eFuse turns
  off and the Seed loses power before it can load anything. PB12 low still gives about
  0.3 V on EFUSE_EN (1 kΩ against 10 kΩ), below the eFuse's 0.45 V minimum shutdown
  threshold, so software standby should still work (calculated, not tested).
- Do not turn encoders 1–5 while loading: the ROM loader also uses some of their pins.
- No answer: unplug and replug USB-C, then `probe`. Still none: turn encoders 4 and 5
  by one click and replug, because a closed contact there can select another interface.
- Do not reset a blank G0 with its NRST pad; ROM V9.2 then starts empty flash and
  hangs until a power cycle.
- The first block is written last, so an interrupted load leaves the chip blank and
  the ROM loader returns at the next power-up.

**Status, 12 December 2026:** works on the owner's board: `probe` found ROM protocol 3.1,
chip ID 0x467 and blank flash; `flash` wrote, verified and started the LED test; `boot`
returned to the ROM loader and a second `flash` succeeded. The protocol also passes a
simulated-chip test (`firmware/tests/stm32_rom_test.cpp`). The loaded
firmware also starts after replugging. For beats, use [panel-beat](../panel-beat/README.md) instead.
