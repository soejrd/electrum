// SPDX-License-Identifier: MIT
#include "daisy_seed.h"
#include "util/CpuLoadMeter.h"
#include "audio_test.h"
#include <new>

static daisy::DaisySeed seed;
static daisy::CpuLoadMeter load;
// Constructed in main() after seed.Init(): voice construction reads the voice
// tables, which the sixteen-track build keeps in SDRAM (started by seed.Init).
alignas(AudioTest) static unsigned char test_storage[sizeof(AudioTest)];
static AudioTest* test=nullptr;
// The 176 KB delay lines live in the Seed's 64 MB SDRAM; the predelay and the
// four reverb lines (44 KB, touched every sample) in DTCM.
static float DSY_SDRAM_BSS delay_memory[BenchSends::delay_floats];
static float DTCM_MEM_SECTION reverb_memory[BenchSends::reverb_floats];
// 34 output frames at 48 kHz need ~31.2 engine frames, so each callback runs at
// most one 32-frame engine/voice block. 48 needed ~44.1, so about four in ten
// callbacks ran two blocks and the peak load was ~1.45x the average.
static constexpr size_t block_size=BENCH_BLOCK+2; // 48 kHz frames; covers one 44.1 kHz render block
// Profile report over USB serial (CDC). LOGGER_EXTERNAL is the Seed USB_HS
// header pins, which the carrier routes to J1 (the bootloader port); build with
// BENCH_LOG_INTERNAL=1 to use the Seed's own micro-USB instead.
#ifndef BENCH_LOG_INTERNAL
#define BENCH_LOG_INTERNAL 0
#endif
using Log=daisy::Logger<BENCH_LOG_INTERNAL?daisy::LOGGER_INTERNAL:daisy::LOGGER_EXTERNAL>;
static std::uint32_t cycles(){return DWT->CYCCNT;}
// Hands-free reflash: the host writes "md-dfu" to the report port and the main
// loop restarts into the Daisy bootloader (it waits there until a flash; the
// STM ROM DFU, the libDaisy default, cannot write QSPI).
static constexpr char dfu_word[]="md-dfu";
static volatile bool dfu_requested=false;
static volatile unsigned dfu_match=0;
static void usb_receive(std::uint8_t* data,std::uint32_t* length){
    for(std::uint32_t i=0;i<*length;++i){
        unsigned m=dfu_match;
        m=data[i]==std::uint8_t(dfu_word[m])?m+1:data[i]==std::uint8_t(dfu_word[0])?1:0;
        if(m==sizeof dfu_word-1){dfu_requested=true;m=0;}
        dfu_match=m;
    }
}
// DelayMs that leaves for the bootloader as soon as it is requested.
static void wait_ms(std::uint32_t ms){
    for(std::uint32_t t=0;t<ms;t+=10){
        if(dfu_requested){seed.SetLed(true);daisy::System::ResetToBootloader(daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);}
        seed.DelayMs(10);
    }
}
static volatile std::uint64_t callback_cycles=0;
static volatile std::uint32_t callback_worst=0,callbacks=0;

// bench_qspi.lds places the per-sample code in ITCM and the TRX_CP/TRX_CH
// tables in D2 SRAM; copy both from QSPI before any constructor uses them.
extern "C" unsigned char _sitcm_text[],_eitcm_text[],_siitcm_text[];
extern "C" unsigned char _sd2_tables[],_ed2_tables[],_sid2_tables[];
#if BENCH_TRACKS==16
extern "C" unsigned char _ssdram_tables[],_esdram_tables[],_sisdram_tables[];
// Fast-RAM copy of the TRX B2 sine (md_trx_b2_sine.h): lower half in D2 SRAM
// (bench16_qspi.lds .d2_bss), upper half in AXI SRAM. Filled from the SDRAM
// table before any voice runs.
extern "C" const std::uint32_t md_trx_b2_sine[32768];
extern "C" { std::uint32_t md_trx_b2_sine_lo[16384],md_trx_b2_sine_hi[16384]; }
#endif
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
    const std::uint32_t start=cycles();
    for(size_t i=0;i<size;++i)
        test->output_frame(out[0][i],out[1][i]); // Seed AUDIO OUT 1 = L, OUT 2 = R
    const std::uint32_t spent=cycles()-start;
    callback_cycles+=spent;if(spent>callback_worst)callback_worst=spent;++callbacks;
    load.OnBlockEnd();
}

