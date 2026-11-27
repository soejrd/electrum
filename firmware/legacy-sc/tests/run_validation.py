#!/usr/bin/env python3
"""NRT scsynth/native comparison; no third-party Python dependencies."""
import argparse, json, math, os, struct, subprocess, tempfile
from pathlib import Path

LEGACY = Path(__file__).resolve().parents[1]
FW = LEGACY.parent
def string(s):
    b = s.encode() + b'\0'
    return b + b'\0' * (-len(b) % 4)
def message(address, *args):
    tags, data = ',', b''
    for x in args:
        if isinstance(x, str): tags += 's'; data += string(x)
        elif isinstance(x, int): tags += 'i'; data += struct.pack('>i', x)
        else: tags += 'f'; data += struct.pack('>f', x)
    return string(address) + string(tags) + data
def bundle(seconds, messages):
    t = round(seconds * 2**32)
    return b'#bundle\0' + struct.pack('>Q', t) + b''.join(struct.pack('>i', len(m)) + m for m in messages)
def run(cmd):
    p = subprocess.run(list(map(str, cmd)), capture_output=True, text=True, timeout=45)
    if p.returncode or 'ERROR' in p.stdout or 'ERROR' in p.stderr or 'FAILURE' in p.stdout:
        raise RuntimeError(' '.join(map(str, cmd))+'\n'+p.stdout+p.stderr)
    return p

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--scsynth', required=True)
    ap.add_argument('--plugins', required=True, help='SC stock plugin directory')
    args = ap.parse_args()
    voices = json.loads((LEGACY/'voices.json').read_text())['buildable']
    with tempfile.TemporaryDirectory(prefix='md-validation-') as directory:
        d = Path(directory)
        for v in voices:
            suffix = v['sc_suffix']; controls = [c.lower() for c in v['controls']]
            for block in (1, 64, 128):
                for case in ('silence', 'updates', 'audio'):
                    frames = 8192; start = 1024
                    events = [(0, f'set {i} 64 0') for i in range(len(controls))]
                    defname = ('md_audio_' if case == 'audio' else 'md_') + suffix
                    commands = {0: [message('/s_new', defname, 1000, 0, 0)]}
                    def add(frame, *msgs): commands.setdefault(frame, []).extend(msgs)
                    if case == 'audio':
                        events += [(f, f'trigger {f}') for f in range(0, frames, 512)]
                    if case == 'updates':
                        for frame in (0, 2048, 4096):
                            events.append((frame, f'trigger {frame}'))
                            add(frame, message('/n_set', 1000, 'trig', 1.0))
                            add(frame+block, message('/n_set', 1000, 'trig', 0.0))
                        for frame, value in ((512, 100), (1024, 64), (4096, 20)):
                            events.append((frame, f'set 1 {value} {frame}'))
                            # Controls before trigger when both share a timestamp.
                            commands.setdefault(frame, []).insert(0, message('/n_set', 1000, controls[1], float(value)))
                    scenario = d/'scenario.txt'
                    # Deterministic ordering: controls before triggers.
                    scenario.write_text('\n'.join(line for _, line in sorted(events, key=lambda x:(x[0], x[1].startswith('trigger'))))+'\n')
                    run([FW/'build/md_render', '--voice', suffix, '--script', scenario, '--frames', frames, '--chunk', 37, '--raw', d/'native.raw'])
                    score = [bundle(0, [message('/d_load', str(LEGACY/'tests/synthdefs'/(defname+'.scsyndef')))])]
                    score += [bundle((start+frame)/44100, msgs) for frame, msgs in sorted(commands.items())]
                    score.append(bundle((start+frames)/44100, [message('/n_free',1000)]))
                    (d/'score.osc').write_bytes(b''.join(struct.pack('>i',len(b))+b for b in score))
                    run([args.scsynth,'-U',args.plugins+os.pathsep+str(FW/'build'),'-i',0,'-o',1,'-z',block,'-D',0,'-N',d/'score.osc','_',d/'wrapped.raw',44100,'RAW','float'])
                    native=(d/'native.raw').read_bytes(); wrapped=(d/'wrapped.raw').read_bytes()[start*4:(start+frames)*4]
                    if len(wrapped)!=len(native): raise AssertionError('Wrong output length')
                    a=struct.unpack('<%df'%frames,native); b=struct.unpack('<%df'%frames,wrapped)
                    if not all(math.isfinite(x) for x in a+b): raise AssertionError('Nonfinite output')
                    error=max(abs(x-y) for x,y in zip(a,b))
                    if error>1e-6: raise AssertionError(f'{suffix} block={block} {case}: max error {error}')
                    print(f'PASS {suffix} block={block} {case}: max error {error:g}',flush=True)
if __name__=='__main__': main()
