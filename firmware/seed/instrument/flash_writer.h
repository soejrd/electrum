#pragma once
// Writes the Seed's flash while the program itself runs from that same chip. Include once, from main.cpp.
//
// The chip cannot be read while it erases or programs, so nothing in it may run then: flash_operation() sits in
// ITCM, calls nothing and keeps interrupts off. The audio DMA goes round with whatever is in its buffer, so the
// sound is faded out first (Hush). libDaisy's own QSPI driver refuses to work in this situation.
#include "store.h"
#include "stm32h7xx_hal.h"
#include <atomic>

// Space for projects: the last 3 MB of the 8 MB. The linker keeps the program below it (Makefile).
constexpr std::uint32_t storage_base = 0x500000, storage_bytes = ProjectStore::sectors * ProjectStore::sector_bytes;
static_assert(storage_base + storage_bytes == 0x800000);
constexpr std::uint32_t crash_log = storage_base - ProjectStore::sector_bytes; // one sector for crash_guard.h, also outside the program

constexpr std::uint32_t flash_gone = 0x38800404; // where flash_operation says that it had to restart the board (crash_guard.h)

#define FLASH_INLINE static inline __attribute__((always_inline))
FLASH_INLINE bool flash_wait(std::uint32_t flag, std::uint32_t value) { // false after a second
    const std::uint32_t start = DWT->CYCCNT;
    while((QUADSPI->SR & flag) != value) if(DWT->CYCCNT - start > 480000000u) return false;
    return true;
}
FLASH_INLINE bool flash_done() { const bool ok = flash_wait(QUADSPI_SR_TCF, QUADSPI_SR_TCF); QUADSPI->FCR = QUADSPI_FCR_CTCF; return ok && flash_wait(QUADSPI_SR_BUSY, 0); }
FLASH_INLINE std::uint32_t flash_byte(bool& ok) { // the one byte a read was started for; BUSY only ends once it is taken
    ok = flash_wait(QUADSPI_SR_TCF, QUADSPI_SR_TCF) && ok;
    const std::uint32_t v = *reinterpret_cast<volatile std::uint8_t*>(&QUADSPI->DR);
    ok = flash_done() && ok;
    return v;
}
FLASH_INLINE std::uint32_t flash_status(bool& ok) {
    QUADSPI->DLR = 0;
    QUADSPI->CCR = 1u << QUADSPI_CCR_FMODE_Pos | 1u << QUADSPI_CCR_DMODE_Pos | 1u << QUADSPI_CCR_IMODE_Pos | 0x05u;
    return flash_byte(ok);
}
FLASH_INLINE bool flash_abort() { // only while busy, as ST's driver does
    bool ok = true;
    if(QUADSPI->SR & QUADSPI_SR_BUSY) { QUADSPI->CR |= QUADSPI_CR_ABORT; ok = flash_done(); }
    QUADSPI->FCR = QUADSPI_FCR_CTCF | QUADSPI_FCR_CTEF | QUADSPI_FCR_CSMF | QUADSPI_FCR_CTOF;
    return ok;
}

