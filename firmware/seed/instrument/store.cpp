// SPDX-License-Identifier: MIT
#include "store.h"
#include "../../../simulator/display/metadata.h"
#include <cstddef>
#include <cstring>
namespace {
constexpr std::uint32_t root_magic=0x4A525045,record_magic=0x54415045;   // "EPRJ", "EPAT"
constexpr std::uint16_t root_version=1,record_version=6;   // record 2: preset locks, 3: four drive types, 4: 64 steps and their timing,
// 5: hundredths on the SOURCE page, 6: on every page, in locks and in sounds. Written only when there are any, so that older firmware reads the rest
constexpr unsigned page_header=14;                                       // of a library page: the record header, kind, entries
constexpr unsigned record_header=12;                                     // magic, check, version, size
std::uint32_t crc(const std::uint8_t* p,std::size_t n){
    static constexpr std::uint32_t table[16]={0,0x1DB71064,0x3B6E20C8,0x26D930AC,0x76DC4190,0x6B6B51F4,0x4DB26158,0x5005713C,
        0xEDB88320,0xF00F9344,0xD6D6A3E8,0xCB61B38C,0x9B64C2B0,0x86D3D2D4,0xA00AE278,0xBDBDF21C};
    std::uint32_t c=~0u;
    while(n--){c^=*p++;c=c>>4^table[c&15];c=c>>4^table[c&15];}
    return ~c;
}
std::uint32_t get32(const std::uint8_t* p){return p[0]|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;}
void put32(std::uint8_t* p,std::uint32_t v){for(int i=0;i<4;++i)p[i]=std::uint8_t(v>>8*i);}

struct Writer {
    std::uint8_t* at;std::uint8_t* end;bool good=true;
    void u8(int v){if(at==end||v<0||v>255){good=false;return;}*at++=std::uint8_t(v);}
    void u16(int v){u8(v&255);u8(v>>8);}
    void steps(std::uint64_t v){              // which bytes are not zero, then those
        int some=0;for(int i=0;i<8;++i)some|=((v>>8*i&255)!=0)<<i;
        u8(some);for(int i=0;i<8;++i)if(some>>i&1)u8(int(v>>8*i&255));
    }
};
struct Reader {
    const std::uint8_t* at;const std::uint8_t* end;bool good=true;
    void u8(int& v){if(at==end){good=false;v=0;return;}v=*at++;}
    void u16(int& v){int a,b;u8(a);u8(b);v=a|b<<8;}
    void steps(std::uint64_t& v){int some,x;v=0;u8(some);for(int i=0;i<8;++i)if(some>>i&1){u8(x);v|=std::uint64_t(x)<<8*i;}}
};
// The one list of what a record holds, for writing and reading alike.
template<class Io,class Pattern> void body(Io& io,Pattern& p,int& mutes){
    for(int i=0;i<32;++i)io.u8(p.pattern_name[i]);
    io.u16(p.tempo);io.u8(p.accent_amount);io.u16(mutes);
}
template<class Io,class Pattern> void bases(Io& io,Pattern& p){
    for(auto& page:p.master_base)for(auto& v:page)io.u8(v);
    for(auto& t:p.tracks){
        for(int c=0;c<8;++c){io.u8(t.source_base[c]);io.u8(t.trigger_base[c]);io.u8(t.filter_base[c]);io.u8(t.resonator_base[c]);io.u8(t.amp_base[c]);}
        for(auto& page:t.extra_base)for(auto& v:page)io.u8(v);
    }
}
template<class Io,class T> void times(Io& io,T& t){
    io.u8(t.per_track);io.u8(t.length);io.u8(t.speed);io.u8(t.swing);io.u16(t.change);io.u16(t.reset);
    for(int i=0;i<16;++i){io.u8(t.track_length[i]);io.u8(t.track_speed[i]);}
}
// Without a look at each byte: this runs over every step of a pattern.
bool some(const void* p,std::size_t n){const auto* b=static_cast<const std::uint8_t*>(p);std::uint32_t all=0,w;for(std::size_t i=0;i<n;i+=4){std::memcpy(&w,b+i,4);all|=w;}return all!=0;}
constexpr std::size_t fine_locks=sizeof(md::StepSnapshot::source_lock_fine)+sizeof(md::StepSnapshot::page_lock_fine);
static_assert(offsetof(md::StepSnapshot,page_lock_fine)==offsetof(md::StepSnapshot,source_lock_fine)+8&&offsetof(md::TrackSnapshot,page_fine)==offsetof(md::TrackSnapshot,source_fine)+8);
bool has_fine(const md::InstrumentSnapshot& p){
    if(some(p.master_fine,sizeof p.master_fine)||some(p.master_lock_fine,sizeof p.master_lock_fine))return true;
    for(const auto& t:p.tracks){
        if(some(t.source_fine,sizeof t.source_fine+sizeof t.page_fine))return true;
        for(const auto& s:t.steps)if(some(s.source_lock_fine,fine_locks))return true;
    }
    return false;
}
// Eight bytes of hundredths: which are not zero, then those.
void put_eight(Writer& io,const void* from){const auto* v=static_cast<const std::uint8_t*>(from);int mask=0;for(int c=0;c<8;++c)mask|=(v[c]!=0)<<c;io.u8(mask);for(int c=0;c<8;++c)if(mask>>c&1)io.u8(v[c]);}
void take_eight(Reader& io,void* to){auto* v=static_cast<std::uint8_t*>(to);int mask=0,x=0;io.u8(mask);for(int c=0;c<8;++c)if(mask>>c&1){io.u8(x);if(x>99)io.good=false;v[c]=std::uint8_t(x);}}
// The pages of hundredths that belong together: which have any, then those.
template<int n> void put_pages(Writer& io,const std::int8_t (*const (&page)[n])[8]){int mask=0;for(int g=0;g<n;++g)mask|=int(some(page[g],8))<<g;io.u8(mask);for(int g=0;g<n;++g)if(mask>>g&1)put_eight(io,page[g]);}
template<int n> void take_pages(Reader& io,std::int8_t (*const (&page)[n])[8]){int mask=0;io.u8(mask);if(mask>>n)io.good=false;for(int g=0;g<n;++g)if(mask>>g&1)take_eight(io,page[g]);}
void put_fines(Writer& io,const md::InstrumentSnapshot& p){
    for(const auto& t:p.tracks){const std::int8_t (*const page[8])[8]={&t.source_fine,&t.page_fine[0],&t.page_fine[1],&t.page_fine[2],&t.page_fine[3],&t.page_fine[4],&t.page_fine[5],&t.page_fine[6]};put_pages(io,page);}
    const std::int8_t (*const page[4])[8]={&p.master_fine[0],&p.master_fine[1],&p.master_fine[2],&p.master_fine[3]};put_pages(io,page);
}
void take_fines(Reader& io,md::InstrumentSnapshot& p){
    for(auto& t:p.tracks){std::int8_t (*const page[8])[8]={&t.source_fine,&t.page_fine[0],&t.page_fine[1],&t.page_fine[2],&t.page_fine[3],&t.page_fine[4],&t.page_fine[5],&t.page_fine[6]};take_pages(io,page);}
    std::int8_t (*const page[4])[8]={&p.master_fine[0],&p.master_fine[1],&p.master_fine[2],&p.master_fine[3]};take_pages(io,page);
}
// A value at the end of its range has none: whatever the flash holds, nothing goes past it.
void fit(md::InstrumentSnapshot& p){
    const auto page=[](const int (&base)[8],std::int8_t (&fine)[8],const auto& most){for(int c=0;c<8;++c)if(base[c]>=most(c))fine[c]=0;};
    for(auto& t:p.tracks){
        page(t.source_base,t.source_fine,[](int){return 127;});
        for(int g=0;g<md::track_page_count;++g){auto* const base=g==0?&t.filter_base:g==1?&t.resonator_base:g==2?&t.amp_base:&t.extra_base[g-3];page(*base,t.page_fine[g],[g](int c){return md::fx_fine(g,c)?md::fx_max(g,c):0;});}
    }
    for(int g=0;g<md::global_page_count;++g)page(p.master_base[g],p.master_fine[g],[g](int c){return md::master_fine(g,c)?md::master_max(g,c):0;});
}
// Controls 0..71 are the locks of a step, 72 the place of its preset lock in the list of the record. The locks of
// the shared pages are 73..104 of the first track.
constexpr int sound_lock=72,master_lock=73,control_count=master_lock+8*md::global_page_count;
static_assert(control_count<=128);
constexpr int lock_count=72,drive_type_lock=5*8+6;
template<class Step> auto& lock(Step& s,int i){
    const int c=i&7;
    switch(i>>3){case 0:return s.source_locks[c];case 1:return s.trigger_locks[c];case 2:return s.filter_locks[c];case 3:return s.resonator_locks[c];case 4:return s.amp_locks[c];default:return s.extra_locks[(i>>3)-5][c];}
}
// The hundredths of lock i, 0..71.
template<class Step> auto* lock_fine(Step& s,int i){const int c=i&7,g=i>>3;return g==0?&s.source_lock_fine[c]:g==1?nullptr:&s.page_lock_fine[g-2][c];}
constexpr int machine_total=int(sizeof machines/sizeof *machines);
bool record_good(const std::uint8_t* r){
    if(get32(r)!=record_magic)return false;
    const unsigned size=r[10]|r[11]<<8;
    return size>=record_header&&size<=ProjectStore::sector_bytes&&get32(r+4)==crc(r+8,size-8);
}
}

