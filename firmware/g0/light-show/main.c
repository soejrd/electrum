/* Light show and button test for the panel: five effects, every button reacts.
 * Positions and the LED chain order come from the PCB placement; see README.md. */
int main(void);
#include "../common/panel.h"
#include <math.h>

/* ---- Panel geometry, mm (x right, y up, origin at the board centre) ---- */
static const struct{float x,y;} led_at[LEDS]={
    {-105,-31},{-92,-31},{-79,-31},{-67,-31},{-54,-31},{-41,-31},{-28,-31},{-15,-31},
    {-3,-31},{10,-31},{23,-31},{36,-31},{49,-31},{61,-31},{74,-31},{87,-31},
    {92,0},{89,0},{85,0},{82,0},{74,0},{61,0},{49,0},{36,0},{23,0},{-14,43}};
typedef struct{uint8_t sw;int8_t x,y;} Key;
static const Key keys[36]={
    {1,-105,-39},{2,-92,-39},{3,-79,-39},{4,-67,-39},{5,-54,-39},{6,-41,-39},{7,-28,-39},{8,-15,-39},
    {9,-3,-39},{10,10,-39},{11,23,-39},{12,36,-39},{13,49,-39},{14,61,-39},{15,74,-39},{16,87,-39},
    {17,-105,-8},{18,-92,-8},{19,-79,-8},{20,-67,-8},{21,-54,-8},
    {22,23,-8},{23,36,-8},{24,49,-8},{25,61,-8},{26,74,-8},{27,87,-8},
    {32,-28,-19},{33,-15,-19},{34,-3,-19},{35,-28,-6},{36,-15,-6},{37,-3,-6},
    {42,-14,27},{43,-14,17},{44,-14,36}};

/* Switch designator at each row/column; 0 = encoder push or spare (not fitted).
 * The repo holds two matrix wirings (docs/hardware/routing-optimization.md) and
 * does not say which was fabricated. A press where one wiring has no button
 * selects the other. */
static const uint8_t wiring[2][5][9]={
    {{1,2,3,4,6,5,7,8,9},{17,18,19,33,13,23,14,34,22},{44,0,0,43,26,27,16,0,0},{35,21,20,36,12,32,10,37,11},{0,0,0,42,24,25,15,0,0}},
    {{1,2,3,4,5,6,7,8,9},{10,11,12,13,14,15,16,17,18},{19,20,21,22,23,24,25,26,27},{32,33,34,35,36,43,42,44,0},{0,0,0,0,0,0,0,0,37}}};
static unsigned wired;
static uint8_t seen[45],seen_count;

static float now_f;             /* seconds, effect time */
static float speed=1,hue_shift,level=12;
enum { LEVEL_LIMIT=40, MODES=5 };
static unsigned mode_now;
static int dark;
static const char* const mode_name[MODES]={"rainbow flow","pond","aurora","step sequencer","catch the light"};

/* ---- Colour: linear wheel, so every hue draws the same current ---- */
typedef struct{float r,g,b;} Colour;
static Colour canvas[LEDS];
static float wrap(float v){ return v-floorf(v); }
static Colour wheel(float h){
    h=wrap(h+hue_shift)*3; const float f=h-(int)h;
    return h<1?(Colour){1-f,f,0}:h<2?(Colour){0,1-f,f}:(Colour){f,0,1-f};
}
static void add(unsigned i,Colour c,float k){ canvas[i].r+=c.r*k; canvas[i].g+=c.g*k; canvas[i].b+=c.b*k; }
static float wave(float turns){ /* smooth 0..1 */
    const float t=wrap(turns),u=t<.5f?2*t:2-2*t; return u*u*(3-2*u);
}
static uint32_t seed_random=0x4D443031u;
static float random01(void){ seed_random^=seed_random<<13; seed_random^=seed_random>>17; seed_random^=seed_random<<5; return (float)(seed_random&0xFFFFu)/65536.f; }

/* ---- Ripples: every button press throws one across the whole panel ---- */
static struct{float x,y,hue;uint32_t start;int on;} ripples[6];
static unsigned ripple_next;
static void ripple(float x,float y,float hue){
    ripples[ripple_next].x=x; ripples[ripple_next].y=y; ripples[ripple_next].hue=hue;
    ripples[ripple_next].start=ms(); ripples[ripple_next].on=1; ripple_next=(ripple_next+1)%6;
}
static void draw_ripples(float strength){
    for(unsigned k=0;k<6;++k){
        if(!ripples[k].on)continue;
        const float t=(float)(ms()-ripples[k].start)/1500.f;
        if(t>=1){ ripples[k].on=0; continue; }
        const float radius=t*230;
        const Colour c=wheel(ripples[k].hue+t*.25f);
        for(unsigned i=0;i<LEDS;++i){
            const float dx=led_at[i].x-ripples[k].x,dy=led_at[i].y-ripples[k].y;
            const float off=fabsf(sqrtf(dx*dx+dy*dy)-radius)/22;
            if(off<1)add(i,c,(1-off)*(1-t)*strength);
        }
    }
}

