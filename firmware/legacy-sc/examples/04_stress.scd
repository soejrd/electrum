/* SPDX-License-Identifier: MIT
 * 04_stress.scd - live stress graph for the MD voice UGens.
 *
 * 16 tracks of EFM/PI/TRX voices, two filters and drive per voice, shared
 * delay and reverb, master drive and compressor.
 *
 *   MD_TRACKS=16          track count (default 16, the nominal count)
 *   MD_TRACKS=20          the 20-voice stress case
 *   MD_TRACKS=4           small graph, useful while listening
 *   MD_RECORD=1           record to ~/md_stress_live.wav, then exit
 *   MD_RECORD_SECONDS=20  recording length (default 20)
 *   MD_PORT=57130         private scsynth port
 *   MD_REPORT=0           silence the periodic CPU/node report
 *   MD_SYNTAX_ONLY=1      parse and stop (no server, no audio)
 *
 * Usage (the launch script supplies the class include path):
 *   firmware/legacy-sc/scripts/md_stress.sh
 *   MD_TRACKS=20 firmware/legacy-sc/scripts/md_stress.sh
 *
 * The MD_* UGens are defined at 44.1 kHz only; this script requests 44100 and
 * refuses to play at any other rate rather than detuning. Node order matters:
 * every source and send write must finish before the master reads the shared
 * buses in the same block, so tracks sit at the head and the master at the
 * tail. Tracks write to shared dry/delay/reverb buses allocated once.
 *
 * Stop: Ctrl-C in the launch script, or firmware/legacy-sc/scripts/md_stop.sh.
 * See docs/pi-measurement.md; no Pi measurement has been taken.
 */