int machine_of(unsigned id){for(int m=0;m<machine_total;++m)if(machines[m].id==id)return m;return 0;}
unsigned id_of(int machine){return machines[machine].id;}
namespace {
void parts(const std::int8_t (&from)[8],std::uint8_t (&to)[8]){for(int c=0;c<8;++c)to[c]=std::uint8_t(from[c]);}
void parts(const std::uint8_t (&from)[8],std::int8_t (&to)[8]){for(int c=0;c<8;++c)to[c]=std::int8_t(std::min<int>(from[c],99));}
void bytes(const int (&from)[8],std::uint8_t (&to)[8]){for(int c=0;c<8;++c)to[c]=std::uint8_t(from[c]);}
void ints(const std::uint8_t (&from)[8],int (&to)[8]){for(int c=0;c<8;++c)to[c]=std::min<int>(from[c],127);}
void seal(std::uint8_t* r,unsigned size,unsigned version=4){
    put32(r,record_magic);r[8]=std::uint8_t(version);r[9]=std::uint8_t(version>>8);r[10]=std::uint8_t(size);r[11]=std::uint8_t(size>>8);
    put32(r+4,crc(r+8,size-8));
}
}
void pack(const md::TrackSnapshot& t,PackedSound& s){
    s.machine=std::uint8_t(id_of(t.machine));
    bytes(t.source_base,s.value[0]);bytes(t.filter_base,s.value[1]);bytes(t.resonator_base,s.value[2]);bytes(t.amp_base,s.value[3]);
    for(int x=0;x<3;++x)bytes(t.extra_base[x],s.value[4+x]);
    parts(t.source_fine,s.fine[0]);for(int g=0;g<6;++g)parts(t.page_fine[g],s.fine[1+g]);
}
void unpack(const PackedSound& s,md::TrackSnapshot& t){
    t.machine=machine_of(s.machine);
    parts(s.fine[0],t.source_fine);for(int g=0;g<6;++g)parts(s.fine[1+g],t.page_fine[g]);
    ints(s.value[0],t.source_base);ints(s.value[1],t.filter_base);ints(s.value[2],t.resonator_base);ints(s.value[3],t.amp_base);
    for(int x=0;x<3;++x)ints(s.value[4+x],t.extra_base[x]);
}
void pack(const md::InstrumentSnapshot& p,PackedKit& k){
    for(int t=0;t<md::track_count;++t){
        PackedSound s{};pack(p.tracks[t],s);
        k.track[t].machine=s.machine;std::memcpy(k.track[t].value,s.value,sizeof s.value);bytes(p.tracks[t].extra_base[3],k.track[t].value[7]);
        std::memcpy(k.fine[t],s.fine,sizeof s.fine);parts(p.tracks[t].page_fine[6],k.fine[t][7]);
    }
    for(int g=0;g<md::global_page_count;++g){bytes(p.master_base[g],k.master[g]);parts(p.master_fine[g],k.master_fine[g]);}
}
void unpack(const PackedKit& k,md::InstrumentSnapshot& p){
    for(int t=0;t<md::track_count;++t){
        PackedSound s{};s.machine=k.track[t].machine;std::memcpy(s.value,k.track[t].value,sizeof s.value);std::memcpy(s.fine,k.fine[t],sizeof s.fine);
        unpack(s,p.tracks[t]);ints(k.track[t].value[7],p.tracks[t].extra_base[3]);parts(k.fine[t][7],p.tracks[t].page_fine[6]);
    }
    for(int g=0;g<md::global_page_count;++g){ints(k.master[g],p.master_base[g]);parts(k.master_fine[g],p.master_fine[g]);}
}

