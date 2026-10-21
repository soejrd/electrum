/* SPDX-License-Identifier: MIT
 * Cycle through every buildable voice, one hit every half second.
 */
(
s.waitForBoot {
    var names = MDVoices.buildable;
    SynthDef(\md_sweep, { |out = 0, amp = 0.5, which = 0|
        var trig = Impulse.ar(2);
        /* One instance per voice, gated so only `which` is audible. */
        var sigs = names.collect { |suffix|
            var cls = MDVoices.classFor(suffix);
            var sig = cls.new1('audio', trig, *cls.defaults);
            sig * (which.rounded == names.indexOf(suffix)).lag(0.001);
        };
        Out.ar(out, (sigs.sum * amp).dup);
    }).add;

    s.sync;
    Routine({
        var synth = Synth(\md_sweep);
        inf.do { |i|
            var idx = i % names.size;
            synth.set(\which, idx);
            ("voice: " ++ names[idx]).postln;
            1.0.wait;
        };
    }).play;
};
)
