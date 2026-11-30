#!/usr/bin/env python3
"""FX setup cycling, switch routing/types, bank cycling, bus locks and migration."""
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
  seq+=1;app.call('setup','input',dict(type='button',id=ident,down=down,seq=seq));flush()
 def tap(ident):event(ident,True);event(ident,False)
 def shifted(ident):event('shift',True);tap(ident);event('shift',False)
 def turn(c,delta=1,n=1):
  global seq
  for _ in range(n):
   seq+=1;app.call('setup','input',dict(type='encoder',id='encoder-'+c,delta=delta,seq=seq));flush()
 def state():return app.call('setup')['snapshot']
 def capture():return json.loads(app.pattern_transfer())
 def load(p):return json.loads(app.pattern_transfer(json.dumps(p).encode()))
 def render(n):
  buf=(C.c_float*(n*2))();app.lib.md_live_render_test(app.handle,buf,n);return list(buf)
 try:
  assert capture()['kit']['master'][1][7]==0
  shifted('mod');assert state()['page']=='mixer1'
  shifted('mod');assert state()['page']=='mixer2';turn('a');assert capture()['kit']['tracks'][8]['level'][0]==101
  shifted('mod');assert state()['page']=='master'
  shifted('mod');assert state()['page']=='compressor'
  shifted('mod');assert state()['page']=='mixer1'
  tap('down');assert state()['page']=='mixer2'
  tap('down');assert state()['page']=='master';assert 'DRIVE' in state()['tracks'][state()['viewTrack']]['controls']
  tap('down');assert state()['page']=='compressor'
  tap('fx');assert state()['editValues']==[0,64,64,0,0,0,0,0]
  turn('d',n=7);assert state()['editValues'][3]==0
  app.call('setup','release');turn('d');assert state()['editValues'][3]==0
  turn('d',n=7);assert state()['editValues'][3]==1
  turn('d',n=8);assert state()['editValues'][3]==2
  turn('e',-1,n=8);assert state()['editValues'][4]==0
  assert capture()['kit']['tracks'][0]['fx'][5:7]==[64,2]
  shifted('fx');assert state()['page']=='delay';assert state()['display']['windowId']==0
  shifted('fx');assert state()['page']=='reverb';assert state()['display']['windowId']==0
  assert state()['display']['patternName']==capture()['name']
  for c in 'abcdefgh':turn(c,-1 if c in 'fgh' else 1)
  assert capture()['kit']['send_fx'][1]==[1,73,101,91,1,126,126,99]
  turn('level');assert state()['editValues'][7]==100
  tap('up');assert state()['page']=='delay'
  turn('a',n=104);assert state()['editValues'][0]==128
  tap('record');event('step-14',True);turn('b',-1,n=8);event('step-14',False)
  p=capture();assert p['sequence']['send_fx_locks'][13][0][1]==0
  assert p['sequence']['tracks'][0]['steps'][13]['trig'] is False
  # Direct parameter-page cycling keeps an intentional held-step lock gesture.
  event('step-15',True);shifted('fx');turn('a');event('step-15',False)
  assert capture()['sequence']['send_fx_locks'][14][1][0]==2
  assert capture()['sequence']['tracks'][0]['steps'][14]['trig'] is False
  assert capture()['kit']['send_fx'][1][0]==1
  app.storage_action(1);turn('a');event('fx',True);tap('no');event('fx',False)
  assert state()['page']=='reverb';assert state()['editValues'][0]==1
  assert capture()['sequence']['send_fx_locks'][13][0][1]==0
  tap('no');assert state()['page']=='fx';assert state()['display']['windowId']==0
  app.call('setup','release');assert state()['display']['windowId']==0
  tap('fx');tap('record');app.storage_action(3);before=capture();app.close()
  app=Application(audio=False,data_dir=directory);assert capture()==before
  # Schema 8 reserved controls become POST/SOFT, with absent new locks/settings.
  legacy=json.loads(json.dumps(before));legacy['schema_version']=8
  del legacy['kit']['send_fx'];del legacy['sequence']['send_fx_locks']
  for track in legacy['kit']['tracks']:track['fx'][5:8]=[0,0,0]
  for track in legacy['sequence']['tracks']:
   for step in track['steps']:step['fx_locks'][5:8]=[None,None,None]
  migrated=load(legacy);assert migrated['schema_version']==9
  assert migrated['kit']['tracks'][0]['fx'][5:8]==[1,0,0]
  assert migrated['kit']['send_fx'][0]==[24,1,127,46,0,127,0,100]
  for field,page,c,bad in [('send_fx',0,0,0),('send_fx',0,0,129),('send_fx',0,1,2)]:
   invalid=json.loads(json.dumps(before));invalid['kit'][field][page][c]=bad
   assert not app.valid_pattern(json.dumps(invalid).encode());assert capture()==migrated
  invalid=json.loads(json.dumps(before));invalid['sequence']['send_fx_locks'][15][0][0]=0
  assert not app.valid_pattern(json.dumps(invalid).encode())
  # SRR must move across the real filter, with an audible result.
  p=migrated;p['kit']['tracks'][0]['fx']=[100,0,64,0,0,0,0,0];p['kit']['tracks'][0]['filter'][1]=60
  load(p);tap('play');pre=render(8192);tap('stop')
  p['kit']['tracks'][0]['fx'][5]=1;load(p);tap('play');post=render(8192);tap('stop')
  assert any(abs(a-b)>1e-5 for a,b in zip(pre,post))
  # Shared effect automation runs even on a master step with no track trigs.
  p['sequence']['send_fx_locks'][0][0][0]=48
  load(p);tap('play');one=render(2048);tap('stop');load(p);tap('play');chunks=[]
  for _ in range(32):chunks.extend(render(64))
  assert one==chunks
  print('PASS direct FX setup cycling, mixer/master/compressor navigation, routing/type switches, shared bus locks/reload, schema-8 migration and routed audio')
 finally:app.close()
