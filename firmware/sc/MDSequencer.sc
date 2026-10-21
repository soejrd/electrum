/* SPDX-License-Identifier: MIT
 * MDSequencer.sc - first sequencer slice for the MD voice plugin.
 *
 * Scope: one in-memory pattern, N monophonic tracks (two in the demo), a fixed
 * machine per track, 16 sixteenth-note steps, one adjustable tempo, per-step
 * trigs and parameter locks with a temporary bypass.
 *
 * Layers, deliberately separate:
 *   MDPatternStep / MDPatternTrack / MDPattern   pure data + pure resolution
 *   MDSequencer                                  transport + step -> event blocks
 *   MDSynthSink / MDRecordingSink                what an event block becomes
 *   MDSequencerDriver                            the clock; ticks the sequencer
 *
 * The model knows nothing about audio, the clock or the server, so the same
 * code drives recorded tests and live Synths, and a future panel adapter only
 * needs the command methods and `snapshot`.
 *
 * Parameter-lock dispatch
 * -----------------------
 * A lock belongs to the hit on its own step. Ordinary knob changes keep the
 * reference voices' smoothed/latched clock (raw <- (3*raw+target)/4 per 384
 * samples); a lock does not use that path. Each event carries the track base
 * as the ordinary target and the step's effective values (base + locks) as a
 * per-hit latch. The sink sends the latch through the UGen's lock inputs, which
 * the adapter writes straight into the voice's control clock at the trigger
 * sample. So:
 *
 *   - the preceding hit is not retuned early (base stayed in the ordinary path);
 *   - the locked hit receives the lock immediately, at its own sample;
 *   - the following unlocked step sends base again, so it uses base settings;
 *   - an adjacent locked step latches its own values, with no stale carry-over.
 *
 * The latch also updates the voice's control target, so the ring after a lock
 * continues from the locked value until the next event resets it to base. That
 * ring/tail rule is provisional; see docs/sequencer.md.
 */
MDPatternStep {
    var <>trig;                 /* Boolean: does this step fire the voice */
    var <>locks;                /* IdentityDictionary controlIndex -> 0..127 */

    *new { |trig = false|
        ^super.new.init(trig)
    }
    init { |t|
        trig = t;
        locks = IdentityDictionary.new;
    }
    setLock { |controlIndex, value|
        locks.put(controlIndex.asInteger, value.asInteger.clip(0, 127));
    }
    removeLock { |controlIndex|
        locks.removeAt(controlIndex.asInteger);
    }
    clearLocks {
        locks = IdentityDictionary.new;
    }
    lockAt { |controlIndex|
        ^locks.at(controlIndex.asInteger);
    }
    hasLocks {
        ^locks.notEmpty;
    }
    state {
        var d = IdentityDictionary.new;
        locks.keys.asArray.sort.do { |k| d.put(k, locks.at(k)) };
        ^(trig: trig, locks: d);
    }
}

MDPatternTrack {
    var <>machine;              /* SC suffix symbol, e.g. \EFM_BD */
    var <>controls;             /* Array of control-name symbols (metadata) */
    var <>base;                 /* Array of base values, index-aligned        */
    var <>steps;                /* Array of MDPatternStep (pattern length)     */

    *new { |machine, controls, length = 16|
        ^super.new.init(machine, controls, length)
    }
    init { |m, c, len|
        machine = m;
        controls = c.asArray.copy;
        base = Array.fill(controls.size, 64);
        steps = Array.fill(len, { MDPatternStep.new(false) });
    }
    controlCount { ^controls.size }
    controlIndex { |name| ^controls.indexOf(name) }
    controlName { |controlIndex| ^controls[controlIndex.asInteger] }
    setLength { |len|
        len = len.asInteger;
        if(len == steps.size) { ^this };
        if(len > steps.size) {
            steps = steps ++ Array.fill(len - steps.size, { MDPatternStep.new(false) });
        } {
            steps = steps.copyRange(0, len - 1);
        };
    }
    setBase { |controlIndex, value|
        base[controlIndex.asInteger] = value.asInteger.clip(0, 127);
    }
    /* base + this step's locks. A control the step does not lock resolves to
     * the base value, so an unlocked step restores every control. With
     * lockEnabled = false the stored locks are ignored (temporary bypass). */
    effective { |stepIndex, lockEnabled = true|
        var values = base.copy;
        if(lockEnabled) {
            steps.wrapAt(stepIndex).locks.keysValuesDo { |ci, v| values[ci] = v };
        };
        ^values;
    }
    state {
        ^(
            machine: machine,
            controls: controls.copy,
            base: base.copy,
            steps: steps.collect { |s| s.state }
        );
    }
}

