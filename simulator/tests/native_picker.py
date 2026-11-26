#!/usr/bin/env python3
"""Terminal-only picker navigation and assignment regression."""
import ctypes as C
import pathlib
import sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application
app=Application(audio=False)
seq=0
def event(ident,down):
    global seq
    seq+=1
    app.call('picker','input',dict(type='button',id=ident,down=down,seq=seq))
def tap(ident):event(ident,True);event(ident,False)
def snap():return app.call('picker')['snapshot']
def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
try:
    def open_picker():
        event('shift',True);tap('source');event('shift',False)
    assert snap()['tracks'][0]['sourceBase']==[0,64,32,127,35,14,64,24]
    open_picker()
    assert snap()['display']['pickerColumn']==2
    assert snap()['display']['pickerFamily']==1 # current EFM BD
    tap('down');tap('yes');flush()
    assert snap()['tracks'][0]['machine']=='EFM_SD'
    open_picker();assert snap()['display']['pickerColumn']==2 and snap()['display']['pickerCursor']==1
    tap('left');tap('up') # TRX SD retained
    assert snap()['display']['pickerFamily']==0 and snap()['display']['pickerCursor']==1
    tap('yes');flush();assert snap()['tracks'][0]['machine']=='TRX_SD' # YES at family
    open_picker();tap('left');tap('left');tap('down');tap('yes');flush() # YES at root M2K
    assert snap()['tracks'][0]['machine']=='FM+STAT'
    open_picker();assert snap()['display']['pickerColumn']==1 and snap()['display']['pickerFolder']==1
    tap('left');tap('up');tap('yes');flush()
    assert snap()['tracks'][0]['machine']=='TRX_BD'
    tap('step-2');open_picker() # selected-track state, not last global picker choice
    assert snap()['display']['pickerFamily']==1 and snap()['display']['pickerCursor']==1
    tap('no');tap('no');tap('no');assert snap()['page']=='source'
    # Every catalog entry can be assigned independently and rendered.
    import json,math
    catalog=json.loads((pathlib.Path(__file__).resolve().parents[2]/'firmware/machines.json').read_text())
    for index,machine in enumerate(catalog):
        app.command(9,track=0,value=index);app.command(1);app.command(0)
        audio=(C.c_float*(22050*2))();app.lib.md_live_render_test(app.handle,audio,22050)
        assert snap()['tracks'][0]['machine']==machine['name']
        assert snap()['tracks'][0]['sourceBase']==machine['defaults'],machine['name']
        assert all(math.isfinite(v) for v in audio),machine['name']
        if machine['id']>=128:
            tap('step-1');open_picker()
            display=snap()['display']
            assert display['pickerFolder']==1 and display['pickerColumn']==1
            expected=[v['id'] for v in catalog if v['id']>=128].index(machine['id'])
            assert display['pickerCursor']==expected
            tap('yes');flush();assert snap()['tracks'][0]['machine']==machine['name']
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
    print('PASS picker folders, back/cancel, assignment and track isolation')
finally:app.close()
