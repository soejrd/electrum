# External memory

> **Superseded architecture — 30 October 2026.** Use Seed onboard nominal **64 MiB SDRAM + 8 MiB QSPI**, with H750 **128 KiB specified internal flash**. Remove the carrier W9825G6KH-6 and MX25L25645GMI-08G. Budget application/bootloader/assets/saves together; add a carrier microSD socket only when storage needs justify it. The 32 MiB discrete-device selections and timings below are historical. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Hardware overview](../../../../../hardware.md) · Selected 26 October 2026.

| Function | Selected part | Assembly part | Package |
| --- | --- | --- | --- |
| DSP/sample working RAM | **Winbond W9825G6KH-6**, 256 Mbit / 32 MiB, x16 SDRAM | **C62246** | TSOP-II-54 |
| Persistent assets and saves | **Macronix MX25L25645GMI-08G**, 256 Mbit / 32 MiB, Quad SPI NOR | **C526821** | SOP-16, 300 mil |

Both run from the main 3.3 V rail. These are the production-design choices; no additional memory regulator or BGA package is needed. Keep both beside H743 on the main/control PCB. The parallel SDRAM bus must not cross an inter-board connector.

## Integration

Use H743 FMC with a **16-bit SDRAM bus**, four banks, 13 row bits and nine column bits. Bring up at a conservative clock, with **100 MHz as the initial design target**, below the memory's 166 MHz speed grade. Calculate FMC timings, CAS latency and refresh from the actual clock and temperature range. Verify the entire address range and sustained audio/USB traffic; do not copy Daisy register values without checking them.

Use H743 QUADSPI for NOR. The device needs a deliberate quad-enable and **four-byte addressing** setup to access all 32 MiB. Preserve protection bits when configuring status registers; prefer supported dedicated four-byte commands over reliance on a retained global address mode. Test reads, writes and erases across the 16 MiB boundary and after reset/power loss. A Winbond driver is not automatically a Macronix driver.

Executable firmware stays in H743's internal flash initially. SDRAM holds large effects/streaming buffers; internal SRAM placement and DMA/cache policy remain explicit. NOR holds samples/assets and versioned saves. Schedule erase/program outside audio callbacks and make saves power-loss safe. microSD is outside the baseline; revisit only when actual library capacity requires it.

## FMC starting timings

For W9825G6KH-6, use **CAS 3**, sequential burst length 1 and single writes initially (mode word **0x230**); leave read bursting off until integrity tests pass. At up to nominal **100 MHz SDCLK**, use these actual cycle counts, not raw register encodings:

| FMC parameter | Cycles | Basis |
| --- | ---: | --- |
| LoadToActiveDelay / TMRD | 2 | Two memory clocks |
| ExitSelfRefreshDelay / TXSR | 8 | ≥72 ns |
| SelfRefreshTime / TRAS | 5 | ≥42 ns active time |
| RowCycleDelay / TRC | 7 | ≥60 ns, with conservative rounding margin |
| WriteRecoveryTime / TWR | 3 | ≥2 clocks and FMC constraints below |
| RPDelay / TRP | 2 | ≥15 ns for commercial -6 |
| RCDDelay / TRCD | 2 | ≥15 ns for commercial -6 |

`TWR ≥ TRAS−TRCD` and `TWR ≥ TRC−TRCD−TRP` both require three cycles here. Hardware SDTR fields encode cycles minus one; HAL timing fields take cycle counts. Start with read-pipe delay 1 and qualify the actual read sampling window.

Use refresh **COUNT=760 at 100 MHz**, or **369 at 50 MHz**: `floor(f_SDCLK × 0.064 / 8192) − 20`, then one extra cycle of margin. Recalculate when changing clocks; do not reuse the 32 MiB refresh count for a smaller device. Configure clock enable, keep CKE/DQM high for at least **200 µs** with valid supplies/clocks and commands inhibited, precharge all banks, perform **eight auto-refresh cycles**, load the mode register and enable periodic refresh before exposing RAM to the allocator. Check BUSY between commands; the SDRAM must not appear in initialized C data before this sequence.

These settings are calculated bring-up values, not a tested memory controller. See [Winbond A04 §§7.1/9.5](https://www.winbond.com.tw/resource-files/w9825g6kh_a04.pdf) and [ST RM0433 FMC timing/refresh registers](https://www.st.com/resource/en/reference_manual/dm00314099.pdf).

## Lifecycle and sourcing

Use the commercial **0–70 °C** SDRAM grade; it supersedes the industrial −40–85 °C grade solely to reduce cost. The bus, geometry and footprint stay the same. Winbond's 2026 selection guide lists it in mass production; Macronix lists the NOR family for production/new designs. The older ISSI/Winbond candidates used in preliminary budgeting are superseded by these exact order codes.

Live LCSC check on 26 October 2026: selected SDRAM **3,912 stock**, **$5.6707 each at eight pieces** versus $9.4181 for the former industrial grade. [Cost/capacity comparison](ram-cost-review.md). JLCPCB lists C62246 for SMT Economic/Standard assembly, but its live assembly stock/price still needs checking separately. The NOR’s earlier JLC check showed **519 stock / 509 orderable**, SMT Economic/Standard. Inventory is not reserved; recheck exact manufacturer/package before BOM release.

**32 MiB is headroom, not a measured minimum.** At 44.1 kHz, one second of stereo float32 delay takes about 345 KiB; the sequencer itself does not justify tens of MiB. Effects, loaded samples and prefetch buffers determine the eventual need. Keep 32 MiB now because the commercial grade costs little more than the credible smaller parts. The same PCB can support the checked Winbond 16/8 MiB variants after changing geometry, refresh and allocator bounds.

Sources: [Winbond datasheet](https://www.winbond.com.tw/resource-files/w9825g6kh_a04.pdf), [Winbond 2026 selection guide](https://www.winbond.com.tw/export/sites/winbond/product-selection-guide/file/2026-Winbond-Customized-Memory-Solution.pdf?__locale=en#page=41), [Macronix product selector](https://www.macronix.com/en-us/products/NOR-Flash/Serial-NOR-Flash), [Macronix migration/command guidance](https://www.macronix.com/Lists/ApplicationNote/Attachments/2058/AN0541V3_MGRT_MX25L25635F%20to%20MX25L25645G_25673G.pdf), [JLC SDRAM](https://jlcpcb.com/partdetail/WinbondElec-W9825G6KH6/C62246), [JLC NOR](https://jlcpcb.com/partdetail/MXIC_Macronix-MX25L25645GMI08G/C526821).
