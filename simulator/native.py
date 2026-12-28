#!/usr/bin/env python3
"""Native-core/AudioQueue host with the existing loopback panel HTTP adapter."""
import argparse
import ctypes as C
import json
import math
import os
import sys
import pathlib
import threading
import time
from http.server import ThreadingHTTPServer
from bridge import Handler
from storage import PatternFiles
from projects import Projects

ROOT = pathlib.Path(__file__).resolve().parent.parent

MACHINES = json.loads((ROOT / "firmware/machines.json").read_text())

def filter_cutoff_hz(encoded):
    """Absolute nominal cutoff before envelope/resonance compensation."""
    return round(20*math.exp2(max(0,min(127,encoded))*math.log2(14700/20)/127))

class StepSnapshot(C.Structure):
    _fields_ = [('sound',C.c_int16), ('trig', C.c_int8), ('unused',C.c_int8), ('source_locks', C.c_int8*8), ('trigger_locks', C.c_int8*8), ('filter_locks',C.c_int8*8), ('resonator_locks',C.c_int8*8), ('amp_locks',C.c_int8*8), ('extra_locks',(C.c_int8*8)*4), ('lock_fine',(C.c_int8*8)*8)]
class TrackSnapshot(C.Structure):
    _fields_ = [('muted', C.c_int), ('machine', C.c_int), ('source_base', C.c_int*8), ('source_fine', C.c_int8*8), ('page_fine',(C.c_int8*8)*7), ('trigger_base', C.c_int*8), ('filter_base',C.c_int*8), ('resonator_base',C.c_int*8), ('amp_base',C.c_int*8), ('extra_base',(C.c_int*8)*4), ('steps', StepSnapshot*64)]
class Timing(C.Structure):
    _fields_ = [(name,C.c_int) for name in ('per_track','length','speed','change','reset','swing')]+[('track_length',C.c_int*16),('track_speed',C.c_int*16)]
class InstrumentSnapshot(C.Structure):
    _fields_ = [('playing', C.c_int), ('step', C.c_int), ('tempo', C.c_int), ('tracks', TrackSnapshot*16), ('master_base',(C.c_int*8)*4), ('master_locks',((C.c_int8*8)*4)*64), ('master_fine',(C.c_int8*8)*4), ('master_lock_fine',((C.c_int8*8)*4)*64), ('pattern_name',C.c_int*33), ('accent_amount',C.c_int), ('accent',C.c_uint64*18), ('slide',C.c_uint64*18), ('pattern',C.c_int), ('queued',C.c_int), ('timing',Timing), ('track_step',C.c_int*16)]
class ControlView(C.Structure):
    _fields_ = [(name, C.c_int) for name in ('recording','selected','view','edit_step','page','changed','folder','cursor','family','column','window','pending','seq_mode','seq_sel','seq_live','seq_pick','seq_folder','seq_item','seq_column','seq_value0','seq_value1','seq_value2','seq_value3','toast','toast_age','win_scope','win_track','win_cursor','win_level','win_steps','win_own','win_age')+tuple(f'win_v{i}' for i in range(16))+('pick_flash','boot_ms','set_screen','set_cursor','set_first','set_confirm','set_ok','set_picker','set_boot')+tuple(f'name{i}' for i in range(12))+('name_spin','name_spin_age','name_scramble_age','set_display','set_saver','set_leds','set_colours','slide_dir','slide_age','slide_screen','slide_cursor','slide_first','mute_mode','name_title','browse_mode','projects','list_cursor','list_first','list_count')+tuple(f'row_flags{i}' for i in range(5))+tuple(f'row_text{i}' for i in range(60))+('list_kind','grid_page','grid_pages')]
BUTTONS = {name:i for i,name in enumerate(('play','stop','record','track','shift','source','trigger'))}
BUTTONS.update({name:23+i for i,name in enumerate(('yes','no','up','down','left','right'))})
BUTTONS['setting']=29
BUTTONS['filter']=30
BUTTONS['amp']=31
BUTTONS['fx']=32
BUTTONS['mod']=33
BUTTONS['perform']=42
BUTTONS['fill']=43
BUTTONS['pattern']=44
BUTTONS['encoder-level-push']=45
BUTTONS.update({f'encoder-{c}-push':34+i for i,c in enumerate('abcdefgh')})
BUTTONS.update({f'step-{i+1}':7+i for i in range(16)})

