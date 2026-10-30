# Audio hardware

> **Superseded architecture — 30 October 2026.** Use the **Rev5 Seed onboard WM8731** for stereo conversion. Preserve mono INPUT, LEFT/RIGHT line outputs and HEADPHONES with the same master mix. Add a separate stereo headphone amplifier; retain/recalculate input/output protection and conditioning. The audio PCB now carries analogue support and jacks, connected to Seed audio headers, rather than a separate digital codec. Old AIC3204 circuits and headphone capacitor values below are historical. The existing 44.1 kHz target needs custom clock qualification or an explicit rate decision; start with labeled 48 kHz bench work. The owner accepts stereo USB audio/MIDI, recording the stereo mix instead of sixteen individual USB stems; the historical multitrack section below is superseded. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Hardware overview](../../../../../hardware.md) · Selected 26 October 2026.

## Selected design

**TI TLV320AIC3204IRHBR — C24109**, QFN-32-EP, 5 × 5 mm, assembled by the PCB assembly service. This stereo ADC/DAC codec includes separate line and headphone output drivers and replaces the Waveshare DA7212 board.

- **44.1 kHz, 24-bit**, simultaneous playback and capture.
- **STM32H743IIT6** runs synthesis, sequencing, mixing and effects; connects through SAI/I²S with DMA. H743 supplies MCLK/BCLK/LRCLK; I²C configures the codec, with reset access reserved.
- Codec, analogue support components and jacks live together on the **separate audio I/O PCB**. Its interconnect carries digital audio, control, power and ground; connector/pin assignment remains schematic work.

References: [TI datasheet](https://www.ti.com/lit/ds/symlink/tlv320aic3204.pdf), [JLCPCB C24109](https://jlcpcb.com/partdetail/TexasInstruments-TLV320AIC3204IRHBR/C24109). Listed for SMT assembly; recheck stock when ordering.

## Connections and signal path

| Panel connection | Signal |
| --- | --- |
| INPUT — 6.35 mm TS | Mono line input; protection, attenuation/filtering and AC coupling into one ADC channel |
| LEFT / RIGHT — two 6.35 mm TS | Unbalanced stereo line outputs from LOL/LOR through coupling and output-protection components |
| HEADPHONES — 6.35 mm TRS | Stereo from HPL/HPR through coupling capacitors; tip L, ring R, sleeve GND |

```text
INPUT → input circuit → codec ADC → H743
                                     ↓
                         synthesis / FX / stereo mix
                                     ↓
                              master-volume gain
                                     ↓
                                codec DAC
                              ↙           ↘
                      line drivers    headphone drivers
                         LEFT/RIGHT      HEADPHONES
```

All physical outputs carry the **same stereo mix** and follow the master knob. Line-out and headphones can operate together using their own drivers. The codec has two DAC channels: no independent cue mix, additional DAC or headphone-only trim is included. Input is line-level, not a direct microphone/guitar input.

## Analogue circuit and power

- Use the codec's single-ended output configuration and **AC-couple line and headphone outputs**. Size headphone capacitors for low bass cutoff with the Moondrop CHU II load (approximately 15–18 Ω); also verify the owner's 80 Ω headphones. Do not copy the former DA7212 capless-output wiring.
- Target line loads of **10 kΩ or higher**. Use the input divider and coupling values in [audio/MIDI circuit](audio-io-circuit.md); protection qualification and loaded output levels still need verification. Use the integrated headphone amplifier; verify loaded volume, distortion and noise before connecting headphones.
- Use the filtered main 3.3 V branch and the codec’s internal analogue/digital LDOs as the initial supply configuration; validate noise before adding another regulator. Follow TI’s decoupling, reference-capacitor and sequencing requirements. Confirm 3.3 V MCU logic compatibility with the selected IOVDD configuration; codec supply pins are not all interchangeable 3.3 V inputs.

## Master-volume control

Keep the **single-gang 10 kΩ linear pot** on the control board: standby 3.3 V/GND endpoints (same reference as the panel ADC), wiper through 1 kΩ with 100 nF at the **G0B1RCT6 internal ADC**. Send its position to H743; no ADS1115 is required in this baseline.

Calibrate endpoints, filter jitter and apply a perceptual curve with smooth gain changes. Minimum means mute. Gain affects physical stereo playback **after USB stem taps**, leaving recording levels independent of knob position. Invalid startup readings must leave playback silent.

## Muting and power sequencing

Start with zero playback gain and codec outputs muted. Configure clocks, codec routing and a valid master setting; follow TI's output-startup sequence before ramping up. On orderly power-off, ramp down and mute before rails fall. No relay mute bank is included. Verify boot, shutdown, hard unplug and jack-insertion transients on hardware.

## EasyEDA placement order

1. Fix jack locations; place codec, coupling capacitors and input/output components beside them.
2. Keep analogue input routes away from headphone returns, LED currents, USB and switching-power circuitry. Use a continuous ground reference and short local decoupling paths.
3. Assign the digital/power interconnect, exposed-pad footprint and assembly requirements; add supply, audio and ground test points. Complete ERC/DRC and footprint review before ordering.

## Future USB multitrack recording

**Sixteen mono track channels at 44.1 kHz/24-bit**, through H743 + USB3300 High Speed PHY. The codec only handles physical I/O. Stem tap points and shared-FX recording policy remain to define. Validate sustained capture, clock synchronization and host/Reaper compatibility; channel-count support is not yet measured.

## Remaining checks

Use the [pin/clock plan](pin-clock-plan.md) and [audio/MIDI circuit](audio-io-circuit.md) for schematic entry. Qualify analogue protection, capacitor packages, actual headroom and gain. Bench-test full-duplex audio, simultaneous line/headphone loading, bass response, noise with LEDs/USB active, volume control and power transients. Daisy remains the engine prototype; its audio results do not validate this codec PCB.
