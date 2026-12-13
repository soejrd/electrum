#include "trx_metal_core.h"
#include <assert.h>
#include <string.h>

static uint32_t random_word(void)
{
    static uint32_t state = 17;
    state = state * 1664525u + 1013904223u;
    return state;
}

// Original full-width DSP operations, independent of the optimized helpers.
static uint32_t word(uint64_t a)
{
    int64_t v = md_signed_bits(a, 56);
    if(v < -(INT64_C(0x800000) << 24)) return 0x800000;
    if(v >  (INT64_C(0x7fffff) << 24)) return 0x7fffff;
    return md_mid(a);
}

int main(void)
{
    for(unsigned i=0;i<100000;++i){
        uint64_t a = (uint64_t)random_word()<<32;
        a |= random_word();
        assert(md_acc_to_word(a)==word(a));
        assert(md_s24((uint32_t)a)==md_signed_bits(a,24));
        unsigned n=i%48;
        int64_t v=md_signed_bits(a,56), scale=INT64_C(1)<<n;
        int64_t shifted=v>=0?v/scale:-((-v+scale-1)/scale);
        assert(md_asr(a,n)==((uint64_t)shifted&MD_MASK56));
    }
    const uint32_t *waves[]={metal_square_0,metal_square_1,metal_square_2,
                             metal_square_3,metal_square_4,metal_square_5};
    const unsigned periods[]={114,102,86,80,58,52};
    // CH/OH add noise, CY starts with an empty mix. Cover every starting
    // phase, including edges and wraps, with independent signed gains.
    for(int add=0;add<=1;++add)for(unsigned phase=0;phase<1024;++phase){
        uint32_t expected[32],actual[32],pos[6],gains[6],cursor[6];
        for(unsigned i=0;i<32;++i)actual[i]=expected[i]=random_word()&MD_MASK24;
        for(unsigned s=0;s<6;++s){
            cursor[s]=pos[s]=phase%periods[s];
            gains[s]=phase<114?0x7fffff:random_word()&MD_MASK24;
            for(unsigned i=0;i<32;++i){
                uint64_t p=md_mpy(waves[s][pos[s]],gains[s]);
                if(s||add)p=md_add(p,md_from24(expected[i]));
                expected[i]=word(p);
                pos[s]=(pos[s]+1)%periods[s];
            }
        }
        metal_source(actual,0,cursor,gains,add);
        assert(!memcmp(expected,actual,sizeof actual));
        assert(!memcmp(pos,cursor,sizeof pos));
    }
}
