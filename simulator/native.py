#!/usr/bin/env python3
"""Native-core/AudioQueue host with the existing loopback panel HTTP adapter."""
import argparse
import ctypes as C
import json
import pathlib
import threading
import time
from http.server import ThreadingHTTPServer
from bridge import Handler

ROOT = pathlib.Path(__file__).resolve().parent.parent

MACHINES = json.loads((ROOT / "firmware/machines.json").read_text())

class StepSnapshot(C.Structure):
    _fields_ = [('trig', C.c_int), ('source_locks', C.c_int*8), ('trigger_locks', C.c_int*4)]
class TrackSnapshot(C.Structure):
    _fields_ = [('muted', C.c_int), ('machine', C.c_int), ('source_base', C.c_int*8), ('trigger_base', C.c_int*4), ('steps', StepSnapshot*16)]
class InstrumentSnapshot(C.Structure):
    _fields_ = [('playing', C.c_int), ('step', C.c_int), ('tempo', C.c_int), ('tracks', TrackSnapshot*16)]
class ControlView(C.Structure):
    _fields_ = [(name, C.c_int) for name in ('recording','selected','view','edit_step','page','changed','folder','cursor','family','column','window','pending')]
BUTTONS = {name:i for i,name in enumerate(('play','stop','record','track','shift','source','trigger'))}
BUTTONS.update({name:23+i for i,name in enumerate(('yes','no','up','down','left','right'))})
BUTTONS.update({f'step-{i+1}':7+i for i in range(16)})

