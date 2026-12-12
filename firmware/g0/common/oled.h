#pragma once
/* SSD1309 128x64 OLED on I2C1 (PB6 SCL, PB7 SDA). Frames go out in the
 * background from poll(); while the CPU is busy the bus simply pauses.
 * Include after panel.h. */
static uint8_t oled_address; static uint32_t oled_errors;
static uint8_t oled_front[1024],oled_packet[135],oled_dirty,oled_page; static unsigned oled_sent; static uint32_t oled_since; static int oled_busy,oled_slow;

static void oled_bus(void){
    I2C1(0x00)=0; (void)I2C1(0x00);
    I2C1(0x10)=oled_slow?0xF0420F13u:0x70320309u; /* 100 or 400 kHz from 64 MHz */
    I2C1(0x00)=1; oled_busy=0;
}
/* Short blocking write for start-up; count 0 only asks whether the address answers. */
static int oled_write(uint8_t address,const uint8_t* data,unsigned count){
    I2C1(0x1C)=0x3F38u;
    I2C1(0x04)=((uint32_t)address<<1)|(count<<16)|(1u<<25)|(1u<<13);
    const uint32_t start=ms(); unsigned n=0;
    for(;;){
        const uint32_t s=I2C1(0x18);
        if(s&(1u<<5)){ I2C1(0x1C)=0x3F38u; return !(s&(1u<<4))&&n==count; }
        if((s&(1u<<1))&&n<count)I2C1(0x28)=data[n++];
        if((s&0x300u)||ms()-start>20){ oled_bus(); return 0; }
    }
}
static void oled_find(void){
    static const uint8_t setup[]={0x00, /* control byte: commands follow */
        0xFD,0x12, 0xAE, 0xD5,0xA0, 0xA8,0x3F, 0xD3,0x00, 0x40, 0x20,0x02, 0xA1, 0xC8,
        0xDA,0x12, 0x81,0x40, 0xD9,0xD3, 0xDB,0x20, 0x2E, 0xA4, 0xA6, 0xAF};
    oled_bus();
    for(uint8_t a=0x3C;a<=0x3D;++a)
        if(oled_write(a,0,0)&&oled_write(a,setup,sizeof setup)){ oled_address=a; oled_dirty=0xFF; return; }
}
static void oled_start(void){
    RCC_APBENR1|=1u<<21; (void)RCC_APBENR1;
    GPIO(1,PUPDR)=(GPIO(1,PUPDR)&~(15u<<12))|(5u<<12); /* weak pull-ups beside the module's own */
    mode(1,6,0); mode(1,7,0); wait(2);
    const uint32_t lines=GPIO(1,IDR)>>6&3;
    alternate(1,6,6,1); alternate(1,7,6,1);
    oled_find();
    if(oled_address){ text("display found at "); hex(oled_address); }
    else{ text("display: no answer at 0x3c or 0x3d, SCL "); text(lines&1?"high":"LOW"); text(", SDA "); text(lines&2?"high":"LOW"); }
    new_line();
}
/* Call now and then: looks again for a display that is missing or was lost. */
static void oled_check(void){
    if(oled_address)return;
    oled_find();
    if(oled_address){ text("display found at "); hex(oled_address); new_line(); }
}
static void oled_lost(void){
    ++oled_errors; if(oled_errors>=3)oled_slow=1;
    oled_bus(); oled_address=0;
}
static int oled_ready(void){ return oled_address&&!oled_dirty&&!oled_busy; }
static void oled_show(const uint8_t* image){
    for(unsigned p=0;p<8;++p)for(unsigned x=0;x<128;++x)
        if(oled_front[p*128+x]!=image[p*128+x]){ oled_front[p*128+x]=image[p*128+x]; oled_dirty|=(uint8_t)(1u<<p); }
}
static void oled_service(void){
    if(!oled_address)return;
    if(oled_busy){
        const uint32_t s=I2C1(0x18);
        if((s&0x310u)||ms()-oled_since>100){ oled_lost(); return; }
        if((s&(1u<<1))&&oled_sent<sizeof oled_packet)I2C1(0x28)=oled_packet[oled_sent++];
        if(s&(1u<<5)){ I2C1(0x1C)=1u<<5; oled_busy=0; oled_dirty&=(uint8_t)~(1u<<oled_page); }
        return;
    }
    if(!oled_dirty)return;
    while(!(oled_dirty>>oled_page&1))oled_page=(oled_page+1)&7;
    const uint8_t head[7]={0x80,(uint8_t)(0xB0|oled_page),0x80,0x00,0x80,0x10,0x40}; /* page, column 0, then data */
    for(unsigned i=0;i<7;++i)oled_packet[i]=head[i];
    for(unsigned i=0;i<128;++i)oled_packet[7+i]=oled_front[oled_page*128+i];
    oled_sent=0; oled_since=ms(); oled_busy=1;
    I2C1(0x1C)=0x3F38u;
    I2C1(0x04)=((uint32_t)oled_address<<1)|(sizeof oled_packet<<16)|(1u<<25)|(1u<<13);
}
