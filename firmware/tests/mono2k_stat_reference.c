// SPDX-License-Identifier: GPL-3.0-only
// Reference oscillator driver; compile against pinned MONO2K 95d5763.
#include "m2k_core.c"
void reference_stat(short* out,int n){m_set(&trk[0],0,sizeof trk[0]);for(int c=0;c<8;c++)trk[0].eff[c]=64;trk[0].ph[0]=1u<<31;trk[0].menv[0]=1u<<30;for(int p=0;p<n;p+=16){mach_block(0,M_FMS,48*64);m_cpy(out+p,blk[0],32);}}
