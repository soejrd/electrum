Historical reference; relative paths describe the original directory. Current development instructions are in the owning subtree README.

## TRIGGER page — 13 November 2026

Press TRIGGER; A–D are ROOT, VEL, LEN, COND. ROOT is MIDI note 0–127, VEL 0–127, LEN 1–127 units of 1/16 sequencer step (16 is one full step), COND 0–100%. E–H are blank and inactive. Press SYNTH to return. With RECORD on, hold one or more steps and turn A–D to store trigger locks; release does not toggle those steps. Base settings and SYNTH locks remain separate. Disabling a trig clears both pages' locks. Probability is decided once for the hit by the audio engine.

FM+STAT uses oscillator note pitch and a tempo-resolved gate. Initial MD ROOT transposition uses playback-rate interpolation relative to note 60, independently of SOURCE PTCH; it also changes the drum envelope's duration and has no anti-alias filter yet. One-shot drum gates do not cut tails. These limits should be judged in the owner's listening test. Terminal checks: `python3 simulator/tests/native_trigger.py` exercises the native engine without audio-device/browser access, including source/trigger separation, held-step locks, bounds and 0/100% audible-output behavior. The 40-byte display snapshot accepts v3 with page identity; legacy SOURCE v2 remains supported.

## FM+STAT — 13 November 2026

Track 3 now hosts the first MONO2K synth, FM+STAT, alongside kick (1) and snare (2). In track view press 3; while editing use TRACK + 3. Turn A–H for 1FRQ, 1FIN, 1ENV, 1FB, 2FRQ, 2VOL, TONE, TUNE; held-step locks work on this track as on drums. The initial demo plays C3 with a 200 ms gate; the trigger page's editable note/gate/velocity controls remain future work. These are three fixed machine assignments, not the final arbitrary machine selector. Gate/velocity use an initial local amplitude wrapper, not MONO2K's full amp/filter/FX chain. STATE resets on restart; refresh the page after updating.

The extracted fixed-point oscillator/tables are from MONO2K `95d5763` under GPL-3.0-only, documented in `firmware/vendor-src/mono2k/README.md`. Independent instance state and 16-sample internal cadence are preserved across host callback sizes. Exact oscillator parity against the pinned upstream `mach_block` passes at neutral parameters after the initial local attack ramp. Native core/FM tests pass, including chunk invariance, gate release and zero velocity. No browser automation or Seed performance claim.

# Native live emulator — 13 November 2026

Run `simulator/start.sh` on macOS, then open **http://127.0.0.1:8766/simulator/**. The launcher builds the self-contained `PANEL` voice set (EFM-BD + EFM-SD) and starts native 44.1 kHz stereo audio with the built-in macOS AudioQueue API. Requires CMake, an Apple C/C++ toolchain and Python 3. No SuperCollider, private sound tables or pip packages. Ctrl-C stops the server and disposes its audio queue. Edits are in memory only.

Press PLAY to hear the initial kick/snare pattern. RECORD toggles step editing; tap steps to toggle, or hold one/more and turn A–H to create source locks. With RECORD off, step buttons 1/2 select tracks. TRACK + 1/2 selects while editing. SHIFT + TRACK + 1/2 toggles track mute (initial shortcut). LEVEL / DATA changes tempo. The remaining fourteen tracks and machine assignment await later cards. PERFORM/SETTING and other unimplemented pages have no action yet. No lock-bypass action is assigned to PERFORM.

Artwork is `reference/md-controller-0.40.svg`: PERFORM replaces MODE, shifted TRACK is MUTE, SETTING replaces FILL, SOURCE is labeled SYNTH, and the two PERFORM LEDs are removed. Physical event IDs retain `source` for compatibility. Resonators, performance effects and MONO2K machines remain later scope.

`firmware/tools/md_live.cpp` owns sample-clock sequencing, patterns, source locks, mute, and audio rendering using the shared core. A bounded SPSC command ring transfers ordered edits from the Python adapter; the callback does not run Python or allocate. Published atomic snapshots use a version check for consistency. The Python adapter owns input sessions, gesture capture and display feedback, not a second musical pattern or clock. Audio continues with a background/closed browser. Reload/reconnect cancels held gestures and reads authoritative state; mutations are not replayed after ambiguous failures.

This first live host uses macOS AudioQueue rather than adding miniaudio; other operating systems still need their audio adapter. Both voices use the existing C synthesis; EFM-SD replaces the private-table TRX-SD for a reproducible checkout. Monitoring mix gain is conservative and fixed; MASTER is not connected yet. The launcher refuses an occupied port. Run the original SC reference through `simulator/start-sc.sh` if needed; its historical behavior notes follow.

Checks: native PANEL build and core tests pass; Python syntax checks pass; shared display builds for native/WASM. A brief browser check reached live playback and exposed missing EFM-SD display metadata, now added. The owner will perform browser/audio acceptance; no loopback latency or sustained-load result is claimed.

