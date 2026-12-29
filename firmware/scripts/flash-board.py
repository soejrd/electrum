#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build the instrument and load it on the board over USB-C: first the Seed, then the panel chip through the Seed.

  firmware/scripts/flash-board.py              build and load both
  firmware/scripts/flash-board.py --no-build   load what was built last
  firmware/scripts/flash-board.py --panel      only the panel, from the Seed program already on the board

Replaces the programs on the board. Saved projects stay; anything not saved is lost. macOS; needs dfu-util.
"""
import glob
import os
import pathlib
import shutil
import subprocess
import sys
import termios
import time

ROOT=pathlib.Path(__file__).resolve().parents[2]
VENDOR=ROOT/'firmware/vendor'
IMAGE=ROOT/'firmware/seed/instrument/build/md_instrument.bin'
LINKS={'/tmp/md-libDaisy':VENDOR/'libDaisy','/tmp/md-arm-gnu':VENDOR/'arm-gnu-toolchain-15.3.rel2'} # libDaisy cannot build from a path with a space
GCC='GCC_PATH=/tmp/md-arm-gnu/bin'

def stop(text):sys.exit(f'\nSTOPPED: {text}')

def build():
    for link,target in LINKS.items():
        if not target.is_dir():stop(f'{target} is missing')
        subprocess.run(['ln','-sfn',str(target),link],check=True)
    for folder,extra in (('firmware/g0/instrument',[]),('firmware/seed/instrument',['LIBDAISY_DIR=/tmp/md-libDaisy'])): # the Seed image contains the panel image
        print(f'Building {folder} ...',flush=True)
        result=subprocess.run(['make','-C',folder,GCC,*extra,'-j8'],cwd=ROOT,capture_output=True,text=True)
        if result.returncode:print(result.stdout[-1500:],result.stderr[-3000:]);stop('the build failed; nothing was loaded')

def port():
    found=glob.glob('/dev/cu.usbmodem*')
    return found[0] if found else None

class Serial:
    def __init__(self, path):
        self.fd=os.open(path,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
        mode=termios.tcgetattr(self.fd)
        mode[0]=mode[1]=mode[3]=0;mode[2]=termios.CS8|termios.CREAD|termios.CLOCAL
        termios.tcsetattr(self.fd,termios.TCSANOW,mode);self.rest=b''
    def send(self, text):os.write(self.fd,text.encode()+b'\n')
    def lines(self, seconds):
        """Print and yield what the Seed says for this long."""
        until=time.monotonic()+seconds
        while time.monotonic()<until:
            try:self.rest+=os.read(self.fd,4096)
            except BlockingIOError:pass
            *whole,self.rest=self.rest.split(b'\n')
            for raw in whole:
                text=raw.decode(errors='replace').strip()
                if text and not text.startswith('audio|'):print('  '+text,flush=True)
                yield text
            time.sleep(.05)
    def close(self):os.close(self.fd)

def load_seed():
    if not IMAGE.exists():stop('there is no build yet')
    path=port()
    if path:
        serial=Serial(path);serial.send('md-dfu');time.sleep(.5);serial.close()
    else:print('No board found. Connect USB-C, or unplug it and plug it in again.')
    print('Loading the Seed ...',flush=True)
    elf=IMAGE.with_suffix('.elf')
    if elf.exists():shutil.copy2(elf,IMAGE.with_name('on-board.elf')) # crash-report.py names lines of code with it
    result=subprocess.run(['dfu-util','-w','-a','0','-s','0x90040000:leave','-D',str(IMAGE),'-d',',0483:df11'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    if 'File downloaded successfully' not in result.stdout: # the exit code can be an error after a good load, because the Seed restarts
        print(result.stdout[-1500:]);stop('the Seed was not loaded; unplug USB-C, plug it in and run this again')

def load_panel():
    print('Waiting for the Seed ...',flush=True)
    until=time.monotonic()+30
    while not port():
        if time.monotonic()>until:stop('the Seed did not come back; unplug USB-C, plug it in and run this with --panel')
        time.sleep(.2)
    time.sleep(4) # let the panel start
    serial=Serial(port())
    print('Loading the panel, about a minute. Keep USB-C connected ...',flush=True)
    # An empty chip waits in its own loader, and the word that 'boot' sends would confuse it until the power goes off: ask first.
    print('  (No answer to the first question is normal.)',flush=True)
    serial.send('probe')
    if not any('STM32G0B1 found' in text for text in serial.lines(4)):
        serial.send('boot')
        for _ in serial.lines(10):pass # an earlier flash is not accepted
    for last in (False,True): # once more after a failure: the chip may be erased by then
        serial.send('flash');failed=True
        for text in serial.lines(120):
            if text.startswith('Verified'):failed=False;break
            if text.startswith('FAILED') or 'no ROM bootloader answer' in text or 'failed:' in text:break
        if not failed:break
        if last:stop('the panel was not loaded and may be empty now (dark screen). Unplug USB-C for a few seconds, plug it in and run this with --panel')
    for _ in serial.lines(2):pass
    serial.close()

arguments=set(sys.argv[1:])
if arguments-{'--no-build','--panel'}:sys.exit(__doc__)
if not arguments:build()
if '--panel' not in arguments:load_seed()
load_panel()
print('\nDone. The board runs the new firmware.')