namespace {
// The sounds and locks of a record from version 4 on, to its end.
bool read_locks(Reader& in,md::InstrumentSnapshot& p,SoundPool& pool,bool fine){
    int count=0,x=0,number[SoundPool::per_pattern];in.u8(count);
    if(!in.good||count>int(SoundPool::per_pattern))return false;
    for(int i=0;i<count;++i){
        PackedSound s{};auto* b=reinterpret_cast<std::uint8_t*>(&s);
        for(unsigned n=0;n<whole_sound;++n){in.u8(x);b[n]=std::uint8_t(x);}
        if(fine)for(auto& page:s.fine)take_eight(in,page);
        if(!in.good||!(number[i]=pool.add(s)))return false;
    }
    const auto set=[&](int t,int i,int s,int v){
        if(!in.good||i>=(t?master_lock:control_count)||v>127)return false;
        if(i<lock_count)lock(p.tracks[t].steps[s],i)=std::int8_t(v);
        else if(i==sound_lock){if(v>=count)return false;p.tracks[t].steps[s].sound=std::int16_t(number[v]);}
        else p.master_locks[s][(i-master_lock)>>3][(i-master_lock)&7]=std::int8_t(v);
        return true;
    };
    const auto set_fine=[&](int t,int i,int s,int v){      // only on a lock that is there, and not past the end
        if(!in.good||i>=(t?master_lock:control_count)||i==sound_lock||v>99)return false;
        if(i<lock_count){auto& step=p.tracks[t].steps[s];auto* const to=lock_fine(step,i);if(!to)return false;if(lock(step,i)>=0&&lock(step,i)<127)*to=std::int8_t(v);}
        else{const int g=(i-master_lock)>>3,c=(i-master_lock)&7;if(p.master_locks[s][g][c]>=0&&p.master_locks[s][g][c]<127)p.master_lock_fine[s][g][c]=std::int8_t(v);}
        return true;
    };
    for(int list=0;list<(fine?2:1);++list){
    int groups=0,singles=0;in.u16(groups);in.u16(singles);
    while(in.good&&groups-->0){
        int head,v=0;in.u16(head);
        std::uint64_t mask=0;
        for(int g=0;g<md::max_pages;++g)if(head>>(11+g)&1){in.u16(x);mask|=std::uint64_t(x)<<16*g;}
        const bool equal=head>>15&1;if(equal)in.u8(v);
        for(int s=0;s<md::step_count;++s)if(mask>>s&1){if(!equal)in.u8(v);if(!(list?set_fine(head>>7&15,head&127,s,v):set(head>>7&15,head&127,s,v)))return false;}
    }
    while(in.good&&singles-->0){
        int a,b,c;in.u8(a);in.u8(b);in.u8(c);const unsigned one=unsigned(a|b<<8|c<<16);
        const int t=int(one>>6&15),i=int(one>>10&127),s=int(one&63),value=int(one>>17);
        if(!(list?set_fine(t,i,s,value):set(t,i,s,value)))return false;
    }
    }
    return in.good&&in.at==in.end;
}
}
std::uint32_t ProjectStore::check(const std::uint8_t* r){return get32(r+4);}
bool ProjectStore::encode(const md::InstrumentSnapshot& p){
    std::uint8_t* const r=m_.buffer;
    Writer w{r+record_header,r+sector_bytes};
    int mutes=0;
    for(int t=0;t<16;++t)mutes|=(p.tracks[t].muted>>1&1)<<t;
    bool fine=has_fine(p);
    if(!fine)for(const auto& t:p.tracks)for(const auto& s:t.steps)if(s.sound)if(const PackedSound* const sound=m_.pool.get(s.sound);sound&&some(sound->fine,sizeof sound->fine))fine=true;
    body(w,p,mutes);bases(w,p);if(fine)put_fines(w,p);times(w,p.timing);
    for(const auto* a:{p.accent,p.slide}){w.steps(a[0]);w.u16(int(a[1]&0xFFFF));for(int t=0;t<16;++t)if(a[1]>>t&1)w.steps(a[2+t]);}
    for(const auto& t:p.tracks){
        std::uint64_t trigs=0;for(int s=0;s<md::step_count;++s)trigs|=std::uint64_t(t.steps[s].trig!=0)<<s;
        w.u8(machines[t.machine].id);w.steps(trigs);
    }
    // Preset locks: the sounds they name; the steps have the place in that list.
    int sounds[SoundPool::per_pattern],count=0;
    const auto place=[&](int n){int i=0;while(i<count&&sounds[i]!=n)++i;return i;};
    for(const auto& t:p.tracks)for(const auto& s:t.steps)if(m_.pool.get(s.sound)){
        if(place(s.sound)<count)continue;
        if(count==int(SoundPool::per_pattern))return false;
        sounds[count++]=s.sound;
    }
    w.u8(count);
    for(int i=0;i<count;++i){const auto* b=reinterpret_cast<const std::uint8_t*>(m_.pool.get(sounds[i]));for(unsigned n=0;n<whole_sound;++n)w.u8(b[n]);if(fine)for(const auto& page:m_.pool.get(sounds[i])->fine)put_eight(w,page);}
    // The locks of one control on one track are a group: where, which steps, then their values, or one value for all.
    // When that takes more room, each is a single one: ten bits track and step, seven control, seven value.
    // Their hundredths are a second list of the same kind.
    for(int list=0;list<(fine?2:1);++list){
    std::uint8_t* const counts=w.at;w.u16(0);w.u16(0);
    int groups=0,singles=0;
    for(int pass=0;pass<2;++pass)for(int t=0;t<16;++t){
        const auto& steps=p.tracks[t].steps;
        std::uint64_t locked=0;
        for(int s=0;s<md::step_count;++s){
            if(list){if(some(steps[s].source_lock_fine,fine_locks))locked|=std::uint64_t(1)<<s;continue;}
            std::uint32_t all=~0u,word;const auto* b=reinterpret_cast<const std::uint8_t*>(steps[s].source_locks);
            for(int i=0;i<lock_count;i+=4){std::memcpy(&word,b+i,4);all&=word;}
            if(all!=~0u||steps[s].sound)locked|=std::uint64_t(1)<<s;
        }
        for(int i=0;i<(t?master_lock:control_count);++i){
            if(i<master_lock&&!locked)continue;
            if(list&&(i==sound_lock||(i>>3==1&&i<lock_count)))continue;
            const auto part=[&](int s){const int v=i<lock_count?*lock_fine(steps[s],i):p.master_lock_fine[s][(i-master_lock)>>3][(i-master_lock)&7];return v?v:-1;};
            std::uint8_t value[md::step_count];std::uint64_t mask=0;int n=0;bool equal=true;
            for(int s=0;s<md::step_count;++s){
                if(i<master_lock&&!(locked>>s&1))continue;
                const int v=list?part(s):i<lock_count?lock(steps[s],i):i==sound_lock?(m_.pool.get(steps[s].sound)?place(steps[s].sound):-1):p.master_locks[s][(i-master_lock)>>3][(i-master_lock)&7];
                if(v<0)continue;
                value[n]=std::uint8_t(v);equal&=v==value[0];++n;mask|=std::uint64_t(1)<<s;
            }
            if(!n)continue;
            int pages=0,page_count=0;for(int g=0;g<md::max_pages;++g)if(mask>>16*g&0xFFFF){pages|=1<<g;++page_count;}
            const bool group=2+2*page_count+(equal?1:n)<3*n;
            if(group!=(pass==0))continue;
            if(group){
                w.u16((t<<7|i)|pages<<11|int(equal)<<15);
                for(int g=0;g<md::max_pages;++g)if(pages>>g&1)w.u16(int(mask>>16*g&0xFFFF));
                for(int k=0;k<(equal?1:n);++k)w.u8(value[k]);
                ++groups;
            }else for(int s=0,k=0;s<md::step_count;++s)if(mask>>s&1){
                const unsigned x=unsigned(t<<6|s)|unsigned(i)<<10|unsigned(value[k++])<<17;
                w.u8(x&255);w.u8(x>>8&255);w.u8(x>>16&255);++singles;
            }
        }
    }
    if(!w.good)return false;
    Writer c{counts,counts+4};c.u16(groups);c.u16(singles);
    }
    seal(r,unsigned(w.at-r),fine?6:4);
    return true;
}
bool ProjectStore::read(const Root& root,unsigned n,md::InstrumentSnapshot& p) const {
    if(root.sector[n]>=sectors)return false;
    const std::uint8_t* const r=flash_.at(root.sector[n]*sector_bytes);
    const int version=r[8]|r[9]<<8;
    if(!record_good(r)||version<1||version>record_version)return false;
    Reader in{r+record_header,r+(r[10]|r[11]<<8)};
    std::memset(&p,0,sizeof p);
    int mutes=0,x=0;
    body(in,p,mutes);
    p.timing=md::default_timing();
    if(version<4)for(int i=0;i<18;++i){in.u16(x);p.accent[i]=unsigned(x);in.u16(x);p.slide[i]=unsigned(x);}
    bases(in,p);
    if(version==5)for(auto& t:p.tracks)take_eight(in,t.source_fine);
    if(version>=6)take_fines(in,p);
    if(version>=5)fit(p);
    if(version<4){in.u8(x);p.timing.swing=std::clamp(md::beat_swing(x),md::swing_least,md::swing_most);}
    else{
        times(in,p.timing);if(!md::valid_timing(p.timing))return false;
        for(auto* a:{p.accent,p.slide}){in.steps(a[0]);in.u16(x);a[1]=unsigned(x);for(int t=0;t<16;++t)if(x>>t&1)in.steps(a[2+t]);}
    }
    p.step=-1;std::fill_n(p.track_step,16,-1);p.queued=-1;p.tempo=std::clamp(p.tempo,30,300);p.accent_amount=std::min(p.accent_amount,15);
    std::memset(p.master_locks,-1,sizeof p.master_locks);
    for(int t=0;t<16;++t){
        auto& k=p.tracks[t];k.muted=(mutes>>t&1)<<1;
        int id=0;std::uint64_t trigs=0;in.u8(id);if(version<4){in.u16(x);trigs=unsigned(x);}else in.steps(trigs);
        for(int m=0;m<machine_total;++m)if(machines[m].id==id)k.machine=m;
        for(int s=0;s<md::step_count;++s){md::clear_step(k.steps[s]);k.steps[s].trig=trigs>>s&1;}
    }
    if(version<3)for(auto& t:p.tracks)t.extra_base[0][6]=md::migrate_drive_type(t.extra_base[0][6]);
    if(version>=4)return in.good&&read_locks(in,p,m_.pool,version>=6);
    int locks=0,masters=0;in.u16(locks);in.u16(masters);
    while(in.good&&locks--){int where,i,v;in.u8(where);in.u8(i);in.u8(v);if(!in.good||i>=lock_count)return false;if(version<3&&i==drive_type_lock)v=md::migrate_drive_type(v);if(v>127)return false;lock(p.tracks[where>>4].steps[where&15],i)=std::int8_t(v);}
    while(in.good&&masters-->0){int s,i,v;in.u8(s);in.u8(i);in.u8(v);if(!in.good||s>=16||i>=8*md::global_page_count||v>127)return false;p.master_locks[s][i>>3][i&7]=std::int8_t(v);}
    if(version>1){
        int count=0,used=0,number[SoundPool::per_pattern];in.u8(count);
        if(!in.good||count>int(SoundPool::per_pattern))return false;
        for(int i=0;i<count;++i){
            PackedSound s{};auto* b=reinterpret_cast<std::uint8_t*>(&s);
            for(unsigned n=0;n<whole_sound;++n){in.u8(x);b[n]=std::uint8_t(x);}
            if(!in.good)return false;
            if(version<3)s.value[4][6]=std::uint8_t(md::migrate_drive_type(s.value[4][6]));
            if(!(number[i]=m_.pool.add(s)))return false;
        }
        in.u16(used);
        while(in.good&&used-->0){int where,i;in.u8(where);in.u8(i);if(!in.good||i>=count)return false;p.tracks[where>>4].steps[where&15].sound=std::int16_t(number[i]);}
    }
    return in.good&&in.at==in.end;
}

