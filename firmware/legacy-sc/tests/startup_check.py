#!/usr/bin/env python3
"""Render actual MDTwoTrack SynthDefs: first-block hits, locks and linear master.

Defaults target the Mac install; pass --sclang, --scsynth and --plugins elsewhere.
No audio device is opened. A trigger on node creation previously lost EFM-BD's
first hit; delayed-hit latch tests did not exercise this startup path.
"""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from sequencer_latch_check import bundle, message

LEGACY = Path(__file__).resolve().parents[1]
FW = LEGACY.parent
APP = '/Applications/SuperCollider.app/Contents'


def run(cmd, **kwargs):
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=40, **kwargs)
    log = p.stdout + p.stderr
    if p.returncode or any(s in log for s in ('ERROR:', 'FAILURE IN SERVER', 'not found')):
        raise RuntimeError(log)
    return p


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sclang', default=APP + '/MacOS/sclang')
    ap.add_argument('--scsynth', default=APP + '/Resources/scsynth')
    ap.add_argument('--plugins', default=APP + '/Resources/plugins')
    args = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='md-startup-') as d:
        tmp = Path(d)
        script = tmp / 'defs.scd'
        script.write_text(r'''(
var app = MDTwoTrack.new(Server.default);
var dir = "MD_STARTUP_DEFS".getenv;
app.buildDefs;
[\md_tt_EFM_BD, \md_tt_TRX_SD, \md_tt_master].do { |name|
    SynthDescLib.global.at(name).def.writeDefFile(dir);
};
SynthDef(\startup_constant, { Out.ar(16, DC.ar(0.5).dup) }).writeDefFile(dir);
0.exit;
)''')
        core = os.environ.get('SC_CLASS_LIBRARY')
        includes = ['--include-path', core] if core else []
        run([args.sclang, *includes, '--include-path', str(LEGACY / 'sc'), '-D', str(script)],
            env=dict(os.environ, MD_STARTUP_DEFS=d))

        def render(messages):
            messages.append(bundle(.2, [message('/g_freeAll', 0)]))
            (tmp / 'score').write_bytes(b''.join(struct.pack('>i', len(m)) + m for m in messages))
            run([args.scsynth, '-U', args.plugins + os.pathsep + str(FW / 'build'),
                 '-i', '0', '-o', '2', '-z', '64', '-D', '0', '-N',
                 str(tmp / 'score'), '_', str(tmp / 'out'), '44100', 'RAW', 'float'])
            raw = (tmp / 'out').read_bytes()
            return struct.unpack('<%df' % (len(raw) // 4), raw)

        for voice in ('EFM_BD', 'TRX_SD'):
            name = 'md_tt_' + voice
            for frame in (0, 64, 512):
                sounds = []
                for pitch in (30, 100):
                    sounds.append(render([
                        bundle(0, [message('/d_load', str(tmp / (name + '.scsyndef')))]),
                        bundle(0, [message('/s_new', name, 1000, 0, 0, 'amp', .3)]),
                        bundle(frame / 44100, [message('/n_set', 1000,
                            'lockptch', float(pitch), 'lockdec', 30., 'trig', 1.)])]))
                assert all(max(map(abs, x)) > .001 for x in sounds), (voice, frame, 'first hit silent')
                assert max(abs(a-b) for a,b in zip(*sounds)) > .001, (voice, frame, 'first hit ignores lock')
                print('PASS', voice, 'first hit + pitch lock at frame', frame)
        audio = render([
            bundle(0, [message('/d_load', str(tmp / 'startup_constant.scsyndef')),
                       message('/d_load', str(tmp / 'md_tt_master.scsyndef'))]),
            bundle(0, [message('/s_new', 'startup_constant', 1000, 0, 0),
                       message('/s_new', 'md_tt_master', 1001, 1, 0, 'in', 16, 'dry', 1.)])])
        assert abs(audio[1024] - .5) < 1e-6, 'master is not linear'
        print('PASS master gain is linear (no saturation/compression/clipping)')


if __name__ == '__main__':
    main()
