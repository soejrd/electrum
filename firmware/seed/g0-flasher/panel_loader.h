#pragma once
// Panel UART, computer commands and the STM32 loader, shared by the Seed programs.
#include "daisy_seed.h"
#include "stm32_rom.h"
#include "g0_image.h"
#include <cstring>

static daisy::DaisySeed seed;
using Log = daisy::Logger<daisy::LOGGER_EXTERNAL>; // USB_HS header pins, routed to J1
#include <cstdarg>
#include <cstdio>
// A line to the computer that never waits: dropped when USB is still busy or nobody
// reads. Log::PrintLine spins until the host takes the data, which stalled the main
// loop (and the panel link) for seconds when no terminal was reading.
static void say(const char* format, ...) {
    static char lines[4][256];
    static unsigned next = 0;
    char* line = lines[next];
    va_list va; va_start(va, format);
    int n = std::vsnprintf(line, sizeof lines[0] - 2, format, va);
    va_end(va);
    if(n < 0) return;
    if(n > int(sizeof lines[0]) - 3) n = sizeof lines[0] - 3;
    line[n++] = '\r'; line[n++] = '\n';
    static daisy::UsbHandle usb; // the logger's port; sending needs no Init of its own
    if(usb.TransmitExternal(reinterpret_cast<std::uint8_t*>(line), std::size_t(n)) == daisy::UsbHandle::Result::OK) next = (next + 1) & 3u;
}

static void (*before_dfu)() = nullptr; // told before a restart that was asked for
static void to_bootloader() {
    if(before_dfu) before_dfu();
    daisy::System::ResetToBootloader(daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
}
static char line[48];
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
                to_bootloader();
            n = 0; overflow = false;
        } else if(n < sizeof text - 1) text[n++] = c;
        else overflow = true;
    }
}

struct PanelUart {
    daisy::UartHandler uart;
    void init() {
        daisy::UartHandler::Config c;
        c.periph = daisy::UartHandler::Config::Peripheral::USART_1;
        c.mode = daisy::UartHandler::Config::Mode::TX_RX;
        c.pin_config.tx = daisy::seed::D13;
        c.pin_config.rx = daisy::seed::D14;
        c.baudrate = 115200;
        uart.Init(c);
        parity(false);
    }
    // 8E1 for the ROM loader, 8N1 for panel firmware. Polled, with the FIFO on.
    void parity(bool on) {
        USART1->CR1 &= ~USART_CR1_UE;
        std::uint32_t v = USART1->CR1 & ~(USART_CR1_M | USART_CR1_PCE | USART_CR1_PS | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_IDLEIE | USART_CR1_PEIE);
        if(on) v |= USART_CR1_M0 | USART_CR1_PCE;
        USART1->CR1 = v | USART_CR1_FIFOEN | USART_CR1_TE | USART_CR1_RE;
        USART1->CR1 |= USART_CR1_UE;
        drain();
    }
    void send(std::uint8_t b) { while(!(USART1->ISR & USART_ISR_TXE_TXFNF)) {} USART1->TDR = b; }
    bool receive(std::uint8_t& b, unsigned ms) {
        const std::uint32_t start = daisy::System::GetNow();
        do {
            if(USART1->ISR & USART_ISR_RXNE_RXFNE) { b = std::uint8_t(USART1->RDR); return true; }
        } while(daisy::System::GetNow() - start <= ms);
        return false;
    }
    void drain() {
        while(USART1->ISR & USART_ISR_RXNE_RXFNE) (void)USART1->RDR;
        USART1->ICR = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_ORECF;
    }
};
static PanelUart panel;
static Stm32Rom<PanelUart> rom(panel);

static bool probe() {
    panel.parity(true);
    std::uint8_t version, word[4];
    std::uint16_t id;
    if(!rom.sync()) {
        Log::PrintLine("Panel chip: no ROM bootloader answer. Replug USB-C and try again; if test firmware runs, use boot.");
        return false;
    }
    if(!rom.version(version) || !rom.id(id)) { Log::PrintLine("ROM bootloader answered, then failed: %s", rom.error); return false; }
    Log::PrintLine("ROM bootloader protocol %u.%u, chip ID 0x%03X", version >> 4, version & 15, id);
    if(id != 0x467) { Log::PrintLine("Not an STM32G0B1 (0x467). Stopping."); return false; }
    if(!rom.read(rom.flash_base, word, 4)) { Log::PrintLine("Flash read failed: %s", rom.error); return false; }
    Log::PrintLine("STM32G0B1 found. First flash word %02X%02X%02X%02X (%s)", word[3], word[2], word[1], word[0],
                   (word[0] & word[1] & word[2] & word[3]) == 0xFF ? "blank" : "programmed");
    return true;
}
static void flash() {
    if(!probe()) return;
    Log::PrintLine("Writing %u bytes. Keep USB-C connected.", unsigned(sizeof g0_image));
    if(!rom.program(g0_image, sizeof g0_image, [](const char* s) { Log::PrintLine("%s", s); })) {
        Log::PrintLine("FAILED: %s. Replug USB-C, then flash again.", rom.error);
        return;
    }
    Log::PrintLine("Verified. Starting it.");
    if(!rom.go(rom.flash_base)) Log::PrintLine("Start not confirmed; replug USB-C to start it.");
    seed.DelayMs(1); // let the last byte out before changing the format
    panel.parity(false);
}
static void boot() {
    panel.parity(false);
    for(const char* s = "md-boot"; *s; ++s) panel.send(std::uint8_t(*s));
    Log::PrintLine("Asked the panel firmware to enter the ROM bootloader.");
    seed.DelayMs(1500);
    probe();
}
static bool panel_line(const char* text); // supplied by the program: true = handled, do not print
static void relay() { // panel firmware text, a line at a time
    static char text[200];
    static unsigned n = 0;
    std::uint8_t b;
    while(panel.receive(b, 0)) {
        if(b == '\n' || n == sizeof text - 1) { text[n] = 0; if(n && !panel_line(text)) say("panel| %s", text); n = 0; }
        else if(b >= 32 && b < 127) text[n++] = char(b);
    }
    if(USART1->ISR & USART_ISR_ORE) USART1->ICR = USART_ICR_ORECF;
}
// Runs one command from the computer. False when it is not a loader command.
static bool loader_command() {
    if(!std::strcmp(line, "probe")) probe();
    else if(!std::strcmp(line, "flash")) flash();
    else if(!std::strcmp(line, "boot")) boot();
    else if(!std::strcmp(line, "+") || !std::strcmp(line, "_") || !std::strcmp(line, "0")) panel.send(std::uint8_t(line[0]));
    else if(!std::strcmp(line, "md-dfu")) to_bootloader();
    else return false;
    return true;
}
