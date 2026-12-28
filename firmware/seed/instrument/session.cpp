#include "session.h"
#include "../../g0/common/beats.h"
#include "../../../simulator/display/metadata.h"
#include <cmath>
#include <cstring>
namespace {
// Switch numbers by position on the panel (g0/diagnosis/screens.c, simulator/manifest.js).
enum { SW_SHIFT=17,SW_TRACK,SW_PATTERN,SW_FILL,SW_PERFORM,SW_TRIGGER,SW_SYNTH,SW_FILTER,SW_FX,SW_MOD,SW_SETTING,
       SW_LEFT=32,SW_DOWN,SW_RIGHT,SW_YES,SW_UP,SW_NO,SW_PLAY=42,SW_STOP,SW_RECORD,SW_PUSH_A,SW_PUSH_DATA=53 };   // from 45 on: the pushes of the encoders A to H and LEVEL / DATA
int button_of(unsigned sw){
    using B=md::Button;
    if(sw>=1&&sw<=16)return int(B::Step0)+int(sw)-1;
    if(sw>=SW_PUSH_A&&sw<SW_PUSH_DATA)return int(B::EncA)+int(sw)-SW_PUSH_A;
    switch(sw){
        case SW_SHIFT:return int(B::Shift);case SW_TRACK:return int(B::Track);case SW_FILL:return int(B::Fill);case SW_PERFORM:return int(B::Perform);
        case SW_TRIGGER:return int(B::Trigger);case SW_SYNTH:return int(B::Source);case SW_FILTER:return int(B::Filter);case SW_FX:return int(B::Fx);case SW_MOD:return int(B::Mod);
        case SW_LEFT:return int(B::Left);case SW_DOWN:return int(B::Down);case SW_RIGHT:return int(B::Right);case SW_YES:return int(B::Yes);case SW_UP:return int(B::Up);case SW_NO:return int(B::No);
        case SW_PLAY:return int(B::Play);case SW_STOP:return int(B::Stop);case SW_RECORD:return int(B::Record);
        case SW_SETTING:return int(B::Setting);
        case SW_PATTERN:return int(B::Pattern);
        case SW_PUSH_DATA:return int(B::Data);
        default:return -1;
    }
}
constexpr const char* own_machines[16]={"TRX_B2","TRX_SD","TRX_CP","TRX_CH","TRX_OH","TRX_CB","TRX_CL","TRX_MA","TRX_RS","TRX_CY","TRX_XT","EFM_BD","EFM_SD","EFM_HH","EFM_XT","PI_MT"};
constexpr int base_velocity=100;
int machine_index(const char* name){for(int i=0;i<md::machine_count;++i)if(!std::strcmp(md::machine_names[i],name))return i;return 0;}
unsigned mutes(const md::InstrumentSnapshot& p,int bit){unsigned mask=0;for(int t=0;t<16;++t)mask|=unsigned(p.tracks[t].muted>>bit&1)<<t;return mask;}   // bit 0 global, 1 pattern
// A value and its hundredths as one number.
using Exact=int;
Exact exact(int whole,int part){return whole*100+part;}
template<class Whole> void split(Exact v,Whole& whole,std::int8_t& part){whole=Whole(v/100);part=std::int8_t(v%100);}
void blank(md::InstrumentSnapshot& p){
    std::memset(&p,0,sizeof p);
    p.step=-1;p.tempo=120;p.accent_amount=4;p.timing=md::default_timing();
    std::fill_n(p.track_step,16,-1);
    for(int g=0;g<md::global_page_count;++g)for(int c=0;c<8;++c){p.master_base[g][c]=md::master_page_defaults[g][c];for(auto& s:p.master_locks)s[g][c]=-1;}
    for(int t=0;t<md::track_count;++t){
        auto& k=p.tracks[t];k.machine=machine_index(own_machines[t]);
        for(int c=0;c<8;++c){
            k.source_base[c]=md::machine_defaults[k.machine][c];k.trigger_base[c]=c==1?base_velocity:md::trigger_defaults[c];
            k.filter_base[c]=md::track_defaults[0][c];k.resonator_base[c]=md::track_defaults[1][c];k.amp_base[c]=md::track_defaults[2][c];
            for(int x=0;x<4;++x)k.extra_base[x][c]=md::track_defaults[3+x][c];
        }
        for(auto& s:k.steps)md::clear_step(s);
    }
}
// A preset: the machine and its sound, without the steps or the TRIGGER page. The level belongs to the kit.
void copy_sound(const md::TrackSnapshot& from,md::TrackSnapshot& to){
    to.machine=from.machine;
    std::copy_n(from.source_base,8,to.source_base);std::copy_n(from.source_fine,8,to.source_fine);std::copy_n(from.filter_base,8,to.filter_base);
    std::copy_n(from.resonator_base,8,to.resonator_base);std::copy_n(from.amp_base,8,to.amp_base);
    for(int x=0;x<3;++x)std::copy_n(from.extra_base[x],8,to.extra_base[x]);
    std::memcpy(to.page_fine,from.page_fine,6*sizeof *to.page_fine);
}
void copy_kit(const md::InstrumentSnapshot& from,md::InstrumentSnapshot& to){
    for(int t=0;t<16;++t){copy_sound(from.tracks[t],to.tracks[t]);std::copy_n(from.tracks[t].extra_base[3],8,to.tracks[t].extra_base[3]);std::copy_n(from.tracks[t].page_fine[6],8,to.tracks[t].page_fine[6]);}
    std::memcpy(to.master_base,from.master_base,sizeof to.master_base);std::memcpy(to.master_fine,from.master_fine,sizeof to.master_fine);
}
void name(md::InstrumentSnapshot& p,unsigned n,const char* text){
    char full[33]={char('A'+n/16),char('0'+(n%16+1)/10),char('0'+(n%16+1)%10),' '};
    std::strncpy(full+4,text,28);
    for(int i=0;i<33;++i)p.pattern_name[i]=static_cast<unsigned char>(full[i]);
}
// Kits that are always there. The 808 has its voices where the beats expect theirs, then the congas and toms.
constexpr const char* kit_808[16]={"808_BD","808_SD","808_CP","808_CH","808_OH","808_CB","808_CL","808_MA","808_RS","808_CY","808_LT","808_MT","808_HT","808_LC","808_MC","808_HC"};
constexpr struct { const char* title;const char* const* machines; } factory_kits[]={{"TRX",own_machines},{"808",kit_808}};
constexpr unsigned factory_kit_count=sizeof factory_kits/sizeof *factory_kits;
template<std::size_t n> void set_title(char (&to)[n],const char* from){std::memset(to,0,n);for(int i=0;i<md::title_length&&from[i];++i)to[i]=from[i];}
std::uint64_t step_mask(const std::uint64_t (&a)[18],int track){return a[1]>>track&1?a[2+track]:a[0];}
}

