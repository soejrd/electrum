/* First-light test for the panel MCU (STM32G0B1RCT6): dim RGB walk plus power
 * readings over the panel UART. Bare registers, no interrupts, no HAL.
 *
 * Safety rules of this test:
 *  - PB12 (main eFuse enable) is never driven; the bench 10 k resistor keeps it on.
 *  - Encoder, matrix and OLED pins keep their reset state (analog, not driven).
 *  - One colour channel at a time, level capped at LEVEL_MAX of 255.
 *  - LEDs stay off unless input voltage, Seed 3.3 V and the eFuse fault pin look good.
 *  - The first 2 s after power-up only listen for "md-boot", so a broken later
 *    stage can always be replaced over the UART after a power cycle. */
#include <stdint.h>
#include <stddef.h>
#define R(a) (*(volatile uint32_t*)(a))

enum { LEDS=26, LEVEL_START=8, LEVEL_MAX=24 };

#define RCC_CR      R(0x40021000)
#define RCC_CFGR    R(0x40021008)
#define RCC_PLLCFGR R(0x4002100C)
#define RCC_IOPENR  R(0x40021034)
#define RCC_APBENR1 R(0x4002103C)
#define RCC_APBENR2 R(0x40021040)
#define FLASH_ACR   R(0x40022000)
#define SYSCFG_CFGR1 R(0x40010000)
#define SCB_AIRCR   R(0xE000ED0C)
#define GPIO(p,o)   R(0x50000000u+0x400u*(p)+(o)) /* port: A=0 B=1 F=5 */
#define MODER 0x00
#define OTYPER 0x04
#define IDR 0x10
#define BSRR 0x18
#define AFRL 0x20
#define AFRH 0x24
#define USART2(o) R(0x40004400u+(o))
#define I2C2(o)   R(0x40005800u+(o))
#define TIM1(o)   R(0x40012C00u+(o))
#define TIM2(o)   R(0x40000000u+(o))
#define ADC1(o)   R(0x40012400u+(o))

/* Survives a system reset; above the linker's RAM and stack. */
#define BOOT_WORD  R(0x2001FFF0)
#define BOOT_MAGIC 0xB0074D44u
#define ROM_BASE   0x1FFF0000u

static void system_reset(void){ __asm volatile("dsb"); SCB_AIRCR=0x05FA0004u; __asm volatile("dsb"); for(;;){} }
static void enter_rom(void){ BOOT_WORD=BOOT_MAGIC; system_reset(); }

static uint32_t ms(void){ return TIM2(0x24); }

static void mode(unsigned port,unsigned pin,unsigned m){
    GPIO(port,MODER)=(GPIO(port,MODER)&~(3u<<(2*pin)))|(m<<(2*pin));
}
static void alternate(unsigned port,unsigned pin,unsigned af,unsigned open_drain){
    const unsigned reg=pin<8?AFRL:AFRH,shift=4*(pin&7);
    GPIO(port,reg)=(GPIO(port,reg)&~(15u<<shift))|(af<<shift);
    if(open_drain)GPIO(port,OTYPER)|=1u<<pin;
    mode(port,pin,2);
}

/* ---- UART: 115200 8N1, also feeds the "md-boot" and brightness commands ---- */
static unsigned level=LEVEL_START,boot_match;
static void poll(void){
    static const char word[]="md-boot";
    if(USART2(0x1C)&0xFu)USART2(0x20)=0xFu; /* overrun, noise, framing, parity */
    while(USART2(0x1C)&(1u<<5)){
        const char c=(char)USART2(0x24);
        boot_match=c==word[boot_match]?boot_match+1:c==word[0]?1:0;
        if(boot_match==sizeof word-1)enter_rom();
        if(c=='+'&&level<LEVEL_MAX)level+=2;
        if(c=='_'&&level>0)level-=2;
        if(c=='0')level=0;
    }
}
static void wait(uint32_t t){ const uint32_t s=ms(); while(ms()-s<t)poll(); }
static void put(char c){ while(!(USART2(0x1C)&(1u<<7)))poll(); USART2(0x28)=(uint8_t)c; }
static void text(const char* s){ while(*s)put(*s++); }
static void number(uint32_t v){ char b[10]; int n=0; do b[n++]=(char)('0'+v%10); while(v/=10); while(n)put(b[--n]); }
static void hex(uint32_t v){ text("0x"); for(int i=4;i>=0;i-=4)put("0123456789abcdef"[(v>>i)&15]); }
static void volts(const char* name,uint32_t mv){
    text(name); number(mv/1000); put('.'); number(mv/100%10); number(mv/10%10); text(" V  ");
}
static void end_line(void){ text("\r\n"); wait(25); } /* lets the Seed relay each line */

