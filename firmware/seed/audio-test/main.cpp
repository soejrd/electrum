// SPDX-License-Identifier: MIT
#include "daisy_seed.h"
#include "util/CpuLoadMeter.h"
#include "audio_test.h"

static daisy::DaisySeed seed;
static daisy::CpuLoadMeter load;
static AudioTest audio_test;
// Delay/reverb lines live in the Seed's 64 MB SDRAM; internal SRAM holds code.
static float DSY_SDRAM_BSS send_memory[BenchSends::floats_needed];
static constexpr size_t block_size=48;

// bench_qspi.lds places the per-sample code in ITCM and the TRX_CP/TRX_CH
// tables in D2 SRAM; copy both from QSPI before any constructor uses them.
extern "C" unsigned char _sitcm_text[],_eitcm_text[],_siitcm_text[];
extern "C" unsigned char _sd2_tables[],_ed2_tables[],_sid2_tables[];
__attribute__((constructor(101))) static void fast_copy() {
    // The tables reach into D2 SRAM2. Under the bootloader SystemInit is skipped,
    // so make sure all three D2 SRAM clocks are on before touching them.
    RCC->AHB2ENR|=RCC_AHB2ENR_D2SRAM1EN|RCC_AHB2ENR_D2SRAM2EN|RCC_AHB2ENR_D2SRAM3EN;
    __DSB();
    for(unsigned char *d=_sitcm_text,*s=_siitcm_text;d!=_eitcm_text;)*d++=*s++;
    for(unsigned char *d=_sd2_tables,*s=_sid2_tables;d!=_ed2_tables;)*d++=*s++;
    __DSB();__ISB();
}

static void AudioCallback(daisy::AudioHandle::InputBuffer,
                          daisy::AudioHandle::OutputBuffer out, size_t size) {
    load.OnBlockStart();
    for(size_t i=0;i<size;++i)
        audio_test.output_frame(out[0][i],out[1][i]); // Seed AUDIO OUT 1 = L, OUT 2 = R
    load.OnBlockEnd();
}
int main() {
    seed.Init();
    seed.SetLed(true);seed.DelayMs(1000);seed.SetLed(false); // 1 s on: program started
    seed.SetAudioSampleRate(daisy::SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed.SetAudioBlockSize(block_size);
    if(!audio_test.init(send_memory))for(;;){seed.SetLed(true);seed.DelayMs(100);seed.SetLed(false);seed.DelayMs(100);}
    load.Init(seed.AudioSampleRate(),block_size);
    seed.StartAudio(AudioCallback);
    // After the 1 s start light: CPU report on the Seed LED, repeating: N short blinks = peak audio-callback
    // load over the last cycle, in tens of percent (3 blinks = up to 30%).
    // 10 blinks means the callback ran out of time: expect crackle.
    for(;;){
        seed.SetLed(false);seed.DelayMs(1500);
        const int blinks=std::clamp(int(std::ceil(load.GetMaxCpuLoad()*10)),1,10);
        load.Reset();
        for(int i=0;i<blinks;++i){seed.SetLed(true);seed.DelayMs(150);seed.SetLed(false);seed.DelayMs(250);}
    }
}
