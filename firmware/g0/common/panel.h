/* Shared bare-register support for panel MCU (STM32G0B1RCT6) bench programs.
 * Include once, from the program's main.c, which defines main() and command().
 * PB12 (main eFuse enable) is never driven; the bench 10 k resistor keeps it on. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#define R(a) (*(volatile uint32_t*)(a))

enum { LEDS=26 };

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
#define PUPDR 0x0C
#define AFRL 0x20
#define AFRH 0x24
#define USART2(o) R(0x40004400u+(o))
#define I2C1(o)   R(0x40005400u+(o))
#define I2C2(o)   R(0x40005800u+(o))
#define TIM1(o)   R(0x40012C00u+(o))
#define TIM2(o)   R(0x40000000u+(o))
#define TIM15(o)  R(0x40014000u+(o))
#define ADC1(o)   R(0x40012400u+(o))

/* Survives a system reset; above the linker's RAM and stack. */
#define BOOT_WORD  R(0x2001FFF0)
#define BOOT_MAGIC 0xB0074D44u
#define ROM_BASE   0x1FFF0000u

static void system_reset(void){ __asm volatile("dsb"); SCB_AIRCR=0x05FA0004u; __asm volatile("dsb"); for(;;){} }
static void enter_rom(void){ BOOT_WORD=BOOT_MAGIC; system_reset(); }

static uint32_t ms(void){ return TIM2(0x24); }
/* SysTick counts down at 64 MHz, for measuring up to 262 ms. */
__attribute__((unused)) static void cycles_start(void){ R(0xE000E014)=0xFFFFFFu; R(0xE000E018)=0; R(0xE000E010)=5; }
__attribute__((unused)) static uint32_t cycles(void){ return R(0xE000E018); }
__attribute__((unused)) static uint32_t cycles_since(uint32_t start){ return (start-cycles())&0xFFFFFFu; }

static void mode(unsigned port,unsigned pin,unsigned m){
    GPIO(port,MODER)=(GPIO(port,MODER)&~(3u<<(2*pin)))|(m<<(2*pin));
}
static void alternate(unsigned port,unsigned pin,unsigned af,unsigned open_drain){
    const unsigned reg=pin<8?AFRL:AFRH,shift=4*(pin&7);
    GPIO(port,reg)=(GPIO(port,reg)&~(15u<<shift))|(af<<shift);
    if(open_drain)GPIO(port,OTYPER)|=1u<<pin;
    mode(port,pin,2);
}

/* ---- UART: 115200 8N1. Text is queued so logging never stalls the LEDs;
 * every program keeps the "md-boot" way back to the ROM loader. ---- */
static void command(char c);                     /* supplied by the program */
#ifndef PANEL_BACKGROUND
#define PANEL_BACKGROUND() /* optional work to run from every poll() */
#endif
/* The receiver holds only 8 bytes. A program that gets longer packets lets DMA collect
 * them with rx_dma(1); rx_dma(0) returns to plain reading, which is how it starts. */
