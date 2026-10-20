# Software

Initial research, 20 October 2026. No foundation selected or builds tested yet.

Foundation evaluation is deferred while we define the [instrument requirements](docs/instrument.md). The options below are candidates, not an architecture decision.

## Goal

A personal Elektron/Machinedrum-inspired instrument: step sequencing, parameter locks, predictable state, save/reload, and an entirely custom interface. Target hardware is the Pi 4B, Pico 2 panel controller, and 128×64 OLED described in [hardware.md](hardware.md). Reusing software must leave the musical behavior and display editable.

**Recommendation: evaluate Norns/Mosaic and Zynthian first.** Both offer substantial reuse, but neither is a demonstrated “70% finished” match for this panel. The remaining work could include the most important interaction and state semantics.

## Shortlist

| Foundation | What we could reuse | Fit and remaining work |
| --- | --- | --- |
| **[Norns](https://github.com/monome/norns) + [Mosaic](https://github.com/subvertnormality/mosaic)** | Scriptable instrument runtime; Mosaic supplies step locks, slides, trigless locks, song mode, undo/redo and save/load. Both repositories list GPL-3.0. | Best first investigation for Elektron-like sequencing. Mosaic expects Norns plus a 128-button Grid, so our panel needs a control/UI adaptation. It supports MIDI devices and internal Norns players; it is not a ready-made Machinedrum sound engine. Its manual also flags performance limits under heavy modulation. |
| **[Zynthian](https://github.com/zynthian/zynthian-ui) / [ZynSeq](https://github.com/zynthian/zynthian-ui/tree/vangelis/zynlibs/zynseq)** | Pi/Linux instrument hosting, routing, state management, and a C++ sequencer behind a Python UI. UI repository lists GPL-3.0. | Strongest integrated Pi starting point. [ZynSeq documents](https://wiki.zynthian.org/index.php/ZynSeq_User_Guide) patterns, arrangements, swing, probability, per-note timing/velocity/stutter, and snapshot persistence. Arbitrary synth parameter locks with our desired reset behavior are **not established** by the reviewed guide. Custom OLED UI and Pico integration remain work. |
| **[LMN-3](https://github.com/FundamentalFrequency/LMN-3-DAW)** | Editable C++ DAW built on JUCE/Tracktion; Raspberry Pi builds and a desktop hardware emulator are documented. Repository lists GPL-3.0. | Useful desktop/prototyping reference. Its DAW and graphical workflow need considerable adaptation for a tiny OLED. Elektron-style locks are unverified; build and dependency health need checking before adoption. |
| **[Deluge community firmware](https://github.com/SynthstromAudible/DelugeFirmware)** | Substantial editable sequencer/synth/sampler implementation; GPL-3.0. | Valuable reference, poor first Pi foundation: it targets the Deluge's Renesas processor and peripherals, using bare-metal C/C++ and assembly. Running it on Linux is a porting project. |

Two secondary options: [Zynthbox](https://zynthbox.io/) demonstrates a different front end over Zynthian engines, but targets a 1024×600 touchscreen and describes itself as beta and unsuitable for daily use. [ORAC](https://github.com/TheTechnobear/Orac) is an editable Pure Data modular sound platform with Pi support and presets; consider it for sound generation, with our sequencer and lock behavior still to build.

## Can we remove Zynthian's piano roll?

**Yes, by changing or replacing its interface.** The piano roll is an editor view, not a requirement for representing notes. The source separates `zyngui`, `zyngine`, and `zynlibs/zynseq`, but those directories do not prove a clean standalone engine API. There is even a [headless entry point](https://github.com/zynthian/zynthian-ui/blob/vangelis/zynthian_headless.py), although it still imports GUI configuration and needs integration work. Replacing the editor with our step buttons is plausible; replacing the whole front end is more than a setting change.

## Desktop and display simulation

Norns [documents a desktop build](https://github.com/monome/norns/blob/main/readme-setup.md) using SDL, JACK and SuperCollider, and its [shield supports Pi 4B](https://monome.org/docs/norns/shield/). These establish a development route, not compatibility with our DA7212 codec or Pico-owned SSD1309. LMN-3's emulator sends the same MIDI commands as its panel; it does not emulate arbitrary Pi hardware.

For our application, prefer running the core natively with simulated controls and an enlarged 128×64 preview. Keep the real panel behind an adapter. Current hardware notes assign rendering to the Pico: decide whether the Pi sends display state or a framebuffer before coupling the UI to a library. Desktop simulation cannot validate audio latency, clock jitter or UART behavior.

## First evaluation

Try the same small musical example in Mosaic/Norns and Zynthian:

1. One drum voice, 16 steps, and our proposed screen/control layout.
2. Hold a step and turn an encoder to lock pitch or decay. Check the following unlocked step restores the base value. Distinguish per-hit sound parameters from channel-wide MIDI CC automation, which can also affect ringing notes.
3. Switch patterns on a musical boundary; then save, alter, reload and restart. Verify notes, locks, sound settings and sample references return exactly. File persistence alone does not establish temporary pattern reload, undo, kit relationships or crash recovery.
4. Run on Pi with the selected audio board; measure timing while editing and saving.

Choose the foundation that preserves our workflow with the least invasive changes. If neither does, reuse an audio runtime and build a small custom sequencer/state layer. That still avoids writing every sound engine from scratch.
