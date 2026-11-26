#!/usr/bin/env python3
"""AMP page controls, locks, reload, migration and session release."""
import ctypes as C
import json
import pathlib
import sys
import tempfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application

def strip_new(pattern):
 pattern['kit'].pop('master',None);pattern['sequence'].pop('master_locks',None)
 pattern['kit'].pop('send_fx',None);pattern['sequence'].pop('send_fx_locks',None)
 for track in pattern['kit']['tracks']:
  for field in ('fx','lfo1','lfo2','level'):track.pop(field,None)
 for track in pattern['sequence']['tracks']:
  for step in track['steps']:
   for field in ('fx_locks','lfo1_locks','lfo2_locks','level_locks'):step.pop(field,None)

with tempfile.TemporaryDirectory() as directory:
 app=Application(audio=False,data_dir=directory);seq=0
 def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
 def event(ident,down):
  global seq
  seq+=1;app.call('amp','input',dict(type='button',id=ident,down=down,seq=seq));flush()
 def tap(ident):event(ident,True);event(ident,False)
 def turn(c,delta=1):
  global seq
  seq+=1;app.call('amp','input',dict(type='encoder',id='encoder-'+c,delta=delta,seq=seq));flush()
 def state():return app.call('amp')['snapshot']
 try:
  event('shift',True);tap('filter');event('shift',False);assert state()['page']=='amp'
  event('shift',True);tap('filter');event('shift',False);assert state()['page']=='amp'
  tap('filter');assert state()['page']=='filter'
  tap('filter');assert state()['page']=='resonator'
  event('shift',True);tap('filter');event('shift',False);assert state()['page']=='amp'
  assert state()['tracks'][0]['base']==[0,100,64,0,0,0,64,127]
  event('shift',True);turn('e');event('shift',False);assert state()['editValues'][4]==1
  # Letting go of SHIFT retains the explicit division and dial position.
  snap=state();assert snap['display']['filterHz'][1]==4
  dial=snap['display']['effective'][4]
  event('shift',True)
  for _ in range(3):turn('e')
  event('shift',False)
  assert state()['display']['filterHz'][1]==32
  assert state()['display']['effective'][4]>dial
  turn('e');assert state()['display']['filterHz'][1]==0
  previous=state()['display']['effective'][4]
  for _ in range(128):
   turn('e');current=state();assert current['display']['filterHz'][1]==0
   assert current['display']['effective'][4]>=previous;previous=current['display']['effective'][4]
  assert state()['display']['filterHz'][0]==3000
  for _ in range(8):turn('d')
  assert state()['editValues'][3]==1
  tap('record');event('step-1',True);turn('f');event('step-1',False)
  pattern=json.loads(app.pattern_transfer());assert pattern['sequence']['tracks'][0]['steps'][0]['amp_locks'][5]==1
  app.storage_action(1);turn('a');event('filter',True);tap('no');event('filter',False)
  assert state()['tracks'][0]['base'][0]==0
  tap('record');app.storage_action(3);before=json.loads(app.pattern_transfer());app.close()
  app=Application(audio=False,data_dir=directory);assert json.loads(app.pattern_transfer())==before
  legacy=json.loads(json.dumps(before));legacy['schema_version']=5;strip_new(legacy)
  legacy['kit']['tracks'][0]['amp'][4]=0
  legacy['sequence']['tracks'][0]['steps'][0]['amp_locks'][4]=7
  upgraded=json.loads(app.pattern_transfer(json.dumps(legacy).encode()))
  assert upgraded['schema_version']==9
  assert upgraded['kit']['tracks'][0]['amp'][4]==1
  assert upgraded['sequence']['tracks'][0]['steps'][0]['amp_locks'][4]==8
  legacy['schema_version']=6;legacy['kit']['tracks'][0]['amp'][4]=127
  upgraded=json.loads(app.pattern_transfer(json.dumps(legacy).encode()))
  assert upgraded['kit']['tracks'][0]['amp'][4]==127
  old=json.loads(json.dumps(before));old['schema_version']=4;strip_new(old)
  for t in old['kit']['tracks']:del t['amp']
  for t in old['sequence']['tracks']:
   for step in t['steps']:del step['amp_locks']
  migrated=json.loads(app.pattern_transfer(json.dumps(old).encode()));assert migrated['kit']['tracks'][0]['amp']==[0,100,0,64,0,0,64,127]
  app.call('amp','release');flush()
  print('PASS AMP controls, mode divider, sync stepping, locks, page reload, durable storage, schema-4 migration and session release')
 finally:app.close()
