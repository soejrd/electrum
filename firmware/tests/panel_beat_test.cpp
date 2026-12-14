// Renders every shared beat through the Seed's beat player on the desktop.
// With a folder argument it also writes one WAV per beat for listening.
#include "../seed/panel-beat/beat_player.h"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
std::vector<float> play_awake(unsigned beat,unsigned bpm,unsigned frames,unsigned tail); // panel_beat_awake.cpp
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
        if(b>=FIRST_FX){
            assert(!(beat.row[BEAT_XT]&&beat.row[BEAT_PI_BD]));
            assert(!(beat.row[BEAT_CL]&&beat.row[BEAT_PI_SD]));
            for(unsigned k=0;k<BEAT_EFM_BD;++k)
                assert(!beat.row[k]||k==BEAT_XT||k==BEAT_CL);
        }
        for(const char* r:beat.row){
            assert(!r||std::string(r).size()==16);
            if(r&&std::string(r).find_first_of("Xxo")!=std::string::npos)++lanes;
        }
        if(b>TRX_BEATS)assert(lanes==(b==STRESS_BEAT?16:b==BEATS?8:4));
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

    // Control and trigger boundaries must not depend on host chunk sizes.
    for(unsigned b=FIRST_FX;b<=BEATS;++b){
        std::vector<float> expected;
        for(unsigned chunk:{BeatPlayer::block,32u,23u}){
            auto p=std::make_unique<BeatPlayer>();
            assert(p->init(delay.data(),reverb.data()));
            p->request({std::uint8_t(b),8,beats[b-1].bpm});
            bool stereo=false;
            for(unsigned offset=0;offset<96000;offset+=chunk){
                float l[BeatPlayer::block],r[BeatPlayer::block];
                unsigned n=std::min(chunk,96000-offset);
                p->render(l,r,n);
                for(unsigned i=0;i<n;++i){
                    stereo|=l[i]!=r[i];
                    if(chunk==BeatPlayer::block){expected.push_back(l[i]);expected.push_back(r[i]);}
                    else{
                        assert(std::abs(l[i]-expected[2*(offset+i)])<1e-5f);
                        assert(std::abs(r[i]-expected[2*(offset+i)+1])<1e-5f);
                    }
                }
            }
            assert(stereo);
        }
    }
    // Silent tracks rest. Against a player that keeps them working: kits without
    // FX are exactly the same, FX kits differ by a whisper at most, also at slow
    // tempos and after a stop.
    for(unsigned b=1;b<=BEATS;++b)for(unsigned bpm:{unsigned(beats[b-1].bpm),unsigned(BEAT_BPM_MIN)}){
        const unsigned frames=44100*8/64*64,tail=44100*6/64*64;
        const auto awake=play_awake(b,bpm,frames,tail);
        auto p=std::make_unique<BeatPlayer>();
        assert(p->init(delay.data(),reverb.data())&&awake.size()==2*(2*frames+tail));
        float most=0,peak=0;unsigned resting=0,total=0;
        for(unsigned i=0;i<2*frames+tail;i+=BeatPlayer::block){
            p->request({std::uint8_t(i>=frames&&i<frames+tail?0:b),8,std::uint8_t(bpm)});
            float l[BeatPlayer::block],r[BeatPlayer::block];p->render(l,r,BeatPlayer::block);
            for(unsigned j=0;j<BeatPlayer::block;++j){
                most=std::max({most,std::fabs(l[j]-awake[2*(i+j)]),std::fabs(r[j]-awake[2*(i+j)+1])});
                peak=std::max({peak,std::fabs(l[j]),std::fabs(r[j])});
            }
            if(i<frames||i>=frames+tail)p->count_resting(resting,total);
        }
        if(b<FIRST_FX)assert(most==0);
        else{
            assert(most<.5f/32768);
            std::printf("%2u %-12s %3u BPM  effects rest %2u%%  differs by at most %.1f of 32768, peak %.0f\n",b,beats[b-1].name,bpm,100*resting/total,32768*most,32768*peak);
        }
    }
    // Re-enter suspended engines after the other kits have advanced.
    auto player=std::make_unique<BeatPlayer>();
    assert(player->init(delay.data(),reverb.data()));
    for(unsigned b:{2u,17u,18u,19u,20u,21u,22u,17u,2u}){
        unsigned before=player->hits();
        player->request({std::uint8_t(b),6,beats[b-1].bpm});
        for(unsigned i=0;i<96000;++i){
            float l,r;player->output_frame(l,r);
            assert(std::isfinite(l)&&std::isfinite(r));
        }
        assert(player->hits()>before);
    }
}
