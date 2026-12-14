// Panel beats: the panel's step buttons start beats, the Seed plays them on drum
// voices and tells the panel which step sounds. Also carries the panel firmware
// and the loader commands of ../g0-flasher (probe, flash, boot, md-dfu).
#include "../g0-flasher/panel_loader.h"
#include "util/CpuLoadMeter.h"
#include "beat_player.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

static daisy::CpuLoadMeter load;
alignas(BeatPlayer) static unsigned char player_storage[sizeof(BeatPlayer)]; // built after the tables are in SDRAM
static BeatPlayer* player = nullptr;
static float DSY_SDRAM_BSS delay_memory[BenchSends::delay_floats];
static float DTCM_MEM_SECTION reverb_memory[BenchSends::reverb_floats];
static constexpr size_t block_size = 68; // 62 or 63 engine frames
static_assert(block_size*147<=BeatPlayer::block*160);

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
    __DSB(); __ISB();
}
#if BEAT_PROFILE
static std::uint32_t cycles() { return DWT->CYCCNT; }
static std::uint64_t callback_cycles = 0;
static std::uint32_t callback_worst = 0, callbacks = 0;
#endif
__attribute__((section(".text.panel_audio")))
static void audio(daisy::AudioHandle::InputBuffer, daisy::AudioHandle::OutputBuffer out, size_t size) {
    load.OnBlockStart();
#if BEAT_PROFILE
    const std::uint32_t start = cycles();
#endif
    for(size_t i = 0; i < size; ++i) player->output_frame(out[0][i], out[1][i]);
#if BEAT_PROFILE
    const std::uint32_t spent = cycles() - start;
    callback_cycles += spent; ++callbacks;
    if(spent > callback_worst) callback_worst = spent;
#endif
    load.OnBlockEnd();
}