/* ---- ADC ---- */
static uint32_t adc(unsigned channel){
    ADC1(0x00)=1u<<13;
    ADC1(0x28)=1u<<channel;
    while(!(ADC1(0x00)&(1u<<13))){}
    uint32_t sum=0;
    for(unsigned i=0;i<17;++i){
        ADC1(0x08)|=1u<<2;
        while(!(ADC1(0x00)&(1u<<2))){}
        const uint32_t v=ADC1(0x40);
        if(i)sum+=v; /* drop the first conversion after a channel change */
    }
    return sum/16;
}
static void adc_init(void){
    ADC1(0x10)=2u<<30;            /* PCLK/4 = 16 MHz */
    ADC1(0x08)=1u<<28; wait(2);   /* regulator */
    ADC1(0x08)|=1u<<31; while(ADC1(0x08)&(1u<<31)){}
    wait(1);
    ADC1(0x00)=1; ADC1(0x08)|=1; while(!(ADC1(0x00)&1)){}
    ADC1(0x14)=7;                 /* 160.5 cycles: the dividers are ~75 k */
    ADC1(0x308)|=(1u<<22)|(1u<<23); wait(2); /* VREFINT, temperature */
}

/* ---- USB-C controller TUSB320LAI, address 0x47 ---- */
static int i2c_wait(uint32_t flag){
    const uint32_t s=ms();
    while(!(I2C2(0x18)&flag)){ if((I2C2(0x18)&(1u<<4))||ms()-s>10)return 0; }
    return 1;
}
static int cc_read(uint8_t reg){
    int value=-1;
    I2C2(0x00)=0; (void)I2C2(0x00); I2C2(0x10)=0xF0420F13u; I2C2(0x00)=1; /* 100 kHz from 64 MHz */
    I2C2(0x04)=(0x47u<<1)|(1u<<16)|(1u<<13);
    if(i2c_wait(1u<<1)){ I2C2(0x28)=reg;
        if(i2c_wait(1u<<6)){
            I2C2(0x04)=(0x47u<<1)|(1u<<10)|(1u<<16)|(1u<<25)|(1u<<13);
            if(i2c_wait(1u<<2))value=(int)(I2C2(0x24)&0xFF);
        }
    }
    wait(1); I2C2(0x1C)=0x3F38u;
    return value;
}

