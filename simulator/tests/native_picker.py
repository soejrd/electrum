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
    event('shift',True);tap('source');event('shift',False)
    assert snap()['page']=='picker'
    assert snap()['display']['pickerFolder']==-1
    tap('down');tap('yes')
    assert snap()['display']['pickerFolder']==1
    tap('no');assert snap()['display']['pickerFolder']==-1
    tap('yes');tap('yes');flush()
    assert snap()['page']=='source'
    assert snap()['tracks'][0]['machine']=='FM+STAT'
    assert snap()['tracks'][1]['machine']=='EFM_SD'
    assert snap()['tracks'][0]['base']==[64]*8
    event('shift',True);tap('source');event('shift',False)
    tap('no');assert snap()['page']=='source'
    # Family/voice columns preserve SD when moving from TRX to EFM.
    event('shift',True);tap('source');event('shift',False);tap('yes')
    assert snap()['display']['pickerFamily']==0
    tap('right');tap('down') # TRX SD
    assert snap()['display']['pickerColumn']==1
    tap('left');tap('down') # EFM SD
    assert snap()['display']['pickerFamily']==1
    assert snap()['display']['pickerCursor']==1
    tap('right');tap('yes');flush()
    assert snap()['tracks'][0]['machine']=='EFM_SD'
    # Every catalog entry can be assigned independently and rendered.
    import json,math
    catalog=json.loads((pathlib.Path(__file__).resolve().parents[2]/'firmware/machines.json').read_text())
    for index,machine in enumerate(catalog):
        app.command(9,track=0,value=index);app.command(1);app.command(0)
        audio=(C.c_float*(22050*2))();app.lib.md_live_render_test(app.handle,audio,22050)
        assert snap()['tracks'][0]['machine']==machine['name']
        assert all(math.isfinite(v) for v in audio),machine['name']
    print('PASS all 31 catalog assignments and finite mixed audio')
    print('PASS picker folders, back/cancel, assignment and track isolation')
finally:app.close()
