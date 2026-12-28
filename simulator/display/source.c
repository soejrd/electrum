/* SPDX-License-Identifier: MIT
 * Freestanding integer-only SOURCE renderer. No heap, libc, platform or music APIs.
 * Framebuffer: SSD130x-style vertical pages, out[(y/8)*128+x] bit(y%8).
 */
#include "source.h"
#include "font.h"
#include "metadata.h"
static uint8_t input[MD_DISPLAY_STATE_BYTES], framebuffer[MD_DISPLAY_BYTES];
uint8_t *md_state_ptr(void) { return input; }
uint8_t *md_framebuffer_ptr(void) { return framebuffer; }
int md_render(void) { return md_source_render(input, framebuffer); }
static void pixel(uint8_t *fb, int x, int y, int on) {
    if (x<0 || x>=128 || y<0 || y>=64) return;
    uint8_t bit=(uint8_t)(1u<<(y&7));
    if(on) fb[(y>>3)*128+x] |= bit; else fb[(y>>3)*128+x] &= (uint8_t)~bit;
}
static void rect(uint8_t *fb,int x,int y,int w,int h,int on) {
    for(int j=0;j<h;j++) for(int i=0;i<w;i++) pixel(fb,x+i,y+j,on);
}
static int glyph(char c) {
    if(c>='A'&&c<='Z') return c-'A';
    if(c>='0'&&c<='9') return 26+c-'0';
    return c=='-'?36:c==':'?37:c=='/'?38:c=='.'?39:-1;
}
static void text_base(uint8_t *fb,int x,int y,const char *s,int on,int advance) {
    for(int n=0;s[n];n++) { int g=glyph(s[n]); if(g<0) continue;
        for(int r=0;r<5;r++) for(int c=0;c<4;c++)
            if(label_font[g][r] & (1u<<(3-c))) pixel(fb,x+n*advance+c,y+r,on);
    }
}
/* Proportional text: each glyph is trimmed to its ink columns with a constant 1px gap. Unknown characters are skipped. */
static int ink(char c,const uint8_t **rows,int *mn,int *mx){
    static const uint8_t plus[5]={0,2,7,2,0};
    if(c=='+'){*rows=plus;*mn=1;*mx=3;return 1;}
    if(c==' '){*rows=0;*mn=0;*mx=2;return 1;}
    int g=glyph(c); if(g<0) return 0;
    *rows=label_font[g];*mn=3;*mx=0;
    for(int r=0;r<5;r++) for(int k=0;k<4;k++) if(label_font[g][r]&(1u<<(3-k))){if(k<*mn)*mn=k;if(k>*mx)*mx=k;}
    return 1;
}
static int textp_width(const char *s){
    int w=0,first=1;const uint8_t *rows;int mn,mx;
    for(int n=0;s[n];n++){if(!ink(s[n],&rows,&mn,&mx))continue;w+=(first?0:1)+mx-mn+1;first=0;}
    return w;
}
static void textp(uint8_t *fb,int x,int y,const char *s,int on){
    const uint8_t *rows;int mn,mx;
    for(int n=0;s[n];n++){
        if(!ink(s[n],&rows,&mn,&mx))continue;
        if(rows)for(int r=0;r<5;r++)for(int k=mn;k<=mx;k++)if(rows[r]&(1u<<(3-k)))pixel(fb,x+k-mn,y+r,on);
        x+=mx-mn+2;
    }
}
/* Label text (advance 5) is proportional everywhere; compact numbers (advance 4) keep the fixed font. */
static void text(uint8_t *fb,int x,int y,const char *s,int on,int advance) {
    if(advance==5)textp(fb,x,y,s,on);else text_base(fb,x,y,s,on,advance);
}
static void rrect(uint8_t *fb,int x,int y,int w,int h,int on){
    rect(fb,x,y,w,h,on);
    if(w>2&&h>2){int c=!on;pixel(fb,x,y,c);pixel(fb,x+w-1,y,c);pixel(fb,x,y+h-1,c);pixel(fb,x+w-1,y+h-1,c);}
}
static void invert(uint8_t *fb,int x,int y,int w,int h){
    for(int yy=y;yy<y+h;yy++)for(int xx=x;xx<x+w;xx++)if(xx>=0&&xx<128&&yy>=0&&yy<64)fb[(yy>>3)*128+xx]^=(uint8_t)(1u<<(yy&7));
}
/* Picker-style scrollbar: checkerboard track, hollow 5px thumb. */
static void scrollbar(uint8_t *fb,int x,int y,int h,int count,int cursor,int visible){
    for(int j=0;j<h;j++)for(int i=1;i<=3;i++)if((i+j)&1)pixel(fb,x+i,y+j,1);
    int th=count<=visible?h:(h*visible/count>7?h*visible/count:7),t=count<=visible?0:(h-th)*cursor/(count-1);
    rect(fb,x,y+t,5,th,0);
    rect(fb,x,y+t,5,1,1);rect(fb,x,y+t+th-1,5,1,1);rect(fb,x,y+t+1,1,th-2,1);rect(fb,x+4,y+t+1,1,th-2,1);
}
static int number_string(unsigned v,char s[4]) {
    int n=0; if(v>999) v=999;
    if(v>=100) s[n++]=(char)('0'+v/100);
    if(v>=10) s[n++]=(char)('0'+(v/10)%10);
    s[n++]=(char)('0'+v%10); s[n]=0; return n;
}
static void number(uint8_t *fb,int centre,int y,unsigned value,int on) {
    char s[4]; int n=number_string(value,s); text(fb,centre-(n*4-1)/2-1,y,s,on,4);
}
/* All parameter text is centered and fitted to its 24px slot. Enumerations
 * use this same path both while editing and after the highlight expires. */
