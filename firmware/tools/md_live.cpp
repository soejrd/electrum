// SPDX-License-Identifier: MIT
// macOS audio adapter. Commands enter through a bounded SPSC queue; only the
// audio callback owns engines/patterns. Published scalar snapshots are atomic.
#include "core/efm_bd.h"
#include "core/fm_stat.h"
#include <AudioToolbox/AudioToolbox.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <vector>
#include <memory>
#include <cmath>
struct Command { int kind, track, step, control, value; };
struct Live {
    std::array<std::vector<std::max_align_t>,2> memory;
    std::array<std::unique_ptr<md::Machine>,3> voices;
    std::array<std::unique_ptr<md::Engine>,3> engines;
    md::Controls base[3];
    int trigger_base[3][4]{{60,127,16,100},{60,127,16,100},{48,127,16,100}};
    int trigger_locks[3][16][4];
    int trig[3][16]{}, locks[3][16][8], mute[3]{};
    std::array<std::atomic<int>, 680> state{};
    std::array<Command,256> commands{};
    std::atomic<unsigned> read{0}, write{0};
    std::atomic<unsigned long long> rendered{0};
    std::atomic<unsigned> version{0};
    bool playing=false; int step=-1, tempo=120;
    double next=0; unsigned long long frame=0;
    AudioQueueRef audio=nullptr;
    Live() {
        for(int t=0;t<3;++t) {
            if(t==2) voices[t]=std::make_unique<md::FmStat>();
            else {
            const char* name=t ? "EFM_SD" : "EFM_BD";
            memory[t].resize((md::EfmBd::required_bytes(name)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
            voices[t]=std::make_unique<md::EfmBd>(memory[t].data(),memory[t].size()*sizeof(std::max_align_t),name);
            }
            engines[t]=std::make_unique<md::Engine>(*voices[t],unsigned(t+1));base[t].fill(64);
            for(int s=0;s<16;++s) { trig[t][s]= t ? (t==2 ? (s==2 || s==6 || s==10 || s==14) : (s==4 || s==12)) : s%4==0; for(int c=0;c<8;++c) locks[t][s][c]=-1; for(int c=0;c<4;++c)trigger_locks[t][s][c]=-1; }
        }
        publish();
    }
    void publish() {
        version.fetch_add(1);
        state[0]=playing;state[1]=step;state[2]=tempo;
        for(int t=0;t<3;++t) {
            int o=4+t*224; state[o]=mute[t];
            for(int c=0;c<4;++c){state[o+153+c]=trigger_base[t][c];for(int s=0;s<16;++s)state[o+157+s*4+c]=trigger_locks[t][s][c];}
            for(int c=0;c<8;++c) state[o+1+c]=base[t][c];
            for(int s=0;s<16;++s) {state[o+9+s*9]=trig[t][s];for(int c=0;c<8;++c)state[o+10+s*9+c]=locks[t][s][c];}
        }
        version.fetch_add(1);
    }
    bool input(Command c) {
        unsigned w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);
        if(w-r==commands.size()) return false;
        commands[w%commands.size()]=c;write.store(w+1,std::memory_order_release);return true;
    }
    void process_commands() {
        unsigned r=read.load(std::memory_order_relaxed),w=write.load(std::memory_order_acquire);
        while(r!=w) {
            auto c=commands[r++%commands.size()];
            if(c.kind==0) {playing=true;step=-1;next=double(frame);}
            if(c.kind==1) {playing=false;step=-1;for(int t=0;t<3;++t){engines[t]->reset();engines[t]->enqueue_base(0,base[t]);}}
            if(c.kind==2) {base[c.track][c.control]=std::clamp(int(base[c.track][c.control])+(c.value?1:-1),0,127);engines[c.track]->enqueue_base(engines[c.track]->position(),base[c.track]);}
            if(c.kind==3) {trig[c.track][c.step]=!trig[c.track][c.step];if(!trig[c.track][c.step]){for(int& v:locks[c.track][c.step])v=-1;for(int& v:trigger_locks[c.track][c.step])v=-1;}}
            if(c.kind==4) {int& v=locks[c.track][c.step][c.control];v=std::clamp((v<0?int(base[c.track][c.control]):v)+(c.value?1:-1),0,127);}
            if(c.kind==5) mute[c.track]=!mute[c.track];
            if(c.kind==7 || c.kind==8){int& v=c.kind==7?trigger_base[c.track][c.control]:trigger_locks[c.track][c.step][c.control];v=std::clamp((v<0?trigger_base[c.track][c.control]:v)+(c.value?1:-1),c.control==2?1:0,c.control==3?100:127);}
            if(c.kind==6) tempo=std::clamp(tempo+(c.value?1:-1),30,300);
        }
        read.store(r,std::memory_order_release);
    }
    void render(float* out,unsigned n) {
        process_commands();
        // Sample clock is owned here, independent of browser polling.
        for(unsigned i=0;i<n;++i,++frame) {
            if(playing && double(frame)>=next) {
                step=(step+1)%16;next+=44100.0*60/(tempo*4);
                for(int t=0;t<3;++t) if(trig[t][step]&&!mute[t]) {
                    int values[4];for(int c=0;c<4;++c)values[c]=trigger_locks[t][step][c]<0?trigger_base[t][c]:trigger_locks[t][step][c];
                    md::Hit h;h.trigger.note=values[0];h.trigger.velocity=values[1];h.trigger.gate_samples=std::max(1,int(std::lround((44100.0*60/(tempo*4))*values[2]/16)));h.trigger.probability=values[3]; for(int c=0;c<8;++c)if(locks[t][step][c]>=0){h.lock_mask|=1<<c;h.locks[c]=locks[t][step][c];}
                    engines[t]->enqueue_hit(engines[t]->position(),h);
                }
            }
            float sum=0;
            for(int t=0;t<3;++t){float v=0;engines[t]->render(&v,1);if(!mute[t])sum+=v;}
            out[i*2]=out[i*2+1]=std::clamp(sum*.20f,-1.0f,1.0f);
        }
        rendered.fetch_add(n,std::memory_order_relaxed);publish();
    }
};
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
    if(kind<0||kind>8||track<0||track>2||step<0||step>15||control<0||control>7||value<0||value>300)return 0;
    if((kind==2||kind==4)&&value>127)return 0;
    if((kind==7||kind==8)&&(control>3||value>1))return 0;
    if(kind==6&&value>1)return 0;
    return static_cast<Live*>(p)->input({kind,track,step,control,value});
}
void md_live_render_test(void* p,float* out,unsigned frames){static_cast<Live*>(p)->render(out,frames);}
void md_live_snapshot(void* p,int* values){auto* l=static_cast<Live*>(p);for(;;){unsigned v=l->version.load();if(v&1)continue;for(unsigned i=0;i<680;++i)values[i]=l->state[i].load();if(v==l->version.load())break;}}
unsigned long long md_live_frames(void* p){return static_cast<Live*>(p)->rendered.load();}
void md_live_destroy(void* p){auto* l=static_cast<Live*>(p);if(l->audio)AudioQueueDispose(l->audio,true);delete l;}
}