bool ProjectStore::write_library(Library kind,const void* entries,unsigned count,unsigned bytes){
    const unsigned slot=slots+kind,small=kind==Presets?whole_sound:whole_kit;
    const auto fine=[&](const std::uint8_t* e){for(unsigned i=small;i<bytes;++i)if(e[i])return true;return false;};
    start(exists(slot)?&m_.roots[slot]:nullptr);
    m_.draft.slot=std::uint8_t(slot);
    const auto* from=static_cast<const std::uint8_t*>(entries);
    for(unsigned n=0;n<patterns;++n){
        // Entries go without their hundredths, as before, unless one of the page has any.
        unsigned here=std::min(count,(sector_bytes-page_header)/small),size=small;
        for(unsigned i=0;i<here;++i)if(fine(from+i*bytes)){size=bytes;here=std::min(count,(sector_bytes-page_header)/bytes);break;}
        if(!here){m_.draft.sector[n]=none;m_.draft.record[n]=0;continue;}
        m_.buffer[12]=std::uint8_t(kind);m_.buffer[13]=std::uint8_t(here);
        for(unsigned i=0;i<here;++i)std::memcpy(m_.buffer+page_header+i*size,from+i*bytes,size);
        from+=here*bytes;count-=here;
        seal(m_.buffer,page_header+here*size,size==bytes?6:4);
        if(!put(n)){abandon();return false;}
    }
    if(count){abandon();return false;}               // no room for all of them
    return commit();
}
unsigned ProjectStore::read_library(Library kind,void* entries,unsigned most,unsigned bytes) const {
    if(!exists(slots+kind))return 0;
    const Root& r=m_.roots[slots+kind];
    auto* to=static_cast<std::uint8_t*>(entries);
    unsigned count=0;
    for(unsigned n=0;n<patterns&&r.sector[n]<sectors;++n){
        const std::uint8_t* const p=flash_.at(r.sector[n]*sector_bytes);
        const unsigned size=(p[8]|p[9]<<8)>=6?bytes:kind==Presets?whole_sound:whole_kit;
        if(!record_good(p)||p[12]!=kind||(p[10]|p[11]<<8)!=int(page_header+p[13]*size))continue;
        const unsigned here=std::min<unsigned>(p[13],most-count);
        std::memset(to+count*bytes,0,here*bytes);
        for(unsigned i=0;i<here;++i)std::memcpy(to+(count+i)*bytes,p+page_header+i*size,size);
        if((p[8]|p[9]<<8)<3)for(unsigned i=count;i<count+here;++i){       // the six drive types of before
            const auto type=[](std::uint8_t& v){v=std::uint8_t(md::migrate_drive_type(v));};
            if(kind==Presets)type(reinterpret_cast<PackedSound*>(to)[i].value[4][6]);
            else for(auto& t:reinterpret_cast<PackedKit*>(to)[i].track)type(t.value[4][6]);
        }
        count+=here;
    }
    return count;
}

