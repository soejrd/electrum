# Audio interface

[Hardware overview](../../hardware.md)

## Requirements

The main computer is **Raspberry Pi 4 Model B**. All analogue outputs carry the same stereo mix; an independent cue mix is not required for this revision.

| Socket | Signal |
| --- | --- |
| HEADPHONE, 3.5 mm TRS | Stereo headphone output |
| STEREO, 6.35 mm TRS | Duplicate stereo headphone/mixer connection |
| LEFT, 6.35 mm | Left line output |
| RIGHT, 6.35 mm | Right line output |
| INPUT, 6.35 mm | One mono line-level input for instruments/mixers |

A stereo TRS output carries left/right/ground; a balanced mono TRS connection uses the same connector differently. The STEREO jack needs a stereo input or suitable breakout cable when connecting to a mixer. Balanced versus unbalanced LEFT/RIGHT outputs remains a circuit decision. Input is line level, not a direct microphone or high-impedance guitar input; Eurorack-level signals may require attenuation.

## Master volume

A **separate potentiometer** is confirmed as the master knob; headphones and all main physical outputs follow it. Encoder 9 remains an encoder. A rear headphone-only trim potentiometer is optional and unselected. The proposed implementation reads the master pot using an ADS1115 control ADC and applies smooth output gain in software; this is not yet approved. See [master-volume proposal](proposals.md#3-master-volume-potentiometer).

## Selected audio board

**Waveshare DA7212 Audio Board (A), SKU 34213**, used with the Raspberry Pi 4 Model B. Use the complete board rather than separate ADC/DAC breakouts. It packages the codec and supporting circuitry and has a documented Raspberry Pi setup, reducing the clocking and software-integration work for the first build. The custom control PCB still carries the Pico 2, controls, LEDs, and panel connectors.

The board provides stereo ADC/DAC, 3.5 mm AUX input, headphone output, I²S audio, and I²C control. Its documented capability is up to 24-bit/96 kHz; target this project at **44.1 kHz**, matching the current DSP/engine contract in [software.md](../../software.md). See [Waveshare documentation](https://docs.waveshare.com/DA7212-Audio-Board-A), [product page](https://www.waveshare.com/product/raspberry-pi/hats/ad-da-audio-sensors/da7212-audio-board-a.htm), and [Renesas DA7212 information](https://www.renesas.com/en/products/da7212).

### Mechanical and Pi integration

Allow space for the Pi, audio board, header/stack height, jack plugs, and cable bends before fixing the enclosure size. Mount on the Pi header or use a suitably short, verified interconnect. Keep the Pico-to-Pi UART and other connections on pins not occupied by the audio board; verify the board schematic before assigning the final connector.

The board's fixed 3.5 mm sockets can be used with internal cables to the custom panel circuitry. This avoids immediately modifying or desoldering the purchased board. Check the actual dimensions and schematic before placing a carrier footprint in EasyEDA; the separate audio board does not need to be recreated component by component on the control PCB.

### Input and output connections

```text
6.35 mm mono LINE INPUT
    → input protection/level conditioning
    → one channel of board AUX input
    → Pi audio capture

Pi stereo playback → DA7212 board headphone output
    ├→ L/R line-output network → 6.35 mm LEFT and RIGHT
    ├→ 3.5 mm HEADPHONE
    └→ additional headphone-driver branch as needed → 6.35 mm STEREO
```

This is the signal plan, not the final analogue schematic. All outputs carry the same programme mix. Use ground-referenced headphone L/R as the source for the custom output distribution; **speaker terminals are not line outputs**. Waveshare documents that speaker outputs mute when a headphone plug is inserted, so the speaker connectors cannot be used as simultaneous main line outputs.

The board already includes a headphone driver; an extra one is only required if the combined external headphone load or desired output control exceeds what that stage can drive. Two arbitrary headphones must not simply be paralleled: two 32 Ω pairs present 16 Ω, while two 16 Ω pairs present 8 Ω. Design and test the distribution circuit for the intended simultaneous loads, line level, protection, output impedance, and volume behavior before routing the panel PCB. A separate driver for the second headphone socket remains the proposed robust approach.

Use one AUX channel for mono line input and handle the unused channel according to the board circuit. Disable onboard microphone/bypass paths that are not needed. Confirm acceptable line-input headroom; do not treat this as a direct microphone or guitar input.

### Bring-up

1. Verify recognition on the chosen Pi OS image and simultaneous playback/capture at 44.1 kHz using the board's own sockets.
2. Test a mono line source and confirm channel selection, gain, clipping level, and monitoring behavior.
3. Test the external socket distribution and headphone loads, including noise during LED activity.
4. Check power-up/shutdown pops and mute behavior before fixing the analogue output circuit and enclosure dimensions.

## Alternatives retained

Separate [PCM5102A DAC](https://www.ti.com/product/PCM5102A) and [PCM1808 ADC](https://www.ti.com/product/PCM1808) breakouts remain an option for a later smaller custom design, but are not the selected route. They require a shared clock plan, a verified full-duplex Pi configuration, and headphone amplification. A [published implementation](https://github.com/nodemand/PCM1808-with-PCM5102) provides a starting reference. Higher-cost Pisound/HiFiBerry boards are not needed for the chosen revision.

## Future USB multitrack recording

USB audio is implemented on the Pi independently of the physical codec. A stereo ADC/DAC does not prevent the engine from sending separate internal drum tracks to the computer before the stereo mixdown. Sixteen stereo tracks mean **32 USB capture channels**. At 44.1 kHz/24-bit this is 4.2336 MB/s of raw audio, excluding USB overhead; bandwidth arithmetic alone does not prove a working implementation.

Linux provides [USB Audio Class gadget support](https://www.kernel.org/doc/html/latest/usb/gadget-testing.html), but descriptor/channel-count limits, host drivers, USB scheduling, Pi CPU load, clock drift, and routing to the physical codec must be tested. Start with a stereo USB stream, then try main plus a second stereo bus, then increase the count toward 32. Reaper compatibility and sustained capture are acceptance tests, not established capabilities of this hardware selection. An independent physical cue bus would require extra DAC channels; it is not part of the current requirement.
