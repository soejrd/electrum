#!/usr/bin/env python3
"""No device/browser: mute overlay, staged batch, cancel and track 16."""
import ctypes as C,pathlib,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application
app=Application(audio=False);seq=0
def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
def snap():return app.call('mute')['snapshot']
def event(id,down,**extra):
 global seq
 seq+=1;app.call('mute','input',dict(type='button',id=id,down=down,seq=seq,**extra));flush()
def tap(id):event(id,True);event(id,False)
try:
 event('shift',True);tap('step-3');event('shift',False)
 assert snap()['tracks'][2]['muted']
 tap('trigger');event('shift',True);tap('track')
 assert snap()['display']['windowId']==1 and snap()['page']=='trigger'
 tap('step-1');tap('step-3');tap('step-16')
 s=snap();assert not s['tracks'][0]['muted'] and s['tracks'][2]['muted'] and not s['tracks'][15]['muted']
 assert s['display']['pendingMuteMask']==(1|4|32768)
 event('shift',False)
 s=snap();assert s['tracks'][0]['muted'] and not s['tracks'][2]['muted'] and s['tracks'][15]['muted']
 assert s['display']['pendingMuteMask']==0
 tap('step-16');assert not snap()['tracks'][15]['muted']
 event('shift',True);tap('step-2');event('shift',False,cancelled=True)
 assert not snap()['tracks'][1]['muted'] and snap()['display']['pendingMuteMask']==0
 tap('no');assert snap()['display']['windowId']==0 and snap()['page']=='trigger'
 assert snap()['selectedTrack']==0
 print('PASS direct mutes, 16-track window, staged batch, cancelled release and underlying view')
finally:app.close()
