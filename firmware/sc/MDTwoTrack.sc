/* SPDX-License-Identifier: MIT
 * MDTwoTrack.sc - the first slice of the instrument application.
 *
 * Two monophonic tracks: EFM-BD (machine 32) on track 1, TRX-SD (machine 17) on
 * track 2, one 16-step pattern, one usable tempo, per-step trigs and parameter
 * locks. It is the demo driver for MDSequencer, not a separate product: the
 * pattern/lock model, transport and command surface are the reusable parts.
 *
 * Owns its resources explicitly: two track Synths, one master Synth and the
 * sequencer's TempoClock. `stop` frees the voices and the clock, clears pending
 * events and leaves nothing able to fire later. `free` also frees the server
 * resources. Neither touches any other server or Synth in the session.
 *
 * Control order is the machine's stock knob order from firmware/voices.json.
 * Only the standard machine controls are exposed here; filters, drive and
 * sends are deliberately out of scope for this slice.
 */
MDTwoTrack {
    var <>server;
    var <>sequencer;
    var <>sink;
    var <>trackSynths;
    var <>masterSynth;
    var <>voiceBus;
    var <>defs;
    var <>amp;

    *new { |server, amp = 0.5|
        ^super.new.init(server, amp)
    }
    init { |srv, a|
        server = srv;
        amp = a;
    }

    /* Both voices must be wrapped; refuse to run rather than substitute. */
    *checkVoices {
        var needed = [\EFM_BD, \TRX_SD];
        var missing = needed.reject { |suffix| MDVoices.buildable.includes(suffix) };
        if(missing.notEmpty) {
            ("MDTwoTrack: missing wrapped voice(s) " ++ missing
                ++ "; cannot run. Do not substitute another machine.").error;
            ^false;
        };
        ^true;
    }

    *defaultPattern {
        var bd = MDPatternTrack.new(\EFM_BD,
            [\PTCH, \DEC, \RAMP, \RDEC, \MOD, \MFRQ, \MDEC, \MFB], 16);
        var sd = MDPatternTrack.new(\TRX_SD,
            [\PTCH, \DEC, \BUMP, \BENV, \SNAP, \TONE, \TUNE, \CLIP], 16);
        var pat = MDPattern.new(16, 120);

        /* Kick on the quarter notes, snare on 2 and 4. */
        [0, 4, 8, 12].do { |i| bd.steps[i].trig = true };
        [4, 12].do { |i| sd.steps[i].trig = true };

        /* Base sound. */
        bd.base[0] = 64;    /* PTCH */
        bd.base[1] = 92;    /* DEC  */
        sd.base[0] = 70;    /* PTCH */
        sd.base[1] = 64;    /* DEC  */

        /* Demonstrated locks: pitch on alternate kicks, a shorter snare decay
         * on step 12. Everything else in these steps resolves to base. */
        bd.steps[4].setLock(0, 100);
        bd.steps[12].setLock(0, 44);
        sd.steps[12].setLock(1, 30);
        /* A decay lock that is not on a hit still changes the ringing tail. */
        bd.steps[6].setLock(1, 40);

        pat.addTrack(bd);
        pat.addTrack(sd);
        ^pat
    }

    buildDefs {
        defs = Dictionary.new;
        #[\EFM_BD, \TRX_SD].do { |suffix|
            var cls = MDVoices.classFor(suffix);
            var dur = (suffix == \EFM_BD).if({ 1.2 }, { 0.7 });
            var name = ("md_tt_" ++ suffix).asSymbol;
            SynthDef(name, { |out = 0, trig = 0, amp = 0.5|
                var gate = Trig1.kr(Changed.kr(trig), 0.002);
                var base = cls.controls.collect { |c|
                    NamedControl.kr(c.asString.toLower.asSymbol, 64)
                };
                /* Per-hit lock values; -1 means "no latch, use the smoothed
                 * base value above". The sequencer sets these on trigger. */
                var locks = cls.controls.collect { |c|
                    NamedControl.kr(("lock" ++ c.asString.toLower).asSymbol, -1)
                };
                var args = [gate] ++ base ++ locks;
                var sig = cls.performArgs('new1', ['audio'] ++ args);
                var env = EnvGen.kr(Env([1, 1, 0], [dur, 0.02]), gate);
                Out.ar(out, (sig * env * amp).dup);
            }).add;
            defs.put(suffix, name);
        };
        SynthDef(\md_tt_master, { |in = 0, out = 0, dry = 1.0|
            var sig = In.ar(in, 2);
            Out.ar(out, (sig * dry).tanh.clip2(0.95));
        }).add;
        ^defs
    }

    start { |pattern = nil|
        var pat = pattern ?? { MDTwoTrack.defaultPattern };
        var controls;
        if(sequencer.notNil) { this.stop };
        if(this.class.checkVoices.not) { ^this };
        defs = defs ?? { this.buildDefs };
        server.sync;

        /* Voices write a private stereo bus; the master reads it and is the only
         * writer of output 0. Out.ar adds, so letting the master read and write
         * bus 0 would sum the dry signal twice. */
        voiceBus = Bus.audio(server, 2);

        /* Track Synths: each owns one voice. Grouped so stop can own them. */
        trackSynths = pat.tracks.collect { |trk|
            Synth(defs.at(trk.machine), [
                \out, voiceBus.index, \trig, 0, \amp, amp
            ])
        };
        /* Master after the voices in the same block; it only trims and limits. */
        masterSynth = Synth(\md_tt_master, [\in, voiceBus.index, \out, 0, \dry, 1.0],
                            addAction: \addToTail);

        controls = pat.tracks.collect { |trk| trk.controls };
        sink = MDSynthSink.new(trackSynths, controls);
        sequencer = MDSequencer.new(pat, sink, 1);
        sequencer.driver = MDSequencerDriver.new(sequencer, pat.tempo);
        sequencer.driver.start;
        ("MDTwoTrack: playing 2 tracks at % BPM; per-hit lock latch"
            .format(pat.tempo)).postln;
        ^this
    }

    stop {
        if(sequencer.notNil) {
            sequencer.driver.stop;
            sequencer = nil;
        };
        if(sink.notNil) { sink.release; sink = nil };
        /* `release` freed the Synths; drop the now-invalid handles. */
        trackSynths = nil;
        if(masterSynth.notNil) {
            protect { masterSynth.free };
            masterSynth = nil;
        };
        if(voiceBus.notNil) {
            protect { voiceBus.free };
            voiceBus = nil;
        };
        if(server.notNil) { server.sync };
        ^this
    }
    restart { |pattern = nil| this.stop; ^this.start(pattern) }
    free { this.stop; ^this }

    /* ---- command surface for a panel/simulator adapter ---- */
    pattern { ^sequencer !? { sequencer.pattern } }
    snapshot { ^sequencer !? { sequencer.snapshot } }
    setTempo { |bpm|
        if(sequencer.notNil) {
            sequencer.pattern.tempo = bpm;
            sequencer.driver.setTempo(bpm);
        };
        ^bpm
    }
    toggleTrig { |trackIndex, stepIndex|
        ^sequencer.toggleTrig(trackIndex, stepIndex)
    }
    setBase { |trackIndex, controlIndex, value|
        sequencer.setBase(trackIndex, controlIndex, value);
    }
    setLock { |trackIndex, stepIndex, controlIndex, value|
        sequencer.setLock(trackIndex, stepIndex, controlIndex, value);
    }
    removeLock { |trackIndex, stepIndex, controlIndex|
        sequencer.removeLock(trackIndex, stepIndex, controlIndex);
    }
    setLockEnabled { |on| sequencer.setLockEnabled(on) }
    selectTrack { |i| sequencer.selectTrack(i) }
    controlsFor { |trackIndex|
        ^sequencer.pattern.tracks[trackIndex].controls
    }
}
