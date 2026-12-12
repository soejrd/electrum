/* The emulator renderer is included whole so these screens share its font,
 * shapes and knobs instead of copying them. */
#include "../../../simulator/display/source.c"
#include "screens.h"

const Key keys[36]={
    {1,-105,-39},{2,-92,-39},{3,-79,-39},{4,-67,-39},{5,-54,-39},{6,-41,-39},{7,-28,-39},{8,-15,-39},
    {9,-3,-39},{10,10,-39},{11,23,-39},{12,36,-39},{13,49,-39},{14,61,-39},{15,74,-39},{16,87,-39},
    {17,-105,-8},{18,-92,-8},{19,-79,-8},{20,-67,-8},{21,-54,-8},
    {22,23,-8},{23,36,-8},{24,49,-8},{25,61,-8},{26,74,-8},{27,87,-8},
    {32,-28,-19},{33,-15,-19},{34,-3,-19},{35,-28,-6},{36,-15,-6},{37,-3,-6},
    {42,-14,27},{43,-14,17},{44,-14,36}};
const struct LedAt led_at[26]={
    {-105,-31},{-92,-31},{-79,-31},{-67,-31},{-54,-31},{-41,-31},{-28,-31},{-15,-31},
    {-3,-31},{10,-31},{23,-31},{36,-31},{49,-31},{61,-31},{74,-31},{87,-31},
    {92,0},{89,0},{85,0},{82,0},{74,0},{61,0},{49,0},{36,0},{23,0},{-14,43}};

static int textlen_(const char* s){ int n=0; while(s[n])n++; return n; }
static void join(char* s,const char* a,int v,const char* b){ s[0]=0; scat(s,a); istr(s+textlen_(s),v); scat(s,b); }
static void volts_text(char* s,unsigned mv){
    mv=(mv+5)/10; s[0]=(char)('0'+mv/100%10); s[1]='.'; s[2]=(char)('0'+mv/10%10); s[3]=(char)('0'+mv%10); s[4]='V'; s[5]=0;
}
static void title(uint8_t* fb,const struct diag* d,const char* name,const char* right){
    char s[8]; rect(fb,0,0,128,7,1); text(fb,2,1,name,0,5);
    join(s,"",d->screen+1,"/8"); text(fb,126-textp_width(s),1,s,0,5);
    text(fb,108-textp_width(right),1,right,0,5);
}
static int map_x(float mm){ return (int)((mm+105)*.625f+.5f)+1; }

static void buttons(uint8_t* fb,const struct diag* d){
    char s[24]; join(s,"",d->seen_count,"/36 OK"); title(fb,d,"BUTTONS",s);
    for(int i=0;i<36;i++){
        const int x=map_x(keys[i].x),my=keys[i].y,y=my==-39?57:my==-19?44:my<0?35:my==17?27:my==27?19:11;
        const uint64_t bit=(uint64_t)1<<keys[i].sw;
        if(d->held&bit)rect(fb,x-1,y-1,8,8,1);
        else{ frame_(fb,x,y,6,6); if(d->seen&bit)rect(fb,x+2,y+2,2,2,1); }
    }
    for(int i=0;i<16;i++)if(d->led[i])pixel(fb,map_x(led_at[i].x)+2,53,1);
    for(int i=20;i<25;i++)if(d->led[i])pixel(fb,map_x(led_at[i].x)+2,32,1);
    join(s,"HELD ",d->held_count,""); text(fb,2,12,s,1,5);
    join(s,"MOST ",d->most_held,""); text(fb,2,20,s,1,5);
    if(d->last_sw){
        join(s,"SW",d->last_sw,""); text(fb,74,12,s,1,5);
        join(s,"ROW ",d->last_row,""); text(fb,74,20,s,1,5);
        join(s,"COL ",d->last_column,""); text(fb,102,20,s,1,5);
    }else text(fb,74,12,"PRESS ANY",1,5);
}
static void gauge(uint8_t* fb,int y,const char* label,unsigned mv,int low,int high){
    char s[8]; text(fb,2,y,label,1,5); volts_text(s,mv); text(fb,40,y,s,1,5);
    frame_(fb,68,y-1,58,7); const int w=((int)mv-low)*54/(high-low); rect(fb,70,y+1,w<0?0:w>54?54:w,3,1);
}
static void power(uint8_t* fb,const struct diag* d){
    static const char* const source[]={"LOW","1.5A","ACC","3A"};
    char s[24]; title(fb,d,"POWER",d->power_ok?"GOOD":"CHECK");
    gauge(fb,12,"USB IN",d->vbus,4000,5500);
    gauge(fb,22,"PANEL",d->vdda,2700,3600);
    gauge(fb,32,"SEED",d->seed,2700,3600);
    text(fb,2,43,"FAULT",1,5); text(fb,40,43,d->fault?"YES":"NO",1,5);
    text(fb,70,43,"SOURCE",1,5); text(fb,106,43,d->usb_current<0?"-":source[d->usb_current&3],1,5);
    text(fb,2,54,"CHIP",1,5); join(s,"",d->temperature," C"); text(fb,40,54,s,1,5);
    const unsigned t=d->time/1000; text(fb,70,54,"ON FOR",1,5);
    join(s,"",(int)(t/60),":"); if(t%60<10)scat(s,"0"); istr(s+textlen_(s),(int)(t%60)); text(fb,106,54,s,1,5);
}
const char* const sequence_name[SEQUENCES]={"CHASE","CROSS","MARCH","STACK","SPARKLE","BREATHE","BURST","ORBIT",
    "FOUR FLOOR","ELECTRO","BREAKBEAT","HOUSE","TECHNO","TRAP","DEMBOW","BOSSA"};
