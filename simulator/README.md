# Native browser-panel emulator

Run from the repository root on macOS:

```sh
simulator/start.sh
```

Open http://127.0.0.1:8766/simulator/ yourself. Requires CMake, Apple C/C++ tools and Python 3; no SuperCollider or pip packages. Ctrl-C stops the emulator. Closing the browser leaves audio running. Restart loses edits. The launcher refuses an occupied port.

## Controls

- PLAY/STOP control transport. RECORD switches between track selection and step editing.
- Default buttons 1–3 select EFM-BD, EFM-SD and FM+STAT. While editing use TRACK + 1–3; SHIFT + TRACK + 1–3 mutes.
- In RECORD, tap a step under 0.5 seconds to toggle it. Hold steps and turn encoders for locks; longer holds do not toggle. Disabling a trig clears both lock banks.
- SYNTH uses A–H for source controls. TRIGGER uses A–D: ROOT (MIDI 0–127), VEL (0–127), LEN (1–127, units of 1/16 step), COND (0–100%). E–H are inactive. Source/trigger locks remain separate.
- LEVEL/DATA changes tempo. PERFORM, SETTING, other pages and MASTER are not connected yet.

## Development

Read [firmware development](../firmware/README.md) for portable ownership and feature placement. `native.py` loads the native library, manages transport sessions/sequence deduplication and projects snapshots to JSON. Gestures live in C++ Controller; musical state and timing live in Instrument. Keep browser code free of musical decisions.

`app.js` handles physical input and panel feedback; `connection.js` handles requests/reconnect, `manifest.js` defines hit regions, `style.css` defines presentation. Artwork is `../reference/md-controller-0.40.svg`. The SYNTH physical ID remains `source`. Display pixels come from the [shared C renderer](display/README.md).

Terminal checks:

```sh
python3 -m py_compile simulator/native.py simulator/bridge.py
python3 simulator/tests/native_trigger.py
sh simulator/display/build.sh
node simulator/display/test.mjs
```

Leave browser/listening acceptance to the owner when requested. Historical SC interaction suites are not native acceptance tests. `start-sc.sh` runs the retained comparison reference; [historical notes](../docs/archive/pi-prototype/simulator-reference.md).
