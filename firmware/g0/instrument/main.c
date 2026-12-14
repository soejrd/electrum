/* Panel of the instrument: reports the held buttons to the Seed and shows the screen
 * and lights that the Seed asks for. No musical state lives here. See README.md. */
int main(void);
static void background(void);
#define PANEL_BACKGROUND() background()
#include "../common/panel.h"
#include "../common/matrix.h"
#include "../common/oled.h"
#include "../common/store.h"
#include "../common/link.h"
#include "../../../simulator/display/source.h"

static void background(void){ oled_service(); }

/* ---- From the Seed ---- */
static uint8_t lights[LINK_LIGHT_BYTES],screen[LINK_SCREEN_BYTES];
static uint32_t heard_at,packets,damaged; static int redraw=1,connected;
static void command(char c){
    static uint8_t body[LINK_SCREEN_BYTES],type,check; static unsigned at,length; /* at: 0 idle, 1 type, 2.. payload */
    const uint8_t b=(uint8_t)c;
    if(at==0){ if(b==LINK_START)at=1; return; }
    if(at==1){
        type=b; length=b==LINK_LIGHTS?LINK_LIGHT_BYTES:b==LINK_SCREEN?LINK_SCREEN_BYTES:0;
        check=link_check(0,b); at=length?2:b==LINK_START; return;
    }
    if(at<2+length){ body[at-2]=b; check=link_check(check,b); ++at; return; }
    at=0;
    if(b!=check){ ++damaged; return; }
    ++packets; heard_at=ms(); if(!connected){ connected=1; redraw=1; }
    uint8_t* to=type==LINK_LIGHTS?lights:screen;
    for(unsigned i=0;i<length;++i)if(to[i]!=body[i]){ to[i]=body[i]; if(type==LINK_SCREEN)redraw=1; }
}

/* ---- Buttons ---- */
static uint64_t held; static uint32_t told_at,touched_at; static unsigned presses; static int again;
static void tell(void){
    uint8_t sum=0; text("!h");
    for(int i=44;i>=0;i-=4){ const char c="0123456789ABCDEF"[(unsigned)(held>>i)&15]; sum=link_check(sum,(uint8_t)c); put(c); }
    put("0123456789ABCDEF"[sum>>4]); put("0123456789ABCDEF"[sum&15]); put('\n'); told_at=ms();
}
static void scan(void){
    static uint16_t stable[5],last[5]; uint64_t now=0;
    for(unsigned r=0;r<5;++r){
        const uint16_t v=matrix_row(r);
        if(v==last[r])stable[r]=v;
        last[r]=v;
        for(unsigned c=0;c<9;++c)if(stable[r]>>c&1){ const unsigned sw=wiring[r][c]; if(sw&&sw<45)now|=(uint64_t)1<<sw; }
    }
    if(now!=held){ if(now&~held){ ++presses; touched_at=ms(); } held=now; tell(); again=1; }
    else if(again){ again=0; tell(); }
}

/* ---- Lights: emitted red, green, blue in percent per enum light ---- */
static const uint8_t light_level[10]={2,4,6,9,12,16,21,27,33,40}; /* of 255; 40 is the hard limit */
static const uint8_t colour[LIGHTS][3]={{0,0,0},{70,15,0},{0,52,48},{0,52,48},{80,0,0},{55,34,0},{9,5,0},{45,28,0}};
static unsigned brightness=4;
static void output(int on){
    static unsigned phase; static const uint8_t threshold[4]={0,2,1,3};
    phase=(phase+1)&3;
    const unsigned level=on&&connected?light_level[brightness]:0;
    for(unsigned i=0;i<LEDS;++i){
        const uint8_t* c=colour[lights[i]<LIGHTS?lights[i]:0]; static const uint8_t grb[3]={1,0,2};
        for(unsigned k=0;k<3;++k){
            unsigned q=c[grb[k]]*level*4u/100u; if(level&&c[grb[k]]&&!q)q=1; /* quarter steps, dithered over four frames */
            pixels[3*i+k]=(uint8_t)((q>>2)+((q&3)>threshold[phase]));
        }
    }
    show();
}

int main(void){
    panel_start(); dim_run_led(); /* waits 2 s for an update request, reading plainly */
    matrix_start();
    new_line(); text("MD instrument panel"); new_line();
    unsigned contrast=5,inverted=0,sleep_minutes=0; /* as set on the diagnosis Settings screen */
    Record r;
    if(store_load(&r)){
        static const uint8_t minutes[4]={0,1,5,15};
        if(r.byte[1]<10)contrast=r.byte[1]+1u;
        inverted=r.byte[2]&1u; sleep_minutes=minutes[r.byte[2]>>1&3u]; if(r.byte[3]<10)brightness=r.byte[3];
    }
    oled_look(contrast,(int)inverted,0); oled_start();
    static uint8_t frame_buffer[1024];
    uint32_t frame=ms(),drawn=frame,checked=frame,beat=frame,reported=frame,slowest=0,shown=0,listening=frame;
    int on=power_ok(),bad=0,asleep=0;
    rx_dma(1); touched_at=ms();
    for(;;){
        poll();
        const uint32_t t=ms();
        if(connected&&t-heard_at>1500){ connected=0; redraw=1; }
        /* Silence: also listen without DMA, so that an update request always gets through. */
        if(!connected&&t-listening>3000){ listening=t; rx_dma(!rx_by_dma); }
        if(t-drawn>=(redraw?16u:33u)&&!asleep&&oled_ready()){ /* dials move by themselves */
            drawn=t; redraw=0;
            screen[1]=(uint8_t)connected; screen[87]=(uint8_t)t; screen[88]=(uint8_t)(t>>8); screen[89]=(uint8_t)(t>>16);
            if(!screen[0]){ screen[0]=6; screen[2]=1; screen[6]=screen[7]=screen[39]=255; }
            if(md_source_render(screen,frame_buffer)>=0){ oled_show(frame_buffer); ++shown; }
            if(ms()-t>slowest)slowest=ms()-t;
        }
        if(t-frame<4)continue;
        frame=t;
        scan();
        if(ms()-told_at>=250)tell();
        if(t-checked>=100){ checked=t; bad=power_ok()?0:bad+1; on=bad<2; } /* two bad readings blank the LEDs */
        const int rest=sleep_minutes&&ms()-touched_at>=sleep_minutes*60000u;
        if(rest!=asleep){ asleep=rest; redraw=1; oled_look(contrast,(int)inverted,asleep); } /* the waking press counts */
        output(on);
        if(t-beat>=500){ beat=t; oled_check(); }
        if(t-reported>=10000){
            volts("USB in ",vbus_mv); volts("Seed 3V3 ",seed_mv); text(on?"power ok":"POWER CHECK FAILED, LEDs off"); new_line();
            text("link "); number(packets); text(" packets, "); number(damaged); text(" damaged  presses "); number(presses);
            text("  frames "); number(shown); text("  slowest draw "); number(slowest); text(" ms  bus errors "); number(oled_errors); new_line();
            packets=damaged=presses=shown=slowest=0; reported=t;
        }
    }
}
