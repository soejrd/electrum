> **Production target:** H743 owns musical state/audio; G0B1 owns the real panel. This simulator still runs its existing SuperCollider/browser reference. No STM32 hardware adapter is implemented by these launch instructions.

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

## Interaction checklist (provisional gestures)

These gestures are an S2 proposal, not settled instrument behavior:

- [ ] Click PLAY, then STOP. Start/stop again: pattern edits and lock bypass survive; restart begins at step 1. The application owns its Synths and clock.
- [ ] Hold TRACK with the mouse and press **1** or **2** on the keyboard (or use a second pointer on step 1/2) to select track 1 EFM-BD or track 2 TRX-SD. Those selection presses do not toggle trigs. Green bank indicator 1/2 marks the selected track.
- [ ] Tap a step: its trig toggles **on release**. Deferred toggle distinguishes a tap from a lock gesture without undoing an early edit. Green = trig; amber = trig with stored locks; muted amber = bypassed stored locks; white = last dispatched boundary.
- [ ] Turn A–H using wheel over the encoder, or Tab to focus and Left/Right. No step held means edit that track's base, one unit per detent, clipped by the application to 0–127.
- [ ] Hold **1–8** for steps 1–8; **Q W E R T Y U I** for steps 9–16. Turn A–H while holding: edit the stored lock, starting from the existing lock or base if absent. Release does **not** toggle the trig. Multiple held steps each receive the detent; each captures its original track. A non-trig step may store a lock but does not sound until its trig is enabled; no lock-only-hit behavior is added.
- [ ] Hold track 1 step 5 and turn A: compare PTCH base with its stored lock in the SOURCE table. Hold track 2 step 13 and turn B to edit the default snare decay lock. The table reports base, stored lock and effective edit value separately; when several steps are held it shows the most recently pressed one and its captured track.
- [ ] Press MODE to bypass locks, then again to restore. Stored values remain visible while held; effective values use base during bypass. The mode LED is green when enabled, orange when bypassed.
- [ ] Hold a step and switch windows, cancel the pointer or press Release all: the gesture is cancelled without toggling a trig. Keyboard repeat does not create repeat presses.
- [ ] Disconnect the tab/network while holding, then reconnect/reload: held inputs clear, no queued edits are replayed, and the application snapshot restores the current state. A disconnected screen is explicitly labelled; it does not claim transport stopped.
- [ ] Background or close the browser while playing: audio continues. Reopen the URL to resume observing the same application state.

SOURCE is the only page. Other page buttons, direction buttons, record, SHIFT, LEVEL/DATA, MASTER and encoder pushes remain physical events with no musical action in S2. They do not pretend to implement another workflow. Tab + Space/Enter operates buttons; pointer capture releases outside hit regions. Below 960 px the panel scrolls horizontally to retain usable targets.

## Ownership and protocol

`panel.scd` is an application-side physical gesture adapter. It calls **the existing MDSequencer command and snapshot API** (`toggleTrig`, `setBase`, `setLock`, `setLockEnabled`, `selectTrack`, `effectiveValues`, `snapshot`). MDTwoTrack owns live Synths; its existing stop/start methods free/recreate audio resources. While stopped, an MDSequencer using the same pattern supplies commands/snapshots without audio resources. It holds no second pattern and does not implement lock resolution. `~mdPanelSequencer.value` and `~mdPanelSnapshot.value` expose those same objects/commands within the application process.

`bridge.py` serves only the panel assets on loopback and transports ordered requests to the private language port using OSC. It holds no pattern, parameter cache, musical timer or resolver. Browser `connection.js` serializes physical input and snapshot requests, drops unsent events after a connection failure, and fetches fresh snapshots on reconnect. There are no mutation retries after ambiguous timeouts. Protocol fields are version 1, session UUID, monotonic event `seq`, physical `type/id`, `down` or signed `delta`. The application deduplicates old sequences per session. Snapshot polling is ~10 Hz for feedback only; the existing TempoClock schedules audio independently.

Application-side gesture sessions expire after 2 seconds without requests, including if the bridge dies. Blur/visibility loss/pointer cancellation send an explicit cancellation, and page exit also attempts a release beacon. Releases never stop audio. Inputs from separate browser sessions do not share holds; application selection and pattern state are shared. A snapshot/connection timeout clears local holds. This is localhost development transport, not a network deployment or final UART protocol.

The snapshot's `step` means **next boundary** in the existing API. The adapter exposes `playhead` as the last dispatched boundary (`step - 1`, wrapping), or -1 when stopped. This is application scheduling state, not a measured DAC position. The 128×64 display and SOURCE table render authoritative values; there is no optimistic pattern state in the browser. In base-edit mode the table shows base; holding a step shows its stored lock alongside application-resolved effective values. Neither view claims to measure the voice's ringing tail. LED colors are approximations.

The monochrome display remains a small **provisional browser renderer**, integer scaled and 2:1 within the artwork opening; Pico retains final rendering ownership. Shared rendering/font/transport design is S3 and has not been implemented.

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