static void parameter_text(uint8_t *fb,int centre,int y,const char *label,int on) {
    textp(fb,centre-textp_width(label)/2,y,label,on);
}
/* The hundredths of the edited value, or -1 when it is a whole one (byte 91). */
static int hundredths(const uint8_t *s){return s[0]>=6&&s[91]>=1&&s[91]<=100?s[91]-1:-1;}
static int exact_string(unsigned value,int minus,char label[9]){
    int n=0;if(minus)label[n++]='-';
    n+=number_string(value/100,label+n);label[n++]='.';label[n++]=(char)('0'+value/10%10);label[n++]=(char)('0'+value%10);label[n]=0;return n;
}
static void frequency(uint8_t *fb,int centre,int y,unsigned hz,int on) {
    if(hz==65535){parameter_text(fb,centre,y,"OPEN",on);return;}
    char label[7],digits[4];int n=0;
    if(hz<1000){n=number_string(hz,digits);for(int i=0;i<n;i++)label[i]=digits[i];label[n++]='H';label[n++]='Z';}
    else {
        unsigned parts=(hz+5)/10;n=number_string(parts/100,digits);
        for(int i=0;i<n;i++)label[i]=digits[i];
        label[n++]='K';label[n++]=(char)('0'+parts/10%10);label[n++]=(char)('0'+parts%10);
    }
    label[n]=0;parameter_text(fb,centre,y,label,on);
}
/* Raster silhouette traced geometrically from the supplied 17x17 knob outline. */
static const uint32_t circle[17]={0x7c0,0x1830,0x2008,0x4004,0x8002,0x8002,0x10001,
 0x10001,0x10001,0x10001,0x10001,0x8002,0x8002,0x4004,0x2008,0x1830,0x7c0};
/* Potentiometer sweep: 225 degrees through top to -45 degrees. */
static const int8_t needle[17][2]={{-5,5},{-6,3},{-7,0},{-6,-3},{-5,-5},{-3,-6},
 {-2,-7},{-1,-7},{0,-7},{1,-7},{2,-7},{3,-6},{5,-5},{6,-3},{7,0},{6,3},{5,5}};