void PanelInstrument::factory(unsigned n,md::InstrumentSnapshot& p) const {
    p=m_.blank;
    name(p,n,n<TRX_BEATS?beats[n].name:"EMPTY");
    if(n>=TRX_BEATS)return;
    p.tempo=beats[n].bpm;p.timing.swing=md::beat_swing(beats[n].swing);
    for(unsigned t=0;t<BEAT_EFM_BD;++t)for(unsigned s=0;s<16;++s)if(const int v=beat_hit(n,t,s)){
        p.tracks[t].steps[s].trig=1;p.tracks[t].steps[s].trigger_locks[1]=std::int8_t(v==base_velocity?-1:v);
    }
}
void PanelInstrument::base(unsigned n,md::InstrumentSnapshot& p) const {
    const unsigned slot=unsigned(m_.catalogue.project);
    if(!store_.exists(slot)||!store_.read(store_.root(slot),n,p))factory(n,p);
}
std::uint32_t PanelInstrument::check(const md::InstrumentSnapshot& p){return store_.encode(p)?store_.encoded_check():0;}
void PanelInstrument::init(){
    blank(m_.blank);store_.scan();
    std::memset(static_cast<void*>(&m_.catalogue),0,sizeof m_.catalogue);   // SDRAM starts with noise
    m_.presets=store_.read_library(ProjectStore::Presets,m_.preset,md::preset_slots,sizeof(PackedSound));
    for(unsigned i=0;i<factory_kit_count;++i){
        m_.spare=m_.blank;
        for(int t=0;t<16;++t){auto& k=m_.spare.tracks[t];k.machine=machine_index(factory_kits[i].machines[t]);std::copy_n(md::machine_defaults[k.machine],8,k.source_base);}
        set_title(m_.kit[i].name,factory_kits[i].title);pack(m_.spare,m_.kit[i]);
    }
    m_.kits=factory_kit_count+store_.read_library(ProjectStore::Kits,m_.kit+factory_kit_count,md::kit_slots-factory_kit_count,sizeof(PackedKit));
    m_.catalogue.library=true;m_.catalogue.kit_fixed=int(factory_kit_count);
    const int slot=store_.newest();
    if(slot>=0)open(unsigned(slot),store_.root(unsigned(slot)).current,store_.root(unsigned(slot)).mutes);
    else open(0,0,0);   // project 1 with the beats; it reaches the flash with the first save
}
void PanelInstrument::open(unsigned slot,unsigned current,unsigned mutes){
    if(queued_<pattern_count){if(!withdraw())grid_.unload(grid_.live_side()^1u);queued_=pattern_count;}
    playing_=false;m_.catalogue.project=int(slot);store_.pool().clear();
    for(unsigned n=0;n<pattern_count;++n){
        base(n,m_.patterns[n]);
        m_.saved[n]=check(m_.patterns[n]);
        m_.catalogue.used[n]=used(n);
    }
    kept_.reset();changed_.reset();touched_=false;cleared_=-2;
    current_=current;saved_mutes_=mutes;
    auto& p=m_.patterns[current_];
    for(int t=0;t<16;++t)p.tracks[t].muted=(p.tracks[t].muted&2)|int(mutes>>t&1);
    p.pattern=int(current_);p.queued=-1;
    send_mutes();send_now();send_sounds();list();
}
void PanelInstrument::list(){
    auto& c=m_.catalogue;
    for(unsigned i=0;i<ProjectStore::slots;++i){
        auto& slot=c.projects[i];slot={};
        if(!store_.exists(i))continue;
        std::memcpy(slot.name,store_.root(i).name,md::title_length);slot.flags=store_.root(i).locked?3:1;
    }
    c.preset_count=int(m_.presets);for(unsigned i=0;i<m_.presets;++i)set_title(c.presets[i],m_.preset[i].name);
    c.kit_count=int(m_.kits);for(unsigned i=0;i<m_.kits;++i)set_title(c.kits[i],m_.kit[i].name);
    auto& own=c.projects[c.project];
    if(!own.flags){std::strcpy(own.name,"PROJECT 1");own.flags=1;}
}
void PanelInstrument::settle(){
    if(touched_){
        touched_=false;
        changed_[current_]=check(look())!=m_.saved[current_];
        m_.catalogue.used[current_]=used(current_);
    }
    m_.catalogue.changed=changed_.any()||mutes(look(),0)!=saved_mutes_;
}
bool PanelInstrument::write(unsigned slot,const char* title,bool locked,int only){
    const unsigned own=unsigned(m_.catalogue.project);
    full_=false;store_.start(store_.exists(own)?&store_.root(own):nullptr);
    auto& d=store_.draft();
    d.slot=std::uint8_t(slot);d.locked=locked;d.current=std::uint8_t(current_);
    if(only==-1)d.mutes=std::uint16_t(mutes(look(),0));
    std::memset(d.name,0,sizeof d.name);
    for(int i=0;i<md::title_length&&title[i];++i)d.name[i]=title[i];
    for(unsigned n=0;n<pattern_count;++n){
        const bool mine=changed_[n]&&(only==-1||only==int(n));
        // The beats are written once, so that later firmware with other beats leaves the project alone.
        if(!mine&&(n>=TRX_BEATS||d.sector[n]!=ProjectStore::none))continue;
        const md::InstrumentSnapshot* p=&m_.patterns[n];
        if(!mine){base(n,m_.spare);p=&m_.spare;}
        else if(n>=TRX_BEATS){
            factory(n,m_.spare);
            if(check(m_.spare)==check(*p)){d.sector[n]=ProjectStore::none;d.record[n]=0;continue;}   // empty again
        }
        if(!(full_=!store_.encode(*p))&&store_.put(n))continue;
        store_.abandon();return false;
    }
    return store_.commit();
}
bool PanelInstrument::make(unsigned slot,const char* title){
    store_.start(nullptr);
    auto& d=store_.draft();
    d.slot=std::uint8_t(slot);
    for(int i=0;i<md::title_length&&title[i];++i)d.name[i]=title[i];
    for(unsigned n=0;n<TRX_BEATS;++n){
        factory(n,m_.spare);
        if(!store_.encode(m_.spare)||!store_.put(n)){store_.abandon();return false;}
    }
    return store_.commit();
}
int PanelInstrument::storage(const md::StorageRequest& r){
    using A=md::StorageAction;
    enum { Saved=1,Reloaded,Nothing,Failed,Renamed=13,Loaded=19,Protected=20,Empty=21,InUse=22,Deleted=23,Locked=24,Unlocked=25,Own=26,SoundLocked=27,SoundFreed=28,Full=29 };
    auto& pool=store_.pool();
    if(pool.room()<1024){              // more than one action can add
        pool.sweep();
        for(unsigned n=0;n<pattern_count;++n){pool.keep(m_.patterns[n]);if(kept_[n])pool.keep(m_.kept[n]);}
        if(cleared_!=-2)pool.keep(m_.undo);
    }
    touched_=true;settle();
    auto& c=m_.catalogue;
    const unsigned own=unsigned(c.project),slot=unsigned(r.slot);
    const char* const title=c.projects[own].name;
    const auto stored=[&](int only){   // the working patterns are the saved ones now
        for(unsigned n=0;n<pattern_count;++n)if(changed_[n]&&(only<0||only==int(n))){m_.saved[n]=check(m_.patterns[n]);changed_[n]=false;}
        if(only<0)saved_mutes_=mutes(look(),0);
        list();settle();
    };
    if(r.action>=A::SaveProjectAs&&r.action<=A::DeleteProject&&slot>=ProjectStore::slots)return Failed;
    switch(r.action){
        case A::SelectPattern:select(slot);return 0;
        case A::TempSave:m_.kept[current_]=look();kept_[current_]=true;return Saved;
        case A::TempReload:
            if(kept_[current_])replace(m_.kept[current_]);
            else{base(current_,m_.spare);replace(m_.spare);}
            return Reloaded;
        case A::ReloadWhole:case A::ReloadSequence:{
            base(current_,m_.spare);
            if(r.action==A::ReloadSequence)std::copy_n(look().pattern_name,33,m_.spare.pattern_name);
            replace(m_.spare);return Reloaded;}
        case A::SaveWhole:
            if(locked())return Protected;
            if(!write(own,title,false,int(current_)))return full_?Full:Failed;
            stored(int(current_));return Saved;
        case A::SaveKit:case A::SaveSequence:{
            if(locked())return Protected;
            // The other half goes to the flash as it was saved, and stays as it is here.
            base(current_,m_.spare);
            auto& p=m_.patterns[current_];
            m_.undo=p;cleared_=-2;
            if(r.action==A::SaveKit){copy_kit(m_.undo,m_.spare);p=m_.spare;}
            else copy_kit(m_.spare,p);
            changed_[current_]=true;
            const bool good=write(own,title,false,int(current_));
            const std::uint32_t saved=check(p);
            p=m_.undo;touched_=true;
            if(!good)return full_?Full:Failed;
            m_.saved[current_]=saved;list();settle();return Saved;}
        case A::SaveProject:
            if(locked())return Protected;
            if(!write(own,title,false,-1))return full_?Full:Failed;
            stored(-1);return Saved;
        case A::SaveProjectAs:
            if(c.projects[slot].flags&2)return Protected;
            if(!write(slot,r.name,false,-1))return full_?Full:Failed;
            c.project=int(slot);stored(-1);return Saved;
        case A::LoadProject:
            if(!store_.exists(slot))return Empty;
            // Written again unchanged, so that it is the one that opens at the next start.
            store_.start(&store_.root(slot));store_.draft().current=0;
            if(!store_.commit()&&!store_.read_only())return Failed;
            open(slot,0,store_.root(slot).mutes);return Loaded;
        case A::NewProject:
            if(c.projects[slot].flags&1)return InUse;
            if(!make(slot,r.name))return Failed;
            open(slot,0,0);return Loaded;
        case A::RenameProject:
            if(locked())return Protected;
            if(!write(own,r.name,false,-2))return Failed;
            list();return Renamed;
        case A::ProtectProject:{
            const bool lock=!locked();
            if(!write(own,title,lock,-2))return Failed;
            list();return lock?Locked:Unlocked;}
        case A::DeleteProject:
            if(slot==own)return Own;
            if(c.projects[slot].flags&2)return Protected;
            if(!store_.exists(slot))return Empty;
            if(!store_.remove(slot))return Failed;
            list();return Deleted;
        case A::SavePreset:{
            if(m_.presets==md::preset_slots)return Full;
            auto& s=m_.preset[m_.presets];
            set_title(s.name,r.name);pack(look().tracks[r.track&15],s);++m_.presets;
            return keep_library(ProjectStore::Presets)?Saved:Failed;}
        case A::LoadPreset:
            if(slot>=m_.presets)return Empty;
            m_.spare=look();unpack(m_.preset[slot],m_.spare.tracks[r.track&15]);
            replace(m_.spare);return Loaded;
        case A::DeletePreset:
            if(slot>=m_.presets)return Empty;
            std::copy(m_.preset+slot+1,m_.preset+m_.presets,m_.preset+slot);--m_.presets;
            return keep_library(ProjectStore::Presets)?Deleted:Failed;
        case A::LockPreset:return lock_sound(r.track&15,r.steps,r.slot);
        case A::SaveLibraryKit:{
            if(m_.kits==md::kit_slots)return Full;
            auto& k=m_.kit[m_.kits];
            set_title(k.name,r.name);pack(look(),k);++m_.kits;
            return keep_library(ProjectStore::Kits)?Saved:Failed;}
        case A::LoadLibraryKit:
            if(slot>=m_.kits)return Empty;
            m_.spare=look();unpack(m_.kit[slot],m_.spare);
            replace(m_.spare);return Loaded;
        case A::DeleteLibraryKit:
            if(slot<factory_kit_count)return Protected;
            if(slot>=m_.kits)return Empty;
            std::copy(m_.kit+slot+1,m_.kit+m_.kits,m_.kit+slot);--m_.kits;
            return keep_library(ProjectStore::Kits)?Deleted:Failed;
        default:return partly(r);
    }
}
// To the flash at once, apart from any project. When that fails the list goes back to what the flash has.
bool PanelInstrument::keep_library(ProjectStore::Library kind){
    const bool kits=kind==ProjectStore::Kits;
    const bool good=kits?store_.write_library(kind,m_.kit+factory_kit_count,m_.kits-factory_kit_count,sizeof(PackedKit)):store_.write_library(kind,m_.preset,m_.presets,sizeof(PackedSound));
    if(!good){
        if(kits)m_.kits=factory_kit_count+store_.read_library(kind,m_.kit+factory_kit_count,md::kit_slots-factory_kit_count,sizeof(PackedKit));
        else m_.presets=store_.read_library(kind,m_.preset,md::preset_slots,sizeof(PackedSound));
    }
    list();
    return good;
}
// The preset goes to the pool and the steps name it there, so a later change of the library does not reach them.
int PanelInstrument::lock_sound(int t,std::uint64_t steps,int preset){
    auto& p=m_.patterns[current_];
    int number=0;
    if(preset>=0){
        if(unsigned(preset)>=m_.presets)return 21;
        if(!(number=store_.pool().add(m_.preset[preset])))return 29;
    }
    std::int16_t before[md::step_count];std::int8_t trig[md::step_count];
    for(int s=0;s<md::step_count;++s){
        auto& step=p.tracks[t].steps[s];before[s]=step.sound;trig[s]=step.trig;
        if(steps>>s&1){step.sound=std::int16_t(number);if(number)step.trig=1;}
    }
    if(!store_.encode(p)){      // it could not be saved like this
        for(int s=0;s<md::step_count;++s){p.tracks[t].steps[s].sound=before[s];p.tracks[t].steps[s].trig=trig[s];}
        return 29;
    }
    cleared_=-2;touched_=true;
    for(int s=0;s<md::step_count;++s)send_step(t,s);
    send_sounds();
    return number?27:28;
}
int PanelInstrument::partly(const md::StorageRequest& r){
    using A=md::StorageAction;
    const auto& p=look();
    cleared_=-2;
    if(r.action!=A::ReloadKit&&kept_[current_])m_.spare=m_.kept[current_];
    else base(current_,m_.spare);
    m_.undo=m_.spare;m_.spare=p;               // from undo into a copy of the pattern
    const int t=std::clamp(r.track,0,15);
    switch(r.action){
        case A::ReloadKit:copy_kit(m_.undo,m_.spare);break;
        case A::ReloadPreset:copy_sound(m_.undo.tracks[t],m_.spare.tracks[t]);break;
        case A::ReloadSource:m_.spare.tracks[t].machine=m_.undo.tracks[t].machine;std::copy_n(m_.undo.tracks[t].source_base,8,m_.spare.tracks[t].source_base);std::copy_n(m_.undo.tracks[t].source_fine,8,m_.spare.tracks[t].source_fine);break;
        case A::ReloadTrigger:std::copy_n(m_.undo.tracks[t].trigger_base,8,m_.spare.tracks[t].trigger_base);break;
        case A::ReloadMaster:case A::ReloadCompressor:case A::ReloadDelay:case A::ReloadReverb:{
            const int g=int(r.action)-int(A::ReloadMaster);std::copy_n(m_.undo.master_base[g],8,m_.spare.master_base[g]);std::copy_n(m_.undo.master_fine[g],8,m_.spare.master_fine[g]);break;}
        case A::ReloadFilter:case A::ReloadResonator:case A::ReloadAmp:case A::ReloadFx:case A::ReloadLfo1:case A::ReloadLfo2:case A::ReloadMixer:{
            const unsigned g=unsigned(r.action)-unsigned(A::ReloadFilter);std::copy_n(SoundGrid::base_of(m_.undo.tracks[t],g),8,SoundGrid::base_of(m_.spare.tracks[t],g));std::copy_n(m_.undo.tracks[t].page_fine[g],8,m_.spare.tracks[t].page_fine[g]);break;}
        default:return 2;
    }
    replace(m_.spare);return 2;
}
int PanelInstrument::velocity(const md::InstrumentSnapshot& p,int t,int s){
    const auto& step=p.tracks[t].steps[s];
    if(!step.trig)return 0;
    int v=step.trigger_locks[1]<0?p.tracks[t].trigger_base[1]:step.trigger_locks[1];
    if(step_mask(p.accent,t)>>s&1)v+=p.accent_amount*6;
    return std::clamp(v,0,127);
}
void PanelInstrument::send_step(int t,int s){grid_.now().velocity[t][s].store(std::uint8_t(velocity(look(),t,s)),std::memory_order_relaxed);}
void PanelInstrument::send_all(const md::InstrumentSnapshot& p,unsigned n){
    auto& side=grid_.sides[n];
    for(int t=0;t<16;++t)for(int s=0;s<md::step_count;++s)side.velocity[t][s].store(std::uint8_t(velocity(p,t,s)),std::memory_order_relaxed);
    side.muted.store(std::uint16_t(mutes(p,1)),std::memory_order_relaxed);
    grid_.sounds[n].timing.write(p.timing);
}
void PanelInstrument::send_sounds(){sounds_wait_=!grid_.load(grid_.live_side(),look(),&store_.pool());}
// The same for what one turn of a knob changes: a few words instead of the whole pattern. While a voice is waited for, all of it goes again.
void PanelInstrument::send_track(int t){
    if(sounds_wait_)return send_sounds();
    grid_.values(grid_.live_side(),unsigned(t),look().tracks[t]);grid_.changed(grid_.live_side());
}
void PanelInstrument::send_locks(int t,int s){
    if(sounds_wait_)return send_sounds();
    sounds_wait_=!grid_.step(grid_.live_side(),unsigned(t),unsigned(s),look().tracks[t],&store_.pool());grid_.changed(grid_.live_side());
}
void PanelInstrument::send_shared(int s){
    if(sounds_wait_)return send_sounds();
    if(s<0)grid_.shared(grid_.live_side(),look());else grid_.shared(grid_.live_side(),look(),unsigned(s));
    grid_.changed(grid_.live_side());
}
bool PanelInstrument::withdraw(){
    if(!queue_waits_&&!grid_.withdraw())return false;
    queue_waits_=false;grid_.unload(grid_.live_side()^1u);
    return true;
}
void PanelInstrument::send_mutes(){
    grid_.muted.store(std::uint16_t(mutes(look(),0)),std::memory_order_relaxed);
    grid_.now().muted.store(std::uint16_t(mutes(look(),1)),std::memory_order_relaxed);
}
// Global mutes (bit 0) belong to the whole instrument, pattern mutes (bit 1) to their pattern.
void PanelInstrument::carry_over(unsigned from,unsigned to){
    settle();
    auto& p=m_.patterns[to];
    for(int t=0;t<16;++t)p.tracks[t].muted=(p.tracks[t].muted&2)|(m_.patterns[from].tracks[t].muted&1);
    place(p);p.pattern=int(to);p.queued=-1;current_=to;cleared_=-2;
    grid_.unload(grid_.live_side()^1u);   // what the pattern before used
}
void PanelInstrument::select(unsigned n){
    if(n>=pattern_count)return;
    if(queued_<pattern_count){
        if(!withdraw())carry_over(current_,queued_);   // it went live just now
        queued_=pattern_count;m_.patterns[current_].queued=-1;
    }
    if(n==current_)return;
    if(!playing_){carry_over(current_,n);send_now();send_sounds();return;}
    send_all(m_.patterns[n],grid_.live_side()^1u);
    queued_=n;m_.patterns[current_].queued=int(n);
    queue_waits_=!grid_.load(grid_.live_side()^1u,m_.patterns[n],&store_.pool());
    if(!queue_waits_)grid_.queue();
}
void PanelInstrument::place(md::InstrumentSnapshot& p) const {
    p.playing=playing_;p.step=playing_?at_.step:-1;
    for(int t=0;t<16;++t)p.track_step[t]=playing_?at_.track[t]&63:-1;
}
void PanelInstrument::follow(const Playhead& at){
    at_=at;
    if(sounds_wait_)send_sounds();
    if(queue_waits_&&grid_.load(grid_.live_side()^1u,m_.patterns[queued_],&store_.pool())){queue_waits_=false;grid_.queue();}
    if(queued_<pattern_count&&!queue_waits_&&!grid_.queued.load(std::memory_order_acquire)){carry_over(current_,queued_);queued_=pattern_count;}
    place(m_.patterns[current_]);
}
// A step that has a hit keeps it as it is: a take adds to what is there.
void PanelInstrument::record(bool quantize){
    const std::uint32_t end=grid_.taken.load(std::memory_order_acquire);
    if(end-taken_>SoundGrid::take_count)taken_=end-SoundGrid::take_count;
    auto& p=m_.patterns[current_];std::uint32_t added=0;int track[SoundGrid::take_count],place[SoundGrid::take_count];
    for(;taken_!=end;++taken_){
        const std::uint32_t w=grid_.take[taken_%SoundGrid::take_count].load(std::memory_order_relaxed);
        const int t=int(w&15),s=int(w>>8&63),micro=quantize?64:int(w>>16&127);
        if((w>>24)!=grid_.live_side())continue;              // of a pattern that has just ended
        auto& k=p.tracks[t];auto& step=k.steps[s];
        if(step.trig)continue;
        md::clear_step(step);step.trig=1;if(micro!=k.trigger_base[6])step.trigger_locks[6]=std::int8_t(micro);
        track[added]=t;place[added++]=s;
    }
    if(!added)return;
    cleared_=-2;touched_=true;++edits_;send_sounds();        // the timing first, then the hits
    for(std::uint32_t i=0;i<added;++i)send_step(track[i],place[i]);
}
void PanelInstrument::erase(int t,int s){
    auto& step=m_.patterns[current_].tracks[t].steps[s];
    if(!step.trig)return;
    md::clear_step(step);cleared_=-2;touched_=true;++edits_;send_step(t,s);send_sounds();
}
// Another version of the current pattern; global mutes and the transport stay.
void PanelInstrument::replace(const md::InstrumentSnapshot& from){
    auto& p=m_.patterns[current_];
    int muted[16];for(int t=0;t<16;++t)muted[t]=p.tracks[t].muted;
    const int queued=p.queued;
    p=from;
    for(int t=0;t<16;++t)p.tracks[t].muted=(p.tracks[t].muted&2)|(muted[t]&1);
    place(p);p.pattern=int(current_);p.queued=queued;
    cleared_=-2;touched_=true;send_now();send_sounds();
}
void PanelInstrument::clear(int track){
    touched_=true;
    auto& p=m_.patterns[current_];
    if(cleared_==track){
        for(int t=0;t<16;++t)if(track<0||t==track)std::memcpy(p.tracks[t].steps,m_.undo.tracks[t].steps,sizeof p.tracks[t].steps);
        cleared_=-2;
    }else{
        m_.undo=p;cleared_=track;
        for(int t=0;t<16;++t)if(track<0||t==track)for(auto& s:p.tracks[t].steps)md::clear_step(s);
    }
    send_now();send_sounds();
}
bool PanelInstrument::used(unsigned n) const {
    for(const auto& t:m_.patterns[n].tracks)for(const auto& s:t.steps)if(s.trig)return true;
    return false;
}
void PanelInstrument::extend_page(int from,int to,int only){
    auto& p=m_.patterns[current_];
    const int a=from*md::page_steps,b=to*md::page_steps;
    for(int t=0;t<16;++t)if(only<0||only==t){
        auto* const steps=p.tracks[t].steps;
        if(std::any_of(steps+b,steps+b+md::page_steps,[](const auto& s){return s.trig!=0;}))continue;
        std::copy_n(steps+a,md::page_steps,steps+b);
        md::extend_mask(p.accent[2+t],from,to);md::extend_mask(p.slide[2+t],from,to);
    }
    if(only>=0)return;
    md::extend_mask(p.accent[0],from,to);md::extend_mask(p.slide[0],from,to);
    for(int s=0;s<md::page_steps;++s)for(const auto& page:p.master_locks[b+s])for(int v:page)if(v>=0)return;
    std::memcpy(p.master_locks[b],p.master_locks[a],sizeof p.master_locks[0]*md::page_steps);
    std::memcpy(p.master_lock_fine[b],p.master_lock_fine[a],sizeof p.master_lock_fine[0]*md::page_steps);
}
// The same meaning as Instrument::process_commands, for what the board can do so far.
bool PanelInstrument::input(const md::Command& c){
    using K=md::CommandKind;
    if(c.track<0||c.track>=16||c.step<0||c.step>=md::step_count)return false;
    auto& p=m_.patterns[current_];
    auto& step=p.tracks[c.track].steps[c.step];
    if(c.kind!=K::Play&&c.kind!=K::Stop)touched_=true;
    ++edits_;
    switch(c.kind){
        case K::Play:
            // A pattern still waiting for the first step starts now.
            if(playing_)grid_.restart.store(true,std::memory_order_release);
            playing_=true;break;
        case K::Stop:
            playing_=false;break;
        case K::ToggleStep:
            if(step.trig)md::clear_step(step);else step.trig=1;
            cleared_=-2;send_step(c.track,c.step);send_sounds();break;
        case K::SetStep:
            if(!c.control||c.value<=0){if(step.trig)md::clear_step(step);}
            else{step.trig=1;step.trigger_locks[1]=c.value==p.tracks[c.track].trigger_base[1]?std::int8_t(-1):std::int8_t(std::clamp(c.value,0,127));}
            cleared_=-2;send_step(c.track,c.step);send_sounds();break;
        case K::Mute:p.tracks[c.track].muted^=1<<(c.control&1);send_mutes();break;
        case K::ToggleMuteMask:for(int t=0;t<16;++t)if(c.value>>t&1)p.tracks[t].muted^=1<<(c.control&1);send_mutes();break;
        case K::Tempo:p.tempo=std::clamp(p.tempo+(c.value?1:-1),30,300);break;
        case K::Flag:{
            auto& a=(c.control==0||c.control==1||c.control==4)?p.accent:p.slide;
            if(c.control==0||c.control==2)a[0]^=std::uint64_t(1)<<c.step;
            else if(c.control==1||c.control==3){if(!(a[1]>>c.track&1)){a[1]|=1<<c.track;a[2+c.track]=a[0];}a[2+c.track]^=std::uint64_t(1)<<c.step;}
            else a[1]&=~(std::uint64_t(1)<<c.track);
            send_now();break;}
        case K::FlagMask:{
            auto& a=c.control<2?p.accent:p.slide;
            const int shift=c.step/md::page_steps*md::page_steps;
            const auto page=[&](std::uint64_t& mask){mask=(mask&~(std::uint64_t(0xFFFF)<<shift))|std::uint64_t(c.value)<<shift;};
            if(c.control&1){if(!(a[1]>>c.track&1)){a[1]|=1u<<c.track;a[2+c.track]=a[0];}page(a[2+c.track]);}else page(a[0]);
            send_now();break;}
        case K::Timing:
            if(c.control<0||c.control>=int(md::TimingField::count))return false;
            md::set_timing(p.timing,c.control,c.track,c.value);send_now();break;
        case K::ExtendPage:
            if(c.step>=md::max_pages||c.control<0||c.control>=md::max_pages)return false;
            cleared_=-2;extend_page(c.control,c.step,c.value?-1:c.track);send_now();send_sounds();break;
        case K::NameChar:
            if(c.value)p.pattern_name[c.step]=c.value;else for(int i=c.step;i<33;++i)p.pattern_name[i]=0;
            break;
        case K::AccentAmount:p.accent_amount=std::clamp(c.value,0,15);send_now();break;
        case K::AssignMachine:{
            if(c.value<0||c.value>=md::machine_count)return false;
            auto& k=p.tracks[c.track];k.machine=c.value;
            for(int i=0;i<8;++i){k.source_base[i]=md::machine_defaults[c.value][i];k.source_fine[i]=0;for(auto& s:k.steps){s.source_locks[i]=-1;s.source_lock_fine[i]=0;}}
            send_sounds();break;}
        case K::SourceBase:case K::SourceLock:case K::SourceFine:case K::SourceFineLock:{   // value: up or down one step, or so many hundredths
            if(c.control<0||c.control>=8)return false;
            auto& k=p.tracks[c.track];const int i=c.control;
            const bool fine=c.kind==K::SourceFine||c.kind==K::SourceFineLock,locks=c.kind==K::SourceLock||c.kind==K::SourceFineLock;
            const PackedSound* const sound=locks?store_.pool().get(step.sound):nullptr;
            const Exact from=!locks?exact(k.source_base[i],k.source_fine[i]):step.source_locks[i]>=0?exact(step.source_locks[i],step.source_lock_fine[i]):sound?exact(sound->value[0][i],sound->fine[0][i]):exact(k.source_base[i],k.source_fine[i]);
            const int v=std::clamp(from+(fine?c.value:c.value?100:-100),0,12700);
            if(locks)split(v,step.source_locks[i],step.source_lock_fine[i]);else split(v,k.source_base[i],k.source_fine[i]);
            if(locks)send_locks(c.track,c.step);else send_track(c.track);
            break;}
        case K::TriggerBase:case K::TriggerLock:{
            if(c.control<0||c.control>=md::trigger_count)return false;
            int& base=p.tracks[c.track].trigger_base[c.control];auto& lock=step.trigger_locks[c.control];
            const int v=md::turn_trigger(c.control,c.kind==K::TriggerBase||lock<0?base:lock,c.value?1:-1);
            if(c.kind==K::TriggerBase)base=v;else lock=std::int8_t(v);
            send_now();send_sounds();break;}
        case K::LiveHit:if(playing_)grid_.played.fetch_or(std::uint16_t(1u<<c.track),std::memory_order_release);break;
        case K::Fill:grid_.fill.store(c.value!=0,std::memory_order_relaxed);break;
        case K::FxBase:case K::FxLock:case K::FxFine:case K::FxFineLock:{
            const int page=c.control/8,i=c.control%8;
            if(c.control<0||page>=md::track_page_count)return false;
            auto& k=p.tracks[c.track];const unsigned g=unsigned(page);
            const bool fine=(c.kind==K::FxFine||c.kind==K::FxFineLock)&&md::fx_fine(page,i),locks=c.kind==K::FxLock||c.kind==K::FxFineLock;
            int& base=SoundGrid::base_of(k,g)[i];auto& lock=SoundGrid::lock_of(step,g)[i];
            const PackedSound* const sound=locks&&page<md::track_page_count-1?store_.pool().get(step.sound):nullptr;
            const Exact from=!locks?exact(base,k.page_fine[g][i]):lock>=0?exact(lock,step.page_lock_fine[g][i]):sound?exact(sound->value[1+page][i],sound->fine[1+page][i]):exact(base,k.page_fine[g][i]);
            int v;
            if(page==2&&i==4){          // synced speeds are whole; the free ones go down to the slowest synced one
                if(!fine||from<900)v=100*md::amp_frequency_step(from/100,p.tempo,fine?c.value>0:c.value%2,!fine&&c.value>=2);
                else{int least=9;while(least<127&&md::amp_frequency(float(least),p.tempo)<p.tempo/120.f)++least;v=std::clamp(from+c.value,std::min(from,100*least),12700);}
            }else v=std::clamp(from+(fine?c.value:c.value%2?100:-100),100*md::fx_min(page,i),100*md::fx_max(page,i));
            if(locks){split(v,lock,step.page_lock_fine[g][i]);send_locks(c.track,c.step);}
            else{split(v,base,k.page_fine[g][i]);send_track(c.track);}
            break;}
        case K::MasterBase:case K::MasterLock:case K::MasterFine:case K::MasterFineLock:{
            const int page=c.control/8,i=c.control%8;
            if(c.control<0||page>=md::global_page_count)return false;
            const bool fine=(c.kind==K::MasterFine||c.kind==K::MasterFineLock)&&md::master_fine(page,i),locks=c.kind==K::MasterLock||c.kind==K::MasterFineLock;
            int& base=p.master_base[page][i];auto& lock=p.master_locks[c.step][page][i];
            const Exact from=locks&&lock>=0?exact(lock,p.master_lock_fine[c.step][page][i]):exact(base,p.master_fine[page][i]);
            const int v=std::clamp(from+(fine?c.value:c.value?100:-100),100*md::master_min(page,i),100*md::master_max(page,i));
            if(locks)split(std::min(v,12700),lock,p.master_lock_fine[c.step][page][i]);else split(v,base,p.master_fine[page][i]);
            send_shared(locks?c.step:-1);
            break;}
        case K::ResetValue:{         // value: the kind of value, as the command that turns it
            const int page=c.control/8,i=c.control%8;auto& k=p.tracks[c.track];
            if(c.control<0)return false;
            if(K(c.value)==K::SourceBase&&!page){k.source_base[i]=md::machine_defaults[k.machine][i];k.source_fine[i]=0;}
            else if(K(c.value)==K::TriggerBase&&!page){k.trigger_base[i]=i==1?base_velocity:md::trigger_defaults[i];send_now();}
            else if(K(c.value)==K::FxBase&&page<md::track_page_count){SoundGrid::base_of(k,unsigned(page))[i]=md::track_defaults[page][i];k.page_fine[page][i]=0;}
            else if(K(c.value)==K::MasterBase&&page<md::global_page_count){p.master_base[page][i]=md::master_page_defaults[page][i];p.master_fine[page][i]=0;}
            else return false;
            send_sounds();break;}
        default:break; // SLIDE: not on the board yet
    }
    return true;
}

