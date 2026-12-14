// The beat player with silent tracks kept working, for panel_beat_test.cpp.
#define BEAT_TRACK_REST 0
#define BeatPlayer BeatPlayerAwake
#include "../seed/panel-beat/beat_player.h"
#include <memory>
#include <vector>
// Plays beat for `frames` (a multiple of the block), then stopped for `tail`,
// then the beat again for `frames`. Interleaved stereo.
std::vector<float> play_awake(unsigned beat,unsigned bpm,unsigned frames,unsigned tail){
    std::vector<float> delay(BenchSends::delay_floats),reverb(BenchSends::reverb_floats),x;
    auto p=std::make_unique<BeatPlayer>();
    if(!p->init(delay.data(),reverb.data()))return x;
    for(unsigned i=0;i<2*frames+tail;i+=BeatPlayer::block){
        p->request({std::uint8_t(i>=frames&&i<frames+tail?0:beat),8,std::uint8_t(bpm)});
        float l[BeatPlayer::block],r[BeatPlayer::block];p->render(l,r,BeatPlayer::block);
        for(unsigned j=0;j<BeatPlayer::block;++j){x.push_back(l[j]);x.push_back(r[j]);}
    }
    return x;
}