bool ProjectStore::root_at(unsigned sector,Root& r) const {
    const std::uint8_t* const p=flash_.at(sector*sector_bytes);
    if(get32(p)!=root_magic)return false;
    std::memcpy(&r,p,sizeof r);
    return r.size>=16&&r.size<=sector_bytes&&r.check==crc(p+8,r.size-8u);
}
void ProjectStore::scan(){
    std::memset(m_.roots,0,sizeof m_.roots);m_.pool.clear();
    number_=0;next_=0;newer_=false;writing_=false;
    for(unsigned s=0;s<sectors;++s){
        const std::uint8_t* const p=flash_.at(s*sector_bytes);
        m_.record[s]=record_good(p)?check(p):0;
        if(m_.record[s]&&(p[8]|p[9]<<8)>record_version)newer_=true;
    }
    // Of each slot the highest root whose patterns are all there.
    Root& r=m_.draft;
    for(unsigned s=0;s<sectors;++s){
        if(!root_at(s,r))continue;
        if(r.version>root_version){newer_=true;continue;}
        if(r.size!=sizeof(Root)||r.slot>=slots+libraries||r.current>=patterns)continue;
        if(r.number>=number_){number_=r.number;next_=(s+1)%sectors;}
        if(exists(r.slot)&&m_.roots[r.slot].number>r.number)continue;
        bool whole=true;
        for(unsigned n=0;n<patterns;++n)if(r.sector[n]!=none&&(r.sector[n]>=sectors||m_.record[r.sector[n]]!=r.record[n]))whole=false;
        if(whole)m_.roots[r.slot]=r;
    }
    count_used();
}
int ProjectStore::newest() const {
    int best=-1;
    for(unsigned s=0;s<slots;++s)if(exists(s)&&(best<0||m_.roots[s].number>m_.roots[best].number))best=int(s);
    return best;
}
void ProjectStore::count_used(){
    std::memset(m_.used,0,sizeof m_.used);
    for(unsigned slot=0;slot<slots+libraries;++slot)if(exists(slot))for(unsigned n=0;n<patterns;++n)if(m_.roots[slot].sector[n]<sectors)m_.used[m_.roots[slot].sector[n]]=1;
    Root& r=m_.draft;
    for(unsigned s=0;s<sectors;++s)if(!m_.used[s]&&root_at(s,r)&&r.slot<slots+libraries&&exists(r.slot)&&m_.roots[r.slot].number==r.number)m_.used[s]=1;
}
unsigned ProjectStore::free() const {unsigned n=0;for(auto u:m_.used)n+=!u;return n;}

