// SPDX-License-Identifier: GPL-3.0-only
// Reference oscillator driver; compile against pinned MONO2K 95d5763.
#include "m2k_core.c"
void reference_stat(short* out,int n){m_set(&trk[0],0,sizeof trk[0]);for(int c=0;c<8;c++)trk[0].eff[c]=64;trk[0].ph[0]=1u<<31;trk[0].menv[0]=1u<<30;for(int p=0;p<n;p+=16){mach_block(0,M_FMS,48*64);m_cpy(out+p,blk[0],32);}}
void reference_synth(short* out,int n,int model,const unsigned char* controls,int note){
 m_set(&trk[0],0,sizeof trk[0]);m_set(ens_mem[0],0,sizeof ens_mem[0]);
 trk[0].lfsr=0x2000;trk[0].lfsr2=0x12345678;trk[0].drng=0x2000;
 for(int c=0;c<8;c++)trk[0].eff[c]=controls[c];
 trk[5].pitch=60*64;mach_trig(&trk[0],model,0);
 for(int p=0;p<n;p+=16){mach_block(0,model,note*64);m_cpy(out+p,blk[0],32);}
}
