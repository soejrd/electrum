// SPDX-License-Identifier: MIT
#include "pattern.h"
#include "catalog.h"
#include <map>
#include <vector>
#include <stdexcept>
#include <cctype>
#include <sstream>
namespace md {
namespace {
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
std::string machine_key(int i){return std::string(mono_models[i]>=0||i==2?"m2k:":"md:")+machine_names[i];}
template<size_t N>void numbers(std::ostream& out,const std::array<int,N>& a,bool locks=false){out<<'[';for(size_t i=0;i<N;++i){if(i)out<<',';if(locks&&a[i]<0)out<<"null";else out<<a[i];}out<<']';}
template<size_t N>void read_numbers(const Json& v,std::array<int,N>& a,bool locks=false){const auto& values=array(v,N);for(size_t i=0;i<N;++i){if(locks&&values[i].kind==Json::Null)a[i]=-1;else {a[i]=values[i].number();if(locks&&a[i]<0)throw std::runtime_error("Absent locks must be null");}}}
}
bool valid_pattern(const Pattern& p){
    if(p.tempo<30||p.tempo>300||p.name.back()!=0)return false;
    bool ended=false;for(char c:p.name){if(!c){ended=true;continue;}if(ended||c<32||c>126)return false;}
    for(const auto& t:p.tracks){
        if(t.machine<0||t.machine>=machine_count)return false;
        for(int page=0;page<3;++page)for(int c=0;c<8;++c){int v=page==2?t.amp[c]:page?t.resonator[c]:t.filter[c];if(v<fx_min(page,c)||v>fx_max(page,c))return false;}
        for(int v:t.source)if(v<0||v>127)return false;
        for(int c=0;c<4;++c)if(t.trigger[c]<(c==2?1:0)||t.trigger[c]>(c==3?100:127))return false;
        for(const auto& step:t.steps){
            if(step.trig!=0&&step.trig!=1)return false;
            for(int page=0;page<3;++page)for(int c=0;c<8;++c){int v=page==2?step.amp_locks[c]:page?step.resonator_locks[c]:step.filter_locks[c];if(v!=-1&&(v<fx_min(page,c)||v>fx_max(page,c)))return false;}
            for(int v:step.source_locks)if(v< -1||v>127)return false;
            for(int c=0;c<4;++c){int v=step.trigger_locks[c];if(v!= -1&&(v<(c==2?1:0)||v>(c==3?100:127)))return false;}
        }
    }return true;
}
std::string encode_pattern(const Pattern& p){
    if(!valid_pattern(p))throw std::runtime_error("Invalid pattern values");
    std::ostringstream o;o<<"{\"schema_version\":7,\"name\":\"";
    for(char c:p.name){if(!c)break;if(c=='"'||c=='\\')o<<'\\';o<<c;}
    o<<"\",\"kit\":{\"tracks\":[";
    for(int t=0;t<16;++t){if(t)o<<',';o<<"{\"machine\":\""<<machine_key(p.tracks[t].machine)<<"\",\"source\":";numbers(o,p.tracks[t].source);o<<",\"filter\":";numbers(o,p.tracks[t].filter);o<<",\"resonator\":";numbers(o,p.tracks[t].resonator);o<<",\"amp\":";numbers(o,p.tracks[t].amp);o<<'}';}
    o<<"]},\"sequence\":{\"bpm\":"<<p.tempo<<",\"tracks\":[";
    for(int t=0;t<16;++t){if(t)o<<',';o<<"{\"trigger\":";numbers(o,p.tracks[t].trigger);o<<",\"steps\":[";
        for(int s=0;s<16;++s){if(s)o<<',';const auto& step=p.tracks[t].steps[s];o<<"{\"trig\":"<<(step.trig?"true":"false")<<",\"source_locks\":";numbers(o,step.source_locks,true);o<<",\"trigger_locks\":";numbers(o,step.trigger_locks,true);o<<",\"filter_locks\":";numbers(o,step.filter_locks,true);o<<",\"resonator_locks\":";numbers(o,step.resonator_locks,true);o<<",\"amp_locks\":";numbers(o,step.amp_locks,true);o<<'}';}o<<"]}";
    }o<<"]}}\n";return o.str();
}
bool decode_pattern(const std::string& text,Pattern& out,std::string& error){
    try{
        if(text.size()>128*1024)throw std::runtime_error("Pattern file too large");
        Reader reader{text};auto root=reader.value();reader.space();if(reader.pos!=text.size())reader.fail();
        fields(root,{"schema_version","name","kit","sequence"});int version=root.at("schema_version").number();if(version<1||version>7)throw std::runtime_error("Unsupported pattern version");
        Pattern p;const auto& name=root.at("name");if(name.kind!=Json::String||name.string.size()>32)throw std::runtime_error("Invalid pattern name");for(unsigned char c:name.string)if(c<32||c>126)throw std::runtime_error("Invalid pattern name");p.name.fill(0);std::copy(name.string.begin(),name.string.end(),p.name.begin());
        auto& kit=root.at("kit");fields(kit,{"tracks"});const auto& kits=array(kit.at("tracks"),16);
        auto& seq=root.at("sequence");fields(seq,{"bpm","tracks"});p.tempo=seq.at("bpm").number();const auto& tracks=array(seq.at("tracks"),16);
        for(int t=0;t<16;++t){if(version==1)fields(kits[t],{"machine","source"});else if(version>=5)fields(kits[t],{"machine","source","filter","resonator","amp"});else fields(kits[t],{"machine","source","filter","resonator"});const auto& key=kits[t].at("machine");if(key.kind!=Json::String)throw std::runtime_error("Invalid machine key");int m=0;while(m<machine_count&&machine_key(m)!=key.string)++m;if(m==machine_count)throw std::runtime_error("Unknown machine");p.tracks[t].machine=m;read_numbers(kits[t].at("source"),p.tracks[t].source);if(version>=5)read_numbers(kits[t].at("amp"),p.tracks[t].amp);if(version>=2){read_numbers(kits[t].at("filter"),p.tracks[t].filter);read_numbers(kits[t].at("resonator"),p.tracks[t].resonator);
                if(version==2){int keyf=p.tracks[t].resonator[7];if(keyf<0||keyf>127)throw std::runtime_error("Legacy KEYF out of range");p.tracks[t].resonator[7]=0;}}
            fields(tracks[t],{"trigger","steps"});read_numbers(tracks[t].at("trigger"),p.tracks[t].trigger);const auto& steps=array(tracks[t].at("steps"),16);
            for(int s=0;s<16;++s){if(version==1)fields(steps[s],{"trig","source_locks","trigger_locks"});else if(version>=5)fields(steps[s],{"trig","source_locks","trigger_locks","filter_locks","resonator_locks","amp_locks"});else fields(steps[s],{"trig","source_locks","trigger_locks","filter_locks","resonator_locks"});const auto& trig=steps[s].at("trig");if(trig.kind!=Json::Boolean)throw std::runtime_error("Invalid trig");p.tracks[t].steps[s].trig=trig.integer;if(version>=5)read_numbers(steps[s].at("amp_locks"),p.tracks[t].steps[s].amp_locks,true);read_numbers(steps[s].at("source_locks"),p.tracks[t].steps[s].source_locks,true);read_numbers(steps[s].at("trigger_locks"),p.tracks[t].steps[s].trigger_locks,true);if(version>=2){read_numbers(steps[s].at("filter_locks"),p.tracks[t].steps[s].filter_locks,true);read_numbers(steps[s].at("resonator_locks"),p.tracks[t].steps[s].resonator_locks,true);
                    if(version==2){int keyf=p.tracks[t].steps[s].resonator_locks[7];if(keyf< -1||keyf>127)throw std::runtime_error("Legacy KEYF lock out of range");p.tracks[t].steps[s].resonator_locks[7]=-1;}}}
        }
        if(!valid_pattern(p))throw std::runtime_error("Pattern values out of range");
        if(version==5)for(auto& track:p.tracks){track.amp[4]=migrate_amp_frequency(track.amp[4]);for(auto& step:track.steps)if(step.amp_locks[4]>=0)step.amp_locks[4]=migrate_amp_frequency(step.amp_locks[4]);}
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
            for(auto& track:p.tracks){track.amp[4]=migrate(track.amp[4]);for(auto& step:track.steps)if(step.amp_locks[4]>=0)step.amp_locks[4]=migrate(step.amp_locks[4]);}
        }
        out=p;error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
Pattern merge_pattern(const Pattern& saved,const Pattern& current,PatternPart part){
    if(part==PatternPart::Whole)return current;
    Pattern result=saved;
    if(part==PatternPart::Sequence)result.tempo=current.tempo;
    for(int t=0;t<16;++t){
        if(part==PatternPart::Kit){result.tracks[t].machine=current.tracks[t].machine;result.tracks[t].source=current.tracks[t].source;result.tracks[t].filter=current.tracks[t].filter;result.tracks[t].resonator=current.tracks[t].resonator;result.tracks[t].amp=current.tracks[t].amp;}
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