class Application:
    def __init__(self, audio=True, data_dir=None):
        self.lib = C.CDLL(os.environ.get('MD_LIVE_LIBRARY',str(ROOT / ('firmware/build/live/libmd_live.dylib' if sys.platform=='darwin' else 'firmware/build/wsl/libmd_live.so'))))
        lib = self.lib
        lib.md_live_create.restype = C.c_void_p
        lib.md_live_start.argtypes = [C.c_void_p]
        lib.md_live_input.argtypes = [C.c_void_p] + [C.c_int]*5
        lib.md_live_snapshot.argtypes = [C.c_void_p,C.POINTER(InstrumentSnapshot)]
        lib.md_live_frames.argtypes = [C.c_void_p];lib.md_live_frames.restype=C.c_ulonglong
        lib.md_live_destroy.argtypes = [C.c_void_p]
        self.handle = lib.md_live_create()
        if not self.handle: raise RuntimeError('Native core initialization failed')
        lib.md_live_render_test.argtypes=[C.c_void_p,C.POINTER(C.c_float),C.c_uint]
        self.lock = threading.Lock()
        self.sessions = {}
        lib.md_live_release.argtypes=[C.c_void_p,C.c_int]
        lib.md_live_button.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_double]
        lib.md_live_encoder.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_double]
        lib.md_live_view.argtypes=[C.c_void_p,C.c_int,C.c_double,C.POINTER(ControlView)]
        lib.md_live_pattern_begin.argtypes=[C.c_void_p,C.c_char_p,C.c_int,C.c_int,C.c_int]
        lib.md_live_pattern_poll.argtypes=[C.c_void_p];lib.md_live_pattern_poll.restype=C.c_char_p
        lib.md_live_pattern_valid.argtypes=[C.c_char_p]
        lib.md_live_storage_prepare.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_char_p];lib.md_live_storage_prepare.restype=C.c_char_p
        lib.md_live_storage_saved.argtypes=[C.c_void_p,C.c_int,C.c_char_p]
        lib.md_live_storage_request.argtypes=[C.c_void_p,C.POINTER(C.c_int),C.POINTER(C.c_int),C.c_char_p]
        for name,args,result in (('captured',[],C.c_int),('factory',[C.c_int],C.c_char_p),('working',[C.c_int],C.c_char_p),('put',[C.c_int,C.c_char_p,C.c_int],C.c_int),('put_factory',[C.c_int],None),('select',[C.c_int],C.c_int),('cancel_change',[],C.c_int),('change_poll',[],C.c_char_p),('left',[],C.c_int),('current',[],C.c_int),('catalogue',[C.c_int,C.c_int,C.c_int],None),('project_slot',[C.c_int,C.c_char_p,C.c_int],None),('preset_slot',[C.c_int,C.c_char_p],None),('preset_make',[C.c_char_p,C.c_int,C.c_char_p],C.c_char_p),('preset_apply',[C.c_char_p,C.c_int,C.c_char_p],C.c_char_p)):
            call=getattr(lib,'md_live_'+name);call.argtypes=[C.c_void_p]+args;call.restype=result
        lib.md_live_preset_valid.argtypes=[C.c_char_p]
        lib.md_live_storage_notice.argtypes=[C.c_void_p,C.c_int,C.c_int]
        lib.md_live_boot.argtypes=[C.c_void_p,C.c_double]
        self.audio=False
        self.pending_pattern=False
        self.files=None
        self.stop_storage=threading.Event()
        self.storage_thread=None
        self.projects=None
        self.storage_error=None
        try:
            self.files=PatternFiles(data_dir) if data_dir is not None else None
            if self.files:
                self.projects=Projects(self,self.files)
            err=lib.md_live_start(self.handle) if audio else 0
            if audio:lib.md_live_boot(self.handle,time.monotonic()) # ELECTRUM boot animation on the panel
            if err:raise RuntimeError(f'Audio output initialization failed: OSStatus {err}')
            self.audio=audio
            if audio and self.files:
                self.storage_thread=threading.Thread(target=self._storage_loop,daemon=True)
                self.storage_thread.start()
        except Exception:
            if self.files:self.files.close()
            lib.md_live_destroy(self.handle)
            raise

    def valid_pattern(self, payload):
        return isinstance(payload,bytes) and b"\0" not in payload and len(payload)<=1024*1024 and bool(self.lib.md_live_pattern_valid(payload))

    def pattern_transfer(self, payload=None, part=0, track=0, expects=-1):
        # Called under the control-owner lock. Commands before this transfer are
        # included; later commands cannot mutate its completed capture.
        if self.pending_pattern:
            if not self.lib.md_live_pattern_poll(self.handle):
                raise TimeoutError('Pattern transfer still pending; not replayed')
            self.pending_pattern=False
        if payload is not None and not self.valid_pattern(payload):
            raise ValueError("Invalid pattern")
        if not self.lib.md_live_pattern_begin(self.handle,payload,part,track,expects):
            raise ValueError('Invalid pattern or transfer queue full')
        self.pending_pattern=True
        until=time.monotonic()+2
        while True:
            if not self.audio:self.lib.md_live_render_test(self.handle,(C.c_float*2)(),0)
            result=self.lib.md_live_pattern_poll(self.handle)
            if result:
                self.pending_pattern=False
                if expects>=0 and self.lib.md_live_captured(self.handle)!=expects:raise ValueError('The pattern changed meanwhile')
                return result
            if time.monotonic()>=until:
                raise TimeoutError('Pattern transfer pending; not replayed')
            time.sleep(.001)

    # ---- What Projects needs from the core. Called under the control-owner lock.
    def flush(self):
        if not self.audio:self.lib.md_live_render_test(self.handle,(C.c_float*2)(),0)
        else:time.sleep(.001)
    def wait(self, done, what):
        until=time.monotonic()+2
        while True:
            self.flush();result=done()
            if result:return result
            if time.monotonic()>=until:raise TimeoutError(what)
    def look(self):data=InstrumentSnapshot();self.lib.md_live_snapshot(self.handle,C.byref(data));return data
    def capture(self):payload=self.pattern_transfer();return self.lib.md_live_captured(self.handle),payload
    def replace(self, payload):self.pattern_transfer(payload)
    def current(self):return self.lib.md_live_current(self.handle)
    def global_mutes(self):return sum((track.muted&1)<<t for t,track in enumerate(self.look().tracks))
    def factory(self, n):return self.lib.md_live_factory(self.handle,n)
    def put_factory(self, n):self.lib.md_live_put_factory(self.handle,n)
    def put(self, n, payload, both):
        if not self.lib.md_live_put(self.handle,n,payload,both):raise ValueError('Invalid pattern')
        return self.lib.md_live_working(self.handle,n)
    def saved(self, n, payload):self.lib.md_live_storage_saved(self.handle,n,payload)
    def preset_valid(self, payload):return b'\0' not in payload and bool(self.lib.md_live_preset_valid(payload))
    def stop(self):
        self.lib.md_live_cancel_change(self.handle);self.command(1)
        self.wait(lambda:not self.look().playing,'Transport did not stop')
        self.lib.md_live_change_poll(self.handle) # belongs to the project that is left
    def start_on(self, n, mutes):
        """The first pattern of a project just loaded. What the instrument held before is dropped."""
        if not self.lib.md_live_select(self.handle,n):raise ValueError('Pattern change refused')
        self.wait(lambda:self.lib.md_live_change_poll(self.handle),'Pattern change pending')
        difference=self.global_mutes()^mutes
        if difference:self.command(10,value=difference);self.wait(lambda:self.global_mutes()==mutes,'Mutes pending')
    def collect(self):
        """After a pattern change: keep the last edits of the pattern that was left."""
        payload=self.lib.md_live_change_poll(self.handle)
        if payload and self.projects:self.projects.note(self.lib.md_live_left(self.handle),payload)
    def select_pattern(self, n):
        self.collect()
        # Withdraw a waiting change first; if it just happened, its result has to be collected before the next.
        self.lib.md_live_cancel_change(self.handle)
        def change():
            self.collect()
            return self.current()==n or self.lib.md_live_select(self.handle,n)
        if not change():self.wait(change,'Pattern change pending')
    def publish(self, project, changed, slots, presets, count):
        """presets: their names, or None when the panel already has them."""
        for n in range(128):self.lib.md_live_project_slot(self.handle,n,slots[n][0].encode() if n in slots else b'',slots[n][1] if n in slots else 0)
        for n,name in enumerate(presets or ()):self.lib.md_live_preset_slot(self.handle,n,name.encode())
        self.lib.md_live_catalogue(self.handle,project,changed,count)

    def save_working(self):
        if self.projects:self.projects.checkpoint()

    def _storage_loop(self):
        while not self.stop_storage.wait(.5):
            with self.lock:
                try:self.save_working();self.storage_error=None
                except (OSError,ValueError,TimeoutError) as exc:self.storage_error=str(exc)

    def storage_action(self, action, track=0, slot=0, number=0, name=''):
        notice=lambda code:self.lib.md_live_storage_notice(self.handle,slot,code)
        if action>=23:
            if not self.projects:raise ValueError('No storage directory configured')
            return self.project_action(action,track,number,name,notice)
        n,current=self.capture()
        target=self.lib.md_live_storage_prepare(self.handle,n,action,current)
        if not target:return notice(3) # no saved baseline
        if action==1:code=1 # Temporary save: C++ owns the restore point, never written.
        elif action in (3,4,5):
            if not self.projects:raise ValueError('No storage directory configured')
            code=self.projects.save_pattern(n,target)
        else:
            part={2:0,6:0,7:1,8:2,9:3,10:4,11:5,12:6,13:7,14:8,15:9,16:10,17:11,18:12,19:13,20:14,21:15,22:16}[action]
            self.pattern_transfer(target,part,track,n)
            code=2
        self.save_working()
        self.storage_error=None
        notice(code)

    def project_action(self, action, track, number, name, notice):
        p=self.projects;code=None
        if action==23:self.select_pattern(number)
        elif action==24:code=p.save()
        elif action==25:code=p.save(number,name)
        elif action==26:code=p.load(number)
        elif action==27:code=p.new(number,name)
        elif action==28:code=p.rename(name)
        elif action==29:code=p.protect()
        elif action==30:code=p.delete(number)
        elif action==31:
            preset=self.lib.md_live_preset_make(self.handle,self.capture()[1],track,name.encode())
            if not preset:raise ValueError('Preset could not be made')
            code=p.save_preset(preset)
        elif action==32:
            n,current=self.capture()
            target=self.lib.md_live_preset_apply(self.handle,current,track,p.presets[number])
            if not target:raise ValueError('Preset could not be loaded')
            self.pattern_transfer(target,5,track,n);code=19
        elif action==33:code=p.delete_preset(number)
        else:raise ValueError('Unknown storage action')
        p.publish()
        self.storage_error=None
        if code is not None:notice(code)

    def command(self, kind, track=0, step=0, control=0, value=0):
        if not self.lib.md_live_input(self.handle,kind,track,step,control,value):
            raise ValueError('Native command queue full or invalid command; input cancelled')

    def state(self):
        data=InstrumentSnapshot();self.lib.md_live_snapshot(self.handle,C.byref(data))
        tracks=[]
        for t,track in enumerate(data.tracks):
            tracks.append(dict(machine=MACHINES[track.machine]['name'],controls=MACHINES[track.machine]['controls'],machineIndex=track.machine,base=list(track.source_base),triggerBase=list(track.trigger_base),filterBase=list(track.filter_base),resonatorBase=list(track.resonator_base),ampBase=list(track.amp_base),extraBase=[list(p) for p in track.extra_base],muted=bool(track.muted),globalMuted=bool(track.muted&1),patternMuted=bool(track.muted&2),steps=[dict(trig=bool(step.trig),extraLocks=[{str(c):v for c,v in enumerate(p) if v>=0} for p in step.extra_locks],locks={str(c):v for c,v in enumerate(step.source_locks) if v>=0},triggerLocks={str(c):v for c,v in enumerate(step.trigger_locks) if v>=0},filterLocks={str(c):v for c,v in enumerate(step.filter_locks) if v>=0},ampLocks={str(c):v for c,v in enumerate(step.amp_locks) if v>=0},resonatorLocks={str(c):v for c,v in enumerate(step.resonator_locks) if v>=0}) for step in track.steps]))
        return dict(patternName=''.join(chr(v) for v in data.pattern_name if v),masterBase=[list(p) for p in data.master_base],masterLocks=[[{str(c):v for c,v in enumerate(p) if v>=0} for p in step] for step in data.master_locks],tracks=tracks,transport='playing' if data.playing else 'stopped',playhead=data.step,pattern=data.pattern,queued=data.queued,tempo=data.tempo)

    def call(self,sid,op='snapshot',event=None):
        with self.lock:
            if op in ('test_states','test_save','test_load'):
                if not self.files:raise ValueError('Storage is not configured')
                if op=='test_states':
                    entries=[]
                    for slot in range(8):
                        payload=self.files.load(f'test-{slot+1}',self.valid_pattern)
                        entries.append(json.loads(payload)['name'] if payload else None)
                    return dict(slots=entries)
                slot=event.get('slot')
                if type(slot) is not int or not 0<=slot<8:raise ValueError('Invalid test slot')
                kind=f'test-{slot+1}'
                if op=='test_save':self.files.save(kind,self.pattern_transfer(),self.valid_pattern)
                else:
                    payload=self.files.load(kind,self.valid_pattern)
                    if payload is None:raise ValueError('Empty test slot')
                    self.pattern_transfer(payload);self.save_working()
                return dict(ok=True)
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
                if self.projects and event.get('down') and self.view(slot).page==17: # SETTINGS asks about unsaved changes
                    try:self.save_working()
                    except (OSError,ValueError,TimeoutError) as exc:self.storage_error=str(exc)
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
            self.collect()
            track,number,name=C.c_int(),C.c_int(),C.create_string_buffer(13)
            action=self.lib.md_live_storage_request(self.handle,C.byref(track),C.byref(number),name)
            if action:
                try:self.storage_action(action,track.value,slot,number.value,name.value.decode())
                except (OSError,ValueError,TimeoutError) as exc:
                    self.storage_error=str(exc)
                    self.lib.md_live_storage_notice(self.handle,slot,4)
            return self.snapshot(session)

    def view(self,slot):ui=ControlView();self.lib.md_live_view(self.handle,slot,time.monotonic(),C.byref(ui));return ui

    def snapshot(self,session):
        s=self.state();ui=self.view(session['slot'])
        track_hits=[s['transport']=='playing' and t['steps'][max(s['playhead'],0)]['trig'] and not t['muted'] for t in s['tracks']]
        edit=ui.edit_step;view=ui.view;page={0:'source',1:'trigger',2:'picker',3:'filter',4:'resonator',5:'amp',6:'fx',7:'lfo1',8:'lfo2',9:'mixer1',10:'mixer2',11:'master',12:'compressor',13:'delay',14:'reverb',15:'seq',16:'boot',17:'settings',18:'presets'}[ui.page]
        track=s['tracks'][view]
        for item in s['tracks']:
            item['sourceBase']=item['base'];item['sourceControls']=item['controls']
            if page=='trigger':
                item['controls']=['ROOT','VEL','LEN','COND','RTRG','RATE','MICR','GATE'];item['base']=item['triggerBase']
                for step in item['steps']:step['sourceLocks']=step['locks'];step['locks']=step['triggerLocks']
            if page in ('filter','resonator','amp'):
                item['controls']=['ATTACK','DECAY','DELAY','DRIVE','BASE','WIDTH','RES','ENV'] if page=='filter' else ['ATTACK','DECAY','CURVE','TYPE','AMF','AMD','PAN','VOLUME'] if page=='amp' else ['TUNE','MIX','EXCITE','DECAY','TYPE','TONE','STRCT','POS']
                order=[4,5,3,7,0,1,2,6] if page=='filter' else [0,1,3,2,4,5,6,7] if page=='amp' else [1,3,7,2,0,4,5,6]
                canonical=item['filterBase' if page=='filter' else 'ampBase' if page=='amp' else 'resonatorBase']
                item['base']=[canonical[c] for c in order]
                for step in item['steps']:
                    step['sourceLocks']=step['locks']
                    canonical=step['filterLocks' if page=='filter' else 'ampLocks' if page=='amp' else 'resonatorLocks']
                    step['locks']={str(i):canonical[str(c)] for i,c in enumerate(order) if str(c) in canonical}
        if page in ('fx','lfo1','lfo2'):
            index={'fx':0,'lfo1':1,'lfo2':2}[page]
            labels=['DRIVE','BIAS','TONE','TYPE','DELAY','REVERB','SRR','BITS'] if page=='fx' else ['SPD','MULT','FADE','DEST','WAVE','SPH','MODE','DEP']
            for item in s['tracks']:
                order=[1,2,5,6,3,4,0,7] if page=='fx' else list(range(8))
                item['base']=[item['extraBase'][index][c] for c in order];item['controls']=labels
                for step in item['steps']:step['locks']={str(i):step['extraLocks'][index][str(c)] for i,c in enumerate(order) if str(c) in step['extraLocks'][index]}
        if page in ('mixer1','mixer2'):
            first=8 if page=='mixer2' else 0
            # All eight controls address independent tracks, independent of selection.
            track=dict(track,base=[s['tracks'][t]['extraBase'][3][0] for t in range(first,first+8)],controls=[f'TRK{t+1}' for t in range(first,first+8)],steps=[dict(trig=False,locks={str(i):s['tracks'][first+i]['steps'][step]['extraLocks'][3]['0'] for i in range(8) if '0' in s['tracks'][first+i]['steps'][step]['extraLocks'][3]}) for step in range(16)])
            s['tracks'][view]=track
        if page in ('master','compressor','delay','reverb'):
            index={'master':0,'compressor':1,'delay':2,'reverb':3}[page]
            labels={0:['VOL','DRIVE'],1:['THR','ATK','REL','MUP','RAT','SCS','SCF','MIX'],2:['TIME','PING','WIDTH','FDBK','HPF','LPF','REV','VOL'],3:['PRE','DEC','FREQ','GAIN','HPF','LPF','WIDTH','VOL']}[index]
            track=dict(track,base=s['masterBase'][index][:len(labels)],controls=labels,steps=[dict(trig=False,locks=step[index]) for step in s['masterLocks']]);s['tracks'][view]=track
        stored=track['steps'][edit]['locks'] if edit>=0 else {}
        effective=[stored.get(str(c),v) for c,v in enumerate(track['base'])]
        playing=s['transport']=='playing'
        s.update(storageError=self.storage_error,page=page,selectedTrack=ui.selected,viewTrack=view,editStep=edit,editValues=effective,recording=bool(ui.recording),lockEnabled=True,audio=True,trackHits=track_hits)
        s['display']=dict(v=6,patternName=s['patternName'],viewId=ui.page,windowId=ui.window,muteMode=ui.mute_mode,muteMask=sum(1<<i for i,t in enumerate(s['tracks']) if t['patternMuted' if ui.mute_mode else 'globalMuted']),otherMuteMask=sum(1<<i for i,t in enumerate(s['tracks']) if t['globalMuted' if ui.mute_mode else 'patternMuted']),pendingMuteMask=ui.pending,pickerFolder=ui.folder,pickerCursor=MACHINES[ui.cursor]['id'],pickerFamily=MACHINES[ui.family]['id'],pickerColumn=ui.column,pickerFlash=ui.pick_flash,bootMs=ui.boot_ms,setScreen=ui.set_screen,setCursor=ui.set_cursor,setFirst=ui.set_first,setConfirm=ui.set_confirm,setOk=ui.set_ok,setPicker=ui.set_picker,setBoot=ui.set_boot,name=''.join(chr(getattr(ui,f'name{i}') or 32) for i in range(12)),nameSpin=ui.name_spin,nameSpinAge=ui.name_spin_age,nameScrambleAge=ui.name_scramble_age,setDisplay=ui.set_display,setSaver=ui.set_saver,setLeds=ui.set_leds,setColours=ui.set_colours,slideDir=ui.slide_dir,slideAge=ui.slide_age,slideScreen=ui.slide_screen,slideCursor=ui.slide_cursor,slideFirst=ui.slide_first,connected=True,track=view+1,machineId=MACHINES[track['machineIndex']]['id'],playing=playing,selectedParameter=ui.changed,selectedValue=effective[ui.changed] if ui.changed<len(effective) else 0,editStep=edit if edit>=0 else 255,locksEnabled=True,lockMask=sum(1<<int(c) for c in stored),bpmTenths=s['tempo']*10,base=track['base']+[0]*(8-len(track['base'])),stored=[stored.get(str(c),255) for c in range(8)],effective=effective+[0]*(8-len(effective)),levels=[s['tracks'][view]['ampBase'][7],s['tracks'][view]['extraBase'][0][3],s['tracks'][view]['extraBase'][0][4]],loopBar=255,seqMode=ui.seq_mode,seqSel=ui.seq_sel,seqLive=ui.seq_live,seqPick=ui.seq_pick,seqPickFolder=ui.seq_folder,seqPickItem=ui.seq_item,seqPickColumn=ui.seq_column,seqValues=[ui.seq_value0,ui.seq_value1,ui.seq_value2,ui.seq_value3],toast=ui.toast,toastAge=ui.toast_age,winScope=ui.win_scope,winTrack=ui.win_track,winCursor=ui.win_cursor,winLevel=ui.win_level,winSteps=ui.win_steps,winOwn=ui.win_own,winAge=ui.win_age,winValues=[getattr(ui,f'win_v{i}') for i in range(16)],nameTitle=ui.name_title,browseMode=ui.browse_mode,projects=ui.projects,listCursor=ui.list_cursor,listFirst=ui.list_first,listCount=ui.list_count,rowFlags=[getattr(ui,f'row_flags{i}') for i in range(5)],rowText=[''.join(chr(getattr(ui,f'row_text{r*12+i}') or 32) for i in range(12)) for r in range(5)])
        if page=='amp':
            encoded=effective[4]
            hz=s['tempo']/120*2**encoded if encoded<9 else .25*12000**((encoded-9)/118)
            division=2<<encoded if encoded<9 else 0
            # Storage tags are not dial positions. Project frequency onto one
            # logarithmic sweep, identically for free and tempo-snapped edits.
            low=s['tempo']/120
            dial=round(127*max(0,min(1,math.log(max(hz,low)/low)/math.log(3000/low))))
            s['display']['effective']=s['display']['effective'][:]
            s['display']['effective'][4]=dial
            if ui.changed==4:s['display']['selectedValue']=dial
            s['display']['filterHz']=[int(hz) if hz<10 else round(hz),division]
            s['display']['pickerFolder']=round(hz*100)%100
        if page=='filter':
            base,width=effective[4:6]
            s['display']['filterHz']=[65535 if base==0 else filter_cutoff_hz(base),65535 if base+width>=127 else filter_cutoff_hz(base+width)]
        if self.storage_error and not ui.window:
            s['display']['windowId']=3;s['display']['pendingMuteMask']=4
        return dict(v=1,ack=session['last'],snapshot=s)

    def close(self):
        self.stop_storage.set()
        if self.storage_thread:self.storage_thread.join()
        try:
            with self.lock:self.save_working()
        finally:
            if self.files:self.files.close()
            self.lib.md_live_destroy(self.handle)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--port',type=int,default=8766);parser.add_argument('--data-dir',type=pathlib.Path,default=ROOT/'firmware/state');args=parser.parse_args()
    server=ThreadingHTTPServer(('127.0.0.1',args.port),Handler)
    app=Application(data_dir=args.data_dir);server.application=app
    server.input_ids=set(['play','stop','record','track','shift','perform','setting','source','pattern','swing','trigger','filter','amp','fx','mod','yes','no','up','down','left','right']+[f'step-{i}' for i in range(1,17)]+[f'encoder-{c}{s}' for c in 'abcdefgh' for s in ('','-push')]+['encoder-level','encoder-level-push'])
    print(f'Native audio live: http://127.0.0.1:{args.port}/simulator/',flush=True)
    try:server.serve_forever()
    except KeyboardInterrupt:pass
    finally:server.server_close();app.close()
if __name__=='__main__':main()
