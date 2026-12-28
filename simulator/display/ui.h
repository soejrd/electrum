/* SPDX-License-Identifier: MIT
 * Lab designs in the firmware renderer: MUTE window, BURST boot (view 16), machine picker (view 2) and SETTINGS (view 17).
 * Call-for-call port of simulator/playground/lib/ui.js; tools/parity.mjs and tests/display_pages.mjs compare the two byte for byte.
 * Integer maths only. Included from source.c after seq.h.
 */
#ifndef MD_DISPLAY_UI_H
#define MD_DISPLAY_UI_H
static int streq(const char *a,const char *b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
static void textr(uint8_t *fb,int rx,int y,const char *s,int on){textp(fb,rx-textp_width(s)+1,y,s,on);}
/* Base-font glyphs at an integer scale (advance 5 cells), as fb.js bigText. */
static void bigtext(uint8_t *fb,int x,int y,const char *s,int scale,int on){
    for(int n=0;s[n];n++){int g=glyph(s[n]);if(g<0)continue;
        for(int r=0;r<5;r++)for(int c=0;c<4;c++)if(label_font[g][r]&(1u<<(3-c)))rect(fb,x+(n*5+c)*scale,y+r*scale,scale,scale,on);}
}
static void hdots_ink(uint8_t *fb,int x,int y,int w,int on){for(int i=0;i<w;i+=2)pixel(fb,x+i,y,on);}

/* ---- MUTE (window 1) ---- */
/* mode 0 GLOBAL (project), 1 PATTERN. A ring with a bar: audible here, silenced by the other mode. */
static void mute_window(uint8_t *fb,unsigned muted,unsigned pending,int mode,unsigned other){
    window_chrome(fb,10,14,107,35,mode?"PATTERN MUTE":"GLOBAL MUTE");
    for(int i=0;i<16;i++){
        int x=16+i*6,y=28;unsigned bit=1u<<i;
        if(pending&bit){if(muted&bit){rect(fb,x,y+2,5,1,1);rect(fb,x+2,y,1,5,1);}else for(int k=0;k<5;k++){pixel(fb,x+k,y+k,1);pixel(fb,x+4-k,y+k,1);}}
        else if(muted&bit)rect(fb,x,y+2,5,1,1);
        else{frame_(fb,x,y,5,5);if(other&bit)rect(fb,x+1,y+2,3,1,1);}
        if(i%4==0)number(fb,x+2,y+9,(unsigned)i+1,1);
    }
}

/* ---- PATTERN (window 6): one bank of sixteen. Box = has steps, dot = empty, filled = playing, X = starts at the next first step.
 * choose 1: SHIFT+PATTERN is waiting for a bank on steps 9-16. ---- */
static void pattern_window(uint8_t *fb,int choose,int queued,int current,int bank,unsigned used){
    char title[16]={0};scat(title,choose?"BANK":"PATTERN ");if(!choose){char b[2]={(char)('A'+bank),0};scat(title,b);}
    window_chrome(fb,10,14,107,35,title);
    for(int i=0;i<16;i++){
        int x=16+i*6,y=28,n=bank*16+i;
        if(choose){if(i>=8){char b[2]={(char)('A'+i-8),0};text_base(fb,x,y,b,1,5);if(i-8==bank)rect(fb,x,y+7,4,1,1);}continue;}
        if(n==current)rect(fb,x,y,5,5,1);
        else if(n==queued)for(int k=0;k<5;k++){pixel(fb,x+k,y+k,1);pixel(fb,x+4-k,y+k,1);}
        else if(used>>i&1)frame_(fb,x,y,5,5);
        else pixel(fb,x+2,y+2,1);
        if(i%4==0)number(fb,x+2,y+9,(unsigned)i+1,1);
    }
}

/* ---- PAGE SETUP (window 7) and TEMPO (window 8), full screen, after the Digitone II: the manual's 10.11 and 7.5.
 * The letters are the encoders. The field that UP and DOWN change has its name inverted. ---- */
/* Tall figures, 5 by 9. */
static const struct{char c;uint8_t row[9];} tall[]={
    {'0',{0x0e,0x1b,0x1b,0x1b,0x1b,0x1b,0x1b,0x1b,0x0e}},
    {'1',{0x06,0x0e,0x1e,0x06,0x06,0x06,0x06,0x06,0x06}},
    {'2',{0x0e,0x1b,0x03,0x03,0x06,0x0c,0x18,0x18,0x1f}},
    {'3',{0x0e,0x1b,0x03,0x03,0x06,0x03,0x03,0x1b,0x0e}},
    {'4',{0x1b,0x1b,0x1b,0x1b,0x1f,0x03,0x03,0x03,0x03}},
    {'5',{0x1f,0x18,0x18,0x1e,0x03,0x03,0x03,0x1b,0x0e}},
    {'6',{0x0e,0x1b,0x18,0x1e,0x1b,0x1b,0x1b,0x1b,0x0e}},
    {'7',{0x1f,0x03,0x03,0x06,0x06,0x06,0x0c,0x0c,0x0c}},
    {'8',{0x0e,0x1b,0x1b,0x1b,0x0e,0x1b,0x1b,0x1b,0x0e}},
    {'9',{0x0e,0x1b,0x1b,0x1b,0x0f,0x03,0x03,0x1b,0x0e}},
    {'/',{0x01,0x01,0x03,0x02,0x06,0x04,0x0c,0x08,0x18}},
    {'F',{0x1f,0x18,0x18,0x18,0x1e,0x18,0x18,0x18,0x18}},
    {'I',{0x1e,0x0c,0x0c,0x0c,0x0c,0x0c,0x0c,0x0c,0x1e}},
    {'N',{0x19,0x1d,0x1d,0x1f,0x17,0x17,0x13,0x13,0x13}}};
static int tall_width(const char *s){int n=0;while(s[n])n++;return n*6;}
static void tall_text(uint8_t *fb,int x,int y,const char *s){
    for(;*s;s++,x+=6)for(unsigned g=0;g<sizeof tall/sizeof *tall;g++)if(tall[g].c==(*s=='O'?'0':*s))
        for(int r=0;r<9;r++)for(int k=0;k<5;k++)if(tall[g].row[r]>>(4-k)&1)pixel(fb,x+k,y+r,1);
}
static void bracket(uint8_t *fb,int x0,int x1,const char *name){
    int w=textp_width(name)+4,x=(x0+x1-w)/2+1;
    rect(fb,x0,18,x1-x0+1,1,1);rect(fb,x0,18,1,5,1);rect(fb,x1,18,1,5,1);
    rect(fb,x,15,w,7,1);textp(fb,x+2,16,name,0);
}
static void setup_field(uint8_t *fb,int cx,const char *name,char knob,int on,const char *value,const char *small){
    int w=textp_width(name),x=cx-w/2;
    if(on)rect(fb,x-1,24,w+2,7,1);
    textp(fb,x,25,name,!on);
    int big=tall_width(value),all=big+(small[0]?textp_width(small):0);
    x=cx-all/2;tall_text(fb,x,33,value);textp(fb,x+big,37,small,1);
    char k[2]={knob,0};text_base(fb,cx-2,46,k,1,5);
    for(int s=0;s<2;s++){int px=s?cx+5:cx-5,in=s?-1:1;rect(fb,px,47,1,3,1);pixel(fb,px+in,46,1);pixel(fb,px+in,50,1);}
}
static const char *const speed_names[7]={"1/8","1/4","1/2","3/4","1","3/2","2"};
/* 107 PER TRACK, 108 track 0..15, 109 field, 110 length, 111 speed 0..6, 112..113 CHANGE (0 OFF), 114..115 RESET (0 INF) */
static void page_setup_window(uint8_t *fb,const uint8_t *s){
    int own=s[107]!=0,field=s[109],length=clampi(s[110],1,64),change=s[112]|(s[113]<<8),reset=s[114]|(s[115]<<8);
    char steps[4]={0},of[5]="/",room[4]={0};
    istr(steps,length);istr(room,(length+15)/16*16);scat(of,room);
    rect(fb,0,0,128,64,0);rect(fb,0,0,128,8,1);ctext(fb,64,2,"SEQUENCER PAGE SETUP",0);
    const char *speed=speed_names[imin(6,s[111])];
    if(own){
        char name[8]="TRK.",n[4]={0},value[6]={0};istr(n,imin(15,s[108])+1);scat(name,n);
        bracket(fb,18,51,name);bracket(fb,76,118,"PATTERN");
        setup_field(fb,18,"LENGTH",'E',field==0,steps,of);setup_field(fb,51,"SPEED",'F',field==1,speed,"X");
        if(change)istr(value,change);else scat(value,"OFF");
        setup_field(fb,82,"CHANGE",'G',field==2,value,"");
        value[0]=0;if(reset)istr(value,reset);else scat(value,"INF");
        setup_field(fb,113,"RESET",'H',field==3,value,"");
    }else{
        bracket(fb,41,87,"PATTERN");
        setup_field(fb,41,"LENGTH",'E',field==0,steps,of);setup_field(fb,87,"SPEED",'F',field==1,speed,"X");
    }
    ctext(fb,64,57,own?"SHIFT+YES: PER PATTERN":"SHIFT+YES: PER TRACK",1);
}
/* 111..112 the keys that are held. One field for each step key, in the order of core/punch_fx.h */
static const char *const punch_names[16]={"RPT 8","RPT 16","RPT 32","RPT 3","REV","TAPE","LOW","HIGH","OCT-","OCT+","DEC-","DEC+","STUT 8","STUT16","ARP","CRUSH"};
static void punch_window(uint8_t *fb,const uint8_t *s){
    unsigned held=s[111]|((unsigned)s[112]<<8);
    rect(fb,0,0,128,64,0);rect(fb,0,0,128,8,1);ctext(fb,64,2,"PUNCH IN",0);
    for(int i=0;i<16;i++){
        int x=i%4*32,y=9+i/4*14,on=held>>i&1;
        if(on)rect(fb,x+1,y+1,30,12,1);else rrect(fb,x+1,y+1,30,12,0),rframe(fb,x+1,y+1,30,12);
        ctext(fb,x+16,y+5,punch_names[i],!on);
    }
}
/* 10..11 tempo, 109 field, 110 swing 50..80 */
static void tempo_window(uint8_t *fb,const uint8_t *s){
    int swing=clampi(s[110],50,80);char bpm[6]={0},percent[4]={0};
    istr(bpm,(s[10]|(s[11]<<8))/10);istr(percent,swing);
    rect(fb,0,0,128,64,0);rect(fb,0,0,128,8,1);
    ctext(fb,32,2,"TEMPO",0);ctext(fb,96,2,"SWING",0);
    for(int y=0;y<44;y+=2)pixel(fb,64,y,y>=8);
    int digits=0;while(bpm[digits])digits++;
    bigtext(fb,33-digits*15/2,14,bpm,3,1);
    if(s[109]==0)rect(fb,24,35,textp_width("BPM")+2,7,1);
    textp(fb,25,36,"BPM",s[109]!=0);
    for(int i=0;i<3;i++){                         /* three beamed notes, the middle one as late as the swing */
        int x=82+i*13+(i==1?(swing-50)*13/50:0);
        rect(fb,x,15,1,14,1);rect(fb,x-3,28,4,3,1);pixel(fb,x-3,28,0);pixel(fb,x-3,30,0);
    }
    rect(fb,82,14,27,2,1);
    int w=textp_width(percent)+7,x=96-w/2,on=s[109]==1;
    if(on)rect(fb,x-1,35,w+1,7,1);
    textp(fb,x,36,percent,!on);x+=w-6;
    pixel(fb,x,36,!on);pixel(fb,x+4,40,!on);for(int i=0;i<5;i++)pixel(fb,x+4-i,36+i,!on);
    hdots(fb,4,45,120);
    for(int i=0;i<8;i++){                         /* eight sixteenths where they fall */
        int at=8+i*14+(i&1?(swing-50)*28/100:0);
        rect(fb,at,i%4?54:51,2,i%4?5:8,1);
    }
    rect(fb,4,60,120,1,1);
}

/* ---- easing (Q8) ---- */
static const int16_t ease_out[81]={0,22,43,61,78,94,108,121,132,143,153,162,170,177,184,191,196,201,206,210,214,218,221,224,227,230,232,234,236,238,239,241,242,243,244,245,246,247,248,249,249,250,250,251,251,252,252,252,253,253,253,254,254,254,254,254,254,255,255,255,255,255,255,255,255,255,255,255,255,256,256,256,256,256,256,256,256,256,256,256,256};
static const int16_t ease_expo[65]={0,0,0,0,0,0,0,1,1,1,1,1,2,2,3,3,4,5,6,8,10,12,15,18,23,28,35,43,54,67,83,103,128,153,173,189,202,213,221,228,233,238,241,244,246,248,250,251,252,253,253,254,254,255,255,255,255,255,256,256,256,256,256,256,256};
/* 1 - exp(-ms/55) */
static int out_q8(int ms){return ease_out[clampi(ms/5,0,80)];}
static int sin256(int a){a&=255;int i=a>>2,f=a&3,s0=SINT[i],s1=SINT[(i+1)&63];return s0+(s1-s0)*f/4;}
static int cos256(int a){return sin256(a+64);}

/* ---- BURST boot (view 16, bytes 92..93 = ms since power-on) ---- */
static const uint8_t logo_rows[8][5]={{15,8,14,8,15},{8,8,8,8,15},{15,8,14,8,15},{7,8,8,8,7},{7,2,2,2,2},{14,9,14,10,9},{9,9,9,9,6},{17,27,21,17,17}};
static const uint8_t logo_width[8]={4,4,4,4,3,4,4,5};
static int logo_lit(int x,int y){
    if(y<14||y>=29)return 0;
    int r=(y-14)/3,cx=5;
    for(int c=0;c<8;c++){int w=logo_width[c];if(x>=cx&&x<cx+w*3)return (logo_rows[c][r]>>(w-1-(x-cx)/3))&1;cx+=(w+1)*3;}
    return 0;
}
#define BURST_FLASH 110
#define BURST_RING0 50
#define BURST_RING_END 360
#define BURST_GATHER 420
#define BURST_SPREAD 300
#define BURST_DUR 560
static void boot_view(uint8_t *fb,int ms){
    if(ms<BURST_FLASH)disc(fb,64,32,ms*10/BURST_FLASH);
    if(ms>=BURST_RING0&&ms<BURST_RING_END){int p=(ms-BURST_RING0)*256/(BURST_RING_END-BURST_RING0),q=256-p;dial_ring(fb,64,32,6+(((256-q*q*q/65536)*64+128)>>8));}
    int out=out_q8(ms);uint32_t seed=12345u;
    for(int y=0;y<64;y++)for(int x=0;x<128;x++){
        if(!logo_lit(x,y))continue;
        seed=seed*1664525u+1013904223u;int a=(int)(seed>>24);
        seed=seed*1664525u+1013904223u;int sp=26+(int)(seed>>24)*74/256;
        seed=seed*1664525u+1013904223u;int delay=(int)(seed>>24)*BURST_SPREAD/256;
        int dist=sp*out;
        int ex=(64<<8)+((cos256(a)*dist)>>8),ey=(32<<8)+((((sin256(a)*dist)>>8)*154)>>8);
        int p=clampi((ms-BURST_GATHER-delay)*256/BURST_DUR,0,256),i=p>>2,k=i>=64?256:ease_expo[i]+(((ease_expo[i+1]-ease_expo[i])*(p&3))>>2);
        int px=ex+((((x<<8)-ex)*k)>>8),py=ey+((((y<<8)-ey)*k)>>8);
        pixel(fb,(px+128)>>8,(py+128)>>8,1);
    }
}

/* ---- machine picker (view 2) ----
 * 3 machine on the track; 41 bit0 style (0 TABS, 1 CAROUSEL), bit1 sort (0 SOUND, 1 ENGINE); 42 machine ID under the cursor;
 * 43 machine ID under the cursor before the last move; 44 time since that move in 10 ms (255 settled); 91 time since YES in 10 ms
 * (255 none); toast 99..101. */
#define MACHINE_COUNT ((int)(sizeof machines/sizeof *machines))
static const char *const pick_tabs[2][7]={{"KICK","SNARE","TOM","HAT","CYMBAL","PERC","SYNTH"},{"TRX","EFM","PI","808","M2K",0,0}};
static const int pick_tab_count[2]={7,5};
static const char *const fam_order[11]={"TRX","EFM","PI","808","BOHM","FM+","GND","SID","SWAV","DIGI","VOX"};
static const char *const short_names[][2]={{"BD","KICK"},{"B2","KICK 2"},{"SD","SNARE"},{"XT","TOM"},{"MT","TOM"},{"CP","CLAP"},{"RS","RIM"},{"CB","COWBELL"},
    {"CH","CL HAT"},{"OH","OP HAT"},{"HH","HIHAT"},{"CY","CYMBAL"},{"RC","RIDE"},{"CC","CRASH"},{"MA","MARACAS"},{"CL","CLAVES"},{"XC","CONGA"},{"ML","METAL"},
    {"STAT","STATIC"},{"PAR","PARALLEL"},{"DYN","DYNAMIC"},{"SIN","SINE"},{"NOIS","NOISE"},{"PERC","PERC"},{"6581","6581"},{"SAW","SAW"},{"PUL","PULSE"},
    {"ENS","ENSEMBLE"},{"WAV","WAVE"},{"LT","LO TOM"},{"HT","HI TOM"},{"LC","LO CONGA"},{"MC","MD CONGA"},{"HC","HI CONGA"},{"6","VOX 6"},{"KICK","KICK"}};
static const uint8_t icons[7][7]={{0x3e,0x41,0x49,0x5d,0x49,0x41,0x3e},{0x41,0x22,0x14,0x7f,0x55,0x55,0x7f},{0x3e,0x7f,0x41,0x41,0x3e,0x14,0x22},
    {0x3e,0x08,0x3e,0x08,0x08,0x08,0x2a},{0x08,0x3e,0x7f,0x08,0x08,0x08,0x1c},{0x0e,0x1f,0x1f,0x0e,0x10,0x20,0x40},{0x00,0x30,0x48,0x49,0x05,0x02,0x00}};
static void icon(uint8_t *fb,int x,int y,int cat,int on,int s){
    for(int r=0;r<7;r++)for(int k=0;k<7;k++)if(icons[cat][r]&(0x40>>k))rect(fb,x+k*s,y+r*s,s,s,on);
}
static int is_md(const char *f){return streq(f,"TRX")||streq(f,"EFM")||streq(f,"PI")||streq(f,"808");}
static int sound_of(int m){
    const char *f=machines[m].family,*r=machines[m].role;
    if(streq(f,"BOHM"))return 0;
    if(!is_md(f))return 6;
    if(streq(r,"BD")||streq(r,"B2")||streq(r,"KICK"))return 0;
    if(streq(r,"SD"))return 1;
    if(streq(r,"XT")||streq(r,"MT")||streq(r,"XC")||streq(r,"LT")||streq(r,"HT"))return 2;
    if(streq(r,"CH")||streq(r,"OH")||streq(r,"HH"))return 3;
    if(streq(r,"CY")||streq(r,"RC")||streq(r,"CC"))return 4;
    if(streq(r,"CP")||streq(r,"RS")||streq(r,"CB")||streq(r,"MA")||streq(r,"CL")||streq(r,"ML")||streq(r,"LC")||streq(r,"MC")||streq(r,"HC"))return 5;
    return 6;
}
static int engine_of(int m){const char *f=machines[m].family;return streq(f,"TRX")?0:streq(f,"EFM")?1:streq(f,"PI")?2:streq(f,"808")?3:4;}
static int tab_of(int m,int sort){return sort?engine_of(m):sound_of(m);}
static int fam_rank(int m){for(int i=0;i<11;i++)if(streq(machines[m].family,fam_order[i]))return i;return -1;}
static const char *short_of(int m){for(unsigned i=0;i<sizeof short_names/sizeof *short_names;i++)if(streq(machines[m].role,short_names[i][0]))return short_names[i][1];return machines[m].role;}
/* One strip of machines[] indices, tab by tab; inside a tab by family order then ID. */
static int picker_strip(int sort,int *out){
    int order[MACHINE_COUNT],n=0;
    for(int i=0;i<MACHINE_COUNT;i++){
        int j=n++;
        while(j>0){int p=order[j-1],d=fam_rank(p)-fam_rank(i);if(d<0||(d==0&&machines[p].id<machines[i].id))break;order[j]=p;--j;}
        order[j]=i;
    }
    int k=0;for(int t=0;t<pick_tab_count[sort];t++)for(int i=0;i<n;i++)if(tab_of(order[i],sort)==t)out[k++]=order[i];
    return k;
}
static int index_of_id(int id){for(int i=0;i<MACHINE_COUNT;i++)if(machines[i].id==id)return i;return -1;}
static int strip_pos(const int *L,int n,int m){for(int i=0;i<n;i++)if(L[i]==m)return i;return -1;}
#define PICK_X0 20
static void tab_row(uint8_t *fb,int sort,int active,int previous,int decay){
    int xs[7],x=0,count=pick_tab_count[sort],left=PICK_X0+12;
    rect(fb,PICK_X0,0,108,8,1);
    for(int t=0;t<count;t++){xs[t]=x;x+=textp_width(pick_tabs[sort][t])+7;}
    int span=imax(0,x-96);
    int want_a=clampi(xs[active]+(textp_width(pick_tabs[sort][active])+6)/2-48,0,span);
    int want_p=clampi(xs[previous]+(textp_width(pick_tabs[sort][previous])+6)/2-48,0,span);
    int tab_x=want_a+(want_p-want_a)*decay/256;
    for(int i=0;i<count;i++){
        const char *c=pick_tabs[sort][i];int tx=left+xs[i]-tab_x+3;if(tx-3<left||tx>130)continue;
        if(i==active){rect(fb,tx-3,1,textp_width(c)+6,7,0);pixel(fb,tx-3,1,1);pixel(fb,tx+textp_width(c)+2,1,1);}
        textp(fb,tx,2,c,i==active);
    }
    rect(fb,PICK_X0,0,12,8,1);rect(fb,PICK_X0+11,1,1,6,0);
    if(!sort){rect(fb,PICK_X0+3,2,1,4,0);rect(fb,PICK_X0+1,5,2,2,0);rect(fb,PICK_X0+4,2,2,1,0);rect(fb,PICK_X0+6,2,1,4,0);rect(fb,PICK_X0+4,5,2,2,0);}
    else{rect(fb,PICK_X0+2,2,7,4,0);rect(fb,PICK_X0+3,3,5,2,1);pixel(fb,PICK_X0+3,1,0);pixel(fb,PICK_X0+7,1,0);pixel(fb,PICK_X0+3,6,0);pixel(fb,PICK_X0+7,6,0);}
}
static int picker_view(uint8_t *fb,const uint8_t *s){
    int assigned=index_of_id(s[3]);
    if(assigned<0){text(fb,4,25,"UNKNOWN MACHINE",1,5);return -2;}
    header_for(fb,s,machines[assigned].family,machines[assigned].role);
    int style=s[41]&1,sort=(s[41]>>1)&1,L[MACHINE_COUNT],n=picker_strip(sort,L);
    int cur=strip_pos(L,n,index_of_id(s[42]));if(cur<0)cur=strip_pos(L,n,assigned);
    int prev=strip_pos(L,n,index_of_id(s[43]));if(prev<0||s[44]==255)prev=cur;
    int decay=s[44]==255?0:256-out_q8(s[44]*10);
    int cm=L[cur],tab=tab_of(cm,sort),ptab=tab_of(L[prev],sort);
    tab_row(fb,sort,tab,ptab,decay);
    int flash_ms=s[91]*10,flashing=s[91]!=255&&flash_ms<240&&((flash_ms/60)&1)==0;
    int in_tab[MACHINE_COUNT],cnt=0,k=0;
    for(int i=0;i<n;i++)if(tab_of(L[i],sort)==tab){if(L[i]==cm)k=cnt;in_tab[cnt++]=L[i];}
    if(!style){
        int first=clampi(k-2,0,imax(0,cnt-5));
        for(int r=0;r<5&&first+r<cnt;r++){
            int i=first+r,m=in_tab[i],y=10+r*11,on=i==k,ink=!on;
            if(on)rrect(fb,PICK_X0,y,101,9,1);
            icon(fb,PICK_X0+2,y+1,sound_of(m),ink,1);
            const char *a=sort?short_of(m):machines[m].family,*b=sort?"":short_of(m);
            textp(fb,PICK_X0+12,y+2,a,ink);if(b[0])textp(fb,PICK_X0+12+imax(19,textp_width(a)+5),y+2,b,ink);
            if(sort&&engine_of(m)==4)textp(fb,PICK_X0+90-textp_width(machines[m].family),y+2,machines[m].family,ink);
            if(m==assigned)rect(fb,PICK_X0+95,y+3,3,3,ink);
        }
        if(cnt>5)scrollbar(fb,123,10,53,cnt,k,5);
        if(flashing&&cm==assigned)invert(fb,PICK_X0,10+(k-first)*11,101,9);
    }else{
        const int P=44,cx=74;int pos=cur*P+(prev-cur)*P*decay/256,mid=pos/P;
        for(int i=imax(0,mid-3);i<=imin(n-1,mid+3);i++){
            int x=cx+i*P-pos,d=iabs(x-cx),m=L[i];if(x<PICK_X0-12||x>140)continue;
            int cat=sound_of(m);
            if(d<14){
                char r[5];int rl=0;while(rl<4&&machines[m].role[rl]){r[rl]=machines[m].role[rl];rl++;}r[rl]=0;
                int len=0;while(r[len])len++;int sc=len>2?2:3,w=len*5*sc-sc;
                icon(fb,x-7,11,cat,1,2);bigtext(fb,x-w/2,sc==3?28:30,r,sc,1);
                if(m==assigned)rframe(fb,x-23,9,46,36);
            }else{
                icon(fb,x-3,22,cat,1,1);ctext(fb,x,32,machines[m].role,1);
                if(m==assigned)rframe(fb,x-9,19,18,21);
            }
            if(i+1<n&&tab_of(L[i+1],sort)!=tab_of(m,sort)){int bx=x+P/2;if(bx>PICK_X0&&bx<128)for(int yy=12;yy<44;yy+=2)pixel(fb,bx,yy,1);}
        }
        rect(fb,18,9,2,40,0);
        char name[24];name[0]=0;scat(name,machines[cm].family);scat(name," ");scat(name,short_of(cm));ctext(fb,cx,48,name,1);
        int dx=imin(6,96/imax(1,cnt)),x0=cx-(cnt-1)*dx/2;
        for(int i=0;i<cnt;i++){
            if(i==k)rect(fb,x0+i*dx-1,56,3,3,1);else pixel(fb,x0+i*dx,57,1);
            if(in_tab[i]==assigned&&i!=k){pixel(fb,x0+i*dx,55,1);pixel(fb,x0+i*dx,59,1);}
        }
        if(flashing)invert(fb,cx-23,9,46,36);
    }
    toast_overlay(fb,s);
    return 0;
}

/* ---- SETTINGS (view 17) ----
 * 92 screen (0 SETTINGS, 1 PATTERN, 2 SYSTEM, 3 RENAME); 93 cursor (list row, PATTERN cell row*2+column, RENAME character);
 * 94 first visible row; 95 confirm open; 96 confirm on OK; 97 picker style; 98 boot animation; 107..118 RENAME characters;
 * 119 wheel direction (1 up, 2 down); 120 time since the wheel turned and 121 time since SHIFT+YES (10 ms, 255 none);
 * panel look 122 display (0..9), 123 screen saver (0 OFF, 1, 5, 15 MIN), 124 LEDs (0..9), 125 LED colours (0..7);
 * slide between levels 126 direction (0 none, 1 deeper, 2 back), 127 its age (10 ms, done at 14), 128..130 the screen,
 * cursor and first row it left. Frame time 87..89, toast 99..101. */
static const char name_chars[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./:";
#define NAME_CHAR_COUNT 41
#define NAME_LEN 12
static const char *const root_items[4]={"PROJECT","PATTERN","RENAME","SYSTEM"};   /* PROJECT only when byte 132 bit 0 says there are projects */
#define PROJECT_COUNT 7
static const char *const project_items[PROJECT_COUNT]={"SAVE","SAVE AS","LOAD","NEW","RENAME","PROTECT","DELETE"};
static const char *const browse_titles[4]={"SAVE AS","LOAD PROJECT","NEW PROJECT","DELETE PROJECT"},*const browse_ok[4]={"SAVE","LOAD","NEW","DELETE"};
static const char *const name_titles[6]={"RENAME","SAVE AS","NEW PROJECT","RENAME PROJECT","SAVE PRESET","SAVE KIT"};
#define SYSTEM_COUNT 8
static const char *const system_items[SYSTEM_COUNT]={"DISPLAY","SCREEN SAVER","LEDS","COLOURS","PICKER","BOOT ANIM","KNOB SPEED","VERSION"};
static const char *const saver_names[4]={"OFF","1 MIN","5 MIN","15 MIN"};
static const char *const colour_names[8]={"CITRUS","EMBER","AMBER","LAGOON","ICE","DUSK","MINT","RAINBOW"};
static const char *const picker_styles[2]={"TABS","CAROUSEL"},*const boot_styles[2]={"OFF","BURST"};
static const char *const pattern_rows[3]={"ALL","KIT","SEQ"},*const pattern_cols[2]={"SAVE","RELOAD"},*const pattern_what[3]={"WHOLE PATTERN","KIT DATA","SEQUENCE DATA"};
#define FIRMWARE_VERSION "0.1.0"
static void chev_r(uint8_t *fb,int x,int y,int on){for(int i=0;i<3;i++){pixel(fb,x+i,y+i,on);pixel(fb,x+i,y+4-i,on);}}
static void chev_l(uint8_t *fb,int x,int y,int on){for(int i=0;i<3;i++){pixel(fb,x+2-i,y+i,on);pixel(fb,x+2-i,y+4-i,on);}}
static void tri_r(uint8_t *fb,int x,int y,int on){rect(fb,x,y,1,5,on);rect(fb,x+1,y+1,1,3,on);pixel(fb,x+2,y+2,on);}
static void tri_l(uint8_t *fb,int x,int y,int on){rect(fb,x+2,y,1,5,on);rect(fb,x+1,y+1,1,3,on);pixel(fb,x,y+2,on);}
static void title_bar(uint8_t *fb,const char *title,const char *right,int back){
    int x=3;rect(fb,0,0,128,8,1);
    if(back){chev_l(fb,2,1,0);x=8;}
    textp(fb,x,2,title,0);if(right&&right[0])textr(fb,125,2,right,0);
}
static void list_frame(uint8_t *fb,const char *title,const char *const *items,int count,int sel,int first,int back){
    char right[8];right[0]=0;istr(right,sel+1);scat(right,"/");{char c[4];istr(c,count);scat(right,c);}
    title_bar(fb,title,right,back);
    for(int r=0;r<5;r++){int i=first+r;if(i>=count)break;int y=10+r*11,on=i==sel;
        if(on)rrect(fb,0,y,121,9,1);
        textp(fb,4,y+2,items[i],!on);}
    if(count>5)scrollbar(fb,123,10,53,count,sel,5);
}
/* A SYSTEM value at the right of its row; returns where it starts. Levels: ten bars, filled up to the value. */
static int system_value(uint8_t *fb,const uint8_t *s,int i,int y,int ink){
    const int speed=s[91]>=1&&s[91]<=10?s[91]-1:5;
    if(i==0||i==2||(i==6&&speed)){int v=imin(9,i==6?speed:s[i?124:122]),x=113-39+1;
        for(int k=0;k<10;k++){if(k<=v)rect(fb,x+k*4,y+2,3,5,ink);else rect(fb,x+k*4,y+6,3,1,ink);}
        return x;}
    const char *v=i==1?saver_names[s[123]&3]:i==3?colour_names[s[125]&7]:i==4?picker_styles[s[97]&1]:i==6?"OFF":boot_styles[s[98]&1];
    int x=113-textp_width(v)+1;textp(fb,x,y+2,v,ink);return x;
}
static void confirm_box(uint8_t *fb,const char *title,const char *line,const char *chip,const char *ok,int sel){
    const int y0=4;window_chrome(fb,12,y0,100,52,title);
    ctext(fb,62,y0+14,line,1);
    int cy=y0+23,cw=textp_width(chip)+10;rrect(fb,62-cw/2,cy,cw,9,1);ctext(fb,62,cy+2,chip,0);
    for(int i=0;i<2;i++){int x=20+i*44,on=sel==i,y=y0+37;
        if(on){rframe(fb,x-2,y-2,48,13);rrect(fb,x,y,44,9,1);}else rframe(fb,x,y,44,9);
        ctext(fb,x+22,y+2,i?ok:"CANCEL",!on);}
}
/* Long lists send only their five visible rows: twelve characters each in bytes 12..35 and 50..85, flags in 102..106
 * (bit 0 used, 1 protected, 2 loaded). */
static void row_text(char out[NAME_LEN+1],const uint8_t *s,int r){
    for(int k=0;k<NAME_LEN;k++){int i=r*NAME_LEN+k,c=s[i<24?12+i:26+i];out[k]=c>=32&&c<127?(char)c:' ';}
    out[NAME_LEN]=0;for(int k=NAME_LEN-1;k>=0&&out[k]==' ';k--)out[k]=0;
}
static void lock_icon(uint8_t *fb,int x,int y,int on){rect(fb,x+1,y,3,1,on);pixel(fb,x+1,y+1,on);pixel(fb,x+3,y+1,on);rect(fb,x,y+2,5,3,on);}
static void long_list(uint8_t *fb,const uint8_t *s,const char *title,int count,int sel,int first){
    char right[12]={0},c[6]={0};istr(right,count?sel+1:0);scat(right,"/");istr(c,count);scat(right,c);
    title_bar(fb,title,right,1);
    for(int r=0;r<5;r++){
        int i=first+r,y=10+r*11,on=i==sel;if(i>=count)break;
        char name[NAME_LEN+1],num[6]={0};row_text(name,s,r);
        if(on)rrect(fb,0,y,121,9,1);
        if(i<9)scat(num,"0");
        if(i<99)scat(num,"0");
        istr(c,i+1);scat(num,c);textp(fb,4,y+2,num,!on);
        if(s[102+r]&1)textp(fb,24,y+2,name,!on);else hdots_ink(fb,24,y+4,31,!on);
        if(s[102+r]&2)lock_icon(fb,104,y+2,!on);
        if(s[102+r]&4)rect(fb,113,y+3,3,3,!on);
    }
    if(count>5)scrollbar(fb,123,10,53,count,sel,5);
}
static void name_text(char out[NAME_LEN+1],const uint8_t *s){
    for(int k=0;k<NAME_LEN;k++){int c=s[107+k];out[k]=c>32&&c<127?(char)c:' ';}
    out[NAME_LEN]=0;for(int k=NAME_LEN-1;k>=0&&out[k]==' ';k--)out[k]=0;
}
static int name_char_index(int c){for(int i=0;i<NAME_CHAR_COUNT;i++)if(name_chars[i]==c)return i;return -1;}
static int settings_screen(uint8_t *fb,const uint8_t *s,int screen,int sel,int first){
    if(screen==0){
        int skip=!(s[132]&1),n=4-skip,row=imin(sel,n-1),top=imin(first,n-1);
        list_frame(fb,"SETTINGS",root_items+skip,n,row,top,0);
        for(int r=0;r<5;r++){int i=top+r;if(i>=n)break;chev_r(fb,114,10+r*11+2,i!=row);}
    }else if(screen==2){
        int row=imin(sel,SYSTEM_COUNT-1),top=imin(first,SYSTEM_COUNT-5);
        list_frame(fb,"SYSTEM",system_items,SYSTEM_COUNT,row,top,1);
        for(int r=0;r<5;r++){int i=top+r,y=10+r*11,on=i==row,ink=!on;
            if(i==SYSTEM_COUNT-1){textr(fb,116,y+2,FIRMWARE_VERSION,ink);continue;}
            int x=system_value(fb,s,i,y,ink);if(on){tri_l(fb,x-5,y+2,0);tri_r(fb,116,y+2,0);}
        }
    }else if(screen==1){
        int r0=imin(2,sel>>1),c0=sel&1;char foot[32];foot[0]=0;
        title_bar(fb,"PATTERN","",1);
        for(int c=0;c<2;c++)for(int r=0;r<3;r++){
            int x=26+c*50,y=11+r*13,on=r==r0&&c==c0;
            if(on)rrect(fb,x,y,48,11,1);else rframe(fb,x,y,48,11);
            ctext(fb,x+24,y+3,pattern_cols[c],!on);
        }
        for(int r=0;r<3;r++){int y=11+r*13;textp(fb,2,y+3,pattern_rows[r],1);if(r==r0)rect(fb,2,y+9,textp_width(pattern_rows[r]),1,1);}
        rect(fb,0,52,128,1,1);
        scat(foot,pattern_cols[c0]);scat(foot," ");scat(foot,pattern_what[r0]);ctext(fb,64,56,foot,1);
        if(s[95]){char title[16];title[0]=0;scat(title,pattern_cols[c0]);scat(title," PATTERN");
            confirm_box(fb,title,c0?"REVERT TO SAVED COPY":"WRITE THE SAVED COPY",pattern_what[r0],pattern_cols[c0],s[96]&1);}
    }else if(screen==3){
        int cur=imin(NAME_LEN-1,sel),scr=s[121]*10;unsigned t=s[87]|((unsigned)s[88]<<8)|((unsigned)s[89]<<16);
        char right[8];right[0]=0;istr(right,cur+1);scat(right,"/12");
        title_bar(fb,name_titles[imin(first,5)],right,1);
        char ch[NAME_LEN];
        for(int i=0;i<NAME_LEN;i++){int c=s[107+i];ch[i]=c>=32&&c<127&&name_char_index(c)>=0?(char)c:' ';}
        for(int i=0;i<NAME_LEN;i++){
            char c=ch[i];int on=i==cur,x=5+i*10,y=25;
            if(s[121]!=255&&scr<100+i*20&&c!=' ')c=name_chars[1+(int)((unsigned)(i*7)+(t/40)*13)%36];
            if(on)rrect(fb,x-1,y-2,10,14,1);
            if(c!=' '){char str[2]={c,0};bigtext(fb,x,y,str,2,!on);}
            if(!on)hdots_ink(fb,x,y+12,8,1);
        }
        int ci=name_char_index(ch[cur]),cx=5+cur*10+2;
        int lift=s[120]!=255&&s[120]<9?(s[119]==1?1:s[119]==2?-1:0):0;
        for(int k=0;k<2;k++){
            char c=name_chars[(ci+(k?NAME_CHAR_COUNT-1:1))%NAME_CHAR_COUNT];int y=(k?42:15)-lift;
            if(c==' ')hdots_ink(fb,cx,y+4,4,1);else{char str[2]={c,0};text_base(fb,cx,y,str,1,5);}
        }
        rect(fb,0,52,128,1,1);
        textp(fb,3,56,"SHIFT+YES RANDOM",1);
        textr(fb,124,56,"YES DONE",1);
    }else if(screen==4){
        int row=imin(sel,PROJECT_COUNT-1),top=imin(first,PROJECT_COUNT-5);
        list_frame(fb,"PROJECT",project_items,PROJECT_COUNT,row,top,1);
        for(int r=0;r<5;r++){int i=top+r,y=10+r*11,ink=i!=row;
            if(i==0)textr(fb,116,y+2,s[132]&2?"CHANGED":"SAVED",ink);
            else if(i==5)textr(fb,116,y+2,s[132]&4?"ON":"OFF",ink);
            else chev_r(fb,114,y+2,ink);}
    }else if(screen==5){
        int mode=s[131]&3;
        long_list(fb,s,browse_titles[mode],128,imin(sel,127),imin(first,123));
        if(s[95]){char chip[NAME_LEN+1];name_text(chip,s);
            confirm_box(fb,browse_titles[mode],mode==0?"REPLACE PROJECT":mode==3?"CANNOT BE UNDONE":"DISCARD CHANGES TO",chip,browse_ok[mode],s[96]&1);}
    }else{text(fb,4,25,"UNKNOWN VIEW",1,5);return -3;}
    return 0;
}
/* ---- PRESETS (view 18): the preset library, or the kits (98). 7 step that YES locks (255: the whole track). 92..93 cursor, 94 | 97<<8 first row, 108..109 count, 95 confirm open, 96 on OK;
 * rows as in long_list, 107..118 are only read while the confirmation is open and then hold the name (the count is not drawn). ---- */
static int presets_view(uint8_t *fb,const uint8_t *s){
    if(s[95]){char chip[NAME_LEN+1];name_text(chip,s);title_bar(fb,s[98]?"KITS":"PRESETS","",1);confirm_box(fb,s[98]?"DELETE KIT":"DELETE PRESET","CANNOT BE UNDONE",chip,"DELETE",s[96]&1);}
    else{
        int count=imin(2048,s[108]|(s[109]<<8)),sel=imin(s[92]|(s[93]<<8),count?count-1:0),first=imin(s[94]|(s[97]<<8),2047);
        char title[24]="LOCK STEP ",step[4]={0};
        if(s[7]<64){istr(step,s[7]+1);scat(title,step);}
        long_list(fb,s,s[98]?"KITS":s[7]<64?title:"PRESETS",count,sel,first);
        if(!count){ctext(fb,64,26,"NO PRESETS YET",1);ctext(fb,64,37,"SHIFT+YES SAVES THIS SOUND",1);}
    }
    toast_overlay(fb,s);
    return 0;
}
/* Moving between levels slides the new screen in over 140 ms: from the right going deeper, from the left going back.
 * A page of the frame buffer holds one byte per column, so the slide moves whole bytes. */
static int settings_view(uint8_t *fb,const uint8_t *s){
    static uint8_t now_shown[MD_DISPLAY_BYTES],left_behind[MD_DISPLAY_BYTES];
    int result=settings_screen(fb,s,s[92],s[93],s[94]);
    if(!result&&(s[126]==1||s[126]==2)&&s[127]<14&&s[128]<=5){
        for(int i=0;i<MD_DISPLAY_BYTES;i++){now_shown[i]=fb[i];left_behind[i]=0;}
        settings_screen(left_behind,s,s[128],s[129],s[130]);
        int d=s[126]==1?1:-1,off=d*(128-128*s[127]*10/140);
        for(int p=0;p<8;p++)for(int x=0;x<128;x++){int nx=x-off,ox=nx+d*128;
            fb[p*128+x]=nx>=0&&nx<128?now_shown[p*128+nx]:ox>=0&&ox<128?left_behind[p*128+ox]:0;}
    }
    toast_overlay(fb,s);
    return result;
}
#endif
