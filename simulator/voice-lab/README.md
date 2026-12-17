# Voice lab

Listen to a voice as built for the desktop (A, exact) against the trimmed Seed voice
(B, `MD_VOICE_TRIM=1`, see `reference/machines/common/md_sleep.h`): the same knobs and
hits go to both.

```sh
cd simulator/voice-lab
npm run build   # exact.wasm and trim.wasm; needs reference/out and clang + wasm-ld (Homebrew llvm/lld on macOS)
npm run dev     # http://localhost:5174/simulator/voice-lab/
```

- **Encoders:** drag up/down (Shift for fine), scroll wheel, double-click for the default
  (`firmware/machines.json`).
- **Hits:** Trigger (Space) or Auto at a 16th, quarter or one per bar.
- **A/B:** the A/B button (keys A and B) jumps the crossfader; the crossfader mixes
  linearly between them. *Play A−B* plays only the difference, +0/+20/+40 dB, so you can
  hear what trimming changed. *Last hit* gives the difference against the hit's level.
- **Measure CPU:** renders 20 s of the current voice and knobs in the browser, A and B,
  at one hit per bar and on every 16th. Browser numbers are only a ratio; the board
  figures come from `firmware/seed/voice-bench`.

The picker lists the voices changed in the latest round of trimming (`CHANGED` in
`app.js`); tick *All voices* for the rest. Voices marked ● are trimmed; for the others A
and B are the same. *Randomize knobs* (key R) sets every knob at random and, with Auto
off, plays a hit.

`exact.wasm` and `trim.wasm` contain the private tables from `reference/out`: they are
ignored by git. Never commit or publish them, and do not host this page.
