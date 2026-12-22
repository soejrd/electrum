// SPDX-License-Identifier: MIT
#include "store.h"
#include "../../../simulator/display/metadata.h"
#include <cstring>
namespace {
constexpr std::uint32_t root_magic=0x4A525045,record_magic=0x54415045;   // "EPRJ", "EPAT"
constexpr std::uint16_t root_version=1,record_version=3;   // record 2: preset locks, 3: four drive types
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
};
struct Reader {
    const std::uint8_t* at;const std::uint8_t* end;bool good=true;
    void u8(int& v){if(at==end){good=false;v=0;return;}v=*at++;}
    void u16(int& v){int a,b;u8(a);u8(b);v=a|b<<8;}
};
// The one list of what a record holds, for writing and reading alike.
template<class Io,class Pattern> void body(Io& io,Pattern& p,int& mutes){
    for(int i=0;i<32;++i)io.u8(p.pattern_name[i]);
    io.u16(p.tempo);io.u8(p.accent_amount);io.u16(mutes);
    for(int i=0;i<18;++i){io.u16(p.accent[i]);io.u16(p.slide[i]);}
    for(auto& page:p.master_base)for(auto& v:page)io.u8(v);
    for(auto& t:p.tracks){
        for(int c=0;c<8;++c){io.u8(t.source_base[c]);io.u8(t.trigger_base[c]);io.u8(t.filter_base[c]);io.u8(t.resonator_base[c]);io.u8(t.amp_base[c]);}
        for(auto& page:t.extra_base)for(auto& v:page)io.u8(v);
    }
}
constexpr int lock_count=72,drive_type_lock=5*8+6;
template<class Step> auto& lock(Step& s,int i){
    const int c=i&7;
    switch(i>>3){case 0:return s.source_locks[c];case 1:return s.trigger_locks[c];case 2:return s.filter_locks[c];case 3:return s.resonator_locks[c];case 4:return s.amp_locks[c];default:return s.extra_locks[(i>>3)-5][c];}
}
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
void bytes(const int (&from)[8],std::uint8_t (&to)[8]){for(int c=0;c<8;++c)to[c]=std::uint8_t(from[c]);}
void ints(const std::uint8_t (&from)[8],int (&to)[8]){for(int c=0;c<8;++c)to[c]=std::min<int>(from[c],127);}
void seal(std::uint8_t* r,unsigned size){
    put32(r,record_magic);r[8]=record_version&255;r[9]=record_version>>8;r[10]=std::uint8_t(size);r[11]=std::uint8_t(size>>8);
    put32(r+4,crc(r+8,size-8));
}
}
void pack(const md::TrackSnapshot& t,PackedSound& s){
    s.machine=std::uint8_t(id_of(t.machine));
    bytes(t.source_base,s.value[0]);bytes(t.filter_base,s.value[1]);bytes(t.resonator_base,s.value[2]);bytes(t.amp_base,s.value[3]);
    for(int x=0;x<3;++x)bytes(t.extra_base[x],s.value[4+x]);
}
void unpack(const PackedSound& s,md::TrackSnapshot& t){
    t.machine=machine_of(s.machine);
    ints(s.value[0],t.source_base);ints(s.value[1],t.filter_base);ints(s.value[2],t.resonator_base);ints(s.value[3],t.amp_base);
    for(int x=0;x<3;++x)ints(s.value[4+x],t.extra_base[x]);
}
void pack(const md::InstrumentSnapshot& p,PackedKit& k){
    for(int t=0;t<md::track_count;++t){
        PackedSound s{};pack(p.tracks[t],s);
        k.track[t].machine=s.machine;std::memcpy(k.track[t].value,s.value,sizeof s.value);bytes(p.tracks[t].extra_base[3],k.track[t].value[7]);
    }
    for(int g=0;g<md::global_page_count;++g)bytes(p.master_base[g],k.master[g]);
}
void unpack(const PackedKit& k,md::InstrumentSnapshot& p){
    for(int t=0;t<md::track_count;++t){
        PackedSound s{};s.machine=k.track[t].machine;std::memcpy(s.value,k.track[t].value,sizeof s.value);
        unpack(s,p.tracks[t]);ints(k.track[t].value[7],p.tracks[t].extra_base[3]);
    }
    for(int g=0;g<md::global_page_count;++g)ints(k.master[g],p.master_base[g]);
}

