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

class Application:
    def __init__(self, audio=True):
        self.lib = C.CDLL(str(ROOT / 'firmware/build/live/libmd_live.dylib'))
        lib = self.lib
        lib.md_live_create.restype = C.c_void_p
        lib.md_live_start.argtypes = [C.c_void_p]
        lib.md_live_input.argtypes = [C.c_void_p] + [C.c_int]*5
        lib.md_live_snapshot.argtypes = [C.c_void_p,C.POINTER(C.c_int)]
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
        self.recording = False
        self.selected = 0
        self.page = "source"
        self.changed = 255
        self.changed_until = 0

    def command(self, kind, track=0, step=0, control=0, value=0):
        if not self.lib.md_live_input(self.handle,kind,track,step,control,value):
            raise ValueError('Native command queue full or invalid command; input cancelled')

    def state(self):
        data=(C.c_int*680)();self.lib.md_live_snapshot(self.handle,data)
        tracks=[]
        for t in range(3):
            o=4+t*224
            tracks.append(dict(machine=['EFM_BD','EFM_SD','FM+STAT'][t],controls=['1FRQ','1FIN','1ENV','1FB','2FRQ','2VOL','TONE','TUNE'] if t==2 else ['PTCH','DEC','RAMP','RDEC','MOD','MFRQ','MDEC','MFB'] if t==0 else ['PTCH','DEC','NOIS','NDEC','MOD','MFRQ','MDEC','HPF'],base=list(data[o+1:o+9]),muted=bool(data[o]),steps=[dict(trig=bool(data[o+9+s*9]),locks={str(c):data[o+10+s*9+c] for c in range(8) if data[o+10+s*9+c]>=0}) for s in range(16)]))
            tracks[-1]['triggerBase']=list(data[o+153:o+157])
            for step in range(16):tracks[-1]['steps'][step]['triggerLocks']={str(c):data[o+157+step*4+c] for c in range(4) if data[o+157+step*4+c]>=0}
        return dict(tracks=tracks,transport='playing' if data[0] else 'stopped',playhead=data[1],tempo=data[2])

    def call(self,sid,op='snapshot',event=None):
        with self.lock:
            now=time.monotonic()
            for k in list(self.sessions):
                if now-self.sessions[k]['seen']>2: del self.sessions[k]
            session=self.sessions.setdefault(sid,dict(last=0,seen=now,held={}))
            session['seen']=now
            held=session['held']
            if op=='release': held.clear()
            if op=='input' and event['seq']>session['last']:
                session['last']=event['seq']
                ident=event['id']
                if event['type']=='button':
                    if event['down']:
                        if ident in held: return self.snapshot(session)
                        held[ident]=dict(time=now,track=self.selected,edited=False)
                        if ident=='play': self.command(0)
                        elif ident=='stop': self.command(1)
                        elif ident in ('source','trigger'):
                            self.page=ident;self.changed=255
                        elif ident=='record':
                            self.recording=not self.recording
                            for key in list(held):
                                if key.startswith('step-'): del held[key]
                        elif ident.startswith('step-'):
                            s=int(ident.split('-')[1])-1
                            if 'shift' in held and 'track' in held:
                                if s<3:self.command(5,track=s)
                                held[ident]['edited']=True;held[ident]['selection']=True
                            elif not self.recording or 'track' in held:
                                if s<3:self.selected=s
                                held[ident]['edited']=True;held[ident]['selection']=True
                    else:
                        h=held.pop(ident,None)
                        if h and self.recording and ident.startswith('step-') and not h['edited'] and now-h['time']<.5:
                            self.command(3,track=h['track'],step=int(ident.split('-')[1])-1)
                elif event['type']=='encoder' and ident=='encoder-level':
                    self.command(6,value=1 if event['delta']>0 else 0)
                elif event['type']=='encoder' and ident.startswith('encoder-') and ident[-1] in 'abcdefgh':
                    c='abcdefgh'.index(ident[-1]);delta=1 if event['delta']>0 else 0
                    if self.page=='trigger' and c>=4:return self.snapshot(session)
                    steps=[(k,h) for k,h in held.items() if k.startswith('step-') and not h.get('selection',False)] if self.recording else []
                    # A selection/mute chord must never turn into a lock gesture.
                    if 'track' in held: steps=[]
                    if steps:
                        for k,h in steps:
                            h['edited']=True;self.command(8 if self.page=='trigger' else 4,track=h['track'],step=int(k.split('-')[1])-1,control=c,value=delta)
                    else:self.command(7 if self.page=='trigger' else 2,track=self.selected,control=c,value=delta)
                    self.changed=c;self.changed_until=now+2
            return self.snapshot(session)

    def snapshot(self,session):
        s=self.state();held=session['held']
        steps=[(k,h) for k,h in held.items() if k.startswith('step-') and not h.get('selection',False) and self.recording and 'track' not in held]
        k,h=steps[-1] if steps else (None,None)
        edit=int(k.split('-')[1])-1 if k else -1
        view=h['track'] if h else self.selected
        track=s['tracks'][view]
        for item in s['tracks']:
            item['sourceBase']=item['base'];item['sourceControls']=item['controls']
            if self.page=='trigger':
                item['controls']=['ROOT','VEL','LEN','COND'];item['base']=item['triggerBase']
                for step in item['steps']:step['sourceLocks']=step['locks'];step['locks']=step['triggerLocks']
        stored=track['steps'][edit]['locks'] if edit>=0 else {}
        effective=[stored.get(str(c),v) for c,v in enumerate(track['base'])]
        playing=s['transport']=='playing'
        s.update(page=self.page,selectedTrack=self.selected,viewTrack=view,editStep=edit,editValues=effective,recording=self.recording,lockEnabled=True,audio=True,trackHits=[playing and t['steps'][max(s['playhead'],0)]['trig'] and not t['muted'] for t in s['tracks']])
        s['display']=dict(v=3,connected=True,track=view+1,machineId=[32,33,128][view],playing=playing,selectedParameter=self.changed if time.monotonic()<self.changed_until else 255,selectedValue=effective[self.changed] if self.changed<8 else 0,editStep=edit if edit>=0 else 255,locksEnabled=True,lockMask=sum(1<<int(c) for c in stored),bpmTenths=s['tempo']*10,base=track['base']+[0]*(8-len(track['base'])),stored=[stored.get(str(c),255) for c in range(8)],effective=effective+[0]*(8-len(effective)),levels=[255]*3,loopBar=1 if self.page=='trigger' else 0)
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
