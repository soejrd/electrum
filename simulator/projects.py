"""Projects and presets on disk for the desktop emulator. Pattern rules and formats stay in the C++ core.

project-NNN   one saved project: name, protection, global mutes and 128 patterns (null = an empty pattern as in a new project)
work          the loaded project, the playing pattern and the global mutes now, plus the token that names this working state
work-T-NNN    a pattern of working state T that differs from its saved copy; files of other tokens are leftovers
projects      names and protection of the used slots, so that listing them does not read every project
presets       the preset library
"""
import json

PATTERNS=128
SLOTS=128
PRESETS=2048
FIRST_EMPTY=16 # bank A of a new project holds the beats
FIRST_NAME='PROJECT 1'
# Panel messages (toast numbers of simulator/display/source.h, or 1 saved, 2 reloaded, 3 nothing saved)
SAVED,LOADED,PROTECTED_SLOT,DELETED,LOCKED,UNLOCKED=1,19,20,23,24,25

def dump(value):return json.dumps(value,separators=(',',':')).encode()

class Projects:
    def __init__(self, core, files):
        """core: the native calls of Application; files: PatternFiles."""
        self.core=core;self.files=files
        self.blank={}
        self.saved=[None]*PATTERNS;self.working=[None]*PATTERNS # None: an empty pattern
        self.unwritten=set()
        self.manifest=None
        self.saved_mutes=0
        self.listed=None # the preset list the panel has
        self.index=self._load('projects',self._index_valid) or {}
        for slot in list(self.index):
            if not files.exists(self._kind(int(slot))):del self.index[slot]
        for kind in files.kinds('project-'): # the list was not written after the project was
            slot=int(kind[-3:])-1
            if str(slot) not in self.index:
                project=self._read(slot);self.index[str(slot)]=dict(name=project['name'],protected=project['protected'])
        library=self._load('presets',self._presets_valid)
        self.presets=[dump(p) for p in library['presets']] if library else []
        work=self._load('work',self._work_valid)
        if work:
            self.slot,self.token=work['slot'],work['token']
            self._install(self._read(self.slot),current=work['current'],mutes=work['global_mutes'],overlays=True)
            self.manifest=work
        else:self._first_start()
        self._sweep()
        self.publish()

    # ---- formats
    @staticmethod
    def _kind(slot):return f'project-{slot+1:03d}'
    def _load(self, kind, valid):
        payload=self.files.load(kind,valid)
        return None if payload is None else json.loads(payload)
    @staticmethod
    def _json(payload):
        try:return json.loads(payload)
        except (ValueError,RecursionError):return None
    @staticmethod
    def _name_valid(name):return isinstance(name,str) and 0<len(name)<=12 and all(' '<=c<='~' for c in name)
    def _index_valid(self, payload):
        v=self._json(payload)
        return isinstance(v,dict) and all(k.isdigit() and int(k)<SLOTS and isinstance(e,dict) and self._name_valid(e.get('name')) and type(e.get('protected')) is bool for k,e in v.items())
    def _work_valid(self, payload):
        v=self._json(payload)
        return isinstance(v,dict) and v.get('work_schema')==1 and all(type(v.get(k)) is int and 0<=v[k]<limit for k,limit in (('slot',SLOTS),('token',2**53),('current',PATTERNS),('global_mutes',65536)))
    def _presets_valid(self, payload):
        v=self._json(payload)
        return isinstance(v,dict) and v.get('preset_schema')==1 and isinstance(v.get('presets'),list) and len(v['presets'])<=PRESETS and all(self.core.preset_valid(dump(p)) for p in v['presets'])
    def _project_valid(self, payload):
        v=self._json(payload)
        return isinstance(v,dict) and v.get('project_schema')==1 and self._name_valid(v.get('name')) and type(v.get('protected')) is bool and type(v.get('global_mutes')) is int and 0<=v['global_mutes']<65536 and isinstance(v.get('patterns'),list) and len(v['patterns'])==PATTERNS and all(p is None or self.core.valid_pattern(dump(p)) for p in v['patterns'])
    def _read(self, slot):
        project=self._load(self._kind(slot),self._project_valid)
        if project is None:raise ValueError('Project file is missing')
        return project
    def _write(self, slot, patterns, name, protected, mutes=0):
        body=b'{"project_schema":1,"name":'+json.dumps(name).encode()+b',"protected":'+(b'true' if protected else b'false')+b',"global_mutes":'+str(mutes).encode()+b',"patterns":['+b','.join(p.strip() if p else b'null' for p in patterns)+b']}'
        self.files.save(self._kind(slot),body,self._project_valid)
        entry=dict(name=name,protected=protected)
        if self.index.get(str(slot))!=entry:
            index={**self.index,str(slot):entry}
            self.files.save('projects',dump(index),self._index_valid);self.index=index

    # ---- patterns in memory
    def text(self, patterns, n):
        """The JSON of pattern n, also when it is an empty one."""
        if patterns[n] is not None:return patterns[n]
        if n not in self.blank:self.blank[n]=self.core.factory(n)
        return self.blank[n]
    def _short(self, n, payload):return None if n>=FIRST_EMPTY and payload==self.text([None]*PATTERNS,n) else payload
    def edited(self):return [n for n in range(PATTERNS) if self.working[n]!=self.saved[n]]
    @property
    def protected(self):return self.index[str(self.slot)]['protected']
    @property
    def name(self):return self.index[str(self.slot)]['name']

    def _first_start(self):
        """Slot 1 with the beats. A pattern from before there were projects becomes B01; its files stay where they are."""
        saved=self.files.load('saved',self.core.valid_pattern);working=self.files.load('working',self.core.valid_pattern)
        patterns=[self.core.factory(n) if n<FIRST_EMPTY else None for n in range(PATTERNS)]
        old=saved or working;current=0
        if old:current=FIRST_EMPTY;patterns[current]=old
        self.slot,self.token=0,0
        self._write(0,patterns,FIRST_NAME,False)
        self._install(self._read(0),current)
        if old and working:
            self.core.replace(working);self.checkpoint()

    def _install(self, project, current, mutes=None, overlays=False):
        """Make a validated project the loaded one. Playing stops first."""
        self.core.stop()
        for n,pattern in enumerate(project['patterns']):
            if pattern:self.saved[n]=self.working[n]=self._short(n,self.core.put(n,dump(pattern),True))
            else:self.core.put_factory(n);self.saved[n]=self.working[n]=None
        if overlays:
            for n in range(PATTERNS):
                payload=self.files.load(f'work-{self.token}-{n:03d}',self.core.valid_pattern)
                if payload:self.working[n]=self._short(n,self.core.put(n,payload,False))
        self.unwritten.clear()
        self.saved_mutes=project['global_mutes']
        self.core.start_on(current,self.saved_mutes if mutes is None else mutes)
        self.index[str(self.slot)]=dict(name=project['name'],protected=project['protected'])

    def note(self, n, payload):
        """Pattern n now has these contents."""
        payload=self._short(n,payload)
        if payload==self.working[n]:return
        self.working[n]=payload;self.unwritten.add(n)
        self.core.put(n,self.text(self.working,n),False)

    # ---- working state on disk
    def checkpoint(self):
        self.core.collect()
        n,payload=self.core.capture();self.note(n,payload)
        self.core.collect()
        for k in sorted(self.unwritten):
            kind=f'work-{self.token}-{k:03d}'
            if self.working[k]==self.saved[k]:self.files.remove(kind)
            else:self.files.save(kind,self.text(self.working,k),self.core.valid_pattern)
            self.unwritten.discard(k)
        self._write_manifest()
        self.publish()
    def _write_manifest(self):
        work=dict(work_schema=1,slot=self.slot,token=self.token,current=self.core.current(),global_mutes=self.core.global_mutes())
        if work!=self.manifest:self.files.save('work',dump(work),self._work_valid);self.manifest=work
    def _new_working_state(self):
        """The saved project is the working state: later edits get files under a new token."""
        self.token+=1;self.unwritten.clear();self._write_manifest();self._sweep()
    def _sweep(self):
        for kind in self.files.kinds('work-'):
            if not kind.startswith(f'work-{self.token}-'):self.files.remove(kind)

    # ---- actions; each returns a panel message
    def save(self, slot=None, name=None):
        target=self.slot if slot is None else slot
        if self.index.get(str(target),{}).get('protected'):return PROTECTED_SLOT
        self.core.collect();n,payload=self.core.capture();self.note(n,payload)
        mutes=self.core.global_mutes()
        self._write(target,self.working,name or self.name,False,mutes)
        # Only after the project is safely on disk.
        for n in self.edited():self.core.saved(n,self.text(self.working,n))
        self.saved=list(self.working);self.saved_mutes=mutes;self.slot=target
        self._new_working_state()
        return SAVED
    def save_pattern(self, n, payload):
        if self.protected:return PROTECTED_SLOT
        patterns=list(self.saved);patterns[n]=self._short(n,payload)
        self._write(self.slot,patterns,self.name,False,self.saved_mutes)
        self.core.saved(n,payload);self.saved=patterns;self.unwritten.add(n)
        return SAVED
    def load(self, slot):
        project=self._read(slot)
        self.slot=slot;self._install(project,0);self._new_working_state()
        return LOADED
    def new(self, slot, name):
        if self.files.exists(self._kind(slot)):raise ValueError('Project slot is in use')
        self._write(slot,[self.core.factory(n) if n<FIRST_EMPTY else None for n in range(PATTERNS)],name,False)
        return self.load(slot)
    def rename(self, name):
        if self.protected:return PROTECTED_SLOT
        self._write(self.slot,self.saved,name,False,self.saved_mutes)
        return 13 # RENAMED
    def protect(self):
        self._write(self.slot,self.saved,self.name,not self.protected,self.saved_mutes)
        return LOCKED if self.protected else UNLOCKED
    def delete(self, slot):
        if slot==self.slot or self.index.get(str(slot),{}).get('protected'):raise ValueError('Project cannot be deleted')
        index={k:v for k,v in self.index.items() if k!=str(slot)}
        self.files.remove(self._kind(slot))
        self.files.save('projects',dump(index),self._index_valid);self.index=index
        return DELETED
    def _write_presets(self, presets):
        self.files.save('presets',b'{"preset_schema":1,"presets":['+b','.join(presets)+b']}',self._presets_valid);self.presets=presets
    def save_preset(self, preset):
        if len(self.presets)>=PRESETS:raise ValueError('Preset library is full')
        self._write_presets(self.presets+[preset]);return SAVED
    def delete_preset(self, n):
        self._write_presets(self.presets[:n]+self.presets[n+1:]);return DELETED

    def publish(self):
        """Tell the panel what it can list."""
        self.core.publish(self.slot,bool(self.edited()) or self.core.global_mutes()!=self.saved_mutes,{int(k):(v['name'],1|(2 if v['protected'] else 0)) for k,v in self.index.items()},
            None if self.presets is self.listed else [json.loads(p)['name'] for p in self.presets],len(self.presets))
        self.listed=self.presets
