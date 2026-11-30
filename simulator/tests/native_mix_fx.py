#!/usr/bin/env python3
"""FX/MOD/mixer gestures, isolation, locks, migration and audible DSP integration."""
import ctypes as C
import json
import pathlib
import sys
import tempfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application

with tempfile.TemporaryDirectory() as directory:
 app=Application(audio=False,data_dir=directory);seq=0
 def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
 def event(ident,down):
  global seq
  seq+=1;app.call('fx','input',dict(type='button',id=ident,down=down,seq=seq));flush()
 def tap(ident):event(ident,True);event(ident,False)
 def turn(c,delta=1,n=1):
  global seq
  for _ in range(n):
   seq+=1;app.call('fx','input',dict(type='encoder',id='encoder-'+c,delta=delta,seq=seq));flush()
 def state():return app.call('fx')['snapshot']
 def capture():return json.loads(app.pattern_transfer())
 def render(n):
  buf=(C.c_float*(n*2))();app.lib.md_live_render_test(app.handle,buf,n);return list(buf)
 try:
  tap('fx');assert state()['page']=='fx';assert state()['editValues']==[0,64,64,0,0,0,0,0]
  turn('a');turn('b');turn('c');turn('f');turn('g')
  assert state()['editValues']==[1,65,65,0,0,1,1,0]
  turn('h');assert state()['display']['selectedParameter']==7
  event('shift',True);tap('fx');event('shift',False);assert state()['page']=='delay';assert state()['display']['windowId']==0;tap('fx');assert state()['page']=='fx'
  tap('record');event('step-1',True);turn('a');event('step-1',False)
  p=capture();assert p['sequence']['tracks'][0]['steps'][0]['fx_locks'][1]==2
  assert p['kit']['tracks'][0]['fx'][1]==1
  tap('mod');assert state()['page']=='lfo1';turn('h');turn('d');turn('e',n=8)
  p=capture();assert p['kit']['tracks'][0]['lfo1'][7]==65;assert p['kit']['tracks'][0]['lfo1'][3]==1;assert p['kit']['tracks'][0]['lfo1'][4]==1
  tap('mod');assert state()['page']=='lfo2';assert state()['editValues'][7]==64
  event('step-2',True);turn('h');event('step-2',False)
  assert capture()['sequence']['tracks'][0]['steps'][1]['lfo2_locks'][7]==65
  app.storage_action(1);turn('a');event('mod',True);tap('no');event('mod',False)
  assert state()['page']=='lfo2';assert state()['editValues'][0]==80
  event('shift',True);tap('mod');event('shift',False);assert state()['page']=='mixer1'
  turn('h');assert capture()['kit']['tracks'][7]['level'][0]==101;assert capture()['kit']['tracks'][0]['level'][0]==100
  tap('down');assert state()['page']=='mixer2';turn('a');assert capture()['kit']['tracks'][8]['level'][0]==101
  event('step-3',True);turn('h');event('step-3',False)
  p=capture();assert p['sequence']['tracks'][15]['steps'][2]['level_locks'][0]==101;assert p['sequence']['tracks'][0]['steps'][2]['level_locks'][0] is None
  tap('down');assert state()['page']=='master';turn('b');turn('level')
  tap('down');assert state()['page']=='compressor';turn('e',n=8)
  event('step-4',True);turn('a',-1);event('step-4',False)
  p=capture();assert p['kit']['master'][0][0]==101;assert p['kit']['master'][0][1]==1;assert p['kit']['master'][1][4]==2
  assert p['sequence']['master_locks'][3][1][0]==126
  # Separate kit/sequence ownership, round trip and schema-7 migration defaults.
  app.storage_action(3);before=capture();app.close();app=Application(audio=False,data_dir=directory);assert capture()==before
  legacy=json.loads(json.dumps(before));legacy['schema_version']=7
  del legacy['kit']['master'];del legacy['sequence']['master_locks'];del legacy['kit']['send_fx'];del legacy['sequence']['send_fx_locks']
  for track in legacy['kit']['tracks']:
   for key in ('fx','lfo1','lfo2','level'):del track[key]
  for track in legacy['sequence']['tracks']:
   for step in track['steps']:
    for key in ('fx_locks','lfo1_locks','lfo2_locks','level_locks'):del step[key]
  migrated=json.loads(app.pattern_transfer(json.dumps(legacy).encode()))
  assert migrated['schema_version']==9;assert migrated['kit']['tracks'][0]['fx']==[0,0,64,0,0,1,0,0]
  assert migrated['kit']['tracks'][0]['level'][0]==100
  for key,index,bad in [('fx',0,128),('lfo1',3,39),('lfo2',6,5),('level',1,1)]:
   invalid=json.loads(json.dumps(before));invalid['kit']['tracks'][15][key][index]=bad
   assert not app.valid_pattern(json.dumps(invalid).encode());assert capture()==migrated
  # LFO modulation changes sound without modifying any stored bases or locks.
  p=migrated;p['kit']['tracks'][0]['lfo1']=[96,8,64,1,1,0,1,127]
  app.pattern_transfer(json.dumps(p).encode());tap('play');wet=render(4096);tap('stop')
  assert capture()==p
  p['kit']['tracks'][0]['lfo1'][7]=64;app.pattern_transfer(json.dumps(p).encode());tap('play');dry=render(4096);tap('stop')
  assert any(abs(a-b)>1e-5 for a,b in zip(wet,dry))
  # Callback-size invariance covers active LFOs, inserts, sends and compression.
  p['kit']['tracks'][0]['fx']=[40,60,80,100,100,0,0,0];p['kit']['tracks'][0]['lfo1'][7]=100;p['kit']['master'][1][0]=50;p['kit']['master'][1][7]=127
  app.pattern_transfer(json.dumps(p).encode());tap('play');one=render(2048);tap('stop')
  app.pattern_transfer(json.dumps(p).encode());tap('play');chunks=[]
  for _ in range(32):chunks.extend(render(64))
  assert one==chunks
  assert all(abs(x)<=1 for x in one)
  app.call('fx','release');flush()
  print('PASS FX/two LFOs/mixer inputs, banks, locks, reload, durable state, migration, modulation audio and callback invariance')
 finally:app.close()
