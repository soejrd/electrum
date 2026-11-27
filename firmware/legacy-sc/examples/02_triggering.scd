/* SPDX-License-Identifier: MIT
 * Triggering modes for a voice UGen.
 *   - Impulse: one hit per impulse (each rising edge)
 *   - Held gate: one hit on press, no retrigger while held
 *   - Microtiming: MDTrigger.gateAt places the edge a fraction of a block later
 */
(
s.waitForBoot {
    SynthDef(\md_impulse, { |out = 0, rate = 4, amp = 0.4|
        var sig = MD_EFM_SD.ar(MDTrigger.gate(Impulse.ar(rate), 0.002), dec: 70);
        Out.ar(out, (sig * amp).dup);
    }).add;

    SynthDef(\md_gate, { |out = 0, amp = 0.4|
        var held = MouseButton.kr(0, 1, 0.05);
        var sig  = MD_EFM_BD.ar(MDTrigger.gate(held, 0.002));
        Out.ar(out, (sig * amp).dup);
    }).add;

    SynthDef(\md_micro, { |out = 0, offset = 0.001, amp = 0.4|
        var sig = MD_EFM_CB.ar(MDTrigger.gateAt(Impulse.ar(2), 0.002, offset));
        Out.ar(out, (sig * amp).dup);
    }).add;

    s.sync;
    Synth(\md_impulse);
    "impulse triggers running".postln;
};
)
