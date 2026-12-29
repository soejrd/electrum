/* Panel of the instrument: reports the held buttons to the Seed and shows the screen
 * and lights that the Seed asks for. No musical state lives here. See README.md. */
int main(void);
static void background(void);
#define PANEL_BACKGROUND() background()
#define PANEL_TIMER read_knobs
#define PANEL_RESTARTS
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
static unsigned pushed,told_pushed; static uint8_t told_count[9]; static uint32_t knobs_told_at; /* pushes: bit 0 = A, 8 = LEVEL / DATA */
static uint64_t held; static uint32_t told_at,touched_at; static unsigned presses; static int again;
static void tell(void){
    uint8_t sum=0; text("!h");
    for(int i=44;i>=0;i-=4){ const char c="0123456789ABCDEF"[(unsigned)(held>>i)&15]; sum=link_check(sum,(uint8_t)c); put(c); }
    put("0123456789ABCDEF"[sum>>4]); put("0123456789ABCDEF"[sum&15]); put('\n'); told_at=ms();
}
static void scan(void){
    static uint16_t stable[5],last[5]; uint64_t now=0; unsigned pushes=0;
    for(unsigned r=0;r<5;++r){
        const uint16_t v=matrix_row(r);
        if(v==last[r])stable[r]=v;
        last[r]=v;
        for(unsigned c=0;c<9;++c)if(stable[r]>>c&1){ const unsigned sw=wiring[r][c]; if(sw&&sw<45)now|=(uint64_t)1<<sw; else if(sw>100)pushes|=1u<<(sw-101); }
    }
    static unsigned ninth; ninth=(ninth<<1|(~GPIO(2,IDR)>>8&1u))&3u; if(ninth==3u||(ninth&&(pushed&256u)))pushes|=256u; /* two readings alike */
    pushed=pushes;
    if(now!=held){ if(now&~held){ ++presses; touched_at=ms(); } held=now; tell(); again=1; }
    else if(again){ again=0; tell(); }
}

/* ---- Knobs ----
 * Read 2000 times a second by TIM6, or drawing the screen (up to 12 ms) would lose steps. Unfitted ones rest on their pull-ups.
 * Counts are quarters of a step and go round at 256; the Seed takes the difference. */
static const struct{uint8_t port,a,port_b,b;} knob[9]={ /* A to H, LEVEL / DATA */
    {2,1,2,2},{0,5,0,6},{0,7,0,9},{0,10,0,11},{0,12,0,15},{1,0,1,1},{1,2,1,3},{1,4,1,5},{2,6,2,7}};