static volatile uint8_t rx_ring[256]; static unsigned rx_at; static int rx_by_dma;
__attribute__((unused)) static void rx_dma(int on){
    R(0x40021038)|=1u; (void)R(0x40021038);      /* DMA1 and DMAMUX clock */
    R(0x40020008)=0; USART2(0x08)&=~(1u<<6);
    if(on){
        R(0x40020800)=52;                        /* channel 1: USART2_RX */
        R(0x40020010)=0x40004424u; R(0x40020014)=(uint32_t)rx_ring; R(0x4002000C)=sizeof rx_ring;
        rx_at=0; R(0x40020008)=(1u<<7)|(1u<<5)|1u; /* bytes, count up, circular */
        USART2(0x08)|=1u<<6;
    }
    rx_by_dma=on;
}
static int rx_ready(void){ return rx_by_dma?rx_at!=(sizeof rx_ring-R(0x4002000C))%sizeof rx_ring:(int)(USART2(0x1C)>>5&1u); }
static char rx_take(void){
    if(!rx_by_dma)return (char)USART2(0x24);
    const char c=(char)rx_ring[rx_at]; rx_at=(rx_at+1)%sizeof rx_ring; return c;
}
static char tx[512];
static unsigned tx_in,tx_out,boot_match;
static void poll(void){
    static const char word[]="md-boot";
    if(USART2(0x1C)&0xFu)USART2(0x20)=0xFu; /* overrun, noise, framing, parity */
    while(rx_ready()){
        const char c=rx_take();
        boot_match=c==word[boot_match]?boot_match+1:c==word[0]?1:0;
        if(boot_match==sizeof word-1)enter_rom();
        command(c);
    }
    while(tx_out!=tx_in&&(USART2(0x1C)&(1u<<7))){ USART2(0x28)=(uint8_t)tx[tx_out]; tx_out=(tx_out+1)%sizeof tx; }
    PANEL_BACKGROUND();
}
static void wait(uint32_t t){ const uint32_t s=ms(); while(ms()-s<t)poll(); }
static void put(char c){ const unsigned n=(tx_in+1)%sizeof tx; while(n==tx_out)poll(); tx[tx_in]=c; tx_in=n; }
static void text(const char* s){ while(*s)put(*s++); }
static void number(uint32_t v){ char b[10]; int n=0; do b[n++]=(char)('0'+v%10); while(v/=10); while(n)put(b[--n]); }
__attribute__((unused)) static void hex(uint32_t v){ text("0x"); for(int i=4;i>=0;i-=4)put("0123456789abcdef"[(v>>i)&15]); }
static void volts(const char* name,uint32_t mv){
    text(name); number(mv/1000); put('.'); number(mv/100%10); number(mv/10%10); text(" V  ");
}
static void new_line(void){ text("\r\n"); }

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
__attribute__((unused)) static int cc_read(uint8_t reg){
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

/* ---- Power check ---- */
static uint32_t vdda_mv,vbus_mv,seed_mv;
static int power_ok(void){
    const uint32_t vref=adc(13),cal=*(volatile uint16_t*)0x1FFF75AA;
    vdda_mv=vref?3000u*cal/vref:0;
    vbus_mv=adc(1)*vdda_mv/4095*43/10; seed_mv=adc(4)*vdda_mv/4095*2;
    return vbus_mv>=4400&&vbus_mv<=5400&&seed_mv>=3000&&seed_mv<=3600&&(GPIO(5,IDR)&1);
}

/* ---- LEDs: TIM1_CH1 on PA8, 80 ticks per 1.25 us bit, GRB ---- */
static uint8_t pixels[LEDS*3];
/* An interrupt between two bits would spoil the LED data. */
#ifdef PANEL_TIMER
#define TIMER_OFF() __asm volatile("cpsid i")
#define TIMER_ON() __asm volatile("cpsie i")
static void PANEL_TIMER(void);
#else
#define TIMER_OFF()
#define TIMER_ON()
#endif
static void next_bit(uint32_t high){ TIM1(0x34)=high; TIM1(0x10)=0; while(!(TIM1(0x10)&1)){} }
static void show(void){
    TIMER_OFF();
    TIM1(0x34)=0; TIM1(0x14)=1; TIM1(0x10)=0; TIM1(0x00)|=1;
    next_bit(0);
    for(unsigned i=0;i<sizeof pixels;++i)
        for(unsigned v=pixels[i],b=0;b<8;++b,v<<=1)next_bit(v&0x80?58:19); /* 0.91 / 0.30 us high */
    next_bit(0); next_bit(0);
    TIM1(0x00)&=~1u;
    TIMER_ON();
    wait(2); /* latch: at least 200 us low */
}
static void clock_init(void){
    FLASH_ACR=(FLASH_ACR&~7u)|2u|(1u<<8)|(1u<<9); while((FLASH_ACR&7u)!=2u){}
    RCC_PLLCFGR=2u|(8u<<8)|(1u<<28)|(1u<<29);   /* HSI16 x8 /2 = 64 MHz */
    RCC_CR|=1u<<24; while(!(RCC_CR&(1u<<25))){}
    RCC_CFGR=(RCC_CFGR&~7u)|2u; while((RCC_CFGR&0x38u)!=0x10u){}
}

/* Common start: clocks, pins, 2 s update window, then ADC, I2C and LED timer. */
static void panel_start(void){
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
/* Survives a reset like BOOT_WORD: where the program stopped. */
#define FAULT_WORD R(0x2001FFF4)
#define FAULT_PC   R(0x2001FFF8)
#define FAULT_MAGIC 0xFA17C0DEu
#ifdef PANEL_RESTARTS
__attribute__((used)) static void fault_at(const uint32_t* frame){ FAULT_PC=frame[6]; FAULT_WORD=FAULT_MAGIC; system_reset(); }
__attribute__((naked)) static void Fault(void){ __asm volatile("mrs r0, msp\n ldr r1, =fault_at\n bx r1"); }
#else
static void Fault(void){ for(;;){} }
#endif
/* A flash write cut off by power loss can read back as a double ECC error, which
 * raises NMI. Clear it and go on; the settings store rejects the bad record. */
static void Nmi(void){ if(R(0x40022018)>>31)R(0x40022018)=1u<<31; else for(;;){} }
__attribute__((section(".isr"),used)) static const void* const vectors[48]={
    _estack,(const void*)Reset_Handler,(const void*)Nmi,(const void*)Fault,
#ifdef PANEL_TIMER
    [16+17]=(const void*)PANEL_TIMER, /* TIM6 */
#endif
};