int ProjectStore::write(const std::uint8_t* data,unsigned size){
    if(newer_)return -1;
    if(!writing_){writing_=true;flash_.begin();}
    int attempts=3;
    for(unsigned i=0;i<sectors&&attempts;++i){
        const unsigned s=(next_+i)%sectors;
        if(m_.used[s])continue;
        m_.used[s]=1;m_.record[s]=0;                 // also when it fails: not again until the next count
        if(flash_.erase(s*sector_bytes)&&flash_.program(s*sector_bytes,data,size)&&!std::memcmp(flash_.at(s*sector_bytes),data,size)){next_=(s+1)%sectors;return int(s);}
        --attempts;
    }
    return -1;
}
void ProjectStore::stop(){if(writing_){writing_=false;flash_.end();}}
void ProjectStore::start(const Root* from){
    Root& d=m_.draft;
    if(from)d=*from;
    else{std::memset(&d,0,sizeof d);for(auto& s:d.sector)s=none;}
}
bool ProjectStore::put(unsigned n){
    const std::uint32_t c=encoded_check();
    const unsigned size=m_.buffer[10]|m_.buffer[11]<<8;
    int s=-1;
    for(unsigned i=0;i<sectors&&s<0;++i)if(m_.used[i]&&m_.record[i]==c&&!std::memcmp(flash_.at(i*sector_bytes),m_.buffer,size))s=int(i);
    if(s<0){s=write(m_.buffer,size);if(s<0)return false;m_.record[s]=c;}
    m_.draft.sector[n]=std::uint16_t(s);m_.draft.record[n]=c;
    return true;
}
bool ProjectStore::commit(){
    Root& d=m_.draft;
    d.magic=root_magic;d.version=root_version;d.size=sizeof(Root);d.number=number_+1;d.spare=0;d.spare2=0;
    std::memcpy(m_.buffer,&d,sizeof d);
    d.check=crc(m_.buffer+8,sizeof d-8);put32(m_.buffer+4,d.check);
    const bool good=write(m_.buffer,sizeof d)>=0;
    ++number_;                                       // also after a failure: the number may be on the chip
    if(good)m_.roots[d.slot]=d;
    abandon();
    return good;
}
void ProjectStore::abandon(){stop();count_used();}
bool ProjectStore::remove(unsigned slot){
    if(newer_||!exists(slot))return false;
    // Older roots first, so that losing power halfway cannot bring one of them back.
    static const std::uint8_t zero[4]={};
    Root& r=m_.draft;
    writing_=true;flash_.begin();
    bool good=true;
    for(;good;){
        int oldest=-1;std::uint32_t number=0;
        for(unsigned s=0;s<sectors;++s)if(root_at(s,r)&&r.slot==slot&&(oldest<0||r.number<number)){oldest=int(s);number=r.number;}
        if(oldest<0)break;
        good=flash_.program(unsigned(oldest)*sector_bytes,zero,sizeof zero)&&get32(flash_.at(unsigned(oldest)*sector_bytes))==0;
    }
    if(good)m_.roots[slot].magic=0;
    stop();
    if(good)count_used();else scan();
    return good;
}
