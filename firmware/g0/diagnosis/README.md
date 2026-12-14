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
| 7 Beats | SW42 toggles TRX (steps 1–16) and Kits (1 EFM, 2 PI, 3 Stress 16, 4 EFM FX, 5 PI FX, 6 FX Eight). Repeat to stop. Grid, playhead, tempo and volume |
| 8 Settings | Screen brightness, invert, screen off after 1/5/15 min, light brightness, colours, effect, speed |

Buttons: SW32 / SW34 previous / next screen. On Settings, SW36 / SW33 choose a row and
SW35 / SW37 change it. On other screens SW35 is the next effect, SW36 / SW33 brighter /
dimmer lights and SW37 lights on/off. SW44 / SW43 next / previous colours and SW42 speed
work everywhere. When the screen has switched itself off, the first press only wakes it.
The PANEL RUN light is steady at a tenth brightness (full during the first two seconds).

On Beats, SW36 / SW33 set the volume and SW35 / SW37 the tempo. The sound comes from the Seed
program [panel-beat](../../seed/panel-beat/README.md); with another Seed program only the
lights run. The lights follow the beat until an effect is chosen; the music then goes on.
Effects 6-13 in Settings are running light patterns: chase, cross, march, stack, sparkle,
breathe, burst, orbit. Volume is saved with the settings; music never starts by itself.

Colour schemes are the `scheme` table in `main.c`: citrus (orange, yellow, cyan; default),
ember, amber, lagoon, ice, dusk, mint, rainbow. Settings are saved two seconds after the
last change by `../common/store.h`, in the flash page that the linker script leaves free and
the Seed flasher does not erase.

```sh
make -C firmware/g0/diagnosis preview     # all screens to build/preview.pgm, on the desktop
make -C firmware/g0/diagnosis GCC_PATH=/tmp/md-arm-gnu/bin
make -C firmware/seed/panel-beat \
  LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin
```

`../common/oled.h` drives an SSD1309 on I2C1 (PB6 SCL, PB7 SDA) at 400 kHz, address 0x3C or
0x3D. From `poll()` it sends, per 128x8 strip, only the first to the last changed column.
It retries a missing display every 0.5 s and falls back to 100 kHz after three bus errors.
Desktop test against a simulated bus and display: `ctest -R oled`.

`redraw_ms` in `main.c` sets the redraw pace per screen (20-100 ms). A button, knob or
playing step that changes the screen redraws it at once, at most every 16 ms.

Logged every 10 s, besides address and errors:

- `oled`: redraws requested, unchanged and changed; changed frames fully received; bytes
  including address and commands; share of time the bus was busy.
- `input`: longest gap between button scans; for presses that changed the screen, the time
  from the accepted press (after debouncing) to the finished frame.

**Status, 12 December 2026:** running on the owner's board. The display answers at 0x3C,
no bus errors; the owner confirmed the picture. Refresh rates since 14 December are in the
[handoff](../../seed/panel-beat/README.md#1-measure-and-improve-the-oled-refresh-rate). Saved
settings came back after a firmware update and restart. Beats play in
sync with the Seed.
Encoder and volume code is untested because the parts are not fitted.
