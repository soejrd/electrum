# Panel light show and button test

Five RGB effects in which every button reacts; also the first check of the button
matrix. Each press is logged with switch, row, column and a tested count out of 36.

Build, embed in the [Seed flasher](../../seed/g0-flasher/README.md) and load:

```sh
make -C firmware/g0/light-show GCC_PATH=/tmp/md-arm-gnu/bin
make -C firmware/seed/g0-flasher G0_IMAGE=../../g0/light-show/build/light_show.bin \
  LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin
```

| Button | Action |
| --- | --- |
| SW32 / SW34 (middle block, lower left / right) | Previous / next effect |
| SW36 / SW33 (middle block, upper / lower middle) | Brighter / dimmer |
| SW35 / SW37 (middle block, upper left / right) | Ripple burst / lights out |
| SW44 / SW43 / SW42 (small, top / bottom / middle) | Colours forward / back / speed |
| Any other | Coloured ripple from that button |

Effects: rainbow flow, pond, aurora, a 130 BPM step sequencer (SW1-16 toggle steps)
and catch the light (press the step under the moving dot; it speeds up).

- **Brightness:** starts at 12 of 255, hard limit 40. Colours use a constant-current
  wheel. LEDs blank after two failed power checks (same limits as the LED test).
- **Matrix wiring:** the fabricated board uses the optimised assignment in
  [routing optimization](../../../docs/hardware/routing-optimization.md#assignment-to-implement),
  not `docs/hardware/matrix-map.csv`. Presses in physical order on 12 December 2026 matched
  it for all 36 buttons. The program can still switch to the original assignment.
- `../common/panel.h` holds the shared hardware code. The LED test was moved onto it
  after its board run; that rebuilt version compiles but has not been rerun.

**Status, 12 December 2026:** running on the owner's board. All 36 buttons register, each
at its expected position. Power check stayed good with brightness at the limit of 40
(USB input 5.23 V). Simultaneous presses and encoder pushes are not tested.