---

# S3 shared SOURCE renderer

> **Production target:** H743 owns musical state/audio; G0B1 owns the real panel. This simulator still runs its existing SuperCollider/browser reference. No STM32 hardware adapter is implemented by these launch instructions.

The live panel now uses portable C compiled to browser WebAssembly; the same source compiles for Pico 2 Cortex-M33. Launch remains `simulator/start.sh`. See [display/README.md](display/README.md) for the semantic state contract, framebuffer packing, licenses, visual deviations, target-build evidence and traffic budget. Compare the supplied artwork with pixel-rendered states at `/simulator/display/review.html`.

RECORD now toggles the owner-confirmed modes: off = track view, on = step editing. The checklist below reflects this. The old provisional browser text renderer described in the historical S2 notes has been replaced; G0B1 owns rendering on the selected hardware; the existing Cortex-M33 object remains evidence for the earlier target only. S4 is not implemented.

# S2 — local playable SOURCE slice

S1 artwork, 960 px panel limit, hidden region labels, keyboard controls and direction IDs are preserved. All adapter/frontend work lives under `simulator/`. Original artwork, sequencer classes, per-hit latch/DSP and Pico code are unchanged.

## Launch / stop

From the repository root:

```sh
simulator/start.sh
```

Open **http://127.0.0.1:8766/simulator/**. Requires Python 3, SuperCollider.app and the existing built `firmware/build/libMDVoices.scx`. If the plugin is missing, follow `firmware/README.md` before launching. No npm dependencies, install or build for the simulator.

Press **Ctrl-C in the launch terminal** to stop the bridge, application and its private audio server. Closing the browser intentionally leaves playback running. The session starts with transport stopped; PLAY makes sound. No settings or pattern edits survive stopping the application process.

The session owns private scsynth UDP 57140, sclang UDP 57141 and HTTP 8766. It refuses occupied ports and does not attach to the CLI demo or SC IDE. To run multiple independent sessions, override `MD_PANEL_AUDIO`, `MD_PANEL_OSC`, `MD_PANEL_HTTP`. `SC_APP` overrides the SuperCollider app path; `MD_TEMPO` sets initial tempo. `MD_PANEL_SILENT=1` is an explicitly labelled development mode using the real sequencer/driver with its null sink; normal launch uses live audio.

## Interaction checklist

RECORD/default behavior is owner-confirmed. Remaining shortcuts are provisional:

- [ ] Click PLAY, then STOP. Start/stop again: pattern edits and lock bypass survive; restart begins at step 1. The application owns its Synths and clock.
- [ ] Press RECORD to enter step editing (red LED on), press again to return to default track view (LED off). Default buttons 1/2 select the available tracks; LEDs pulse on dispatched track hits. Buttons 3–16 await additional tracks.
- [ ] In record mode, hold TRACK with the mouse and press **1** or **2** on the keyboard (or use a second pointer on step 1/2) to select track 1 EFM-BD or track 2 TRX-SD. Those selection presses do not toggle trigs. Green bank indicator 1/2 marks the selected track.
- [ ] In record mode, tap a step: its trig toggles **on release only for taps shorter than 0.5 seconds**. Longer holds leave it unchanged. Disabling a step immediately clears all its locks; re-enabling starts clean. Deferred toggle distinguishes a tap from a lock gesture without undoing an early edit. Green = trig; amber = trig with stored locks; muted amber = bypassed stored locks; white = last dispatched boundary.
- [ ] Turn A–H using wheel over the encoder, or Tab to focus and Left/Right. No step held means edit that track's base, one unit per detent, clipped by the application to 0–127.
- [ ] In record mode, hold **1–8** for steps 1–8; **Q W E R T Y U I** for steps 9–16. Turn A–H while holding: edit the stored lock, starting from the existing lock or base if absent. Release does **not** toggle the trig. Multiple held steps each receive the detent; each captures its original track. A non-trig step may store a lock but does not sound until its trig is enabled; no lock-only-hit behavior is added.
- [ ] Hold track 1 step 5 and turn A: compare PTCH base with its stored lock in the SOURCE table. Hold track 2 step 13 and turn B to edit the default snare decay lock. The table reports base, stored lock and effective edit value separately; when several steps are held it shows the most recently pressed one and its captured track.
- [ ] Press MODE to bypass locks, then again to restore. Stored values remain visible while held; effective values use base during bypass. The mode LED is green when enabled, orange when bypassed.
- [ ] Hold a step and switch windows, cancel the pointer or press Release all: the gesture is cancelled without toggling a trig. Keyboard repeat does not create repeat presses.
- [ ] Disconnect the tab/network while holding, then reconnect/reload: held inputs clear, no queued edits are replayed, and the application snapshot restores the current state. A disconnected screen is explicitly labelled; it does not claim transport stopped.
- [ ] Background or close the browser while playing: audio continues. Reopen the URL to resume observing the same application state.