static volatile uint8_t knob_count[9];
static void read_knobs(void){
    static const int8_t step[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
    static uint8_t state[9];
    R(0x40001010)=0;
    const uint32_t in[3]={GPIO(0,IDR),GPIO(1,IDR),GPIO(2,IDR)};
    for(unsigned i=0;i<9;++i){
        const unsigned now=((in[knob[i].port]>>knob[i].a&1u)<<1)|(in[knob[i].port_b]>>knob[i].b&1u);
        if(now!=(state[i]&3u)){ if(state[i]&4u)knob_count[i]=(uint8_t)(knob_count[i]+step[((state[i]&3u)<<2)|now]); state[i]=(uint8_t)(4u|now); }
        else state[i]|=4u;
    }
}
static void knobs_start(void){
    for(unsigned i=0;i<9;++i){ mode(knob[i].port,knob[i].a,0); mode(knob[i].port_b,knob[i].b,0); }
    mode(2,8,0); /* push of LEVEL / DATA */
    RCC_APBENR1|=1u<<4; (void)RCC_APBENR1;
    R(0x40001028)=63; R(0x4000102C)=499; R(0x40001014)=1; R(0x40001010)=0; R(0x4000100C)=1; R(0x40001000)=1;
    R(0xE000E100)=1u<<17;
}
static void hex8(uint32_t v){ for(int i=28;i>=0;i-=4)put("0123456789ABCDEF"[(v>>i)&15u]); }
/* The lowest voltages of the last second, for the Seed's crash report. */
static uint32_t low_usb=65535,low_seed=65535;
static void tell_power(void){
    const uint32_t v=low_usb<<16|low_seed; uint8_t sum=0; text("!v");
    for(int i=28;i>=0;i-=4){ const char c="0123456789ABCDEF"[(v>>i)&15u]; sum=link_check(sum,(uint8_t)c); put(c); }
    put("0123456789ABCDEF"[sum>>4]); put("0123456789ABCDEF"[sum&15]); put('\n'); low_usb=low_seed=65535;
}
static void tell_knobs(void){
    uint8_t sum=0; text("!k");
    for(unsigned i=0;i<9;++i)for(unsigned d=0;d<2;++d){ const char c="0123456789ABCDEF"[(told_count[i]>>(d?0:4))&15u]; sum=link_check(sum,(uint8_t)c); put(c); }
    for(int i=8;i>=0;i-=4){ const char c="0123456789ABCDEF"[(pushed>>i)&15u]; sum=link_check(sum,(uint8_t)c); put(c); }
    put("0123456789ABCDEF"[sum>>4]); put("0123456789ABCDEF"[sum&15]); put('\n'); knobs_told_at=ms();
}
/* Volume pot on PA0. Its left pin, where the wiper is when it is turned fully left, has the 3.3 V: so a high reading is a low volume.
 * An A100K is fitted: its audio taper is turned back into the position of the knob, so that the Seed gets an even scale. That
 * enlarges the noise at the low end five times, hence the running mean over about 64 ms and steps of a hundredth.
 * Dead ends for a track that stops short of its pads. */
static uint32_t pot_place(uint32_t v){ /* thousandths of the voltage to thousandths of the turn */
    static const uint16_t part[5]={0,50,150,575,1000};
    unsigned i=0; while(i<3&&v>part[i+1])++i;
    return 250u*i+(v-part[i])*250u/(part[i+1]-part[i]);
}
static void pot(void){
    static uint32_t told=5000,told_pot_at,read_at,mean; /* mean: 16 times the reading */
    const uint32_t now=adc(0); mean=mean?mean-mean/16u+now:now*16u;
    if(ms()-read_at<12)return;
    read_at=ms();
    const int raw=(int)(mean/16u)-60; const uint32_t v=pot_place(raw<=0?1000u:raw>=3975?0:1000u-(uint32_t)raw*1000u/3975u);
    const uint32_t off=v>told?v-told:told-v; const int fresh=off>=10||(off&&(v==0||v==1000));
    if(!fresh&&ms()-told_pot_at<250)return;
    if(fresh){ if(told<=1000&&off>=10)touched_at=ms(); told=v; }
    uint8_t sum=0; text("!p");
    for(int i=12;i>=0;i-=4){ const char c="0123456789ABCDEF"[(told>>i)&15u]; sum=link_check(sum,(uint8_t)c); put(c); }
    put("0123456789ABCDEF"[sum>>4]); put("0123456789ABCDEF"[sum&15]); put('\n'); told_pot_at=ms();
}
/* Every 12 ms while something turns, else four times a second. */
static void knobs(void){
    int fresh=pushed!=told_pushed;
    if(fresh||ms()-knobs_told_at>=12)for(unsigned i=0;i<9;++i){ const uint8_t c=knob_count[i]; if(c!=told_count[i]){ told_count[i]=c; fresh=1; } }
    if(fresh)touched_at=ms();
    told_pushed=pushed;
    if(fresh||ms()-knobs_told_at>=250)tell_knobs();
}

/* ---- Lights: emitted red, green, blue in percent per enum light ---- */
static const uint8_t light_level[10]={2,4,6,9,12,16,21,27,33,40}; /* of 255; 40 is the hard limit */
/* SYSTEM > COLOURS: the diagnosis program's schemes, same names and order. Steps take a scheme's first colour,
 * the page buttons its second, playhead and hits its third; RECORD stays red. CITRUS is the original look. */
static const uint8_t scheme[8][3][3]={
    {{82,18,0},{62,38,0},{0,52,48}},  /* citrus */   {{95,5,0},{82,18,0},{70,30,0}},  /* ember */
    {{72,28,0},{50,20,0},{74,30,4}},  /* amber */    {{0,52,48},{0,25,75},{0,65,35}}, /* lagoon */
    {{0,45,55},{28,36,36},{0,30,70}}, /* ice */      {{80,20,0},{75,4,21},{42,0,58}}, /* dusk */
    {{0,75,25},{45,50,5},{0,52,48}},  /* mint */     {{100,0,0},{0,100,0},{0,0,100}}};/* rainbow */
static uint8_t colour[LIGHTS][3];
static void use_colours(unsigned n){
    const uint8_t (*c)[3]=scheme[n&7u];
    for(unsigned k=0;k<3;++k){
        colour[LIGHT_OFF][k]=0; colour[LIGHT_TRIG][k]=(uint8_t)(c[0][k]*85u/100u); colour[LIGHT_PLAYHEAD][k]=colour[LIGHT_HIT][k]=c[2][k];
        colour[LIGHT_RECORD][k]=k?0:80; colour[LIGHT_PAGE][k]=(uint8_t)(c[1][k]*90u/100u); colour[LIGHT_DIM][k]=(uint8_t)(c[0][k]/9u);
        colour[LIGHT_LEVEL][k]=(uint8_t)(c[1][k]*72u/100u);
    }
}
/* The look, kept in the settings store shared with the diagnosis program (bytes 1..4 of its record) and set from
 * SETTINGS > SYSTEM: display level 0..9, screen saver 0 OFF / 1 / 5 / 15 minutes, LED level 0..9, LED colours 0..7. */
static unsigned display_level=4,saver,brightness=4,colours,inverted;
static const uint8_t saver_minutes[4]={0,1,5,15};
/* "!sDDSSLLCCKK", once a second, so that the Seed's menu starts from what is kept here. */
static unsigned knob_speed=5; /* only kept here, for the Seed: SETTINGS > SYSTEM > KNOB SPEED */
static void tell_look(void){
    const unsigned v[5]={display_level,saver,brightness,colours,knob_speed}; uint8_t sum=0; text("!s");
    for(unsigned i=0;i<5;++i)for(unsigned d=0;d<2;++d){ const char c="0123456789ABCDEF"[(v[i]>>(d?0:4))&15u]; sum=link_check(sum,(uint8_t)c); put(c); }
    put("0123456789ABCDEF"[sum>>4]); put("0123456789ABCDEF"[sum&15]); put('\n');
}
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
    matrix_start(); knobs_start();
    new_line(); text("MD instrument panel"); new_line();
    const uint32_t why=R(0x40021060); R(0x40021060)=1u<<23; /* why it started; then forget */
    text("!c"); hex8(FAULT_WORD==FAULT_MAGIC?FAULT_PC:0); hex8(why); put('\n');
    FAULT_WORD=0;
    R(0x40003000)=0xCCCC; R(0x40003000)=0x5555; R(0x40003004)=4; R(0x40003008)=2000; /* watchdog: 4 s */
    Record kept={.byte={0,4,0,4,0,0,2,0}}; /* the diagnosis program's defaults */
    if(store_load(&kept)){
        if(kept.byte[1]<10)display_level=kept.byte[1];
        if(kept.byte[2]>>3>=1&&kept.byte[2]>>3<=10)knob_speed=(kept.byte[2]>>3)-1u; /* 0 in a record from before */
        inverted=kept.byte[2]&1u; saver=kept.byte[2]>>1&3u; if(kept.byte[3]<10)brightness=kept.byte[3]; if(kept.byte[4]<8)colours=kept.byte[4];
    }
    use_colours(colours);
    oled_look(display_level+1u,(int)inverted,0); oled_start();
    static uint8_t frame_buffer[1024];
    uint32_t frame=ms(),drawn=frame,checked=frame,beat=frame,reported=frame,slowest=0,shown=0,listening=frame,looked=frame,changed_at=0;
    int on=power_ok(),bad=0,asleep=0,unsaved=0;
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
        frame=t; R(0x40003000)=0xAAAA;
        scan(); knobs(); pot();
        if(ms()-told_at>=250)tell();
        if(t-looked>=1000){ looked=t; tell_look(); tell_power(); }
        /* SETTINGS > SYSTEM shows the look it edits (bytes 122..125): take it at once, keep it once it rests for 2 s. */
        if(connected&&screen[0]>=6&&screen[40]==17&&screen[122]<10&&screen[123]<4&&screen[124]<10&&screen[125]<8&&
           (screen[122]!=display_level||screen[123]!=saver||screen[124]!=brightness||screen[125]!=colours)){
            display_level=screen[122]; saver=screen[123]; brightness=screen[124]; colours=screen[125];
            use_colours(colours); oled_look(display_level+1u,(int)inverted,asleep); unsaved=1; changed_at=t;
        }
        if(connected&&screen[0]>=6&&screen[40]==17&&screen[91]>=1&&screen[91]<=10&&screen[91]-1u!=knob_speed){ knob_speed=screen[91]-1u; unsaved=1; changed_at=t; }
        if(t-checked>=100){ checked=t; bad=power_ok()?0:bad+1; on=bad<2; if(vbus_mv<low_usb)low_usb=vbus_mv; if(seed_mv<low_seed)low_seed=seed_mv; } /* two bad readings blank the LEDs */
        const unsigned sleep_minutes=saver_minutes[saver];
        const int rest=sleep_minutes&&ms()-touched_at>=sleep_minutes*60000u;
        if(rest!=asleep){ asleep=rest; redraw=1; oled_look(display_level+1u,(int)inverted,asleep); } /* the waking press counts */
        output(on);
        if(unsaved&&on&&t-changed_at>=2000){ /* the LED data line is idle here */
            unsaved=0; kept.byte[1]=(uint8_t)display_level; kept.byte[2]=(uint8_t)(inverted|saver<<1|(knob_speed+1u)<<3); kept.byte[3]=(uint8_t)brightness; kept.byte[4]=(uint8_t)colours;
            text(store_save(kept)?"look saved":"LOOK NOT SAVED"); new_line();
        }
        if(t-beat>=500){ beat=t; oled_check(); }
        if(t-reported>=10000){
            volts("USB in ",vbus_mv); volts("Seed 3V3 ",seed_mv); text(on?"power ok":"POWER CHECK FAILED, LEDs off"); new_line();
            text("link "); number(packets); text(" packets, "); number(damaged); text(" damaged  presses "); number(presses);
            text("  frames "); number(shown); text("  slowest draw "); number(slowest); text(" ms  bus errors "); number(oled_errors); new_line();
            packets=damaged=presses=shown=slowest=0; reported=t;
        }
    }
}
