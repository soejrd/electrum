// SPDX-License-Identifier: MIT
// macOS audio adapter. Commands enter through a bounded SPSC queue; only the
// audio callback owns engines/patterns. Published scalar snapshots are atomic.
#include "core/controller.h"
#include "core/project.h"
#include <cstdio>
#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#endif
using AudioHandle =
#ifdef __APPLE__
AudioQueueRef;
#else
void*;
#endif
struct Live : md::Instrument { md::Controller controller{*this}; AudioHandle audio=nullptr; std::string pattern_json,pattern_error; md::Project project; md::Catalogue catalogue; int captured=0,left=0; };
#ifdef __APPLE__
static void callback(void* p,AudioQueueRef q,AudioQueueBufferRef b) {
    auto* l=static_cast<Live*>(p);l->render(static_cast<float*>(b->mAudioData),256);
    b->mAudioDataByteSize=256*2*sizeof(float);AudioQueueEnqueueBuffer(q,b,0,nullptr);
}
#endif
extern "C" {
void* md_live_create(){try{auto* l=new Live;for(int n=1;n<md::project_patterns;++n)l->project.working(n)=md::factory_pattern(n);return l;}catch(...){return nullptr;}}
int md_live_start(void* p) {
    #ifdef __APPLE__
    auto* l=static_cast<Live*>(p);
    AudioStreamBasicDescription format{};format.mSampleRate=44100;format.mFormatID=kAudioFormatLinearPCM;
    format.mFormatFlags=kAudioFormatFlagIsFloat|kAudioFormatFlagIsPacked;format.mBytesPerPacket=8;
    format.mFramesPerPacket=1;format.mBytesPerFrame=8;format.mChannelsPerFrame=2;format.mBitsPerChannel=32;
    auto err=AudioQueueNewOutput(&format,callback,l,nullptr,nullptr,0,&l->audio);if(err)return err;
    for(int i=0;i<3;++i){AudioQueueBufferRef b;err=AudioQueueAllocateBuffer(l->audio,2048,&b);if(err)return err;callback(l,l->audio,b);}
    return AudioQueueStart(l->audio,nullptr);
    #else
    (void)p;return -1; // Offline test host; no platform audio adapter.
    #endif
}
int md_live_input(void* p,int kind,int track,int step,int control,int value) {
    if(kind<0||kind>20||kind==11||track<0||track>=md::track_count||step<0||step>=md::step_count||control<0||control>((kind==12||kind==13)?55:(kind==14||kind==15)?31:7)||value<0||value>65535)return 0;
    if((kind==2||kind==4||kind==16)&&value>127)return 0;
    if(kind==16&&control>1)return 0;
    if(kind==17&&(control>5||value>1))return 0;
    if(kind==18&&value>15)return 0;
    if(kind==19&&value>127)return 0;
    if((kind==7||kind==8)&&(control>7||value>1))return 0;
    if(kind==6&&value>1)return 0;
    return static_cast<Live*>(p)->input({static_cast<md::CommandKind>(kind),track,step,control,value});
}
void md_live_render_test(void* p,float* out,unsigned frames){static_cast<Live*>(p)->render(out,frames);}
void md_live_snapshot(void* p,md::InstrumentSnapshot* out){static_cast<Live*>(p)->snapshot(*out);}
void md_live_release(void* p,int session){static_cast<Live*>(p)->controller.release(session);}
int md_live_button(void* p,int session,int button,int down,double now){return static_cast<Live*>(p)->controller.button(session,static_cast<md::Button>(button),down,now);}
int md_live_encoder(void* p,int session,int control,int delta,double now){return static_cast<Live*>(p)->controller.encoder(session,control,delta,now);}
// Pattern n of the project: the restore points are its own.
const char* md_live_storage_prepare(void* p,int n,int action,const char* json){
    if(n<0||n>=md::project_patterns)return nullptr;
    auto* l=static_cast<Live*>(p);md::Pattern current;
    if(!json||!md::decode_pattern(json,current,l->pattern_error))return nullptr;
    md::Pattern target;
    if(!l->project.history(n).prepare(static_cast<md::StorageAction>(action),current,target))return nullptr;
    l->pattern_json=md::encode_pattern(target);return l->pattern_json.c_str();
}
int md_live_storage_saved(void* p,int n,const char* json){if(n<0||n>=md::project_patterns)return 0;auto* l=static_cast<Live*>(p);md::Pattern pattern;if(!json||!md::decode_pattern(json,pattern,l->pattern_error))return 0;l->project.history(n).saved(pattern);return 1;}
int md_live_pattern_valid(const char* json){md::Pattern p;std::string error;return json&&md::decode_pattern(json,p,error);}
int md_live_pattern_begin(void* p,const char* json,int part,int track,int expects){
    auto* l=static_cast<Live*>(p);md::Pattern pattern;
    if(part<0||part>16)return 0;
    if(json&&!md::decode_pattern(json,pattern,l->pattern_error))return 0;
    return l->begin_pattern(json?&pattern:nullptr,static_cast<md::PatternPart>(part),track,expects);
}
const char* md_live_pattern_poll(void* p){auto* l=static_cast<Live*>(p);md::Pattern pattern;if(!l->finish_pattern(pattern,&l->captured))return nullptr;l->pattern_json=md::encode_pattern(pattern);return l->pattern_json.c_str();}
int md_live_captured(void* p){return static_cast<Live*>(p)->captured;}   // the pattern number of the last poll result
int md_live_storage_request(void* p,int* track,int* slot,char* name){auto r=static_cast<Live*>(p)->controller.take_storage_request();*track=r.track;*slot=r.slot;std::copy(r.name,r.name+sizeof r.name,name);return int(r.action);}
// ---- Project (core/project.h)
const char* md_live_factory(void* p,int n){auto* l=static_cast<Live*>(p);l->pattern_json=md::encode_pattern(md::factory_pattern(n));return l->pattern_json.c_str();}
const char* md_live_working(void* p,int n){auto* l=static_cast<Live*>(p);if(n<0||n>=md::project_patterns)return nullptr;l->pattern_json=md::encode_pattern(l->project.working(n));return l->pattern_json.c_str();}
// Both copies at once (saved=1, as after loading a project) or only the working copy.
int md_live_put(void* p,int n,const char* json,int saved){
    auto* l=static_cast<Live*>(p);md::Pattern pattern;if(n<0||n>=md::project_patterns||!json||!md::decode_pattern(json,pattern,l->pattern_error))return 0;
    if(saved)l->project.load(n,pattern);else l->project.working(n)=pattern;
    l->catalogue.used[n]=md::Project::used(pattern);return 1;
}
void md_live_put_factory(void* p,int n){auto* l=static_cast<Live*>(p);const auto pattern=md::factory_pattern(n);l->project.load(n,pattern);l->catalogue.used[n]=md::Project::used(pattern);}
int md_live_select(void* p,int n){auto* l=static_cast<Live*>(p);return n>=0&&n<md::project_patterns&&l->queue_pattern(l->project.working(n),n);}
int md_live_cancel_change(void* p){return static_cast<Live*>(p)->cancel_change();}
// The pattern just left, as JSON, or nothing yet; md_live_left tells its number.
const char* md_live_change_poll(void* p){auto* l=static_cast<Live*>(p);md::Pattern pattern;if(!l->finish_change(pattern,l->left))return nullptr;l->pattern_json=md::encode_pattern(pattern);return l->pattern_json.c_str();}
int md_live_current(void* p){return static_cast<Live*>(p)->current_pattern();}
int md_live_left(void* p){return static_cast<Live*>(p)->left;}
void md_live_catalogue(void* p,int project,int changed,int presets){auto* l=static_cast<Live*>(p);l->catalogue.project=project;l->catalogue.changed=changed!=0;l->catalogue.preset_count=presets;l->controller.set_catalogue(&l->catalogue);}
void md_live_project_slot(void* p,int n,const char* name,int flags){auto& s=static_cast<Live*>(p)->catalogue.projects[n];std::snprintf(s.name,sizeof s.name,"%s",name);s.flags=std::uint8_t(flags);}
void md_live_preset_slot(void* p,int n,const char* name){auto& s=static_cast<Live*>(p)->catalogue.presets[n];std::snprintf(s,sizeof s,"%s",name);}
// ---- Presets
int md_live_preset_valid(const char* json){md::Preset preset;std::string error;return json&&md::decode_preset(json,preset,error);}
const char* md_live_preset_make(void* p,const char* json,int track,const char* name){
    auto* l=static_cast<Live*>(p);md::Pattern pattern;if(track<0||track>=md::track_count||!json||!md::decode_pattern(json,pattern,l->pattern_error))return nullptr;
    md::Preset preset;std::snprintf(preset.name.data(),preset.name.size(),"%s",name);preset.sound=pattern.tracks[std::size_t(track)];
    try{l->pattern_json=md::encode_preset(preset);}catch(const std::exception& e){l->pattern_error=e.what();return nullptr;}
    return l->pattern_json.c_str();
}
// The pattern with the preset's sound on one track; send it back as PatternPart::Preset.
const char* md_live_preset_apply(void* p,const char* json,int track,const char* preset_json){
    auto* l=static_cast<Live*>(p);md::Pattern pattern;md::Preset preset;
    if(track<0||track>=md::track_count||!json||!preset_json||!md::decode_pattern(json,pattern,l->pattern_error)||!md::decode_preset(preset_json,preset,l->pattern_error))return nullptr;
    auto& t=pattern.tracks[std::size_t(track)];const auto level=t.extra[3];const auto trigger=t.trigger;const auto steps=t.steps;
    t=preset.sound;t.extra[3]=level;t.trigger=trigger;t.steps=steps;
    l->pattern_json=md::encode_pattern(pattern);return l->pattern_json.c_str();
}
void md_live_storage_notice(void* p,int session,int code){static_cast<Live*>(p)->controller.storage_notice(session,code);}
void md_live_view(void* p,int session,double now,md::ControlView* out){*out=static_cast<Live*>(p)->controller.view(session,now);}
void md_live_boot(void* p,double now){static_cast<Live*>(p)->controller.start_boot(now);}

unsigned long long md_live_frames(void* p){return static_cast<Live*>(p)->frames();}
void md_live_destroy(void* p){auto* l=static_cast<Live*>(p);
#ifdef __APPLE__
if(l->audio)AudioQueueDispose(l->audio,true);
#endif
delete l;}
}
