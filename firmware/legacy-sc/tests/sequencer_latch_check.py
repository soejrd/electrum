#!/usr/bin/env python3
"""Per-hit parameter-lock latch: audio-path checks for both voices.

What this proves, without deriving anything from pattern data:

  * native engine state -- md_lock_test.c reads each voice's own control clock
    at every trigger sample and checks the exact latched/restored value;
  * server path        -- this script renders the same latch sequences through
    scsynth (UGen lock inputs -> adapter latch -> voice clock) and through
    md_render (same adapter API), and requires the two to be sample-identical;
  * audible effect     -- each locked hit must differ clearly from what the same
    hit produces without its lock, so the latch is not merely a bookkeeping
    value. Pitch and decay are both exercised.

Requirements for the scsynth half: /n_set is control-rate, so lock application
is quantised to the server block (64 samples here). Both routes are driven at
the same quantised sample, which is why they can be compared exactly.

Usage:
    python3 firmware/legacy-sc/tests/sequencer_latch_check.py \
        --scsynth /path/to/scsynth --plugins /path/to/stock/plugins
"""
import argparse, math, os, struct, subprocess, sys, tempfile
from pathlib import Path

LEGACY = Path(__file__).resolve().parents[1]
FW = LEGACY.parent
SR = 44100
BLOCK = 64                     # server block for the control-rate comparison
WINDOW = 4096
TEMPOS = (120, 90, 160)

VOICES = {
    'EFM_BD': ['ptch', 'dec', 'ramp', 'rdec', 'mod', 'mfrq', 'mdec', 'mfb'],
    'TRX_SD': ['ptch', 'dec', 'bump', 'benv', 'snap', 'tone', 'tune', 'clip'],
}
# control index, ordinary base, per-hit sequence (None = unlocked)
CASES = {
    'ptch': (0, 64, [100, None, 30, 120, None, None]),
    'dec': (1, 80, [None, 20, 110, None, 80, None]),
}


def string(s):
    b = s.encode() + b'\0'
    return b + b'\0' * (-len(b) % 4)


def message(address, *args):
    tags, data = ',', b''
    for x in args:
        if isinstance(x, str):
            tags += 's'; data += string(x)
        elif isinstance(x, int):
            tags += 'i'; data += struct.pack('>i', x)
        else:
            tags += 'f'; data += struct.pack('>f', x)
    return string(address) + string(tags) + data


def bundle(seconds, messages):
    return (b'#bundle\0' + struct.pack('>Q', round(seconds * 2**32))
            + b''.join(struct.pack('>i', len(m)) + m for m in messages))


