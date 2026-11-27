#!/usr/bin/env python3
"""Run the same stress graph on Linux, with an already-running JACK server.

Example: MD_SC_PLUGINS=$HOME/.local/lib/SuperCollider/plugins \
  python3 firmware/legacy-sc/scripts/md_stress_linux.py --seconds 60 --tracks 16
SC_BIN may name the directory containing installed sclang/scsynth.
Ctrl-C stops only this launch's private server and language process.
"""
import argparse
import os
from pathlib import Path
import shutil
import signal
import socket
import subprocess


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--seconds', type=int, default=60)
    ap.add_argument('--tracks', type=int, choices=range(1,21), default=16)
    ap.add_argument('--block', type=int, choices=(64,128,256), default=64)
    ap.add_argument('--port', type=int, default=57130)
    args = ap.parse_args()
    if args.seconds < 1:
        ap.error('--seconds must be positive')
    legacy = Path(__file__).resolve().parents[1]
    fw = legacy.parent
    env = os.environ.copy()
    if env.get('SC_BIN'):
        env['PATH'] = env['SC_BIN'] + os.pathsep + env.get('PATH', '')
    language = shutil.which('sclang', path=env.get('PATH'))
    server = shutil.which('scsynth', path=env.get('PATH'))
    if not language or not server:
        ap.error('sclang/scsynth required on PATH or in SC_BIN')
    plugins = env.get('MD_SC_PLUGINS')
    if not plugins or not Path(plugins).is_dir():
        ap.error('set MD_SC_PLUGINS to the installed stock plugin directory')
    if not (fw / 'build/libMDVoices.so').exists():
        ap.error('build the Linux plugin first')
    # Do not take over another process on the selected private port.
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind(('127.0.0.1', args.port))
    env.update(MD_TRACKS=str(args.tracks), MD_BLOCK=str(args.block),
               MD_RUN_SECONDS=str(args.seconds), MD_PORT=str(args.port), MD_RECORD='0')
    command = [language, '--include-path', str(legacy/'sc')]
    if env.get('SC_CLASS_LIBRARY'):
        command += ['--include-path', env['SC_CLASS_LIBRARY']]
    command += ['-D', str(legacy/'examples/04_stress.scd')]
    proc = subprocess.Popen(command, env=env)
    def interrupted(*_):
        raise KeyboardInterrupt
    signal.signal(signal.SIGTERM, interrupted)
    try:
        return proc.wait(timeout=args.seconds + 60)
    except (KeyboardInterrupt, subprocess.TimeoutExpired):
        return 1
    finally:
        # OSC /quit goes only to the port reserved for this run.
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.sendto(b'/quit\0\0\0,\0\0\0', ('127.0.0.1', args.port))
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill(); proc.wait()


if __name__ == '__main__':
    raise SystemExit(main())
