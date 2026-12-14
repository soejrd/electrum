#pragma once
/* Small settings store in the last 2 KB page of flash bank 1, which link.ld keeps
 * free and the Seed flasher never erases. Records of 8 bytes are appended, so the
 * page is erased only once per 256 saves. Include after panel.h. */
#define STORE_PAGE 63u
#define STORE_AT(i) (0x08000000u+STORE_PAGE*2048u+8u*(i))
#define FLASH_KEYR R(0x40022008)
#define FLASH_SR   R(0x40022010)
#define FLASH_CR   R(0x40022014)
typedef union{ uint32_t word[2]; uint8_t byte[8]; } Record; /* byte 0 tag, byte 7 checksum */
enum { STORE_TAG=0x5D };
static uint8_t store_sum(const Record* r){ uint8_t s=0xA7; for(unsigned i=0;i<7;++i)s=(uint8_t)(s*31u+r->byte[i]); return s; }
static Record store_read(unsigned i){ Record r; r.word[0]=R(STORE_AT(i)); r.word[1]=R(STORE_AT(i)+4); return r; }
static int store_load(Record* out){
    for(unsigned i=256;i--;){
        const Record r=store_read(i);
        if(r.byte[0]==STORE_TAG&&r.byte[7]==store_sum(&r)){ *out=r; return 1; }
    }
    return 0;
}
static int store_wait(void){
    const uint32_t start=ms(); while(FLASH_SR&(7u<<16))if(ms()-start>200)return 0;
    const int ok=!(FLASH_SR&0x3FAu); FLASH_SR=0x3FBu; return ok;
}
/* Stalls the CPU for about 0.1 ms, or about 25 ms when the page must be erased. */
__attribute__((unused)) static int store_save(Record r){
    r.byte[0]=STORE_TAG; r.byte[7]=store_sum(&r);
    unsigned slot=0;
    for(;slot<256;++slot){ const Record old=store_read(slot); if((old.word[0]&old.word[1])==0xFFFFFFFFu)break; }
    FLASH_SR=0x3FBu;
    if(FLASH_CR>>31){ FLASH_KEYR=0x45670123u; FLASH_KEYR=0xCDEF89ABu; }
    int ok=store_wait();
    if(ok&&slot==256){ FLASH_CR=(1u<<1)|(STORE_PAGE<<3); FLASH_CR|=1u<<16; ok=store_wait(); slot=0; }
    if(ok){ FLASH_CR=1; R(STORE_AT(slot))=r.word[0]; R(STORE_AT(slot)+4)=r.word[1]; ok=store_wait(); }
    FLASH_CR=1u<<31;
    const Record back=store_read(slot);
    return ok&&back.word[0]==r.word[0]&&back.word[1]==r.word[1];
}
