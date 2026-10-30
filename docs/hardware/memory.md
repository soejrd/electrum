# Memory, storage and runtime rate

30 October 2026 · [Source evidence](daisy-seed-source-check.md)

| Resource | Role / constraint |
| --- | --- |
| Seed nominal 64 MiB SDRAM | Volatile DSP/sample buffers; allocation and full-workload bandwidth need measurement |
| Seed nominal 8 MiB QSPI flash | Shared budget for any external application image, assets and persistent data |
| H750 specified 128 KiB internal flash | Link the real voice code/tables early; use a supported external-memory boot arrangement if required |

**Storage scope confirmed:** Seed onboard memory only; no SD card, additional flash/NOR or carrier SDRAM. Saves are explicit; wait for completion before turning off. Unsaved changes need not survive power removal. Partition flash before allocating application/assets/saves. Do not erase/program executing code regions. Keep writes outside audio callbacks and make saves recoverable after power loss.

Buffer duration depends on format: allocating all 64 MiB at 48 kHz would hold about 175 seconds of stereo float32 or 233 seconds of stereo packed 24-bit. Real capacity is lower after other allocations; the advertised ten-minute figure is not a general stereo recording guarantee.

The existing DSP reference is **44.1 kHz**. Standard libDaisy settings include 48/96 kHz but not 44.1 kHz. Production rate is open: qualify custom 44.1 kHz clock/codec configuration or deliberately adapt and test the DSP at 48 kHz. Label temporary bench rates clearly. Sample-rate capability alone does not establish full sixteen-track DSP performance.
