/* SPDX-License-Identifier: MIT
 * gen_synthdefs.scd - run under sclang to emit one SynthDef per buildable
 * voice. Requires firmware/legacy-sc/sc in the language startup include paths.
 * See firmware/legacy-sc/README.md.
 *
 *   sclang -l /path/to/sclang_conf.yaml -D gen_synthdefs.scd
 */
(
var here = thisProcess.nowExecutingPath.dirname;      /* firmware/tests */
var fw   = here.dirname;                              /* firmware */
var outDir = here +/+ "synthdefs";
File.mkdir(outDir);

MDVoices.buildable.do { |suffix|
    var cls = MDVoices.classFor(suffix);
    var controls = cls.controls;
    var def = SynthDef(("md_" ++ suffix.asString).asSymbol, { |out = 0, trig = 0|
        var sig = cls.new(trig,
                           *controls.collect { |n| NamedControl.kr(n.asString.toLower.asSymbol, 64) });
        Out.ar(out, sig);
    });
    SynthDef(("md_audio_" ++ suffix.asString).asSymbol, { |out = 0|
        Out.ar(out, cls.ar(Impulse.ar(44100 / 512),
            *controls.collect { |n| NamedControl.kr(n.asString.toLower.asSymbol, 64) }));
    }).writeDefFile(outDir);
    def.writeDefFile(outDir);
    ("wrote " ++ def.name).postln;
};
("synthdefs written to " ++ outDir).postln;
0.exit;
)
