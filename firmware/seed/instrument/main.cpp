// The instrument on the Daisy Seed: plays the owner's patterns and runs the panel.
// Also carries the panel firmware and the loader commands of ../g0-flasher.
#include "../g0-flasher/panel_loader.h"
#include "util/CpuLoadMeter.h"
#include "player.h"
#include "session.h"
#include "flash_writer.h"
#include "crash_guard.h"
#include <cstdlib>
#include <cstring>
#include <new>
#include <type_traits>

static daisy::CpuLoadMeter load;
static float per_block = 0; // one over the timer ticks between two callbacks
alignas(InstrumentPlayer) static unsigned char player_storage[sizeof(InstrumentPlayer)]; // built after the tables are in SDRAM
static InstrumentPlayer* player = nullptr;
static SoundGrid::Slow DSY_SDRAM_BSS slow_voices;
static SoundGrid::Fast DTCM_MEM_SECTION fast_voices;
static float DSY_SDRAM_BSS delay_memory[InstrumentPlayer::Sends::delay_floats];
static float DTCM_MEM_SECTION reverb_memory[InstrumentPlayer::Sends::reverb_floats];
alignas(PanelInstrument::Memory) static unsigned char DSY_SDRAM_BSS pattern_storage[sizeof(PanelInstrument::Memory)];
alignas(PanelSession) static unsigned char DSY_SDRAM_BSS session_storage[sizeof(PanelSession)]; // main loop only
// The SDRAM does not answer before seed.Init(). An object there that has something to construct would stop the board before USB
// comes up, so those are bytes here and are built in main().
static_assert(std::is_trivially_default_constructible_v<SoundGrid::Slow> && std::is_trivially_default_constructible_v<SoundGrid::Fast>);
static constexpr size_t block_size = 68; // 62 or 63 engine frames
static_assert(block_size*147<=InstrumentPlayer::block*160);

#include "../panel-beat/memory_setup.h"

static volatile bool stop_audio = false; // `crash 3`
static Hush hush;
static FlashWriter flash_writer(hush);

__attribute__((section(".text.panel_audio")))
static void audio(daisy::AudioHandle::InputBuffer, daisy::AudioHandle::OutputBuffer out, size_t size) {
    load.OnBlockStart();
    guard::audio_beat = guard::audio_beat + 1;
    while(stop_audio) {}
    const std::uint32_t began = daisy::System::GetTick();
    const bool quiet = hush.wanted.load(std::memory_order_relaxed);
    bool silent = true;
    for(size_t i = 0; i < size; ++i) {
        if(quiet && hush.gain <= 0) { out[0][i] = out[1][i] = 0; continue; }
        silent = false;
        player->output_frame(out[0][i], out[1][i]);
        if(quiet || hush.gain < 1) { // 5 ms down or up
            hush.gain = std::clamp(hush.gain + (quiet ? -1.f / 256 : 1.f / 256), 0.f, 1.f);
            out[0][i] *= hush.gain; out[1][i] *= hush.gain;
        }
    }
    if(silent) hush.silent.fetch_add(1, std::memory_order_relaxed);
    load.OnBlockEnd();
    player->spent(float(daisy::System::GetTick() - began) * per_block);
}

