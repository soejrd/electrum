/* SPDX-License-Identifier: MIT
 * 05_two_track.scd - two-track sequencer with parameter locks (first slice).
 *
 *   EFM-BD on track 1 (kick on the quarters)
 *   TRX-SD on track 2 (snare on 2 and 4)
 *   16 sixteenth-note steps, 120 BPM, loop
 *
 *   MD_TEMPO=120        starting tempo
 *   MD_RECORD=1         record to ~/md_two_track.wav, then exit
 *   MD_RECORD_SECONDS=8 recording length (default 8)
 *   MD_PORT=57131       private scsynth port
 *   MD_SYNTAX_ONLY=1    parse and stop (no server, no audio)
 *
 * Usage (the launch script supplies the class include path):
 *   firmware/legacy-sc/scripts/md_sequence.sh
 *   MD_TEMPO=96 firmware/legacy-sc/scripts/md_sequence.sh
 *
 * Stop: Ctrl-C, or firmware/legacy-sc/scripts/md_sequence_stop.sh.
 *
 * Live commands (evaluate in this process or adapt for the simulator):
 *   ~mdSeq.setTempo(96)                    tempo changes at the next step
 *   ~mdSeq.toggleTrig(0, 2)                toggle a kick step
 *   ~mdSeq.setLock(0, 4, 0, 100)           kick step 4, PTCH = 100
 *   ~mdSeq.removeLock(0, 4, 0)             back to base
 *   ~mdSeq.setLockEnabled(false)           bypass locks; stored locks kept
 *   ~mdSeq.snapshot                        transport/step/base/lock state
 *
 * A lock is latched at its own hit's trigger, so it does not affect the
 * preceding hit and the following unlocked hit returns to base. See
 * firmware/requirements.md.
 */
(
var syntaxOnly = ("MD_SYNTAX_ONLY".getenv ?? "0").asInteger != 0;
var doRecord   = ("MD_RECORD".getenv ?? "0").asInteger != 0;
var recSecs    = ("MD_RECORD_SECONDS".getenv ?? "8").asFloat.max(1);
var tempo      = ("MD_TEMPO".getenv ?? "120").asFloat;
var port       = ("MD_PORT".getenv ?? "57131").asInteger;
var scriptDir  = thisProcess.nowExecutingPath.standardizePath.dirname;
var buildDir   = scriptDir.dirname +/+ "build";
var pluginDirs = [Platform.resourceDir +/+ "plugins", buildDir];
var opts, srv, pat, app;

if(syntaxOnly) {
    "md_two_track: syntax ok".postln;
    0.exit;
};
if(MDTwoTrack.checkVoices.not) { 1.exit };

opts = ServerOptions.new;
opts.sampleRate           = 44100;
opts.blockSize            = 64;
opts.numOutputBusChannels = 2;
opts.numInputBusChannels  = 0;
opts.memSize              = 131072;
opts.maxNodes             = 1024;
opts.zeroConf             = false;
opts.ugenPluginsPath = if(File.exists(buildDir +/+ "libMDVoices.scx")) {
    pluginDirs
} {
    [Platform.resourceDir +/+ "plugins"]
};

srv = Server(\mdTwoTrackServer, NetAddr("127.0.0.1", port), opts);
/* Synth/Bus default to Server.default; this script runs in its own sclang. */
Server.default = srv;

srv.waitForBoot {
    if(srv.sampleRate.round(1) != 44100.0) {
        Error("md_two_track: server is at % Hz; the voices are 44100 Hz only."
            .format(srv.sampleRate)).throw;
    };
    "md_two_track: server % Hz, block %, % voices available".format(
        srv.sampleRate, opts.blockSize, MDVoices.buildable.size).postln;

    pat = MDTwoTrack.defaultPattern;
    pat.tempo = tempo;
    app = MDTwoTrack.new(srv, 0.5);
    ~mdSeq = app;
    ~mdSeqPattern = pat;
    app.start(pat);

    "  stop: Ctrl-C, or firmware/legacy-sc/scripts/md_sequence_stop.sh".postln;
    "  commands: ~mdSeq.snapshot, .setTempo, .toggleTrig, .setLock, "
        ".removeLock, .setLockEnabled, .stop".postln;

    if(doRecord) {
        srv.record(Platform.userHomeDir +/+ "md_two_track.wav", 0, 2, nil, recSecs);
        ("md_two_track: recording % s".format(recSecs)).postln;
        (recSecs + 1).wait;
        app.stop;
        srv.quit;
        0.exit;
    };
};
)
