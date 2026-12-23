"""Rewrite a current pattern as an older schema would have stored it."""
import copy

def legacy_pattern(pattern,version):
 """Each step removes what the next schema added; see decode_pattern in firmware/src/core/pattern.cpp."""
 old=copy.deepcopy(pattern);old['schema_version']=version
 kit,sequence=old['kit'],old['sequence']
 steps=[step for track in sequence['tracks'] for step in track['steps']]
 if version<15: # sixteen steps, without lengths and speeds; accents and slides as numbers
  del sequence['timing']
  for track in sequence['tracks']:del track['length'],track['speed'];del track['steps'][16:]
  for key in ('master_locks','send_fx_locks'):del sequence[key][16:]
  for key in ('accent','slide'):sequence[key]=[int(mask,16) for mask in sequence[key]]
 if version<13:del sequence['mutes']
 if version<12: # four trigger values: LEN 16 = one step, COND 100 = always
  for track in sequence['tracks']:track['trigger']=track['trigger'][:2]+[16,100]
  for step in steps:step['trigger_locks']=step['trigger_locks'][:2]+[None,None]
 if version<11:
  for key in ('accent_amount','accent','slide'):del sequence[key]
 if version<9:del kit['send_fx'],sequence['send_fx_locks']
 if version<8:
  del kit['master'],sequence['master_locks']
  for key in ('fx','lfo1','lfo2','level'):
   for track in kit['tracks']:del track[key]
   for step in steps:del step[key+'_locks']
 for since,keys in ((5,('amp',)),(2,('filter','resonator'))):
  if version<since:
   for key in keys:
    for track in kit['tracks']:del track[key]
    for step in steps:del step[key+'_locks']
 return old
