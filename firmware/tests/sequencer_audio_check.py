#!/usr/bin/env python3
"""Separate logical lock correctness from audible parameter settling.

Logical correctness (base+locks merge, restoration, removal, bypass, isolation,
wraparound, stop/restart) is proved without audio by
firmware/tests/sequencer_test.scd. This script measures what a *hit* actually
receives from the reference voices.

Two measurements, both at 120 BPM (one sixteenth = 5512 samples):

1. Native settling (md_render, deterministic)
   The reference voices smooth/latch control targets: raw <- (3*raw+target)/4
   once per 12 DSP blocks (384 samples). Decay energy is monotone in DEC for
   both machines, so the fraction of the settled change that a hit receives is
   an unambiguous measure of settling. The result is that lead = 0 receives the
   pre-change value and one step (5512 samples) receives the lock.

2. Live dispatch (scsynth, plugin + server-side gate)
   Confirms the same numbers on the real server path, i.e. that the sequencer's
   one-step lead works in the actual plugin, not only in the native harness.

The waveform is trigger-phase sensitive (the sample within the 32-sample block
shifts the phase) and EFM-BD's oscillator is chaotic across target histories, so
raw-sample comparison against a "settled" reference is unreliable for PTCH. Both
measurements therefore use the monotone decay-energy feature.

Usage:
    python3 firmware/tests/sequencer_audio_check.py \
        --scsynth /path/to/scsynth --plugins /path/to/stock/plugins
"""
import argparse, math, os, struct, subprocess, sys, tempfile
from pathlib import Path

FW = Path(__file__).resolve().parents[1]
SR = 44100
BPM = 120.0
STEP = int(round(SR * 60.0 / BPM / 4.0))     # 5512
FIRE = 4 * STEP + 1024                        # fixed, phase-stable trigger frame
W = 4096                                      # analysis window
TICK = 384                                    # one voice control-clock tick
LEADS = [0, TICK, 2 * TICK, 4 * TICK, 8 * TICK, STEP, 2 * STEP]

VOICES = {
    'EFM_BD': ['ptch', 'dec', 'ramp', 'rdec', 'mod', 'mfrq', 'mdec', 'mfb'],
    'TRX_SD': ['ptch', 'dec', 'bump', 'benv', 'snap', 'tone', 'tune', 'clip'],
}


