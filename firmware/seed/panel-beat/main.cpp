// Panel beats: the panel's step buttons start beats, the Seed plays them on drum
// voices and tells the panel which step sounds. Also carries the panel firmware
// and the loader commands of ../g0-flasher (probe, flash, boot, md-dfu).
#include "../g0-flasher/panel_loader.h"
#include "util/CpuLoadMeter.h"
#include "beat_player.h"
#include <cstdio>
#include <cstdlib>
#include <new>

static daisy::CpuLoadMeter load;
alignas(BeatPlayer) static unsigned char player_storage[sizeof(BeatPlayer)]; // built after the tables are in SDRAM
static BeatPlayer* player = nullptr;
static float DSY_SDRAM_BSS delay_memory[BenchSends::delay_floats];
static float DTCM_MEM_SECTION reverb_memory[BenchSends::reverb_floats];
static constexpr size_t block_size = 104; // 95 or 96 engine frames
static_assert(block_size*147<=BeatPlayer::block*160);

extern "C" unsigned char _sitcm_text[], _eitcm_text[], _siitcm_text[];
extern "C" unsigned char _sd2_tables[], _ed2_tables[], _sid2_tables[]; // clap and hat tables
extern "C" unsigned char _ssdram_tables[], _esdram_tables[], _sisdram_tables[];
__attribute__((constructor(101))) static void fast_copy() {
    RCC->AHB2ENR |= RCC_AHB2ENR_D2SRAM1EN | RCC_AHB2ENR_D2SRAM2EN | RCC_AHB2ENR_D2SRAM3EN; // SystemInit is skipped under the bootloader
    __DSB();
    for(unsigned char *d = _sitcm_text, *s = _siitcm_text; d != _eitcm_text;) *d++ = *s++;
    for(unsigned char *d = _sd2_tables, *s = _sid2_tables; d != _ed2_tables;) *d++ = *s++;
    __DSB(); __ISB();
}
__attribute__((section(".text._ZN10BeatPlayer_callback")))
static void audio(daisy::AudioHandle::InputBuffer, daisy::AudioHandle::OutputBuffer out, size_t size) {
    load.OnBlockStart();
    for(size_t i = 0; i < size; ++i) player->output_frame(out[0][i], out[1][i]);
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
int main() {
    seed.Init(true); // 480 MHz
    Log::StartLog(false); // first, so md-dfu works even if something below hangs
    { daisy::UsbHandle usb; usb.SetReceiveCallback(usb_receive, daisy::UsbHandle::FS_EXTERNAL); }
    for(unsigned char *d = _ssdram_tables, *s = _sisdram_tables; d != _esdram_tables;) *d++ = *s++;
    __DSB();
    seed.SetAudioSampleRate(daisy::SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed.SetAudioBlockSize(block_size);
    panel.init();
    player = new(player_storage) BeatPlayer;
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
            measured=wanted.beat;
            reported=now;
            load.Reset();
        }
        if(now - reported >= 10000) {
            reported = now;
            if(ready) Log::PrintLine("audio| beat %u avg %d%% peak %d%% hits %u", measured, int(load.GetAvgCpuLoad() * 100), int(load.GetMaxCpuLoad() * 100), player->hits());
            else Log::PrintLine("audio| VOICES FAILED TO START");
            load.Reset();
        }
        if(!line_ready) continue;
        if(!std::strncmp(line, "play ", 5)) { const int n = std::atoi(line + 5); if(n >= 1 && n <= BEATS) panel.send(std::uint8_t('A' + n - 1)); }
        else if(!std::strcmp(line, "stop")) panel.send('Z');
        else if(!loader_command()) Log::PrintLine("Commands: play <1-22> stop probe flash boot + _ 0 md-dfu");
        line_ready = false;
    }
}
