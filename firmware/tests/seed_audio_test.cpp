// SPDX-License-Identifier: MIT
#include "../seed/audio-test/audio_test.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

int main(){
    std::vector<float> delay_a(BenchSends::delay_floats),delay_b(BenchSends::delay_floats);
    std::vector<float> reverb_a(BenchSends::reverb_floats),reverb_b(BenchSends::reverb_floats);
    unsigned per_loop=0;for(auto& row:AudioTest::pattern)for(auto v:row)per_loop+=v!=0;
    // Two complete two-bar loops at 130 BPM, at the internal 44.1k rate.
    auto test=std::make_unique<AudioTest>();
    assert(test->init(delay_a.data(),reverb_a.data()));
    const unsigned loop=unsigned(std::lround(AudioTest::samples_per_step*AudioTest::steps));
    double energy=0,peak=0;
    for(unsigned i=0;i<2*loop;++i){
        float l,r;test->engine_frame(l,r);
        assert(std::isfinite(l)&&std::isfinite(r)&&std::abs(l)<=1&&std::abs(r)<=1);
        energy+=l*l+r*r;peak=std::max(peak,double(std::max(std::abs(l),std::abs(r))));
    }
    assert(test->hits()>=2*per_loop&&test->hits()<=2*per_loop+5); // block may reach the next downbeat
    assert(energy>0.01&&peak<1);
    // Output adapter must be independent of the host callback size.
    auto a=std::make_unique<AudioTest>(),b=std::make_unique<AudioTest>();
    assert(a->init(delay_a.data(),reverb_a.data())&&b->init(delay_b.data(),reverb_b.data()));
    std::vector<float> expected(2*192000);
    for(unsigned i=0;i<192000;++i)a->output_frame(expected[2*i],expected[2*i+1]);
    for(unsigned offset=0;offset<192000;){
        unsigned n=std::min(37u,192000-offset);
        for(unsigned i=0;i<n;++i){float l,r;b->output_frame(l,r);assert(l==expected[2*(offset+i)]&&r==expected[2*(offset+i)+1]);}
        offset+=n;
    }
    std::printf("Seed bench beat: %u hits/loop at %d BPM, finite stereo output, peak %.3f, chunk invariant\n",per_loop,AudioTest::bpm,peak);
}
