/* Panel diagnosis: buttons, power, lights, knobs and display on the OLED, the
 * emulator's own pages, and five light effects. See README.md. */
int main(void);
static void background(void);
#define PANEL_BACKGROUND() background()
#include "../common/panel.h"
#include "../common/oled.h"
#include "../common/store.h"
#include "screens.h"
#include <math.h>

/* Switch designator at each row/column of the fabricated matrix (optimised
 * assignment, docs/hardware/routing-optimization.md, confirmed by pressing all
 * buttons). 101-108 are the push contacts of encoders 1-8, 0 is spare. */
static const uint8_t wiring[5][9]={
    {1,2,3,4,6,5,7,8,9},{17,18,19,33,13,23,14,34,22},{44,107,108,43,26,27,16,105,106},
    {35,21,20,36,12,32,10,37,11},{0,103,104,42,24,25,15,101,102}};
static struct diag diag;
/* Screens redraw at once (at most every 16 ms) when an input or the playing step
 * changes them, and otherwise at the pace of what moves on them by itself. */
static const uint8_t redraw_ms[SCREENS]={33,100,20,33,100,25,100,100}; /* in screen order; unchanged frames send nothing */
static int redraw=1;
static struct{uint32_t scan_gap,presses,delay,worst;} measured; /* longest gap in cycles; press to finished frame in ms */
static uint32_t input_at; static int input_wait; /* 1 pressed, 2 its frame is on the way */
static uint8_t frame_buffer[1024];

static float now_f;             /* seconds, effect time */
static const uint8_t light_level[10]={2,4,6,9,12,16,21,27,33,40}; /* of 255; 40 is the hard limit */
static const float speed_of[4]={0,.4f,1,2.5f};
static int dark;

/* ---- Colour schemes ----
 * Emitted light of 3 or 4 colours per scheme, in the order they follow each other.
 * Each adds up to about 100, so every colour draws a similar current. */
typedef struct{float r,g,b;} Colour;
static Colour canvas[LEDS];
static const struct{uint8_t count,rgb[4][3];} scheme[SCHEMES]={
    {3,{{82,18,0},{62,38,0},{0,52,48}}},              /* citrus: orange, yellow, cyan */
    {3,{{95,5,0},{82,18,0},{70,30,0}}},               /* ember: red, orange, amber */
    {3,{{72,28,0},{50,20,0},{74,30,4}}},              /* amber: one colour, like the emulator */
    {3,{{0,52,48},{0,25,75},{0,65,35}}},              /* lagoon: cyan, blue, teal */
    {3,{{0,45,55},{28,36,36},{0,30,70}}},             /* ice: cyan, white, light blue */
    {3,{{80,20,0},{75,4,21},{42,0,58}}},              /* dusk: orange, pink, violet */
    {3,{{0,75,25},{45,50,5},{0,52,48}}},              /* mint: green, lime, cyan */
    {3,{{100,0,0},{0,100,0},{0,0,100}}}};             /* rainbow */
static Colour palette[4]; static unsigned palette_count=3;
static int rainbow;
static void use_scheme(unsigned n){ /* output() squares, so store square roots */
    palette_count=scheme[n].count; rainbow=n==SCHEMES-1;
    for(unsigned i=0;i<palette_count;++i)
        palette[i]=(Colour){sqrtf(scheme[n].rgb[i][0]*.01f),sqrtf(scheme[n].rgb[i][1]*.01f),sqrtf(scheme[n].rgb[i][2]*.01f)};
}
static float wrap(float v){ return v-floorf(v); }
/* Position 0..1 round the scheme. Colours hold for a while and cross over quickly
 * with a small dip, which keeps yellow to cyan from turning into pale green. */
