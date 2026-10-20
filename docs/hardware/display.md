# Display

[Hardware overview](../../hardware.md)

**2.42-inch, 128×64 SSD1309 OLED module, four-pin I²C version.** The supplied listing describes white pixels and a 2.4–3.6 V supply; the original yellow preference is not yet reconciled with the actual module. Use **3.3 V power and 3.3 V I²C logic**. No level converter is required with the selected Pico 2. MCU owns display rendering.

Represent the purchased module with a four-pin connector in EasyEDA, rather than placing the bare SSD1309 controller. Assign connector pin numbers to match the labels on the actual module; listings mentioning both seven-pin SPI and four-pin I²C variants do not establish the physical pin order.

| Module label | Custom PCB connection |
| --- | --- |
| VCC / VDD | 3.3 V rail, never the 5 V LED rail |
| GND | Common ground |
| SDA | Pico display-bus SDA; proposed GP4 (physical pin 6) |
| SCL / SCK | Pico display-bus SCL; proposed GP5 (physical pin 7) |

GP4/GP5 use I²C0. Share this bus with the matrix expander to accommodate TRS MIDI; see the [current GPIO allocation](controller.md#gpio-allocation). Power the module from the 3.3 V supply rail, not a GPIO output. Check its actual maximum current against the selected regulator's remaining capacity.

Measure header pitch, PCB outline, mounting-hole positions, and screen height before assigning the final footprint or panel cutout. Use a matching connector footprint plus mechanical outlines/holes if the exact display module is absent from EasyEDA. Do not assume a generic OLED footprint shares its dimensions.

Provide footprints for SDA/SCL pull-ups to 3.3 V (4.7 kΩ starting values), fitting them only if needed after checking the module's onboard pull-ups and bus loading. Determine the I²C address with a scanner during bring-up. No external reset signal is exposed on the four-pin module.

The supplied seller description recommends [Adafruit_SSD1305](https://github.com/adafruit/Adafruit_SSD1305). Adafruit documents that library for SSD1305 hardware; compatibility with this SSD1309 module must be tested, including initialization and column offsets. Check a full-screen border and text on the actual module before settling the display library.
