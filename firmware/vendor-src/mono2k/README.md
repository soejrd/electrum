# MONO2K FM+STAT extraction

Source: https://github.com/InigoHernandez/mono2k/tree/95d5763495d961f3ed225f5e4201328934ca4247

GPL-3.0-only; original MONO2K authors, see LICENSE and upstream source history. `stat_block.inc` is the M_FMS arithmetic from firmware/src/m2k_dsp.c, excluding its switch label/break/closing brace. `tables.h` contains unchanged required arrays from firmware/gen/m2k_tables.h. No hardware, sequencer, UI, assets or full track chain imported. Local adapter supplies caller-owned state, 16-sample block buffering, trigger reset and an initial gate/velocity amplitude wrapper. This wrapper is not MONO2K's full amp/filter/effect chain. Personal-use scope.
