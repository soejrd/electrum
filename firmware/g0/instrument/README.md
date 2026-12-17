# Instrument panel

Panel program for the [instrument](../../seed/instrument/README.md). It reports held buttons
to the Seed and draws what comes back: the emulator's screens and the 26 lights. It holds no
musical state.

It does own the look: display level, screen saver, light level and light colours. SETTINGS >
SYSTEM on the Seed edits them; while that page is open the panel takes them from screen bytes
122..125 at once and writes them to its settings store 2 s after the last change. The store is
shared with the [diagnosis](../diagnosis/README.md) Settings screen (same record, same colour
scheme names), which also sets inversion. Once a second the panel reports its look as
`!sDDSSLLCCKK`, so the Seed's menu starts from what is kept.

The link is in `../common/link.h`. Packets arrive by DMA. Without packets for three seconds
the panel alternates between DMA and plain reading, so `md-boot` still gets through if one of
them fails. The button that wakes the screen also does its normal job.

Every 10 s it logs power, good and damaged packets, presses, frames and bus errors.
