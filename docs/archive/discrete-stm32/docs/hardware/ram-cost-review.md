# SDRAM cost review

> **Superseded architecture — 30 October 2026.** The discrete SDRAM sourcing decision below is historical. The Seed carrier uses its onboard memory and does not populate this RAM part. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

Checked **26 October 2026**. Selected revised baseline: use **Winbond W9825G6KH-6, C62246**, keeping 32 MiB while dropping the industrial temperature premium. Its specified operating range is **0–70 °C**; keep W9825G6KH-6I if the instrument needs −40–85 °C operation. Memory requirements have not been measured, so this is a sourcing recommendation, not evidence that 32 MiB is necessary.

## Price and supply

These are **live LCSC retail USD unit prices and stock**, read through LCSC's direct product-detail endpoint. They exclude shipping, tax and assembly fees. Quantity breaks differ: the 32 MiB parts start at eight pieces. Stock is not reserved.

| Part / retail listing | Capacity | LCSC stock | USD unit price / minimum quantity shown | Assessment |
| --- | --- | ---: | --- | --- |
| [W9825G6KH-6 / C62246](https://www.lcsc.com/product-detail/C62246.html) | 32 MiB | **3,912** | **$5.6707 / 8**, $4.9724 / 80 | Preferred: approximately **40% cheaper** than the industrial grade at the same quantity. |
| [W9825G6KH-6I / C97572](https://www.lcsc.com/product-detail/C97572.html) | 32 MiB | 1,088 | $9.4181 / 8, $8.2542 / 80 | Existing industrial-grade baseline. |
| [W9812G6KH-6 / C62379](https://www.lcsc.com/product-detail/C62379.html) | 16 MiB | 706 | $6.1514 / 1, $5.3432 / 10, $3.9473 / 108 | Credible production alternative, but little prototype savings compared with commercial 32 MiB. |
| [M12L128168A-6TG2N / C492201](https://www.lcsc.com/product-detail/C492201.html) | 16 MiB | 20 | $3.5317 / 1, $3.0630 / 10 | Cheaper ESMT prototype option; current manufacturer lifecycle unverified and stock thin. Do not freeze for production on this evidence. |
| [W9864G6KH-6 / C62378](https://www.lcsc.com/product-detail/C62378.html) | 8 MiB | 5,260 | $4.3632 / 10, $3.7309 / 100 | Production option with four times less RAM; defer until measured memory use justifies it. |

**LCSC inventory is not JLCPCB assembly inventory.** The shared C number identifies the part, not a shared available quantity. The community jlcsearch service returned empty/irrelevant results during this check, so [JLC lists C62246 for SMT Economic/Standard assembly](https://jlcpcb.com/partdetail/WinbondElec-W9825G6KH6/C62246), but its current assembly quantity and price remain unverified. Check the exact C number in the assembly BOM before release; do not copy the retail stock above into the assembly budget.

Unavailable apparent bargains were excluded: W9812G6KH-6 TR / C2456240 and ISSI IS42S16160J-6TL / C1353383 had zero LCSC stock. The older ISSI TSOP family also needs lifecycle/order-code migration checks. ESMT M12L2561616A-6TG2T / C492195 had zero stock and is not the preferred new-design path.

## Electrical and firmware implications

Winbond's [2026 manufacturer selection guide](https://www.winbond.com.tw/export/sites/winbond/product-selection-guide/file/2026-Winbond-Customized-Memory-Solution.pdf?__locale=en#page=40) marks the exact commercial 8, 16 and 32 MiB grades as **mass production**. All three are **3.3 V ±0.3 V, x16, TSOP-II-54, 400 mil**, rated **166 MHz at CAS latency 3**. Their data, control, bank and power pins match; **pin 36 is A12 on 32 MiB and NC on 8/16 MiB**. Keep the full 32 MiB wiring if retaining later capacity options.

| Capacity | FMC row bits | Column bits | Banks | Refresh requirement |
| --- | ---: | ---: | ---: | --- |
| 32 MiB | 13 | 9 | 4 | 8,192 cycles / 64 ms |
| 16 MiB | 12 | 9 | 4 | 4,096 cycles / 64 ms |
| 8 MiB | 12 | 8 | 4 | 4,096 cycles / 64 ms |

Use the actual FMC clock to calculate timing and refresh; the planned 100 MHz target is below these speed grades. A capacity substitution still requires geometry, refresh, allocator/linker limits and full-range memory tests. The existing 200 mA Winbond rail allocation can remain. ESMT's 16 MiB datasheet specifies up to **200 mA auto-refresh current** before board/output-load margin, so it should not silently inherit the same power justification.

Primary electrical evidence: [Winbond 32 MiB A04 datasheet](https://www.winbond.com.tw/resource-files/w9825g6kh_a04.pdf), [Winbond 16 MiB A05 manufacturer datasheet, LCSC mirror](https://datasheet.lcsc.com/datasheet/pdf/9f56a6812aa8fbaabb0f49ebf0401c4b.pdf?productCode=C62379), [Winbond 8 MiB A02 manufacturer datasheet, LCSC mirror](https://datasheet.lcsc.com/datasheet/pdf/25d093a08a524faaa7e80938782224d2.pdf?productCode=C62378), [ESMT 16 MiB manufacturer datasheet, LCSC mirror](https://datasheet.lcsc.com/datasheet/pdf/16bd44dc3711d3d412716db0050cfb3d.pdf?productCode=C492201). Winbond pinouts are on pages 4–5; ordering grades on page 3.