// Knobs: the panel counts every quarter of a step and sends the counts, so a lost line does no harm.
constexpr int quarters = 4;      // for one click
static std::uint8_t knob_count[9];
static int knob_turned[9] = {};  // quarters not used yet
static std::int32_t knob_total[9] = {};
static bool knobs_known = false; // the first report after a silence only sets the counts
static std::uint64_t pushes = 0; // as switches 45 to 53
static unsigned push_total[9] = {};
static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static std::uint32_t damaged = 0;
// "!k", two digits for each of the nine counts, three for the pushes, then the check over those 21.
static bool knob_line(const char* text) {
    std::uint8_t sum = 0, v[23];
    bool good = std::strlen(text) == 25;
    for(int i = 0; good && i < 23; ++i) {
        const int d = hex(text[2 + i]);
        good = d >= 0; v[i] = std::uint8_t(d);
        if(i < 21) sum = link_check(sum, std::uint8_t(text[2 + i]));
    }
    if(!good || (v[21] << 4 | v[22]) != sum) { ++damaged; return true; }
    for(int i = 0; i < 9; ++i) {
        const std::uint8_t count = std::uint8_t(v[2 * i] << 4 | v[2 * i + 1]);
        const int by = knobs_known ? std::int8_t(count - knob_count[i]) : 0;
        knob_count[i] = count; knob_turned[i] += by; knob_total[i] += by;
    }
    knobs_known = true;
    const std::uint64_t fresh = std::uint64_t((v[18] << 8 | v[19] << 4 | v[20]) & 0x1FF) << 45;
    for(int i = 0; i < 9; ++i) push_total[i] += unsigned((fresh & ~pushes) >> (45 + i) & 1);
    pushes = fresh;
    return true;
}
// "!c", where the panel chip had stopped (0: nowhere) and why it started (its RCC_CSR), eight digits each: once after every start of it.
static std::uint32_t panel_pc = 0, panel_why = 0;
static bool panel_started = false;
static bool crash_line(const char* text) {
    if(std::strlen(text) != 18) return false;
    panel_pc = panel_why = 0;
    for(int i = 0; i < 8; ++i) { panel_pc = panel_pc << 4 | unsigned(hex(text[2 + i]) & 15); panel_why = panel_why << 4 | unsigned(hex(text[10 + i]) & 15); }
    panel_started = true;
    return false; // also shown on USB
}
// "!p": the volume pot in thousandths, four hex digits, then the check.
static int panel_pot = -1;
constexpr bool pot_works = false; // the fitted one is faulty (28 December 2026): true again once it is replaced. `state` shows its reading either way
static bool pot_line(const char* text) {
    std::uint8_t sum = 0;
    int v = 0;
    if(std::strlen(text) != 8) { ++damaged; return true; }
    for(int i = 0; i < 4; ++i) { v = v << 4 | (hex(text[2 + i]) & 15); sum = link_check(sum, std::uint8_t(text[2 + i])); }
    if((hex(text[6]) << 4 | hex(text[7])) != sum || v > 1000) { ++damaged; return true; }
    panel_pot = v;
    return true;
}
// "!v": the lowest USB voltage and 3.3 V supply of the last second in mV, four hex digits each, then the check.
static bool power_line(const char* text) {
    std::uint8_t sum = 0;
    std::uint32_t v = 0;
    if(std::strlen(text) != 12) { ++damaged; return true; }
    for(int i = 0; i < 8; ++i) { v = v << 4 | unsigned(hex(text[2 + i]) & 15); sum = link_check(sum, std::uint8_t(text[2 + i])); }
    if((hex(text[10]) << 4 | hex(text[11])) != sum) { ++damaged; return true; }
    guard::live.power = v >> 16 | v << 16;
    return true;
}

// Buttons: what the panel reports, plus what the computer holds down for testing.
static std::uint64_t panel_switches = 0, computer_switches = 0, tapped = 0;
static std::uint32_t heard_at = 0, reports = 0;
static int panel_look[5] = {-1, -1, -1, -1, -1}; // display, screen saver, LEDs, colours, knob speed, as the panel keeps them
// "!sDDSSLLCCNNKK": the panel's look and the knob speed in hex, then the check over those ten digits. Once a second.
static bool look_line(const char* text) {
    if(std::strlen(text) != 14) return true;
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    std::uint8_t sum = 0;
    int v[6];
    for(int i = 0; i < 6; ++i) {
        const int hi = digit(text[2 + 2 * i]), lo = digit(text[3 + 2 * i]);
        if(hi < 0 || lo < 0) { ++damaged; return true; }
        v[i] = hi << 4 | lo;
        if(i < 5) { sum = link_check(sum, std::uint8_t(text[2 + 2 * i])); sum = link_check(sum, std::uint8_t(text[3 + 2 * i])); }
    }
    if(v[5] != sum) { ++damaged; return true; }
    for(int i = 0; i < 5; ++i) panel_look[i] = v[i];
    return true;
}
static bool panel_line(const char* text) {
    if(text[0] == '!' && text[1] == 's') return look_line(text);
    if(text[0] == '!' && text[1] == 'k') return knob_line(text);
    if(text[0] == '!' && text[1] == 'p') return pot_line(text);
    if(text[0] == '!' && text[1] == 'v') return power_line(text);
    if(text[0] == '!' && text[1] == 'c') return crash_line(text);
    if(text[0] != '!' || text[1] != 'h') return false;
    std::uint64_t v = 0;
    std::uint8_t sum = 0;
    unsigned check = 0;
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    const bool whole = std::strlen(text) == 16;
    bool good = whole;
    for(int i = 2; good && i < 16; ++i) {
        const int d = digit(text[i]);
        if(d < 0) good = false;
        else if(i < 14) { v = v << 4 | unsigned(d); sum = link_check(sum, std::uint8_t(text[i])); }
        else check = check << 4 | unsigned(d);
    }
    if(!good || check != sum) { ++damaged; return true; } // the panel repeats it
    panel_switches = v; heard_at = daisy::System::GetNow(); ++reports;
    return true;
}