void PanelSession::held(std::uint64_t switches,double now){
    const std::uint64_t changed=switches^held_;
    // Modifiers first, so that both halves of a chord in one report work.
    for(int pass=0;pass<2;++pass)for(unsigned sw=1;sw<=SW_PUSH_DATA;++sw){
        if((sw==SW_SHIFT||sw==SW_TRACK||sw==SW_PATTERN)!=(pass==0))continue;
        const std::uint64_t bit=std::uint64_t(1)<<sw;
        if(!(changed&bit))continue;
        held_^=bit;change(sw,(switches&bit)!=0,now);
    }
}
bool PanelSession::free_arrows(double now) const {
    const auto v=controller_.view(0,now);
    using V=md::View;const V page=V(v.page);
    return (v.window==0||md::Window(v.window)==md::Window::Notice)&&(page==V::Source||page==V::Trigger||page==V::Filter||page==V::Resonator||page==V::Amp||page==V::Fx||page==V::Lfo1||page==V::Lfo2);
}
int PanelSession::knobs(double now) const {
    const auto v=controller_.view(0,now);
    if(v.window!=0&&md::Window(v.window)!=md::Window::Notice)return 0;
    using V=md::View;
    switch(V(v.page)){
        case V::Source:case V::Trigger:case V::Filter:case V::Resonator:case V::Amp:case V::Fx:case V::Lfo1:case V::Lfo2:
        case V::Mixer1:case V::Mixer2:case V::Compressor:case V::Delay:case V::Reverb:return 8;
        case V::Master:return 2;
        default:return 0;
    }
}
void PanelSession::turn(int control,int direction,double now){
    const unsigned before=instrument_.edits();
    for(int n=0;n<8&&instrument_.edits()==before;++n)controller_.encoder(0,control,direction,now);   // a short list takes eight clicks for one step
}
void PanelSession::encoder(int control,int clicks,double now){
    if(control<0||control>8||!clicks)return;
    const int way=clicks>0?1:-1,level=controller_.knob_speed();
    const bool push=held_>>(SW_PUSH_A+control)&1;
    if(push)push_at_[control]=-1;                 // turned while pressed: letting go is no click
    auto& speed=knob_speed_[control];speed.turned(clicks,now);
    if(controller_.exact(0,control)){
        controller_.turn(0,control,speed.travel(clicks,push,level,true),now);return;
    }
    controller_.encoder(0,control,way,now);
    const int all=controller_.fine()?std::abs(speed.travel(clicks,push,level,false))/100:std::abs(clicks);
    for(int i=1;i<all;++i)controller_.encoder(0,control,way,now);
}
void PanelSession::nudge(int sw,double now){
    if(arrow_knob_){
        const int count=knobs(now),page=controller_.view(0,now).page;
        if(!count){arrow_=0;return;}
        if(page!=knob_page_){knob_page_=page;knob_=0;if(sw==SW_LEFT||sw==SW_RIGHT){controller_.point(knob_,now);return;}}   // first shows where it is
        if(sw==SW_LEFT||sw==SW_RIGHT){knob_=(knob_+(sw==SW_RIGHT?1:count-1))%count;controller_.point(knob_,now);return;}
        const bool list=md::View(page)==md::View::Trigger&&knob_>=3&&knob_!=6;
        for(int i=repeating_&&!list?2:1;i>0;--i)turn(knob_,sw==SW_UP?1:-1,now);
        return;
    }
    if(arrow_window_){   // PAGE SETUP and TEMPO: the value moves on while the arrow is held
        const auto window=md::Window(controller_.view(0,now).window);
        if(window!=md::Window::PageSetup&&window!=md::Window::Tempo){arrow_=0;return;}
        for(const bool down:{true,false})controller_.button(0,sw==SW_UP?md::Button::Up:md::Button::Down,down,now);
        return;
    }
    if(arrow_fx_){   // until the encoders are fitted: turns the ones of DRIVE and TYPE
        const bool type=sw==SW_LEFT||sw==SW_RIGHT;
        const int clicks=type?8:repeating_?3:1;      // eight clicks are one TYPE
        for(int i=0;i<clicks;++i)controller_.encoder(0,type?3:0,sw==SW_RIGHT||sw==SW_UP?1:-1,now);
        return;
    }
    if(sw==SW_LEFT||sw==SW_RIGHT){instrument_.input({md::CommandKind::Tempo,0,0,0,sw==SW_RIGHT});return;}
    if(sw==SW_UP)loudness_=std::min(1000u,(loudness_/100+1)*100);
    if(sw==SW_DOWN&&loudness_)loudness_=(loudness_-1)/100*100;
    arrows_have_volume_=true;volume_until_=now+1;
}
void PanelSession::pot(unsigned thousandths,double now){
    const int at=int(std::min(thousandths,1000u)),by=std::abs(at-pot_);
    if(pot_>=0&&by<(arrows_have_volume_?20:1))return;
    if(pot_>=0&&by>=5)volume_until_=now+1;     // the step lights show it, but not at the start
    pot_=at;arrows_have_volume_=false;loudness_=unsigned(at);
}
void PanelSession::change(unsigned sw,bool down,double now){
    const auto is_held=[&](unsigned s){return (held_>>s&1)!=0;};
    if(int(sw)==arrow_&&!down){arrow_=0;return;}
    if((sw==SW_FX&&!down&&arrow_fx_)||(sw==SW_SHIFT&&!down&&arrow_knob_))arrow_=0;      // or it would go on with the volume or the tempo
    if(down&&sw==SW_PLAY&&is_held(SW_SHIFT)){
        const auto v=controller_.view(0,now);const auto window=md::Window(v.window);
        // In the ACCENT and SLIDE windows it clears the steps shown there instead.
        if(window!=md::Window::Accent&&window!=md::Window::Slide){instrument_.clear(v.recording?v.selected:-1);return;}
    }
    const auto open=md::Window(controller_.view(0,now).window);
    if(down&&(sw==SW_UP||sw==SW_DOWN)&&(open==md::Window::PageSetup||open==md::Window::Tempo)){
        arrow_=int(sw);repeat_at_=now+.4;repeating_=arrow_fx_=arrow_knob_=false;arrow_window_=true;
        nudge(arrow_,now);return;
    }
    if(down&&(sw==SW_LEFT||sw==SW_RIGHT||sw==SW_UP||sw==SW_DOWN)&&is_held(SW_SHIFT)&&knobs(now)){
        arrow_=int(sw);repeat_at_=now+.4;repeating_=arrow_fx_=arrow_window_=false;arrow_knob_=true;
        nudge(arrow_,now);return;
    }
    if(down&&(sw==SW_LEFT||sw==SW_RIGHT||sw==SW_UP||sw==SW_DOWN)&&free_arrows(now)){
        arrow_=int(sw);repeat_at_=now+.4;repeating_=arrow_window_=arrow_knob_=false;
        arrow_fx_=is_held(SW_FX)&&md::View(controller_.view(0,now).page)==md::View::Fx;
        nudge(arrow_,now);return;
    }
    const int button=button_of(sw);
    if(button<0)return;
    if(sw>=SW_PUSH_A&&sw<SW_PUSH_DATA){           // a click resets the value; on the SEQ page a push has its own meaning
        double& since=push_at_[sw-SW_PUSH_A];
        if(down)since=now;else if(since>=0&&now-since<.6)controller_.reset(0,int(sw)-SW_PUSH_A,now);
    }
    controller_.button(0,md::Button(button),down,now);
    storage();
}
void PanelSession::storage(){
    const auto request=controller_.take_storage_request();
    if(request.action==md::StorageAction::None)return;
    notice_=instrument_.storage(request);   // shown from the next tick: a save takes time
}
void PanelSession::tick(const PanelInstrument::Playhead& at,double now){
    for(int t=0;t<16;++t)if(at.track[t]!=at_.track[t])step_at_[t]=now;
    const PanelInstrument::Playhead before=at_;
    at_=at;instrument_.follow(at);instrument_.punch(controller_.punched());
    instrument_.record(controller_.quantize());
    if(const unsigned gone=controller_.erasing(0);gone&&instrument_.playing())for(int t=0;t<16;++t)if(gone>>t&1&&at.track[t]!=before.track[t])instrument_.erase(t,at.track[t]&63);
    if(notice_){controller_.storage_notice(0,notice_,now);notice_=0;}
    if(now>=settle_at_){settle_at_=now+.25;instrument_.settle();}
    if(arrow_fx_&&(arrow_==SW_LEFT||arrow_==SW_RIGHT))repeat_at_=now+1;   // one TYPE for each press
    while(arrow_&&now>=repeat_at_){repeating_=true;nudge(arrow_,now);repeat_at_=std::max(repeat_at_+(arrow_knob_&&(arrow_==SW_LEFT||arrow_==SW_RIGHT)?.25:.06),now);}
}

