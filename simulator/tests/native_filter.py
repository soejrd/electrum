#!/usr/bin/env python3
"""Two FILTER pages, locks, storage migration and independent track settings."""
import ctypes as C
import json
import pathlib
import sys
import tempfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application,filter_cutoff_hz

def strip_new(pattern):
 pattern['kit'].pop('master',None);pattern['sequence'].pop('master_locks',None)
 pattern['kit'].pop('send_fx',None);pattern['sequence'].pop('send_fx_locks',None)
 for track in pattern['kit']['tracks']:
  for field in ('fx','lfo1','lfo2','level'):track.pop(field,None)
 for track in pattern['sequence']['tracks']:
  for step in track['steps']:
   for field in ('fx_locks','lfo1_locks','lfo2_locks','level_locks'):step.pop(field,None)
assert filter_cutoff_hz(0)==20
assert filter_cutoff_hz(127)==14700
assert filter_cutoff_hz(254)==14700
with tempfile.TemporaryDirectory() as directory:
 app=Application(audio=False,data_dir=directory);seq=0
 def flush():app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
 def event(ident,down):
  global seq
  seq+=1;app.call('filter','input',dict(type='button',id=ident,down=down,seq=seq));flush()
 def tap(ident):event(ident,True);event(ident,False)
 def chord(*ids):
  for ident in ids:event(ident,True)
  for ident in reversed(ids):event(ident,False)
 def turn(control,delta=1):
  global seq
  seq+=1;app.call('filter','input',dict(type='encoder',id='encoder-'+control,delta=delta,seq=seq));flush()
 def state():return app.call('filter')['snapshot']
 try:
  assert state()['page']=='source';tap('filter');assert state()['page']=='filter'
  assert state()['tracks'][0]['controls']==['ATTACK','DECAY','DELAY','DRIVE','BASE','WIDTH','RES','ENV']
  assert state()['tracks'][0]['base']==[0,32,0,0,0,127,0,64]
  assert state()['display']['filterHz']==[65535,65535]
  baseline=app.pattern_transfer()
  band=json.loads(baseline);band['kit']['tracks'][0]['filter'][:2]=[64,0]
  band_payload=json.dumps(band).encode();app.pattern_transfer(band_payload)
  band_hz=[filter_cutoff_hz(64)]*2
  assert state()['display']['filterHz']==band_hz
  for _ in range(12):app.command(7,control=0,value=1)
  flush();assert state()['display']['filterHz']==band_hz
  app.pattern_transfer(band_payload)
  tap('record');event('step-1',True)
  for _ in range(12):app.command(8,step=0,control=0,value=1)
  flush();assert state()['display']['filterHz']==band_hz
  app.call('filter','release');tap('record');app.pattern_transfer(baseline)
  assert state()['display']['filterHz']==[65535,65535]
  # Every encoder edits exactly its intended canonical storage parameter.
  order=[4,5,3,7,0,1,2,6]
  for i,c in enumerate('abcdefgh'):
   before=json.loads(app.pattern_transfer())['kit']['tracks'][0]['filter']
   delta=-1 if c=='f' else 1;turn(c,delta)
   after=json.loads(app.pattern_transfer())['kit']['tracks'][0]['filter']
   expected=before[:];expected[order[i]]+=delta;assert after==expected
   assert state()['display']['selectedParameter']==i
   assert state()['display']['selectedValue']==after[order[i]]
  filter_base=state()['tracks'][0]['base'];assert filter_base==[1,33,1,1,1,126,1,65]
  tap('filter');assert state()['page']=='resonator';assert state()['tracks'][0]['base']==[48,64,64,72,0,100,0,64]
  assert state()['tracks'][0]['controls']==['TUNE','MIX','EXCITE','DECAY','TYPE','TONE','STRCT','POS']
  # Eight ticks per TYPE; partial movement never leaks through a release.
  for _ in range(7):turn('e')
  assert state()['tracks'][0]['base'][4]==0
  turn('e');assert state()['tracks'][0]['base'][4]==1
  for _ in range(7):turn('e',-1)
  assert state()['tracks'][0]['base'][4]==1
  turn('e',-1);assert state()['tracks'][0]['base'][4]==0
  for _ in range(6):turn('e')
  app.call('filter','release')
  for _ in range(7):turn('e')
  assert state()['tracks'][0]['base'][4]==0
  turn('e');assert state()['tracks'][0]['base'][4]==1
  for _ in range(8):turn('e',-1)
  res_order=[1,3,7,2,0,4,5,6]
  for i,c in enumerate('abcdefgh'):
   before_res=json.loads(app.pattern_transfer())['kit']['tracks'][0]['resonator']
   for _ in range(8 if c=='e' else 1):turn(c)
   expected=before_res[:]
   expected[res_order[i]]+=1
   assert json.loads(app.pattern_transfer())['kit']['tracks'][0]['resonator']==expected
  assert state()['tracks'][0]['base']==[49,65,65,73,1,101,1,65]
  chord('shift','yes') # temporary snapshot includes both pages
  turn('a');chord('filter','no');assert state()['page']=='resonator';assert state()['tracks'][0]['base'][0]==49
  tap('filter');assert state()['page']=='filter';assert state()['tracks'][0]['base']==filter_base
  turn('a');chord('filter','no');assert state()['page']=='filter';assert state()['tracks'][0]['base']==filter_base
  tap('record');event('step-1',True)
  for c in 'abcdefgh':turn(c,-1 if c=='f' else 1)
  event('step-1',False);assert len(state()['tracks'][0]['steps'][0]['locks'])==8
  canonical=json.loads(app.pattern_transfer())['sequence']['tracks'][0]['steps'][0]['filter_locks']
  projected=state()['tracks'][0]['steps'][0]['locks']
  assert [projected[str(i)] for i in range(8)]==[canonical[c] for c in order]
  tap('filter');event('step-1',True)
  for c in 'abcdefgh':
   for _ in range(8 if c=='e' else 1):turn(c)
  event('step-1',False);assert len(state()['tracks'][0]['steps'][0]['locks'])==8
  res_locks=json.loads(app.pattern_transfer())['sequence']['tracks'][0]['steps'][0]['resonator_locks']
  assert [state()['tracks'][0]['steps'][0]['locks'][str(i)] for i in range(8)]==[res_locks[c] for c in res_order]
  before=json.loads(app.pattern_transfer());assert before['schema_version']==9
  app.storage_action(3);app.pattern_transfer();app.close()
  app=Application(audio=False,data_dir=directory)
  assert json.loads(app.pattern_transfer())==before
  # Legacy KEYF/ATTACK never becomes EXCITE, nor LPQ/WENV DELAY/DRIVE.
  old=json.loads(json.dumps(before));old['schema_version']=2;strip_new(old)
  for t in old['kit']['tracks']:del t['amp']
  for t in old['sequence']['tracks']:
   for step in t['steps']:del step['amp_locks']
  old['kit']['tracks'][0]['resonator'][7]=127
  old['sequence']['tracks'][0]['steps'][0]['resonator_locks'][7]=64
  old['kit']['tracks'][0]['filter'][2:4]=[17,53]
  old['kit']['tracks'][0]['filter'][7]=99
  old['sequence']['tracks'][0]['steps'][0]['filter_locks'][3]=77
  upgraded=json.loads(app.pattern_transfer(json.dumps(old).encode()))
  assert upgraded['schema_version']==9
  assert upgraded['kit']['tracks'][0]['resonator'][:7]==old['kit']['tracks'][0]['resonator'][:7]
  assert upgraded['kit']['tracks'][0]['resonator'][7]==64
  assert upgraded['sequence']['tracks'][0]['steps'][0]['resonator_locks'][7] is None
  assert upgraded['kit']['tracks'][0]['filter'][2:4]==[53,0]
  assert upgraded['kit']['tracks'][0]['filter'][7]==0
  assert upgraded['sequence']['tracks'][0]['steps'][0]['filter_locks'][2]==77
  assert upgraded['sequence']['tracks'][0]['steps'][0]['filter_locks'][3] is None
  old['schema_version']=3
  assert json.loads(app.pattern_transfer(json.dumps(old).encode()))==upgraded
  for bad in (-1,128,True):
   invalid=json.loads(json.dumps(old));invalid['kit']['tracks'][0]['resonator'][7]=bad
   assert not app.valid_pattern(json.dumps(invalid).encode())
  # Version 1 files retain every old setting, introducing only new defaults.
  legacy=json.loads(json.dumps(before));legacy['schema_version']=1;strip_new(legacy)
  for t in legacy['kit']['tracks']:del t['filter'];del t['resonator'];del t['amp']
  for t in legacy['sequence']['tracks']:
   for step in t['steps']:del step['filter_locks'];del step['resonator_locks'];del step['amp_locks']
  payload=json.dumps(legacy).encode();assert app.valid_pattern(payload)
  migrated=json.loads(app.pattern_transfer(payload));assert migrated['schema_version']==9
  assert migrated['kit']['tracks'][0]['filter']==[0,127,0,0,0,32,64,0]
  assert migrated['sequence']['tracks'][0]['steps'][0]['filter_locks']==[None]*8
  for bad in (128,-1,True):
   invalid=json.loads(json.dumps(migrated));invalid['kit']['tracks'][0]['filter'][0]=bad
   assert not app.valid_pattern(json.dumps(invalid).encode())
  # Disabling a step clears every lock bank.
  tap('record');tap('step-1');assert not state()['tracks'][0]['steps'][0]['trig']
  current=json.loads(app.pattern_transfer());assert all(v is None for bank in ('source_locks','trigger_locks','filter_locks','resonator_locks') for v in current['sequence']['tracks'][0]['steps'][0][bank])
  tap('record');tap('step-2');tap('filter');assert state()['tracks'][1]['base']==[0,32,0,0,0,127,0,64]
  print('PASS FILTER/RESONATOR order, TYPE resolution/release, absolute Hz and open endpoints, all base/lock controls, reload, isolation, migration, persistence and clearing')
 finally:app.close()