// Tenths of a percent as "12.3".
static void percent(char* text,std::size_t size,std::uint64_t part,std::uint64_t whole){
    const unsigned long tenths=whole?(unsigned long)(part*1000/whole):0;
    snprintf(text,size,"%3lu.%lu%%",tenths/10,tenths%10);
}
// One report: average share of all CPU time and worst single 32-frame render
// per stage, plus the callback's average and worst load against its budget.
// BENCH_RAMP: start with one track and add one per report while the peak
// callback load stays under 80%, so an overloaded kit still reports (at 100%
// the audio interrupt starves this loop). Default on for the sixteen-track kit.
#ifndef BENCH_RAMP
#define BENCH_RAMP (BENCH_TRACKS==16&&!BENCH_LISTEN)
#endif
// Returns the peak callback load of the period (1.0 = whole budget).
static float report(std::uint32_t& previous){
    AudioTest::Profile profile;
    std::uint64_t callback_sum;std::uint32_t worst,count;
    __disable_irq();
    profile=test->profile;test->profile=AudioTest::Profile{};
    callback_sum=callback_cycles;worst=callback_worst;count=callbacks;
    callback_cycles=0;callback_worst=0;callbacks=0;
    __enable_irq();
    const std::uint32_t now=cycles(),elapsed=now-previous;previous=now;
    const std::uint32_t mhz=daisy::System::GetSysClkFreq()/1000000u;
    const std::uint64_t budget=std::uint64_t(daisy::System::GetSysClkFreq())*block_size/48000u;
    char a[16],b[16];
    Log::PrintLine("--- %lu MHz, block %u @ 48 kHz, %lu callbacks, %lu renders, %u/%u tracks",(unsigned long)mhz,unsigned(block_size),
                   (unsigned long)count,(unsigned long)profile.renders,test->active_tracks(),AudioTest::tracks);
    percent(a,sizeof a,callback_sum,count*budget);percent(b,sizeof b,worst,budget);
    Log::PrintLine("callback  avg %s  peak %s",a,b);
    // One line per track: voice share and its worst render, then the chain
    // stages (filter/resonator with LFOs, FX insert; chain builds only) and Amp.
    const unsigned long div=mhz?mhz:1;
    for(unsigned t=0;t<test->active_tracks();++t){
        const unsigned s=AudioTest::stages_per_track*t;
        percent(a,sizeof a,profile.cycles[s+AudioTest::stage_voice],elapsed);percent(b,sizeof b,profile.cycles[s+AudioTest::stage_amp],elapsed);
        if(AudioTest::chain){
            char m[16],f[16],n[16];
            percent(m,sizeof m,profile.cycles[s+AudioTest::stage_mod],elapsed);
            percent(f,sizeof f,profile.cycles[s+AudioTest::stage_fx],elapsed);percent(n,sizeof n,profile.cycles[s+AudioTest::stage_insert],elapsed);
            Log::PrintLine("%-6s voice %s worst %3lu us  mod %s  fx %s  ins %s  amp %s",AudioTest::suffixes[t],a,
                           (unsigned long)(profile.worst[s+AudioTest::stage_voice]/div),m,f,n,b);
        }else
            Log::PrintLine("%-6s voice %s worst %3lu us  amp %s",AudioTest::suffixes[t],a,
                           (unsigned long)(profile.worst[s+AudioTest::stage_voice]/div),b);
    }
    percent(a,sizeof a,profile.cycles[AudioTest::stage_sends],elapsed);
    Log::PrintLine("sends        %s worst %3lu us",a,(unsigned long)(profile.worst[AudioTest::stage_sends]/div));
    return budget?float(worst)/float(budget):0.f;
}
int main() {
    seed.Init(true); // 480 MHz (Boost) instead of the 400 MHz default
    seed.SetLed(true);seed.DelayMs(1000);seed.SetLed(false); // 1 s on: program started
    seed.SetAudioSampleRate(daisy::SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed.SetAudioBlockSize(block_size);
#if BENCH_TRACKS==16
    for(unsigned char *d=_ssdram_tables,*s=_sisdram_tables;d!=_esdram_tables;)*d++=*s++; // ~2.6 MB, QSPI -> SDRAM
    for(unsigned i=0;i<16384;++i){md_trx_b2_sine_lo[i]=md_trx_b2_sine[i];md_trx_b2_sine_hi[i]=md_trx_b2_sine[16384+i];}
    __DSB();
#endif
    test=new(test_storage) AudioTest;
    if(!test->init(delay_memory,reverb_memory))for(;;){seed.SetLed(true);seed.DelayMs(100);seed.SetLed(false);seed.DelayMs(100);}
    load.Init(seed.AudioSampleRate(),block_size);
    // DWT cycle counter for the profile (wraps every ~8.9 s at 480 MHz; reports are
    // a few seconds apart).
    CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR=0xC5ACCE55;DWT->CYCCNT=0;DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;
    test->clock=cycles;
    if(BENCH_RAMP)test->requested_tracks=1;
    if(BENCH_LISTEN)test->requested_tracks=4;
    Log::StartLog(false); // do not wait for a host; lines are dropped until one connects
    {daisy::UsbHandle usb;usb.SetReceiveCallback(usb_receive,BENCH_LOG_INTERNAL?daisy::UsbHandle::FS_INTERNAL:daisy::UsbHandle::FS_EXTERNAL);}
    std::uint32_t previous=cycles();
    seed.StartAudio(AudioCallback);
    // Headphones: enable the carrier's PAM8908 (EN on Seed D7, pulled low by
    // default) once the codec is running, as docs/hardware/audio.md asks.
    static daisy::GPIO headphones;
    seed.DelayMs(300);
    headphones.Init(daisy::seed::D7,daisy::GPIO::Mode::OUTPUT);
    headphones.Write(true);
    // After the 1 s start light: CPU report on the Seed LED, repeating: N short blinks = peak audio-callback
    // load over the last cycle, in tens of percent (3 blinks = up to 30%).
    // 10 blinks means the callback ran out of time: expect crackle.
    for(;;){
        seed.SetLed(false);wait_ms(1500);
        const int blinks=std::clamp(int(std::ceil(load.GetMaxCpuLoad()*10)),1,10);
        load.Reset();
        const float peak=report(previous);
        if(BENCH_RAMP&&test->active_tracks()==test->requested_tracks&&peak<.8f&&test->requested_tracks<AudioTest::tracks)
            test->requested_tracks=test->requested_tracks+1;
        for(int i=0;i<blinks;++i){seed.SetLed(true);wait_ms(150);seed.SetLed(false);wait_ms(250);}
    }
}