// The panel repeats "!<beat> <volume> <bpm>" every half second, so both chips
// agree again after either one restarts.
static BeatPlayer::Request wanted;
static std::uint32_t heard_at = 0;
static bool panel_line(const char* text) {
    if(text[0] != '!') return false;
    char* end;
    const long beat = std::strtol(text + 1, &end, 10), volume = std::strtol(end, &end, 10), bpm = std::strtol(end, &end, 10);
    if(*end || beat < 0 || beat > BEATS || volume < 0 || volume > 10 || bpm < BEAT_BPM_MIN || bpm > BEAT_BPM_MAX) return true; // garbled: wait for the repeat
    if(beat != wanted.beat) Log::PrintLine("beat| %s", beat ? beats[beat - 1].name : "stop");
    wanted = {std::uint8_t(beat), std::uint8_t(volume), std::uint8_t(bpm)};
    heard_at = daisy::System::GetNow();
    player->request(wanted);
    return true;
}
#if BEAT_PROFILE
// Prints one window in hundredths of a percent (or only discards it). Averages are
// shares of real time; "worst" is the slowest render, all stages of that same
// render, against one audio callback. Stages: voice mod filter insert amp mix.
static void profile_report(unsigned beat, bool print) {
    player->swap_profile.store(true, std::memory_order_release);
    while(player->swap_profile.load(std::memory_order_acquire)) relay();
    __disable_irq();
    const std::uint64_t sum = callback_cycles; const std::uint32_t worst = callback_worst, count = callbacks;
    callback_cycles = 0; callback_worst = callbacks = 0;
    __enable_irq();
    BeatPlayer::Profile& p = player->idle_profile();
    const std::uint64_t callback_budget = std::uint64_t(daisy::System::GetSysClkFreq()) * block_size / 48000u;
    const std::uint64_t render_budget = std::uint64_t(daisy::System::GetSysClkFreq()) * BeatPlayer::block / 44100u;
    if(print && p.renders && count) {
        const auto average = [&](unsigned s) { return unsigned(p.total[s] * 10000 / (render_budget * p.renders)); };
        const auto peak = [&](unsigned s) { return unsigned(std::uint64_t(p.worst[s]) * 10000 / callback_budget); };
        Log::PrintLine("prof| beat %u renders %u callback %u worst %u render worst %u step %u", beat, unsigned(p.renders),
                       unsigned(sum * 10000 / (callback_budget * count)), unsigned(std::uint64_t(worst) * 10000 / callback_budget),
                       unsigned(std::uint64_t(p.worst_render) * 10000 / callback_budget), unsigned(p.worst_step));
        for(unsigned t = 0; t < BeatPlayer::tracks; ++t) {
            const unsigned s = t * BeatPlayer::track_stages;
            if(!p.total[s]) continue;
            relay(); // keep the panel link alive between lines
            Log::PrintLine("prof| %s avg %u %u %u %u %u %u worst %u %u %u %u %u %u", BeatPlayer::suffixes[t],
                           average(s), average(s + 1), average(s + 2), average(s + 3), average(s + 4), average(s + 5),
                           peak(s), peak(s + 1), peak(s + 2), peak(s + 3), peak(s + 4), peak(s + 5));
        }
        relay();
        Log::PrintLine("prof| shared avg setup %u sends %u master %u worst setup %u sends %u master %u",
                       average(BeatPlayer::stage_setup), average(BeatPlayer::stage_sends), average(BeatPlayer::stage_master),
                       peak(BeatPlayer::stage_setup), peak(BeatPlayer::stage_sends), peak(BeatPlayer::stage_master));
    }
    p = BeatPlayer::Profile{};
}
#endif
int main() {
    seed.Init(true); // 480 MHz
    Log::StartLog(false); // first, so md-dfu works even if something below hangs
    { daisy::UsbHandle usb; usb.SetReceiveCallback(usb_receive, daisy::UsbHandle::FS_EXTERNAL); }
    for(unsigned char *d = _ssdram_tables, *s = _sisdram_tables; d != _esdram_tables;) *d++ = *s++;
    std::memcpy(md_trx_b2_sine_lo, md_trx_b2_sine, sizeof md_trx_b2_sine_lo);
    std::memcpy(md_trx_b2_sine_hi, md_trx_b2_sine + 16384, sizeof md_trx_b2_sine_hi);
    __DSB();
    seed.SetAudioSampleRate(daisy::SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed.SetAudioBlockSize(block_size);
    panel.init();
    player = new(player_storage) BeatPlayer;
#if BEAT_PROFILE
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55; DWT->CYCCNT = 0; DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    player->clock = cycles;
#endif
    const bool ready = player->init(delay_memory, reverb_memory);
    load.Init(seed.AudioSampleRate(), block_size);
    static daisy::GPIO headphones;
    if(ready) {
        seed.StartAudio(audio);
        seed.DelayMs(300);
        headphones.Init(daisy::seed::D7, daisy::GPIO::Mode::OUTPUT); // PAM8908 enable, after the codec runs
        headphones.Write(true);
    }
    std::uint32_t sent = player->steps_played(), reported = daisy::System::GetNow();
    unsigned measured=0;
    for(;;) {
        const std::uint32_t now = daisy::System::GetNow(), steps = player->steps_played();
        if(steps != sent) { sent = steps; panel.send(std::uint8_t(0x80u | (steps & 15u))); } // the step now sounding
        seed.SetLed(wanted.beat ? (steps & 3u) == 0 : now % 1000 < 100);
        relay();
        if(wanted.beat && daisy::System::GetNow() - heard_at > 4000) { wanted.beat = 0; player->request(wanted); Log::PrintLine("beat| panel silent, stopped"); }
        if(measured!=wanted.beat){
#if BEAT_PROFILE
            if(ready) profile_report(measured, false);
#endif
            measured=wanted.beat;
            reported=now;
            load.Reset();
        }
        if(now - reported >= 10000) {
            reported = now;
            if(ready) Log::PrintLine("audio| beat %u avg %d%% peak %d%% hits %u", measured, int(load.GetAvgCpuLoad() * 100), int(load.GetMaxCpuLoad() * 100), player->hits());
            else Log::PrintLine("audio| VOICES FAILED TO START");
            load.Reset();
#if BEAT_PROFILE
            if(ready) profile_report(measured, measured != 0);
#endif
        }
        if(!line_ready) continue;
        if(!std::strncmp(line, "play ", 5)) { const int n = std::atoi(line + 5); if(n >= 1 && n <= BEATS) panel.send(std::uint8_t('A' + n - 1)); }
        else if(!std::strcmp(line, "stop")) panel.send('Z');
        else if(!loader_command()) Log::PrintLine("Commands: play <1-22> stop probe flash boot + _ 0 md-dfu");
        line_ready = false;
    }
}