SOURCE is the only page. Other page buttons, direction buttons, SHIFT, LEVEL/DATA, MASTER and encoder pushes remain physical events with no musical action in S2. They do not pretend to implement another workflow. Tab + Space/Enter operates buttons; pointer capture releases outside hit regions. Below 960 px the panel scrolls horizontally to retain usable targets.

## Ownership and protocol

`panel.scd` is an application-side physical gesture adapter. It calls **the existing MDSequencer command and snapshot API** (`toggleTrig`, `setBase`, `setLock`, `setLockEnabled`, `selectTrack`, `effectiveValues`, `snapshot`). MDTwoTrack owns live Synths; its existing stop/start methods free/recreate audio resources. While stopped, an MDSequencer using the same pattern supplies commands/snapshots without audio resources. It holds no second pattern and does not implement lock resolution. `~mdPanelSequencer.value` and `~mdPanelSnapshot.value` expose those same objects/commands within the application process.

`bridge.py` serves only the panel assets on loopback and transports ordered requests to the private language port using OSC. It holds no pattern, parameter cache, musical timer or resolver. Browser `connection.js` serializes physical input and snapshot requests, drops unsent events after a connection failure, and fetches fresh snapshots on reconnect. There are no mutation retries after ambiguous timeouts. Protocol fields are version 1, session UUID, monotonic event `seq`, physical `type/id`, `down` or signed `delta`. The application deduplicates old sequences per session. Snapshot polling is ~10 Hz for feedback only; the existing TempoClock schedules audio independently.

Application-side gesture sessions expire after 2 seconds without requests, including if the bridge dies. Blur/visibility loss/pointer cancellation send an explicit cancellation, and page exit also attempts a release beacon. Releases never stop audio. Inputs from separate browser sessions do not share holds; application selection and pattern state are shared. A snapshot/connection timeout clears local holds. This is localhost development transport, not a network deployment or final UART protocol.

The snapshot's `step` means **next boundary** in the existing API. The adapter exposes `playhead` as the last dispatched boundary (`step - 1`, wrapping), or -1 when stopped. This is application scheduling state, not a measured DAC position. The 128×64 display and SOURCE table render authoritative values; there is no optimistic pattern state in the browser. In base-edit mode the table shows base; holding a step shows its stored lock alongside application-resolved effective values. Neither view claims to measure the voice's ringing tail. LED colors are approximations.

The monochrome display uses the shared C renderer, integer scaled and 2:1 within the artwork opening. Long needles remain inside the circles; the changed control shows an inverted numeric label for two seconds after its last detent, then its normal name.

## Verification actually run

Against the real private SuperCollider server at 44100 Hz, with the existing plugin:

- Track 1/2 selection, independent trig edits, all eight SOURCE base edits on track 2 without altering track 1.
- Existing snare DEC lock increments from stored 30 to 31 while base stays separate; two simultaneously held steps acquire locks without changing their trig state.
- Lock bypass retains every stored lock and reports base as the effective held-step value; re-enable preserves locks.
- A held step retains track 1 when selection changes to track 2; table shows its original track.
- Blur and pointer cancellation clear holds without a trig commit; application-side session expiry was also verified after 2.3 s without heartbeat; offline/reconnect clears holds and restores authoritative state; a new tab restores playback, selection and locks. Start/stop/start retains the same pattern.
- Real driver progression while the entire browser page was frozen (~2.9 s) and then closed (~2.9 s). A test-only output tap recorded 7.163 s of stereo 44100 Hz audio, with non-silent audio in every complete 500 ms window (RMS 0.094–0.154). This is a bounded continuity test, not proof of zero jitter, sample alignment or hardware latency. No DSP/latch changes or revalidation claims are made.

Reproducible development tests require optional Playwright plus installed Chrome. Start a **fresh** application session (the tests edit its in-memory pattern), compile the test-only recording tap, then run:

```sh
mkdir -p /tmp/md-panel-s2-probe
MD_PROBE_DIR=/tmp/md-panel-s2-probe /Applications/SuperCollider.app/Contents/MacOS/sclang -D -u 57143 simulator/tests/audio-probe.scd
NODE_PATH=<directory-containing-playwright> node simulator/tests/s2.cjs
python3 simulator/tests/check_audio.py
python3 simulator/tests/lease.py
```

The recording tap is loaded only by the tests, never by the application. Test artifacts go to `/tmp/md-panel-s2-probe/`; `screenshot.png` is the browser preview. `verify.cjs` additionally checks physical input ordering and all hit-region centres at desktop/mobile sizes, strict monochrome framebuffer, 2:1 geometry and integer scaling.

Unknowns retained from S1: artwork has 36 standalone buttons versus 35 in hardware notes; physical/GPIO and final LED mappings need PCB reconciliation. Direction IDs are owner-confirmed up/left/down/right. No persistence, other pages, DSP/latch edits, production renderer or Pico firmware. **Stop here: S2 requires owner review before another slice.**