std::uint32_t ProjectStore::check(const std::uint8_t* r){return get32(r+4);}
bool ProjectStore::encode(const md::InstrumentSnapshot& p,unsigned swing){
    std::uint8_t* const r=m_.buffer;
    Writer w{r+record_header,r+sector_bytes};
    int mutes=0;
    for(int t=0;t<16;++t)mutes|=(p.tracks[t].muted>>1&1)<<t;
    body(w,p,mutes);w.u8(int(swing));
    for(const auto& t:p.tracks){
        int trigs=0;for(int s=0;s<16;++s)trigs|=(t.steps[s].trig!=0)<<s;
        w.u8(machines[t.machine].id);w.u16(trigs);
    }
    // Locks: only those that are set, as track and step, control, value; then the master locks.
    std::uint8_t* const counts=w.at;w.u16(0);w.u16(0);
    int locks=0,masters=0;
    for(int t=0;t<16;++t)for(int s=0;s<16;++s)for(int i=0;i<lock_count;++i)if(const int v=lock(p.tracks[t].steps[s],i);v>=0){w.u8(t<<4|s);w.u8(i);w.u8(v);++locks;}
    for(int s=0;s<16;++s)for(int g=0;g<md::global_page_count;++g)for(int c=0;c<8;++c)if(const int v=p.master_locks[s][g][c];v>=0){w.u8(s);w.u8(g*8+c);w.u8(v);++masters;}
    // Preset locks: the sounds they name, then track and step with the place in that list.
    int sounds[SoundPool::per_pattern],count=0,used=0;
    const auto place=[&](int n){int i=0;while(i<count&&sounds[i]!=n)++i;return i;};
    for(const auto& t:p.tracks)for(const auto& s:t.steps)if(m_.pool.get(s.sound)){
        ++used;
        if(place(s.sound)<count)continue;
        if(count==int(SoundPool::per_pattern))return false;
        sounds[count++]=s.sound;
    }
    w.u8(count);
    for(int i=0;i<count;++i){const auto* b=reinterpret_cast<const std::uint8_t*>(m_.pool.get(sounds[i]));for(unsigned n=0;n<sizeof(PackedSound);++n)w.u8(b[n]);}
    w.u16(used);
    for(int t=0;t<16;++t)for(int s=0;s<16;++s)if(const int n=p.tracks[t].steps[s].sound;m_.pool.get(n)){w.u8(t<<4|s);w.u8(place(n));}
    if(!w.good)return false;
    Writer c{counts,counts+4};c.u16(locks);c.u16(masters);
    seal(r,unsigned(w.at-r));
    return true;
}
bool ProjectStore::read(const Root& root,unsigned n,md::InstrumentSnapshot& p,std::uint8_t& swing) const {
    if(root.sector[n]>=sectors)return false;
    const std::uint8_t* const r=flash_.at(root.sector[n]*sector_bytes);
    const int version=r[8]|r[9]<<8;
    if(!record_good(r)||version<1||version>record_version)return false;
    Reader in{r+record_header,r+(r[10]|r[11]<<8)};
    std::memset(&p,0,sizeof p);
    int mutes=0,x=0;
    body(in,p,mutes);in.u8(x);swing=std::uint8_t(x);
    p.step=-1;p.queued=-1;p.tempo=std::clamp(p.tempo,30,300);p.accent_amount=std::min(p.accent_amount,15);
    for(auto& s:p.master_locks)for(auto& g:s)for(int& v:g)v=-1;
    for(int t=0;t<16;++t){
        auto& k=p.tracks[t];k.muted=(mutes>>t&1)<<1;
        int id=0,trigs=0;in.u8(id);in.u16(trigs);
        for(int m=0;m<machine_total;++m)if(machines[m].id==id)k.machine=m;
        for(int s=0;s<16;++s){k.steps[s].trig=trigs>>s&1;for(int i=0;i<lock_count;++i)lock(k.steps[s],i)=-1;}
    }
    if(version<3)for(auto& t:p.tracks)t.extra_base[0][6]=md::migrate_drive_type(t.extra_base[0][6]);
    int locks=0,masters=0;in.u16(locks);in.u16(masters);
    while(in.good&&locks--){int where,i,v;in.u8(where);in.u8(i);in.u8(v);if(!in.good||i>=lock_count)return false;if(version<3&&i==drive_type_lock)v=md::migrate_drive_type(v);lock(p.tracks[where>>4].steps[where&15],i)=v;}
    while(in.good&&masters-->0){int s,i,v;in.u8(s);in.u8(i);in.u8(v);if(!in.good||s>=16||i>=8*md::global_page_count)return false;p.master_locks[s][i>>3][i&7]=v;}
    if(version>1){
        int count=0,used=0,number[SoundPool::per_pattern];in.u8(count);
        if(!in.good||count>int(SoundPool::per_pattern))return false;
        for(int i=0;i<count;++i){
            PackedSound s;auto* b=reinterpret_cast<std::uint8_t*>(&s);
            for(unsigned n=0;n<sizeof s;++n){in.u8(x);b[n]=std::uint8_t(x);}
            if(!in.good)return false;
            if(version<3)s.value[4][6]=std::uint8_t(md::migrate_drive_type(s.value[4][6]));
            if(!(number[i]=m_.pool.add(s)))return false;
        }
        in.u16(used);
        while(in.good&&used-->0){int where,i;in.u8(where);in.u8(i);if(!in.good||i>=count)return false;p.tracks[where>>4].steps[where&15].sound=number[i];}
    }
    return in.good&&in.at==in.end;
}

