/* First-light test for the panel MCU (STM32G0B1RCT6): dim RGB walk plus power
 * readings over the panel UART. One colour channel at a time, level capped at
 * LEVEL_MAX of 255; LEDs stay off unless the power check passes. */
int main(void);
#include "../common/panel.h"

enum { LEVEL_START=8, LEVEL_MAX=24 };
static unsigned level=LEVEL_START;
static void command(char c){
    if(c=='+'&&level<LEVEL_MAX)level+=2;
    if(c=='_'&&level>0)level-=2;
    if(c=='0')level=0;
}
static void end_line(void){ new_line(); wait(25); } /* lets the Seed relay each line */

static int report(const char* stage,unsigned lit){
    const int ok=power_ok();
    const uint32_t vbus=vbus_mv,vdda=vdda_mv,seed=seed_mv;
    const int32_t t30=*(volatile uint16_t*)0x1FFF75A8,t130=*(volatile uint16_t*)0x1FFF75CA;
    const int32_t raw=(int32_t)(adc(12)*vdda/3000u);
    const int32_t temp=t130>t30?30+(raw-t30)*100/(t130-t30):0;
    text(stage); text(": ");
    volts("USB in ",vbus); volts("panel 3V3 ",vdda); volts("Seed 3V3 ",seed);
    text("fault "); text(GPIO(5,IDR)&1?"no":"YES");
    text("  chip "); if(temp<0){put('-');number((uint32_t)-temp);}else number((uint32_t)temp); text("C  LEDs ~");
    number((13000u+lit*level*5000u/255u)/1000u); text(" mA (calculated)"); end_line();
    return ok;
}
static void report_usb(void){
    static const char* const current[]={"default 0.5-0.9 A","1.5 A","accessory","3 A"};
    const int a=cc_read(0x08),b=cc_read(0x09);
    if(a<0||b<0){ text("USB-C controller: no answer"); end_line(); return; }
    text("USB-C source offers: "); text(current[(a>>4)&3]); text("  attached "); number((uint32_t)b>>6);
    text("  regs "); hex((uint32_t)a); put(' '); hex((uint32_t)b);
    text("  volume pot "); number(adc(0)); end_line();
}

enum { GREEN, RED, BLUE };
static void fill(unsigned from,unsigned count,unsigned channel){
    for(unsigned i=0;i<sizeof pixels;++i)pixels[i]=0;
    for(unsigned i=from;i<from+count;++i)pixels[3*i+channel]=(uint8_t)(level>LEVEL_MAX?LEVEL_MAX:level);
    show();
}

int main(void){
    panel_start();
    text("\r\nMD panel LED test. Level "); number(level); text("/255, limit "); number(LEVEL_MAX); end_line();
    int on=0;
    for(unsigned pass=0;;++pass){
        GPIO(1,BSRR)=pass&1?1u<<14:1u<<(14+16);
        fill(0,0,RED);
        report_usb();
        on=report("LEDs off",0);
        if(!on){ text("Power check failed: LEDs stay off"); end_line(); wait(2000); continue; }
        for(unsigned i=0;i<LEDS;++i){
            fill(i,1,i%3);
            text("LED "); number(i+1); text(i%3==RED?" red":i%3==GREEN?" green":" blue"); end_line();
            wait(300);
        }
        static const struct{unsigned channel;const char* name;} all[]={{RED,"All red"},{GREEN,"All green"},{BLUE,"All blue"}};
        for(unsigned k=0;k<3&&on;++k){ fill(0,LEDS,all[k].channel); wait(1000); on=report(all[k].name,LEDS); wait(500); }
    }
}