/* ---- Power report ---- */
static int power_ok(uint32_t vbus,uint32_t seed){
    return vbus>=4400&&vbus<=5400&&seed>=3000&&seed<=3600&&(GPIO(5,IDR)&1);
}
static int report(const char* stage,unsigned lit){
    const uint32_t vref=adc(13),cal=*(volatile uint16_t*)0x1FFF75AA;
    const uint32_t vdda=vref?3000u*cal/vref:0;
    const uint32_t vbus=adc(1)*vdda/4095*43/10,seed=adc(4)*vdda/4095*2;
    const int32_t t30=*(volatile uint16_t*)0x1FFF75A8,t130=*(volatile uint16_t*)0x1FFF75CA;
    const int32_t raw=(int32_t)(adc(12)*vdda/3000u);
    const int32_t temp=t130>t30?30+(raw-t30)*100/(t130-t30):0;
    const int ok=power_ok(vbus,seed);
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

/* ---- LEDs: TIM1_CH1 on PA8, 80 ticks per 1.25 us bit, GRB ---- */
static uint8_t pixels[LEDS*3];
static void next_bit(uint32_t high){ TIM1(0x34)=high; TIM1(0x10)=0; while(!(TIM1(0x10)&1)){} }
static void show(void){
    TIM1(0x34)=0; TIM1(0x14)=1; TIM1(0x10)=0; TIM1(0x00)|=1;
    next_bit(0);
    for(unsigned i=0;i<sizeof pixels;++i)
        for(unsigned v=pixels[i],b=0;b<8;++b,v<<=1)next_bit(v&0x80?58:19); /* 0.91 / 0.30 us high */
    next_bit(0); next_bit(0);
    TIM1(0x00)&=~1u;
    wait(2); /* latch: at least 200 us low */
}
enum { GREEN, RED, BLUE };
static void fill(unsigned from,unsigned count,unsigned channel){
    for(unsigned i=0;i<sizeof pixels;++i)pixels[i]=0;
    for(unsigned i=from;i<from+count;++i)pixels[3*i+channel]=(uint8_t)(level>LEVEL_MAX?LEVEL_MAX:level);
    show();
}

static void clock_init(void){
    FLASH_ACR=(FLASH_ACR&~7u)|2u|(1u<<8)|(1u<<9); while((FLASH_ACR&7u)!=2u){}
    RCC_PLLCFGR=2u|(8u<<8)|(1u<<28)|(1u<<29);   /* HSI16 x8 /2 = 64 MHz */
    RCC_CR|=1u<<24; while(!(RCC_CR&(1u<<25))){}
    RCC_CFGR=(RCC_CFGR&~7u)|2u; while((RCC_CFGR&0x38u)!=0x10u){}
}

int main(void){
    clock_init();
    RCC_IOPENR|=1u|2u|(1u<<5);
    RCC_APBENR1|=1u|(1u<<17)|(1u<<22);
    RCC_APBENR2|=1u|(1u<<11)|(1u<<20); (void)RCC_APBENR2;
    SYSCFG_CFGR1|=(1u<<9)|(1u<<10);              /* USB-PD dead-battery pulls off (PA8, PB15) */
    TIM2(0x28)=64000-1; TIM2(0x14)=1; TIM2(0x00)=1;
    GPIO(0,BSRR)=1u<<(8+16); mode(0,8,1);        /* LED data low */
    GPIO(1,BSRR)=(1u<<14)|(1u<<(15+16)); mode(1,14,1); mode(1,15,1); /* PANEL RUN on */
    mode(5,0,0); mode(5,1,0);                    /* fault, CC interrupt: inputs */
    alternate(0,2,1,1); alternate(0,3,1,0);
    USART2(0x0C)=556; USART2(0x00)=(1u<<29)|(1u<<3)|(1u<<2)|1u;
    wait(2000);                                  /* update window, nothing else running */

    alternate(1,10,6,1); alternate(1,11,6,1);
    adc_init();
    TIM1(0x2C)=79; TIM1(0x18)=(6u<<4)|(1u<<3); TIM1(0x20)=1; TIM1(0x44)=1u<<15; TIM1(0x34)=0;
    alternate(0,8,2,0);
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

extern uint32_t _sdata[],_edata[],_sidata[],_sbss[],_ebss[],_estack[];
__attribute__((naked,noreturn)) static void jump(uint32_t stack,uint32_t entry){
    (void)stack;(void)entry; __asm volatile("msr msp, r0\n bx r1");
}
__attribute__((noreturn)) void Reset_Handler(void){
    if(BOOT_WORD==BOOT_MAGIC){
        BOOT_WORD=0;
        RCC_APBENR2|=1u; (void)RCC_APBENR2; SYSCFG_CFGR1=(SYSCFG_CFGR1&~3u)|1u; /* ROM at 0 */
        jump(R(ROM_BASE),R(ROM_BASE+4));
    }
    /* Started by the ROM loader's Go command: clocks and pins are still set up.
     * Clear the "flash empty" flag, allow debug again and restart cleanly. */
    if((RCC_CFGR&0x38u)||RCC_IOPENR){ FLASH_ACR=(FLASH_ACR&~(1u<<16))|(1u<<18); system_reset(); }
    for(uint32_t *d=_sdata,*s=_sidata;d<_edata;)*d++=*s++;
    for(uint32_t *d=_sbss;d<_ebss;)*d++=0;
    main(); for(;;){}
}
static void Fault(void){ for(;;){} }
__attribute__((section(".isr"),used)) static const void* const vectors[48]={
    _estack,(const void*)Reset_Handler,(const void*)Fault,(const void*)Fault,
};
