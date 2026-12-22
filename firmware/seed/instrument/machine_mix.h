// SPDX-License-Identifier: MIT
#pragma once
// How loud each machine is in the mix, and how much of it goes to the delay and the reverb (before `level`). Fixed until the
// board has a mixer. The voices of ../panel-beat keep the values they have there. The others follow the TRX
// voice of the same kind, with the level set by the loudest 50 ms at default settings, so that changing a
// machine keeps the balance; the 808 voices all have one level, which keeps the balance 8W8 gave them.
// In catalogue order (src/core/catalog.h). Not yet judged by ear.
#include "core/catalog.h"
struct MachineMix { float level,delay,reverb; };
inline constexpr MachineMix machine_mix[]={
    {0.8f,0,0.03f}, // EFM_BD
    {0.65f,0.1f,0.2f}, // EFM_SD
    {0.45f,0.045f,0.09f}, // FM+STAT
    {1.f,0,0.03f}, // TRX_BD
    {0.75f,0.08f,0.25f}, // TRX_SD
    {0.6f,0.1f,0.25f}, // TRX_XT
    {1.6f,0.3f,0.7f}, // TRX_CP
    {0.9f,0.25f,0.4f}, // TRX_RS
    {0.9f,0.3f,0.3f}, // TRX_CB
    {1.1f,0.1f,0.1f}, // TRX_CH
    {1.1f,0.2f,0.4f}, // TRX_OH
    {1.1f,0,0.4f}, // TRX_CY
    {1.f,0,0.2f}, // TRX_MA
    {0.7f,0.2f,0.35f}, // TRX_CL
    {0.5f,0.083f,0.208f}, // TRX_XC
    {0.75f,0,0.022f}, // TRX_B2
    {0.55f,0.22f,0.25f}, // EFM_XT
    {0.6f,0.112f,0.262f}, // EFM_CP
    {0.45f,0.125f,0.2f}, // EFM_RS
    {0.5f,0.167f,0.167f}, // EFM_CB
    {0.4f,0.08f,0.15f}, // EFM_HH
    {0.4f,0,0.145f}, // EFM_CY
    {0.8f,0,0.04f}, // PI_BD
    {0.65f,0.1f,0.25f}, // PI_SD
    {0.6f,0.2f,0.3f}, // PI_MT
    {0.3f,0.1f,0.1f}, // PI_ML
    {0.65f,0.06f,0.2f}, // PI_MA
    {0.25f,0.069f,0.111f}, // PI_RS
    {0.45f,0,0.164f}, // PI_RC
    {0.6f,0,0.218f}, // PI_CC
    {0.35f,0.032f,0.032f}, // PI_HH
    {0.3f,0.03f,0.06f}, // GND_SIN
    {0.4f,0.04f,0.08f}, // GND_NOIS
    {0.5f,0.05f,0.1f}, // GND_PERC
    {0.2f,0.02f,0.04f}, // SID_6581
    {0.45f,0.045f,0.09f}, // FM+PAR
    {0.45f,0.045f,0.09f}, // FM+DYN
    {1.2f,0.12f,0.24f}, // SWAV_SAW
    {0.3f,0.03f,0.06f}, // SWAV_PUL
    {0.7f,0.07f,0.14f}, // SWAV_ENS
    {1.2f,0.12f,0.24f}, // DIGI_WAV
    {1.1f,0.11f,0.22f}, // VOX_6
    {1.6f,0,0.048f}, // BOHM_KICK
    {1.2f,0,0.036f}, // 808_BD
    {1.2f,0.128f,0.4f}, // 808_SD
    {1.2f,0.2f,0.5f}, // 808_LT
    {1.2f,0.2f,0.5f}, // 808_MT
    {1.2f,0.2f,0.5f}, // 808_HT
    {1.2f,0.2f,0.5f}, // 808_LC
    {1.2f,0.2f,0.5f}, // 808_MC
    {1.2f,0.2f,0.5f}, // 808_HC
    {1.2f,0.333f,0.533f}, // 808_RS
    {1.2f,0.343f,0.6f}, // 808_CL
    {1.2f,0,0.24f}, // 808_MA
    {1.2f,0.225f,0.525f}, // 808_CP
    {1.2f,0.4f,0.4f}, // 808_CB
    {1.2f,0.109f,0.109f}, // 808_CH
    {1.2f,0.218f,0.436f}, // 808_OH
    {1.2f,0,0.436f}, // 808_CY
};
static_assert(sizeof machine_mix/sizeof *machine_mix==md::machine_count);