/* ---- Effects ---- */
static uint16_t steps=0x9249;
static unsigned play_step; static uint32_t play_time; static float hit[6];
static unsigned dot; static int dot_dir=1; static uint32_t dot_time; static float dot_ms=190,miss; static unsigned score;

static void draw_flow(void){
    for(unsigned i=0;i<LEDS;++i)
        add(i,wheel(led_at[i].x/170+led_at[i].y/120-now_f*.16f),.45f+.35f*wave(led_at[i].x/90-now_f*.35f));
    draw_ripples(1.2f);
}
static void draw_pond(void){
    static float drop=2;
    for(unsigned i=0;i<LEDS;++i)add(i,wheel(.62f),.16f+.12f*wave(now_f*.2f+(float)i*.37f));
    if(now_f>drop||drop>now_f+6){ drop=now_f+1.5f+random01()*2.5f; ripple(random01()*200-105,random01()*70-35,.45f+random01()*.35f); }
    draw_ripples(1.3f);
}
static void draw_aurora(void){
    for(unsigned i=0;i<LEDS;++i){
        const float a=wave(led_at[i].x/150+now_f*.07f),b=wave(led_at[i].x/62-now_f*.11f+led_at[i].y/100);
        add(i,wheel(.33f+.45f*a),.15f+.75f*b*(.4f+.6f*a));
    }
    draw_ripples(1);
}
static void draw_sequencer(uint32_t t){
    if(t-play_time>=115u){ /* sixteenths at 130 BPM */
        play_time=t-play_time>400u?t:play_time+115u; play_step=(play_step+1)%16;
        if(steps>>play_step&1)hit[play_step%6]=1;
    }
    for(unsigned i=0;i<16;++i){
        const int on=steps>>i&1;
        if(on)add(i,wheel((float)i/16),.5f);
        if(i==play_step){ if(on)add(i,(Colour){1,1,1},.7f); else add(i,wheel(.6f),.25f); }
    }
    for(unsigned k=0;k<4;++k)add(19-k,wheel(.08f),play_step/4==k?.6f:.08f); /* beat 1-4, left to right */
    for(unsigned k=0;k<6;++k){ add(20+k,wheel((float)k/6),hit[k]); hit[k]*=.9f; }
    draw_ripples(.6f);
}
static void draw_catch(uint32_t t){
    if(t-dot_time>=(uint32_t)dot_ms){
        dot_time=t; dot=(unsigned)((int)dot+dot_dir); if(dot==0||dot==15)dot_dir=-dot_dir;
    }
    for(unsigned i=0;i<16;++i){ const unsigned d=i>dot?i-dot:dot-i; if(d<3)add(i,wheel((float)score*.09f),d?.18f/(float)d:1); }
    for(unsigned k=0;k<9;++k)if(k<score)add(24-k,wheel((float)k/9),.5f); /* score, left to right */
    if(miss>.02f){ for(unsigned i=0;i<LEDS;++i)add(i,(Colour){1,0,0},miss); miss*=.9f; }
    draw_ripples(1);
}

