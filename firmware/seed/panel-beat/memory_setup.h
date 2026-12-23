#pragma once
// Copies hot code and tables to fast memory. Include once, from main.cpp.
#include <cstring>
extern "C" unsigned char _sitcm_text[], _eitcm_text[], _siitcm_text[];
extern "C" unsigned char _sd2_tables[], _ed2_tables[], _sid2_tables[]; // clap and hat tables
extern "C" unsigned char _ssdram_tables[], _esdram_tables[], _sisdram_tables[];
// Lower half in D2 SRAM, upper half in AXI SRAM (md_trx_b2_sine.h).
extern "C" const std::uint32_t md_trx_b2_sine[32768];
extern "C" { std::uint32_t md_trx_b2_sine_lo[16384], md_trx_b2_sine_hi[16384]; }
__attribute__((constructor(101))) static void fast_copy() {
    RCC->AHB2ENR |= RCC_AHB2ENR_D2SRAM1EN | RCC_AHB2ENR_D2SRAM2EN | RCC_AHB2ENR_D2SRAM3EN; // SystemInit is skipped under the bootloader
    __DSB();
    for(unsigned char *d = _sitcm_text, *s = _siitcm_text; d != _eitcm_text;) *d++ = *s++;
    for(unsigned char *d = _sd2_tables, *s = _sid2_tables; d != _ed2_tables;) *d++ = *s++;
    SCB_CleanDCache(); SCB_InvalidateICache(); // code that was copied to AXI SRAM with .data
    __DSB(); __ISB();
}
static void copy_tables() { // once the SDRAM runs, before any voice is built
    for(unsigned char *d = _ssdram_tables, *s = _sisdram_tables; d != _esdram_tables;) *d++ = *s++;
    std::memcpy(md_trx_b2_sine_lo, md_trx_b2_sine, sizeof md_trx_b2_sine_lo);
    std::memcpy(md_trx_b2_sine_hi, md_trx_b2_sine + 16384, sizeof md_trx_b2_sine_hi);
    __DSB();
}
