#!/usr/bin/env python3
"""Terminal-only integration checks; no audio device, browser or server."""
import ctypes as C
import pathlib
import sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application
app=Application(audio=False)
seq=0
sid='test'
def flush(n=0):
    out=(C.c_float*(max(1,n*2)))()
    app.lib.md_live_render_test(app.handle,out,n)
    return list(out) if n else None
def state():return app.call(sid)['snapshot']
def event(kind,ident,**values):
    global seq
    seq+=1
    app.call(sid,'input',dict(v=1,seq=seq,type=kind,id=ident,**values))
    flush()
def tap(ident):
    event('button',ident,down=True);event('button',ident,down=False)
def turn(c,delta=1):event('encoder','encoder-'+c,delta=delta)
try:
    tap('step-3');tap('trigger')
    assert state()['tracks'][2]['controls']==['ROOT','VEL','LEN','COND','RTRG','RATE','MICR','GATE']
    assert state()['tracks'][2]['base']==[48,127,18,0,0,32,64,0]
    turn('a');assert state()['tracks'][2]['base'][0]==49
    turn('g');assert state()['tracks'][2]['base'][6]==65;turn('g',-1)
    tap('record');event('button','step-3',down=True);turn('a');turn('b',-1);turn('c');turn('d')
    snap=state();assert snap['editValues']==[50,126,19,8,0,32,64,0] # COND moves one option (P75) per detent
    assert snap['tracks'][2]['base']==[49,127,18,0,0,32,64,0]
    event('button','step-3',down=False)
    assert state()['tracks'][2]['steps'][2]['trig']
    tap('source');assert state()['tracks'][2]['base']==[64]*8
    tap('trigger');tap('step-3')
    assert not state()['tracks'][2]['steps'][2]['trig']
    assert state()['tracks'][2]['steps'][2]['locks']=={}
    tap('record')
    for _ in range(14):turn('d')
    assert state()['tracks'][2]['base'][3]==100 # FILL, the only option that never plays without the FILL key
    app.command(5,track=0);app.command(5,track=1);app.command(1);app.command(0)
    samples=flush(44100)
    assert all(v==0 for v in samples),'FILL condition must suppress hits while FILL is up'
    for _ in range(14):turn('d',-1)
    assert state()['tracks'][2]['base'][3]==0
    app.command(1);app.command(0);samples=flush(44100)
    assert max(map(abs,samples))>.001,'ALL condition must sound'
    assert state()['tracks'][0]['triggerBase']==[60,127,18,0,0,32,64,0]
    print('PASS trigger page: base/lock isolation, locks on the top row, MICR, clearing, FILL/ALL condition audio and track isolation')
finally:app.close()
