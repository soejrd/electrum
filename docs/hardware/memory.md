# Memory, storage and runtime rate

12 November 2026 · [Source evidence](daisy-seed-source-check.md)

| Resource | Role / constraint |
| --- | --- |
| Seed nominal 64 MiB SDRAM | Volatile DSP/sample buffers; allocation and full-workload bandwidth need measurement |
| Seed nominal 8 MiB QSPI flash | Shared budget for any external application image, assets and persistent data |
| H750 specified 128 KiB internal flash | Link the real voice code/tables early; use a supported external-memory boot arrangement if required |

**Storage scope confirmed:** Seed onboard memory only; no SD card, additional flash/NOR or carrier SDRAM. Saves are explicit; wait for completion before turning off. Unsaved changes need not survive power removal. Partition flash before allocating application/assets/saves. Do not erase/program executing code regions. Keep writes outside audio callbacks and make saves recoverable after power loss.

**Seed flash partition**, 22 December 2026: the bootloader and 256 KB from 0x90000000, the program from 0x90040000 to 0x90500000 (4864 KB, about 4.1 MB used), projects from 0x90500000 to the end (3 MB). See the [instrument](../../firmware/seed/instrument/README.md#saving). Not yet measured on hardware.

Buffer duration depends on format: allocating all 64 MiB at 48 kHz would hold about 175 seconds of stereo float32 or 233 seconds of stereo packed 24-bit. Real capacity is lower after other allocations; the advertised ten-minute figure is not a general stereo recording guarantee.

**Selected production/engine rate: 44.1 kHz**, confirmed by the owner on 12 November 2026, matching the existing DSP reference. Standard libDaisy settings include 48/96 kHz but not 44.1 kHz. Qualify a custom 44.1 kHz clock/codec configuration on the actual Rev5 Seed; this selection is a requirement, not a demonstrated hardware result. If it cannot meet clock/codec/USB constraints, return the evidence to the owner before changing the product rate. Label any temporary bench rates clearly. Sample-rate capability alone does not establish full sixteen-track DSP performance.
