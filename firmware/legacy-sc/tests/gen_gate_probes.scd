/* SPDX-License-Identifier: MIT
 * gen_gate_probes.scd - SynthDefs used by sequencer_latch_check.py.
 *
 * One def per machine in the two-track demo. Each builds a server-side gate
 * from a `trig` control (TrigControl + Trig1) and passes the per-hit `lock*`
 * inputs straight to the voice UGen, matching what MDTwoTrack's defs do.
 *
 *   sclang -l <config> firmware/legacy-sc/tests/gen_gate_probes.scd
 */
(
var outDir = thisProcess.nowExecutingPath.dirname +/+ "synthdefs";
File.mkdir(outDir);
#[\EFM_BD, \TRX_SD].do { |suffix|
    var cls = MDVoices.classFor(suffix);
    if(cls.isNil) {
        ("missing voice " ++ suffix ++ "; not generating").postln;
    } {
        SynthDef(("md_latch_probe_" ++ suffix).asSymbol, { |out = 0|
            var base = cls.controls.collect { |c|
                NamedControl.kr(c.asString.toLower.asSymbol, 64)
            };
            var locks = cls.controls.collect { |c|
                NamedControl.kr(("lock" ++ c.asString.toLower).asSymbol, -1)
            };
            var gate = Trig1.kr(NamedControl.tr(\trig, 0), 0.002);
            var sig = cls.performArgs('new1', ['audio', gate] ++ base ++ locks);
            Out.ar(out, sig);
        }).writeDefFile(outDir);
        ("wrote md_latch_probe_" ++ suffix).postln;
    };
};
0.exit;
)