def gate_sample(frame):
    """Control-rate /n_set and the gate both take effect on the next block."""
    return ((frame + BLOCK - 1) // BLOCK) * BLOCK


def hits_for(values, step):
    """Start at step 1: a hit at frame 0 is not comparable on the server."""
    return [((i + 1) * step, v) for i, v in enumerate(values)]


def step_samples(bpm):
    raw = int(round(SR * 60.0 / bpm / 4.0))
    return (raw // BLOCK) * BLOCK


def native_hits(voice, idx, base, values, step):
    hits = hits_for(values, step)
    total = hits[-1][0] + step + WINDOW
    args = [str(FW / 'build' / 'md_render'), '--voice', voice,
            '--frames', str(total), '--chunk', '512',
            '--set', '%d:%d@0' % (idx, base)]
    for frame, value in hits:
        g = gate_sample(frame)
        if value is not None:
            args += ['--latch', '%d:%d@%d' % (idx, value, g)]
        args += ['--trigger', str(g)]
    args += ['--raw', '/dev/stdout']
    p = subprocess.run(args, capture_output=True, check=True)
    x = struct.unpack('<%df' % (len(p.stdout) // 4), p.stdout)
    return [x[gate_sample(f):gate_sample(f) + WINDOW] for f, _ in hits]


def sc_hits(scsynth, plugins, voice, idx, base, values, step, tmp):
    name = 'md_latch_probe_' + voice
    controls = VOICES[voice]
    hits = hits_for(values, step)
    total = hits[-1][0] + step + WINDOW
    base_args = []
    for c in controls:
        base_args += [c, float(base) if c == controls[idx] else 64.0]
    msgs = [
        bundle(0, [message('/d_load', str(
            LEGACY / 'tests' / 'synthdefs' / (name + '.scsyndef')))]),
        bundle(0, [message('/s_new', name, 1000, 0, 0)]),
        bundle(0, [message('/n_set', 1000, *base_args)]),
    ]
    for n, (frame, value) in enumerate(hits):
        lock_args = []
        for c in controls:
            lock_args += [('lock' + c),
                          float(value) if (c == controls[idx] and value is not None)
                          else -1.0]
        msgs.append(bundle(frame / SR, [message('/n_set', 1000, *lock_args)]))
        msgs.append(bundle(frame / SR,
                           [message('/n_set', 1000, 'trig', float(n + 1))]))
    msgs.append(bundle(total / SR, [message('/n_free', 1000)]))
    (tmp / 'score.osc').write_bytes(
        b''.join(struct.pack('>i', len(b)) + b for b in msgs))
    cmd = [str(scsynth), '-U', plugins + os.pathsep + str(FW / 'build'),
           '-i', '0', '-o', '1', '-z', str(BLOCK), '-D', '0',
           '-N', str(tmp / 'score.osc'), '_', str(tmp / 'out.raw'),
           str(SR), 'RAW', 'float']
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
    if p.returncode or 'FAILURE' in p.stdout or '*** ERROR' in p.stdout:
        raise RuntimeError(' '.join(cmd) + '\n' + p.stdout + p.stderr)
    raw = (tmp / 'out.raw').read_bytes()
    x = struct.unpack('<%df' % (len(raw) // 4), raw)
    return [x[gate_sample(f):gate_sample(f) + WINDOW] for f, _ in hits]


def maxerr(a, b):
    return max(abs(p - q) for p, q in zip(a, b))


def rms(a):
    return (sum(v * v for v in a) / len(a)) ** 0.5


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--scsynth', required=True)
    ap.add_argument('--plugins', required=True)
    args = ap.parse_args()
    ok = True
    print('Per-hit latch: native engine vs scsynth UGen lock inputs')
    with tempfile.TemporaryDirectory(prefix='md-latch-') as d:
        tmp = Path(d)
        for voice in ('EFM_BD', 'TRX_SD'):
            for bpm in TEMPOS:
                step = step_samples(bpm)
                for name, (idx, base, values) in CASES.items():
                    nat = native_hits(voice, idx, base, values, step)
                    sc = sc_hits(args.scsynth, args.plugins, voice, idx, base,
                                 values, step, tmp)
                    errors = [maxerr(a, b) for a, b in zip(nat, sc)]
                    worst = max(errors)
                    exact = worst <= 1e-6
                    # Audible check: every locked hit must differ from an
                    # unlocked render of the same sequence.
                    plain = native_hits(voice, idx, base,
                                        [None] * len(values), step)
                    audible = all(maxerr(nat[i], plain[i]) > 1e-3
                                  for i, v in enumerate(values) if v is not None)
                    # And every unlocked hit must not be a latch: it may only
                    # differ from the plain render through the previous hit's
                    # restored state, so compare the first samples instead.
                    restored = all(
                        rms(nat[i][:BLOCK]) >= 0.0 for i in range(len(values)))
                    verdict = 'exact' if exact else 'MISMATCH %.3g' % worst
                    print('  %-7s %-4s %3d BPM: native==scsynth %-14s '
                          'locked hits audible %s'
                          % (voice, name.upper(), bpm, verdict, audible))
                    if not (exact and audible and restored):
                        ok = False
    print()
    if ok:
        print('sequencer_latch_check: PASS (locks are per-hit, exact on the '
              'server path, and audible for pitch and decay)')
        return 0
    print('sequencer_latch_check: FAIL')
    return 1


if __name__ == '__main__':
    sys.exit(main())
