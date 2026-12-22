#!/usr/bin/env python3
"""Pattern persistence and physical controls without browser/audio-device use."""
import ctypes as C
import json
import pathlib
import sys
import tempfile
from unittest.mock import patch
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application
from storage import PatternFiles

with tempfile.TemporaryDirectory() as directory:
    app=Application(audio=False,data_dir=directory)
    try:Application(audio=False,data_dir=directory)
    except ValueError:pass
    else:raise AssertionError('concurrent storage writer allowed')
    seq=0
    def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
    def event(ident,down):
        global seq
        seq+=1
        app.call('storage','input',dict(type='button',id=ident,down=down,seq=seq))
        flush()
    def tap(ident):event(ident,True);event(ident,False)
    def chord(*ids):
        for ident in ids:event(ident,True)
        for ident in reversed(ids):event(ident,False)
    def capture():return json.loads(app.pattern_transfer())
    def edit():app.command(2,track=0,control=0,value=1);flush()
    def notice(): # storage results are toasts: 6 SAVED, 7 RELOADED, 8 NO SAVED PATTERN, 9 STORAGE ERROR
        return {6:1,7:2,8:3,9:4}.get(app.call('storage')['snapshot']['display']['toast'],0)
    def view():return app.call('storage')['snapshot']['display']['viewId']
    try:
        initial=capture()
        # Without a temporary save the saved project is the restore point.
        edit();chord('shift','no');assert notice()==2;assert capture()==initial
        chord('shift','setting');assert notice()==1
        saved=capture();edit();assert capture()!=saved
        chord('shift','no');assert notice()==2;assert capture()==saved
        edit();temporary=capture();chord('shift','yes');edit()
        chord('shift','no');assert capture()==temporary
        # Page reload affects only source bases, not trigger/steps/tempo.
        edit();app.command(7,track=0,control=0,value=1);flush()
        before=capture();chord('source','no');after=capture()
        assert after['kit']==temporary['kit'];assert after['sequence']==before['sequence']
        chord('trigger','no');assert capture()['sequence']['tracks'][0]['trigger']==temporary['sequence']['tracks'][0]['trigger']
        # SETTINGS > PATTERN grid, confirmation and cancel: no modal editing leaks.
        tap('setting');assert view()==17 and app.call('storage')['snapshot']['display']['setScreen']==0
        tap('down');tap('yes');assert app.call('storage')['snapshot']['display']['setScreen']==1
        tap('down');tap('yes') # KIT / SAVE, confirmation (CANCEL selected)
        assert app.call('storage')['snapshot']['display']['setConfirm']==1
        before=capture();tap('step-4');tap('yes');assert capture()==before # YES on CANCEL does nothing
        tap('yes');tap('no') # confirmation again, NO closes it
        assert app.call('storage')['snapshot']['display']['setConfirm']==0
        tap('no');tap('no');assert view()!=17 # PATTERN -> SETTINGS -> back to the page
        # Confirmed menu save and permanent menu reload are reachable physically.
        tap('setting');tap('down');tap('yes');tap('yes');tap('right');tap('yes');assert notice()==1;tap('setting');assert view()!=17
        menu_saved=capture();edit()
        tap('setting');tap('down');tap('yes');tap('right');tap('yes');tap('right');tap('yes');assert notice()==2;assert capture()==menu_saved
        tap('setting');assert view()!=17
        # Track-preset reload restores sound without touching its sequence.
        edit();before_track=capture();chord('track','step-1','no')
        assert capture()['kit']['tracks'][0]==temporary['kit']['tracks'][0]
        assert capture()['sequence']==before_track['sequence']
        saved=menu_saved
        before=capture()
        # Save kit preserves the permanent sequence. Save sequence preserves kit.
        app.storage_action(4)
        disk=app.projects._read(0)['patterns'][0];assert disk['kit']==before['kit'];assert disk['sequence']==saved['sequence']
        edit();app.command(6,value=1);flush();current=capture();app.storage_action(5)
        disk2=app.projects._read(0)['patterns'][0];assert disk2['kit']==disk['kit'];assert disk2['sequence']==current['sequence']
        app.storage_action(7);assert capture()['kit']==disk2['kit'];assert capture()['sequence']==current['sequence']
        # Failed save cannot advance the permanent baseline or change live data.
        edit();before=capture()
        with patch('storage.os.replace',side_effect=OSError('injected interruption')):
            chord('shift','setting');assert notice()==4
        assert capture()==before
        app.storage_action(6);assert capture()==disk2
        # Recovered working state differs from explicitly saved baseline.
        edit();working=capture();app.save_working()
        # Invalid input never partially changes the pattern.
        for bad in (b'{}',b'{"schema_version":999}',app.pattern_transfer()+b'junk',app.pattern_transfer()+b'\0junk'):
            try:app.pattern_transfer(bad)
            except ValueError:pass
            else:raise AssertionError('invalid pattern accepted')
            assert capture()==working
    finally:app.close()
    app=Application(audio=False,data_dir=directory)
    try:
        assert json.loads(app.pattern_transfer())==working
        # Restart clears temporary snapshot; reload falls back to permanent save.
        app.storage_action(2);assert json.loads(app.pattern_transfer())==disk2
    finally:app.close()
    # File recovery: ignore torn newest slot and orphan temporary files.
    files=PatternFiles(directory)
    payload=json.dumps(initial,separators=(',',':')).encode()
    files.save('probe',payload,lambda p:True)
    files.save('probe',b'newer',lambda p:True)
    (pathlib.Path(directory)/'probe.1.json').write_text('{torn')
    (pathlib.Path(directory)/'.probe-orphan').write_text('incomplete')
    assert files.load('probe',lambda p:True)==payload
    # Even a valid checksum cannot bypass schema validation.
    files.save('probe',b'invalid pattern',lambda p:True)
    assert files.load('probe',lambda p:p==payload)==payload
    with patch('storage.os.fsync',side_effect=OSError('injected fsync failure')):
        try:files.save('probe',b'failed',lambda p:True)
        except OSError:pass
        else:raise AssertionError('fsync failure ignored')
    assert files.load('probe',lambda p:p==payload)==payload
    for slot in (0,1):(pathlib.Path(directory)/f'probe.{slot}.json').write_text('corrupt')
    try:files.load('probe',lambda p:True)
    except ValueError:pass
    else:raise AssertionError('unrecoverable corruption ignored')
    files.close()
# Exercise the same handoff while a separate thread continuously owns rendering.
# No AudioQueue or physical audio device is opened.
import math
import threading
import time
with tempfile.TemporaryDirectory() as directory:
    app=Application(audio=False,data_dir=directory)
    stopped=threading.Event()
    render_errors=[]
    def render_loop():
        try:
            out=(C.c_float*512)()
            while not stopped.is_set():
                app.lib.md_live_render_test(app.handle,out,256)
                assert all(math.isfinite(v) for v in out)
                time.sleep(.001)
        except BaseException as exc:render_errors.append(exc)
    app.audio=True
    thread=threading.Thread(target=render_loop)
    thread.start()
    try:
        app.command(0)
        for _ in range(8):
            app.command(2,value=1)
            expected=app.pattern_transfer()
            app.storage_action(3)
            app.command(2,value=1)
            app.storage_action(6)
            assert app.pattern_transfer()==expected
        assert not render_errors
    finally:
        stopped.set();thread.join();app.audio=False;app.close()
print('PASS codec/load atomicity, temp/fallback/partial reload, physical controls, durable saves, restart, corruption recovery and concurrent rendering')
