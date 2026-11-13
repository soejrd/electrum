// SPDX-License-Identifier: MIT
// macOS audio adapter. Commands enter through a bounded SPSC queue; only the
// audio callback owns engines/patterns. Published scalar snapshots are atomic.
#include "core/controller.h"
#include <AudioToolbox/AudioToolbox.h>
struct Live : md::Instrument { md::Controller controller{*this}; AudioQueueRef audio=nullptr; };
static void callback(void* p,AudioQueueRef q,AudioQueueBufferRef b) {
    auto* l=static_cast<Live*>(p);l->render(static_cast<float*>(b->mAudioData),256);
    b->mAudioDataByteSize=256*2*sizeof(float);AudioQueueEnqueueBuffer(q,b,0,nullptr);
}
extern "C" {
void* md_live_create(){try{return new Live;}catch(...){return nullptr;}}
int md_live_start(void* p) {
    auto* l=static_cast<Live*>(p);
    AudioStreamBasicDescription format{};format.mSampleRate=44100;format.mFormatID=kAudioFormatLinearPCM;
    format.mFormatFlags=kAudioFormatFlagIsFloat|kAudioFormatFlagIsPacked;format.mBytesPerPacket=8;
    format.mFramesPerPacket=1;format.mBytesPerFrame=8;format.mChannelsPerFrame=2;format.mBitsPerChannel=32;
    auto err=AudioQueueNewOutput(&format,callback,l,nullptr,nullptr,0,&l->audio);if(err)return err;
    for(int i=0;i<3;++i){AudioQueueBufferRef b;err=AudioQueueAllocateBuffer(l->audio,2048,&b);if(err)return err;callback(l,l->audio,b);}
    return AudioQueueStart(l->audio,nullptr);
}
int md_live_input(void* p,int kind,int track,int step,int control,int value) {
    if(kind<0||kind>10||track<0||track>=md::track_count||step<0||step>15||control<0||control>7||value<0||value>65535)return 0;
    if((kind==2||kind==4)&&value>127)return 0;
    if((kind==7||kind==8)&&(control>3||value>1))return 0;
    if(kind==6&&value>1)return 0;
    return static_cast<Live*>(p)->input({static_cast<md::CommandKind>(kind),track,step,control,value});
}
void md_live_render_test(void* p,float* out,unsigned frames){static_cast<Live*>(p)->render(out,frames);}
void md_live_snapshot(void* p,md::InstrumentSnapshot* out){static_cast<Live*>(p)->snapshot(*out);}
void md_live_release(void* p,int session){static_cast<Live*>(p)->controller.release(session);}
int md_live_button(void* p,int session,int button,int down,double now){return static_cast<Live*>(p)->controller.button(session,static_cast<md::Button>(button),down,now);}
int md_live_encoder(void* p,int session,int control,int delta,double now){return static_cast<Live*>(p)->controller.encoder(session,control,delta,now);}
void md_live_view(void* p,int session,double now,md::ControlView* out){*out=static_cast<Live*>(p)->controller.view(session,now);}

unsigned long long md_live_frames(void* p){return static_cast<Live*>(p)->frames();}
void md_live_destroy(void* p){auto* l=static_cast<Live*>(p);if(l->audio)AudioQueueDispose(l->audio,true);delete l;}
}