class Application:
    def __init__(self, audio=True):
        self.lib = C.CDLL(str(ROOT / 'firmware/build/live/libmd_live.dylib'))
        lib = self.lib
        lib.md_live_create.restype = C.c_void_p
        lib.md_live_start.argtypes = [C.c_void_p]
        lib.md_live_input.argtypes = [C.c_void_p] + [C.c_int]*5
        lib.md_live_snapshot.argtypes = [C.c_void_p,C.POINTER(InstrumentSnapshot)]
        lib.md_live_frames.argtypes = [C.c_void_p];lib.md_live_frames.restype=C.c_ulonglong
        lib.md_live_destroy.argtypes = [C.c_void_p]
        self.handle = lib.md_live_create()
        if not self.handle: raise RuntimeError('Native core initialization failed')
        err = lib.md_live_start(self.handle) if audio else 0
        if err:
            lib.md_live_destroy(self.handle)
            raise RuntimeError(f'Audio output initialization failed: OSStatus {err}')
        lib.md_live_render_test.argtypes=[C.c_void_p,C.POINTER(C.c_float),C.c_uint]
        self.lock = threading.Lock()
        self.sessions = {}
        lib.md_live_release.argtypes=[C.c_void_p,C.c_int]
        lib.md_live_button.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_double]
        lib.md_live_encoder.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_double]
        lib.md_live_view.argtypes=[C.c_void_p,C.c_int,C.c_double,C.POINTER(ControlView)]

    def command(self, kind, track=0, step=0, control=0, value=0):
        if not self.lib.md_live_input(self.handle,kind,track,step,control,value):
            raise ValueError('Native command queue full or invalid command; input cancelled')

    def state(self):
        data=InstrumentSnapshot();self.lib.md_live_snapshot(self.handle,C.byref(data))
        tracks=[]
        for t,track in enumerate(data.tracks):
            tracks.append(dict(machine=MACHINES[track.machine]['name'],controls=MACHINES[track.machine]['controls'],machineIndex=track.machine,base=list(track.source_base),triggerBase=list(track.trigger_base),muted=bool(track.muted),steps=[dict(trig=bool(step.trig),locks={str(c):v for c,v in enumerate(step.source_locks) if v>=0},triggerLocks={str(c):v for c,v in enumerate(step.trigger_locks) if v>=0}) for step in track.steps]))
        return dict(tracks=tracks,transport='playing' if data.playing else 'stopped',playhead=data.step,tempo=data.tempo)

    def call(self,sid,op='snapshot',event=None):
        with self.lock:
            now=time.monotonic()
            for k in list(self.sessions):
                if now-self.sessions[k]['seen']>2:
                    self.lib.md_live_release(self.handle,self.sessions[k]['slot']);del self.sessions[k]
            if sid not in self.sessions:
                used={s['slot'] for s in self.sessions.values()}
                slot=next((i for i in range(16) if i not in used),None)
                if slot is None:raise ValueError('Too many panel sessions')
                self.sessions[sid]=dict(last=0,seen=now,slot=slot)
            session=self.sessions[sid];session['seen']=now;slot=session['slot']
            if op=='release':self.lib.md_live_release(self.handle,slot)
            if op=='input' and event['seq']>session['last']:
                session['last']=event['seq'];ident=event['id'];ok=True
                if event.get('cancelled'):
                    self.lib.md_live_release(self.handle,slot)
                elif event['type']=='button' and ident in BUTTONS:
                    ok=self.lib.md_live_button(self.handle,slot,BUTTONS[ident],event['down'],now)
                elif event['type']=='encoder':
                    control=8 if ident=='encoder-level' else ord(ident[-1])-ord('a') if ident.startswith('encoder-') and ident[-1] in 'abcdefgh' else -1
                    if control>=0:ok=self.lib.md_live_encoder(self.handle,slot,control,event['delta'],now)
                if not ok:
                    self.lib.md_live_release(self.handle,slot)
                    raise ValueError('Native command queue full or invalid input; gesture cancelled')
            return self.snapshot(session)

    def snapshot(self,session):
        s=self.state();ui=ControlView()
        self.lib.md_live_view(self.handle,session['slot'],time.monotonic(),C.byref(ui))
        edit=ui.edit_step;view=ui.view;page='trigger' if ui.page==1 else 'picker' if ui.page==2 else 'source'
        track=s['tracks'][view]
        for item in s['tracks']:
            item['sourceBase']=item['base'];item['sourceControls']=item['controls']
            if page=='trigger':
                item['controls']=['ROOT','VEL','LEN','COND'];item['base']=item['triggerBase']
                for step in item['steps']:step['sourceLocks']=step['locks'];step['locks']=step['triggerLocks']
        stored=track['steps'][edit]['locks'] if edit>=0 else {}
        effective=[stored.get(str(c),v) for c,v in enumerate(track['base'])]
        playing=s['transport']=='playing'
        s.update(page=page,selectedTrack=ui.selected,viewTrack=view,editStep=edit,editValues=effective,recording=bool(ui.recording),lockEnabled=True,audio=True,trackHits=[playing and t['steps'][max(s['playhead'],0)]['trig'] and not t['muted'] for t in s['tracks']])
        s['display']=dict(v=4,viewId=ui.page,windowId=ui.window,muteMask=sum(1<<i for i,t in enumerate(s['tracks']) if t['muted']),pendingMuteMask=ui.pending,pickerFolder=ui.folder,pickerCursor=ui.cursor,pickerFamily=ui.family,pickerColumn=ui.column,connected=True,track=view+1,machineId=MACHINES[track['machineIndex']]['id'],playing=playing,selectedParameter=ui.changed,selectedValue=effective[ui.changed] if ui.changed<len(effective) else 0,editStep=edit if edit>=0 else 255,locksEnabled=True,lockMask=sum(1<<int(c) for c in stored),bpmTenths=s['tempo']*10,base=track['base']+[0]*(8-len(track['base'])),stored=[stored.get(str(c),255) for c in range(8)],effective=effective+[0]*(8-len(effective)),levels=[255]*3,loopBar=255)
        return dict(v=1,ack=session['last'],snapshot=s)

    def close(self):self.lib.md_live_destroy(self.handle)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--port',type=int,default=8766);args=parser.parse_args()
    server=ThreadingHTTPServer(('127.0.0.1',args.port),Handler)
    app=Application();server.application=app
    server.input_ids=set(['play','stop','record','track','shift','perform','setting','source','pattern','swing','trigger','filter','fx','mod','yes','no','up','down','left','right']+[f'step-{i}' for i in range(1,17)]+[f'encoder-{c}{s}' for c in 'abcdefgh' for s in ('','-push')]+['encoder-level','encoder-level-push'])
    print(f'Native audio live: http://127.0.0.1:{args.port}/simulator/',flush=True)
    try:server.serve_forever()
    except KeyboardInterrupt:pass
    finally:server.server_close();app.close()
if __name__=='__main__':main()