(
var nTracks      = ("MD_TRACKS".getenv ?? "16").asInteger.clip(1, 20);
var doRecord     = ("MD_RECORD".getenv ?? "0").asInteger != 0;
var syntaxOnly   = ("MD_SYNTAX_ONLY".getenv ?? "0").asInteger != 0;
var doReport     = ("MD_REPORT".getenv ?? "1").asInteger != 0;
var runSecs      = ("MD_RUN_SECONDS".getenv ?? "0").asFloat.max(0);
var recSecs      = ("MD_RECORD_SECONDS".getenv ?? "20").asFloat.max(1);
var port         = ("MD_PORT".getenv ?? "57130").asInteger;
var voices       = MDVoices.buildable;
var scriptDir    = thisProcess.nowExecutingPath.standardizePath.dirname;
var buildDir     = scriptDir.dirname +/+ "build";
var pluginDirs   = [("MD_SC_PLUGINS".getenv ?? (Platform.resourceDir +/+ "plugins")), buildDir];
/* Conservative levels. The graph is stereo throughout. */
var trackAmp      = 0.16;   /* per-track level before the shared sums     */
var drivePerVoice = 1.3;    /* per-voice pre-gain into tanh               */
var sendDelay     = 0.18;
var sendReverb    = 0.12;
var masterDry     = 0.75;
var masterDelay   = 0.55;
var masterReverb  = 0.45;
var masterDrive   = 1.4;
var delayTime     = 0.35;   /* seconds                                    */
var delayFeedback = 0.42;   /* linear feedback in the delay loop          */
var delayLPF      = 4000;
var compThresh    = 0.55;
var compSlope     = 0.25;   /* slopeAbove; 0.25 is 4:1 above the threshold */
var compClamp     = 0.010;
var compRelax     = 0.180;
var opts, srv, dryBus, dSendBus, rSendBus, defs, startTrack;

if(syntaxOnly) {
    "md_stress: syntax ok".postln;
    0.exit;
};

/* A dedicated server instance, so an open SuperCollider IDE is untouched.
 * 44100 Hz is not optional: the voice ABI is defined there, and the UGen
 * silences itself at any other rate rather than detuning. */
opts = ServerOptions.new;
opts.sampleRate           = 44100;
opts.blockSize            = ("MD_BLOCK".getenv ?? "64").asInteger;
opts.numOutputBusChannels = 2;
opts.numInputBusChannels  = 0;
opts.memSize              = 131072;
opts.maxNodes             = 4096;
opts.maxSynthDefs         = 4096;
opts.numWireBufs          = 128;
opts.zeroConf             = false;
/* Keep the stock plugin directory first so standard UGens still resolve, then
 * the project build directory when the plugin was not installed globally. */
opts.ugenPluginsPath = pluginDirs;

srv = Server(\mdStress, NetAddr("127.0.0.1", port), opts);
/* Synth/Bus/record default to Server.default, so route them at this instance.
 * The script runs in its own sclang process, so this does not affect an IDE. */
Server.default = srv;

srv.waitForBoot {
    if(srv.sampleRate.round(1) != 44100.0) {
        Error("md_stress: server is at % Hz; this plugin is defined at 44100 Hz."
            .format(srv.sampleRate)).throw;
    };
    "md_stress: server % Hz, block %, % tracks".format(
        srv.sampleRate, opts.blockSize, nTracks).postln;

    /* Shared stereo buses, allocated before any synth exists. */
    dryBus   = Bus.audio(srv, 2);
    dSendBus = Bus.audio(srv, 2);
    rSendBus = Bus.audio(srv, 2);

    /* One SynthDef per buildable voice: the UGen class is fixed at build time,
     * so a machine change is a synth replacement. */
    defs = voices.collect { |suffix|
        var cls = MDVoices.classFor(suffix);
        var n   = cls.controls.size;
        SynthDef(("md_track_" ++ suffix).asSymbol, { |out, amp = 0.16,
                    drive = 1.3, f1Freq = 3000, f1Q = 0.6,
                    f2Freq = 40, f2Q = 0.7, sendD = 0.18, sendR = 0.12,
                    rate = 1, pan = 0,
                    ctl0 = 64, ctl1 = 64, ctl2 = 64, ctl3 = 64,
                    ctl4 = 64, ctl5 = 64, ctl6 = 64, ctl7 = 64|
            var knob = [ctl0, ctl1, ctl2, ctl3, ctl4, ctl5, ctl6, ctl7];
            var trig = MDTrigger.gate(Impulse.ar(rate), 0.002);
            var sig  = cls.new1('audio', trig, *knob.copyRange(0, n - 1));
            var f1   = RLPF.ar(sig, f1Freq.clip(20, 18000), f1Q.clip(0.05, 1));
            var f2   = RHPF.ar(f1, f2Freq.clip(20, 1000), f2Q.clip(0.05, 1));
            var drv  = (f2 * drive).tanh * amp;
            /* The voice is mono; place it in the stereo field before summing. */
            var st   = Pan2.ar(drv, pan);
            Out.ar(out, st);                     /* dry sum        */
            Out.ar(dSendBus.index, st * sendD);  /* delay send     */
            Out.ar(rSendBus.index, st * sendR);  /* reverb send    */
        }).add;
    };

    /* Shared delay, reverb and master. Reads only the shared buses. */
    SynthDef(\md_master, { |dryBus, dSendBus, rSendBus, out = 0,
                            drive = 1.4, dry = 0.75, delay = 0.55,
                            reverb = 0.45, delayTime = 0.35,
                            delayFB = 0.42, delayLPF = 4000,
                            compThresh = 0.55, compSlope = 0.25,
                            compClamp = 0.01, compRelax = 0.18|
        var dryIn  = In.ar(dryBus, 2);
        var dIn    = In.ar(dSendBus, 2).sum;
        var rIn    = In.ar(rSendBus, 2).sum;
        var fbk, echo, wet, mixed, master;

        /* One delay tap with damped feedback. LocalIn is one block late by
         * design; the tap is far longer than that. */
        fbk  = LocalIn.ar(1);
        echo = DelayC.ar(dIn + (fbk * delayFB), 1.0, delayTime);
        echo = RLPF.ar(echo, delayLPF, 0.5);
        LocalOut.ar(echo);

        wet    = FreeVerb.ar(rIn, 0.6, 0.9, 0.6);
        mixed  = (dryIn * dry) + ((echo * delay).dup) + (wet * reverb);
        master = (mixed * drive).tanh;
        master = Compander.ar(master, master,
                              thresh: compThresh, slopeBelow: 1,
                              slopeAbove: compSlope,
                              clampTime: compClamp, relaxTime: compRelax);
        Out.ar(out, master.clip2(0.95));
    }).add;

    srv.sync;

    startTrack = { |i, voiceIndex = nil|
        var vi = voiceIndex ?? { i % voices.size };
        Synth(defs[vi].name, [
            \out,    dryBus.index,
            \amp,    trackAmp,
            \drive,  drivePerVoice,
            \rate,   0.5 + (i * 0.13),
            \f1Freq, 1800 + (i * 320),
            \f2Freq, 30 + (i * 4),
            \sendD,  sendDelay,
            \sendR,  sendReverb,
            /* Spread tracks across the field; odd track counts stay centred. */
            \pan,    if(nTracks > 1) { (i / (nTracks - 1) * 2 - 1) } { 0 }
        ], addAction: \addToHead);
    };

    /* Master last: everything at the head writes before it reads. */
    Synth(\md_master, [
        \dryBus, dryBus.index, \dSendBus, dSendBus.index,
        \rSendBus, rSendBus.index, \out, 0,
        \drive, masterDrive, \dry, masterDry,
        \delay, masterDelay, \reverb, masterReverb,
        \delayTime, delayTime, \delayFB, delayFeedback, \delayLPF, delayLPF,
        \compThresh, compThresh, \compSlope, compSlope,
        \compClamp, compClamp, \compRelax, compRelax
    ], addAction: \addToTail);

    ~mdTracks = Array.newClear(nTracks);
    nTracks.do { |i| ~mdTracks[i] = startTrack.(i) };

    /* Live load report: server CPU and node count, for a quick sanity check.
     * This is a Mac observation, not a Pi measurement. */
    if(doReport) {
        ~mdReporter = Routine({
            inf.do {
                5.0.wait;
                "md_stress: avgCPU %, peakCPU %, nodes %".format(
                    srv.avgCPU.round(0.1), srv.peakCPU.round(0.1),
                    srv.numSynths).postln;
            };
        }).play;
    } { ~mdReporter = nil };

    /* Dense parameter traffic: nudge a random knob on a random live track. */
    ~mdUpdater = Routine({
        inf.do {
            var live = ~mdTracks.reject(_.isNil);
            if(live.notEmpty) {
                live.choose.set(("ctl" ++ 8.rand).asSymbol, 20 + 100.rand);
            };
            (1.0 / 40).wait;
        };
    }).play;

    /* Replace a machine now and then. The new synth is added before freeing
     * the old one, so the graph never has a hole. */
    ~mdReplacer = Routine({
        inf.do {
            var i = ~mdTracks.size.rand;
            var old = ~mdTracks[i];
            if(old.notNil) {
                ~mdTracks[i] = startTrack.(i, voices.size.rand);
                old.free;
            };
            3.0.wait;
        };
    }).play;

    ~mdHalt = {
        ~mdReporter !? { |r| r.stop };
        ~mdUpdater.stop;
        ~mdReplacer.stop;
        ~mdTracks.do(_.free);
        ~mdTracks = nil;
        srv.freeAll;
        "md_stress: stopped".postln;
    };

    if(doRecord) {
        srv.record(Platform.userHomeDir +/+ "md_stress_live.wav", 0, 2, nil, recSecs);
        ("md_stress: recording % s".format(recSecs)).postln;
    };

    "md_stress running: % tracks, % machine types".format(
        nTracks, voices.size).postln;
    "  stop: Ctrl-C, or firmware/legacy-sc/scripts/md_stop.sh".postln;
    "  voices: %".format(voices).postln;

    if(doRecord) {
        (recSecs + 1).wait;
        ~mdHalt.value;
        srv.quit;
        0.exit;
    } {
        if(runSecs > 0) {
            runSecs.wait;
            ~mdHalt.value;
            srv.quit;
            0.exit;
        };
    };
};
)
