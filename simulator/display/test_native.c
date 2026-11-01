/* SPDX-License-Identifier: MIT - Native adapter and guard/determinism test. */
#include "source.h"
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv) {
    if(argc!=3)return 2;
    FILE *in=fopen(argv[1],"rb"),*out=fopen(argv[2],"wb");
    if(!in||!out)return 3;
    uint8_t state[MD_DISPLAY_STATE_BYTES],guard[MD_DISPLAY_BYTES+2],repeat[MD_DISPLAY_BYTES];
    while(fread(state,1,sizeof state,in)==sizeof state) {
        guard[0]=0xa5;guard[sizeof guard-1]=0x5a;
        md_source_render(state,guard+1);md_source_render(state,repeat);
        if(guard[0]!=0xa5||guard[sizeof guard-1]!=0x5a||memcmp(guard+1,repeat,sizeof repeat))return 4;
        if(fwrite(guard+1,1,MD_DISPLAY_BYTES,out)!=MD_DISPLAY_BYTES)return 5;
    }
    fclose(in);fclose(out);return 0;
}
