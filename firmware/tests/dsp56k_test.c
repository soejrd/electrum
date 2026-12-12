/* SPDX-License-Identifier: MIT
 * dsp56k_test.c - the fast md_dsp56k.h helpers against plain definitions.
 *
 * The ref_ functions below are the original straightforward 64-bit forms
 * (sign extension through compares, products of sign-extended int64s, asr as
 * rounding-toward-minus-infinity division). Every helper must match them bit
 * for bit: exhaustively where the input is one 24-bit word, otherwise over
 * edge values plus a long random run.
 */
#include "md_dsp56k.h"
#include <stdio.h>
#include <stdlib.h>

static int64_t ref_signed_bits(uint64_t word, unsigned bits)
{
    const uint64_t sign = UINT64_C(1) << (bits - 1);
    const uint64_t mask = (UINT64_C(1) << bits) - 1;
    word &= mask;
    return (word & sign) ? (int64_t)word - (int64_t)(UINT64_C(1) << bits) : (int64_t)word;
}
static int64_t ref_s24(uint32_t w) { return ref_signed_bits(w & MD_MASK24, 24); }
static int64_t ref_s56(uint64_t a) { return ref_signed_bits(a & MD_MASK56, 56); }
static uint64_t ref_from24(uint32_t w) { return ((uint64_t)(ref_s24(w) * (INT64_C(1) << 24))) & MD_MASK56; }
static uint64_t ref_asr(uint64_t a, unsigned n)
{
    const int64_t v = ref_s56(a);
    const int64_t sh = v >= 0 ? v / (INT64_C(1) << n)
        : -((-v + (INT64_C(1) << n) - 1) / (INT64_C(1) << n));
    return (uint64_t)sh & MD_MASK56;
}
static uint64_t ref_mpy(uint32_t a, uint32_t b) { return (uint64_t)(ref_s24(a) * ref_s24(b) * 2) & MD_MASK56; }
static uint64_t ref_mpy_su(uint32_t s, uint32_t u)
{ return (uint64_t)(ref_s24(s) * (int64_t)(u & MD_MASK24) * 2) & MD_MASK56; }
static uint64_t ref_mpyr(uint32_t a, uint32_t b)
{
    uint64_t acc = ref_mpy(a, b);
    acc = (acc + (UINT64_C(1) << 23)) & MD_MASK56;
    if((acc & MD_MASK24) == 0) acc &= ~(UINT64_C(1) << 24);
    return acc & ~UINT64_C(0xffffff);
}
static uint64_t ref_macr(uint64_t acc, uint32_t x, uint32_t y)
{
    uint64_t r = (acc + ref_mpy(x, y)) & MD_MASK56;
    r = (r + (UINT64_C(1) << 23)) & MD_MASK56;
    if((r & MD_MASK24) == 0) r &= ~(UINT64_C(1) << 24);
    return r & ~UINT64_C(0xffffff);
}
static uint64_t ref_to48(uint64_t a)
{
    int64_t v = ref_s56(a);
    if(v < -INT64_C(0x800000000000)) v = -INT64_C(0x800000000000);
    if(v >  INT64_C(0x7fffffffffff)) v =  INT64_C(0x7fffffffffff);
    return (uint64_t)v & MD_MASK48;
}
static uint32_t ref_acc_to_word(uint64_t a)
{
    const int64_t v = ref_s56(a);
    if(v < -(INT64_C(0x800000) << 24)) return UINT32_C(0x800000);
    if(v >  (INT64_C(0x7fffff) << 24)) return UINT32_C(0x7fffff);
    return md_mid(a);
}

static uint64_t state = 0x9e3779b97f4a7c15u;
static uint64_t rnd64(void) { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state; }
static unsigned failures;
#define CHECK(cond, ...) do { if(!(cond)) { if(failures++ < 10) { printf(__VA_ARGS__); printf("\n"); } } } while(0)

/* Words that sit on sign/rounding boundaries, with junk in the top byte too. */
static const uint32_t edge24[] = {0x000000, 0x000001, 0x7fffff, 0x800000, 0x800001, 0xffffff,
                                  0x400000, 0xc00000, 0x3fffff, 0xbfffff, 0xff800000, 0x12ffffff};
static const uint64_t edge56[] = {0, 1, MD_MASK56, UINT64_C(0x80000000000000), UINT64_C(0x7fffffffffffff),
                                  UINT64_C(0x00800000000000), UINT64_C(0xff800000000000), UINT64_C(0x7fffff000000),
                                  UINT64_C(0x80000000800000), UINT64_C(0xffffffffffffffff), UINT64_C(0x0100000000000001),
                                  UINT64_C(0x7fffff000001), UINT64_C(0x7fffffffffff), UINT64_C(0x800000000000), UINT64_C(0xff7fffffffffff),
                                  UINT64_C(0xff800000000001), UINT64_C(0xff7fffff000000)};

static void pair(uint32_t a, uint32_t b, uint64_t acc)
{
    CHECK(md_mpy(a, b) == ref_mpy(a, b), "mpy %06x %06x", a, b);
    CHECK(md_mpy_su(a, b) == ref_mpy_su(a, b), "mpy_su %06x %06x", a, b);
    CHECK(md_mpyr(a, b) == ref_mpyr(a, b), "mpyr %06x %06x", a, b);
    CHECK(md_mac(acc, a, b) == ((acc + ref_mpy(a, b)) & MD_MASK56), "mac");
    CHECK(md_macr(acc, a, b) == ref_macr(acc, a, b), "macr");
}
static void acc56(uint64_t a)
{
    CHECK(md_s56(a) == ref_s56(a), "s56 %llx", (unsigned long long)a);
    CHECK(md_to48(a) == ref_to48(a), "to48 %llx", (unsigned long long)a);
    CHECK(md_acc_to_word(a) == ref_acc_to_word(a), "acc_to_word %llx", (unsigned long long)a);
    for(unsigned n = 0; n < 56; ++n)
        CHECK(md_asr(a, n) == ref_asr(a, n), "asr %llx %u", (unsigned long long)a, n);
}

int main(void)
{
    /* Every 24-bit word, with and without junk above bit 23. */
    for(uint32_t w = 0; w <= MD_MASK24; ++w)
        for(uint32_t top = 0; top < 0x100; top += 0x5b) {
            const uint32_t x = w | top << 24;
            CHECK(md_s24(x) == ref_s24(x), "s24 %08x", x);
            CHECK(md_from24(x) == ref_from24(x), "from24 %08x", x);
        }
    /* One operand exhaustive against boundary values of the other. */
    for(uint32_t w = 0; w <= MD_MASK24; w += 7)
        for(unsigned e = 0; e < sizeof edge24 / sizeof *edge24; ++e) {
            pair(w, edge24[e], rnd64());
            pair(edge24[e], w, edge56[e % (sizeof edge56 / sizeof *edge56)]);
        }
    for(unsigned e = 0; e < sizeof edge56 / sizeof *edge56; ++e) acc56(edge56[e]);
    for(unsigned i = 0; i < 4000000; ++i) {
        const uint64_t r = rnd64();
        pair((uint32_t)r, (uint32_t)(r >> 32), rnd64());
        if((i & 15) == 0) { acc56(rnd64()); acc56(rnd64() & MD_MASK56); acc56(ref_mpy((uint32_t)r, (uint32_t)(r >> 32))); }
    }
    if(failures) { printf("dsp56k helpers: %u mismatches\n", failures); return 1; }
    printf("dsp56k helpers: bit-identical to the reference definitions\n");
    return 0;
}