static Colour wheel(float h){
    h=wrap(h)*(float)palette_count; const unsigned a=(unsigned)h%palette_count,b=(a+1)%palette_count;
    float f=h-(float)(unsigned)h,k=1;
    if(!rainbow){ f=f<.3f?0:f>.7f?1:(f-.3f)*2.5f; f=f*f*(3-2*f); k=1-1.6f*f*(1-f); }
    const Colour p=palette[a],q=palette[b];
    return (Colour){(p.r+(q.r-p.r)*f)*k,(p.g+(q.g-p.g)*f)*k,(p.b+(q.b-p.b)*f)*k};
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
        add(i,wheel(led_at[i].x/260+led_at[i].y/200-now_f*.07f),.45f+.35f*wave(led_at[i].x/90-now_f*.35f));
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
        if(on)add(i,wheel(i/4&1?.34f:0),.5f);
        if(i==play_step){ if(on){ canvas[i]=(Colour){0,0,0}; add(i,wheel(.67f),1); } else add(i,wheel(.67f),.3f); }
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

/* ---- Light patterns and the beat lights ---- */
static void glow(float at,Colour c,float k,float tail){ /* soft dot on the LED chain, tail behind it */
    for(unsigned i=0;i<LEDS;++i){
        float d=at-(float)i; if(d<0)d=-d*tail; /* ahead: one LED at most */
        if(d<tail)add(i,c,(1-d/tail)*k);
    }
}
static void draw_pattern(unsigned n){ /* 1..8 */
    const float p=now_f*8.667f; /* sixteenth notes at 130 BPM */
    const unsigned step=(unsigned)p; const float part=p-(float)step;
    static unsigned last; static float spark[LEDS]; static uint8_t spark_hue[LEDS];
    const int fresh=step!=last; last=step;
    switch(n){
        case 1: { /* chase: along the steps, a new colour each round */
            const float at=wrap(p/20)*20-1;
            for(unsigned i=0;i<16;++i){ const float d=at-(float)i; if(d>-1&&d<5)add(i,wheel((float)(step/20)/3),d<0?1+d:1-d/5); }
            for(unsigned i=16;i<LEDS;++i)add(i,wheel((float)(step/20)/3+.34f),.25f);
            break; }
        case 2: { /* cross: two lights bounce through each other */
            const float t=wrap(p/32)*2,at=(t<1?t:2-t)*15;
            for(unsigned i=0;i<16;++i){
                const float a=fabsf(at-(float)i)/2.2f,b=fabsf(15-at-(float)i)/2.2f;
                if(a<1)add(i,wheel(0),1-a);
                if(b<1)add(i,wheel(.67f),1-b);
            }
            for(unsigned i=16;i<LEDS;++i)add(i,wheel(.34f),.5f*wave(p/16));
            break; }
        case 3: /* march: groups of four walk along */
            for(unsigned i=0;i<LEDS;++i)if(((i+64-((step/2)&3))&3)==0)add(i,wheel((float)((step/32)%3)/3+(i>15?.34f:0)),.8f);
            break;
        case 4: { /* stack: lights slide in and pile up at the right */
            unsigned q=(step*2+(part>.5f))%152,full=0; /* 16+15+..+1 places, then a pause */
            while(full<16&&q>=16-full){ q-=16-full; ++full; }
            for(unsigned i=0;i<full;++i)add(15-i,wheel(((15-i)/4)&1?.34f:0),.7f);
            if(full<16)add(q,wheel(.67f),1);
            for(unsigned i=0;i<9;++i)add(24-i,wheel(.67f),i*16<full*9?.5f:.06f);
            break; }
        case 5: /* sparkle */
            if(fresh)for(unsigned k=0;k<2;++k){ const unsigned i=(unsigned)(random01()*LEDS); spark[i]=1; spark_hue[i]=(uint8_t)(random01()*3); }
            for(unsigned i=0;i<LEDS;++i){ add(i,wheel((float)spark_hue[i]/3),spark[i]); add(i,wheel(.67f),.1f); if(speed_of[diag.set[SET_SPEED]]>0)spark[i]*=.95f; }
            break;
        case 6: /* breathe: the whole panel, one colour per breath */
            for(unsigned i=0;i<LEDS;++i)add(i,wheel((float)((step/32)%3)/3),.08f+.8f*wave(p/32));
            break;
        case 7: { /* burst: rings from the middle on every beat */
            const float r=wrap(p/8)*150;
            for(unsigned i=0;i<LEDS;++i){
                const float x=led_at[i].x+9,y=led_at[i].y,d=fabsf(sqrtf(x*x+y*y)-r)/24;
                add(i,wheel(.67f),.08f); if(d<1)add(i,wheel((float)((step/8)%3)/3),(1-d)*(1.1f-r/170));
            }
            break; }
        default: /* orbit: round the whole panel, two opposite each other */
            glow(wrap(p/32)*30-2,wheel(0),1,5); glow(wrap(p/32+.5f)*30-2,wheel(.67f),1,5);
            break;
    }
    draw_ripples(.6f);
}
static volatile uint8_t step_arrived; static uint32_t step_at;
static void draw_beat(uint32_t t){ /* kick and snare steps stay lit, the drums flash top right */
    const unsigned b=diag.beat-1u; static float flash[4]; static const float hue[4]={0,.67f,.34f,.34f};
    if(t-step_at>600){ /* no steps from the Seed: keep the lights going on our own clock */
        diag.sound=0;
        static uint32_t own; const uint32_t length=15000u/diag.bpm;
        if(t-own>=length){ own=t-own>2*length?t:own+length; diag.step=(diag.step+1)&15; step_arrived=1; redraw|=diag.screen==SCREEN_BEATS; }
    }
    if(step_arrived){
        step_arrived=0;
        for(unsigned k=0;k<BEAT_TRACKS;++k){
            const unsigned r=beat_lane(k);
            const float v=(float)beat_hit(b,k,diag.step)/127; if(v>flash[r])flash[r]=v;
        }
    }
    for(unsigned i=0;i<16;++i){
        const int bd=beat_hit(b,BEAT_BD,i)>60||beat_hit(b,BEAT_EFM_BD,i)>60||beat_hit(b,BEAT_PI_BD,i)>60;
        const int sd=beat_hit(b,BEAT_SD,i)>60||beat_hit(b,BEAT_CP,i)>60||beat_hit(b,BEAT_EFM_SD,i)>60||beat_hit(b,BEAT_PI_SD,i)>60;
        if(bd)add(i,wheel(0),.4f); else if(sd)add(i,wheel(.67f),.4f);
        if(i==diag.step)add(i,wheel(bd?0:sd?.67f:.34f),bd||sd?.6f:.3f);
    }
    for(unsigned r=0;r<4;++r){ add(24-r,wheel(hue[r]),flash[r]); flash[r]*=r==2?.8f:.9f; }
    for(unsigned k=0;k<4;++k)add(19-k,wheel(.34f),diag.step/4u==k?.5f:.06f);
    add(25,wheel(0),flash[0]);
    draw_ripples(.6f);
}

/* ---- Encoders (inputs only; safe while none are fitted) ---- */
static const struct{uint8_t port,a,port_b,b;} encoder[9]={
    {2,1,2,2},{0,5,0,6},{0,7,0,9},{0,10,0,11},{0,12,0,15},{1,0,1,1},{1,2,1,3},{1,4,1,5},{2,6,2,7}};
static void read_encoders(void){
    static const int8_t step[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
    static uint8_t state[9]; static int8_t quarter[9]; static int started;
    for(unsigned i=0;i<9;++i){
        const unsigned now=((GPIO(encoder[i].port,IDR)>>encoder[i].a&1)<<1)|(GPIO(encoder[i].port_b,IDR)>>encoder[i].b&1);
        if(started){
            quarter[i]=(int8_t)(quarter[i]+step[(state[i]<<2)|now]);
            if(quarter[i]>=4){ ++diag.knob[i]; quarter[i]=0; redraw=1; } else if(quarter[i]<=-4){ --diag.knob[i]; quarter[i]=0; redraw=1; }
        }
        state[i]=(uint8_t)now;
    }
    started=1;
}

/* ---- Buttons ---- */
static uint32_t changed_at,touched_at; static int unsaved;
static void effect_start(void){
    score=0; dot_ms=190; miss=0;
    for(unsigned k=0;k<6;++k)ripples[k].on=0;
    ripple(-110,-20,(float)diag.set[SET_EFFECT]/EFFECTS);
}
static void apply_settings(void){
    use_scheme(diag.set[SET_COLOURS]);
    oled_look(diag.set[SET_SCREEN]+1u,diag.set[SET_INVERT],diag.asleep);
}
/* ---- Music: the Seed plays; we tell it what, it tells us which step ---- */
static uint32_t told_at;
static void tell_seed(void){ /* repeated every half second, so a restart on either side heals */
    put('!'); number(diag.beat); put(' '); number(diag.volume); put(' '); number(diag.bpm); new_line(); told_at=ms();
}
static void choose_beat(unsigned n){ /* the same button again stops it */
    if(diag.beat==n)diag.beat=0;
    else{ if(!diag.beat)diag.step=15; diag.kit_bank=n>TRX_BEATS; diag.beat=(uint8_t)n; diag.bpm=beats[n-1].bpm; diag.beat_lights=1; step_at=ms(); }
    tell_seed();
}
static void change_volume(int by){ const int v=diag.volume+by; diag.volume=(uint8_t)(v<0?0:v>10?10:v); unsaved=1; changed_at=ms(); tell_seed(); }
static void change_tempo(int by){ const int v=diag.bpm+by; diag.bpm=(uint8_t)(v<BEAT_BPM_MIN?BEAT_BPM_MIN:v>BEAT_BPM_MAX?BEAT_BPM_MAX:v); tell_seed(); }
static void change_setting(unsigned which,int by){
    const int count=setting_count[which]; int v=diag.set[which]+by;
    if(which==SET_SCREEN||which==SET_LIGHT){ if(v<0)v=0; if(v>=count)v=count-1; } else v=(v+count)%count;
    if(which==SET_LIGHT)dark=0;
    if(which==SET_EFFECT&&diag.beat&&diag.beat_lights){ diag.beat_lights=0; v=diag.set[which]; } /* the music goes on */
    diag.set[which]=(uint8_t)v; unsaved=1; changed_at=ms();
    if(which==SET_EFFECT)effect_start();
    apply_settings();
    text("setting "); number(which+1u); text(" = "); number((unsigned)v); new_line();
}
static void load_settings(void){
    Record r; const int found=store_load(&r);
    diag.volume=5; diag.bpm=128; /* music never starts by itself */
    for(unsigned i=0;i<SETTINGS;++i)diag.set[i]=setting_default[i];
    if(found){
        const uint8_t v[SETTINGS]={r.byte[1],r.byte[2]&1u,(r.byte[2]>>1)&3u,r.byte[3],r.byte[4],r.byte[5],r.byte[6]&3u};
        for(unsigned i=0;i<SETTINGS;++i)if(v[i]<setting_count[i])diag.set[i]=v[i];
        if(r.byte[6]>>2&&r.byte[6]>>2<=11)diag.volume=(uint8_t)((r.byte[6]>>2)-1);
    }
    text(found?"settings loaded":"no saved settings, using defaults"); new_line();
}
static void save_settings(void){
    const uint8_t* v=diag.set; Record r={.byte={0,v[SET_SCREEN],(uint8_t)(v[SET_INVERT]|v[SET_SLEEP]<<1),v[SET_LIGHT],v[SET_COLOURS],v[SET_EFFECT],(uint8_t)(v[SET_SPEED]|(diag.volume+1)<<2),0}};
    const int ok=store_save(r); text(ok?"settings saved":"SETTINGS NOT SAVED"); new_line();
}
static void change_screen(int by){ diag.screen=(uint8_t)((diag.screen+SCREENS+by)%SCREENS); }
static void pressed(unsigned row,unsigned column){
    const unsigned sw=wiring[row][column];
    if(sw>100){ text("encoder "); number(sw-100); text(" push"); new_line(); return; }
    const Key* key=0;
    for(unsigned i=0;i<36;++i)if(keys[i].sw==sw)key=&keys[i];
    if(!key){ text("unexpected press at row "); number(row+1); text(" col "); number(column+1); new_line(); return; }
    if(!(diag.seen>>sw&1)){ diag.seen|=(uint64_t)1<<sw; ++diag.seen_count; }
    diag.last_sw=(uint8_t)sw; diag.last_row=(uint8_t)(row+1); diag.last_column=(uint8_t)(column+1);
    text("SW"); number(sw); text(" row "); number(row+1); text(" col "); number(column+1);
    text("  tested "); number(diag.seen_count); text("/36"); new_line();
    touched_at=ms(); if(!input_wait){ input_at=touched_at; input_wait=1; }
    if(diag.asleep){ diag.asleep=0; apply_settings(); return; } /* the first press only wakes */
    if(diag.screen==SCREEN_SETTINGS)switch(sw){
        case 36: diag.row=(uint8_t)((diag.row+SETTINGS-1)%SETTINGS); return;
        case 33: diag.row=(uint8_t)((diag.row+1)%SETTINGS); return;
        case 35: change_setting(diag.row,-1); return;
        case 37: change_setting(diag.row,1); return;
        default: break;
    }
    if(diag.screen==SCREEN_BEATS)switch(sw){
        case 36: change_volume(1); return;
        case 33: change_volume(-1); return;
        case 35: change_tempo(-2); return;
        case 37: change_tempo(2); return;
        case 42: diag.kit_bank^=1; return;
        default: if(sw<=16){
            unsigned n=sw+(diag.kit_bank?TRX_BEATS:0);
            if(n<=BEATS)choose_beat(n);
            return;
        } break;
    }
    switch(sw){
        case 32: change_screen(-1); return;
        case 34: change_screen(1); return;
        case 35: change_setting(SET_EFFECT,1); return;
        case 36: change_setting(SET_LIGHT,1); return;
        case 33: change_setting(SET_LIGHT,-1); return;
        case 37: dark=!dark; return;
        case 42: change_setting(SET_SPEED,1); break;
        case 43: change_setting(SET_COLOURS,-1); break;
        case 44: change_setting(SET_COLOURS,1); break;
        default: break;
    }
    if(sw<=16&&diag.screen==SCREEN_EMULATOR)diag.view=(uint8_t)(sw-1);
    else if(sw<=16&&!(diag.beat&&diag.beat_lights)&&diag.set[SET_EFFECT]==3)steps^=(uint16_t)(1u<<(sw-1));
    else if(sw<=16&&!(diag.beat&&diag.beat_lights)&&diag.set[SET_EFFECT]==4){
        if(sw-1==dot){
            if(++score>9){ score=0; for(unsigned k=0;k<5;++k)ripple((float)k*50-100,0,(float)k/5); text("catch: you won!"); new_line(); }
            dot_ms=dot_ms*.88f<45?45:dot_ms*.88f;
        }else{ score=0; dot_ms=190; miss=.8f; return; }
    }
    ripple(key->x,key->y,diag.set[SET_EFFECT]==0?random01():(float)(sw%12)/12);
}
static const uint8_t row_pin[5]={0,3,4,5,9};
static void settle(void){ for(volatile unsigned i=0;i<60;++i){} } /* roughly 10 us */
static void scan(void){
    static uint16_t stable[5],last[5]; static uint32_t last_scan; static int scanned; uint64_t held=0; unsigned count=0; uint16_t push=(GPIO(2,IDR)>>8&1)?0:1u<<8;
    if(scanned&&cycles_since(last_scan)>measured.scan_gap)measured.scan_gap=cycles_since(last_scan);
    last_scan=cycles(); scanned=1;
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
        for(unsigned c=0;c<9;++c)if(stable[r]>>c&1){
            const unsigned sw=wiring[r][c];
            if(sw>100)push|=(uint16_t)(1u<<(sw-101)); else if(sw){ held|=(uint64_t)1<<sw; ++count; }
        }
    }
    if(held!=diag.held||push!=diag.knob_push)redraw=1;
    diag.held=held; diag.held_count=(uint8_t)count; diag.knob_push=push;
    if(count>diag.most_held)diag.most_held=(uint8_t)count;
}

/* ---- Output: square-law fades, quarter-step dither over four frames ---- */
static void output(int on){
    const float level=light_level[diag.set[SET_LIGHT]];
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
    if((uint8_t)c>=0x80&&(uint8_t)c<0x90){ /* the Seed plays this step now */
        diag.step=(uint8_t)c&15; step_arrived=1; step_at=ms(); diag.sound=1; redraw|=diag.screen==SCREEN_BEATS; return;
    }
    redraw=1;
    if(c=='+')change_setting(SET_LIGHT,1);
    if(c=='_')change_screen(1);      /* the Seed flasher relays + _ and 0 */
    if(c=='0')dark=!dark;
    if(c>='A'&&c<'A'+BEATS&&diag.beat!=c-'A'+1)choose_beat((unsigned)(c-'A'+1)); /* bench: start a beat from the computer */
    if(c=='Z'&&diag.beat)choose_beat(diag.beat);
}
static void background(void){ read_encoders(); oled_service(); }

static int chip_temperature(void){
    const int32_t t30=*(volatile uint16_t*)0x1FFF75A8,t130=*(volatile uint16_t*)0x1FFF75CA;
    return t130>t30?30+((int32_t)(adc(12)*vdda_mv/3000u)-t30)*100/(t130-t30):0;
}

/* PANEL RUN at a tenth, steady: TIM15_CH1 on PB14, 1 kHz. */
static void dim_run_led(void){
    RCC_APBENR2|=1u<<16; (void)RCC_APBENR2;
    TIM15(0x28)=63; TIM15(0x2C)=999; TIM15(0x34)=100;                 /* 1 MHz, 1000 us, on for 100 */
    TIM15(0x18)=(6u<<4)|(1u<<3); TIM15(0x20)=1; TIM15(0x44)=1u<<15;
    TIM15(0x14)=1; TIM15(0x00)=1;
    alternate(1,14,5,0);
}

int main(void){
    for(unsigned i=0;i<9;++i)diag.knob[i]=0;
    diag.usb_current=-1;
    panel_start(); dim_run_led();
    RCC_IOPENR|=(1u<<2)|(1u<<3); (void)RCC_IOPENR;
    for(unsigned r=0;r<5;++r){ GPIO(2,BSRR)=1u<<(row_pin[r]+16); mode(2,row_pin[r],0); }
    for(unsigned c=0;c<10;++c)if(c!=7)mode(3,c,0);
    for(unsigned i=0;i<9;++i){ mode(encoder[i].port,encoder[i].a,0); mode(encoder[i].port_b,encoder[i].b,0); }
    mode(2,8,0);
    new_line(); text("MD panel diagnosis"); new_line();
    load_settings(); apply_settings(); oled_start();
    uint32_t frame=ms(),drawn=frame,checked=frame,reported=frame-9000u,beat=frame,screen=frame,slowest=0,shown=0;
    int on=power_ok(),bad=0;
    for(;;){
        poll();
        const uint32_t t=ms();
        if(t-screen>=(redraw?16u:redraw_ms[diag.screen])&&!diag.asleep&&oled_ready()){
            screen=t; redraw=0; diag.time=t; diag.level=light_level[diag.set[SET_LIGHT]]; diag.dark=(uint8_t)(dark||!on);
            for(unsigned i=0;i<LEDS;++i){
                float v=canvas[i].r>canvas[i].g?canvas[i].r:canvas[i].g; if(canvas[i].b>v)v=canvas[i].b; if(v>1)v=1;
                diag.led[i]=diag.dark?0:(uint8_t)(v*v*255);
            }
            diag_render(&diag,frame_buffer); oled_show(frame_buffer); ++shown;
            if(ms()-t>slowest)slowest=ms()-t;
            if(input_wait==1)input_wait=oled_frame?2:0; /* a press that changes nothing on screen is not measured */
        }
        if(input_wait==2&&!oled_frame){
            const uint32_t delay=oled_done_at-input_at; input_wait=0;
            ++measured.presses; measured.delay+=delay; if(delay>measured.worst)measured.worst=delay;
        }
        if(t-frame<4)continue;
        frame=t;
        scan();
        if(t-drawn>=16){
            now_f+=(float)(t-drawn)*.001f*speed_of[diag.set[SET_SPEED]]; if(now_f>3600)now_f=0; drawn=t;
            for(unsigned i=0;i<LEDS;++i)canvas[i]=(Colour){0,0,0};
            if(diag.beat&&diag.beat_lights)draw_beat(t);
            else if(diag.set[SET_EFFECT]>=FIRST_PATTERN)draw_pattern(diag.set[SET_EFFECT]-FIRST_PATTERN+1u);
            else switch(diag.set[SET_EFFECT]){
                case 0: draw_flow(); break;
                case 1: draw_pond(); break;
                case 2: draw_aurora(); break;
                case 3: draw_sequencer(t); break;
                default: draw_catch(t); break;
            }
        }
        if(t-checked>=100){ /* two bad readings in a row blank the LEDs */
            checked=t; bad=power_ok()?0:bad+1; on=bad<2;
            diag.vbus=(uint16_t)vbus_mv; diag.vdda=(uint16_t)vdda_mv; diag.seed=(uint16_t)seed_mv;
            diag.fault=!(GPIO(5,IDR)&1); diag.power_ok=(uint8_t)on;
            diag.temperature=(int8_t)chip_temperature(); diag.pot=(uint16_t)adc(0);
        }
        static const uint8_t minutes[4]={0,1,5,15};
        const uint32_t limit=minutes[diag.set[SET_SLEEP]]*60000u;
        if(limit&&!diag.asleep&&ms()-touched_at>=limit){ diag.asleep=1; apply_settings(); }
        if(unsaved&&on&&ms()-changed_at>=2000){ unsaved=0; save_settings(); } /* the LED data line is idle here */
        if(diag.beat&&!diag.beat_lights&&t-step_at>600)diag.sound=0;
        if(ms()-told_at>=500)tell_seed();
        output(on);
        if(t-beat>=500){
            beat=t; oled_check();
        }
        if(t-reported>=10000){
            const int cc=cc_read(0x08); diag.usb_current=(int8_t)(cc<0?-1:(cc>>4)&3);
            volts("USB in ",vbus_mv); volts("panel 3V3 ",vdda_mv); volts("Seed 3V3 ",seed_mv);
            text(on?"power ok":"POWER CHECK FAILED, LEDs off"); text("  buttons "); number(diag.seen_count); text("/36"); new_line();
            text("display "); if(oled_address)hex(oled_address); else text("NOT FOUND"); text("  frames "); number(shown*10000u/(t-reported));
            text(" per 10 s  slowest draw "); number(slowest); text(" ms  bus errors "); number(oled_errors);
            text("  screen "); number(diag.screen+1u); new_line();
            text("oled requested "); number(shown); text(" same "); number(oled_count.same); text(" changed "); number(oled_count.changed);
            text(" done "); number(oled_count.done); text(" bytes "); number(oled_count.bytes);
            text(" bus "); number(oled_count.busy/64000u*100u/(t-reported)); text("% ("); number(oled_count.busy/64000u); text(" ms)"); new_line();
            text("input scan gap "); number(measured.scan_gap/64u); text(" us  presses "); number(measured.presses);
            text(" average "); number(measured.presses?measured.delay/measured.presses:0); text(" ms  worst "); number(measured.worst); text(" ms  over "); number(t-reported); text(" ms"); new_line();
            oled_count=(typeof(oled_count)){0}; measured=(typeof(measured)){0};
            reported=t; shown=0; slowest=0;
        }
    }
}
