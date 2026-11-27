/* SPDX-License-Identifier: MIT
 * sequencer_live_test.scd - live transport checks on a private scsynth.
 *
 * Covers what the offline model test cannot: the real TempoClock driver, live
 * tempo/trig/lock edits, repeated start/stop, and that stop owns and frees the
 * track/master Synths and the private voice bus (no stray nodes, no stray
 * routines) while leaving unrelated nodes alone.
 *
 * MD_PORT selects the private server (default 57159). Uses 44100 Hz only.
 * Run:  sclang -l <config> -D firmware/legacy-sc/tests/sequencer_live_test.scd
 */
(
var port = ("MD_PORT".getenv ?? "57159").asInteger;
var buildDir = thisProcess.nowExecutingPath.standardizePath.dirname.dirname
    +/+ "build";
var opts = ServerOptions.new;
var failures = 0;
var srv, app, pat, check, other, before, after, desc;

check = { |name, cond|
    if(cond.asBoolean) { ("PASS " ++ name).postln } {
        ("FAIL " ++ name).postln; failures = failures + 1 };
};

opts.sampleRate = 44100;
opts.blockSize = 64;
opts.numOutputBusChannels = 2;
opts.numInputBusChannels = 0;
opts.zeroConf = false;
opts.ugenPluginsPath = if(File.exists(buildDir +/+ "libMDVoices.scx")) {
    [Platform.resourceDir +/+ "plugins", buildDir]
} { [Platform.resourceDir +/+ "plugins"] };

srv = Server(\mdSeqLiveTest, NetAddr("127.0.0.1", port), opts);
Server.default = srv;

srv.waitForBoot {
    if(srv.sampleRate.round(1) != 44100.0) {
        ("sequencer_live_test: wrong rate " ++ srv.sampleRate).postln;
        1.exit;
    };
    /* An unrelated node that stop must never touch. */
    other = Synth(\default, [\freq, 220, \amp, 0.0]);
    srv.sync;

    pat = MDTwoTrack.defaultPattern;
    app = MDTwoTrack.new(srv, 0.15);
    app.start(pat);
    srv.sync;

    check.("two track synths", app.trackSynths.size == 2);
    check.("master present", app.masterSynth.notNil);
    check.("playing", app.sequencer.isPlaying == true);
    check.("driver running", app.sequencer.driver.isRunning == true);

    before = app.sequencer.currentStep;
    0.5.wait;
    check.("clock advanced", (app.sequencer.currentStep != before)
        || (app.sequencer.driver.clock.beats > 0));

    /* Live edits take effect without restarting. */
    app.setTempo(96);
    check.("tempo applied", (app.sequencer.driver.tempo == 96)
        && (app.pattern.tempo == 96));
    app.toggleTrig(0, 2);
    check.("trig edit stored", app.pattern.tracks[0].steps[2].trig == true);
    app.setLock(0, 6, 0, 120);
    check.("lock stored", app.sequencer.effectiveValues(0, 6)[0] == 120);
    app.setLockEnabled(false);
    check.("bypass effective", app.sequencer.effectiveValues(0, 6)[0]
        == app.pattern.tracks[0].base[0]);
    check.("bypass keeps lock", app.pattern.tracks[0].steps[6].lockAt(0) == 120);
    app.setLockEnabled(true);
    0.4.wait;

    /* Repeated start/stop must not accumulate nodes or routines. */
    3.do { |i|
        app.stop;
        srv.sync;
        check.("stop frees track synths " ++ i, app.trackSynths.isNil);
        check.("stop frees voice bus " ++ i, app.voiceBus.isNil);
        check.("stop clears sequencer " ++ i, app.sequencer.isNil);
        app.start(pat);
        srv.sync;
    };
    check.("other node survives restarts", other.nodeID >= 0);

    app.stop;
    srv.sync;
    /* numSynths is a cached value; /status refreshes it with the server's own
     * live node count. */
    srv.sendMsg("/status");
    0.3.wait;
    desc = srv.numSynths;
    check.("only the unrelated node remains", desc == 1);
    0.5.wait;
    srv.sendMsg("/status");
    0.3.wait;
    after = srv.numSynths;
    check.("no node appears later", after == 1);

    /* Restart lands on step 0 again. */
    app.start(pat);
    /* `start` resets transport synchronously; check before the clock's first
     * tick advances it, so this is not a timing race. */
    check.("restart from step 0", app.sequencer.currentStep == 0);
    app.stop;
    srv.sync;

    other.free;
    srv.sync;
    if(failures == 0) { "sequencer_live_test: ALL PASS".postln } {
        ("sequencer_live_test: " ++ failures ++ " FAILURE(S)").postln };
    srv.quit;
    if(failures == 0) { 0.exit } { 1.exit };
};
)
