#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Ask the board over USB-C where and why it stopped or restarted, and name the lines of code.

  firmware/scripts/crash-report.py

Changes nothing on the board. The board keeps the last 32 (firmware/seed/instrument/crash_guard.h). macOS.
"""
import pathlib
import re
import struct
import subprocess
import sys

sys.dont_write_bytecode=True
ROOT=pathlib.Path(__file__).resolve().parents[2]
BIN=ROOT/'firmware/vendor/arm-gnu-toolchain-15.3.rel2/bin'
BUILD=ROOT/'firmware/seed/instrument/build'
DOING={0:'starting',1:'reading the panel',2:'a button',3:'a knob',4:'patterns and saving',5:'lights and screen',6:'a command from the computer'}
KEYS={**{n:f'step {n}' for n in range(1,17)},17:'SHIFT',18:'TRACK',19:'PATTERN',20:'FILL',21:'PERFORM',22:'TRIGGER',23:'SYNTH',24:'FILTER',25:'FX',26:'MOD',27:'SETTING',
      32:'LEFT',33:'DOWN',34:'RIGHT',35:'YES',36:'UP',37:'NO',42:'PLAY',43:'STOP',44:'RECORD',**{45+n:f'push {c}' for n,c in enumerate('ABCDEFGH')},53:'push DATA'}
KNOBS=[*'ABCDEFGH','DATA']

def fingerprint(elf):
    """As crash_guard.h: the first 512 KB of the program."""
    out=BUILD/'fingerprint.tmp'
    try:
        subprocess.run([BIN/'arm-none-eabi-objcopy','-O','binary','-R','.sdram_bss',elf,out],check=True,capture_output=True)
        with open(out,'rb') as f:data=f.read(0x80000)
    finally:out.unlink(missing_ok=True)
    h=2166136261
    for (w,) in struct.iter_unpack('<I',data):h=(h^w)*16777619&0xFFFFFFFF
    return h

def key(code):
    if code>=0xC0:return f'turn {KNOBS[code-0xC0]}' if code-0xC0<9 else '?'
    return KEYS.get(code&127,'?')+(' up' if code&128 else '')

def main():
    sys.argv=['flash-board.py'];space={'__name__':'board','__file__':str(ROOT/'firmware/scripts/flash-board.py')}
    source=(ROOT/'firmware/scripts/flash-board.py').read_text().split('\narguments=')[0]
    exec(compile(source,'flash-board.py','exec'),space) # its port and Serial
    path=space['port']()
    if not path:sys.exit('No board found. Connect USB-C.')
    serial=space['Serial'](path);serial.send('');serial.send('crashes');lines=[]
    print('What the board says:')
    for text in serial.lines(15):
        if text.startswith('crash|'):lines.append(text)
        if text.startswith('crash| end') or text.startswith('Commands'):break
    serial.close()
    if not lines or 'end' not in lines[-1]:sys.exit('No answer. Does the board run a program from before the crash report?')
    if len(lines)==1:print('\nNothing stopped so far.');return
    elves={}
    for name in ('on-board.elf','md_instrument.elf'):
        if (BUILD/name).exists():elves.setdefault(fingerprint(BUILD/name),BUILD/name)
    elf=None
    print('\nIn words:')
    for text in lines[:-1]:
        if m:=re.match(r'crash\| entry (\d+): (.*?)  firmware (\w+)  after (\d+) s',text):
            elf=elves.get(int(m[3],16));kind=m[2]
            print(f'\n{m[1]}. {m[2]}, {m[4]} s after the start'+('' if elf else ' (another build: no lines of code)'))
        elif (m:=re.match(r'crash\|  pc (\w+) lr (\w+)',text)) and kind.startswith('panel'):
            why=int(m[2],16);names={25:'option bytes',26:'reset pin',27:'power',28:'by itself, as after a fault',29:'watchdog',30:'window watchdog',31:'low power'}
            print(f'   the panel had stopped at {m[1]}; it started because of: '+', '.join(v for k,v in names.items() if why>>k&1))
        elif m and elf:
            for what,a in (('at',m[1]),('called from',m[2])):
                if int(a,16):
                    where=subprocess.run([BIN/'arm-none-eabi-addr2line','-Cfpie',elf,hex(int(a,16)&~1)],capture_output=True,text=True).stdout.strip()
                    print(f'   {what} {where}')
        elif m:=re.match(r'crash\|  reset (\w+)  (.*)',text):
            names={21:'supply dipped',22:'reset pin',23:'power on',24:'by the program',26:'watchdog'}
            print('   started because of: '+(', '.join(v for k,v in names.items() if int(m[1],16)>>k&1) or 'not known')+'; '+m[2])
        elif m:=re.match(r'crash\|  doing (\d+)',text):print('   busy with: '+DOING.get(int(m[1]),m[1]))
        elif m:=re.match(r'crash\|  keys (\w+)',text):print('   last keys: '+(', '.join(key(c) for c in bytes.fromhex(m[1]) if c) or 'none'))

main()
