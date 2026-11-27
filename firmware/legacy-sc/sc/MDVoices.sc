/* SPDX-License-Identifier: MIT
 * MDVoices.sc - hand-written voice inventory helpers.
 *
 * The generated file (sc/generated/MDVoices.sc) defines one UGen class per
 * buildable md_voice, named exactly like the C UGen (MD_EFM_BD, ...). This file
 * only publishes the inventory so a caller can enumerate what exists and what
 * is blocked without grepping the C tree.
 */
MDVoices {
    /* Buildable voice suffixes, matching generated class names. */
    *buildable {
        ^[
            \EFM_BD, \EFM_CB, \EFM_CP, \EFM_CY, \EFM_HH,
            \EFM_RS, \EFM_SD, \EFM_XT, \PI_MA, \TRX_OH, \TRX_SD
        ]
    }

    /* Voices whose translation unit needs headers under the untracked
     * reference/out directory. They are not wrapped, and no substitute tables
     * exist; see firmware/docs/dependency-audit.md. */
    *blocked {
        ^[
            \PI_BD, \PI_CC, \PI_HH, \PI_ML, \PI_MT, \PI_RC, \PI_RS, \PI_SD,
            \TRX_B2, \TRX_BD, \TRX_CB, \TRX_CH, \TRX_CL, \TRX_CP, \TRX_CY,
            \TRX_MA, \TRX_RS, \TRX_XC, \TRX_XT
        ]
    }

    /* The class object for a buildable suffix, e.g. MDVoices.classFor(\EFM_BD)
     * gives the MD_EFM_BD UGen class. ^nil when the voice is not buildable. */
    *classFor { arg name;
        var symbol = ("MD_" ++ name.asString).asSymbol;
        ^(this.buildable.includes(name)).if({ symbol.asClass }, { nil })
    }
}