def native(voice, sets, triggers, frames):
    cmd = [str(FW / 'build' / 'md_render'), '--voice', voice,
           '--frames', str(frames), '--chunk', '512']
    for idx, val, frame in sets:
        cmd += ['--set', '%d:%d@%d' % (idx, val, frame)]
    if triggers:
        cmd += ['--trigger', ','.join(map(str, triggers))]
    cmd += ['--raw', '/dev/stdout']
    p = subprocess.run(cmd, capture_output=True, check=True)
    return struct.unpack('<%df' % (len(p.stdout) // 4), p.stdout)


def settled_native(voice, idx, val):
    """Hit after the control has been at `val` since frame 0 (fully settled)."""
    return native(voice, [(idx, val, 0)], [FIRE], FIRE + W)[FIRE:FIRE + W]


def hit_native(voice, idx, val, lead):
    """Hit where the control target is set `lead` samples before the trigger."""
    sets = [(idx, val, FIRE - lead)]
    return native(voice, sets, [FIRE], FIRE + W)[FIRE:FIRE + W]



def rms(a):
    return (sum(v * v for v in a) / len(a)) ** 0.5


def native_measure():
    """DEC energy settling in the native renderer (deterministic).

    Decay energy is monotone in DEC for both machines, so the fraction
    (E_hit - E_base) / (E_lock - E_base) is an unambiguous measure of how far
    the hit moved toward the locked value. PTCH is not used here: EFM-BD's
    oscillator is chaotic enough that a raw-sample comparison is meaningless
    across target histories, and TRX-SD's PTCH barely moves energy."""
    print('Native settling (md_render, fixed trigger frame %d)' % FIRE)
    print('  decay-energy fraction: 0 = pre-change value, 1 = settled lock\n')
    ok = True
    for voice, base, lock in (('EFM_BD', 92, 30), ('TRX_SD', 64, 30)):
        e_base = rms(settled_native(voice, 1, base))
        e_lock = rms(settled_native(voice, 1, lock))
        print('  %s DEC %d->%d (rms base %.4f, lock %.4f)'
              % (voice, base, lock, e_base, e_lock))
        at_zero = at_step = None
        for lead in LEADS:
            e = rms(hit_native(voice, 1, lock, lead))
            frac = (e - e_base) / (e_lock - e_base)
            print('    lead %5d (%4.1f ticks): settle %+.2f'
                  % (lead, lead / TICK, frac))
            if lead == 0:
                at_zero = frac
            if lead == STEP:
                at_step = frac
        # lead 0 must be far from settled; one step must be essentially settled
        if at_zero is None or at_zero > 0.75:
            ok = False
            print('    !! lead 0 unexpectedly settled')
        if at_step is None or at_step < 0.9:
            ok = False
            print('    !! one-step lead did not settle the lock')
        print()
    return ok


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


def gate_def(track):
    return 'md_gate_probe_' + track


def run_scsynth(scsynth, plugins, defname, msgs, frames, tmp):
    bundles = [bundle(0, [message('/d_load', str(
        FW / 'tests' / 'synthdefs' / (defname + '.scsyndef')))])] \
        + [bundle(t / SR, m) for t, m in msgs]
    (tmp / 'score.osc').write_bytes(
        b''.join(struct.pack('>i', len(b)) + b for b in bundles))
    cmd = [str(scsynth), '-U',
           plugins + os.pathsep + str(FW / 'build'), '-i', '0', '-o', '1',
           '-z', '64', '-D', '0', '-N', str(tmp / 'score.osc'), '_',
           str(tmp / 'out.raw'), str(SR), 'RAW', 'float']
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
    if p.returncode or 'FAILURE' in p.stdout or '*** ERROR' in p.stdout:
        raise RuntimeError(' '.join(cmd) + '\n' + p.stdout + p.stderr)
    return struct.unpack('<%df' % (len((tmp / 'out.raw').read_bytes()) // 4),
                         (tmp / 'out.raw').read_bytes())


def sc_hit(scsynth, plugins, track, control, value, lead, tmp, base=None):
    """A hit where `control` holds `base` until `lead` samples before the trigger,
    then changes to `value`. base=None means "already at value" (settled)."""
    controls = VOICES[track]
    if base is None:
        base = value
    flat_base = []
    flat_lock = []
    for c in controls:
        flat_base += [c, float(base) if c == control else 64.0]
        flat_lock += [c, float(value) if c == control else 64.0]
    msgs = [
        (0, [message('/s_new', gate_def(track), 1000, 0, 0)]),
        (1, [message('/n_set', 1000, *flat_base)]),
        (FIRE - lead, [message('/n_set', 1000, *flat_lock)]),
        (FIRE, [message('/n_set', 1000, 'trig', 1.0)]),
        # a node left running at end-of-score makes scsynth segfault on exit
        (FIRE + W + 64, [message('/n_free', 1000)]),
    ]
    out = run_scsynth(scsynth, plugins, gate_def(track), msgs, FIRE + W, tmp)
    return out[FIRE:FIRE + W]


def sc_measure(scsynth, plugins):
    print('Live dispatch (scsynth, plugin + server-side gate)')
    print('  decay energy is monotone in DEC, so it measures settling directly\n')
    ok = True
    with tempfile.TemporaryDirectory(prefix='md-seq-audio-') as d:
        tmp = Path(d)
        for track, base, lock in (('EFM_BD', 92, 30), ('TRX_SD', 64, 30)):
            e_base = rms(sc_hit(scsynth, plugins, track, 'dec', base, 0, tmp,
                                base=base))
            e_lock = rms(sc_hit(scsynth, plugins, track, 'dec', lock, 0, tmp,
                                base=lock))
            for lead in (0, STEP):
                e = rms(sc_hit(scsynth, plugins, track, 'dec', lock, lead, tmp,
                               base=base))
                frac = (e - e_base) / (e_lock - e_base)
                settled = frac >= 0.9
                print('  %s DEC %d->%d lead %5d: energy settle %+.2f -> %s'
                      % (track, base, lock, lead, frac,
                         'locked' if settled else 'not settled'))
                if lead == 0 and settled:
                    ok = False
                    print('    !! lead 0 unexpectedly settled')
                if lead == STEP and not settled:
                    ok = False
    print()
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--scsynth', required=True)
    ap.add_argument('--plugins', required=True)
    args = ap.parse_args()
    native_ok = native_measure()
    sc_ok = sc_measure(args.scsynth, args.plugins)
    if native_ok and sc_ok:
        print('sequencer_audio_check: PASS')
        print('  lead 0 delivers the pre-change value; the sequencer default '
              '(one step) delivers every lock.')
        return 0
    print('sequencer_audio_check: FAIL')
    return 1


if __name__ == '__main__':
    sys.exit(main())
