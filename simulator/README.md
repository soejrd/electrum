# Emulator

Run `simulator/start.sh` from the repository root on macOS, then open [the panel](http://127.0.0.1:8766/simulator/). Requires CMake, Apple C/C++ tools, Python 3 and the local private MD tables in `reference/out`; no SuperCollider or pip packages. Ctrl-C stops it. Closing the browser leaves audio running; the active pattern’s latest working checkpoint is restored on restart. The launcher refuses an occupied port.

## Controls

- PLAY/STOP control transport; LEVEL/DATA changes tempo outside the picker. RECORD toggles step editing.
- Default trig buttons select tracks 1–16; TRACK + TRIG selects a track while editing. Tracks 1–3 start with EFM-BD, EFM-SD and FM+STAT; tracks 4–16 have empty patterns.
- In RECORD, tap a step under 0.5 seconds to toggle it. Hold steps and turn encoders for locks; longer holds do not toggle. Disabling a trig clears both lock banks.
- SYNTH A–H edit source parameters. TRIGGER A–D edit ROOT, VEL, LEN and COND; see [units](../firmware/requirements.md#panel-behavior). E–H are inactive on TRIGGER.
- FILTER cycles page 1 (BASE/WIDTH filter) and page 2 (resonator). A–H follow the [specified layouts](../firmware/requirements.md#filter-pages); both support held-step locks. FILTER+NO reloads the page that was active before the chord.
- SHIFT+SYNTH opens machine selection at the current assignment: MD → TRX/EFM/PI → voice, or M2K → synth. LEFT/RIGHT changes column; UP/DOWN or DATA changes selection. Family changes preserve the voice type where possible. YES assigns from any column; NO moves left or exits at the first column. Assignment resets voice/source settings and source locks, preserving trigs, trigger settings/locks and mute. The waveform is decorative.
- SHIFT+TRIG toggles mute directly. SHIFT+TRACK opens MUTE; NO closes it. Inside, TRIG toggles immediately; SHIFT+TRIG prepares toggles committed together on SHIFT release. `-` means muted, `+` prepared unmute, `X` prepared mute. Cancellation/disconnect discards preparation.
- SHIFT+YES temporarily saves the whole active pattern; SHIFT+NO restores it, falling back to the permanent save. SOURCE+NO / TRIGGER+NO reload that page; TRACK+TRIG+NO reloads the track sound from the same baseline.
- SETTING opens the single-pattern storage menu: save/reload whole pattern, kit or sequence. UP/DOWN or DATA selects; YES opens confirmation, YES commits, NO cancels. SHIFT+SETTING saves the whole active pattern directly. SAVED/RELOADED/error notices dismiss on the next input. A first whole-pattern save is needed before partial saves or permanent reloads.
- SHIFT+FILTER opens AMP (repeated presses stay on AMP); plain FILTER returns to FILTER page 1. The shared FILTER LED lights for AMP. AMP edits ATK, DEC, CURV, TYPE / AMF, AMD, PAN, VOLUME. TYPE selects ONE/GATE/LOOP; SHIFT+AMF steps through tempo divisions. FILTER+NO reloads AMP when starting on that page. AM is bipolar; AMF reaches 3 kHz. See [AMP design](../docs/firmware/signal/amp.md) for ranges and behavior.
- PERFORM, other pages and physical MASTER control are not connected yet. Full project/bank/preset management is still pending.

Storage is local in ignored `firmware/state/`: working checkpoints are separate from permanent saves, temporary snapshots clear on restart. Checkpoints run every 0.5 seconds and on clean exit. See [storage details](../firmware/README.md#pattern-storage).

## Development

[Firmware README](../firmware/README.md) owns architecture, build and interaction checks. `native.py` manages transport sessions and projects C++ snapshots; `app.js` handles physical input/feedback, `connection.js` requests/reconnect, `manifest.js` hit regions and `style.css` presentation. Artwork: `reference/md-controller-0.40.svg`; SYNTH's physical ID remains `source`.

Pixels come from the [shared C renderer](display/README.md). After display changes run `sh simulator/display/build.sh` and `node simulator/display/test.mjs`. Browser/listening acceptance is separate from terminal checks. `start-sc.sh` retains the older SuperCollider comparison host.
