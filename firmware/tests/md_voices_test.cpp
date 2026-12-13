#include "core/catalog.h"
#include "core/efm_bd.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

// Exercise all catalog TRX, EFM and PI machines through the same adapter as the Seed.
int main(int argc,char** argv){
    unsigned count=0;
    for(int k=0;k<md::machine_count;++k){
        const auto name=md::machine_names[k];
        if(std::strncmp(name,"TRX_",4)&&std::strncmp(name,"EFM_",4)&&std::strncmp(name,"PI_",3))continue;
        ++count;
        std::vector<std::uint64_t> memory((md::EfmBd::required_bytes(name)+7)/8);
        md::EfmBd voice(memory.data(),memory.size()*8,name);
        assert(voice.ready());
        md::Engine engine(voice);
        md::Controls base;
        std::copy_n(md::machine_defaults[k],8,base.begin());
        std::vector<float> samples(88200),reference;
        auto start=std::chrono::steady_clock::now();
        for(unsigned chunk:{32u,47u}){
            engine.reset();
            assert(engine.enqueue_base(0,base));
            for(unsigned i=0;i<12;++i){
                md::Hit hit;
                hit.trigger.velocity=127-i*5;
                hit.trigger.gate_samples=723;
                if(i%2){
                    hit.lock_mask=1u<<(i/2);
                    hit.locks[i/2]=(i*43)%128;
                }
                assert(engine.enqueue_hit(311+i*4001,hit));
            }
            for(unsigned i=0;i<samples.size();i+=chunk)
                assert(engine.render(samples.data()+i,std::min(chunk,unsigned(samples.size()-i))));
            assert(engine.hits()==12);
            if(reference.empty())reference=samples;
            else assert(reference==samples);
        }
        if(argc==2&&std::strcmp(argv[1],"--profile")==0)
            std::printf("%s %.3f\n",name,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
        double energy=0;
        for(float x:samples)energy+=x*x;
        assert(std::isfinite(energy)&&energy>0);
        if(argc==2&&std::strcmp(argv[1],"--raw")==0)
            std::fwrite(samples.data(),sizeof(float),samples.size(),stdout);
    }
    assert(count==30);
}
