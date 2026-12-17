/* The panel's OLED driver (g0/common/oled.h) against a simulated STM32 I2C
 * peripheral and SSD1309 memory. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Simulated display: page addressing mode, as the driver sets it ---- */
static uint8_t glass[1024]; static unsigned page,column; static int data_sent;
static void display(const uint8_t* b,unsigned n){
    unsigned i=0;
    while(i<n){
        const uint8_t control=b[i++]; const int more=control>>7,data=control>>6&1;
        const unsigned end=more?i+1:n;
        for(;i<end;++i){
            if(data){ assert(page<8&&column<128); glass[page*128+column]=b[i]; ++column; ++data_sent; }
            else if(!more)continue;                     /* setup and look commands: not modelled */
            else if((b[i]&0xF0)==0xB0)page=b[i]&15;
            else if((b[i]&0xF0)==0x00)column=(column&0x70)|(b[i]&15);
            else if((b[i]&0xF0)==0x10)column=(column&15)|(unsigned)(b[i]&15)<<4;
            else assert(!"unexpected command");
        }
    }
}
/* ---- Simulated peripheral: effects of a write are applied on the next access ---- */
static uint32_t reg[12],now; static int unplugged,fail_after=-1; static unsigned transfers;
static uint8_t wire[256]; static unsigned sent,length; static int active,written;
static void settle_bus(void){
    uint32_t* isr=&reg[0x18/4];
    if(reg[0x1C/4]){ *isr&=~(reg[0x1C/4]&0x3F38u); reg[0x1C/4]=0; }
    if(written){ written=0; if(active){ wire[sent++]=(uint8_t)reg[0x28/4]; *isr&=~2u; } }
    if(reg[0x04/4]&(1u<<13)){
        assert((reg[0x04/4]>>1&0x7F)==0x3C||(reg[0x04/4]>>1&0x7F)==0x3D);
        length=reg[0x04/4]>>16&255; sent=0; ++transfers;
        active=!unplugged&&(reg[0x04/4]>>1&0x7F)==0x3C; reg[0x04/4]=0;
        if(!active)*isr|=(1u<<4)|(1u<<5);               /* NACK, STOP */
    }
    if(!active)return;
    if(unplugged||fail_after==(int)sent){ fail_after=-1; active=0; *isr=(*isr&~2u)|(1u<<4)|(1u<<5); return; }
    if(sent<length)*isr|=2u; else{ active=0; display(wire,length); *isr|=1u<<5; }
}
static volatile uint32_t* i2c(unsigned offset){
    settle_bus(); if(offset==0x28)written=1; return &reg[offset/4];
}
static uint32_t other[16];
#define I2C1(o) (*i2c(o))
#define GPIO(p,o) other[(o)/4]
#define RCC_APBENR1 other[15]
enum{PUPDR=0x0C,IDR=0x10};
static uint32_t ms(void){ return now; }
static void cycles_start(void){}
static uint32_t cycles(void){ return 0; }
static uint32_t cycles_since(uint32_t start){ return start; }
static void mode(unsigned a,unsigned b,unsigned c){ (void)a;(void)b;(void)c; }
static void alternate(unsigned a,unsigned b,unsigned c,unsigned d){ (void)a;(void)b;(void)c;(void)d; }
#define wait panel_wait /* stdlib.h declares the POSIX one */
static void wait(uint32_t t){ now+=t; }
static void text(const char* s){ (void)s; }
static void hex(uint32_t v){ (void)v; }
static void new_line(void){}
#include "../g0/common/oled.h"

static uint8_t image[1024];
static void finish(void){ for(int i=0;i<20000&&!oled_ready();++i)oled_service(); assert(oled_ready()&&!oled_look_dirty); }
static int show_and_count(void){ /* data bytes sent for the change; the glass must match */
    data_sent=0; oled_show(image); finish(); assert(!memcmp(glass,image,sizeof glass)); return data_sent;
}
static void reconnect(void){ /* a replaced module holds noise, so every byte must be sent again */
    assert(!oled_address); unplugged=0; memset(glass,0x5A,sizeof glass); oled_check(); assert(oled_address==0x3C);
    data_sent=0; finish(); assert(data_sent==1024&&!memcmp(glass,image,sizeof glass));
}
int main(void){
    memset(glass,0x5A,sizeof glass); oled_start(); finish();
    assert(oled_address==0x3C&&!memcmp(glass,image,sizeof glass)); assert(oled_count.done==0);

    const unsigned before=transfers; assert(show_and_count()==0&&transfers==before&&oled_count.same==1); /* unchanged */
    static const struct{uint8_t page,first,count;}span[]={{0,0,1},{0,127,1},{7,127,1},{7,0,1},{3,15,2},{3,16,1},{5,60,8},{2,40,24},{4,64,64},{6,0,128}};
    for(unsigned i=0;i<sizeof span/sizeof *span;++i){
        for(unsigned x=0;x<span[i].count;++x)image[span[i].page*128+span[i].first+x]^=0xFF;
        assert(show_and_count()==span[i].count);
    }
    image[2*128+3]^=1; image[2*128+90]^=1; assert(show_and_count()==88);      /* disjoint on one page: one span */
    image[1*128+127]^=1; image[2*128]^=1; assert(show_and_count()==2);        /* neighbours across a page edge */
    for(unsigned i=0;i<1024;++i)image[i]^=0xFF;
    const unsigned done=oled_count.done; assert(show_and_count()==1024&&oled_count.done==done+1);

    srand(1);
    for(int n=0;n<2000;++n){ for(int k=rand()%6;k>=0;--k)image[rand()%1024]=(uint8_t)rand(); show_and_count(); }

    /* Brightness, inversion and sleep go between frames without disturbing them. */
    image[700]^=1; oled_show(image); oled_look(3,1,1); finish(); assert(!memcmp(glass,image,sizeof glass));
    /* A change shown while its own page is on the wire must not be lost. */
    image[300]^=1; oled_show(image); while(!oled_busy||oled_commands)oled_service();
    image[301]^=1; image[290]^=1; oled_show(image); finish(); assert(!memcmp(glass,image,sizeof glass));

    /* Lost halfway through a strip, then found again: all of it is resent. */
    image[500]^=1; oled_show(image); fail_after=4; for(int i=0;i<50&&oled_address;++i)oled_service();
    assert(oled_errors==1&&!oled_slow); reconnect();
    image[0]^=1; oled_show(image); unplugged=1; for(int i=0;i<50&&oled_address;++i)oled_service();
    oled_check(); assert(!oled_address&&!oled_ready()); image[900]^=1; oled_show(image); reconnect(); /* frame shown while away */
    image[0]^=1; oled_show(image); fail_after=0; for(int i=0;i<50&&oled_address;++i)oled_service();
    assert(oled_errors==3&&oled_slow); reconnect(); assert(reg[0x10/4]==0xF0420F13u); /* third error: 100 kHz */
    image[77]^=1; assert(show_and_count()==1);
    puts("oled driver ok"); return 0;
}
