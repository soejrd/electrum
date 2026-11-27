/* SPDX-License-Identifier: MIT
 * validation.scd - run in sclang to build one SynthDef per voice.
 *
 * The resulting .scsyndef files are fed to scsynth in non-real-time mode by
 * firmware/legacy-sc/tests/run_validation.py, which compares the plugin's output against
 * the native reference renderer sample for sample.
 *
 * Usage:  sclang tests/validation.scd
 */
(
var outDir = (thisProcess.nowExecutingPath.dirname +/+ "synthdefs");
File.mkdir(outDir);

MDVoices.buildable.do { |suffix|
    var cls = MDVoices.classFor(suffix);
    var controls = cls.controls;
    var def = SynthDef(("md_" ++ suffix.asString).asSymbol, { |out = 0, trig = 0|
        var sig = cls.new(
            trig,
            *controls.collect { |name| NamedControl.kr(name.asString.toLower.asSymbol, 64) }
        );
        /* One UGen, mono: the plugin's own output, no filtering. */
        Out.ar(out, sig);
    });
    def.writeDefFile(outDir);
    ("wrote " ++ def.name).postln;
};

"validation synthdefs complete".postln;
0.exit;
)
