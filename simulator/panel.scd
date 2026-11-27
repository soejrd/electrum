/* Application-side panel adapter and semantic SOURCE display state. No DSP, latch or clock implementation here. */
(
var root = thisProcess.nowExecutingPath.dirname.dirname;
var port = ("MD_PANEL_OSC".getenv ?? "57141").asInteger;
var audioPort = ("MD_PANEL_AUDIO".getenv ?? "57140").asInteger;
var opts = ServerOptions.new, srv, app, pat, seq, sessions, queue, json, snapshot, handle;
var selectedParameter = 255, changedUntil = 0, changedValue = 0;
var recording = false, lastTrackHits = Array.fill(2, -100.0), observeHits;
var voiceMetadata = (root +/+ "firmware/legacy-sc/voices.json").parseJSONFile["buildable"];
var selected = 0, audio = ("MD_PANEL_SILENT".getenv ?? "0") != "1";
json = { |x|
    if(x.isNil) { "null" } {
        if(x == true) { "true" } {
            if(x == false) { "false" } {
                if(x.isNumber) { x.asString } {
                    if(x.isKindOf(Dictionary)) {
                        "{" ++ x.keys.asArray.collect { |k| json.(k.asString) ++ ":" ++ json.(x[k]) }.join(",") ++ "}"
                    } {
                        if((x.isArray and: { x.isString.not }) or: { x.isKindOf(List) }) {
                            "[" ++ x.collect { |v| json.(v) }.join(",") ++ "]"
                        } { "\"" ++ x.asString.replace("\\", "\\\\").replace("\"", "\\\"") ++ "\"" }
                    }
                }
            }
        }
    }
};
sessions = Dictionary.new; queue = List.new;
pat = MDTwoTrack.defaultPattern;
pat.tempo = ("MD_TEMPO".getenv ?? "120").asFloat.clip(30, 300);
seq = MDSequencer.new(pat);
observeHits = { |block|
    block.do { |event| if(event[\trig] == true) { lastTrackHits[event[\track]] = Main.elapsedTime } };
};
snapshot = { |session|
    var s = seq.snapshot, held = session[\held], step, viewTrack, track, md, mask, stored, bar;
    var steps = held.values.asArray.select { |v| v[\kind] == \step }.sort { |a, b| a[\order] < b[\order] };
    step = if(steps.isEmpty) { -1 } { steps.last[\step] };
    viewTrack = if(steps.isEmpty) { s[\selectedTrack] } { steps.last[\track] };
    s[\editStep] = step;
    s[\viewTrack] = viewTrack;
    s[\editValues] = if(step < 0) { s[\tracks][viewTrack][\base] } { seq.effectiveValues(viewTrack, step) };
    s[\held] = held.keys.asArray;
    s[\page] = "SOURCE";
    // The application reports -1 until the first step is dispatched.
    // This is dispatch feedback, not a measured audio-output timestamp.
    track = pat.tracks[viewTrack];
    md = voiceMetadata.detect { |v| v["sc_suffix"] == track.machine.asString };
    mask = 0;
    stored = Array.fill(8, 255);
    if(step >= 0) {
        track.steps[step].locks.keysValuesDo { |ci, v|
            mask = mask.bitOr(1 << ci); stored[ci] = v;
        };
    };
    // Display-only bar count over eight repetitions of the existing one-bar pattern.
    bar = if(seq.isPlaying and: { seq.driver.notNil } and: { seq.driver.clock.notNil }) {
        (seq.driver.clock.beats / 4).floor.asInteger.mod(8) + 1
    } { 255 };
    s[\recording] = recording;
    s[\trackHits] = lastTrackHits.collect { |t| seq.isPlaying and: { (Main.elapsedTime - t) < 0.15 } };
    s[\display] = (v: 2, connected: true, track: viewTrack + 1,
        machineId: md["machine_id"].asInteger, playing: seq.isPlaying,
        playhead: if(s[\playhead] < 0) { 255 } { s[\playhead] },
        selectedParameter: if(Main.elapsedTime < changedUntil) { selectedParameter } { 255 },
        selectedValue: changedValue, editStep: if(step < 0) { 255 } { step },
        locksEnabled: pat.lockEnabled, lockMask: mask,
        bpmTenths: (pat.tempo * 10).round.asInteger,
        base: track.base.copy, stored: stored, effective: s[\editValues],
        levels: [255, 255, 255], loopBar: bar);
    s[\audio] = audio;
    s;
};
handle = { |msg, addr|
    var request = msg[1], sid = msg[2].asString, op = msg[3].asString;
    var session = sessions[sid], n = msg[4].asInteger, type = msg[5].asString;
    var id = msg[6].asString, value = msg[7].asInteger, held, h, tr, ci, steps, response;
    if(session.isNil) { session = (held: Dictionary.new, last: 0, seen: Main.elapsedTime); sessions[sid] = session };
    session[\seen] = Main.elapsedTime; held = session[\held];
    if(op == "release") { held.clear };
    if((op == "input") and: { n > session[\last] }) {
        session[\last] = n;
        if(type == "button") {
            if(value == 1) {
                if(held[id].isNil) {
                    held[id] = (kind: \button);
                    case
                    { id == "play" } {
                        if(seq.isPlaying.not) {
                            selected = seq.selectedTrack;
                            if(audio) { app.start(pat); seq = app.sequencer } {
                                seq.driver = MDSequencerDriver.new(seq, pat.tempo); seq.driver.start;
                            };
                            seq.selectTrack(selected);
                            seq.sink = MDPanelFeedbackSink.new(seq.sink, observeHits);
                        }
                    }
                    { id == "stop" } {
                        selected = seq.selectedTrack;
                        if(audio) { app.stop } { if(seq.driver.notNil) { seq.driver.stop } };
                        seq = MDSequencer.new(pat); seq.selectTrack(selected);
                    }
                    { id == "record" } {
                        recording = recording.not;
                        sessions.values.do { |client| client[\held].clear };
                        // Keep RECORD down latched until release to suppress repeats.
                        held[id] = (kind: \button);
                        changedUntil = 0;
                    }
                    { id == "mode" } { seq.setLockEnabled(pat.lockEnabled.not) }
                    { id.beginsWith("step-") } {
                        var si = id.copyRange(5, id.size-1).asInteger - 1;
                        if(si.inclusivelyBetween(0,15)) {
                            if(recording.not or: { held["track"].notNil }) {
                                if(si < pat.trackCount) { seq.selectTrack(si); changedUntil = 0 };
                                held[id] = (kind: \select);
                            } {
                                held[id] = (kind: \step, track: seq.selectedTrack, step: si, used: false, order: n, pressedAt: Main.elapsedTime);
                            }
                        }
                    };
                }
            } {
                h = held.removeAt(id);
                if(recording and: { h.notNil } and: { h[\kind] == \step } and: { h[\used].not } and: { (Main.elapsedTime - h[\pressedAt]) < 0.5 }) {
                    if(seq.toggleTrig(h[\track], h[\step]).not) {
                        seq.clearLocks(h[\track], h[\step]);
                    };
                };
            }
        };
        if(type == "encoder" and: { id.size == 9 } and: { id.beginsWith("encoder-") }) {
            ci = id.last.ascii - $a.ascii;
            if(ci.inclusivelyBetween(0,7) and: { value.abs == 1 }) {
                selectedParameter = ci; changedUntil = Main.elapsedTime + 2;
                steps = held.values.asArray.select { |v| recording and: { v[\kind] == \step } }.sort { |a, b| a[\order] < b[\order] };
                if(steps.isEmpty) {
                    tr = seq.selectedTrack;
                    seq.setBase(tr, ci, pat.tracks[tr].base[ci] + value);
                    changedValue = pat.tracks[tr].base[ci];
                } {
                    steps.do { |v|
                        var track = pat.tracks[v[\track]];
                        var current = track.steps[v[\step]].lockAt(ci) ?? { track.base[ci] };
                        seq.setLock(v[\track], v[\step], ci, current + value);
                        changedValue = track.steps[v[\step]].lockAt(ci);
                        v[\used] = true;
                    };
                };
            }
        };
    };
    response = json.((v: 1, ack: session[\last], snapshot: snapshot.(session)));
    addr.sendMsg('/panel/reply', request, response);
};
thisProcess.openUDPPort(port);
OSCdef(\mdPanel, { |msg, time, addr|
    if(addr.ip == "127.0.0.1") { queue.add([msg, addr]) };
}, '/panel/request', recvPort: port);
Routine({
    if(audio) {
        opts.sampleRate = 44100; opts.blockSize = 64;
        opts.numInputBusChannels = 0; opts.numOutputBusChannels = 2;
        opts.zeroConf = false;
        opts.ugenPluginsPath = [Platform.resourceDir +/+ "plugins", root +/+ "firmware/build"];
        srv = Server(\mdPanelServer, NetAddr("127.0.0.1", audioPort), opts);
        Server.default = srv;
        srv.bootSync;
        app = MDTwoTrack.new(srv, 0.35);
        app.buildDefs; srv.sync;
    };
    // Expose the same application commands for same-process CLI/tests.
    ~mdPanelSnapshot = { seq.snapshot };
    ~mdPanelSequencer = { seq };
    "MD PANEL READY".postln;
    loop {
        while { queue.notEmpty } {
            var item = queue.removeAt(0);
            try { handle.(item[0], item[1]) } { |err|
                err.reportError;
                item[1].sendMsg('/panel/reply', item[0][1], "{\"error\":\"application command failed\"}");
            };
        };
        // Lost clients cannot strand a hold, even if the bridge itself dies.
        sessions.keys.asArray.do { |sid|
            if((Main.elapsedTime - sessions[sid][\seen]) > 2) { sessions.removeAt(sid) };
        };
        0.01.wait;
    };
}).play(AppClock);
)
