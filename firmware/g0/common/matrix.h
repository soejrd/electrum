#pragma once
/* Button matrix and status light. Include after panel.h. */
/* Switch designator at each row/column of the fabricated matrix (optimised
 * assignment, docs/hardware/routing-optimization.md, confirmed by pressing all
 * buttons). 101-108 are the push contacts of encoders 1-8, 0 is spare. */
static const uint8_t wiring[5][9]={
    {1,2,3,4,6,5,7,8,9},{17,18,19,33,13,23,14,34,22},{44,107,108,43,26,27,16,105,106},
    {35,21,20,36,12,32,10,37,11},{0,103,104,42,24,25,15,101,102}};
static const uint8_t row_pin[5]={0,3,4,5,9};
static void settle(void){ for(volatile unsigned i=0;i<60;++i){} } /* roughly 10 us */
static void matrix_start(void){
    RCC_IOPENR|=(1u<<2)|(1u<<3); (void)RCC_IOPENR;
    for(unsigned r=0;r<5;++r){ GPIO(2,BSRR)=1u<<(row_pin[r]+16); mode(2,row_pin[r],0); }
    for(unsigned c=0;c<10;++c)if(c!=7)mode(3,c,0);
}
/* Columns pressed in one row; take a level that is the same in two scans. */
static uint16_t matrix_row(unsigned r){
    mode(2,row_pin[r],1); settle();            /* drive this row low */
    const uint32_t in=~GPIO(3,IDR);
    mode(2,row_pin[r],0); settle();            /* release it */
    return (uint16_t)((in&0x7Fu)|((in>>1)&0x180u)); /* PD0-6, PD8, PD9 */
}
/* PANEL RUN at a tenth, steady: TIM15_CH1 on PB14, 1 kHz. */
static void dim_run_led(void){
    RCC_APBENR2|=1u<<16; (void)RCC_APBENR2;
    TIM15(0x28)=63; TIM15(0x2C)=999; TIM15(0x34)=100;                 /* 1 MHz, 1000 us, on for 100 */
    TIM15(0x18)=(6u<<4)|(1u<<3); TIM15(0x20)=1; TIM15(0x44)=1u<<15;
    TIM15(0x14)=1; TIM15(0x00)=1;
    alternate(1,14,5,0);
}
