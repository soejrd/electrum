/* SPDX-License-Identifier: MIT
 * efm_sine_test.c - the shared EFM quarter-wave sine table against the
 * per-index formula it replaces, for every 16-bit index (bits above 0x7fff
 * must be ignored).
 */
#include "md_efm_sine.h"
#include <stdio.h>

int main(void)
{
    md_efm_sine_init();
    unsigned bad = 0;
    for (unsigned i = 0; i < 0x10000u; ++i) {
        const uint32_t got = md_efm_sine((uint16_t)i);
        const uint32_t want = (uint32_t)md_efm_sine_exact((uint16_t)i) & MD_MASK24;
        if (got != want) {
            if (bad < 8) printf("index %u: table %06x, formula %06x\n", i, got, want);
            ++bad;
        }
    }
    if (bad) { printf("efm_sine: %u mismatches\n", bad); return 1; }
    printf("efm_sine: 65536 indices match\n");
    return 0;
}
