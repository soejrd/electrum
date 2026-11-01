#!/usr/bin/env python3
import json
import pathlib
here=pathlib.Path(__file__).resolve().parent

def state(machine=32,**changes):
    base=[64,92,64,64,64,64,64,64] if machine==32 else [70,64,64,64,64,64,64,64]
    d=dict(v=2,selectedValue=127,connected=True,track=1 if machine==32 else 2,machineId=machine,
      playing=False,playhead=255,selectedParameter=255,editStep=255,locksEnabled=True,
      lockMask=0,bpmTenths=1200,base=base,stored=[255]*8,effective=base.copy(),
      levels=[255]*3,loopBar=255)
    d.update(changes);return d
fixtures=[
 dict(name='EFM-BD · base · live meters unavailable',state=state()),
 dict(name='EFM-BD · selected PTCH · 0 / 127 boundaries',state=state(selectedParameter=0,effective=[127,0,127,0,127,0,127,0],base=[127,0,127,0,127,0,127,0])),
 dict(name='EFM-BD · step 5 pitch lock (base 64 → 100)',state=state(selectedParameter=0,selectedValue=100,editStep=4,lockMask=1,stored=[100]+[255]*7,effective=[100,92,64,64,64,64,64,64],playing=True,playhead=4,loopBar=3)),
 dict(name='EFM-BD · same stored lock bypassed',state=state(selectedParameter=0,selectedValue=100,editStep=4,lockMask=1,stored=[100]+[255]*7,locksEnabled=False,playing=True,playhead=4,loopBar=3)),
 dict(name='TRX-SD · base · full four-character labels',state=state(17)),
 dict(name='TRX-SD · step 13 decay lock (base 64 → 30)',state=state(17,selectedParameter=1,selectedValue=30,editStep=12,lockMask=2,stored=[255,30]+[255]*6,effective=[70,30,64,64,64,64,64,64],playing=True,playhead=12,loopBar=8)),
 dict(name='TRX-SD · all locks · boundary values · illustrative meters',state=state(17,selectedParameter=7,editStep=15,lockMask=255,stored=[0,127,0,127,0,127,0,127],effective=[0,127,0,127,0,127,0,127],levels=[127,64,32],bpmTenths=3000,playing=True,playhead=15,loopBar=8)),
 dict(name='Disconnected · no stale musical state',state=state(connected=False))]
(here/'fixtures.json').write_text(json.dumps(fixtures,indent=2)+'\n')