// Packets go out a byte at a time between the other work, so that reading never waits.
struct Sender {
    std::uint8_t data[LINK_SCREEN_BYTES + 3];
    unsigned at = 0, length = 0;
    bool idle() const { return at == length; }
    void start(std::uint8_t type, const std::uint8_t* body, unsigned n) {
        std::uint8_t sum = link_check(0, type);
        data[0] = LINK_START; data[1] = type;
        for(unsigned i = 0; i < n; ++i) { data[2 + i] = body[i]; sum = link_check(sum, body[i]); }
        data[2 + n] = sum; at = 0; length = n + 3;
    }
    void pump() { while(at < length && (USART1->ISR & USART_ISR_TXE_TXFNF)) USART1->TDR = data[at++]; }
};
static Sender sender;

// For scripts/stress-board.py. "set <kind> <track> <step> <control> <value> [times]": a md::Command by number, bounds as in PanelInstrument::input;
// "store select|new|save|open <slot> [name]". Nothing here deletes a project, and `new` takes only an empty slot.
static void test_command(PanelSession& session, char* line) {
    char* word[8] = {}; int n = 0;
    for(char* p = std::strtok(line, " "); p && n < 8; p = std::strtok(nullptr, " ")) word[n++] = p;
    const auto number = [&](int i) { return i < n ? std::atoi(word[i]) : 0; };
    if(!std::strcmp(word[0], "set") && n >= 6) {
        bool good = number(1) >= 0 && number(1) <= int(md::CommandKind::MasterFineLock);
        for(int i = std::clamp(n > 6 ? number(6) : 1, 1, 128); good && i--;) good = session.input({md::CommandKind(number(1)), number(2), number(3), number(4), number(5)});
        Log::PrintLine("set| %d", int(good));
        return;
    }
    using A = md::StorageAction;
    md::StorageRequest r;
    if(n >= 3 && number(2) >= 0 && number(2) < 128) {
        r.slot = number(2);
        r.action = !std::strcmp(word[1], "select") ? A::SelectPattern : !std::strcmp(word[1], "new") ? A::NewProject : !std::strcmp(word[1], "save") ? A::SaveProject : !std::strcmp(word[1], "open") ? A::LoadProject : A::None;
        if(n > 3) std::strncpy(r.name, word[3], sizeof r.name - 1);
    }
    Log::PrintLine("store| %d", r.action == A::None ? -1 : session.store(r));
}
static void show_state(const PanelSession& session, double now) { // for tests from the computer
    std::uint8_t lights[LINK_LIGHT_BYTES], screen[LINK_SCREEN_BYTES];
    session.lights(lights, now); session.screen(screen, now);
    char codes[LINK_LIGHT_BYTES + 1];
    for(unsigned i = 0; i < LINK_LIGHT_BYTES; ++i) codes[i] = char('0' + lights[i]);
    codes[LINK_LIGHT_BYTES] = 0;
    screen[86] = 0;
    Log::PrintLine("state| %s  bpm %u  page %u  window %u  volume %u  lights %s", reinterpret_cast<const char*>(screen + 54),
                   unsigned(screen[10] | screen[11] << 8) / 10, unsigned(screen[40]), unsigned(screen[45]), session.volume(), codes);
    Log::PrintLine("pot| %d of 1000  volume %u.%02u", panel_pot, session.volume(), session.volume_part());
    Log::PrintLine("knobs| %d %d %d %d  %d %d %d %d  %d quarters  pushes %03X", int(knob_total[0]), int(knob_total[1]), int(knob_total[2]), int(knob_total[3]), int(knob_total[4]),
                   int(knob_total[5]), int(knob_total[6]), int(knob_total[7]), int(knob_total[8]), unsigned(pushes >> 45));
    seed.DelayMs(5);
    Log::PrintLine("pressed| %u %u %u %u  %u %u %u %u  %u times", push_total[0], push_total[1], push_total[2], push_total[3], push_total[4], push_total[5], push_total[6], push_total[7], push_total[8]);
    const auto& look = session.instrument().look();
    Log::PrintLine("track| %u %s  first track %s", unsigned(screen[2]), md::machine_names[look.tracks[std::clamp(int(screen[2]) - 1, 0, 15)].machine], md::machine_names[look.tracks[0].machine]);
    const auto& c = session.instrument().catalogue();
    Log::PrintLine("project| %d %s%s  free sectors %u", c.project + 1, c.projects[c.project].name, c.changed ? " (changed)" : "", session.instrument().store().free());
}

