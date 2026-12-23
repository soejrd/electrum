// SPDX-License-Identifier: MIT
#include "pattern.h"
#include "project.h"
#include "catalog.h"
#include <map>
#include <vector>
#include <stdexcept>
#include <cctype>
#include <sstream>
namespace md {
namespace {
constexpr size_t pattern_text_limit=1024*1024;
// Deliberately bounded JSON reader for the pattern format. Parsing and all heap
// use belong to the control/storage owner, never the audio callback.
struct Json {
    enum Kind { Object, Array, String, Integer, Boolean, Null } kind=Null;
    std::map<std::string,Json> object;
    std::vector<Json> array;
    std::string string;
    int integer=0;
    const Json& at(const char* key) const {
        if(kind!=Object || !object.count(key))throw std::runtime_error("Missing pattern field");
        return object.at(key);
    }
    int number()const{if(kind!=Integer)throw std::runtime_error("Expected integer");return integer;}
};
struct Reader {
    const std::string& s;size_t pos=0;
    [[noreturn]] void fail(){throw std::runtime_error("Invalid pattern JSON");}
    void space(){while(pos<s.size() && (s[pos]==' '||s[pos]=='\n'||s[pos]=='\r'||s[pos]=='\t'))++pos;}
    bool take(char c){space();if(pos<s.size()&&s[pos]==c){++pos;return true;}return false;}
    std::string string(){
        if(!take('"'))fail();std::string out;
        while(pos<s.size()){
            unsigned char c=s[pos++];if(c=='"')return out;if(c<32)fail();
            if(c=='\\'){
                if(pos==s.size())fail();c=s[pos++];
                if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';
                else if(c=='b')c='\b';else if(c=='f')c='\f';
                else if(c=='u'){
                    if(pos+4>s.size())fail();unsigned v=0;
                    for(int i=0;i<4;++i){char x=s[pos++];v*=16;if(x>='0'&&x<='9')v+=x-'0';else if(x>='a'&&x<='f')v+=x-'a'+10;else if(x>='A'&&x<='F')v+=x-'A'+10;else fail();}
                    if(v>127)fail();c=static_cast<unsigned char>(v);
                }else if(c!='"'&&c!='\\'&&c!='/')fail();
            }
            out+=static_cast<char>(c);
        }fail();
    }
    Json value(int depth=0){
        if(depth>12)fail();space();if(pos==s.size())fail();Json v;
        if(take('{')){v.kind=Json::Object;if(take('}'))return v;do{auto key=string();if(!take(':'))fail();auto entry=value(depth+1);if(!v.object.emplace(key,std::move(entry)).second)fail();}while(take(','));if(!take('}'))fail();}
        else if(take('[')){v.kind=Json::Array;if(take(']'))return v;do{if(v.array.size()>=256)fail();v.array.push_back(value(depth+1));}while(take(','));if(!take(']'))fail();}
        else if(s[pos]=='"'){v.kind=Json::String;v.string=string();}
        else if(s.compare(pos,4,"null")==0){pos+=4;v.kind=Json::Null;}
        else if(s.compare(pos,4,"true")==0){pos+=4;v.kind=Json::Boolean;v.integer=1;}
        else if(s.compare(pos,5,"false")==0){pos+=5;v.kind=Json::Boolean;}
        else {
            v.kind=Json::Integer;bool negative=take('-');if(pos==s.size()||!std::isdigit(static_cast<unsigned char>(s[pos])))fail();
            size_t start=pos;long n=0;
            while(pos<s.size()&&std::isdigit(static_cast<unsigned char>(s[pos]))){n=n*10+s[pos++]-'0';if(n>1000000)fail();}
            if(pos-start>1&&s[start]=='0')fail();v.integer=int(negative?-n:n);
        }return v;
    }
};
void fields(const Json& v,std::initializer_list<const char*> names){
    if(v.kind!=Json::Object||v.object.size()!=names.size())throw std::runtime_error("Unexpected pattern fields");
    for(auto key:names)v.at(key);
}
const std::vector<Json>& array(const Json& v,size_t n){if(v.kind!=Json::Array||v.array.size()!=n)throw std::runtime_error("Invalid pattern dimensions");return v.array;}
std::string machine_key(int i){return std::string(i>=tr808_first&&i<tr808_first+tr808_count?"tr808:":i==bohm_index?"bohm:":mono_models[i]>=0||i==2?"m2k:":"md:")+machine_names[i];}
template<class T,size_t N>void numbers(std::ostream& out,const std::array<T,N>& a,bool locks=false){out<<'[';for(size_t i=0;i<N;++i){if(i)out<<',';if(locks&&a[i]<0)out<<"null";else out<<int(a[i]);}out<<']';}
template<class T,size_t N>void read_numbers(const Json& v,std::array<T,N>& a,bool locks=false){
    const auto& values=array(v,N);
    for(size_t i=0;i<N;++i){
        if(locks&&values[i].kind==Json::Null){a[i]=T(-1);continue;}
        const int n=values[i].number();
        if(locks&&n<0)throw std::runtime_error("Absent locks must be null");
        if(locks&&n>127)throw std::runtime_error("Lock out of range");
        a[i]=T(n);
    }
}
// ACCENT and SLIDE: hexadecimal since schema 15, for 64 steps; sixteen-bit numbers before.
void masks(std::ostream& out,const StepMasks& a){out<<'[';for(size_t i=0;i<a.size();++i)out<<(i?",\"":"\"")<<std::hex<<a[i]<<std::dec<<'"';out<<']';}
void read_masks(const Json& v,StepMasks& a,bool hex){
    const auto& values=array(v,a.size());
    for(size_t i=0;i<a.size();++i){
        if(!hex){const int n=values[i].number();if(n<0||n>65535)throw std::runtime_error("Step pattern out of range");a[i]=unsigned(n);continue;}
        const auto& text=values[i].string;
        if(values[i].kind!=Json::String||text.empty()||text.size()>16)throw std::runtime_error("Invalid step pattern");
        a[i]=0;
        for(char c:text){const int d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;if(d<0)throw std::runtime_error("Invalid step pattern");a[i]=a[i]<<4|unsigned(d);}
    }
}
bool plain(const PatternStep& s){
    for(const auto& l:s.extra_locks)if(l!=no_locks)return false;
    return !s.trig&&s.source_locks==no_locks&&s.trigger_locks==no_locks&&s.filter_locks==no_locks&&s.resonator_locks==no_locks&&s.amp_locks==no_locks;
}
// Files hold whole pages, up to the last one with something in it.
template<class Steps,class Empty>int stored_steps(const Steps& steps,Empty empty){int n=pattern_steps;while(n>page_steps&&empty(steps[size_t(n-1)]))--n;return (n+page_steps-1)/page_steps*page_steps;}
int stored_steps(const Json& v,int version){
    const int n=int(v.array.size());
    if(v.kind!=Json::Array||n<page_steps||n>pattern_steps||n%page_steps||(version<15&&n!=page_steps))throw std::runtime_error("Invalid pattern dimensions");
    return n;
}
}
bool valid_pattern(const Pattern& p){
    if(p.tempo<30||p.tempo>300||p.name.back()!=0||p.accent_amount<0||p.accent_amount>15||p.mutes<0||p.mutes>65535)return false;
    if(p.accent[1]>65535||p.slide[1]>65535||!valid_timing(p.timing))return false;
    for(int page=0;page<global_page_count;++page)for(int c=0;c<8;++c){if(p.master[page][c]<master_min(page,c)||p.master[page][c]>master_max(page,c))return false;for(const auto& s:p.master_locks)if(s[page][c]!=-1&&(s[page][c]<master_min(page,c)||s[page][c]>master_max(page,c)))return false;}
    bool ended=false;for(char c:p.name){if(!c){ended=true;continue;}if(ended||c<32||c>126)return false;}
    for(const auto& t:p.tracks){
        if(t.machine<0||t.machine>=machine_count)return false;
        for(int page=0;page<4;++page)for(int c=0;c<8;++c)if(t.extra[page][c]<fx_min(page+3,c)||t.extra[page][c]>fx_max(page+3,c))return false;
        for(int page=0;page<3;++page)for(int c=0;c<8;++c){int v=page==2?t.amp[c]:page?t.resonator[c]:t.filter[c];if(v<fx_min(page,c)||v>fx_max(page,c))return false;}
        for(int v:t.source)if(v<0||v>127)return false;
        for(int c=0;c<trigger_count;++c)if(t.trigger[c]<0||t.trigger[c]>127)return false;
        for(const auto& step:t.steps){
            if(step.trig!=0&&step.trig!=1)return false;
            for(int page=0;page<4;++page)for(int c=0;c<8;++c){int v=step.extra_locks[page][c];if(v!=-1&&(v<fx_min(page+3,c)||v>fx_max(page+3,c)))return false;}
            for(int page=0;page<3;++page)for(int c=0;c<8;++c){int v=page==2?step.amp_locks[c]:page?step.resonator_locks[c]:step.filter_locks[c];if(v!=-1&&(v<fx_min(page,c)||v>fx_max(page,c)))return false;}
            for(int v:step.source_locks)if(v< -1||v>127)return false;
            for(int c=0;c<trigger_count;++c){int v=step.trigger_locks[c];if(v!= -1&&(v<0||v>127))return false;}
        }
    }return true;
}
std::string encode_pattern(const Pattern& p){
    if(!valid_pattern(p))throw std::runtime_error("Invalid pattern values");
    std::ostringstream o;o<<"{\"schema_version\":15,\"name\":\"";
    for(char c:p.name){if(!c)break;if(c=='"'||c=='\\')o<<'\\';o<<c;}
    o<<"\",\"kit\":{\"tracks\":[";
    for(int t=0;t<16;++t){if(t)o<<',';o<<"{\"machine\":\""<<machine_key(p.tracks[t].machine)<<"\",\"source\":";numbers(o,p.tracks[t].source);o<<",\"filter\":";numbers(o,p.tracks[t].filter);o<<",\"resonator\":";numbers(o,p.tracks[t].resonator);o<<",\"amp\":";numbers(o,p.tracks[t].amp);for(int page=0;page<4;++page){o<<",\""<<(page==0?"fx":page==1?"lfo1":page==2?"lfo2":"level")<<"\":";numbers(o,p.tracks[t].extra[page]);}o<<'}';}
    o<<"],\"master\":[";numbers(o,p.master[0]);o<<',';numbers(o,p.master[1]);o<<"],\"send_fx\":[";numbers(o,p.master[2]);o<<',';numbers(o,p.master[3]);o<<"]},\"sequence\":{\"bpm\":"<<p.tempo<<",\"tracks\":[";
    for(int t=0;t<16;++t){if(t)o<<',';o<<"{\"trigger\":";numbers(o,p.tracks[t].trigger);o<<",\"length\":"<<p.timing.track_length[t]<<",\"speed\":"<<p.timing.track_speed[t]<<",\"steps\":[";
        for(int s=0,n=stored_steps(p.tracks[t].steps,plain);s<n;++s){if(s)o<<',';const auto& step=p.tracks[t].steps[s];o<<"{\"trig\":"<<(step.trig?"true":"false")<<",\"source_locks\":";numbers(o,step.source_locks,true);o<<",\"trigger_locks\":";numbers(o,step.trigger_locks,true);o<<",\"filter_locks\":";numbers(o,step.filter_locks,true);o<<",\"resonator_locks\":";numbers(o,step.resonator_locks,true);o<<",\"amp_locks\":";numbers(o,step.amp_locks,true);for(int page=0;page<4;++page){o<<",\""<<(page==0?"fx_locks":page==1?"lfo1_locks":page==2?"lfo2_locks":"level_locks")<<"\":";numbers(o,step.extra_locks[page],true);}o<<'}';}o<<"]}";
    }
    const int masters=stored_steps(p.master_locks,[](const auto& s){for(const auto& l:s)if(l!=no_locks)return false;return true;});
    o<<"],\"master_locks\":[";for(int step=0;step<masters;++step){if(step)o<<',';o<<'[';numbers(o,p.master_locks[step][0],true);o<<',';numbers(o,p.master_locks[step][1],true);o<<']';}o<<"],\"send_fx_locks\":[";for(int step=0;step<masters;++step){if(step)o<<',';o<<'[';numbers(o,p.master_locks[step][2],true);o<<',';numbers(o,p.master_locks[step][3],true);o<<']';}o<<"],\"accent_amount\":"<<p.accent_amount<<",\"accent\":";masks(o,p.accent);o<<",\"slide\":";masks(o,p.slide);o<<",\"mutes\":"<<p.mutes
        <<",\"timing\":{\"per_track\":"<<(p.timing.per_track?"true":"false")<<",\"length\":"<<p.timing.length<<",\"speed\":"<<p.timing.speed<<",\"change\":"<<p.timing.change<<",\"reset\":"<<p.timing.reset<<",\"swing\":"<<p.timing.swing<<"}}}\n";return o.str();
}
bool decode_pattern(const std::string& text,Pattern& out,std::string& error){
    try{
        if(text.size()>pattern_text_limit)throw std::runtime_error("Pattern file too large");
        Reader reader{text};auto root=reader.value();reader.space();if(reader.pos!=text.size())reader.fail();
        fields(root,{"schema_version","name","kit","sequence"});int version=root.at("schema_version").number();if(version<1||version>15)throw std::runtime_error("Unsupported pattern version");
        Pattern p;const auto& name=root.at("name");if(name.kind!=Json::String||name.string.size()>32)throw std::runtime_error("Invalid pattern name");for(unsigned char c:name.string)if(c<32||c>126)throw std::runtime_error("Invalid pattern name");p.name.fill(0);std::copy(name.string.begin(),name.string.end(),p.name.begin());
        auto& kit=root.at("kit");if(version>=9)fields(kit,{"tracks","master","send_fx"});else if(version>=8)fields(kit,{"tracks","master"});else fields(kit,{"tracks"});const auto& kits=array(kit.at("tracks"),16);
        auto& seq=root.at("sequence");if(version>=15)fields(seq,{"bpm","tracks","master_locks","send_fx_locks","accent_amount","accent","slide","mutes","timing"});else if(version>=13)fields(seq,{"bpm","tracks","master_locks","send_fx_locks","accent_amount","accent","slide","mutes"});else if(version>=11)fields(seq,{"bpm","tracks","master_locks","send_fx_locks","accent_amount","accent","slide"});else if(version>=9)fields(seq,{"bpm","tracks","master_locks","send_fx_locks"});else if(version>=8)fields(seq,{"bpm","tracks","master_locks"});else fields(seq,{"bpm","tracks"});p.tempo=seq.at("bpm").number();const auto& tracks=array(seq.at("tracks"),16);
        for(int t=0;t<16;++t){if(version==1)fields(kits[t],{"machine","source"});else if(version>=8)fields(kits[t],{"machine","source","filter","resonator","amp","fx","lfo1","lfo2","level"});else if(version>=5)fields(kits[t],{"machine","source","filter","resonator","amp"});else fields(kits[t],{"machine","source","filter","resonator"});const auto& key=kits[t].at("machine");if(key.kind!=Json::String)throw std::runtime_error("Invalid machine key");int m=0;while(m<machine_count&&machine_key(m)!=key.string)++m;if(m==machine_count)throw std::runtime_error("Unknown machine");p.tracks[t].machine=m;read_numbers(kits[t].at("source"),p.tracks[t].source);if(version>=5)read_numbers(kits[t].at("amp"),p.tracks[t].amp);if(version>=2){read_numbers(kits[t].at("filter"),p.tracks[t].filter);read_numbers(kits[t].at("resonator"),p.tracks[t].resonator);
                if(version==2){int keyf=p.tracks[t].resonator[7];if(keyf<0||keyf>127)throw std::runtime_error("Legacy KEYF out of range");p.tracks[t].resonator[7]=0;}}
            if(version>=15)fields(tracks[t],{"trigger","length","speed","steps"});else fields(tracks[t],{"trigger","steps"});if(version>=12)read_numbers(tracks[t].at("trigger"),p.tracks[t].trigger);
            else{std::array<int,4> old{};read_numbers(tracks[t].at("trigger"),old);p.tracks[t].trigger={old[0],old[1],migrate_len(old[2]),migrate_cond(old[3]),trigger_defaults[4],trigger_defaults[5],trigger_defaults[6],trigger_defaults[7]};if(old[2]<1||old[2]>127||old[3]<0||old[3]>100||old[0]<0||old[0]>127||old[1]<0||old[1]>127)throw std::runtime_error("Legacy trigger values out of range");}const auto& steps=tracks[t].at("steps").array;const int count=stored_steps(tracks[t].at("steps"),version);
            for(int s=0;s<count;++s){if(version==1)fields(steps[s],{"trig","source_locks","trigger_locks"});else if(version>=8)fields(steps[s],{"trig","source_locks","trigger_locks","filter_locks","resonator_locks","amp_locks","fx_locks","lfo1_locks","lfo2_locks","level_locks"});else if(version>=5)fields(steps[s],{"trig","source_locks","trigger_locks","filter_locks","resonator_locks","amp_locks"});else fields(steps[s],{"trig","source_locks","trigger_locks","filter_locks","resonator_locks"});const auto& trig=steps[s].at("trig");if(trig.kind!=Json::Boolean)throw std::runtime_error("Invalid trig");p.tracks[t].steps[s].trig=trig.integer;if(version>=5)read_numbers(steps[s].at("amp_locks"),p.tracks[t].steps[s].amp_locks,true);read_numbers(steps[s].at("source_locks"),p.tracks[t].steps[s].source_locks,true);if(version>=12)read_numbers(steps[s].at("trigger_locks"),p.tracks[t].steps[s].trigger_locks,true);
                else{std::array<int,4> old{};read_numbers(steps[s].at("trigger_locks"),old,true);if((old[2]!=-1&&(old[2]<1||old[2]>127))||old[3]>100||old[0]>127||old[1]>127)throw std::runtime_error("Legacy trigger lock out of range");
                    auto& out=p.tracks[t].steps[s].trigger_locks;out.fill(-1);out[0]=std::int8_t(old[0]);out[1]=std::int8_t(old[1]);out[2]=std::int8_t(old[2]<0?-1:migrate_len(old[2]));out[3]=std::int8_t(old[3]<0?-1:migrate_cond(old[3]));}if(version>=2){read_numbers(steps[s].at("filter_locks"),p.tracks[t].steps[s].filter_locks,true);read_numbers(steps[s].at("resonator_locks"),p.tracks[t].steps[s].resonator_locks,true);
                    if(version==2){int keyf=p.tracks[t].steps[s].resonator_locks[7];if(keyf< -1||keyf>127)throw std::runtime_error("Legacy KEYF lock out of range");p.tracks[t].steps[s].resonator_locks[7]=-1;}}}
        }
        if(version>=8){
            const auto& master=array(kit.at("master"),2);for(int page=0;page<2;++page)read_numbers(master[page],p.master[page]);
            const auto& ml=seq.at("master_locks").array;for(int step=0,n=stored_steps(seq.at("master_locks"),version);step<n;++step){const auto& pages=array(ml[step],2);for(int page=0;page<2;++page)read_numbers(pages[page],p.master_locks[step][page],true);}
            const char* bases[]={"fx","lfo1","lfo2","level"};const char* locks[]={"fx_locks","lfo1_locks","lfo2_locks","level_locks"};
            for(int t=0;t<16;++t)for(int page=0;page<4;++page){read_numbers(kits[t].at(bases[page]),p.tracks[t].extra[page]);const auto& steps=tracks[t].at("steps").array;for(size_t step=0;step<steps.size();++step)read_numbers(steps[step].at(locks[page]),p.tracks[t].steps[step].extra_locks[page],true);}
        }
        if(version>=10&&version<14)for(auto& track:p.tracks){
            const auto type=[](auto& v){if(v>5)throw std::runtime_error("Legacy drive type out of range");v=std::int8_t(migrate_drive_type(v));};
            type(track.extra[0][6]);for(auto& step:track.steps)type(step.extra_locks[0][6]);
        }
        if(version==8)for(auto& track:p.tracks){
            for(int c=5;c<8;++c){if(track.extra[0][c]!=0)throw std::runtime_error("Legacy FX reserved value");for(auto& step:track.steps)if(step.extra_locks[0][c]!=-1&&step.extra_locks[0][c]!=0)throw std::runtime_error("Legacy FX reserved lock");}
            track.extra[0][5]=1;for(auto& step:track.steps)step.extra_locks[0][5]=step.extra_locks[0][6]=-1;
        }
        if(version>=9){
            const auto& send=array(kit.at("send_fx"),2);for(int page=0;page<2;++page)read_numbers(send[page],p.master[page+2]);
            const auto& locks=seq.at("send_fx_locks").array;for(int step=0,n=stored_steps(seq.at("send_fx_locks"),version);step<n;++step){const auto& pages=array(locks[step],2);for(int page=0;page<2;++page)read_numbers(pages[page],p.master_locks[step][page+2],true);}
        }
        if(version>=11){p.accent_amount=seq.at("accent_amount").number();read_masks(seq.at("accent"),p.accent,version>=15);read_masks(seq.at("slide"),p.slide,version>=15);}
        if(version>=13)p.mutes=seq.at("mutes").number();
        if(version>=15){       // before, every pattern had sixteen steps at 1X
            const auto& t=seq.at("timing");fields(t,{"per_track","length","speed","change","reset","swing"});
            if(t.at("per_track").kind!=Json::Boolean)throw std::runtime_error("Invalid timing");
            auto& to=p.timing;to.per_track=t.at("per_track").integer;to.length=t.at("length").number();to.speed=t.at("speed").number();
            to.change=t.at("change").number();to.reset=t.at("reset").number();to.swing=t.at("swing").number();
            for(int i=0;i<16;++i){to.track_length[i]=tracks[i].at("length").number();to.track_speed[i]=tracks[i].at("speed").number();}
        }
        // D.RET/R.RET left MASTER: each effect's VOL is its return level. Older files stored 100 here.
        p.master[0][2]=p.master[0][3]=0;for(auto& s:p.master_locks)s[0][2]=s[0][3]=-1;
        if(!valid_pattern(p))throw std::runtime_error("Pattern values out of range");
        if(version==5)for(auto& track:p.tracks){track.amp[4]=migrate_amp_frequency(track.amp[4]);for(auto& step:track.steps)if(step.amp_locks[4]>=0)step.amp_locks[4]=std::int8_t(migrate_amp_frequency(step.amp_locks[4]));}
        if(version>=2&&version<4)for(auto& track:p.tracks){
            track.filter[2]=std::max(track.filter[2],track.filter[3]);
            track.filter[3]=track.filter[7]=0;track.resonator[7]=64;
            for(auto& step:track.steps){
                step.filter_locks[2]=std::max(step.filter_locks[2],step.filter_locks[3]);
                step.filter_locks[3]=step.filter_locks[7]=-1;step.resonator_locks[7]=-1;
            }
        }
        if(version==6){
            auto migrate=[](int v){if(v<9)return v;float hz=.25f*std::pow(40000.f,(v-9)/118.f);return std::clamp(9+int(std::lround(118.f*std::log(hz/.25f)/std::log(12000.f))),9,127);};
            for(auto& track:p.tracks){track.amp[4]=migrate(track.amp[4]);for(auto& step:track.steps)if(step.amp_locks[4]>=0)step.amp_locks[4]=std::int8_t(migrate(step.amp_locks[4]));}
        }
        if(version<10)for(auto& track:p.tracks){
            // Schema 10: CURVE became BIAS, PRE/POST became TONE, drive types were reordered, BITS is new.
            const int type_map[3]={0,0,3};   // SOFT HARD FOLD, as schema 14 has them
            track.extra[0][2]=64;track.extra[0][5]=64;track.extra[0][6]=type_map[std::clamp(track.extra[0][6],0,2)];
            for(auto& step:track.steps){auto& l=step.extra_locks[0];l[2]=l[5]=-1;if(l[6]>=0)l[6]=std::int8_t(type_map[std::clamp<int>(l[6],0,2)]);}
        }
        out=p;error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
std::string encode_preset(const Preset& preset){
    const auto& t=preset.sound;std::ostringstream o;o<<"{\"preset_version\":2,\"name\":\"";
    for(char c:preset.name){if(!c)break;if(c<32||c>126||c=='"'||c=='\\')throw std::runtime_error("Invalid preset name");o<<c;}
    o<<"\",\"machine\":\""<<machine_key(t.machine)<<"\",\"source\":";numbers(o,t.source);o<<",\"filter\":";numbers(o,t.filter);o<<",\"resonator\":";numbers(o,t.resonator);o<<",\"amp\":";numbers(o,t.amp);
    o<<",\"fx\":";numbers(o,t.extra[0]);o<<",\"lfo1\":";numbers(o,t.extra[1]);o<<",\"lfo2\":";numbers(o,t.extra[2]);o<<'}';return o.str();
}
bool decode_preset(const std::string& text,Preset& out,std::string& error){
    try{
        if(text.size()>4096)throw std::runtime_error("Preset too large");
        Reader reader{text};auto root=reader.value();reader.space();if(reader.pos!=text.size())reader.fail();
        fields(root,{"preset_version","name","machine","source","filter","resonator","amp","fx","lfo1","lfo2"});
        const int version=root.at("preset_version").number();if(version<1||version>2)throw std::runtime_error("Unsupported preset version");
        const auto& name=root.at("name");if(name.kind!=Json::String||name.string.empty()||name.string.size()>std::size_t(title_length))throw std::runtime_error("Invalid preset name");
        for(unsigned char c:name.string)if(c<32||c>126||c=='"'||c=='\\')throw std::runtime_error("Invalid preset name");
        Preset p;std::copy(name.string.begin(),name.string.end(),p.name.begin());
        const auto& key=root.at("machine");int machine=-1;
        for(int m=0;m<machine_count;++m)if(key.kind==Json::String&&key.string==machine_key(m))machine=m;
        if(machine<0)throw std::runtime_error("Unknown machine");
        auto& t=p.sound;t.machine=machine;
        read_numbers(root.at("source"),t.source);read_numbers(root.at("filter"),t.filter);read_numbers(root.at("resonator"),t.resonator);read_numbers(root.at("amp"),t.amp);
        read_numbers(root.at("fx"),t.extra[0]);read_numbers(root.at("lfo1"),t.extra[1]);read_numbers(root.at("lfo2"),t.extra[2]);
        if(version<2)t.extra[0][6]=t.extra[0][6]>5?127:migrate_drive_type(t.extra[0][6]);
        Pattern check;check.tracks[0]=t;if(!valid_pattern(check))throw std::runtime_error("Preset values out of range");
        out=p;error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
Pattern merge_pattern(const Pattern& saved,const Pattern& current,PatternPart part){
    if(part==PatternPart::Whole)return current;
    Pattern result=saved;
    if(part==PatternPart::Kit)result.master=current.master;
    if(part==PatternPart::Sequence)result.master_locks=current.master_locks;
    if(part==PatternPart::Sequence){result.tempo=current.tempo;result.accent_amount=current.accent_amount;result.accent=current.accent;result.slide=current.slide;result.mutes=current.mutes;result.timing=current.timing;}
    for(int t=0;t<16;++t){
        if(part==PatternPart::Kit){result.tracks[t].extra=current.tracks[t].extra;result.tracks[t].machine=current.tracks[t].machine;result.tracks[t].source=current.tracks[t].source;result.tracks[t].filter=current.tracks[t].filter;result.tracks[t].resonator=current.tracks[t].resonator;result.tracks[t].amp=current.tracks[t].amp;}
        if(part==PatternPart::Sequence){result.tracks[t].trigger=current.tracks[t].trigger;result.tracks[t].steps=current.tracks[t].steps;}
    }return result;
}

bool PatternHistory::prepare(StorageAction action,const Pattern& current,Pattern& target){
    switch(action){
    case StorageAction::TempSave:temporary(current);target=current;return true;
    case StorageAction::SaveWhole:target=current;return true;
    case StorageAction::SaveKit:
    case StorageAction::SaveSequence:
        if(!permanent())return false;
        target=merge_pattern(*permanent(),current,action==StorageAction::SaveKit?PatternPart::Kit:PatternPart::Sequence);return true;
    case StorageAction::TempReload:
    case StorageAction::ReloadSource:
    case StorageAction::ReloadTrigger:
    case StorageAction::ReloadPreset:
    case StorageAction::ReloadFilter:
    case StorageAction::ReloadResonator:
    case StorageAction::ReloadAmp:
    case StorageAction::ReloadFx:
    case StorageAction::ReloadLfo1:
    case StorageAction::ReloadLfo2:
    case StorageAction::ReloadMixer:
    case StorageAction::ReloadMaster:
    case StorageAction::ReloadCompressor:
    case StorageAction::ReloadDelay:
    case StorageAction::ReloadReverb:
        if(!restore())return false;
        target=*restore();return true;
    case StorageAction::ReloadWhole:
    case StorageAction::ReloadKit:
    case StorageAction::ReloadSequence:
        if(!permanent())return false;
        target=*permanent();return true;
    default:return false;
    }
}
}
