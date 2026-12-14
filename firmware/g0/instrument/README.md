# Instrument panel

Panel program for the [instrument](../../seed/instrument/README.md). It reports held buttons
to the Seed and draws what comes back: the emulator's screens and the 26 lights. It holds no
musical state. Screen contrast, inversion, timeout and light brightness are the ones last set
on the [diagnosis](../diagnosis/README.md) Settings screen; there is no settings screen here.

The link is in `../common/link.h`. Packets arrive by DMA. Without packets for three seconds
the panel alternates between DMA and plain reading, so `md-boot` still gets through if one of
them fails. The button that wakes the screen also does its normal job.

Every 10 s it logs power, good and damaged packets, presses, frames and bus errors.
