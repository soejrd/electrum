# External memory

[Hardware overview](../../hardware.md) · Selected 26 October 2026.

| Function | Selected part | Assembly part | Package |
| --- | --- | --- | --- |
| DSP/sample working RAM | **Winbond W9825G6KH-6I**, 256 Mbit / 32 MiB, x16 SDRAM | **C97572** | TSOP-II-54 |
| Persistent assets and saves | **Macronix MX25L25645GMI-08G**, 256 Mbit / 32 MiB, Quad SPI NOR | **C526821** | SOP-16, 300 mil |

Both run from the main 3.3 V rail. These are the production-design choices; no additional memory regulator or BGA package is needed. Keep both beside H743 on the main/control PCB. The parallel SDRAM bus must not cross an inter-board connector.

## Integration

Use H743 FMC with a **16-bit SDRAM bus**, four banks, 13 row bits and nine column bits. Bring up at a conservative clock, with **100 MHz as the initial design target**, below the memory's 166 MHz speed grade. Calculate FMC timings, CAS latency and refresh from the actual clock and temperature range. Verify the entire address range and sustained audio/USB traffic; do not copy Daisy register values without checking them.

Use H743 QUADSPI for NOR. The device needs a deliberate quad-enable and **four-byte addressing** setup to access all 32 MiB. Preserve protection bits when configuring status registers; prefer supported dedicated four-byte commands over reliance on a retained global address mode. Test reads, writes and erases across the 16 MiB boundary and after reset/power loss. A Winbond driver is not automatically a Macronix driver.

Executable firmware stays in H743's internal flash initially. SDRAM holds large effects/streaming buffers; internal SRAM placement and DMA/cache policy remain explicit. NOR holds samples/assets and versioned saves. Schedule erase/program outside audio callbacks and make saves power-loss safe. microSD is outside the baseline; revisit only when actual library capacity requires it.

## Lifecycle and sourcing

Winbond's 2026 selection guide lists the SDRAM grade in mass production; Macronix lists the NOR family for production/new designs. The older ISSI/Winbond candidates used in preliminary budgeting are superseded by these exact order codes.

Live JLCPCB checks on 26 October 2026: SDRAM **1,469 stock / 1,270 available order quantity**; NOR **519 / 509**. Both list SMT assembly for Economic and Standard service. Inventory is a snapshot, not reserved supply; recheck exact manufacturer/package before BOM release.

Sources: [Winbond datasheet](https://www.winbond.com.tw/resource-files/w9825g6kh_a04.pdf), [Winbond 2026 selection guide](https://www.winbond.com.tw/export/sites/winbond/product-selection-guide/file/2026-Winbond-Customized-Memory-Solution.pdf?__locale=en#page=41), [Macronix product selector](https://www.macronix.com/en-us/products/NOR-Flash/Serial-NOR-Flash), [Macronix migration/command guidance](https://www.macronix.com/Lists/ApplicationNote/Attachments/2058/AN0541V3_MGRT_MX25L25635F%20to%20MX25L25645G_25673G.pdf), [JLC SDRAM](https://jlcpcb.com/partdetail/WinbondElec-W9825G6KH6I/C97572), [JLC NOR](https://jlcpcb.com/partdetail/MXIC_Macronix-MX25L25645GMI08G/C526821).
