# Display

[Hardware overview](../../hardware.md)

**2.42-inch, 128×64 SSD1309 OLED module, four-pin I²C version.** The supplied listing describes white pixels and a 2.4–3.6 V supply; the original yellow preference is not yet reconciled with the actual module. Use **3.3 V power and 3.3 V I²C logic**. G0B1RCT6 owns display rendering at 3.3 V logic.

Represent the purchased module with a four-pin connector in EasyEDA, rather than placing the bare SSD1309 controller. Assign connector pin numbers to match the labels on the actual module; listings mentioning both seven-pin SPI and four-pin I²C variants do not establish the physical pin order.

| Module label | Custom PCB connection |
| --- | --- |
| VCC / VDD | 3V3_PANEL, never the 5 V LED rail |
| GND | Common ground |
| SDA | G0B1 PB7, I²C1 SDA |
| SCL / SCK | G0B1 PB6, I²C1 SCL |

Use a G0B1 hardware I²C bus; the removed matrix expander no longer occupies it. Power the module from switched 3V3_PANEL, not a GPIO, and include its measured current in the regulator budget. Reuse the shared C renderer with a 1,024-byte framebuffer. Schedule transfers asynchronously; at 400 kHz a full frame needs at least 23 ms, so bound refresh/dirty-page work independently of scanning.

Measure header pitch, PCB outline, mounting-hole positions, and screen height before assigning the final footprint or panel cutout. Use a matching connector footprint plus mechanical outlines/holes if the exact display module is absent from EasyEDA. Do not assume a generic OLED footprint shares its dimensions.

Provide footprints for SDA/SCL pull-ups to 3V3_PANEL (2.2 kΩ starting values for 400 kHz; check combined onboard pull-ups), fitting them only if needed after checking the module's onboard pull-ups and bus loading. Determine the I²C address with a scanner during bring-up. No external reset signal is exposed on the four-pin module.

The supplied seller description recommends [Adafruit_SSD1305](https://github.com/adafruit/Adafruit_SSD1305). Adafruit documents that library for SSD1305 hardware; compatibility with this SSD1309 module must be tested, including initialization and column offsets. Check a full-screen border and text on the actual module before settling the display library.
