// Renders every shared beat through the Seed's beat player on the desktop.
// With a folder argument it also writes one WAV per beat for listening.
#include "../seed/panel-beat/beat_player.h"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
static void wav(const std::string& path,const std::vector<float>& x){
    FILE* f=std::fopen(path.c_str(),"wb");if(!f)return;
    const std::uint32_t n=std::uint32_t(x.size()*2),head[]={0x46464952,n+36,0x45564157,0x20746d66,16,0x00020001,48000,192000,0x00100004,0x61746164,n};
    std::fwrite(head,4,11,f);
    for(float v:x){const std::int16_t s=std::int16_t(v*32767);std::fwrite(&s,2,1,f);}
    std::fclose(f);
}
int main(int argc,char** argv){
    std::vector<float> delay(BenchSends::delay_floats),reverb(BenchSends::reverb_floats);
    for(unsigned b=1;b<=BEATS;++b){
        const Beat& beat=beats[b-1];
        unsigned lanes=0;
        for(const char* r:beat.row){
            assert(!r||std::string(r).size()==16);
            if(r&&std::string(r).find_first_of("Xxo")!=std::string::npos)++lanes;
        }
        if(b>TRX_BEATS)assert(lanes==(b==BEATS?16:4));
        auto p=std::make_unique<BeatPlayer>();
        assert(p->init(delay.data(),reverb.data()));
        float l,r;
        for(int i=0;i<4800;++i){p->output_frame(l,r);assert(l==0&&r==0);} // silent until asked
        p->request({std::uint8_t(b),10,beat.bpm});
        const unsigned bars=4,n=unsigned(48000.*240/beat.bpm*bars);
        std::vector<float> x;double energy=0;float peak=0;
        for(unsigned i=0;i<n;++i){
            p->output_frame(l,r);assert(std::isfinite(l)&&std::isfinite(r)&&std::fabs(l)<1&&std::fabs(r)<1);
            x.push_back(l);x.push_back(r);energy+=l*l+r*r;peak=std::max({peak,std::fabs(l),std::fabs(r)});
        }
        unsigned expected=0;for(unsigned t=0;t<BEAT_TRACKS;++t)for(unsigned s=0;s<16;++s)expected+=beat_hit(b-1,t,s)!=0;
        unsigned first=0;for(unsigned t=0;t<BEAT_TRACKS;++t)first+=beat_hit(b-1,t,0)!=0;
        assert(p->hits()>=expected*bars-first&&p->hits()<=expected*bars+first); // the block may touch the next bar
        p->request({0,10,beat.bpm});const unsigned hits=p->hits();
        for(int i=0;i<480000;++i){p->output_frame(l,r);} // ten seconds later: no new hits, tails gone
        assert(p->hits()<=hits+first&&std::fabs(l)<.01f&&std::fabs(r)<.01f);
        std::printf("%2u %-12s %3u BPM  %2u hits/bar  peak %.2f  rms %.3f\n",b,beat.name,unsigned(beat.bpm),expected,peak,std::sqrt(energy/(2*n)));
        if(argc>1)wav(std::string(argv[1])+"/"+std::to_string(b)+" "+beat.name+".wav",x);
    }

    // Re-enter suspended engines after the other kits have advanced.
    auto player=std::make_unique<BeatPlayer>();
    assert(player->init(delay.data(),reverb.data()));
    for(unsigned b:{2u,17u,18u,19u,17u,2u}){
        unsigned before=player->hits();
        player->request({std::uint8_t(b),6,beats[b-1].bpm});
        for(unsigned i=0;i<96000;++i){
            float l,r;player->output_frame(l,r);
            assert(std::isfinite(l)&&std::isfinite(r));
        }
        assert(player->hits()>before);
    }
}
