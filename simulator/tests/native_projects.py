#!/usr/bin/env python3
"""Projects, banks and presets through the panel, with files in a temporary folder. No browser or audio device."""
import ctypes as C
import json
import pathlib
import shutil
import sys
import tempfile
from unittest.mock import patch
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application

app=None;seq=0
def flush(frames=0):app.lib.md_live_render_test(app.handle,(C.c_float*(2*max(1,frames)))(),frames)
def event(ident,down):
    global seq
    seq+=1;app.call('projects','input',dict(type='button',id=ident,down=down,seq=seq));flush()
def turn(delta):
    global seq
    seq+=1;app.call('projects','input',dict(type='encoder',id='encoder-level',delta=delta,seq=seq));flush()
def tap(*ids):
    for ident in ids:event(ident,True);event(ident,False)
def chord(*ids):
    for ident in ids:event(ident,True)
    for ident in reversed(ids):event(ident,False)
def snap():return app.call('projects')['snapshot']
def display():return snap()['display']
def capture():return json.loads(app.pattern_transfer())
def pattern(bank,step):
    event('pattern',True)
    while display()['winLevel']>bank:tap('left')
    while display()['winLevel']<bank:tap('right')
    tap(f'step-{step}');event('pattern',False)
def tempo(delta=1):app.command(6,value=int(delta>0));flush()
def project_menu(row):
    while snap()['page']=='settings':tap('setting')
    tap('setting','yes')
    for _ in range(row):tap('down')

with tempfile.TemporaryDirectory() as directory:
    app=Application(audio=False,data_dir=directory)
    try:
        # A new project: beats in bank A, the rest empty, no unsaved changes.
        s=snap();assert s['pattern']==0 and s['patternName']=='FOUR FLOOR' and s['tempo']==128
        event('pattern',True);d=display();assert d['windowId']==6 and d['winLevel']==0 and d['winCursor']==0 and d['winTrack']==255 and d['winSteps']==0xffff
        tap('right');assert display()['winSteps']==0
        tap('left','step-3');event('pattern',False);s=snap();assert s['display']['windowId']==0 and s['pattern']==2 and s['patternName']=='HOUSE'
        steps=capture()['sequence']['tracks'][7]['steps'];assert steps[1]['trig'] and steps[1]['trigger_locks'][6]==82 and steps[2]['trigger_locks'][6] is None # swing as MICR locks
        # Edits stay with their pattern. SHIFT+PATTERN: bank on steps 9-16, then the pattern.
        tempo();chord('shift','pattern');assert display()['winScope']==1
        tap('step-16');d=display();assert d['winScope']==0 and d['winLevel']==7
        tap('step-16');s=snap();assert s['pattern']==127 and s['patternName']=='EMPTY' and s['display']['windowId']==0
        pattern(0,3);assert snap()['tempo']==125
        # Playing: the change waits for the first step; choosing the current pattern withdraws it.
        tap('play');flush(1000);pattern(0,1);s=snap();assert s['pattern']==2 and s['queued']==0;event('pattern',True);assert display()['winTrack']==0;event('pattern',False)
        pattern(0,3);assert snap()['queued']==-1
        pattern(0,2);tempo();flush(100000);s=snap();assert s['pattern']==1 and s['tempo']==130;tap('stop')
        pattern(0,3);assert snap()['tempo']==126 # the edit made while the change was waiting
        # Each pattern has its own temporary restore point.
        chord('shift','yes');tempo();pattern(0,1);tempo();chord('shift','no');assert snap()['tempo']==128 # from the saved project
        pattern(0,3);assert snap()['tempo']==127;chord('shift','no');assert snap()['tempo']==126
        # Global mutes go with the project, not the pattern.
        chord('shift','step-4');pattern(0,1);assert snap()['tracks'][3]['globalMuted'];app.save_working()
    finally:app.close()
    app=Application(audio=False,data_dir=directory)
    try: # everything unsaved is still there
        s=snap();assert s['pattern']==0 and s['tracks'][3]['globalMuted'] and display()['projects']&2
        pattern(0,3);assert snap()['tempo']==126
        chord('shift','setting');assert display()['toast']==6 and not display()['projects']&2
        assert app.projects._read(0)['patterns'][2]['sequence']['bpm']==126
        assert not app.files.kinds('work-0-')
        # A failed save changes nothing.
        tempo();generation=app.projects.saved[2]
        with patch('storage.os.replace',side_effect=OSError('injected')):chord('shift','setting')
        assert display()['toast']==9 and app.projects.saved[2]==generation and snap()['tempo']==127
        # Loading asks first when there are unsaved changes. Empty slot: refused.
        project_menu(2);assert display()['setScreen']==4 and display()['setCursor']==2
        tap('yes');d=display();assert d['setScreen']==5 and d['browseMode']==1 and d['rowText'][0].strip()=='PROJECT 1' and d['rowFlags'][0]==5
        tap('down','yes');assert display()['toast']==21
        tap('up','yes');d=display();assert d['setConfirm'] and d['name'].strip()=='PROJECT 1';tap('yes');assert snap()['tempo']==127
        tap('yes','right','yes');assert display()['toast']==19 and app.projects.name=='PROJECT 1';s=snap();assert s['pattern']==0 and s['tracks'][3]['globalMuted'] # saved with the project
        pattern(0,3) # closed menu not needed: PATTERN works from here too
        assert snap()['tempo']==126
        # SAVE AS to an empty slot asks for a name; the copy becomes the loaded project.
        project_menu(1);tap('yes','down','yes');d=display();assert d['setScreen']==3 and d['nameTitle']==1 and d['name']=='PROJECT 1   '
        tap('up','yes');assert display()['toast']==6 and app.projects.slot==1 and app.projects.name=='QROJECT 1'
        # PROTECT refuses every way of saving.
        project_menu(5);tap('yes');assert display()['toast']==24 and display()['projects']&4
        tempo();chord('shift','setting');assert display()['toast']==20;app.storage_action(3);assert display()['toast']==20
        project_menu(5);tap('yes');assert display()['toast']==25
        chord('shift','setting');assert display()['toast']==6
        # NEW, RENAME and DELETE.
        project_menu(3);tap('yes');assert display()['setCursor']==2;tap('yes');assert display()['nameTitle']==2;tap('yes')
        assert app.projects.slot==2 and app.projects.name=='UNTITLED' and snap()['patternName']=='FOUR FLOOR' and not snap()['tracks'][3]['globalMuted']
        project_menu(4);tap('yes','down','yes');assert display()['toast']==13 and app.projects.name=='TNTITLED'
        project_menu(6);tap('yes');tap('yes');assert display()['toast']==26
        tap('up','yes');assert display()['setConfirm'];tap('right','yes');assert display()['toast']==23
        assert sorted(app.projects.index)==['0','2'] and not app.files.exists('project-002')
        # Presets: DATA opens the library, SHIFT+YES or SHIFT+DATA saves, YES or DATA loads onto the selected track.
        while snap()['page']=='settings':tap('setting')
        tap('filter');tap('encoder-level-push');s=snap();assert s['page']=='presets' and s['display']['listCount']==0
        tap('no');assert snap()['page']=='filter'
        app.command(2,track=0,control=0,value=1);flush();kick=capture()['kit']['tracks'][0]
        chord('shift','encoder-level-push');d=display();assert d['nameTitle']==4 and d['name']=='TRX BD      ';tap('yes');assert snap()['page']=='filter' and display()['toast']==6
        tap('encoder-level-push','step-2');before=capture()
        chord('shift','yes');tap('yes');assert snap()['page']=='presets' and display()['listCount']==2 and [r.strip() for r in display()['rowText'][:2]]==['TRX BD','TRX SD']
        tap('encoder-level-push');after=capture();assert display()['toast']==19
        assert after['kit']['tracks'][1]=={**kick,'level':before['kit']['tracks'][1]['level']} and after['sequence']==before['sequence']
        turn(1);tap('step-1','yes');assert capture()['kit']['tracks'][0]['machine']==before['kit']['tracks'][1]['machine']
        chord('shift','no');assert display()['setConfirm'];tap('right','yes');assert display()['toast']==23 and display()['listCount']==1
    finally:app.close()
    app=Application(audio=False,data_dir=directory)
    try:assert len(app.projects.presets)==1 and app.projects.slot==2
    finally:app.close()
