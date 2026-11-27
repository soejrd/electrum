/* SPDX-License-Identifier: MIT
 * One EFM-BD. Requires the MDVoices plugin and class files to be installed.
 * Run:  sclang examples/01_single_voice.scd
 */
(
s.waitForBoot {
    SynthDef(\md_demo_bd, { |out = 0, amp = 0.5|
        var trig = Impulse.ar(2);
        var sig  = MD_EFM_BD.ar(trig, ptch: 64, dec: 90, mod: 64, mfrq: 64);
        Out.ar(out, (sig * amp).dup);
    }).add;

    s.sync;
    Synth(\md_demo_bd);
    "MD_EFM_BD playing at 2 Hz; stop with Cmd-. or s.freeAll".postln;
};
)
