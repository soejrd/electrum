#!/usr/bin/env python3
"""Terminal-only machine picker regression: TABS / CAROUSEL navigation, SOUND / ENGINE sort, assignment and track isolation."""
import ctypes as C
import pathlib
import sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application,MACHINES
app=Application(audio=False)
seq=0
ID={m['name']:m['id'] for m in MACHINES}
def event(ident,down):
    global seq
    seq+=1
    app.call('picker','input',dict(type='button',id=ident,down=down,seq=seq))
def tap(ident):event(ident,True);event(ident,False)
def chord(*ids):
    for ident in ids:event(ident,True)
    for ident in reversed(ids):event(ident,False)
def snap():return app.call('picker')['snapshot']
def display():return snap()['display']
def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
def cursor():return [m['name'] for m in MACHINES if m['id']==display()['pickerCursor']][0]
def open_picker():chord('shift','source')
try:
    assert snap()['tracks'][0]['sourceBase']==[0,64,32,127,35,14,64,24]
    open_picker();d=display()
    assert d['viewId']==2 and d['pickerFolder']==0 and cursor()=='EFM_BD' # TABS, sorted by SOUND, on the track's machine
    # TABS: up/down stay inside the KICK tab (TRX BD, TRX B2, EFM BD, PI BD, 808 BD, BOHM KICK)
    tap('up');assert cursor()=='TRX_B2';tap('up');tap('up');assert cursor()=='TRX_BD' # clamps at the first kick
    for _ in range(9):tap('down')
    assert cursor()=='BOHM_KICK'
    tap('right');assert cursor()=='TRX_SD' # SNARE tab, first entry
    tap('left');assert cursor()=='EFM_BD' # back to KICK: lands on the track's machine
    tap('left');assert [m['name'] for m in MACHINES if m['id']==display()['pickerCursor']][0] in ('FM+STAT','GND_SIN','GND_NOIS','GND_PERC','SID_6581','FM+PAR','FM+DYN','SWAV_SAW','SWAV_PUL','SWAV_ENS','DIGI_WAV','VOX_6') # wraps to SYNTH
    assert display()['pickerColumn']<255 # move age for the slide
    # YES assigns and stays (flash + ASSIGNED toast); the header follows.
    tap('right');tap('right');assert cursor()=='TRX_SD'
    tap('yes');flush();assert snap()['tracks'][0]['machine']=='TRX_SD'
    d=display();assert d['viewId']==2 and d['toast']==10 and d['pickerFlash']<255 and d['machineId']==ID['TRX_SD']
    # SHIFT+YES sorts by ENGINE: tabs TRX/EFM/PI/808/M2K, the cursor keeps its machine.
    chord('shift','yes');d=display();assert d['pickerFolder']==2 and d['toast']==12 and cursor()=='TRX_SD'
    tap('right');assert cursor()=='EFM_BD';tap('right');assert cursor()=='PI_BD';tap('right');assert cursor()=='808_BD';tap('right');assert cursor()=='BOHM_KICK' # M2K tab starts with BOHM
    tap('down');assert cursor()=='FM+STAT'
    tap('yes');flush();assert snap()['tracks'][0]['machine']=='FM+STAT'
    chord('shift','yes');assert display()['pickerFolder']==0 and display()['toast']==11
    tap('no');assert snap()['page']=='source'
    # CAROUSEL: the encoder and up/down run through the whole strip, left/right jump a tab (clamped).
    tap('setting');tap('down');tap('down');tap('yes') # SYSTEM
    for _ in range(4):tap('down')
    tap('yes') # PICKER toggles to CAROUSEL
    assert display()['setPicker']==1;tap('setting')
    open_picker();assert display()['pickerFolder']==1 and cursor()=='FM+STAT'
    for _ in range(len(MACHINES)+3):tap('up')
    assert cursor()=='TRX_BD' # clamped at the start of the strip
    names=[]
    for _ in range(len(MACHINES)+3):names.append(cursor());tap('down')
    assert len(set(names))==len(MACHINES) and names[-1]==names[-2] # one strip through every machine, clamped at the end
    tap('left');tap('left');tap('left');tap('left');tap('left');tap('left');tap('left');assert cursor()=='TRX_BD' # KICK tab, first entry
    tap('yes');flush();assert snap()['tracks'][0]['machine']=='TRX_BD'
    tap('no')
    tap('step-2');open_picker() # selected-track state, not the last picker choice
    assert cursor()=='EFM_SD'
    tap('no');assert snap()['page']=='source'
    # Every catalog entry can be assigned independently and rendered.
    import json,math
    catalog=json.loads((pathlib.Path(__file__).resolve().parents[2]/'firmware/machines.json').read_text())
    for index,machine in enumerate(catalog):
        app.command(9,track=0,value=index);app.command(1);app.command(0)
        audio=(C.c_float*(22050*2))();app.lib.md_live_render_test(app.handle,audio,22050)
        assert snap()['tracks'][0]['machine']==machine['name']
        assert snap()['tracks'][0]['sourceBase']==machine['defaults'],machine['name']
        assert all(math.isfinite(v) for v in audio),machine['name']
        tap('step-1');open_picker();assert cursor()==machine['name']
        tap('yes');flush();assert snap()['tracks'][0]['machine']==machine['name'];tap('no')
    # Reassigning the same voice restores defaults while retaining the sequence and FX.
    import copy
    app.command(9,track=0,value=0);flush()
    app.command(2,track=0,control=0,value=1);flush()
    before=json.loads(app.pattern_transfer())
    assert before['kit']['tracks'][0]['source'][0]==1
    app.command(9,track=0,value=0);flush()
    after=json.loads(app.pattern_transfer())
    expected=copy.deepcopy(before)
    expected['kit']['tracks'][0]['source']=[0,64,32,127,35,14,64,24]
    for step in expected['sequence']['tracks'][0]['steps']:step['source_locks']=[None]*8
    assert after==expected
    print(f'PASS all {len(catalog)} catalog assignments and finite mixed audio')
    print('PASS picker tabs, carousel, sort, assignment, toasts and track isolation')
finally:app.close()