// For computers: scripts/crash-report.py reads these lines.
static void print_crash(const char* what, const guard::Record& r) {
    static const char* const kinds[] = {"none", "fault", "main loop stuck", "audio stuck", "watchdog", "panel chip restarted", "flash stopped answering", "restart without a crash (power or reset)"};
    char keys[sizeof r.keys * 2 + 1] = {};
    for(unsigned i = 0; i < sizeof r.keys; ++i) { keys[2 * i] = "0123456789ABCDEF"[r.keys[i] >> 4]; keys[2 * i + 1] = "0123456789ABCDEF"[r.keys[i] & 15]; }
    Log::PrintLine("crash| %s %u: %s  firmware %08X  after %u s", what, unsigned(r.number), kinds[r.kind < 8 ? r.kind : 0], unsigned(r.firmware), unsigned(r.up_ms / 1000));
    seed.DelayMs(5);
    Log::PrintLine("crash|  pc %08X lr %08X psr %08X sp %08X", unsigned(r.pc), unsigned(r.lr), unsigned(r.psr), unsigned(r.sp));
    seed.DelayMs(5);
    Log::PrintLine("crash|  cfsr %08X hfsr %08X mmfar %08X bfar %08X", unsigned(r.cfsr), unsigned(r.hfsr), unsigned(r.mmfar), unsigned(r.bfar));
    seed.DelayMs(5);
    Log::PrintLine("crash|  doing %u  page %u window %u  pattern %u playing %u  load %u%% left out %u", unsigned(r.doing), unsigned(r.screen & 255), unsigned(r.screen >> 8 & 255),
                   unsigned(r.pattern & 255), unsigned(r.pattern >> 8 & 1), unsigned(r.load & 65535), unsigned(r.load >> 16));
    seed.DelayMs(5);
    Log::PrintLine("crash|  reset %08X  lowest USB %u mV, 3V3 %u mV", unsigned(r.reset), unsigned(r.power & 65535), unsigned(r.power >> 16));
    seed.DelayMs(5);
    Log::PrintLine("crash|  keys %s", keys);
    seed.DelayMs(5);
}
static void print_crashes(unsigned took) {
    unsigned n = 0;
    for(; n < guard::log_size && guard::good(guard::logged(n)); ++n) print_crash("entry", guard::logged(n));
    Log::PrintLine("crash| end: %u kept, this firmware %08X, ready after %u ms", n, unsigned(guard::firmware), took);
}
// Only on command, to see that the guard works: "crash 1" a fault, "crash 2" the main loop stands still, "crash 3" the audio does.
static void crash_now(int kind) {
    Log::PrintLine("Stopping on purpose.");
    seed.DelayMs(50);
    if(kind == 1) __asm volatile("udf #0"); // no such instruction
    if(kind == 2) for(;;) __NOP();
    if(kind == 3) stop_audio = true;
}

