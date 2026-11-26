# AMP page design

Implemented in the native simulator; listening and browser acceptance are pending. Overall routing and ownership: [firmware requirements](../../../firmware/requirements.md).

| Row | A | B | C | D |
| --- | --- | --- | --- | --- |
| Top | ATK | DEC | CURV | TYPE |
| Bottom | AMF | AMD | PAN | VOLUME |

AMP is accessed with SHIFT+FILTER, including repeated presses. Plain FILTER selects FILTER page 1 from AMP and cycles FILTER/RESONATOR. AMP lights the shared FILTER LED. FX and MOD retain their physical buttons.

## Envelope

Two time controls, without a full ADSR. TYPE selects ONE, GATE or LOOP. CURVE changes the envelope contour; it is separate from distortion curvature.

Implemented envelope behavior:

- ONE: attack then decay to silence, independent of trigger length.
- GATE: attack, hold while gated, then release; DECAY sets release time.
- LOOP: repeat attack and decay while gated; note-off stops repetition and decays from the current level using DECAY time.
- CURV shapes attack and decay/release with exponent 0.25–3.91; 64 is linear. ATTACK 0 is immediate, then approximately 1 ms–10 s; DECAY spans 5 ms–20 s. Every accepted hit restarts from zero. Defaults: ATTACK 0, DECAY 100, MODE ONE, CURVE 64.

## Amplitude modulation

- AMF spans a half-note cycle through deep audio rates; the upper limit is 3 kHz, with logarithmically spaced free-frequency settings.
- Normal encoder movement tunes frequency continuously and displays Hz. Normal turning always selects Hz, without automatic snapping or division labels.
- SHIFT + AMF moves only between tempo divisions. Divisions are 1/2, 1/4, 1/8, 1/16, 1/32, 1/64, 1/128, 1/256 and 1/512.
- An exact division follows BPM changes; free-frequency settings retain their Hz. Normal turns visit only fixed-Hz settings in frequency order; SHIFT visits only divisions. While editing, AMF shows Hz or the explicitly selected division (with a slash, e.g. 1/16). After the standard two-second edit timeout it returns to AMF. Releasing SHIFT retains the division setting; the next ordinary turn changes it to Hz. The minimum accessible frequency is the current half-note rate. The dial uses logarithmic frequency position in both modes, independent of storage tags.
- AMD controls modulation depth; zero is dry.
- Bipolar AM is the selected behavior. A free-running sine supplies gain −1–1, blended linearly with unity by AMD (0–127). At full depth this is ring modulation. There is no automatic level compensation or emulator polarity switch.

## Output and distortion

PAN uses an equal-power law with unity gain per channel at centre (64), hard left at 0 and hard right at 127. VOLUME is linear 0–127, with 127 unity. Defaults are centre pan and unity volume. Routing is machine → resonator → filter → amp envelope → AM → volume → stereo pan → existing mix/output. The [FX/MOD/mixer implementation](fx-mod-mixer.md) now adds post-filter SRR and track drive before AMP, then post-amp sends and a separate track mixer level.

The desired overdrive has variable characteristic curvature and belongs on the FX page, leaving all eight AMP controls available as above. Its routing and controls are specified in the [FX design](fx-mod-mixer.md); it is separate from the existing pre-filter DRIVE.

## Implementation and checks

All eight controls have per-track bases, per-step locks, kit/preset ownership and FILTER+NO page reload when starting on AMP. TYPE uses eight encoder ticks per selection. Pattern schema 7 persists AMP bases/locks; schemas 1–4 introduce the defaults above without AMP locks. Schemas 5/6 migrate the earlier AMF encoding, preserving division choices and approximating fixed frequencies on the new grid, capped at 3 kHz. AMF stores tagged tempo divisions separately from fixed-Hz values.

The envelope and oscillator are portable local DSP: the vendored DaisySP subset supplies filters/resonators but no envelope/oscillator module matching this gate-aware design. Existing DaisySP processing remains upstream. No Seed CPU/RAM or hardware execution is claimed.

Validation: seven CTests (including envelope/gate/loop/polarity/pan tests), native AMP and existing interaction/storage/filter regressions, and native/WASM display parity with sanitizer checks. Browser legibility and sound acceptance require owner audition.

ATK and DEC reuse the FILTER envelope dials. CURV uses a dotted guide without a square handle and a pronounced cubic decay contour (linear at 64). TYPE uses the supplied 24×19 three-position switch outline, with left/centre/right thumb positions for ONE/GATE/LOOP and a persistent type label. All dials support lock inversion. Canonical storage retains TYPE at index 2 and CURV at index 3; physical C/D project to CURV/TYPE.

PAN uses a simple horizontal line and one vertical marker that moves left/centre/right. Delay WIDTH retains its separate bipolar dial. Lock inversion and PAN values are unchanged.