MDPattern {
    var <>tracks;               /* Array of MDPatternTrack */
    var <>length;               /* steps per track           */
    var <>tempo;                /* BPM                       */
    var <>lockEnabled;          /* false = standard/bypass, true = extensive */

    *new { |length = 16, tempo = 120|
        ^super.new.init(length, tempo)
    }
    init { |len, t|
        tracks = List.new;
        length = len.asInteger;
        tempo = t;
        lockEnabled = true;
    }
    addTrack { |track|
        track.setLength(length);
        tracks = tracks.add(track);
        ^track;
    }
    trackCount { ^tracks.size }
    trackAt { |i| ^tracks[i] }
    state {
        ^(
            length: length,
            tempo: tempo,
            lockEnabled: lockEnabled,
            tracks: tracks.collect { |t| t.state }
        );
    }
}

MDSequencer {
    var <>pattern;
    var <>sink;
    var <>state;                /* \stopped or \playing */
    var <>currentStep;
    var <>selectedTrack;
    var <>driver;               /* optional MDSequencerDriver that owns it */

    *new { |pattern, sink = nil|
        ^super.new.init(pattern, sink)
    }
    init { |p, s|
        pattern = p;
        sink = s ?? { MDNullSink.new };
        state = \stopped;
        currentStep = 0;
        selectedTrack = 0;
    }
    tracks { ^pattern.tracks }
    trackCount { ^pattern.trackCount }
    stepCount { ^pattern.length }
    isPlaying { ^state == \playing }

    /* Set the ordinary (smoothed) control path to each track's base values
     * without firing. Base stays the smoothed knob value; a lock is applied
     * separately, per hit. */
    prime { |time = 0|
        var block = List.new;
        pattern.tracks.do { |trk, i|
            block.add((
                track: i, step: 0, trig: false,
                base: trk.base.copy,
                visible: trk.base.copy,
                values: trk.base.copy
            ));
        };
        sink.emitBlock(time, block);
        ^block;
    }
    start { |time = 0|
        currentStep = 0;
        state = \playing;
        this.prime(time);
    }
    /* Stop clears every pending value: nothing survives to fire later. */
    stop { |time = 0|
        state = \stopped;
        currentStep = 0;
    }
    /* One boundary. The event carries:
     *   base     ordinary smoothed control values (always the track base)
     *   visible  effective values shown/recorded for this step (base + locks)
     *   latch    per-control latch value for this hit, or nil for "leave the
     *            ordinary smoothed value alone"
     *
     * Only controls this step locks are latched, so ordinary knob smoothing is
     * untouched everywhere else. The voice adapter remembers which controls the
     * previous hit latched and restores those to base on this hit, so an
     * unlocked step after a locked one is exact, not a glide back. */
    advanceStep { |time = 0|
        var block = List.new;
        var step = currentStep;
        if(state != \playing) { ^block };
        pattern.tracks.do { |trk, i|
            var trkStep = trk.steps.wrapAt(step);
            var values = trk.effective(step, pattern.lockEnabled);
            var latch = Array.fill(trk.controlCount, { nil });
            if(trkStep.trig && pattern.lockEnabled) {
                trkStep.locks.keysValuesDo { |ci, lv| latch[ci] = lv };
            };
            block.add((
                track: i, step: step,
                trig: trkStep.trig,
                base: trk.base.copy,
                visible: values,
                values: values,
                latch: latch
            ));
        };
        sink.emitBlock(time, block);
        currentStep = (step + 1) % pattern.length;
        ^block;
    }

    /* ---- commands a panel adapter can call ---- */
    toggleTrig { |trackIndex, stepIndex|
        var s = pattern.tracks[trackIndex.asInteger].steps.wrapAt(stepIndex);
        s.trig = s.trig.not;
        ^s.trig;
    }
    setTrig { |trackIndex, stepIndex, on|
        pattern.tracks[trackIndex.asInteger].steps.wrapAt(stepIndex).trig = on.asBoolean;
    }
    setBase { |trackIndex, controlIndex, value|
        pattern.tracks[trackIndex.asInteger].setBase(controlIndex, value);
    }
    setLock { |trackIndex, stepIndex, controlIndex, value|
        pattern.tracks[trackIndex.asInteger].steps.wrapAt(stepIndex).setLock(controlIndex, value);
    }
    removeLock { |trackIndex, stepIndex, controlIndex|
        pattern.tracks[trackIndex.asInteger].steps.wrapAt(stepIndex).removeLock(controlIndex);
    }
    clearLocks { |trackIndex, stepIndex|
        pattern.tracks[trackIndex.asInteger].steps.wrapAt(stepIndex).clearLocks;
    }
    setLockEnabled { |on|
        pattern.lockEnabled = on.asBoolean;
    }
    selectTrack { |i|
        selectedTrack = i.asInteger.clip(0, pattern.trackCount - 1);
    }
    /* The values a given track/step resolve to right now. */
    effectiveValues { |trackIndex, stepIndex|
        ^pattern.tracks[trackIndex.asInteger].effective(stepIndex, pattern.lockEnabled);
    }
    snapshot {
        ^(
            transport: state,
            step: currentStep,
            selectedTrack: selectedTrack,
            lockEnabled: pattern.lockEnabled,
            tempo: pattern.tempo,
            length: pattern.length,
            tracks: pattern.tracks.collect { |t| t.state }
        );
    }
}

