# SuperCollider reference demos

For the current emulator, use [simulator/start.sh](../../simulator/README.md). These older demos require SuperCollider and the plugin built in `firmware/build`.

| File | Purpose |
| --- | --- |
| `01_single_voice.scd` | EFM-BD fingerprint |
| `02_triggering.scd` | Impulses, held gates and microtiming |
| `03_voice_sweep.scd` | Wrapped reference voices |
| `04_stress.scd` | Track filters/drive, sends and master effects workload |
| `05_two_track.scd` | EFM-BD/TRX-SD sequencer with locks |

From the repository root, `firmware/legacy-sc/scripts/md_stress.sh` runs the stress demo; stop with Ctrl-C or `firmware/legacy-sc/scripts/md_stop.sh`. `MD_TRACKS=20` selects twenty voices; `MD_RECORD=1` records twenty seconds to `~/md_stress_live.wav`.

`firmware/legacy-sc/scripts/md_sequence.sh` runs the two-track demo; stop with Ctrl-C or `firmware/legacy-sc/scripts/md_sequence_stop.sh`. `MD_TEMPO=96` changes tempo; `MD_RECORD=1` records eight seconds to `~/md_two_track.wav`.

Both launch a private 44.1 kHz server (`MD_PORT`, defaults 57130/57131). [Reference checks](../tests/README.md) cover locks and startup. The demos are not Seed capacity evidence or the current effects implementation.