int main() {
    seed.Init(true); // 480 MHz
    guard::start();
    before_dfu = [] { guard::live.expected = 1; };
    Log::StartLog(false); // first, so md-dfu works even if something below hangs
    { daisy::UsbHandle usb; usb.SetReceiveCallback(usb_receive, daisy::UsbHandle::FS_EXTERNAL); }
    copy_tables();
    seed.SetAudioSampleRate(daisy::SaiHandle::Config::SampleRate::SAI_48KHZ);
    seed.SetAudioBlockSize(block_size);
    panel.init();
    player = new(player_storage) InstrumentPlayer(slow_voices, fast_voices);
    player->init(delay_memory, reverb_memory);
    PanelSession& session = *new(session_storage) PanelSession(*new(pattern_storage) PanelInstrument::Memory, player->own, flash_writer);
    flash_writer.init();
    if(guard::last.kind) guard::keep(flash_writer, guard::last);
    session.init();
    flash_writer.beat = &guard::main_beat;
    IWDG1->KR = 0xAAAA;
    load.Init(seed.AudioSampleRate(), block_size);
    per_block = seed.AudioSampleRate() / (float(daisy::System::GetTickFreq()) * block_size);
    static daisy::GPIO headphones;
    seed.StartAudio(audio);
    flash_writer.sounding = true;
    guard::above_all();
    guard::sounding = true;
    seed.DelayMs(300);
    headphones.Init(daisy::seed::D7, daisy::GPIO::Mode::OUTPUT); // PAM8908 enable, after the codec runs
    headphones.Write(true);
    static std::uint8_t lights[LINK_LIGHT_BYTES] = {};
    std::uint8_t screen[LINK_SCREEN_BYTES] = {};
    std::uint32_t lights_at = 0, screen_at = 0, reported = daisy::System::GetNow(), longest = 0, last = daisy::System::GetUs(), tap_until = 0;
    flash_writer.between = [] { // a panel that hears nothing for 1.5 s says so
        while(!sender.idle()) sender.pump();
        sender.start(LINK_LIGHTS, lights, sizeof lights);
        while(!sender.idle()) sender.pump();
    };
    bool loading = false; // the panel chip waits in its ROM loader, which any other byte would confuse
    guard::excused = false;
    const std::uint32_t start_took = daisy::System::GetNow();
    for(;;) {
        guard::main_beat = guard::main_beat + 1;
        guard::live.doing = 1;
        relay();
        sender.pump();
        const std::uint32_t now_ms = daisy::System::GetNow(), us = daisy::System::GetUs();
        if(us - last > longest && us > last) longest = us - last; // the counter wraps every 21 s
        last = us;
        const double now = now_ms * .001;
        if(now_ms - heard_at > 1000) { panel_switches = pushes = 0; knobs_known = false; } // panel silent: let go of everything, keep playing
        if(tap_until && std::int32_t(now_ms - tap_until) >= 0) { tap_until = 0; computer_switches &= ~tapped; tapped = 0; }
        static std::uint64_t before = 0;
        const std::uint64_t switches = panel_switches | pushes | computer_switches;
        if(switches != before) { // for the crash report, before they do anything
            for(unsigned sw = 1; sw < 54; ++sw) if((switches ^ before) >> sw & 1) guard::key(sw | (switches >> sw & 1 ? 0 : 0x80));
            before = switches;
        }
        guard::live.doing = 2;
        session.held(switches, now);
        guard::live.doing = 3;
        for(int i = 0; i < 9; ++i) if(const int clicks = knob_turned[i] / quarters) {
            knob_turned[i] -= clicks * quarters;
            guard::key(0xC0u + unsigned(i));
            session.encoder(i, clicks, now);
        }
        guard::live.doing = 4;
        if(panel_look[0] >= 0) { session.panel_look(panel_look[0], panel_look[1], panel_look[2], panel_look[3], panel_look[4]); panel_look[0] = -1; }
        if(pot_works && panel_pot >= 0) session.pot(unsigned(panel_pot), now);
        session.tick(player->playhead(), now);
        session.relief(player->relief(), now);
        player->request({session.instrument().playing(), std::uint8_t(session.volume()),
                         std::uint16_t(session.instrument().look().tempo), std::uint8_t(session.volume_part())});
        seed.SetLed(session.instrument().playing() ? (player->steps_played() & 3u) == 0 : now_ms % 1000 < 100);
        const bool listening = heard_at && now_ms - heard_at < 2000 && !loading; // only an instrument panel reports
        static bool booted = false;
        if(listening && !booted) { booted = true; session.boot(now); if(guard::last.kind) session.restarted(now); }
        guard::live.doing = 5;
        if(sender.idle() && listening) { // lights first: they carry the rhythm
            std::uint8_t fresh[LINK_SCREEN_BYTES];
            session.lights(fresh, now);
            if(now_ms - lights_at >= 250 || std::memcmp(fresh, lights, sizeof lights)) {
                std::memcpy(lights, fresh, sizeof lights); lights_at = now_ms;
                sender.start(LINK_LIGHTS, lights, sizeof lights);
            } else if(now_ms - screen_at >= 30) {
                session.screen(fresh, now);
                guard::live.screen = fresh[40] | fresh[45] << 8;
                guard::live.pattern = session.instrument().current() | (session.instrument().playing() ? 256u : 0u);
                guard::live.load = unsigned(load.GetAvgCpuLoad() * 100) | player->relief() << 16;
                if(now_ms - screen_at >= 500 || std::memcmp(fresh, screen, sizeof screen)) {
                    std::memcpy(screen, fresh, sizeof screen); screen_at = now_ms;
                    sender.start(LINK_SCREEN, screen, sizeof screen);
                }
            }
        }
        if(now_ms - reported >= 10000) {
            reported = now_ms;
            say("audio| avg %d%% peak %d%% left out %u  hits %u  panel reports %u damaged %u  longest loop %u us", int(load.GetAvgCpuLoad() * 100),
                                     int(load.GetMaxCpuLoad() * 100), player->relief(), player->hits(), unsigned(reports), unsigned(damaged), unsigned(longest));
            load.Reset(); reports = damaged = longest = 0;
        }
        guard::live.up_ms = now_ms;
        static bool panel_expected = true; // its first start, and those from the loader
        if(loading) panel_expected = true;
        if(panel_started) {
            panel_started = false;
            const bool expected = panel_expected && !panel_pc;
            panel_expected = false;
            if(expected) continue;
            guard::Record r{}; r.magic = guard::magic; r.kind = guard::Panel; r.pc = panel_pc; r.lr = panel_why; r.power = guard::live.power; r.firmware = guard::firmware; r.up_ms = now_ms;
            guard::keep(flash_writer, r);
        }
        if(!line_ready) continue;
        guard::live.doing = 6; guard::excused = true; // the loader takes a minute, and USB can wait for the computer
        // tap <sw>, down <sw>, up <sw>: press the panel's switches from the computer
        const char* number = std::strchr(line, ' ');
        const int sw = number ? std::atoi(number) : 0;
        const char* second = number ? std::strchr(number + 1, ' ') : nullptr;
        if(!std::strncmp(line, "turn ", 5)) { if(sw >= 1 && sw <= 9 && second) knob_turned[sw - 1] += quarters * std::clamp(std::atoi(second), -99, 99); }
        else if(!std::strncmp(line, "crash ", 6)) { guard::excused = false; crash_now(sw); }
        else if(!std::strcmp(line, "crashes")) print_crashes(unsigned(start_took));
        else if(!std::strncmp(line, "set ", 4) || !std::strncmp(line, "store ", 6)) { guard::excused = line[1] == 't'; test_command(session, line); }
        else if(sw >= 1 && sw <= 53) {
            const std::uint64_t bit = std::uint64_t(1) << sw;
            if(line[0] == 't') { computer_switches |= bit; tapped |= bit; tap_until = now_ms + 60; }
            if(line[0] == 'd') computer_switches |= bit;
            if(line[0] == 'u') computer_switches &= ~bit;
        }
        else if(!std::strcmp(line, "load")) { // since the last one
            Log::PrintLine("load| avg %d%% peak %d%% left out %u  hits %u  changed %d", int(load.GetAvgCpuLoad() * 100), int(load.GetMaxCpuLoad() * 100), player->relief(), player->hits(),
                           int(session.instrument().catalogue().changed));
            load.Reset();
        }
        else if(!std::strcmp(line, "state")) show_state(session, now);
        else if(!std::strcmp(line, "boot") || !std::strcmp(line, "probe")) { while(!sender.idle()) sender.pump(); loading = true; loader_command(); }
        else if(!std::strcmp(line, "flash")) { loader_command(); loading = false; }
        else if(!loader_command()) Log::PrintLine("Commands: tap|down|up <1-53> turn <1-9> <clicks> set store load state crashes probe flash boot md-dfu");
        line_ready = false; guard::excused = false;
    }
}