static void knob(uint8_t *fb,int cx,int cy,int value) {
    for(int y=0;y<17;y++) for(int x=0;x<17;x++) if(circle[y]&(1u<<x)) pixel(fb,cx-8+x,cy-8+y,1);
    int n=value*16/127,dx=needle[n][0],dy=needle[n][1];
    int steps=(dx<0?-dx:dx)>(dy<0?-dy:dy)?(dx<0?-dx:dx):(dy<0?-dy:dy);
    for(int i=0;i<=steps;i++)pixel(fb,cx+dx*i/steps,cy+dy*i/steps,1);
}
#include "dials.h"
#include "pages.h"
#include "seq.h"
/* Locked track header, 18px wide: track number, two-line voice name, volume bar and delay/reverb send bars. */
static int lit(int v,int n){return (v*n+126)/127;}
static void track_header(uint8_t *fb,int track,const char *family,const char *role,int vol,int delay,int reverb){
    if(track>99)track=99;
    rect(fb,0,0,18,12,1);
    int digits[2]={track/10,track%10};
    for(int n=0;n<2;n++)for(int r=0;r<5;r++)for(int c=0;c<3;c++)
        if(label_font[26+digits[n]][r]&(1u<<(2-c)))rect(fb,1+n*7+c*2,1+r*2,2,2,0);
    rect(fb,0,14,18,13,1);
    textp(fb,1,15,family,0);textp(fb,1,21,role,0);
    int k=lit(vol,12);
    for(int i=0;i<12;i++){int y=62-i*3;if(i<k)rect(fb,0,y,8,2,1);else{pixel(fb,0,y,1);pixel(fb,7,y,1);}}
    const int sends[2]={delay,reverb};
    for(int col=0;col<2;col++){int kk=lit(sends[col],11);for(int i=0;i<kk;i++)rect(fb,11+col*4,61-i*3,2,3,1);}
}
static void header_for(uint8_t *fb,const uint8_t *s,const char *family,const char *role){
    track_header(fb,s[2],family,role,s[36]>127?0:s[36],s[37]>127?0:s[37],s[38]>127?0:s[38]);
}
/* View definitions share the parameter-grid layout; future settings/list views
 * get their own renderer rather than masquerading as machine parameters. */
struct parameter_format { const char *const *choices; unsigned count; };
struct parameter_view { const char *title; int count; const char *const *labels; const struct parameter_format *formats; };
static const char *const trigger_labels[]={"ROOT","VEL","LEN","COND"};
static const char *const amp_labels[]={"ATK","DEC","CURV","TYPE","AMF","AMD","PAN","VOL"};
static const char *const amp_modes[]={"ONE","GATE","LOOP"};
static const struct parameter_format amp_formats[]={{0,0},{0,0},{0,0},{amp_modes,3},{0,0},{0,0},{0,0},{0,0}};
static const struct parameter_view amp_view={"AMP",8,amp_labels,amp_formats};
static const char *const filter_labels[]={"ATK","DEC","DLY","DRV","BASE","WDTH","RES","ENV"};
static const char *const resonator_labels[]={"TUNE","MIX","EXCT","DEC","TYPE","TONE","STRC","POS"};
static const char *const resonator_types[]={"OFF","STRNG","PIPE","CHORD","MODAL"};
static const struct parameter_format resonator_formats[]={
    {0,0},{0,0},{0,0},{0,0},{resonator_types,5},{0,0},{0,0},{0,0}};
