// Loads firmware into the panel STM32G0B1 through the carrier's USB-C port:
// Mac -> USB serial -> Seed -> panel UART (D13/D14) -> STM32 ROM bootloader.
// Does nothing to the panel chip until a command arrives. Commands, one per line:
//   probe   find the ROM bootloader and identify the chip (reads only)
//   flash   erase, write, verify and start the embedded image
//   boot    ask running panel firmware to return to the ROM bootloader
//   + _ 0   test firmware brightness up, down, off
//   md-dfu  restart the Seed into its own bootloader
#include "daisy_seed.h"
#include "stm32_rom.h"
#include "g0_image.h"
#include <cstring>

static daisy::DaisySeed seed;
using Log = daisy::Logger<daisy::LOGGER_EXTERNAL>; // USB_HS header pins, routed to J1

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
static void relay() { // panel firmware text, a line at a time
    static char text[200];
    static unsigned n = 0;
    std::uint8_t b;
    while(panel.receive(b, 0)) {
        if(b == '\n' || n == sizeof text - 1) { text[n] = 0; if(n) Log::PrintLine("panel| %s", text); n = 0; }
        else if(b >= 32 && b < 127) text[n++] = char(b);
    }
    if(USART1->ISR & USART_ISR_ORE) USART1->ICR = USART_ICR_ORECF;
}
int main() {
    seed.Init();
    panel.init();
    Log::StartLog(false);
    { daisy::UsbHandle usb; usb.SetReceiveCallback(usb_receive, daisy::UsbHandle::FS_EXTERNAL); }
    for(;;) {
        seed.SetLed(daisy::System::GetNow() % 1000 < 100); // short flash each second: waiting for commands
        relay();
        if(!line_ready) continue;
        seed.SetLed(true);
        if(!std::strcmp(line, "probe")) probe();
        else if(!std::strcmp(line, "flash")) flash();
        else if(!std::strcmp(line, "boot")) boot();
        else if(!std::strcmp(line, "+") || !std::strcmp(line, "_") || !std::strcmp(line, "0")) panel.send(std::uint8_t(line[0]));
        else if(!std::strcmp(line, "md-dfu")) daisy::System::ResetToBootloader(daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
        else Log::PrintLine("Commands: probe flash boot + _ 0 md-dfu");
        line_ready = false;
    }
}