bool ProjectStore::write_library(Library kind,const void* entries,unsigned count,unsigned bytes){
    const unsigned slot=slots+kind,each=(sector_bytes-page_header)/bytes;
    if(count>each*patterns)return false;
    start(exists(slot)?&m_.roots[slot]:nullptr);
    m_.draft.slot=std::uint8_t(slot);
    const auto* from=static_cast<const std::uint8_t*>(entries);
    for(unsigned n=0;n<patterns;++n){
        const unsigned here=std::min(count,each);
        if(!here){m_.draft.sector[n]=none;m_.draft.record[n]=0;continue;}
        m_.buffer[12]=std::uint8_t(kind);m_.buffer[13]=std::uint8_t(here);
        std::memcpy(m_.buffer+page_header,from,here*bytes);from+=here*bytes;count-=here;
        seal(m_.buffer,page_header+here*bytes);
        if(!put(n)){abandon();return false;}
    }
    return commit();
}
unsigned ProjectStore::read_library(Library kind,void* entries,unsigned most,unsigned bytes) const {
    if(!exists(slots+kind))return 0;
    const Root& r=m_.roots[slots+kind];
    auto* to=static_cast<std::uint8_t*>(entries);
    unsigned count=0;
    for(unsigned n=0;n<patterns&&r.sector[n]<sectors;++n){
        const std::uint8_t* const p=flash_.at(r.sector[n]*sector_bytes);
        if(!record_good(p)||p[12]!=kind||(p[10]|p[11]<<8)!=int(page_header+p[13]*bytes))continue;
        const unsigned here=std::min<unsigned>(p[13],most-count);
        std::memcpy(to+count*bytes,p+page_header,here*bytes);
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