static const struct parameter_view filter_view={"FILTER 1/2",8,filter_labels,0},resonator_view={"RESONATOR 2/2",8,resonator_labels,resonator_formats};
static const struct parameter_view trigger_view={"TRIG",4,trigger_labels,0};
static const char *const fx_labels[]={"SRR","DRIVE","CURV","TYPE","SR.RT","DEL","REV"};
static const char *const drive_types[]={"SOFT","HARD","FOLD"},*const srr_routes[]={"PRE","POST"},*const toggles[]={"OFF","ON"};
static const struct parameter_format fx_formats[]={{0,0},{0,0},{0,0},{drive_types,3},{srr_routes,2},{0,0},{0,0}};
static const struct parameter_view fx_view={"FX",7,fx_labels,fx_formats};
static const char *const delay_labels[]={"TIME","PING","WIDTH","FDBK","HPF","LPF","REV","VOL"};
static const char *const reverb_labels[]={"PRE","DEC","FREQ","GAIN","HPF","LPF","WIDTH","VOL"};
static const struct parameter_format delay_formats[]={{0,0},{toggles,2},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0}};
static const struct parameter_view delay_view={"DELAY 1/2",8,delay_labels,delay_formats},reverb_view={"REVERB 2/2",8,reverb_labels,0};
static const char *const lfo_labels[]={"SPD","MULT","FADE","DEST","WAVE","SPH","MODE","DEP"};
static const char *const lfo_waves[]={"TRI","SINE","SQR","SAW","EXPO","RAMP","RAND"};
static const char *const lfo_modes[]={"FREE","TRIG","HOLD","ONE","HALF"};
static const char *const lfo_multipliers[]={"B1","B2","B4","B8","B16","B32","B64","B128","B256","B512","B1K","B2K","F1","F2","F4","F8","F16","F32","F64","F128","F256","F512","F1K","F2K"};
static const char *const lfo_destinations[]={"OFF","SYN A","SYN B","SYN C","SYN D","SYN E","SYN F","SYN G","SYN H","BASE","WIDTH","RES","F.DLY","F.ATK","F.DEC","F.ENV","F.DRV","TYPE","TUNE","R.DEC","R.MIX","TONE","STRCT","POS","EXCT","A.ATK","A.DEC","A.TYP","CURVE","AMF","AMD","PAN","VOL","SRR","DRIVE","BIAS","DEL","REV","LEVEL","TONE","BITS"};
static const struct parameter_format lfo_formats[]={{0,0},{lfo_multipliers,24},{0,0},{lfo_destinations,41},{lfo_waves,7},{0,0},{lfo_modes,5},{0,0}};
static const struct parameter_view lfo1_view={"LFO 1",8,lfo_labels,lfo_formats},lfo2_view={"LFO 2",8,lfo_labels,lfo_formats};
static const char *const mixer1_labels[]={"TRK1","TRK2","TRK3","TRK4","TRK5","TRK6","TRK7","TRK8"};
static const char *const mixer2_labels[]={"TRK9","TRK10","TRK11","TRK12","TRK13","TRK14","TRK15","TRK16"};
static const struct parameter_view mixer1_view={"MIXER 1/4",8,mixer1_labels,0},mixer2_view={"MIXER 2/4",8,mixer2_labels,0};
static const char *const master_labels[]={"VOL","DRIVE"};
static const struct parameter_view master_view={"MASTER 3/4",2,master_labels,0};
static const char *const compressor_labels[]={"THR","ATK","REL","MUP","RAT","SCS","SCF","MIX"};
static const char *const ratios[]={"1.5","2","3","4","6","8","16","20"};
static const char *const sidechains[]={"MIX","TRK1","TRK2","TRK3","TRK4","TRK5","TRK6","TRK7","TRK8","TRK9","TRK10","TRK11","TRK12","TRK13","TRK14","TRK15","TRK16"};
static const struct parameter_format compressor_formats[]={{0,0},{0,0},{0,0},{0,0},{ratios,8},{sidechains,17},{0,0},{0,0}};
static const struct parameter_view compressor_view={"COMP 4/4",8,compressor_labels,compressor_formats};
static int parameter_symbol(int view,int control){
    if(view==MD_VIEW_FX&&control==5)return MD_DIAL_DELAY;
    if((view==MD_VIEW_FX&&control==6)||
       (view==MD_VIEW_DELAY&&control==6)||(view==MD_VIEW_REVERB&&control==1))return MD_DIAL_REVERB;
    if(view==MD_VIEW_AMP&&control==6)return MD_DIAL_PAN;
    return -1;
}
static void mixer_bars(uint8_t *fb,const uint8_t *s,int view){
    for(int i=0;i<8;++i){
        int x=22+i*14,selected=s[6]==i;
        unsigned value=selected?s[5]:s[28+i];if(value>127)value=127;
        rect(fb,x,15,5,1,1);
        for(int y=17;y<57;y+=2)pixel(fb,x+2,y,1);
        int height=(int)value*40/127;
        rect(fb,x,57-height,5,height,1);
        if(s[8]&&(s[9]&(1u<<i)))invert(fb,x,15,5,42);
        if(selected&&hundredths(s)>=0){
            char label[9];exact_string(value*100+(unsigned)hundredths(s),0,label);
            int width=textp_width(label)+3,left=x+2-width/2;if(left+width>128)left=128-width;
            rrect(fb,left,58,width,6,1);textp(fb,left+2,59,label,0);
            continue;
        }
        int hx=x-4<115?x-4:115;
        if(selected)rrect(fb,hx,58,13,6,1);
        number(fb,selected&&i==7?hx+6:x+2,59,selected?value:(unsigned)(i+1+(view==MD_VIEW_MIXER2?8:0)),!selected);
    }
}
static int same_text(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
#include "ui.h"
static const char *const long_names[][2]={{"PTCH","PITCH"},{"DEC","DECAY"},{"NOIS","NOISE"},{"NDEC","NDECY"},{"RDEC","RDECY"},{"MFRQ","MFREQ"},{"MDEC","MDECY"},{"MFB","MFDBK"},{"HARM","HARMN"},{"TENS","TENSN"},{"DAMP","DAMPN"},{"WDTH","WIDTH"},{"CURV","CURVE"},{"STRC","STRCT"},{"EXCT","EXCIT"},{"SNAP","SNAPY"},{"DIST","DISTO"},{"TUNE","TUNE"},{"CLIP","CLIPS"},{"GRNS","GRAIN"},{"GLEN","GLENG"}};
static const char *long_label(const char *label){
    for(unsigned i=0;i<sizeof long_names/sizeof *long_names;i++)if(same_text(label,long_names[i][0]))return long_names[i][1];
    return label;
}
/* The label under the edited dial, as wide as it needs to be. */
static void edited_label(uint8_t *fb,int control,const char *label){
    int cx=32+(control%4)*27,y=control<4?31:59,width=imax(24,textp_width(label)+3),left=cx-width/2;
    if(left+width>128)left=128-width;
    rect(fb,left-1,y-1,width+1<=128-left+1?width+2:width+1,6,0);rrect(fb,left,y-1,width,6,1);textp(fb,left+(width-textp_width(label)+1)/2,y,label,0);
}
/* A value with hundredths; the signed ones count from the middle. FILTER and AMP show some in Hz instead. */
static void exact_label(uint8_t *fb,const uint8_t *s,int view){
    int i=s[6],part=hundredths(s);char label[12]={0};
    if(part<0||i>7||view==MD_VIEW_MIXER1||view==MD_VIEW_MIXER2)return;
    if((view==MD_VIEW_FILTER&&(i==4||i==5))||(view==MD_VIEW_AMP&&i==4))return;
    int value=(s[5]>127?127:s[5])*100+part,centred=(view==MD_VIEW_FILTER&&i==7)||((view==MD_VIEW_LFO1||view==MD_VIEW_LFO2)&&(i==0||i==2||i==7))||
        (view==MD_VIEW_COMPRESSOR&&i==6)||(view==MD_VIEW_DELAY&&i==2)||(view==MD_VIEW_FX&&(i==1||i==2));
    if(centred)value-=6400;
    if(view==MD_VIEW_FX&&i==7)value=1600-value*15/127;      /* BITS */
    exact_string((unsigned)(value<0?-value:value),value<0,label);if(view==MD_VIEW_FX&&i==7)scat(label,"B");edited_label(fb,i,label);
}
static int view_of(const uint8_t *s){return s[0]>=4?s[40]:(s[0]==3 && s[39]==1?MD_VIEW_TRIGGER:MD_VIEW_SOURCE);}
static int machine_of(const uint8_t *s){int machine=-1;for(int m=0;m<(int)(sizeof machines / sizeof machines[0]);m++) if(machines[m].id==s[3])machine=m;return machine;}
/* Views whose tiles are composed by compose_pages(): the base frame draws them without lock inversion, which compose_pages applies on top. */
static int composed_view(const uint8_t *s,int view){return s[0]>=6&&(page_of_view(view)!=PG_NONE||view==MD_VIEW_LFO1||view==MD_VIEW_LFO2);}
static int render_view(const uint8_t *s,uint8_t *fb) {
    for(int i=0;i<1024;i++) fb[i]=0;
    if(s[0]!=2 && s[0]!=3 && s[0]!=4 && s[0]!=5 && s[0]!=6) { text(fb,4,25,"STATE VERSION",1,5); return -1; }
    if(!s[1]) { text(fb,4,25,"DISCONNECTED",1,5); return 0; }
    if(s[0]>=4 && s[40]==MD_VIEW_PICKER)return picker_view(fb,s);
    if(s[0]>=6 && s[40]==MD_VIEW_BOOT){boot_view(fb,s[92]|(s[93]<<8));return 0;}
    if(s[0]>=6 && s[40]==MD_VIEW_SETTINGS)return settings_view(fb,s);
    if(s[0]>=6 && s[40]==MD_VIEW_PRESETS)return presets_view(fb,s);
    int machine=machine_of(s);
    if(machine<0) { text(fb,4,25,"UNKNOWN MACHINE",1,5); return -2; }
    header_for(fb,s,machines[machine].family,machines[machine].role);
    int view=view_of(s),shown=view;
    if(view==MD_VIEW_SEQ&&s[0]>=6)view=MD_VIEW_TRIGGER;
    if(view<0 || view>MD_VIEW_REVERB || view==MD_VIEW_PICKER){text(fb,4,25,"UNKNOWN VIEW",1,5);return -3;}
    struct parameter_view source_view={"SOURCE",8,machines[machine].labels,0};
    const struct parameter_view *layout=view==MD_VIEW_AMP?&amp_view:view==MD_VIEW_TRIGGER?&trigger_view:view==MD_VIEW_FILTER?&filter_view:view==MD_VIEW_RESONATOR?&resonator_view:&source_view;
    if(view>=MD_VIEW_FX){const struct parameter_view *extra[]={&fx_view,&lfo1_view,&lfo2_view,&mixer1_view,&mixer2_view,&master_view,&compressor_view,&delay_view,&reverb_view};layout=extra[view-MD_VIEW_FX];}
    int mixer=view==MD_VIEW_MIXER1||view==MD_VIEW_MIXER2;
    int paged=(view>=MD_VIEW_MIXER1&&view<=MD_VIEW_REVERB)||view==MD_VIEW_FILTER||view==MD_VIEW_RESONATOR;
    int title_len=0;while(layout->title[title_len])title_len++;
    text(fb,20,1,layout->title,1,5);
    if(s[7]!=255&&paged&&title_len<=10){text(fb,80,1,"S",1,4);number(fb,90,1,(unsigned)s[7]+1,1);}
    else if(s[7]!=255&&!mixer&&title_len<=10) {
        int step_x=20+title_len*5+4;if(step_x<61)step_x=61;
        text(fb,step_x,1,"S",1,5);number(fb,step_x+14,1,(unsigned)s[7]+1,1);
    }
    else if(s[4]&&!mixer&&title_len<=10) { /* Tiny transport triangle in the title's unused space. */
        for(int x=0;x<3;x++)rect(fb,84+x,1+x,1,5-2*x,1);
    }
    rect(fb,96,0,15,7,1);rect(fb,112,0,16,7,1);
    char count[4]={(char)((s[0]==2||s[0]>=6)&&s[39]>=1&&s[39]<=8?'0'+s[39]:'-'),':','8',0};
    if(s[0]>=6&&s[39]>=0x11&&s[39]<=0x44){count[0]=(char)('0'+(s[39]&15));count[2]=(char)('0'+(s[39]>>4));}
    text(fb,96,1,count,0,4);
    number(fb,119,1,(unsigned)(s[10]|((unsigned)s[11]<<8))/10,0);
    if(mixer){mixer_bars(fb,s,view);return 0;}
    for(int i=0;i<layout->count;i++) {
        int cx=32+(i%4)*27,cy=i<4?20:48;
        unsigned value=s[6]==i?s[5]:s[28+i]; if(value>127)value=127;
        int dial=(int)value;
        int symbol=parameter_symbol(view,i);
        if(symbol>=0)draw_dial(fb,cx-12,cy-9,(enum md_dial_kind)symbol,(int)value);
        else if(view>=MD_VIEW_FX){
            const struct parameter_format *format=layout->formats?&layout->formats[i]:0;
            if(format && format->count>1)dial=(int)value*127/(int)(format->count-1);
            int bipolar=((view==MD_VIEW_LFO1||view==MD_VIEW_LFO2)&&(i==0||i==2||i==7))||(view==MD_VIEW_COMPRESSOR&&i==6)||(view==MD_VIEW_DELAY&&i==2);
            enum md_dial_kind kind=bipolar?MD_DIAL_BIPOLAR:MD_DIAL_REGULAR;
            if(view==MD_VIEW_FX&&i==1)kind=MD_DIAL_DRIVE;
            if(view==MD_VIEW_FX&&i==2)kind=MD_DIAL_CURVE;
            if(view==MD_VIEW_FX&&i==3){kind=MD_DIAL_SWITCH3;dial=(int)value;}
            if((view==MD_VIEW_FX&&i==4)||(view==MD_VIEW_DELAY&&i==1)){kind=MD_DIAL_SWITCH2;dial=(int)value;}
            if((view==MD_VIEW_DELAY||view==MD_VIEW_REVERB)&&i==4){
                int upper=s[6]==5?s[5]:s[33];if(upper>127)upper=127;
                draw_frequency_pair(fb,cx-12,cy-9,(int)value,upper);
            }else if(view==MD_VIEW_REVERB&&i==2){
                int gain=s[6]==3?s[5]:s[31];if(gain>127)gain=127;
                draw_shelf(fb,cx-12,cy-9,(int)value,gain);
            }else if(!((view==MD_VIEW_DELAY||view==MD_VIEW_REVERB)&&i==5)&&!(view==MD_VIEW_REVERB&&i==3))draw_dial(fb,cx-12,cy-9,kind,dial>127?127:dial);
        } else if(view==MD_VIEW_AMP) {
            static const enum md_dial_kind kinds[]={MD_DIAL_ATTACK,MD_DIAL_DECAY,MD_DIAL_CURVE,MD_DIAL_SWITCH3,MD_DIAL_REGULAR,MD_DIAL_REGULAR,MD_DIAL_BIPOLAR,MD_DIAL_REGULAR};
            draw_dial(fb,cx-12,cy-9,kinds[i],(int)value);
        } else if(view==MD_VIEW_FILTER) {
            static const enum md_dial_kind kinds[]={MD_DIAL_ATTACK,MD_DIAL_DECAY,
                MD_DIAL_REGULAR,MD_DIAL_DRIVE,MD_DIAL_REGULAR,MD_DIAL_REGULAR,
                MD_DIAL_RESONANCE,MD_DIAL_BIPOLAR};
            /* Every FILTER control owns the same 24x19 tile. */
            if(i==4) {
                int width=s[6]==5?s[5]:s[28+5];
                draw_base_width(fb,cx-12,cy-9,(int)value,width);
                pixel(fb,cx-11,cy-8,0);pixel(fb,cx+36,cy-8,0);pixel(fb,cx-11,cy+8,0);pixel(fb,cx+36,cy+8,0);
            } else if(i!=5)draw_dial(fb,cx-12,cy-9,kinds[i],(int)value);
        } else if(view==MD_VIEW_RESONATOR) {
            static const enum md_dial_kind kinds[]={MD_DIAL_BIPOLAR,MD_DIAL_REGULAR,
                MD_DIAL_EXCITE,MD_DIAL_DECAY,MD_DIAL_MODEL,MD_DIAL_TONE,
                MD_DIAL_STRUCTURE,MD_DIAL_POSITION};
            if(i==4)dial=value<5?(int)value:0;
            /* TUNE 24..96, with MIDI 60 exactly at the bipolar midpoint. */
            if(i==0)dial=value<24?0:value>96?127:value<=60?
                ((int)value-24)*64/36:64+((int)value-60)*63/36;
            draw_dial(fb,cx-12,cy-9,kinds[i],dial);
        } else knob(fb,cx,cy,dial);
        int x=20+(i%4)*27,y=i<4?31:59;
        const char *label=long_label(layout->labels[i]);
        if((view==MD_VIEW_LFO1||view==MD_VIEW_LFO2)&&i==5&&s[32]==6)label="SLEW";
        int selected=s[6]==i;
        if(selected)rrect(fb,x,y-1,24,6,1);
        const struct parameter_format *format=layout->formats?&layout->formats[i]:0;
        if(format && format->choices && format->count){
            parameter_text(fb,cx,y,format->choices[value<format->count?value:0],!selected);
        }
        else if(selected && view==MD_VIEW_AMP && i==4){
            unsigned division=s[52]|((unsigned)s[53]<<8);
            if(division){char label[7];int n=0;char digits[4];do{digits[n++]=(char)('0'+division%10);division/=10;}while(division&&n<4);label[0]='1';label[1]='/';for(int j=0;j<n;++j)label[2+j]=digits[n-1-j];label[2+n]=0;parameter_text(fb,cx,y,label,!selected);}
            else {unsigned hz=s[50]|((unsigned)s[51]<<8);if(hz<10){char label[]={(char)('0'+hz),'.',(char)('0'+s[41]/10%10),(char)('0'+s[41]%10),'H','Z',0};edited_label(fb,i,label);}else frequency(fb,cx,y,hz,!selected);}
        }
        else if(selected && view==MD_VIEW_FILTER && (i==4||i==5) && s[0]>=5){
            int offset=50+(i-4)*2;unsigned hz=s[offset]|((unsigned)s[offset+1]<<8);
            if(hz)frequency(fb,cx,y,hz,0);else parameter_text(fb,cx,y,"--",0);
        }
        else if(selected && ((view==MD_VIEW_FILTER && i==7)||((view==MD_VIEW_LFO1||view==MD_VIEW_LFO2)&&(i==0||i==2||i==7))||(view==MD_VIEW_COMPRESSOR&&i==6)||(view==MD_VIEW_DELAY&&i==2))){
            int depth=(int)s[5]-64;
            number(fb,cx+(depth<0?2:0),y,(unsigned)(depth<0?-depth:depth),0);
            if(depth<0)rect(fb,cx-8,y+2,3,1,0);
        }
        else if(selected&&view==MD_VIEW_DELAY&&i==0)number(fb,cx,y,s[5],0);
        else if(selected) number(fb,cx,y,s[5]>127?127:s[5],0);
        else parameter_text(fb,cx,y,label,1);
        if(s[8] && (s[9]&(1u<<i)) && !composed_view(s,shown)) {
            // Active lock: invert the knob tile, matching the supplied reference.
            int styled=view>=MD_VIEW_FILTER;
            int left=styled?cx-12:cx-10;
            int width=styled?MD_DIAL_WIDTH:21;
            invert(fb,left,cy-9,width,19);
        }
    }
    return 0;
}

static int lfo_index(int v,int n){return v<n?v:n-1;}
/* Page dials, LFO page, SEQ page and toast over the base frame (state v6 bytes 87..106). */
static void compose_pages(uint8_t *fb,const uint8_t *s){
    int view=view_of(s),page=page_of_view(view),tiles=0;
    unsigned t=s[87]|((unsigned)s[88]<<8)|((unsigned)s[89]<<16);
    if(view==MD_VIEW_SEQ){seq_page(fb,s);return;}
    if(page!=PG_NONE){
        int vals[8],sel=s[6];
        for(int i=0;i<8;i++)vals[i]=s[6]==i?s[5]:s[28+i];
        tiles=page_count(page);
        page_draw(fb,page,vals,t,sel);
    }else if(view==MD_VIEW_LFO1||view==MD_VIEW_LFO2){
        int machine=machine_of(s),e[8];
        for(int i=0;i<8;i++)e[i]=imin(127,s[6]==i?s[5]:s[28+i]);
        struct lfo_state c={e[0],lfo_index(e[1],24),e[2],lfo_index(e[3],41),lfo_index(e[4],7),e[5],lfo_index(e[6],5),e[7],t,s[90]&1,(s[90]>>1)&1,machines[machine<0?0:machine].labels};
        lfo_page(fb,&c,s[6]<8?s[6]:255);tiles=8;
    }
    if(s[8]&&tiles)for(int i=0;i<8;i++)if(s[9]&(1u<<i)){
        int tile=i;
        if(i>=tiles)tile=-1;
        if(tile>=0)invert(fb,20+(tile%4)*27,tile<4?11:39,24,19);
    }
    exact_label(fb,s,view);
    toast_overlay(fb,s);
}
/* Overlay composition is independent of the underlying view. */
int md_source_render(const uint8_t s[MD_DISPLAY_STATE_BYTES],uint8_t fb[MD_DISPLAY_BYTES]){
    int result=render_view(s,fb);
    if(!result&&s[1]&&s[0]>=6&&view_of(s)!=MD_VIEW_PICKER&&view_of(s)<=MD_VIEW_SEQ)compose_pages(fb,s);
    if(result || !s[1] || s[0]<4 || !s[45])return result;
    if((s[45]==4||s[45]==5)&&s[0]>=6){step_window(fb,s,s[45]==5);return result;}
    if(s[45]==6&&s[0]>=6){pattern_window(fb,s[107]&1,s[108],s[109],s[110]&7,s[111]|((unsigned)s[112]<<8));return result;}
    if(s[45]==7&&s[0]>=6){page_setup_window(fb,s);return result;}
    if(s[45]==8&&s[0]>=6){tempo_window(fb,s);return result;}
    if(s[45]==9&&s[0]>=6){punch_window(fb,s);return result;}
    if(s[45]!=1)return -4;
    mute_window(fb,s[46]|(s[47]<<8),s[48]|(s[49]<<8),s[0]>=6&&(s[107]&1),s[0]>=6?s[108]|(s[109]<<8):0);
    return result;
}
