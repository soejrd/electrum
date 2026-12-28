// SPDX-License-Identifier: MIT
// Projects in the Seed's flash, on a pretend chip: every value survives, a save that loses power at any moment
// leaves the old or the new project, and damage never shows up as a pattern.
#include "fake_flash.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <type_traits>
#include <vector>
using Snapshot=md::InstrumentSnapshot;
static std::mt19937 dice(5);
static int roll(int n){return int(dice()%unsigned(n));}
static std::uint64_t mask(){return std::uint64_t(dice())<<32|dice();}
static void fill(Snapshot& p,int locks,int steps=md::step_count){
    std::memset(&p,0,sizeof p);p.step=-1;std::fill_n(p.track_step,16,-1);p.queued=-1;p.tempo=30+roll(271);
    for(int f=0;f<int(md::TimingField::count);++f)for(int t=0;t<16;++t)md::set_timing(p.timing,f,t,roll(f==0?100:f==4||f==5?1025:f==1||f==3||f==7?7:65));
    p.accent_amount=roll(16);
    for(int i=0;i<32;++i)p.pattern_name[i]=32+roll(90);
    for(auto* a:{p.accent,p.slide}){a[0]=mask();a[1]=unsigned(roll(65536));for(int t=0;t<16;++t)if(a[1]>>t&1)a[2+t]=mask();}
    for(auto& g:p.master_base)for(int& v:g)v=roll(128);
    std::memset(p.master_locks,-1,sizeof p.master_locks);
    for(auto& t:p.tracks){
        t.muted=roll(2)*2;t.machine=roll(md::machine_count);
        for(int c=0;c<8;++c){t.source_base[c]=roll(128);t.trigger_base[c]=roll(129);t.filter_base[c]=roll(128);t.resonator_base[c]=roll(128);t.amp_base[c]=roll(128);for(auto& x:t.extra_base)x[c]=roll(128);}
        for(int i=0;i<md::step_count;++i){md::clear_step(t.steps[i]);if(i<steps)t.steps[i].trig=std::int8_t(roll(2));}
    }
    for(int i=0;i<locks;++i){
        auto& s=p.tracks[roll(16)].steps[roll(steps)];const int c=roll(8);const auto v=std::int8_t(roll(128));
        switch(roll(6)){case 0:s.source_locks[c]=v;break;case 1:s.trigger_locks[c]=v;break;case 2:s.filter_locks[c]=v;break;case 3:s.resonator_locks[c]=v;break;case 4:s.amp_locks[c]=v;break;default:s.extra_locks[roll(4)][c]=v;}
        if(i%8==0)p.master_locks[roll(steps)][roll(md::global_page_count)][c]=v;
    }
}
struct Store { std::unique_ptr<ProjectStore::Memory> memory=std::make_unique<ProjectStore::Memory>();ProjectStore store;explicit Store(FakeFlash& f):store(f,*memory){store.scan();} };
static bool same(const Snapshot& a,const Snapshot& b){return !std::memcmp(&a,&b,sizeof a);}
static bool save(ProjectStore& s,unsigned slot,std::initializer_list<std::pair<unsigned,const Snapshot*>> patterns){
    s.start(s.exists(slot)?&s.root(slot):nullptr);s.draft().slot=std::uint8_t(slot);std::strcpy(s.draft().name,"TEST");
    for(const auto& [n,p]:patterns)if(!s.encode(*p)||!s.put(n)){s.abandon();return false;}
    return s.commit();
}
// Hundredths are saved: of the pages, the locks and the sounds; a pattern without them is written as before, for older firmware.
static void hundredths(){
    FakeFlash f;Store s(f);auto p=std::make_unique<Snapshot>(),got=std::make_unique<Snapshot>();fill(*p,60);
    for(auto& t:p->tracks)t.source_base[0]=127;
    const auto version=[&]{return s.memory->buffer[8];};
    assert(s.store.encode(*p)&&version()==4);
    for(int t=0;t<16;t+=3)for(int c=1;c<8;c+=2){p->tracks[t].source_base[c]=roll(127);p->tracks[t].source_fine[c]=std::int8_t(1+roll(99));}
    assert(s.store.encode(*p)&&version()==6);
    assert(save(s.store,2,{{9,p.get()}})&&s.store.read(s.store.root(2),9,*got)&&same(*got,*p));
    PackedSound sound;pack(p->tracks[0],sound);unpack(sound,got->tracks[0]);assert(!std::memcmp(got->tracks[0].source_fine,p->tracks[0].source_fine,8));
    // All pages, and locks on many steps.
    for(auto& t:p->tracks)for(int g=0;g<md::track_page_count;++g)for(int c=0;c<8;++c)if(md::fx_fine(g,c)&&roll(3)==0){
        auto& base=g==0?t.filter_base:g==1?t.resonator_base:g==2?t.amp_base:t.extra_base[g-3];if(base[c]>=md::fx_max(g,c))base[c]=md::fx_max(g,c)-9;t.page_fine[g][c]=std::int8_t(roll(100));}
    for(int g=0;g<md::global_page_count;++g)for(int c=0;c<8;++c)if(md::master_fine(g,c)){p->master_base[g][c]=std::min(p->master_base[g][c],90);p->master_fine[g][c]=std::int8_t(roll(100));}
    int locks=0;
    for(int t=0;t<16;++t)for(int s=0;s<md::step_count;s+=1+roll(20)){auto& step=p->tracks[t].steps[s];
        for(int c=0;c<8;++c){if(step.source_locks[c]>=0&&step.source_locks[c]<127&&roll(2)){step.source_lock_fine[c]=std::int8_t(roll(100));++locks;}}
        const int c=roll(8);step.filter_locks[c]=std::int8_t(roll(127));step.page_lock_fine[0][c]=std::int8_t(1+roll(99));++locks;
        step.extra_locks[2][0]=77;step.page_lock_fine[5][0]=25;}
    for(int s=0;s<md::step_count;s+=5){p->master_locks[s][3][1]=std::int8_t(s);p->master_lock_fine[s][3][1]=std::int8_t(1+s);}
    assert(locks>20&&s.store.encode(*p)&&version()==6);
    assert(save(s.store,2,{{9,p.get()}})&&s.store.read(s.store.root(2),9,*got)&&same(*got,*p));
    // A preset lock whose sound has them; kits; and the libraries, mixed with entries from before.
    PackedSound a{},b{};std::memset(&sound,0,sizeof sound);pack(p->tracks[3],a);std::strcpy(a.name,"FINE");pack(p->tracks[4],b);std::memset(b.fine,0,sizeof b.fine);std::strcpy(b.name,"WHOLE");
    auto q=std::make_unique<Snapshot>();fill(*q,20);const int number=s.memory->pool.add(a);assert(number);q->tracks[2].steps[3].sound=std::int16_t(number);
    assert(s.store.encode(*q)&&version()==6&&save(s.store,3,{{1,q.get()}})&&s.store.read(s.store.root(3),1,*got));
    const PackedSound* const back=s.memory->pool.get(got->tracks[2].steps[3].sound);assert(back&&!std::memcmp(back,&a,sizeof a));
    PackedKit kit{},other{};pack(*p,kit);*got=*q;unpack(kit,*got);pack(*got,other);std::memcpy(other.name,kit.name,sizeof kit.name);assert(!std::memcmp(&kit,&other,sizeof kit));
    std::vector<PackedSound> many(90,b),read(100);
    assert(s.store.write_library(ProjectStore::Presets,many.data(),90,sizeof(PackedSound)));const auto sectors=s.store.read_library(ProjectStore::Presets,read.data(),100,sizeof(PackedSound));
    assert(sectors==90&&!std::memcmp(read.data(),many.data(),90*sizeof(PackedSound)));
    many[70]=a;assert(s.store.write_library(ProjectStore::Presets,many.data(),90,sizeof(PackedSound))&&s.store.read_library(ProjectStore::Presets,read.data(),100,sizeof(PackedSound))==90&&!std::memcmp(read.data(),many.data(),90*sizeof(PackedSound)));
    std::vector<PackedKit> kits(5,kit),kits_read(8);
    assert(s.store.write_library(ProjectStore::Kits,kits.data(),5,sizeof(PackedKit))&&s.store.read_library(ProjectStore::Kits,kits_read.data(),8,sizeof(PackedKit))==5&&!std::memcmp(kits_read.data(),kits.data(),5*sizeof(PackedKit)));
}
static std::unique_ptr<Snapshot> made(int locks){auto p=std::make_unique<Snapshot>();fill(*p,locks);return p;}
// A record as versions 1 to 3 wrote it.
static std::vector<std::uint8_t> older(const Snapshot& p,int version,int late,const PackedSound& sound){
    std::vector<std::uint8_t> b(12);
    const auto u8=[&](int v){b.push_back(std::uint8_t(v));};const auto u16=[&](int v){u8(v&255);u8(v>>8);};
    for(int i=0;i<32;++i)u8(p.pattern_name[i]);
    int mutes=0;for(int t=0;t<16;++t)mutes|=(p.tracks[t].muted>>1&1)<<t;
    u16(p.tempo);u8(p.accent_amount);u16(mutes);
    for(int i=0;i<18;++i){u16(int(p.accent[i]));u16(int(p.slide[i]));}
    for(const auto& g:p.master_base)for(int v:g)u8(v);
    for(const auto& t:p.tracks){
        for(int c=0;c<8;++c){u8(t.source_base[c]);u8(t.trigger_base[c]);u8(t.filter_base[c]);u8(t.resonator_base[c]);u8(t.amp_base[c]);}
        for(const auto& x:t.extra_base)for(int v:x)u8(v);
    }
    u8(late);
    for(const auto& t:p.tracks){int trigs=0;for(int s=0;s<16;++s)trigs|=t.steps[s].trig<<s;u8(int(id_of(t.machine)));u16(trigs);}
    const auto counts=b.size();u16(0);u16(0);int locks=0,masters=0;
    for(int t=0;t<16;++t)for(int s=0;s<16;++s)for(int i=0;i<72;++i)if(const int v=reinterpret_cast<const std::int8_t*>(&p.tracks[t].steps[s])[offsetof(md::StepSnapshot,source_locks)+std::size_t(i)];v>=0){u8(t<<4|s);u8(i);u8(v);++locks;}   // the nine pages lie in a row
    for(int s=0;s<16;++s)for(int g=0;g<md::global_page_count;++g)for(int c=0;c<8;++c)if(const int v=p.master_locks[s][g][c];v>=0){u8(s);u8(g*8+c);u8(v);++masters;}
    b[counts]=std::uint8_t(locks);b[counts+1]=std::uint8_t(locks>>8);b[counts+2]=std::uint8_t(masters);b[counts+3]=std::uint8_t(masters>>8);
    if(version>1){
        u8(1);for(unsigned i=0;i<whole_sound;++i)u8(reinterpret_cast<const std::uint8_t*>(&sound)[i]);
        u16(1);u8(7<<4|9);u8(0);
    }
    return b;
}
int main(){
    hundredths();
    auto got=std::make_unique<Snapshot>();
    {   // Every value comes back, also after a restart. Equal patterns share a sector.
        FakeFlash f;Store a(f);assert(a.store.newest()==-1&&a.store.free()==ProjectStore::sectors);
        for(int i=0;i<40;++i){auto p=made(i*15);assert(save(a.store,3,{{unsigned(i),p.get()}}));Store b(f);assert(b.store.newest()==3&&b.store.read(b.store.root(3),unsigned(i),*got)&&same(*p,*got));}
        assert(a.store.free()==ProjectStore::sectors-41);
        auto p=made(5);const unsigned free=a.store.free();
        assert(save(a.store,4,{{0,p.get()},{1,p.get()},{127,p.get()}})&&a.store.free()==free-2);
        assert(!a.store.read(a.store.root(4),2,*got));
        auto big=made(5000);assert(!a.store.encode(*big));               // too many locks: refused, not cut off
        assert(a.store.remove(4)&&!a.store.exists(4)&&a.store.free()==free);Store c(f);assert(!c.store.exists(4)&&c.store.exists(3));
    }
    {   // Preset locks travel with their pattern; the pool is made again from the flash.
        FakeFlash f;Store a(f);auto p=made(40);auto& pool=a.store.pool();
        const auto sound=[](int n){PackedSound s{};s.name[0]=char('A'+n);s.machine=std::uint8_t(id_of(n));for(auto& g:s.value)for(auto& v:g)v=std::uint8_t(n*3);return s;};
        for(int i=0;i<40;++i)p->tracks[i%16].steps[i*7%64].sound=std::int16_t(pool.add(sound(i%16)));
        assert(pool.add(sound(3))==4&&pool.room()==SoundPool::size-16);
        assert(save(a.store,2,{{9,p.get()}}));
        Store b(f);b.store.pool().add(sound(20));assert(b.store.read(b.store.root(2),9,*got));   // other numbers, the same sounds
        for(int t=0;t<16;++t)for(int s=0;s<md::step_count;++s){
            const auto* x=pool.get(p->tracks[t].steps[s].sound);const auto* y=b.store.pool().get(got->tracks[t].steps[s].sound);
            assert(!x==!y&&(!x||!std::memcmp(x,y,sizeof *x)));
        }
        p->tracks[0].steps[63].sound=std::int16_t(pool.add(sound(16)));assert(!a.store.encode(*p));                // a seventeenth sound: refused
        pool.sweep();pool.keep(*got);const unsigned room=pool.room();pool.sweep();pool.keep(*p);assert(room<SoundPool::size&&pool.room()==SoundPool::size-17);
    }
    for(int old:{1,2,3}){   // Older records still load, as sixteen steps at 1X: 1 ended before the preset locks, 1 and 2 had six drive types.
        FakeFlash f;Store a(f);auto p=std::make_unique<Snapshot>();fill(*p,600,16);p->timing=md::default_timing();
        for(auto* m:{p->accent,p->slide})for(int i=0;i<18;++i)m[i]&=0xFFFF;
        if(old<3)for(int t=0;t<16;++t){auto& k=p->tracks[t];k.extra_base[0][6]=t%6;for(int s=0;s<16;++s)k.steps[s].extra_locks[0][6]=std::int8_t((t+s)%7-1);}
        PackedSound sound{};sound.name[0]='X';sound.machine=std::uint8_t(id_of(5));sound.value[4][6]=3;
        if(old>1)p->tracks[7].steps[9].sound=std::int16_t(a.store.pool().add(sound));
        assert(save(a.store,1,{{3,p.get()}}));
        const auto crc=[](const std::uint8_t* b,std::size_t n){std::uint32_t c=~0u;while(n--){c^=*b++;for(int i=0;i<8;++i)c=c&1?c>>1^0xEDB88320u:c>>1;}return ~c;};
        const auto put=[](std::uint8_t* b,std::uint32_t v){for(int i=0;i<4;++i)b[i]=std::uint8_t(v>>8*i);};
        const auto root=a.store.root(1);std::uint8_t* const r=f.bytes.data()+root.sector[3]*4096u;
        const auto bytes=older(*p,old,28,sound);assert(bytes.size()<=4096);const unsigned size=unsigned(bytes.size());
        std::memcpy(r,bytes.data(),size);r[8]=std::uint8_t(old);r[9]=0;r[10]=std::uint8_t(size);r[11]=std::uint8_t(size>>8);
        const std::uint32_t check=crc(r+8,size-8);put(r,0x54415045);put(r+4,check);
        for(unsigned s=0;s<ProjectStore::sectors;++s){
            auto* b=f.bytes.data()+s*4096;if(std::memcmp(b,"EPRJ",4))continue;
            put(b+offsetof(ProjectStore::Root,record)+12,check);put(b+4,crc(b+8,sizeof(ProjectStore::Root)-8));
        }
        p->timing.swing=64;                              // 28 % late was swing 64
        if(old<3){
            const auto type=[](auto& v){const int to[]={0,0,1,2,3,0};if(v>=0)v=static_cast<std::remove_reference_t<decltype(v)>>(to[v]);};
            for(auto& k:p->tracks){type(k.extra_base[0][6]);for(auto& s:k.steps)type(s.extra_locks[0][6]);}
            sound.value[4][6]=2;
        }
        Store b(f);assert(!b.store.read_only()&&b.store.exists(1)&&b.store.read(b.store.root(1),3,*got));
        if(old>1){const auto* x=b.store.pool().get(got->tracks[7].steps[9].sound);assert(x&&!std::memcmp(x,&sound,sizeof sound));p->tracks[7].steps[9].sound=got->tracks[7].steps[9].sound;}
        assert(same(*p,*got));
        assert(save(b.store,2,{{3,got.get()}})&&b.store.read(b.store.root(2),3,*got)&&same(*p,*got));     // and can be saved again
    }
    {   // Sixty-four steps full of the locks that a long pattern has: a velocity on every step of every track, and two more controls on eight tracks.
        FakeFlash f;Store a(f);auto p=made(0);
        for(int t=0;t<16;++t)for(int s=0;s<md::step_count;++s){auto& step=p->tracks[t].steps[s];step.trig=1;step.trigger_locks[1]=std::int8_t(roll(128));}
        for(int t=0;t<8;++t)for(int s=0;s<md::step_count;s+=2)for(int c=0;c<2;++c)p->tracks[t].steps[s].source_locks[c]=std::int8_t(roll(128));
        assert(save(a.store,0,{{0,p.get()}})&&a.store.read(a.store.root(0),0,*got)&&same(*p,*got));
    }
    {   // Libraries: whole pages, next to the projects; losing power leaves the old or the new list.
        std::vector<PackedSound> all(md::preset_slots),read(md::preset_slots);
        for(auto& s:all)for(auto& b:s.name)b=char(dice());
        FakeFlash f;{Store a(f);auto p=made(9);assert(save(a.store,0,{{0,p.get()}})&&a.store.write_library(ProjectStore::Presets,all.data(),200,sizeof(PackedSound)));}
        for(unsigned count:{0u,1u,58u,59u,60u,2048u}){
            Store a(f);assert(a.store.write_library(ProjectStore::Presets,all.data(),count,sizeof(PackedSound)));
            Store b(f);assert(b.store.read_library(ProjectStore::Presets,read.data(),md::preset_slots,sizeof(PackedSound))==count&&!std::memcmp(all.data(),read.data(),count*sizeof(PackedSound)));
            assert(b.store.newest()==0&&b.store.read_library(ProjectStore::Kits,read.data(),1,sizeof(PackedKit))==0);
        }
        {Store a(f);assert(a.store.write_library(ProjectStore::Presets,all.data(),70,sizeof(PackedSound)));f.erased=0;assert(a.store.write_library(ProjectStore::Presets,all.data(),71,sizeof(PackedSound))&&f.erased==2);}
        FakeFlash whole=f;long total;{Store s(whole);whole.steps=0;assert(s.store.write_library(ProjectStore::Presets,all.data(),72,sizeof(PackedSound)));total=whole.steps;}
        for(long at=0;at<total;++at){
            FakeFlash g=f;{Store s(g);g.power=at;assert(!s.store.write_library(ProjectStore::Presets,all.data(),72,sizeof(PackedSound)));g.power=-1;}
            Store s(g);const unsigned n=s.store.read_library(ProjectStore::Presets,read.data(),md::preset_slots,sizeof(PackedSound));
            assert((n==71||n==72)&&!std::memcmp(all.data(),read.data(),n*sizeof(PackedSound))&&s.store.read(s.store.root(0),0,*got));
        }
    }
    {   // Power fails at every step of a save, of a first save and of a delete.
        auto p=made(30),q=made(60),r=made(90);
        FakeFlash before;{Store s(before);assert(save(s.store,0,{{0,p.get()},{1,p.get()}}));assert(save(s.store,1,{{0,p.get()}}));for(int i=0;i<3;++i)assert(save(s.store,1,{{5,i&1?q.get():p.get()}}));}
        for(int kind=0;kind<3;++kind){
            const auto act=[&](ProjectStore& s){return kind==0?save(s,0,{{0,q.get()},{2,r.get()}}):kind==1?save(s,9,{{0,q.get()}}):s.remove(1);};
            FakeFlash whole=before;long total;{Store s(whole);whole.steps=0;assert(act(s.store));total=whole.steps;}
            assert(total>(kind==2?1:20));int old=0,fresh=0;
            for(long at=0;at<total;++at){
                FakeFlash f=before;{Store s(f);f.power=at;act(s.store);f.power=-1;assert(!f.open);}
                Store s(f);
                assert(s.store.exists(0)&&s.store.read(s.store.root(0),1,*got)&&same(*got,*p));
                if(kind==0){
                    const bool two=s.store.read(s.store.root(0),2,*got);
                    if(two){assert(same(*got,*r));++fresh;}else ++old;
                    assert(s.store.read(s.store.root(0),0,*got)&&same(*got,two?*q:*p));
                }else if(kind==1)assert(!s.store.exists(9)||(s.store.read(s.store.root(9),0,*got)&&same(*got,*q)));
                else if(s.store.exists(1))assert(s.store.read(s.store.root(1),5,*got)&&same(*got,*p)); // never an older version
                assert(act(s.store)||kind==2);                             // and it can be done again
            }
            if(kind==0)assert(old&&!fresh);                              // the last step completes the root
        }
    }
    {   // A broken sector is passed over; a full chip refuses and keeps what is there.
        FakeFlash f;f.broken=0;Store a(f);auto p=made(10);assert(save(a.store,0,{{0,p.get()}}));Store b(f);assert(b.store.read(b.store.root(0),0,*got)&&same(*p,*got));
        unsigned slot=1;bool room=true;
        for(;room;++slot)for(unsigned n=0;n<128&&room;n+=4){auto w=made(3),x=made(3),y=made(3),z=made(3);room=save(b.store,slot,{{n,w.get()},{n+1,x.get()},{n+2,y.get()},{n+3,z.get()}});}
        assert(b.store.free()<6);Store c(f);assert(c.store.exists(0)&&c.store.exists(1)&&c.store.free()==b.store.free());
        assert(c.store.read(c.store.root(0),0,*got)&&same(*p,*got));
    }
    {   // Saving again and again uses all sectors in turn.
        FakeFlash f;Store a(f);auto p=made(1),q=made(2);for(int i=0;i<384;++i)assert(save(a.store,0,{{0,i&1?p.get():q.get()}}));assert(f.erased==768);
        // Damage to the newest root goes back to an earlier whole one; other bytes never become a project.
        const auto number=a.store.root(0).number;
        for(unsigned s=0;s<ProjectStore::sectors;++s){auto* b=f.bytes.data()+s*4096;if(!std::memcmp(b,"EPRJ",4)&&!std::memcmp(b+12,&number,4))b[100]^=4;}
        Store b(f);assert(b.store.exists(0)&&b.store.root(0).number==number-1);
        // The same when a pattern of it is damaged: the save before it, not a project with a hole.
        f.bytes[b.store.root(0).sector[0]*4096u+50]^=1;Store d(f);assert(d.store.exists(0)&&d.store.root(0).number==number-2&&d.store.read(d.store.root(0),0,*got));
        FakeFlash noise;for(auto& x:noise.bytes)x=std::uint8_t(dice());Store c(noise);assert(c.store.newest()==-1&&save(c.store,0,{{0,p.get()}}));
    }
    std::puts("project store: ok");
}
