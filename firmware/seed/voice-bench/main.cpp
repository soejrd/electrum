// Voice bench: plays one MD or MONO2K/FM+ voice on up to sixteen instances and reports how much of
// the audio time its rendering takes, for every voice in turn. See README.md.
#include "daisy_seed.h"
#include "util/CpuLoadMeter.h"
#include "voice_bench.h"
#include <cstdlib>
#include <cstring>
#include <new>

static daisy::DaisySeed seed;
using Log = daisy::Logger<daisy::LOGGER_EXTERNAL>; // USB_HS header pins, routed to J1
static daisy::CpuLoadMeter load;
alignas(VoiceBench) static unsigned char bench_storage[sizeof(VoiceBench)];
static VoiceBench* bench = nullptr;
static constexpr std::size_t block_size = 68;

static char line[16];
static volatile bool line_ready = false;
static void usb_receive(std::uint8_t* data, std::uint32_t* length) {
    static unsigned n = 0;
    static bool overflow = false;
    static char text[sizeof line];
    for(std::uint32_t i = 0; i < *length; ++i) {
        const char c = char(data[i]);
        if(c == '\r' || c == '\n') {
            if(n && !overflow && !line_ready) { std::memcpy(line, text, n); line[n] = 0; line_ready = true; }
            if(n == 6 && !std::memcmp(text, "md-dfu", 6)) // straight from the interrupt: works even when the main loop is stuck
                daisy::System::ResetToBootloader(daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
            n = 0; overflow = false;
        } else if(n < sizeof text - 1) text[n++] = c;
        else overflow = true;
    }
}

// Hot code in ITCM and tables in fast RAM, as in the instrument (../panel-beat).
extern "C" unsigned char _sitcm_text[], _eitcm_text[], _siitcm_text[];
extern "C" unsigned char _sd2_tables[], _ed2_tables[], _sid2_tables[];
extern "C" unsigned char _ssdram_tables[], _esdram_tables[], _sisdram_tables[];
extern "C" const std::uint32_t md_trx_b2_sine[32768];
extern "C" { std::uint32_t md_trx_b2_sine_lo[16384], md_trx_b2_sine_hi[16384]; }
__attribute__((constructor(101))) static void fast_copy() {
    RCC->AHB2ENR |= RCC_AHB2ENR_D2SRAM1EN | RCC_AHB2ENR_D2SRAM2EN | RCC_AHB2ENR_D2SRAM3EN; // SystemInit is skipped under the bootloader
    __DSB();
    for(unsigned char *d = _sitcm_text, *s = _siitcm_text; d != _eitcm_text;) *d++ = *s++;
    for(unsigned char *d = _sd2_tables, *s = _sid2_tables; d != _ed2_tables;) *d++ = *s++;
    __DSB(); __ISB();
}
static void copy_tables() { // once the SDRAM runs, before any voice is built
    for(unsigned char *d = _ssdram_tables, *s = _sisdram_tables; d != _esdram_tables;) *d++ = *s++;
    std::memcpy(md_trx_b2_sine_lo, md_trx_b2_sine, sizeof md_trx_b2_sine_lo);
    std::memcpy(md_trx_b2_sine_hi, md_trx_b2_sine + 16384, sizeof md_trx_b2_sine_hi);
    __DSB();
}

static std::uint32_t cycles() { return DWT->CYCCNT; }
__attribute__((section(".text.bench_audio")))
static void audio(daisy::AudioHandle::InputBuffer, daisy::AudioHandle::OutputBuffer out, size_t size) {
    load.OnBlockStart();
    for(size_t i = 0; i < size; ++i) out[0][i] = out[1][i] = bench->output_frame();
    load.OnBlockEnd();
}

// Shares of the audio time, in hundredths of a percent: the voice renders of one
// 64-frame block against 64 frames at 44.1 kHz.
static unsigned share(std::uint64_t spent, std::uint32_t blocks) {
    const std::uint64_t budget = std::uint64_t(daisy::System::GetSysClkFreq()) * VoiceBench::block / 44100u;
    return blocks ? unsigned(spent * 10000 / (budget * blocks)) : 0;
}
static void report(const VoiceBench::Stats& s) {
    const unsigned n = bench->instances();
    const unsigned avg = share(s.cycles, s.blocks), peak = share(s.worst, 1);
    if(bench->kit())
        Log::PrintLine("kit| %-7s %-8s avg %u.%02u%% peak %u.%02u%% hits %u callback avg %d%% peak %d%%",
                       VoiceBench::kit_names[bench->kit() - 1], VoiceBench::pattern_names[bench->pattern()],
                       avg / 100, avg % 100, peak / 100, peak % 100, unsigned(s.hits),
                       int(load.GetAvgCpuLoad() * 100), int(load.GetMaxCpuLoad() * 100));
    else Log::PrintLine("voice| %-8s x%-2u avg %u.%02u%% (%u.%02u%% each) peak %u.%02u%% hits %u callback avg %d%% peak %d%%",
                   bench_voices[bench->voice()]->name, n, avg / 100, avg % 100, n ? avg / n / 100 : 0, n ? avg / n % 100 : 0,
                   peak / 100, peak % 100, unsigned(s.hits), int(load.GetAvgCpuLoad() * 100), int(load.GetMaxCpuLoad() * 100));
}

int main() {
    seed.Init(true); // 480 MHz
    Log::StartLog(false); // first, so md-dfu works even if something below hangs
    { daisy::UsbHandle usb; usb.SetReceiveCallback(usb_receive, daisy::UsbHandle::FS_EXTERNAL); }
    copy_tables();
    seed.SetAudioSampleRate(daisy::SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed.SetAudioBlockSize(block_size);
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55; DWT->CYCCNT = 0; DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    bench = new(bench_storage) VoiceBench;
    bench->clock = cycles;
    unsigned voice = 0, count = 16;
    bool cycling = true;
    bench->request(voice, count);
    load.Init(seed.AudioSampleRate(), block_size);
    seed.StartAudio(audio);
    seed.DelayMs(300);
    static daisy::GPIO headphones;
    headphones.Init(daisy::seed::D7, daisy::GPIO::Mode::OUTPUT); // PAM8908 enable, after the codec runs
    headphones.Write(true);
    std::uint32_t started = daisy::System::GetNow();
    bool settled = false;
    for(;;) {
        const std::uint32_t now = daisy::System::GetNow();
        seed.SetLed(now % 1000 < 100);
        // Eight seconds a voice: the first two settle, the last six are reported.
        if(!settled && now - started >= 2000) { (void)bench->take(); load.Reset(); settled = true; }
        if(now - started >= 8000) {
            report(bench->take());
            load.Reset();
            if(cycling) { voice = (voice + 1) % bench_voice_count; bench->request(voice, count); }
            started = now; settled = false;
        }
        if(!line_ready) continue;
        if(!std::strncmp(line, "voice ", 6)) {
            const int v = std::atoi(line + 6);
            if(v >= 1 && v <= int(bench_voice_count)) { voice = unsigned(v - 1); cycling = false; bench->request(voice, count); started = now; settled = false; }
        } else if(!std::strncmp(line, "count ", 6)) {
            const int c = std::atoi(line + 6);
            if(c >= 0 && c <= int(VoiceBench::max_instances)) { count = unsigned(c); bench->request(voice, count); started = now; settled = false; }
        } else if(!std::strncmp(line, "kit ", 4)) {
            // kit <1-2> [spread|unison|quarters]
            const int k = std::atoi(line + 4);
            const char* p = std::strchr(line + 4, ' ');
            VoiceBench::Pattern pattern = VoiceBench::spread;
            for(unsigned i = 0; p && i < VoiceBench::patterns; ++i) if(!std::strcmp(p + 1, VoiceBench::pattern_names[i])) pattern = VoiceBench::Pattern(i);
            if(k >= 1 && k <= int(VoiceBench::kits)) { cycling = false; bench->request_kit(unsigned(k), pattern); started = now; settled = false; }
        } else if(!std::strcmp(line, "all")) { cycling = true; started = now; settled = false; }
        else if(!std::strcmp(line, "list")) {
            for(unsigned i = 0; i < bench_voice_count; ++i) Log::PrintLine("%2u %s", i + 1, bench_voices[i]->name);
        } else Log::PrintLine("Commands: voice <1-%u> count <0-16> kit <1-2> [spread|unison|quarters] all list md-dfu", bench_voice_count);
        line_ready = false;
    }
}