# A pattern saved before there were projects is kept: it becomes B01 and its files are not touched.
with tempfile.TemporaryDirectory() as directory:
    old=Application(audio=False);old.lib.md_live_render_test(old.handle,(C.c_float*2)(),0)
    saved=old.pattern_transfer();old.command(6,value=1);working=old.pattern_transfer();old.close()
    app=Application(audio=False,data_dir=directory);files=app.files;files.save('saved',saved,app.valid_pattern);files.save('working',working,app.valid_pattern);app.files=None
    app.projects=None;files.close();app.close()
    for path in pathlib.Path(directory).glob('*'):
        if path.name.split('.')[0] not in ('saved','working'):path.unlink()
    before={p.name:p.read_bytes() for p in pathlib.Path(directory).glob('*')}
    app=Application(audio=False,data_dir=directory)
    try:
        assert snap()['pattern']==16 and app.pattern_transfer()==working and app.projects.saved[16]==saved
        app.storage_action(2);assert app.pattern_transfer()==saved
        for name,data in before.items():assert (pathlib.Path(directory)/name).read_bytes()==data
    finally:app.close()
# The same while another thread renders, as with an audio device: playing, fast changes, edits, saves and loads.
import math,threading,time
with tempfile.TemporaryDirectory() as directory:
    app=Application(audio=False,data_dir=directory);app.audio=True;stopped=threading.Event();errors=[]
    def render():
        try:
            out=(C.c_float*512)()
            while not stopped.is_set():
                app.lib.md_live_render_test(app.handle,out,256)
                assert all(math.isfinite(v) and abs(v)<=4 for v in out)
                time.sleep(.0005)
        except BaseException as exc:errors.append(exc)
    def settle(test):
        until=time.monotonic()+5
        while not test():
            assert time.monotonic()<until;time.sleep(.005)
    thread=threading.Thread(target=render);thread.start();flush=lambda frames=0:time.sleep(.003)
    try:
        app.command(0);tempos={}
        for n in range(12): # leave a different tempo in each of three patterns, stopped and playing
            slot=n%3
            pattern(0,slot+1);settle(lambda:snap()['pattern']==slot)
            if slot in tempos:assert snap()['tempo']==tempos[slot]
            old=snap()['tempo'];tempo();settle(lambda:snap()['tempo']==old+1);tempos[slot]=old+1
            if n==5:app.command(1)
            if n==8:app.command(0)
        for step in (1,2,3,4,1,2,3):pattern(0,step) # faster than they can happen: the last one wins
        settle(lambda:snap()['pattern']==2 and snap()['queued']==-1);assert snap()['tempo']==tempos[2]
        app.projects.save();app.projects.load(0);assert not app.look().playing
        app.projects.checkpoint();assert not app.projects.edited() and snap()['tempo']==tempos[0]
    finally:stopped.set();thread.join();app.audio=False;app.close()
    if errors:raise errors[0]
print('PASS projects, pattern banks, queued changes, restart, protection, presets and migration')
