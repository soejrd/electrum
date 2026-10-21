/* SPDX-License-Identifier: MIT
 * sequencer_test.scd - deterministic checks for the sequencer model.
 *
 * Drives MDSequencer directly with the recording sink, so there is no server
 * and no real clock: this validates logical lock correctness (base/lock merge,
 * restoration, removal, bypass, track isolation, wraparound, stop/restart,
 * lead dispatch) independently of audible parameter settling. Audible settling
 * is measured separately by sequencer_audio_check.py.
 *
 * Run:  sclang -l <config> firmware/tests/sequencer_test.scd
 * Exit code 0 = all passed, 1 = a failure.
 */
(
var failures = 0;
var check = { |name, cond|
    if(cond.asBoolean) {
        ("PASS " ++ name).postln;
    } {
        ("FAIL " ++ name).postln;
        failures = failures + 1;
    };
};
/* event for a given boundary index b and track t. `start` emits a prime block
 * (index 0) first, so boundary b lands in blocks[b + 1]. */
var ev = { |sink, b, t| sink.blocks[b + 1][1][t] };

var mkPattern = {
    var bd = MDPatternTrack.new(\EFM_BD,
        [\PTCH, \DEC, \RAMP, \RDEC, \MOD, \MFRQ, \MDEC, \MFB], 16);
    var sd = MDPatternTrack.new(\TRX_SD,
        [\PTCH, \DEC, \BUMP, \BENV, \SNAP, \TONE, \TUNE, \CLIP], 16);
    var pat = MDPattern.new(16, 120);
    pat.addTrack(bd);
    pat.addTrack(sd);
    pat
};

/* ---- base/lock merge + restoration ------------------------------------ */
"--- base / lock merge ---".postln;
{
    var pat = mkPattern.value;
    var bd = pat.tracks[0];
    var sink = MDRecordingSink.new;
    var seq = MDSequencer.new(pat, sink, 1);

    /* base PTCH 40, DEC 90; step 3 locks PTCH 100 only. */
    seq.setBase(0, 0, 40);
    seq.setBase(0, 1, 90);
    seq.setLock(0, 3, 0, 100);

    check.("effective step3 = base+locks", seq.effectiveValues(0, 3)
        == [100, 90, 64, 64, 64, 64, 64, 64]);
    check.("effective step4 restores all", seq.effectiveValues(0, 4)
        == [40, 90, 64, 64, 64, 64, 64, 64]);
    check.("base unchanged after lock", bd.base[0] == 40);
}.value;

/* ---- lock removal + clear --------------------------------------------- */
"--- lock removal ---".postln;
{
    var pat = mkPattern.value;
    var seq = MDSequencer.new(pat, MDRecordingSink.new, 1);
    seq.setBase(0, 1, 30);
    seq.setLock(0, 2, 1, 90);
    check.("lock present", seq.effectiveValues(0, 2)[1] == 90);
    seq.removeLock(0, 2, 1);
    check.("lock removed", seq.effectiveValues(0, 2)[1] == 30);
    seq.setLock(0, 2, 0, 10);
    seq.setLock(0, 2, 1, 20);
    seq.clearLocks(0, 2);
    check.("clearLocks", seq.effectiveValues(0, 2) == pat.tracks[0].base);
}.value;

/* ---- bypass preserves stored locks ------------------------------------ */
"--- bypass ---".postln;
{
    var pat = mkPattern.value;
    var seq = MDSequencer.new(pat, MDRecordingSink.new, 1);
    seq.setBase(0, 0, 50);
    seq.setLock(0, 5, 0, 110);
    seq.setLockEnabled(false);
    check.("bypass ignores locks", seq.effectiveValues(0, 5)[0] == 50);
    seq.setLockEnabled(true);
    check.("re-enable restores lock", seq.effectiveValues(0, 5)[0] == 110);
}.value;

/* ---- track isolation -------------------------------------------------- */
"--- track isolation ---".postln;
{
    var pat = mkPattern.value;
    var seq = MDSequencer.new(pat, MDRecordingSink.new, 1);
    seq.setBase(0, 0, 20);
    seq.setBase(1, 0, 100);
    seq.setLock(0, 7, 0, 111);
    check.("track0 lock only", seq.effectiveValues(0, 7)[0] == 111);
    check.("track1 unaffected", seq.effectiveValues(1, 7)[0] == 100);
    check.("track1 step0 base", seq.effectiveValues(1, 0)[0] == 100);
}.value;

/* ---- lead dispatch: target one step ahead, hit sees settled ----------- */
"--- lead dispatch ---".postln;
{
    var pat = mkPattern.value;
    var sink = MDRecordingSink.new;
    var seq = MDSequencer.new(pat, sink, 1);
    seq.setBase(0, 0, 64);
    seq.setLock(0, 1, 0, 100);      /* step 1 locks PTCH=100 */
    seq.start(0);
    seq.advanceStep(100);           /* boundary 0: fire step 0 */
    check.("boundary0 hit sees base 64", ev.(sink, 0, 0)[\sounding][0] == 64);
    check.("boundary0 targets step1 lock", ev.(sink, 0, 0)[\target][0] == 100);
    check.("boundary0 trig is step0", ev.(sink, 0, 0)[\trig] == false);
    seq.advanceStep(200);           /* boundary 1: fire step 1 */
    check.("boundary1 hit sees lock 100", ev.(sink, 1, 0)[\sounding][0] == 100);
    check.("boundary1 targets step2 base", ev.(sink, 1, 0)[\target][0] == 64);
    check.("boundary1 step index", ev.(sink, 1, 0)[\step] == 1);
}.value;

/* leadSteps = 0: target at the boundary -> hit sees the pre-change value */
"--- lead dispatch, leadSteps 0 (limitation made visible) ---".postln;
{
    var pat = mkPattern.value;
    var sink = MDRecordingSink.new;
    var seq = MDSequencer.new(pat, sink, 0);
    seq.setBase(0, 0, 64);
    seq.setLock(0, 1, 0, 100);
    seq.start(0);
    seq.advanceStep(100);           /* boundary0: fire step0, target step0=base */
    seq.advanceStep(200);           /* boundary1: fire step1 (sees base: stale) */
    seq.advanceStep(300);           /* boundary2: fire step2 (sees step1's 100) */
    check.("lead0 step1 hit sees base (stale)", ev.(sink, 1, 0)[\sounding][0] == 64);
    check.("lead0 step2 hit sees lock", ev.(sink, 2, 0)[\sounding][0] == 100);
}.value;

/* ---- wraparound ------------------------------------------------------- */
"--- wraparound ---".postln;
{
    var pat = mkPattern.value;
    var sink = MDRecordingSink.new;
    var seq = MDSequencer.new(pat, sink, 1);
    seq.setLock(0, 0, 0, 111);
    seq.start(0);
    /* 16 boundaries: fire steps 0..15, ending back on step 0. */
    16.do { |i| seq.advanceStep(i * 100) };
    check.("wrapped to step 0", seq.currentStep == 0);
    /* boundary 15 fires step 15 and targets the wrapped step 0 lock. */
    check.("step15 boundary targets wrapped step0 lock",
        ev.(sink, 15, 0)[\target][0] == 111);
    /* boundary 16 fires the wrapped step 0 and sees its lock. */
    seq.advanceStep(1600);
    check.("step0 after wrap sees its lock", ev.(sink, 16, 0)[\sounding][0] == 111);
}.value;

/* ---- trig toggle ------------------------------------------------------ */
"--- trig toggle ---".postln;
{
    var pat = mkPattern.value;
    var sink = MDRecordingSink.new;
    var seq = MDSequencer.new(pat, sink, 1);
    var on = seq.toggleTrig(0, 4);
    check.("toggle sets true", on == true);
    check.("step4 trig true", seq.pattern.tracks[0].steps[4].trig == true);
    seq.toggleTrig(0, 4);
    check.("toggle sets false", seq.pattern.tracks[0].steps[4].trig == false);
}.value;

/* ---- stop clears pending; restart from step 1 ------------------------- */
"--- stop / restart ---".postln;
{
    var pat = mkPattern.value;
    var sink = MDRecordingSink.new;
    var seq = MDSequencer.new(pat, sink, 1);
    var before, blockCount;
    seq.setLock(0, 0, 0, 120);
    seq.start(0);
    seq.advanceStep(100);
    seq.advanceStep(200);
    check.("playing before stop", seq.isPlaying == true);
    check.("step advanced", seq.currentStep == 2);
    seq.stop(300);
    check.("stopped", seq.isPlaying == false);
    check.("step reset to 0", seq.currentStep == 0);
    /* A stop must not leave a value that could fire later: a boundary while
     * stopped emits nothing, and restart re-primes from a fresh state. */
    before = sink.blocks.size;
    blockCount = sink.blocks.size;
    3.do { seq.advanceStep(0) };
    check.("stopped advanceStep emits nothing", sink.blocks.size == blockCount);
    seq.start(400);
    /* The restart emits a fresh prime block at index `before`. */
    check.("restart re-primes step0", sink.blocks[before][1][0][\step] == 0);
    check.("restart primes step0 lock", sink.blocks[before][1][0][\sounding][0] == 120);
}.value;

/* ---- snapshot shape --------------------------------------------------- */
"--- snapshot ---".postln;
{
    var pat = mkPattern.value;
    var seq = MDSequencer.new(pat, MDRecordingSink.new, 1);
    var snap;
    seq.selectTrack(1);
    snap = seq.snapshot;
    check.("snapshot transport", snap[\transport] == \stopped);
    check.("snapshot step", snap[\step] == 0);
    check.("snapshot selectedTrack", snap[\selectedTrack] == 1);
    check.("snapshot track count", snap[\tracks].size == 2);
    check.("snapshot machine", snap[\tracks][0][\machine] == \EFM_BD);
}.value;

"".postln;
if(failures == 0) {
    "sequencer_test: ALL PASS".postln;
    0.exit;
} {
    ("sequencer_test: " ++ failures ++ " FAILURE(S)").postln;
    1.exit;
};
)
