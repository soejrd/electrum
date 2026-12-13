/* Panel beat registry: the voices beat_player.h plays. Entries copied
 * from md_voice_registry_mdkit.c (generated); keep in sync. */
#include "md_voice_registry.h"
#include <stddef.h>
#include <string.h>
#include "../../../reference/machines/trx/bd/md_trx_bd.h"
#include "../../../reference/machines/trx/cb/md_trx_cb.h"
#include "../../../reference/machines/trx/ch/md_trx_ch.h"
#include "../../../reference/machines/trx/cl/md_trx_cl.h"
#include "../../../reference/machines/trx/cp/md_trx_cp.h"
#include "../../../reference/machines/trx/cy/md_trx_cy.h"
#include "../../../reference/machines/trx/ma/md_trx_ma.h"
#include "../../../reference/machines/trx/rs/md_trx_rs.h"
#include "../../../reference/machines/trx/sd/md_trx_sd.h"
#include "../../../reference/machines/trx/xt/md_trx_xt.h"

#include "../../../reference/machines/efm/bd/md_efm_bd.h"
#include "../../../reference/machines/efm/sd/md_efm_sd.h"
#include "../../../reference/machines/efm/hh/md_efm_hh.h"
#include "../../../reference/machines/efm/xt/md_efm_xt.h"
#include "../../../reference/machines/pi/bd/md_pi_bd.h"
#include "../../../reference/machines/pi/sd/md_pi_sd.h"
#include "../../../reference/machines/pi/ma/md_pi_ma.h"
#include "../../../reference/machines/pi/mt/md_pi_mt.h"

static const md_voice_entry g_entries[] = {
 {"EFM_BD","EFM-BD",32,&md_voice_efm_bd,offsetof(md_efm_bd,clock)},
 {"EFM_HH","EFM-HH",38,&md_voice_efm_hh,offsetof(md_efm_hh,clock)},
 {"EFM_SD","EFM-SD",33,&md_voice_efm_sd,offsetof(md_efm_sd,clock)},
 {"EFM_XT","EFM-XT",34,&md_voice_efm_xt,offsetof(md_efm_xt,clock)},
 {"PI_BD","PI-BD",64,&md_voice_pi_bd,offsetof(md_pi_bd,clock)},
 {"PI_MA","PI-MA",68,&md_voice_pi_ma,offsetof(md_pi_ma,clock)},
 {"PI_MT","PI-MT",66,&md_voice_pi_mt,offsetof(md_pi_mt,clock)},
 {"PI_SD","PI-SD",65,&md_voice_pi_sd,offsetof(md_pi_sd,clock)},
 {"TRX_BD","TRX-BD",16,&md_voice_trx_bd,offsetof(md_trx_bd,clock)},
 {"TRX_SD","TRX-SD",17,&md_voice_trx_sd,offsetof(md_trx_sd,clock)},
 {"TRX_CP","TRX-CP",19,&md_voice_trx_cp,offsetof(md_trx_cp,clock)},
 {"TRX_CH","TRX-CH",22,&md_voice_trx_ch,offsetof(md_trx_ch,clock)},
 {"TRX_OH","TRX-OH",23,&md_voice_trx_oh,offsetof(md_trx_ch,clock)},
 {"TRX_CB","TRX-CB",21,&md_voice_trx_cb,offsetof(md_trx_cb,clock)},
 {"TRX_CL","TRX-CL",26,&md_voice_trx_cl,offsetof(md_trx_cl,clock)},
 {"TRX_CY","TRX-CY",24,&md_voice_trx_cy,offsetof(md_trx_cy,clock)},
 {"TRX_MA","TRX-MA",25,&md_voice_trx_ma,offsetof(md_trx_ma,clock)},
 {"TRX_RS","TRX-RS",20,&md_voice_trx_rs,offsetof(md_trx_rs,clock)},
 {"TRX_XT","TRX-XT",18,&md_voice_trx_xt,offsetof(md_trx_xt,clock)},
};
#define COUNT (unsigned)(sizeof g_entries / sizeof g_entries[0])

const md_voice_entry *md_voice_registry(unsigned *count)
{
    if (count) *count = COUNT;
    return g_entries;
}

const md_voice_entry *md_voice_entry_for_suffix(const char *suffix)
{
    if (!suffix) return 0;
    for (unsigned i = 0; i < COUNT; ++i)
        if (strcmp(g_entries[i].sc_suffix, suffix) == 0) return &g_entries[i];
    return 0;
}

const md_voice_entry *md_voice_entry_at(unsigned index)
{
    return index < COUNT ? &g_entries[index] : 0;
}
