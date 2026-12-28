#pragma once
// Notices a program that stopped, remembers where, and starts the board again. Include once, from main.cpp, after flash_writer.h.
//
// - A fault (a wild address and the like) is caught at once.
// - Ten times a second a timer looks whether the main loop and the audio callback still come round. It interrupts both, so it also
//   sees a callback that never ends or that leaves the main loop no time.
// - The hardware watchdog restarts the board when even that timer stops (8 s).
// What is known goes to the backup memory, which a restart leaves alone, and at the next start to one sector of the flash below the
// projects, where it survives unplugging. `crashes` on USB prints it; scripts/crash-report.py names the lines of code.
#include "flash_writer.h"
#include "stm32h7xx_hal.h"
#include <cstddef>
#include <cstring>

namespace guard {
enum Kind : std::uint32_t { None, Fault, MainStuck, AudioStuck, Watchdog, Panel, FlashGone, Restart };
// Panel: the panel chip started again while this one ran on; pc is where it stopped, lr why it started (its RCC_CSR). FlashGone: the flash
// stopped answering during a save. Restart: nothing stopped, so the power dipped or the reset pin was pulled; `reset` and `power` may tell.
struct Record {                      // 32 words; every place where one is kept has the same layout
    std::uint32_t magic, kind, pc, lr, psr, sp, cfsr, hfsr, mmfar, bfar, firmware, up_ms, doing, screen, load, pattern;
    std::uint32_t reset, power;      // RCC_RSR; the lowest USB voltage and, above that, 3.3 V supply that the panel measured in the last second, in mV
    std::uint8_t keys[48];           // the last presses, oldest first: switch number, 0x80 = let go; 0xC0 + knob = turned
    std::uint32_t number, check;
};
static_assert(sizeof(Record) == 128);
constexpr std::uint32_t magic = 0xC4A5406D, page = 0x5E551011;
// Kept up to date while the program runs. The first bytes of this memory belong to the bootloader.
struct Live {
    std::uint32_t valid, flash_gone, expected, up_ms, power; // expected: this restart was asked for
    std::uint32_t quick;             // quick: restarts within ten seconds of a start, one after the other
    std::uint32_t doing, screen, load, pattern, at;
    std::uint8_t keys[sizeof Record::keys];
    Record record;
};
static_assert(0x38800400 + offsetof(Live, flash_gone) == flash_gone);
static volatile Live& live = *reinterpret_cast<volatile Live*>(0x38800400);
static std::uint32_t firmware = 0;               // tells builds apart: a sum over the first 512 KB, which holds all the code
static volatile std::uint32_t main_beat = 0, audio_beat = 0;
static volatile bool excused = true;             // the main loop is busy on purpose
static volatile bool sounding = false;
static Record last{};                            // of the crash before this start

inline std::uint32_t check_of(const Record& r) { // all but the check itself
    std::uint32_t h = 2166136261u, w[sizeof r / 4];
    std::memcpy(w, &r, sizeof r);
    for(unsigned i = 0; i + 1 < sizeof r / 4; ++i) h = (h ^ w[i]) * 16777619u;
    return h;
}
inline bool good(const Record& r) { return r.magic == magic && r.check == check_of(r); }
inline void key(unsigned code) { const std::uint32_t n = live.at; live.keys[n % sizeof live.keys] = std::uint8_t(code); live.at = n + 1; }

// In RAM, because the flash may not answer. Does not return.
__attribute__((section(".axi_code.guard"), noinline, used, optimize("no-tree-loop-distribute-patterns")))
static void save(std::uint32_t kind, const std::uint32_t* frame, std::uint32_t sp) {
    __disable_irq();
    volatile Record& r = live.record;
    r.kind = kind; r.sp = sp;
    const bool readable = (sp >= 0x20000000 && sp <= 0x20020000 - 32) && !(sp & 3);
    r.lr = readable ? frame[5] : 0; r.pc = readable ? frame[6] : 0; r.psr = readable ? frame[7] : 0;
    r.cfsr = SCB->CFSR; r.hfsr = SCB->HFSR; r.mmfar = SCB->MMFAR; r.bfar = SCB->BFAR;
    r.firmware = firmware; r.up_ms = uwTick; r.power = live.power; r.reset = 0;
    r.doing = live.doing; r.screen = live.screen; r.load = live.load; r.pattern = live.pattern;
    for(unsigned i = 0; i < sizeof r.keys; ++i) r.keys[i] = live.keys[(live.at + i) % sizeof r.keys];
    r.number = 0; r.check = 0;
    r.magic = magic;                 // last: half a record is none
    __DSB();
    // In a fault the MPU is off (HFNMIENA is 0), so this memory counts as cached there: write it out, or the restart loses it.
    for(std::uint32_t a = std::uint32_t(&r) & ~31u; a < std::uint32_t(&r) + sizeof r; a += 32) SCB->DCCMVAC = a;
    __DSB();
    SCB->AIRCR = 0x5FAu << SCB_AIRCR_VECTKEY_Pos | (SCB->AIRCR & SCB_AIRCR_PRIGROUP_Msk) | SCB_AIRCR_SYSRESETREQ_Msk;
    for(;;) {}
}
// The stack may be used up: go on at its top. Nothing returns from here.
__attribute__((section(".axi_code.guard"), naked, used)) static void on_fault() {
    __asm volatile("mrs r1, msp\n mrs r2, msp\n ldr r0, =_estack\n msr msp, r0\n movs r0, #1\n b %0" :: "i"(save));
}
__attribute__((noinline, used)) static void look(const std::uint32_t* frame) {
    static std::uint32_t main_seen = 0, audio_seen = 0, main_for = 0, audio_for = 0;
    TIM7->SR = 0;
    IWDG1->KR = 0xAAAA;
    const std::uint32_t m = main_beat, a = audio_beat;
    main_for = excused || m != main_seen ? 0 : main_for + 1; main_seen = m;
    audio_for = !sounding || a != audio_seen ? 0 : audio_for + 1; audio_seen = a;
    if(audio_for >= 10) save(AudioStuck, frame, std::uint32_t(frame));
    if(main_for >= 40) save(MainStuck, frame, std::uint32_t(frame));
}
__attribute__((naked, used)) static void on_timer() { __asm volatile("mrs r0, msp\n b %0" :: "i"(look)); }

// Right after seed.Init(). The vectors move to RAM, so that a fault is caught while the flash is being written.
static void start() {
    PWR->CR1 |= PWR_CR1_DBP; while(!(PWR->CR1 & PWR_CR1_DBP)) {}
    __HAL_RCC_BKPRAM_CLK_ENABLE();
    firmware = 2166136261u;
    for(const std::uint32_t* p = reinterpret_cast<const std::uint32_t*>(0x90040000); p < reinterpret_cast<const std::uint32_t*>(0x900C0000); ++p) firmware = (firmware ^ *p) * 16777619u;
    if(live.valid != page) { std::memset(const_cast<Live*>(&live), 0, sizeof(Live)); live.valid = page; }
    std::memcpy(&last, const_cast<Record*>(&live.record), sizeof last);
    live.record.magic = 0;           // told once, also when telling it goes wrong
    const std::uint32_t reset = RCC->RSR;
    if(last.magic == magic && last.kind) { last.reset = reset; last.check = check_of(last); }
    else if(live.up_ms && !live.expected) { // it ran, and this memory kept its power
        last = {}; last.magic = magic; last.kind = live.flash_gone ? FlashGone : reset & RCC_RSR_IWDG1RSTF ? Watchdog : Restart;
        last.firmware = firmware; last.reset = reset; last.power = live.power; last.up_ms = live.up_ms;
        last.doing = live.doing; last.screen = live.screen; last.load = live.load; last.pattern = live.pattern;
        for(unsigned i = 0; i < sizeof last.keys; ++i) last.keys[i] = live.keys[(live.at + i) % sizeof last.keys];
        last.check = check_of(last);
    } else last = {};
    RCC->RSR |= RCC_RSR_RMVF;
    live.quick = last.kind && last.up_ms < 10000 ? live.quick + 1 : 0;
    live.up_ms = live.flash_gone = live.expected = live.power = 0;
    live.at = 0; for(auto& k : live.keys) k = 0;
    if(live.quick >= 3) {            // it cannot start: wait for another program over USB instead of trying for ever
        live.quick = 0; live.expected = 1;
        daisy::System::ResetToBootloader(daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
    }
    alignas(1024) static std::uint32_t DTCM_MEM_SECTION vectors[256];
    std::memcpy(vectors, reinterpret_cast<const void*>(SCB->VTOR), 4 * (16 + 150));
    for(int n : {2, 3, 4, 5, 6}) vectors[n] = std::uint32_t(on_fault);
    vectors[16 + TIM7_IRQn] = std::uint32_t(on_timer);
    __DSB(); SCB->VTOR = std::uint32_t(vectors); __DSB(); __ISB();
    RCC->APB1LENR |= RCC_APB1LENR_TIM7EN; (void)RCC->APB1LENR;
    TIM7->PSC = 23999; TIM7->ARR = 999; TIM7->EGR = 1; TIM7->SR = 0; TIM7->DIER = 1; TIM7->CR1 = 1;   // 240 MHz: ten times a second
    IWDG1->KR = 0xCCCC; IWDG1->KR = 0x5555; IWDG1->PR = 6; IWDG1->RLR = 1000; IWDG1->KR = 0xAAAA;     // 32 kHz / 256: 8 s
}
// Once every other interrupt is on: they all go one step down, so that the timer can interrupt the audio callback.
static void above_all() {
    for(int n = 0; n < 150; ++n) if(NVIC_GetEnableIRQ(IRQn_Type(n)) && NVIC_GetPriority(IRQn_Type(n)) == 0) NVIC_SetPriority(IRQn_Type(n), 1);
    NVIC_SetPriority(TIM7_IRQn, 0);
    NVIC_EnableIRQ(TIM7_IRQn);
}

constexpr unsigned log_size = ProjectStore::sector_bytes / sizeof(Record);
static const Record& logged(unsigned i) { return reinterpret_cast<const Record*>(0x90000000u + crash_log)[i]; }
// Adds to the sector in the flash; a full one starts again with the last eight.
static void keep(FlashWriter& flash, Record r) {
    unsigned n = 0; std::uint32_t number = 0;
    for(; n < log_size && good(logged(n)); ++n) number = logged(n).number;
    bool blank = n < log_size;
    for(unsigned i = 0; blank && i < sizeof r; ++i) blank = reinterpret_cast<const std::uint8_t*>(&logged(n))[i] == 0xFF;
    static Record kept[8]; unsigned old = 0;
    flash.begin();
    if(!blank) {
        for(unsigned i = n > 8 ? n - 8 : 0; i < n; ++i) kept[old++] = logged(i);
        flash.raw(crash_log, nullptr, 0);
        for(unsigned i = 0; i < old; ++i) flash.raw(crash_log + i * sizeof r, reinterpret_cast<const std::uint8_t*>(&kept[i]), sizeof r);
        n = old;
    }
    r.number = number + 1; r.check = check_of(r);
    flash.raw(crash_log + n * sizeof r, reinterpret_cast<const std::uint8_t*>(&r), sizeof r);
    flash.end();
}
}
