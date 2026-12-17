/* Mac preview: writes every diagnosis screen and emulator page as one PGM sheet. */
#include "screens.h"
#include <stdio.h>
#include <string.h>
int main(void){
    enum{COLS=4,ROWS=8,S=3,W=COLS*(128*S+12),H=ROWS*(64*S+12)};
    static uint8_t img[H][W]; memset(img,90,sizeof img);
    struct diag d={0}; d.held=(1ull<<12)|(1ull<<33); d.seen=0xffull<<1|(1ull<<33)|(1ull<<44); d.held_count=2; d.most_held=4; d.seen_count=15;
    d.last_sw=12; d.last_row=4; d.last_column=5; d.vbus=5230; d.vdda=3280; d.seed=3220; d.temperature=26; d.power_ok=1; d.usb_current=3;
    d.level=12; for(int i=0;i<SETTINGS;i++)d.set[i]=setting_default[i]; d.pot=277; d.time=83000; d.knob_push=4;
    for(int i=0;i<26;i++)d.led[i]=(uint8_t)(i*10); for(int i=0;i<9;i++)d.knob[i]=(int16_t)(i*14);
    for(int n=0;n<32;n++){
        static const uint8_t shown[4]={0,3,15,11}; if(n>=28){ d.beat=shown[n-28]; d.step=6; d.volume=5; d.bpm=124; d.sound=n!=30; }
        if(n==27){ d.row=SET_EFFECT; d.dark=1; for(int i=0;i<SETTINGS;i++)d.set[i]=setting_count[i]-1; }
        d.screen=(uint8_t)(n<5?n:n<10?SCREEN_PIXELS:n<26?SCREEN_EMULATOR:n<28?SCREEN_SETTINGS:SCREEN_BEATS); d.view=(uint8_t)(n<10||n>25?0:n-10);
        d.time=n>=5&&n<10?1500u*(unsigned)(n-5+50)+10:83000;
        uint8_t fb[1026]; fb[0]=fb[1025]=0x5A; diag_render(&d,fb+1); if(fb[0]!=0x5A||fb[1025]!=0x5A)return 1;
        for(int y=0;y<64*S;y++)for(int x=0;x<128*S;x++)
            img[(n/COLS)*(64*S+12)+6+y][(n%COLS)*(128*S+12)+6+x]=fb[1+(y/S>>3)*128+x/S]>>(y/S&7)&1?255:0;
    }
    printf("P5\n%d %d\n255\n",W,H); fwrite(img,1,sizeof img,stdout); return 0;
}
