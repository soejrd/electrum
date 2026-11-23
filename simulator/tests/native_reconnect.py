#!/usr/bin/env python3
"""Reopening a panel must not inherit a hidden modal input state."""
import ctypes as C,pathlib,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application
app=Application(audio=False)
def event(sid,seq,id,down):
 app.call(sid,'input',dict(type='button',seq=seq,id=id,down=down))
 app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
try:
 event('old',1,'shift',True);event('old',2,'track',True)
 app.call('old','release')
 s=app.call('new')['snapshot']
 assert s['display']['windowId']==0,'reopened panel inherited old mute window'
 event('new',1,'step-1',True);event('new',2,'step-1',False)
 assert not app.call('new')['snapshot']['tracks'][0]['muted'],'plain TRIG muted after reopen'
 event('new',3,'shift',True);event('new',4,'track',True)
 assert app.call('new')['snapshot']['display']['windowId']==1,'fresh SHIFT+TRACK did not open mute'
 # Opening the already-open window is idempotent.
 event('new',5,'track',False);event('new',6,'track',True)
 assert app.call('new')['snapshot']['display']['windowId']==1
 # A different panel never inherits the old panel's modal routing.
 assert app.call('second')['snapshot']['display']['windowId']==0
 event('second',1,'step-2',True);event('second',2,'step-2',False)
 assert not app.call('second')['snapshot']['tracks'][1]['muted']
 # Prepared toggles are discarded on expiry; no stuck SHIFT or window survives.
 event('new',7,'step-3',True)
 from unittest.mock import patch
 import time
 with patch('native.time.monotonic',return_value=time.monotonic()+3):
  s=app.call('reopened')['snapshot']
  assert s['display']['windowId']==0 and s['display']['pendingMuteMask']==0
  event('reopened',1,'step-1',True);event('reopened',2,'step-1',False)
  assert not app.call('reopened')['snapshot']['tracks'][0]['muted']
 print('PASS reopen resets transient window and holds; plain TRIG selects; SHIFT+TRACK opens')
finally:app.close()