const char* const beat[SEQUENCES-FIRST_BEAT+1][4]={
    {"x...x...x...x...","....x.......x...","x.x.x.x.x.x.x.x.","................"},
    {"x.....x...x.....","....x.......x...","x.x.x.x.x.x.x.x.","...x..x.....x..x"},
    {"x.x.......xx....","....x..x.x..x..x","x.x.x.x.x.x.x.x.","..............x."},
    {"x...x...x...x...","....x.......x...","..x...x...x...x.",".x.x..x..x.x..x."},
    {"x...x...x...x...","............x...","..x...x...x...x.","x..x..x..x..x.x."},
    {"x......x..x.....","........x.......","x.x.x.xxx.x.xxxx","..............x."},
    {"x...x...x...x...","...x..x....x..x.","x.x.x.x.x.x.x.x.","x......x........"},
    {"x..xx..xx..xx..x","x..x..x...x..x..","xxxxxxxxxxxxxxxx","................"}};
static const char* light_name(const struct diag* d){ return d->sequence?sequence_name[d->sequence-1]:effect_name[d->set[SET_EFFECT]]; }
static void sequences(uint8_t* fb,const struct diag* d){
    char s[8]; const int n=d->sequence; title(fb,d,"SEQUENCES",n?"ON":"OFF");
    if(!n){ ctext(fb,64,16,"PRESS A STEP BUTTON",1); text(fb,14,28,"1 - 8",1,5); text(fb,46,28,"LIGHT PATTERNS",1,5); text(fb,14,37,"9 - 16",1,5); text(fb,46,37,"DRUM BEATS",1,5); }
    else{
        join(s,"",n,""); text(fb,2,10,s,1,5); text(fb,16,10,sequence_name[n-1],1,5);
        if(n>=FIRST_BEAT){
            static const char* const drum[4]={"BD","SD","HH","PC"};
            text(fb,92,10,"STEP",1,5); join(s,"",d->step+1,""); text(fb,118,10,s,1,5);
            for(int r=0;r<4;r++){
                const int y=19+r*8; text(fb,2,y,drum[r],1,5);
                for(int i=0;i<16;i++){
                    const int x=16+i*7; 
                    if(beat[n-FIRST_BEAT][r][i]=='x')rect(fb,x,y,5,5,1); else pixel(fb,x+2,y+2,1);
                    if(i==d->step)invert(fb,x-1,y-1,7,8);
                }
            }
        }else for(int i=0;i<26;i++){ const int h=d->led[i]*28/255; rect(fb,2+i*5-(i>15?1:2),48-h,3,h?h:1,1); }
    }
    for(int i=0;i<16;i++){
        const int x=1+i*8; /* one box per step button, the first of each four marked */
        if(i+1==n)rect(fb,x-1,55,8,8,1); else frame_(fb,x,56,6,6);
        if(i%4==0)rect(fb,x+1,53,4,1,1);
    }
}
static void lights(uint8_t* fb,const struct diag* d){
    char s[16]; title(fb,d,"LIGHTS",d->dark?"OFF":"ON");
    text(fb,2,11,light_name(d),1,5); join(s,"LEVEL ",d->level,""); text(fb,126-textp_width(s),11,s,1,5);
    for(int i=0;i<26;i++){
        const int h=d->led[i]*36/255,x=2+i*5-(i>15?0:2)+(i>15?-1:0);
        rect(fb,x,55-h,3,h?h:1,1);
    }
    text(fb,1,58,"1",1,5); text(fb,73,58,"16",1,5); text(fb,119,58,"26",1,5);
}
static void knobs(uint8_t* fb,const struct diag* d){
    char s[12]; title(fb,d,"KNOBS","");
    for(int i=0;i<9;i++){
        const int v=((d->knob[i]%128)+128)%128,x=i<5?14+i*25:14+(i-5)*25,y=i<5?11:38;
        knob(fb,x,y+8,v);
        if(d->knob_push>>i&1)invert(fb,x-9,y-1,19,19);
        join(s,"",i+1,""); text(fb,x-textp_width(s)/2,y+19>58?58:y+19,s,1,5);
    }
    text(fb,105,40,"VOL",1,5); istr(s,d->pot); text(fb,105,48,s,1,5);
}
const uint8_t setting_count[SETTINGS]={10,2,4,10,SCHEMES,5,4},setting_default[SETTINGS]={4,0,0,4,0,0,2};
const char* const scheme_name[SCHEMES]={"CITRUS","EMBER","AMBER","LAGOON","ICE","DUSK","MINT","RAINBOW"};
const char* const effect_name[5]={"FLOW","POND","AURORA","STEP SEQUENCER","CATCH THE LIGHT"};
static void settings(uint8_t* fb,const struct diag* d){
    static const char* const label[SETTINGS]={"SCREEN","INVERT","SCREEN OFF","LIGHTS","COLOURS","EFFECT","SPEED"};
    static const char* const invert_name[]={"NO","YES"},*const sleep_name[]={"NEVER","1 MIN","5 MIN","15 MIN"},*const speed_name[]={"FROZEN","SLOW","NORMAL","FAST"};
    title(fb,d,"SETTINGS","");
    for(int i=0;i<SETTINGS;i++){
        const int y=9+i*8,v=d->set[i]; const char* s=0;
        text(fb,3,y,label[i],1,5);
        switch(i){
            case SET_INVERT: s=invert_name[v]; break;
            case SET_SLEEP: s=sleep_name[v]; break;
            case SET_COLOURS: s=scheme_name[v]; break;
            case SET_EFFECT: s=light_name(d); break;
            case SET_SPEED: s=speed_name[v]; break;
            default: if(i==SET_LIGHT&&d->dark)s="OFF"; break;
        }
        if(s)ctext(fb,89,y,s,1);
        else for(int k=0;k<10;k++){ if(k<=v)rect(fb,65+k*5,y,4,5,1); else rect(fb,65+k*5,y+4,4,1,1); }
        if(i==d->row){
            invert(fb,0,y-1,128,7);
        }
    }
}
static void pixels_test(uint8_t* fb,const struct diag* d){
    const unsigned phase=d->time/1500%5;
    if(phase==1)rect(fb,0,0,128,64,1);
    else if(phase==2||phase==3){ for(int y=0;y<64;y++)for(int x=0;x<128;x++)if(((x+y)&1)==(int)(phase&1))pixel(fb,x,y,1); }
    else if(phase==4){ for(int y=0;y<64;y+=8)rect(fb,0,y,128,1,1); for(int x=0;x<128;x+=8)rect(fb,x,0,1,64,1); rect(fb,127,0,1,64,1); rect(fb,0,63,128,1,1); }
    else{
        frame_(fb,0,0,128,64); frame_(fb,2,2,124,60);
        text(fb,6,6,"TOP LEFT",1,5); text(fb,122-textp_width("TOP RIGHT"),6,"TOP RIGHT",1,5);
        ctext(fb,64,25,"DISPLAY TEST 5/8",1); ctext(fb,64,35,"OUTER LINE MUST BE WHOLE",1);
        text(fb,6,53,"BOTTOM LEFT",1,5);
    }
}
static void emulator(uint8_t* fb,const struct diag* d){
    uint8_t s[MD_DISPLAY_STATE_BYTES]; static const char name[]="ON REAL GLASS";
    for(unsigned i=0;i<sizeof s;i++)s[i]=0;
    s[0]=6; s[1]=1; s[2]=1; s[3]=(uint8_t)machines[0].id; s[4]=1; s[6]=255; s[7]=255; s[8]=1;
    s[10]=1300&255; s[11]=1300>>8;
    for(int i=0;i<8;i++){ /* slow triangle sweeps, so the dials move */
        const unsigned p=(d->time/24+(unsigned)i*37)%254; const uint8_t v=(uint8_t)(p<128?p:254-p);
        s[12+i]=s[20+i]=s[28+i]=v;
    }
    s[36]=100; s[37]=40; s[38]=64; s[39]=1; s[40]=d->view; s[41]=0; s[42]=(uint8_t)(d->time/900%6);
    for(int i=0;name[i];i++)s[54+i]=(uint8_t)name[i];
    s[87]=(uint8_t)d->time; s[88]=(uint8_t)(d->time>>8); s[89]=(uint8_t)(d->time>>16); s[93]=255;
    for(int i=0;i<4;i++)s[102+i]=s[12+i];
    for(int i=117;i<133;i++)s[i]=255;
    md_source_render(s,fb);
}
void diag_render(const struct diag* d,uint8_t fb[1024]){
    for(int i=0;i<1024;i++)fb[i]=0;
    switch(d->screen){
        case SCREEN_BUTTONS: buttons(fb,d); break;
        case SCREEN_POWER: power(fb,d); break;
        case SCREEN_LIGHTS: lights(fb,d); break;
        case SCREEN_KNOBS: knobs(fb,d); break;
        case SCREEN_PIXELS: pixels_test(fb,d); break;
        case SCREEN_SEQUENCES: sequences(fb,d); break;
        case SCREEN_SETTINGS: settings(fb,d); break;
        default: emulator(fb,d); break;
    }
}
