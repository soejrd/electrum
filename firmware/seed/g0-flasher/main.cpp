// Loads firmware into the panel STM32G0B1 through the carrier's USB-C port:
// Mac -> USB serial -> Seed -> panel UART (D13/D14) -> STM32 ROM bootloader.
// Does nothing to the panel chip until a command arrives. Commands, one per line:
//   probe   find the ROM bootloader and identify the chip (reads only)
//   flash   erase, write, verify and start the embedded image
//   boot    ask running panel firmware to return to the ROM bootloader
//   + _ 0   test firmware brightness up, down, off
//   md-dfu  restart the Seed into its own bootloader
#include "panel_loader.h"

static bool panel_line(const char*) { return false; }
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
        if(!loader_command()) Log::PrintLine("Commands: probe flash boot + _ 0 md-dfu");
        line_ready = false;
    }
}