/* ---- sinks: what an event block becomes ---- */
MDNullSink {
    *new { ^super.new }
    emitBlock { |time, block| }
}

MDRecordingSink {
    var <>blocks;               /* Array of [time, block] */
    *new { ^super.new.init }
    init { blocks = List.new; }
    emitBlock { |time, block|
        blocks = blocks.add([time, block.collect { |e| e.copy }]);
    }
    clear { blocks = List.new; }
    /* Flattened per-track sequence of (step, trig, sounding, target). */
    events {
        var out = List.new;
        blocks.do { |pair| pair[1].do { |e| out = out.add(e) } };
        ^out;
    }
}

/* Live sink: one Synth per track. `controls` is per track an Array of control
 * name symbols; a target array is sent as control-rate /n_set, and a trig
 * raises the voice's `trig` input for one server-side gate.
 *
 * Each track SynthDef must build its own gate from the `trig` control and pass
 * the lock inputs through to the voice UGen:
 *
 *     var gate = Trig1.kr(Changed.kr(trig), 0.002);
 *     Out.ar(out, MD_EFM_BD.ar(gate,
 *         ptch: ptch, dec: dec,
 *         lockptch: lockptch, lockdec: lockdec));
 *
 * `Changed` turns every distinct control value into a fresh rising edge, and
 * Trig1 holds it open for 2 ms. Firing is then `trig = 1, 0`; anything other
 * than 0 makes a new edge, so a counter (`fireCount`) is used rather than a
 * boolean. The gate lives entirely on the server: no per-hit language routine
 * survives a stop. */
MDSynthSink {
    var <>synths;               /* Array of Synth (or nil for a silent track) */
    var <>controls;             /* Array of Array of symbols                 */
    var <>fireCount;            /* per track integer, sent as `trig`         */

    *new { |synths, controls|
        ^super.new.init(synths, controls)
    }
    init { |sy, ct|
        synths = sy;
        controls = ct;
        fireCount = Array.fill(synths.size, 0);
    }
    emitBlock { |time, block|
        block.do { |e|
            var track = e[\track];
            var synth = synths[track];
            if(synth.notNil) {
                var names = controls[track];
                var base = e[\base];
                var latch = e[\latch];
                /* Ordinary path: always the track base, so it never carries a
                 * lock into a neighbouring hit. */
                base.do { |v, i|
                    if(i < names.size) { synth.set(names[i].asString.toLower.asSymbol, v) };
                };
                /* Per-hit latch, only for a triggering step. A nil entry sends
                 * -1, the UGen's "no latch" sentinel, so controls this hit does
                 * not lock keep their ordinary smoothed value. */
                if(e[\trig] == true) {
                    latch.do { |v, i|
                        if(i < names.size) {
                            synth.set(("lock" ++ names[i].asString.toLower).asSymbol,
                                      v ?? { -1 })
                        };
                    };
                };
                if(e[\trig] == true) { this.fire(track) };
            };
        };
    }
    fire { |track|
        var synth = synths[track];
        if(synth.notNil) {
            fireCount[track] = (fireCount[track] ?? 0) + 1;
            synth.set(\trig, fireCount[track]);
        };
    }
    /* Free every owned Synth and forget the gates: nothing on the server or in
     * the language can fire this sink afterwards. */
    release {
        synths.do { |synth| if(synth.notNil) { protect { synth.free } } };
        synths = Array.fill(synths.size, nil);
        fireCount = Array.fill(fireCount.size, 0);
    }
}

/* The clock lives only here. It ticks the sequencer and nothing else. */
MDSequencerDriver {
    var <seq;
    var <clock;
    var <>tempo;
    var <>beatsPerStep;         /* default: one sixteenth note */
    var scheduled;

    *new { |seq, tempo = 120|
        ^super.new.init(seq, tempo)
    }
    init { |s, t|
        seq = s;
        tempo = t;
        beatsPerStep = 0.25;
        clock = nil;
        scheduled = nil;
    }
    isRunning { ^clock.notNil }
    start {
        this.stop;
        clock = TempoClock.new(tempo / 60);
        seq.start(0);
        /* One boundary per step; each is scheduled one step ahead of itself. */
        scheduled = clock.schedAbs(clock.beats, { |beats|
            seq.advanceStep(beats);
            beatsPerStep;
        });
        ^this;
    }
    stop {
        if(scheduled.notNil) { clock.clear; scheduled = nil };
        if(clock.notNil) { clock.clear; clock = nil };
        seq.stop(0);
        ^this;
    }
    restart { this.stop; this.start; }
    /* Live tempo: beats are musical, so the step interval follows the tempo
     * from the next boundary. */
    setTempo { |bpm|
        tempo = bpm;
        if(clock.notNil) { clock.tempo = bpm / 60 };
    }
}
