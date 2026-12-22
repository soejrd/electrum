// SPDX-License-Identifier: MIT
#include <iostream>
#include "core/pattern.h"
#include "core/catalog.h"
#include "core/instrument.h"
#include <cassert>
#include <cstring>
int main(){
    md::Pattern p;
    for(int t=0;t<16;++t){auto& track=p.tracks[t];track.machine=(t*3)%md::machine_count;
        for(int c=0;c<8;++c)track.source[c]=(t*8+c)%128;
        track.trigger={{t,127-t,1+t,t*6}};
        for(int s=0;s<16;++s){auto& step=track.steps[s];step.trig=s%2;step.source_locks[s%8]=(t+s)%128;step.trigger_locks={{s,127-s,1+s,s*6}};}
    }
    p.tempo=173;p.name.fill(0);std::strcpy(p.name.data(),"A \"quoted\" \\ name");
    p.master[0][1]=42;p.master_locks[3][1][0]=23;
    p.accent_amount=5;p.accent[0]=0x1111;p.accent[1]=4;p.accent[2+2]=0xF0F0;p.slide[0]=0x0808;p.mutes=0x8002;p.tracks[2].extra[0][1]=70;p.tracks[2].extra[1][3]=38;p.tracks[2].extra[3][0]=83;p.tracks[2].steps[5].extra_locks[2][7]=25;
    std::string json=md::encode_pattern(p),error;md::Pattern decoded;
    assert(md::decode_pattern(json,decoded,error));assert(md::encode_pattern(decoded)==json);
    for(int machine=0;machine<md::machine_count;++machine){p.tracks[0].machine=machine;assert(md::decode_pattern(md::encode_pattern(p),decoded,error));assert(decoded.tracks[0].machine==machine);}
    auto reject=[&](const std::string& bad){auto before=md::encode_pattern(decoded);assert(!md::decode_pattern(bad,decoded,error));assert(!error.empty());assert(md::encode_pattern(decoded)==before);};
    reject(json+"junk");reject(json.substr(0,json.size()/2));reject(std::string(256*1024+1,' '));
    for(auto pair:{std::pair<const char*,const char*>{"\"schema_version\":14","\"schema_version\":15"},{"\"schema_version\":14","\"schema_version\":true"},{"\"bpm\":173","\"bpm\":301"},{"\"bpm\":173","\"bpm\":173.0"},{"\"bpm\":173","\"bpm\":0173"},{"\"bpm\":173","\"bpm\":173,\"bpm\":120"},{"\"trig\":false","\"trig\":0"},{"\"source_locks\":[0,","\"source_locks\":[128,"},{"\"source_locks\":[0,","\"source_locks\":[-1,"},{"md:EFM_BD","md:UNKNOWN"}}){auto bad=json;auto pos=bad.find(pair.first);assert(pos!=std::string::npos);bad.replace(pos,std::strlen(pair.first),pair.second);reject(bad);}
    reject("{\"schema_version\":14}");
    {   // Schema 9 -> 10: CURVE became BIAS, PRE/POST became TONE, drive types were reordered.
        md::Pattern old=p;auto& fx=old.tracks[1].extra[0];fx[2]=10;fx[5]=0;fx[6]=1;old.tracks[1].steps[3].extra_locks[0][6]=2;old.tracks[1].steps[3].extra_locks[0][2]=5;
        std::string text=md::encode_pattern(old);auto at=text.find("\"schema_version\":14");assert(at!=std::string::npos);text.replace(at,19,"\"schema_version\":9");text.erase(text.find(",\"accent_amount\""));text+="}}\n";
        for(const char* key:{"\"trigger\":[","\"trigger_locks\":["})for(size_t from=0;(from=text.find(key,from))!=std::string::npos;){   // schema 9 stored four trigger values
            size_t open=from+std::strlen(key),close=text.find(']',open),pos=open;for(int n=0;n<4;++n)pos=text.find(',',pos)+1;
            text.erase(pos-1,close-pos+1);from=open;}
        md::Pattern migrated;if(!md::decode_pattern(text,migrated,error))std::cerr<<error<<"\n";const auto& m=migrated.tracks[1];
        assert(m.trigger[0]==1&&m.trigger[1]==126&&m.trigger[2]==0&&m.trigger[3]==29&&m.trigger[5]==32&&m.trigger[6]==64&&m.steps[3].trigger_locks[3]==22&&m.steps[3].trigger_locks[6]==-1);
        assert(m.extra[0][2]==64&&m.extra[0][5]==64&&m.extra[0][6]==0&&m.steps[3].extra_locks[0][6]==3&&m.steps[3].extra_locks[0][2]==-1);
        assert(md::encode_pattern(migrated).find("\"schema_version\":14")!=std::string::npos);
    }
    {   // Schema 13 -> 14: six drive types (SOFT SCRM DIST FUZZ FOLD HARD) became four (OVER RAT FUZZ FOLD).
        const int to[]={0,0,1,2,3,0};
        std::string text=md::encode_pattern(p);text.replace(text.find("\"schema_version\":14"),19,"\"schema_version\":13");
        const auto at=text.find(",0]",text.find("\"fx\":["))-1;      // TYPE is the seventh of eight
        const auto lock=text.find(",null]",text.find("\"fx_locks\":["))-4;
        for(int type=0;type<7;++type){
            std::string old=text;old.replace(lock,4,std::string(1,char('0'+type)));old[at]=char('0'+type);md::Pattern got;
            assert(md::decode_pattern(old,got,error)==(type<6));
            if(type<6)assert(got.tracks[0].extra[0][6]==to[type]&&got.tracks[0].steps[0].extra_locks[0][6]==to[type]&&got.tracks[1].steps[0].extra_locks[0][6]==-1);
        }
    }
    md::Pattern saved,edited=p;edited.tempo=142;
    auto kit=md::merge_pattern(saved,edited,md::PatternPart::Kit);assert(kit.tempo==saved.tempo);assert(kit.tracks[2].source==edited.tracks[2].source);assert(kit.tracks[2].trigger==saved.tracks[2].trigger);
    auto sequence=md::merge_pattern(saved,edited,md::PatternPart::Sequence);assert(sequence.tempo==142);assert(sequence.tracks[2].source==saved.tracks[2].source);assert(sequence.tracks[2].trigger==edited.tracks[2].trigger);
    assert(kit.master==edited.master&&kit.master_locks==saved.master_locks);assert(kit.tracks[2].extra==edited.tracks[2].extra);
    assert(sequence.master==saved.master&&sequence.master_locks==edited.master_locks);assert(sequence.tracks[2].extra==saved.tracks[2].extra);
    md::PatternHistory history;assert(!history.restore());history.saved(saved);assert(history.restore()->tempo==120);history.temporary(edited);assert(history.restore()->tempo==142);history.saved(kit);assert(history.restore()->tempo==142);assert(history.permanent()->tempo==120);
    md::Instrument instrument;md::Pattern capture;
    assert(instrument.input({md::CommandKind::SourceBase,0,0,0,1}));
    assert(instrument.begin_pattern());assert(!instrument.begin_pattern());assert(!instrument.finish_pattern(capture));
    instrument.render(nullptr,0);assert(instrument.finish_pattern(capture));assert(capture.tracks[0].source[0]==md::machine_defaults[0][0]+1);
    assert(instrument.input({md::CommandKind::Mute,0}));assert(instrument.input({md::CommandKind::Play}));
    assert(instrument.begin_pattern(&p));instrument.render(nullptr,0);assert(instrument.finish_pattern(capture));assert(md::encode_pattern(capture)==md::encode_pattern(p));
    md::InstrumentSnapshot state;instrument.snapshot(state);assert(state.playing);assert(state.tracks[0].muted==1); // transport and global mutes excluded
    assert(state.tracks[1].muted==2&&state.tracks[15].muted==2&&state.tracks[2].muted==0); // pattern mutes come with the pattern
    md::Pattern invalid=p;invalid.tracks[15].trigger[3]=128;assert(!instrument.begin_pattern(&invalid));
    // Whole replacement does not partially apply on an invalid last track.
    assert(instrument.begin_pattern());instrument.render(nullptr,0);assert(instrument.finish_pattern(capture));assert(md::encode_pattern(capture)==md::encode_pattern(p));
    auto other=p;other.tempo=90;other.tracks[5].source.fill(12);other.tracks[5].trigger.fill(44);
    assert(instrument.begin_pattern(&other,md::PatternPart::SourcePage,5));instrument.render(nullptr,0);assert(instrument.finish_pattern(capture));assert(capture.tracks[5].source==other.tracks[5].source);assert(capture.tracks[4].source==p.tracks[4].source);assert(capture.tempo==p.tempo);assert(capture.tracks[5].trigger==p.tracks[5].trigger);
    // Full queues reject a transfer without leaving its mailbox stuck.
    for(int i=0;i<256;++i)assert(instrument.input({md::CommandKind::SourceBase,0,0,0,1}));
    assert(!instrument.begin_pattern());instrument.render(nullptr,0);
    assert(instrument.begin_pattern());instrument.render(nullptr,0);assert(instrument.finish_pattern(capture));
    // Reload preserves the running transport cursor.
    float small[128];instrument.render(small,64);instrument.snapshot(state);int position=state.step;
    assert(instrument.begin_pattern(&p));instrument.render(nullptr,0);assert(instrument.finish_pattern(capture));instrument.snapshot(state);assert(state.playing&&state.step==position);
    // Callback sizes do not change restored sound or scheduling.
    md::Instrument a,b;md::Pattern result;
    assert(a.begin_pattern(&p));assert(b.begin_pattern(&p));a.render(nullptr,0);b.render(nullptr,0);a.finish_pattern(result);b.finish_pattern(result);
    a.input({md::CommandKind::Play});b.input({md::CommandKind::Play});
    float left[1024],right[1024];a.render(left,512);for(int i=0;i<512;i+=32)b.render(right+i*2,32);assert(!std::memcmp(left,right,sizeof left));
}