/* ---- Buttons ---- */
static void change_mode(int by){
    mode_now=(mode_now+MODES+(unsigned)by)%MODES; score=0; dot_ms=190; miss=0;
    for(unsigned k=0;k<6;++k)ripples[k].on=0;
    ripple(by>0?-110:100,-20,(float)mode_now/MODES);
    text("effect: "); text(mode_name[mode_now]); new_line();
}
static void pressed(unsigned row,unsigned column){
    unsigned sw=wiring[wired][row][column];
    if(!sw&&wiring[wired^1][row][column]){
        wired^=1; sw=wiring[wired][row][column]; seen_count=0;
        for(unsigned i=0;i<45;++i)seen[i]=0;
        text(wired?"matrix wiring: original":"matrix wiring: optimised"); new_line();
    }
    const Key* key=0;
    for(unsigned i=0;i<36;++i)if(keys[i].sw==sw)key=&keys[i];
    if(sw&&sw<45&&!seen[sw]){ seen[sw]=1; ++seen_count; }
    text("SW"); number(sw); text(" row "); number(row+1); text(" col "); number(column+1);
    text("  tested "); number(seen_count); text("/36"); new_line();
    if(!key)return;
    if(dark&&sw!=37){ dark=0; }
    switch(sw){
        case 32: change_mode(-1); return;
        case 34: change_mode(1); return;
        case 36: level=level*1.35f>LEVEL_LIMIT?LEVEL_LIMIT:level*1.35f; return;
        case 33: level=level/1.35f<3?3:level/1.35f; return;
        case 35: for(unsigned k=0;k<5;++k)ripple((float)k*50-100,k&1?30:-35,(float)k/5); return;
        case 37: dark=!dark; return;
        case 42: speed=speed==0?1:speed==1?3:0; break;
        case 43: hue_shift=wrap(hue_shift+5/6.f); break;
        case 44: hue_shift=wrap(hue_shift+1/6.f); break;
        default: break;
    }
    if(sw<=16&&mode_now==3)steps^=(uint16_t)(1u<<(sw-1));
    if(sw<=16&&mode_now==4){
        if(sw-1==dot){
            if(++score>9){ score=0; for(unsigned k=0;k<5;++k)ripple((float)k*50-100,0,(float)k/5); text("catch: you won!"); new_line(); }
            dot_ms=dot_ms*.88f<45?45:dot_ms*.88f;
        }else{ score=0; dot_ms=190; miss=.8f; return; }
    }
    ripple(key->x,key->y,mode_now==0?random01():(float)(sw%12)/12);
}
static const uint8_t row_pin[5]={0,3,4,5,9};
static void settle(void){ for(volatile unsigned i=0;i<60;++i){} } /* roughly 10 us */
static void scan(void){
    static uint16_t stable[5],last[5];
    for(unsigned r=0;r<5;++r){
        mode(2,row_pin[r],1); settle();            /* drive this row low */
        const uint32_t in=~GPIO(3,IDR);
        mode(2,row_pin[r],0); settle();            /* release it */
        const uint16_t v=(uint16_t)((in&0x7Fu)|((in>>1)&0x180u)); /* PD0-6, PD8, PD9 */
        if(v==last[r]){                            /* same in two scans: debounced */
            const uint16_t down=v&(uint16_t)~stable[r]; stable[r]=v;
            for(unsigned c=0;c<9;++c)if(down>>c&1)pressed(r,c);
        }
        last[r]=v;
    }
}

/* ---- Output: square-law fades, quarter-step dither over four frames ---- */
static void output(int on){
    static unsigned phase; static const uint8_t threshold[4]={0,2,1,3};
    phase=(phase+1)&3;
    for(unsigned i=0;i<LEDS;++i){
        const float in[3]={canvas[i].g,canvas[i].r,canvas[i].b};
        for(unsigned k=0;k<3;++k){
            const float v=in[k]>1?1:in[k];
            const unsigned q=on&&!dark?(unsigned)(v*v*level*4):0;
            pixels[3*i+k]=(uint8_t)((q>>2)+((q&3)>threshold[phase]));
        }
    }
    show();
}
static void command(char c){
    if(c=='+')level=level*1.35f>LEVEL_LIMIT?LEVEL_LIMIT:level*1.35f;
    if(c=='_')level=level/1.35f<3?3:level/1.35f;
    if(c=='0')dark=!dark;
}

int main(void){
    panel_start();
    RCC_IOPENR|=(1u<<2)|(1u<<3); (void)RCC_IOPENR;
    for(unsigned r=0;r<5;++r){ GPIO(2,BSRR)=1u<<(row_pin[r]+16); mode(2,row_pin[r],0); }
    for(unsigned c=0;c<10;++c)if(c!=7)mode(3,c,0);
    new_line(); text("MD panel light show"); new_line();
    uint32_t frame=ms(),drawn=frame,checked=frame,reported=frame-9000u,beat=frame;
    int on=power_ok(),bad=0;
    for(;;){
        poll();
        const uint32_t t=ms();
        if(t-frame<4)continue;
        frame=t;
        scan();
        if(t-drawn>=16){
            now_f+=(float)(t-drawn)*.001f*speed; if(now_f>3600)now_f=0; drawn=t;
            for(unsigned i=0;i<LEDS;++i)canvas[i]=(Colour){0,0,0};
            switch(mode_now){
                case 0: draw_flow(); break;
                case 1: draw_pond(); break;
                case 2: draw_aurora(); break;
                case 3: draw_sequencer(t); break;
                default: draw_catch(t); break;
            }
        }
        if(t-checked>=100){ /* two bad readings in a row blank the LEDs */
            checked=t; bad=power_ok()?0:bad+1; on=bad<2;
        }
        output(on);
        if(t-beat>=500){ beat=t; GPIO(1,BSRR)=(GPIO(1,0x14)>>14)&1?1u<<(14+16):1u<<14; }
        if(t-reported>=10000){
            reported=t;
            volts("USB in ",vbus_mv); volts("panel 3V3 ",vdda_mv); volts("Seed 3V3 ",seed_mv);
            text(on?"power ok":"POWER CHECK FAILED, LEDs off"); text("  effect: "); text(mode_name[mode_now]);
            text("  level "); number((uint32_t)level); text("  buttons "); number(seen_count); text("/36"); new_line();
        }
    }
}