// LED chain: 0-15 steps, 16-19 the four small ones from right to left, 20-24 pages
// from right to left, 25 record.
void PanelSession::lights(std::uint8_t out[LINK_LIGHT_BYTES],double now) const {
    std::fill_n(out,int(LINK_LIGHT_BYTES),std::uint8_t(LIGHT_OFF));
    const auto& p=instrument_.look();const auto v=controller_.view(0,now);
    const bool playing=instrument_.playing(),blink=std::fmod(now,.4)<.2;
    const auto window=md::Window(v.window);
    if(window==md::Window::Pattern)for(unsigned i=0;i<16;++i){
        const unsigned n=unsigned(v.win_level)*16+i;
        if(v.win_scope)out[i]=i<8?LIGHT_OFF:int(i-8)==v.win_level?LIGHT_PLAYHEAD:LIGHT_DIM;   // choosing a bank: steps 9 to 16
        else out[i]=n==instrument_.queued()?(blink?LIGHT_TRIG:LIGHT_OFF):n==instrument_.current()?LIGHT_PLAYHEAD:v.win_steps>>i&1?LIGHT_DIM:LIGHT_OFF;
    }else if(now<volume_until_)for(unsigned i=0;i<(loudness_+99)/100;++i)out[i]=LIGHT_LEVEL;
    else if(window==md::Window::Mute)for(int t=0;t<16;++t)out[t]=(v.pending>>t&1)?(blink?LIGHT_TRIG:LIGHT_OFF):p.tracks[t].muted>>v.mute_mode&1?LIGHT_OFF:p.tracks[t].muted?LIGHT_DIM:LIGHT_LEVEL;
    else if(window==md::Window::Punch)for(int s=0;s<16;++s)out[s]=v.win_steps>>s&1?LIGHT_PLAYHEAD:LIGHT_DIM;
    else if(window==md::Window::PageSetup){          // the length: steps on its last page, and the pages
        const int length=v.win_v[0]-(v.grid_pages-1)*md::page_steps;
        for(int s=0;s<16;++s)out[s]=s<length?LIGHT_LEVEL:LIGHT_OFF;
    }else if(window==md::Window::Accent||window==md::Window::Slide||v.recording||md::View(v.page)==md::View::Seq){
        const bool masks=window==md::Window::Accent||window==md::Window::Slide,whole=masks&&!v.win_scope;
        const int track=masks?v.win_track:v.view,first=v.grid_page*md::page_steps,at=whole?p.step:p.track_step[track];
        const int length=whole?p.timing.longest():p.timing.length_of(track);
        for(int s=0;s<16;++s)out[s]=playing&&first+s==at?LIGHT_PLAYHEAD:first+s<length&&(masks?(v.win_steps>>s&1)!=0:p.tracks[track].steps[first+s].trig!=0)?LIGHT_TRIG:LIGHT_OFF;
    }else for(int t=0;t<16;++t)out[t]=playing&&now-step_at_[t]<.07&&p.tracks[t].steps[p.track_step[t]].trig&&!p.tracks[t].muted?LIGHT_HIT:t==v.selected?LIGHT_DIM:LIGHT_OFF;
    // The four small ones: the pages of the track, or the quarters when it has only one.
    const int at=p.track_step[v.view];
    const bool edits=v.recording||md::View(v.page)==md::View::Seq||window==md::Window::Accent||window==md::Window::Slide;
    for(int q=0;q<4;++q)out[19-q]=v.grid_pages==1?(playing&&at/4==q?LIGHT_PLAYHEAD:LIGHT_OFF):q>=v.grid_pages?LIGHT_OFF:playing&&at/md::page_steps==q?LIGHT_PLAYHEAD:edits&&q==v.grid_page?LIGHT_TRIG:LIGHT_DIM;
    using V=md::View;
    int page=-1; // TRIGGER, SYNTH, FILTER, FX, MOD
    switch(V(v.page)){
        case V::Trigger:case V::Seq:page=0;break;case V::Source:case V::Picker:case V::Presets:page=1;break;
        case V::Filter:case V::Resonator:case V::Amp:page=2;break;case V::Fx:case V::Delay:case V::Reverb:page=3;break;default:page=4;break;
    }
    out[24-page]=LIGHT_PAGE;
    out[25]=v.recording||(controller_.live()&&blink)?LIGHT_RECORD:LIGHT_OFF;
}