// Programs up to 256 bytes within one page, or erases the 4 KB sector when data is null.
__attribute__((section(".text.flash_operation"), noinline, long_call, optimize("no-tree-loop-distribute-patterns", "no-jump-tables", "no-stack-protector")))
static bool flash_operation(std::uint32_t address, const std::uint8_t* data, std::uint32_t size) {
    if(address < crash_log || address >= storage_base + storage_bytes) return false; // never the program
    const std::uint32_t masked = __get_PRIMASK();
    __disable_irq();
    __DSB(); __ISB();
    // The processor also reads ahead by itself, and a read of this chip while it is busy can stop everything: no access until the end.
    const std::uint32_t region = MPU->RNR;
    MPU->RNR = 7; MPU->RBAR = 0x90000000; MPU->RASR = MPU_RASR_XN_Msk | 27u << MPU_RASR_SIZE_Pos | MPU_RASR_ENABLE_Msk; // 256 MB, strongly ordered
    __DSB(); __ISB();
    const std::uint32_t mapped = QUADSPI->CCR, alternate = QUADSPI->ABR;
    bool ok = flash_abort(); // leave memory-mapped reading
    if(mapped & QUADSPI_CCR_SIOO) {
        // The chip expects addresses without a command (mode bits A0). One read with other mode bits ends that.
        QUADSPI->DLR = 0; QUADSPI->ABR = 0;
        QUADSPI->CCR = (mapped & ~(QUADSPI_CCR_FMODE | QUADSPI_CCR_IMODE | QUADSPI_CCR_SIOO)) | 1u << QUADSPI_CCR_FMODE_Pos;
        QUADSPI->AR = 0;
        flash_byte(ok);
    }
    if(ok) {
        QUADSPI->CCR = 1u << QUADSPI_CCR_IMODE_Pos | 0x06u; // write enable
        ok = flash_done();
        const std::uint32_t status = flash_status(ok);
        ok = ok && (status & 2u);
    }
    if(ok) {
        if(data) {
            QUADSPI->DLR = size - 1;
            QUADSPI->CCR = 1u << QUADSPI_CCR_DMODE_Pos | 2u << QUADSPI_CCR_ADSIZE_Pos | 1u << QUADSPI_CCR_ADMODE_Pos | 1u << QUADSPI_CCR_IMODE_Pos | 0x02u;
            QUADSPI->AR = address;
            for(std::uint32_t i = 0; ok && i < size; ++i) {
                ok = flash_wait(QUADSPI_SR_FTF, QUADSPI_SR_FTF);
                *reinterpret_cast<volatile std::uint8_t*>(&QUADSPI->DR) = data[i];
            }
        } else {
            QUADSPI->CCR = 2u << QUADSPI_CCR_ADSIZE_Pos | 1u << QUADSPI_CCR_ADMODE_Pos | 1u << QUADSPI_CCR_IMODE_Pos | 0xD7u;
            QUADSPI->AR = address;
        }
        ok = flash_done() && ok;
        // Also after a failure: the program can only go on once the chip answers again.
        const std::uint32_t start = DWT->CYCCNT;
        bool heard = true;
        while(flash_status(heard) & 1u) if(DWT->CYCCNT - start > 960000000u) { heard = false; break; }
        if(!heard) { // there is no program to return to: start again
            *reinterpret_cast<volatile std::uint32_t*>(flash_gone) = 1;
            __DSB();
            SCB->AIRCR = 0x5FAu << SCB_AIRCR_VECTKEY_Pos | (SCB->AIRCR & SCB_AIRCR_PRIGROUP_Msk) | SCB_AIRCR_SYSRESETREQ_Msk;
            for(;;) {}
        }
    }
    flash_abort();
    QUADSPI->ABR = alternate;
    QUADSPI->CCR = mapped;
    __DSB();
    MPU->RNR = 7; MPU->RASR = 0; MPU->RNR = region;
    __DSB(); __ISB();
    __set_PRIMASK(masked);
    return ok;
}

// Fades the sound out and in around a save. The player stands still meanwhile and goes on where it was.
struct Hush {
    std::atomic<bool> wanted{false};
    std::atomic<std::uint32_t> silent{0}; // whole blocks of silence sent
    float gain = 1;                       // audio callback only
};

struct FlashWriter final : FlashPort {
    Hush& hush;
    bool sounding = false;                // the audio callback runs
    void (*between)() = nullptr;          // called now and then during a long save
    unsigned count = 0;
    volatile std::uint32_t* beat = nullptr; // counts on while a long save goes well
    explicit FlashWriter(Hush& h) : hush(h) {}
    void init() { CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; DWT->LAR = 0xC5ACCE55; DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk; }
    static std::uint32_t address(std::uint32_t offset) { return 0x90000000u + storage_base + offset; }
    const std::uint8_t* at(std::uint32_t offset) override { return reinterpret_cast<const std::uint8_t*>(address(offset)); }
    static void forget(std::uint32_t offset, std::uint32_t size) { // what the cache still holds of it
        const std::uint32_t from = address(offset) & ~31u;
        SCB_InvalidateDCache_by_Addr(reinterpret_cast<std::uint32_t*>(from), std::int32_t(address(offset) + size - from));
    }
    void begin() override {
        if(!sounding) return;
        hush.wanted.store(true);
        const std::uint32_t before = hush.silent.load(), start = daisy::System::GetNow();
        while(hush.silent.load() - before < 3 && daisy::System::GetNow() - start < 100) {} // the DMA buffer holds two blocks
    }
    void end() override { hush.wanted.store(false); }
    bool erase(std::uint32_t offset) override {
        if(between && (++count & 3u) == 0) between();
        if(beat) ++*beat;
        const bool ok = flash_operation(storage_base + offset, nullptr, 0);
        forget(offset, ProjectStore::sector_bytes);
        return ok;
    }
    bool program(std::uint32_t offset, const std::uint8_t* data, std::uint32_t size) override {
        bool ok = true;
        if(beat) ++*beat;
        for(std::uint32_t done = 0; ok && done < size;) {
            const std::uint32_t at = offset + done, n = std::min<std::uint32_t>(256 - (at & 255u), size - done);
            ok = flash_operation(storage_base + at, data + done, n);
            done += n;
        }
        forget(offset, size);
        return ok;
    }
    // One record or, without data, the whole sector, by its place in the chip: for the crash log.
    bool raw(std::uint32_t at, const std::uint8_t* data, std::uint32_t size) {
        const bool ok = flash_operation(at, data, size);
        const std::uint32_t from = (0x90000000u + at) & ~31u;
        SCB_InvalidateDCache_by_Addr(reinterpret_cast<std::uint32_t*>(from), std::int32_t(data ? size : ProjectStore::sector_bytes));
        return ok;
    }
};
