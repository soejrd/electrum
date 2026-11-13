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
    return c=='-'?36:c==':'?37:-1;
}
static void text(uint8_t *fb,int x,int y,const char *s,int on,int advance) {
    for(int n=0;s[n];n++) { int g=glyph(s[n]); if(g<0) continue;
        for(int r=0;r<5;r++) for(int c=0;c<4;c++)
            if(label_font[g][r] & (1u<<(3-c))) pixel(fb,x+n*advance+c,y+r,on);
    }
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
static void sidebar(uint8_t *fb,const uint8_t *s,int machine) {
    rect(fb,0,0,24,14,1);
    unsigned track=s[2]; if(track>99) track=99;
    char digits[3]={(char)('0'+track/10),(char)('0'+track%10),0};
    for(int n=0;n<2;n++) for(int r=0;r<5;r++) for(int c=0;c<3;c++)
        if(label_font[26+digits[n]-'0'][r]&(1u<<(2-c))) rect(fb,2+n*9+c*2,2+r*2,2,2,0);
    rect(fb,0,15,24,13,1);
    text(fb,1,16,machines[machine].family,0,5);text(fb,1,22,machines[machine].role,0,5);
    rect(fb,0,29,24,35,1);
    const int xs[3]={1,13,19},widths[3]={10,4,4};
    for(int i=0;i<3;i++) {
        rect(fb,xs[i],30,widths[i],33,0);
        int v=s[36+i];
        if(v==255) { rect(fb,xs[i]+1,45,widths[i]-2,1,1); continue; }
        if(v>127)v=127; int h=(v*31+63)/127;
        for(int y=0;y<h;y++) for(int x=0;x<widths[i]-2;x++)
            if(i==0||((x+y)&1)) pixel(fb,xs[i]+1+x,62-y,1);
    }
}
/* View definitions share the parameter-grid layout; future settings/list views
 * get their own renderer rather than masquerading as machine parameters. */
struct parameter_view { const char *title; int count; const char *const *labels; };
static const char *const trigger_labels[]={"ROOT","VEL","LEN","COND"};
static const struct parameter_view trigger_view={"TRIG",4,trigger_labels};
static void picker(uint8_t *fb,const uint8_t *s) {
    rect(fb,0,0,128,8,1);text(fb,3,1,"MACHINE SEL",0,5);number(fb,119,1,s[2],0);
    if(s[41]==0){
        const char *families[]={"TRX","EFM","PI"};
        unsigned family=s[43]<3?s[43]:0;int focus=s[44]==1;
        text(fb,3,10,"MD",1,5);text(fb,68,10,"VOICE",1,5);
        rect(fb,focus?58:1,17,focus?63:49,1,1);
        rect(fb,53,19,1,35,1);
        for(int i=0;i<3;i++){
            int y=23+i*10,selected=i==(int)family;
            if(selected && !focus)rect(fb,1,y-1,49,8,1);
            text(fb,5,y,families[i],!(selected && !focus),5);
            if(selected){for(int k=0;k<3;k++)rect(fb,44+k,y+k,1,5-2*k,!(selected && !focus));}
        }
        int count=0;for(unsigned i=0;i<sizeof md_picker_names/sizeof *md_picker_names;i++)if(md_picker_names[i][0]==families[family][0])count++;
        int cursor=s[42]<count?s[42]:0,first=cursor>=4?cursor-3:0,row=0;
        for(unsigned i=0;i<sizeof md_picker_names/sizeof *md_picker_names;i++){
            const char* name=md_picker_names[i];if(name[0]!=families[family][0])continue;
            int index=row++;if(index<first||index>=first+4)continue;
            int y=23+(index-first)*8,selected=index==cursor;
            if(selected && focus)rect(fb,58,y-1,63,8,1);
            if(selected && !focus)rect(fb,58,y-1,1,7,1);
            while(*name && *name!='-')name++;if(*name)name++;
            text(fb,64,y,name,!(selected && focus),5);
        }
        if(first>0)text(fb,123,22,"^",1,5);
        if(first+4<count)text(fb,123,46,"+",1,5);
        text(fb,3,57,"NO:BACK",1,5);text(fb,67,57,focus?"YES:LOAD":"YES:OPEN",1,5);
        return;
    }
    /* Static engine motif, not an audio meter. */
    for(int x=5;x<42;x++){int y=26+((x/5)%2?4:-4);rect(fb,x,y,1,3,1);}
    text(fb,8,48,s[41]==255?"SYN":s[41]==0?"MD":"M2K",1,5);
    const char *root[]={"MD","M2K"},*m2k[]={"FM+STAT"};
    int count=s[41]==255?2:s[41]==0?(int)(sizeof md_picker_names/sizeof *md_picker_names):1;
    const char **names=s[41]==255?root:s[41]==0?md_picker_names:m2k;
    text(fb,49,10,"< BACK",1,5);
    int first=s[42]>=4?s[42]-3:0;
    for(int i=first;i<count && i<first+4;i++){
        int y=23+(i-first)*10,selected=s[42]==i;
        if(selected)rect(fb,48,y-1,79,8,1);
        text(fb,50,y,names[i],!selected,5);
        if(s[41]==255)text(fb,120,y,">",!selected,5);
    }
}
static int render_view(const uint8_t *s,uint8_t *fb) {
    for(int i=0;i<1024;i++) fb[i]=0;
    if(s[0]!=2 && s[0]!=3 && s[0]!=4) { text(fb,4,25,"STATE VERSION",1,5); return -1; }
    if(!s[1]) { text(fb,4,25,"DISCONNECTED",1,5); return 0; }
    if(s[0]==4 && s[40]==MD_VIEW_PICKER){picker(fb,s);return 0;}
    int machine=-1; for(int m=0;m<(int)(sizeof machines / sizeof machines[0]);m++) if(machines[m].id==s[3])machine=m;
    if(machine<0) { text(fb,4,25,"UNKNOWN MACHINE",1,5); return -2; }
    sidebar(fb,s,machine);
    int view=s[0]==4?s[40]:(s[0]==3 && s[39]==1?MD_VIEW_TRIGGER:MD_VIEW_SOURCE);
    if(view!=MD_VIEW_SOURCE && view!=MD_VIEW_TRIGGER){text(fb,4,25,"UNKNOWN VIEW",1,5);return -3;}
    struct parameter_view source_view={"SOURCE",8,machines[machine].labels};
    const struct parameter_view *layout=view==MD_VIEW_TRIGGER?&trigger_view:&source_view;
    text(fb,26,1,layout->title,1,5);
    if(s[7]!=255) { text(fb,61,1,"S",1,5); number(fb,77,1,(unsigned)s[7]+1,1); }
    else if(s[4]) { /* Tiny transport triangle in the title's unused space. */
        for(int x=0;x<3;x++)rect(fb,84+x,1+x,1,5-2*x,1);
    }
    rect(fb,96,0,15,7,1);rect(fb,112,0,16,7,1);
    char count[4]={(char)(s[0]==2&&s[39]>=1&&s[39]<=8?'0'+s[39]:'-'),':','8',0};
    text(fb,96,1,count,0,4);
    number(fb,119,1,(unsigned)(s[10]|((unsigned)s[11]<<8))/10,0);
    for(int i=0;i<layout->count;i++) {
        int cx=38+(i%4)*26,cy=i<4?20:48;
        unsigned value=s[6]==i?s[5]:s[28+i]; if(value>127)value=127;
        knob(fb,cx,cy,(int)value);
        int x=26+(i%4)*26,y=i<4?31:59;
        const char *label=layout->labels[i];int len=0;while(label[len])len++;
        int selected=s[6]==i;
        if(selected)rect(fb,x,y-1,24,6,1);
        if(selected) number(fb,cx,y,s[5]>127?127:s[5],0);
        else text(fb,cx-(len*5-1)/2,y,label,1,5);
        if(s[8] && (s[9]&(1u<<i))) {
            // Active lock: invert the knob tile, matching the supplied reference.
            for(int yy=cy-9;yy<=cy+9;yy++) for(int xx=cx-10;xx<=cx+10;xx++)
                fb[(yy>>3)*128+xx] ^= (uint8_t)(1u<<(yy&7));
        }
    }
    return 0;
}

/* Overlay composition is independent of the underlying view. */
int md_source_render(const uint8_t *s,uint8_t *fb){
    int result=render_view(s,fb);
    if(result || !s[1] || s[0]!=4 || !s[45])return result;
    if(s[45]!=1)return -4;
    rect(fb,9,12,110,41,0);rect(fb,10,13,108,39,1);rect(fb,11,14,106,37,0);
    text(fb,54,17,"MUTE",1,5);
    unsigned muted=s[46]|(s[47]<<8),pending=s[48]|(s[49]<<8);
    for(int i=0;i<16;i++){
        int x=16+i*6,y=29;unsigned bit=1u<<i;
        if(pending&bit){if(muted&bit){rect(fb,x,y+2,5,1,1);rect(fb,x+2,y,1,5,1);}else for(int k=0;k<5;k++){pixel(fb,x+k,y+k,1);pixel(fb,x+4-k,y+k,1);}}
        else if(muted&bit)rect(fb,x,y+2,4,1,1);
        else {rect(fb,x,y,5,5,1);rect(fb,x+1,y+1,3,3,0);}
        if(i%4==0)number(fb,x+2,38,i+1,1);
    }
    return result;
}