// The display state of simulator/display/source.h, as simulator/native.py builds it.
void PanelSession::screen(std::uint8_t out[LINK_SCREEN_BYTES],double now) const {
    std::memset(out,0,LINK_SCREEN_BYTES);
    const auto& p=instrument_.look();const auto v=controller_.view(0,now);const auto& k=p.tracks[v.view];
    using V=md::View;const V page=V(v.page);
    const int edit=v.edit_step;
    // A held step with a preset lock shows that sound.
    const PackedSound* const sound=edit>=0&&page!=V::Presets?instrument_.sound(k.steps[edit].sound):nullptr;
    int base[8],lock[8],fine[8]{};     // fine: the hundredths of what is shown
    for(int i=0;i<8;++i){
        const md::StepSnapshot* s=edit>=0?&k.steps[edit]:nullptr;
        base[i]=sound?sound->value[0][i]:k.source_base[i];lock[i]=s?s->source_locks[i]:-1;
        const auto part=[&](int page,int c){fine[i]=lock[i]>=0?(page?s->page_lock_fine[page-1][c]:s->source_lock_fine[c]):sound&&page<7?sound->fine[page][c]:page?k.page_fine[page-1][c]:k.source_fine[c];};
        const auto take=[&](int b,int l){base[i]=b;lock[i]=edit>=0?l:-1;};
        const auto own=[&](int page,int c,int b){return sound?int(sound->value[page][c]):b;};
        const auto extra=[&](int x,int c){take(own(4+x,c,k.extra_base[x][c]),s?s->extra_locks[x][c]:-1);part(4+x,c);};
        switch(page){
            case V::Source:part(0,i);break;
            case V::Trigger:case V::Seq:take(k.trigger_base[i],s?s->trigger_locks[i]:-1);break;
            case V::Filter:{const int c=md::filter_controls[i];take(own(1,c,k.filter_base[c]),s?s->filter_locks[c]:-1);part(1,c);break;}
            case V::Resonator:{const int c=md::resonator_controls[i];take(own(2,c,k.resonator_base[c]),s?s->resonator_locks[c]:-1);part(2,c);break;}
            case V::Amp:{const int c=md::amp_controls[i];take(own(3,c,k.amp_base[c]),s?s->amp_locks[c]:-1);part(3,c);break;}
            case V::Fx:extra(0,md::track_fx_controls[i]);break;
            case V::Lfo1:extra(1,i);break;
            case V::Lfo2:extra(2,i);break;
            case V::Mixer1:case V::Mixer2:{const auto& m=p.tracks[(page==V::Mixer2?8:0)+i];take(m.extra_base[3][0],edit>=0?m.steps[edit].extra_locks[3][0]:-1);fine[i]=lock[i]>=0?m.steps[edit].page_lock_fine[6][0]:m.page_fine[6][0];break;}
            case V::Master:case V::Compressor:case V::Delay:case V::Reverb:{
                const int g=int(page)-int(V::Master);
                if(g==0&&i>1)take(0,-1);else{take(p.master_base[g][i],edit>=0?p.master_locks[edit][g][i]:-1);fine[i]=lock[i]>=0?p.master_lock_fine[edit][g][i]:p.master_fine[g][i];}
                break;}
            default:break;
        }
    }
    const auto put16=[&](int at,unsigned value){out[at]=std::uint8_t(value);out[at+1]=std::uint8_t(value>>8);};
    out[0]=6;out[1]=1;out[2]=std::uint8_t(v.view+1);out[3]=sound?sound->machine:machines[k.machine].id;out[4]=instrument_.playing();
    out[6]=255;out[7]=edit>=0?std::uint8_t(edit):255;out[8]=1;
    put16(10,unsigned(p.tempo)*10);
    for(int i=0;i<8;++i){
        out[12+i]=std::uint8_t(base[i]);out[20+i]=lock[i]<0?255:std::uint8_t(lock[i]);out[28+i]=std::uint8_t(lock[i]<0?base[i]:lock[i]);
        if(lock[i]>=0)out[9]|=std::uint8_t(1<<i);
    }
    if(v.changed>=0&&v.changed<8){
        out[6]=std::uint8_t(v.changed);out[5]=out[28+v.changed];
    }
    out[36]=std::uint8_t(k.amp_base[7]);out[37]=std::uint8_t(k.extra_base[0][3]);out[38]=std::uint8_t(k.extra_base[0][4]);
    // Picker (as simulator/native.py): style/sort, machine IDs under the cursor now and before the last move, move age.
    out[39]=std::uint8_t(v.grid_pages<<4|(v.grid_page+1));out[40]=std::uint8_t(v.page);out[41]=std::uint8_t(v.folder);out[42]=machines[v.cursor].id;out[43]=machines[v.family].id;out[44]=std::uint8_t(v.column);
    put16(46,mutes(p,v.mute_mode));
    const int toast=v.toast,age=v.toast_age;
    out[45]=std::uint8_t(v.window);put16(48,unsigned(v.pending));
    if(page==V::Filter){
        const auto hz=[](float x){return unsigned(std::lround(20*std::exp2(std::clamp(x,0.f,127.f)*std::log2(14700.f/20)/127)));};
        const float low=float(out[32])+float(fine[4])*.01f,high=low+float(out[33])+float(fine[5])*.01f;
        put16(50,low==0?65535:hz(low));put16(52,high>=127?65535:hz(high));
    }
    if(page==V::Amp){
        const int e=out[32];const float at=float(e)+float(fine[4])*.01f,lowest=p.tempo/120.f;
        const float hz=e<9?lowest*float(1<<e):.25f*std::pow(12000.f,(at-9)/118.f);
        out[32]=std::uint8_t(std::lround(127*std::clamp(std::log(std::max(hz,lowest)/lowest)/std::log(3000/lowest),0.f,1.f)));
        const long cents=std::lround(hz*100);
        put16(50,unsigned(cents<1000?cents/100:std::lround(hz)));put16(52,e<9?2u<<e:0);
        out[41]=std::uint8_t(cents%100);
    }
    for(int i=0;i<32;++i)out[54+i]=std::uint8_t(p.pattern_name[i]);
    // 87..89, the running time, is added by the panel.
    out[92]=std::uint8_t(v.seq_mode);out[93]=std::uint8_t(v.seq_sel);out[94]=std::uint8_t(v.seq_live);out[95]=std::uint8_t(v.seq_pick);
    out[96]=std::uint8_t(v.seq_folder);out[97]=std::uint8_t(v.seq_item);out[98]=std::uint8_t(v.seq_column);
    if(toast&&age<1500){out[99]=std::uint8_t(toast);put16(100,unsigned(std::max(age,0)));} // an old toast is simply gone
    else if(relief_&&now-relieved_<1.5){out[99]=30;put16(100,unsigned(std::max(0.,(now-relieved_)*1000)));}
    else if(now>=restarted_&&now-restarted_<1.5){out[99]=34;put16(100,unsigned((now-restarted_)*1000));}
    out[102]=std::uint8_t(v.seq_value0);out[103]=std::uint8_t(v.seq_value1);out[104]=std::uint8_t(v.seq_value2);out[105]=std::uint8_t(v.seq_value3);
    // Picker flash, BURST boot clock (view 16) and SETTINGS (view 17) reuse the SEQ / window bytes (display/browser.js).
    out[91]=std::uint8_t(v.pick_flash);
    if(page!=V::Picker&&v.changed>=0&&v.changed<8)out[91]=controller_.exact(0,v.changed)?std::uint8_t(1+fine[v.changed]):0;
    if(page==V::Boot)put16(92,unsigned(v.boot_ms));
    const auto rows=[&]{   // five visible rows of a long list, in bytes its page does not draw
        for(int i=0;i<60;++i)out[i<24?12+i:26+i]=std::uint8_t(v.row_text[i]?v.row_text[i]:32);
        for(int i=0;i<5;++i)out[102+i]=std::uint8_t(v.row_flags[i]);
    };
    if(page==V::Presets){
        put16(92,unsigned(v.list_cursor));out[94]=std::uint8_t(v.list_first);out[97]=std::uint8_t(v.list_first>>8);
        out[95]=v.set_confirm?1:0;out[96]=v.set_ok?1:0;out[98]=std::uint8_t(v.list_kind);rows();
        if(v.set_confirm)for(int i=0;i<12;++i)out[107+i]=std::uint8_t(v.name[i]?v.name[i]:32);
        else put16(108,unsigned(v.list_count));
    }
    if(page==V::Settings){
        out[92]=std::uint8_t(v.set_screen);out[93]=std::uint8_t(v.set_cursor);out[94]=std::uint8_t(v.set_first);out[95]=v.set_confirm?1:0;out[96]=v.set_ok?1:0;
        out[97]=std::uint8_t(v.set_picker);out[98]=std::uint8_t(v.set_boot);
        for(int i=0;i<12;++i)out[107+i]=std::uint8_t(v.name[i]?v.name[i]:32);
        out[119]=std::uint8_t(v.name_spin);out[120]=std::uint8_t(v.name_spin_age);out[121]=std::uint8_t(v.name_scramble_age);
        out[122]=std::uint8_t(v.set_display);out[123]=std::uint8_t(v.set_saver);out[124]=std::uint8_t(v.set_leds);out[125]=std::uint8_t(v.set_colours);out[91]=std::uint8_t(1+controller_.knob_speed());
        out[126]=std::uint8_t(v.slide_dir);out[127]=std::uint8_t(v.slide_age);out[128]=std::uint8_t(v.slide_screen);out[129]=std::uint8_t(v.slide_cursor);out[130]=std::uint8_t(v.slide_first);
        rows();   // the project slots
        out[131]=std::uint8_t(v.browse_mode);out[132]=std::uint8_t(v.projects);
        if(v.set_screen==3)out[94]=std::uint8_t(v.name_title);
    }
    if(md::Window(v.window)==md::Window::Mute){out[107]=std::uint8_t(v.mute_mode);put16(108,mutes(p,v.mute_mode^1));}
    if(v.window>=4){
        out[107]=std::uint8_t(v.win_scope);out[108]=std::uint8_t(v.win_track);out[109]=std::uint8_t(v.win_cursor);out[110]=std::uint8_t(v.win_level);
        put16(111,unsigned(v.win_steps));put16(113,unsigned(v.win_own));put16(115,unsigned(std::min(v.win_age,1000)));
        for(int i=0;i<16;++i)out[117+i]=std::uint8_t(v.win_v[i]);
        if(md::Window(v.window)==md::Window::PageSetup||md::Window(v.window)==md::Window::Tempo){
            out[110]=std::uint8_t(v.win_v[0]);out[111]=std::uint8_t(v.win_v[1]);put16(112,unsigned(v.win_v[2]));put16(114,unsigned(v.win_v[3]));
        }
    }
}
