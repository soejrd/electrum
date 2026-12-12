# Panel diagnosis

Test screens on the panel OLED plus the five effects of the
[light show](../light-show/README.md). Drawing uses the emulator's renderer: `screens.c`
includes [`simulator/display/source.c`](../../../simulator/display/README.md) whole, so
fonts, shapes and pages are the same code.

| Screen | Shows |
| --- | --- |
| 1 Buttons | Panel map: hollow = untested, dot = worked, solid = held now; count held and most held at once; last switch, row and column |
| 2 Power | USB input, panel and Seed 3.3 V, eFuse fault, USB source current, chip temperature, time on |
| 3 Lights | Effect, brightness and the level of each of the 26 LEDs |
| 4 Knobs | Nine encoders (a push inverts the knob) and the raw volume reading. Meaningless until fitted |
| 5 Display test | Border, all on, two checkerboards, grid; 1.5 s each |
| 6 Emulator | The emulator's 16 pages with made-up moving values; SW1-16 choose the page |
| 7 Sequences | SW1-16 each start a light sequence; the same button stops it |
| 8 Settings | Screen brightness, invert, screen off after 1/5/15 min, light brightness, colours, effect, speed |

Buttons: SW32 / SW34 previous / next screen. On Settings, SW36 / SW33 choose a row and
SW35 / SW37 change it. On other screens SW35 is the next effect, SW36 / SW33 brighter /
dimmer lights and SW37 lights on/off. SW44 / SW43 next / previous colours and SW42 speed
work everywhere. When the screen has switched itself off, the first press only wakes it.

Sequences 1-8 are light patterns (chase, cross, march, stack, sparkle, breathe, burst, orbit).
9-16 are drum beats shown in lights, without sound (four floor, electro, breakbeat, house,
techno, trap, dembow, bossa), from the `beat` table in `screens.c`; the screen shows their
grid and playhead. They run at 130 BPM at normal speed, follow the colour scheme and keep
running on other screens. Choosing a light effect stops them.

Colour schemes are the `scheme` table in `main.c`: citrus (orange, yellow, cyan; default),
ember, amber, lagoon, ice, dusk, mint, rainbow. Settings are saved two seconds after the
last change by `../common/store.h`, in the flash page that the linker script leaves free and
the Seed flasher does not erase.

```sh
make -C firmware/g0/diagnosis preview     # all screens to build/preview.pgm, on the desktop
make -C firmware/g0/diagnosis GCC_PATH=/tmp/md-arm-gnu/bin
make -C firmware/seed/g0-flasher G0_IMAGE=../../g0/diagnosis/build/diagnosis.bin \
  LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin
```

`../common/oled.h` drives an SSD1309 on I2C1 (PB6 SCL, PB7 SDA) at 400 kHz, address 0x3C or
0x3D. It sends only changed 128x8 strips from `poll()`, retries a missing display every
0.5 s and falls back to 100 kHz after three bus errors. Address and errors are logged
every 10 s.

**Status, 12 December 2026:** running on the owner's board. The display answers at 0x3C,
19 frames/s, no bus errors, slowest draw 3 ms; the owner confirmed the picture. Saved
settings came back after a firmware update and restart. Sequences are loaded; their look was
checked in a desktop simulation only.
Encoder and volume code is untested because the parts are not fitted.
