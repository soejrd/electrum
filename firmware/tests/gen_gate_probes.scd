/* SPDX-License-Identifier: MIT
 * gen_gate_probes.scd - SynthDefs used by sequencer_audio_check.py.
 *
 * One def per machine in the two-track demo. Each builds a server-side gate
 * from a `trig` control (Changed + Trig1), matching MDSynthSink's contract.
 *
 *   sclang -l <config> firmware/tests/gen_gate_probes.scd
 */
(
var outDir = thisProcess.nowExecutingPath.dirname +/+ "synthdefs";
File.mkdir(outDir);
#[\EFM_BD, \TRX_SD].do { |suffix|
    var cls = MDVoices.classFor(suffix);
    if(cls.isNil) {
        ("missing voice " ++ suffix ++ "; not generating").postln;
    } {
        SynthDef(("md_gate_probe_" ++ suffix).asSymbol, { |out = 0, trig = 0|
            var gate = Trig1.kr(Changed.kr(trig), 0.002);
            var sig = cls.new1('audio', gate,
                *cls.controls.collect { |c|
                    NamedControl.kr(c.asString.toLower.asSymbol, 64)
                });
            Out.ar(out, sig);
        }).writeDefFile(outDir);
        ("wrote md_gate_probe_" ++ suffix).postln;
    };
};
0.exit;
)
