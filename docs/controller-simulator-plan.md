# Lightweight controller simulator

> **26 October 2026:** Original simulator plan; S1–S3 now exist. Current engine hardware is Seed Rev5, with the retained G0B1 panel MCU. The desktop SC/browser simulator remains a development reference; port production behavior to Seed and panel rendering/scanning to G0B1. See [TASKS.md](../TASKS.md).

21 October 2026. Requested development tool for the custom instrument while PCBs are being ordered. This is a plan, not an implemented simulator or a final choice of application language.

## Purpose

Develop panel interactions, pages and instrument state on Mac, then use the same application behavior with the physical panel and Pi. Run real audio through the local SuperCollider engine. Do not emulate the Pi CPU, Linux, GPIO, electrical scanning or audio drivers.

Use the supplied [SVG](../reference/md-controller-0.39.svg) as the panel background with interactive overlays; the [PNG](../reference/md-controller-0.39.png) is the visual reference. The SVG coordinate space is 2150×1110. Keep original artwork unchanged and store control hit regions in a separate manifest with stable IDs.

The artwork shows A–H parameter encoders, LEVEL / DATA, MASTER, transport, sixteen step buttons, page buttons, modifiers and a central cluster with some unlabeled buttons. Hardware notes describe nine encoders plus a separate analog master-volume potentiometer. Treat MASTER accordingly, not as a tenth encoder. Do not invent functions for the unlabeled buttons; assign neutral physical IDs until confirmed. Reconcile the full map with the latest PCB design before mapping GPIOs.

## Proposed boundary

| Component | Responsibility |
| --- | --- |
| Browser panel | Artwork, physical button down/up, signed encoder detents and push events, LED output, enlarged pixel display; optional event inspector |
| Local bridge | Translate browser messages to the application's commands and return authoritative state; localhost only initially |
| Instrument application | Gesture interpretation, selected page/track, pattern data, parameter edits, sequencer and audio scheduling |
| SuperCollider server | Existing native voice plugin and audio processing |
| Future G0B1 adapter | Convert scanned hardware controls into equivalent input events, and apply display/LED output |

Recommendation: start with plain browser HTML/CSS/JavaScript and the SVG rather than a large UI framework. The bridge implementation should follow the sequencer's actual command boundary; do not choose an additional application runtime just to draw buttons. A WebSocket bridge is a proposed browser connection, not a requirement to rewrite the sequencer in JavaScript.

The browser must not own a second pattern, lock resolver or musical clock. When backgrounded, disconnected or closed, it must not disrupt audio timing. After reconnecting, request an authoritative snapshot rather than replaying stale edits. Distinguish a disconnected display from stopped transport.

## Input and output contract

First define logical physical IDs independent of SVG object IDs and GPIO numbers. Example events: `button {id, down}`, `encoder {id, delta}` and encoder push as a button. Include a protocol version and event ordering information. The application interprets combinations such as held step plus encoder rotation; the frontend must not convert them directly into its own parameter-lock implementation.

Support pointer down/up, pointer capture, keyboard press/release, and a practical way to hold a step while turning an encoder with one mouse (for example keyboard-held steps). Release held inputs on focus loss, pointer cancellation and disconnect. Do not let OS key repeat generate repeated button-down transitions. Make encoder detents discrete; acceleration policy belongs to the shared application behavior.

Output includes LED colors/brightness, transport/playhead state, and display content. LED appearance is an approximation; actual brightness, scanning, debounce and hardware latency need physical tests.

Display preview must show 128×64 monochrome pixels at integer scaling, with a correctly proportioned 2:1 active area inside the artwork's display opening. Do not stretch text to fill an approximate panel cutout.

Existing hardware docs say the Pico owns display rendering. Keep that constraint visible: first define semantic display state, then choose a portable renderer that can be exercised on desktop and used by the Pico (a shared renderer compiled for desktop/browser is one option). A temporary browser renderer must be labeled provisional and kept small. Do not silently adopt Pi-generated framebuffers as the final UART protocol; that changes the current division of responsibility. Rendering ownership and transport budget need a separate decision before implementing all pages.

This simulator can validate application behavior and, later, portable rendering code. It does not execute the complete Pico firmware or validate its drivers.

## Delivery sequence — one task, then return

### S1: interactive panel shell, without audio

This can run alongside the sequencer work because it only introduces the frontend and a small event contract. Own new files under `simulator/`; coordinate any shared-doc edits with the other agent.

Build a locally served panel using the existing artwork. Map the visible controls to a manifest, support press/release and encoder rotation/push, show an event inspector, and provide a diagnostic 128×64 screen plus test LED states. Make unlabeled controls visibly identifiable in diagnostic mode, without inventing their musical function. A browser reload can reset diagnostic state; persistence is unnecessary.

Verify hit regions at multiple sizes, correct screen aspect/pixels, held-button plus encoder gestures, keyboard release, focus loss and pointer cancellation. Provide one launch command and explain interaction controls. No audio, sequencer, pattern state or fake musical workflow in this task. STOP, show the shell to the owner and report unknown mappings.

### S2: connect the proven sequencer slice

Prerequisites: S1 accepted and the [two-track sequencer task](mac-sequencer-task.md) completed. Add the local bridge and connect only transport, track selection, sixteen trigs, a SOURCE page for the eight voice parameters, held-step lock editing and lock bypass. Propose and document exact gestures before treating them as final product behavior.

Display base versus locked values and current step from authoritative application state. The same application handles CLI and panel commands. Verify disconnect/reconnect, closing/backgrounding the browser during playback, and simultaneous held controls. Stop and return after this one playable interaction slice; do not implement all pages.

### S3: establish the shared display renderer

Choose the desktop/Pico rendering boundary, font, pixel layout and display update contract using one SOURCE page. Measure or budget transport volume using the actual selected serial settings. Demonstrate that identical display state produces the same 128×64 pixels in desktop and MCU-target builds where feasible. This is a distinct task before expanding page coverage.

### S4: attach the real panel

Once hardware is available, replace simulated input/output with a Pico transport adapter while keeping the application commands and musical state unchanged. Bring up scanning, encoders, LEDs and display incrementally. Test physical timing, electrical behavior and rendering on hardware; simulator success cannot establish them.

## Agent handoff for the next simulator task

The owner reports the TRX-SD integration and two-track sequencer tasks complete. See `firmware/docs/sequencer.md` for the implemented command surface and the provisional one-step parameter-lock lead. S1 remains independent of audio; connecting the sequencer belongs to S2.

> Read this plan, `hardware.md`, `docs/hardware/display.md`, `docs/hardware/controls.md`, and the controller artwork. Implement **S1 only** under `simulator/`. Keep it a lightweight local browser tool with no external hosted service or heavyweight framework. Preserve original artwork and unrelated work. Do not implement the bridge, audio, sequencer, production page renderer or Pico firmware. Provide launch instructions and verify the listed input interactions and display geometry. STOP after showing the interactive shell and reporting results, limitations and unknown control mappings. Wait for the owner before S2.
