/* SPDX-License-Identifier: MIT
 * Page dials and own-label pages drawn over the base v2 frame: RESONATOR, FILTER, AMP, DELAY, REVERB, MASTER, FX, TRIG and LFO.
 * Call-for-call port of simulator/playground/lib/{pagedials,fxdials,trigdials,piano,lfo,browser}.js. Integer maths and the
 * SIN/COS tables only. Included from source.c after its pixel/rect/text helpers and dials.h.
 */
#ifndef MD_DISPLAY_PAGES_H
#define MD_DISPLAY_PAGES_H
static const int16_t SINT[64]={0,25,50,74,98,121,142,162,181,198,213,226,237,245,251,255,256,255,251,245,237,226,213,198,181,162,142,121,98,74,50,25,0,-25,-50,-74,-98,-121,-142,-162,-181,-198,-213,-226,-237,-245,-251,-255,-256,-255,-251,-245,-237,-226,-213,-198,-181,-162,-142,-121,-98,-74,-50,-25};
static const int16_t COST[64]={256,255,251,245,237,226,213,198,181,162,142,121,98,74,50,25,0,-25,-50,-74,-98,-121,-142,-162,-181,-198,-213,-226,-237,-245,-251,-255,-256,-255,-251,-245,-237,-226,-213,-198,-181,-162,-142,-121,-98,-74,-50,-25,0,25,50,74,98,121,142,162,181,198,213,226,237,245,251,255};
static int imin(int a,int b){return a<b?a:b;}
static int imax(int a,int b){return a>b?a:b;}
static int iabs(int a){return a<0?-a:a;}
static int clampi(int v,int a,int b){return v<a?a:v>b?b:v;}
static int isqrt_(int n){int r=0;while((r+1)*(r+1)<=n)r++;return r;}
/* point on a circle: LUT step a (64 per turn, clockwise from 12 o'clock), rounded */
static int ax_(int c,int r,int a){int s=SINT[a&63];return c+(r*s+(s<0?-128:128))/256;}
static int ay_(int c,int r,int a){int k=COST[a&63];return c-(r*k+(k<0?-128:128))/256;}
static unsigned hash8(int n){uint32_t v=(uint32_t)(n+1)*2654435761u;v^=v>>13;v*=0x5bd1e995u;return (v^(v>>15))&255u;}
static void istr(char *out,int n){
    char tmp[12];int k=0,neg=n<0;unsigned u=(unsigned)(neg?-n:n);
    do{tmp[k++]=(char)('0'+u%10);u/=10;}while(u);
    int o=0;if(neg)out[o++]='-';while(k)out[o++]=tmp[--k];out[o]=0;
}
static void scat(char *dst,const char *src){while(*dst)dst++;while((*dst++=*src++));}
/* ---- primitives ---- */
static void fline(uint8_t *fb,int x,int y,int tx,int ty,int on){
    int dx=tx>x?tx-x:x-tx,sx=x<tx?1:-1,dy=ty>y?y-ty:ty-y,sy=y<ty?1:-1,error=dx+dy;
    for(;;){pixel(fb,x,y,on);if(x==tx&&y==ty)break;int twice=2*error;if(twice>=dy){error+=dy;x+=sx;}if(twice<=dx){error+=dx;y+=sy;}}
}
static void ring_(uint8_t *fb,int cx,int cy,int radius){dial_ring(fb,cx,cy,radius);}
static void disc(uint8_t *fb,int cx,int cy,int radius){
    int dx=radius,dy=0,error=1-radius;
    while(dx>=dy){
        rect(fb,cx-dx,cy+dy,2*dx+1,1,1);rect(fb,cx-dx,cy-dy,2*dx+1,1,1);
        rect(fb,cx-dy,cy+dx,2*dy+1,1,1);rect(fb,cx-dy,cy-dx,2*dy+1,1,1);
        ++dy;if(error<0)error+=2*dy+1;else{--dx;error+=2*(dy-dx)+1;}
    }
}
static void hdots(uint8_t *fb,int x,int y,int w){for(int i=0;i<w;i+=2)pixel(fb,x+i,y,1);}
static void vdots(uint8_t *fb,int x,int y,int h){for(int j=0;j<h;j+=2)pixel(fb,x,y+j,1);}
static void frame_(uint8_t *fb,int x,int y,int w,int h){rect(fb,x,y,w,1,1);rect(fb,x,y+h-1,w,1,1);rect(fb,x,y+1,1,h-2,1);rect(fb,x+w-1,y+1,1,h-2,1);}
static void rframe(uint8_t *fb,int x,int y,int w,int h){
    frame_(fb,x,y,w,h);
    if(w>2&&h>2){pixel(fb,x,y,0);pixel(fb,x+w-1,y,0);pixel(fb,x,y+h-1,0);pixel(fb,x+w-1,y+h-1,0);}
}
static void ctext(uint8_t *fb,int cx,int y,const char *s,int on){textp(fb,cx-textp_width(s)/2,y,s,on);}
/* 1px box with the corner pixels cut: fill 0 outline, 1 solid */
static void rbox(uint8_t *fb,int x,int y,int w,int h,int fill){
    if(fill)rect(fb,x,y,w,h,1);else frame_(fb,x,y,w,h);
    pixel(fb,x,y,0);pixel(fb,x+w-1,y,0);pixel(fb,x,y+h-1,0);pixel(fb,x+w-1,y+h-1,0);
}
static int box_width(const char *s){return imin(26,imax(24,textp_width(s)+4));}
static void value_box(uint8_t *fb,int x,int y,const char *s,int sel){
    int w=box_width(s),bx=x+12-(w>>1),by=y+3;
    rbox(fb,bx,by,w,13,sel);ctext(fb,x+12,by+4,s,!sel);
}
static void label_row(uint8_t *fb,int x,int y,const char *s,int sel){
    if(sel)rect(fb,x,y-1,24,6,1);
    ctext(fb,x+12,y,s,!sel);
}
static void plot(uint8_t *fb,int x0,int n,int (*fy)(const void *,int),const void *ctx){
    int prev=fy(ctx,0);
    for(int i=1;i<=n;i++){int y=fy(ctx,i);fline(fb,x0+i-1,prev,x0+i,y,1);prev=y;}
}
/* ---- shared dials (variants.js) ---- */
static void half_gauge(uint8_t *fb,int x,int y,int v){
    int cx=x+12,cy=y+9;
    for(int i=0;i<=8;i++){int a=48+2*i*2;pixel(fb,ax_(cx,10,a),ay_(cy+6,10,a),1);if(i%4==0)pixel(fb,ax_(cx,9,a),ay_(cy+6,9,a),1);}
    int a=48+v*32/127;
    fline(fb,cx,cy+6,ax_(cx,8,a),ay_(cy+6,8,a),1);rect(fb,cx-1,cy+5,3,3,1);
}
static void center_bar(uint8_t *fb,int x,int y,int v){
    vdots(fb,x+12,y+2,16);rect(fb,x+1,y+9,22,1,1);
    int w=(iabs(v-64)*11+31)/63;
    if(v>=64)rect(fb,x+12,y+6,w,7,1);else rect(fb,x+12-w,y+6,w,7,1);
}
static void level_bar(uint8_t *fb,int x,int y,int v){
    rect(fb,x+9,y+1,7,1,1);vdots(fb,x+12,y+3,14);int h=v*15/127;rect(fb,x+9,y+17-h,7,h,1);
}
/* ---- piano octave (piano.js) ---- */
static const char *const NOTE_NAMES[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static void note_text(uint8_t *fb,int cx,int y,int n,int on){
    const char *name=NOTE_NAMES[n%12];char oct[4],letter[2]={name[0],0};
    istr(oct,n/12-1);
    int sharp=name[1]!=0,w=textp_width(letter)+(sharp?4:0)+1+textp_width(oct),tx=cx-w/2;
    textp(fb,tx,y,letter,on);tx+=textp_width(letter)+1;
    if(sharp){rect(fb,tx,y+1,3,1,on);rect(fb,tx,y+3,3,1,on);pixel(fb,tx,y,on);pixel(fb,tx+2,y+4,on);pixel(fb,tx+1,y+2,on);tx+=4;}
    textp(fb,tx,y,oct,on);
}
static void piano_octave(uint8_t *fb,int x,int y,int v,int lo,int hi){
    int kx=x+2,ky=y+2;
    rect(fb,kx,ky,20,1,1);rect(fb,kx,ky+12,20,1,1);rect(fb,kx,ky,1,13,1);rect(fb,kx+19,ky,1,13,1);
    static const int8_t sx[3]={5,10,15};
    for(int i=0;i<3;i++){int s=sx[i];rect(fb,kx+s,ky,1,13,1);rect(fb,kx+s-2,ky,3,7,1);}
    int n=clampi(v,lo,hi),cx=x+12,ty=y+11;
    static const int8_t halo[8][2]={{-1,-1},{0,-1},{1,-1},{-1,0},{1,0},{-1,1},{0,1},{1,1}};
    for(int i=0;i<8;i++)note_text(fb,cx+halo[i][0],ty+halo[i][1],n,0);
    note_text(fb,cx,ty,n,1);
}
/* ---- RESONATOR ---- */
static const char *const RES_TYPES[5]={"OFF","STRNG","PIPE","CHORD","MODAL"};
static int res_type_index(int v){return v<5?v:imin(4,v*5/128);}
static void res_type_icon(uint8_t *fb,int x,int y,int type){
    switch(type){
    case 0:
        for(int i=2;i<21;i+=2){pixel(fb,x+i,y+2,1);pixel(fb,x+i,y+10,1);}
        for(int j=4;j<10;j+=2){pixel(fb,x+1,y+j,1);pixel(fb,x+21,y+j,1);}
        break;
    case 1:{int pu=6,pd=6;
        for(int i=0;i<=16;i++){int s=SINT[i*32/16]*4/256,u=6-s,d=6+s;
            if(i){fline(fb,x+3+i,y+pu,x+4+i,y+u,1);fline(fb,x+3+i,y+pd,x+4+i,y+d,1);}pu=u;pd=d;}
        break;}
    case 2:
        rect(fb,x+3,y+3,13,1,1);rect(fb,x+3,y+9,13,1,1);
        rect(fb,x+1,y+5,1,3,1);pixel(fb,x+2,y+4,1);pixel(fb,x+2,y+8,1);
        rect(fb,x+15,y+4,1,5,1);rect(fb,x+16,y+3,1,7,0);
        pixel(fb,x+7,y+3,0);pixel(fb,x+7,y+2,1);pixel(fb,x+8,y+2,1);
        hdots(fb,x+18,y+4,4);hdots(fb,x+19,y+6,3);hdots(fb,x+18,y+8,4);
        break;
    case 3:
        for(int j=1;j<12;j+=3)hdots(fb,x+3,y+j,17);
        for(int k=0;k<3;k++){int ny=y+9-k*3;rect(fb,x+8,ny-1,4,3,1);pixel(fb,x+8,ny-1,0);pixel(fb,x+11,ny+1,0);}
        rect(fb,x+11,y+0,1,9,1);rect(fb,x+12,y+0,2,1,1);pixel(fb,x+14,y+1,1);
        break;
    default:
        rframe(fb,x+2,y+2,19,5);
        rect(fb,x+6,y+7,1,3,1);rect(fb,x+16,y+7,1,3,1);rect(fb,x+4,y+10,5,1,1);rect(fb,x+14,y+10,5,1,1);
        vdots(fb,x+11,y+8,4);
    }
}
static void type_dots(uint8_t *fb,int x,int y,int n,int step,int first,int k){
    for(int i=0;i<n;i++){int dx=x+first+i*step;if(i==k)rect(fb,dx-1,y+15,3,3,1);else pixel(fb,dx,y+16,1);}
}
/* ---- FILTER drive fuzz ---- */
static void fuzz_wave(uint8_t *fb,int x,int cy,int w,int a,int v,unsigned t,int th){
    int amp=v<=64?v*a*256/64:a*256+(v-64)*a*256*2/63;
    int ph=(int)(t/40),f=(int)(t/70),have=0,prev=0;
    for(int i=0;i<w;i++){
        int sn=SINT[(i*64/14+ph)&63];
        int s=(sn*(amp/256)+(sn<0?-128:128))/256;
        int top=s>=a||s<=-a;s=clampi(s,-a,a);
        int fz=v>64?(v-64)/16:0;unsigned hh=hash8(i*13+f);
        if(top&&(int)(hh&3)<fz)s-=(s>0?1:-1)*(v>110&&(hh&4)?2:1);
        int yy=cy-s;
        for(int k=0;k<th;k++){if(have)fline(fb,x+i,prev+k,x+1+i,yy+k,1);else pixel(fb,x+1,yy+k,1);}
        prev=yy;have=1;
    }
}
/* ---- AMP ---- */
static const char *const AMP_TYPES[3]={"ONE","GATE","LOOP"};
static int amp_type_index(int v){return v<3?v:imin(2,v*3/128);}
static int amf_pos(int v){return v<9?9+(v+2)*871/100:v;}
static int amf_step(int p){int q=clampi(p-9,0,118),o=q/24,f=q%24;return imin(341,64*16*((24+f)<<o)/(24*44));}
static int curve_at(int p,int v){
    int w=v<64?64-v:v-64,q=256-p;
    int cubic=v<64?256-q*q*q/65536:p*p*p/65536;
    return (p*(64-w)+cubic*w)/64;
}
struct plot_ctx{int a,b,c,d,e,f,g;};
static int plot_curve(const void *vc,int i){const struct plot_ctx *c=vc;return c->b-curve_at(i*256/22,c->a)*16/256;}
static int plot_am(const void *vc,int i){
    const struct plot_ctx *c=vc;/* a=mid b=half c=d d=p e=t */
    int st=amf_step(c->d),off=(int)((unsigned)c->e/60);
    int ph=(int)((uint32_t)(i+off)*(uint32_t)st)>>4;
    return c->a-(c->c*SINT[ph&63]/127*c->b)/256;
}
static void amp_type_icon(uint8_t *fb,int x,int y,int type){
    int b=y+11;hdots(fb,x,b,22);
    if(type==0){fline(fb,x+1,b,x+5,y+1,1);fline(fb,x+5,y+1,x+20,b,1);}
    else if(type==1){fline(fb,x+1,b,x+4,y+1,1);rect(fb,x+4,y+1,11,1,1);fline(fb,x+14,y+1,x+20,b,1);}
    else for(int k=0;k<3;k++){int s=x+1+k*7;fline(fb,s,b,s+2,y+1,1);fline(fb,s+2,y+1,s+7,b,1);}
}
/* ---- sends (DEL / REV) ---- */
static void dot_ring(uint8_t *fb,int cx,int cy,int r){
    for(int a=0;a<64;a+=2){int s=SINT[a],k=SINT[(a+16)&63];
        pixel(fb,cx+(r*s+(s<0?-128:128))/256,cy-(r*k+(k<0?-128:128))/256,1);}
}
static void delay_send(uint8_t *fb,int x,int y,int v){
    int cx=x+12,cy=y+9;pixel(fb,cx,cy,1);
    for(int k=0;k<4;k++){int r=2+k*2,lo=k*32,solid=v>=lo+16||(k==3&&v==127);
        if(solid)ring_(fb,cx,cy,r);else if(v>lo)dot_ring(fb,cx,cy,r);else if(k==3)dot_ring(fb,cx,cy,r);}
}
static void reverb_send(uint8_t *fb,int x,int y,int v){
    rframe(fb,x+1,y+1,22,17);int L=v*128/127;
    for(int i=0;i<20;i++)for(int j=0;j<15;j++)if((int)((hash8((int)hash8(j*20+i)+j*20+i))>>1)<L)pixel(fb,x+2+i,y+2+j,1);
}
/* ---- FX ---- */
static const char *const DRIVE_TYPES[6]={"SOFT","SCRM","DIST","FUZZ","FOLD","HARD"};
static int drive_type_index(int v){return v<6?v:imin(5,v*6/128);}
static int type_y(int type,int i){
    int s=SINT[(i*64/20)&63],a=s<0?-s:s,sg=s<0?-1:1;
    switch(type){
    case 0:return (s*5+sg*128)/256;
    case 1:{int q=256-a;return sg*(5-5*q*q/65537);}
    case 2:return a<30?0:sg*5;
    case 3:return a<70?0:s>0?5:-2;
    case 4:{int u=a*9/256;return sg*(u<=5?u:10-u);}
    default:return sg*imin(3,(a*5+128)/256);
    }
}
static void fx_type_icon(uint8_t *fb,int x,int y,int type){
    hdots(fb,x+1,y+6,21);
    int prev=y+6-type_y(type,0);
    for(int i=1;i<=20;i++){int yy=y+6-type_y(type,i);fline(fb,x+1+i-1,prev,x+1+i,yy,1);prev=yy;}
}
static void spectrum(uint8_t *fb,int x,int y,int v){
    for(int i=0;i<6;i++){int h=clampi(8+(v-64)*(i*2-5)*7/(64*5),1,16);rect(fb,x+1+i*4,y+18-h,3,h,1);}
}
/* ---- TRIG ---- */
static const char *const CONDS[18]={"ALL","P75","P50","P25","P12","1:2","2:2","1:3","2:3","3:3","1:4","2:4","3:4","4:4","FILL","NFILL","1ST","N1ST"};
static const char *const RATES[8]={"1/32","1/24","1/16","1/12","1/8","1/6","1/4","1/3"};
/* LEN: gate length in tenths of a step, 0.5 * 2^(7*v/127) (1/32 note up to 4 bars). */
static const unsigned short LEN_TENTHS[128]={5,5,5,6,6,6,6,7,7,7,7,8,8,8,9,9,9,10,10,10,11,11,12,12,13,13,14,14,15,15,16,16,17,18,18,19,20,21,21,22,23,24,25,26,27,28,29,30,31,33,34,35,36,38,39,41,42,44,46,48,49,51,53,55,58,60,62,65,67,70,73,75,78,81,84,88,91,95,98,102,106,110,115,119,124,129,134,139,144,150,156,162,168,175,181,188,196,203,211,220,228,237,246,256,266,276,287,298,310,322,334,347,361,375,389,405,420,437,454,471,490,509,529,549,571,593,616,640};
static void len_str(char *out,int v){int u=(LEN_TENTHS[v&127]+2)/5;if(u>32)u=(u+2)/4*4;else if(u>=16)u=(u+1)/2*2;int a=u,b=32;while(b>1&&a%2==0){a/=2;b/=2;}char t[12];istr(out,a);scat(out,"/");istr(t,b);scat(out,t);}
static const char *const GATES[4]={"NOTE","EACH","HOLD","REST"};
static int eidx(int v,int n){return imin(n-1,v*n/128);}
static void pulse_dots(uint8_t *fb,int x,int y,int v){
    int n=1+v*8/128;
    for(int i=0;i<8;i++){int X=x+2+(i&3)*5,Y=y+3+(i>>2)*8;
        if(i<n)rect(fb,X,Y,4,6,1);else{pixel(fb,X+1,Y+2,1);pixel(fb,X+2,Y+3,1);}}
}
static void gate_icon(uint8_t *fb,int x,int y,int t){
    if(t==0)rect(fb,x+9,y+3,6,7,1);
    else if(t==1){for(int k=0;k<3;k++)rect(fb,x+3+k*7,y+3,4,7,1);}
    else if(t==2){rect(fb,x+3,y+3,18,7,1);pixel(fb,x+4,y+1,1);pixel(fb,x+11,y+1,1);pixel(fb,x+19,y+1,1);}
    else{hdots(fb,x+8,y+3,8);hdots(fb,x+8,y+9,8);vdots(fb,x+8,y+3,7);vdots(fb,x+15,y+3,7);}
    for(int i=0;i<4;i++){int dx=x+6+i*4;if(i==t)rect(fb,dx-1,y+15,3,3,1);else pixel(fb,dx,y+16,1);}
}
/* ---- page tables ---- */
enum{PG_RES,PG_FILTER,PG_AMP,PG_DELAY,PG_REVERB,PG_MASTER,PG_TRIG,PG_FX,PG_NONE};
static int page_of_view(int view){
    switch(view){case MD_VIEW_TRIGGER:return PG_TRIG;case MD_VIEW_FILTER:return PG_FILTER;case MD_VIEW_RESONATOR:return PG_RES;
    case MD_VIEW_AMP:return PG_AMP;case MD_VIEW_FX:return PG_FX;case MD_VIEW_DELAY:return PG_DELAY;case MD_VIEW_REVERB:return PG_REVERB;
    case MD_VIEW_MASTER:return PG_MASTER;default:return PG_NONE;}
}
static int page_count(int page){return page==PG_MASTER?2:8;}
static int page_own_labels(int page){return page==PG_TRIG||page==PG_FX;}
static const char *const trig_page_labels[8]={"ROOT","VEL","LEN","COND","RTRG","RATE","MICR","GATE"};
static const char *const fx_page_labels[8]={"DRIVE","BIAS","TONE","TYPE","DEL","REV","SRR","BITS"};
/* -1: the tile stays as the base frame drew it; 0: not drawn here; 1: cleared and drawn */
static int tile_mode(int page,int i){
    switch(page){
    case PG_RES:case PG_TRIG:case PG_FX:return 1;
    case PG_FILTER:return i==4||i==5?0:1;
    case PG_AMP:return i==5?0:1;
    case PG_DELAY:return i==6?1:-1;
    case PG_REVERB:return i<2?1:-1;
    default:return i==2||i==3?1:-1;
    }
}
static int tile_span(int page,int i){return page==PG_AMP&&i==4?2:1;}
/* label text for dials that replace the label row while not selected (NULL: keep what the base frame drew) */
static const char *tile_label(int page,int i,int v){
    if(page==PG_RES&&i==4)return RES_TYPES[res_type_index(v)];
    if(page==PG_AMP&&i==3)return AMP_TYPES[amp_type_index(v)];
    if(page==PG_FX&&i==3)return DRIVE_TYPES[drive_type_index(v)];
    if(page==PG_TRIG&&i==7)return GATES[eidx(v,4)];
    return 0;
}
static void signed_str(char *out,int v){if(v>0){out[0]='+';istr(out+1,v);}else istr(out,v);}
/* selected-value text of an own-label page */
static void own_value(char *out,int page,int i,int v){
    if(page==PG_TRIG){
        switch(i){
        case 2:len_str(out,v);return;case 3:scat(out,CONDS[eidx(v,18)]);return;
        case 4:istr(out,1+v*8/128);return;case 5:scat(out,RATES[eidx(v,8)]);return;
        case 6:{int d=v-64;if(d>0){out[0]='+';istr(out+1,d);}else istr(out,d);return;}
        case 7:scat(out,GATES[eidx(v,4)]);return;
        default:istr(out,clampi(v,0,127));return;}
    }
    if(i==1||i==2){int d=v-64;if(d>0){out[0]='+';istr(out+1,d);}else istr(out,d);return;}
    if(i==3){scat(out,DRIVE_TYPES[drive_type_index(v)]);return;}
    if(i==7){istr(out,16-v*15/127);scat(out,"B");return;}
    istr(out,v);
}
static void tile_draw(uint8_t *fb,int page,int i,int x,int y,int v,unsigned t,const int *vals){
    switch(page){
    case PG_RES:
        switch(i){
        case 0:piano_octave(fb,x,y,v,24,96);break;
        case 1:{
            textp(fb,x+5,y+0,"D",1);textp(fb,x+15,y+0,"W",1);
            int wet=(v*9+63)/127,dry=9-wet;
            for(int k=0;k<2;k++){int bx=k?x+14:x+4,h=k?wet:dry;rframe(fb,bx,y+6,7,13);if(h)rect(fb,bx+2,y+17-h,3,h,1);}
            for(int j=0;j<13;j+=2)pixel(fb,x+12,y+6+j,1);
            break;}
        case 2:{
            int r=isqrt_(v*127),a=1+r*7/127,len=5+r*15/127,cy=y+9,prev=cy;
            hdots(fb,x+1,cy,23);
            for(int k=0;k<22;k++){int amp=k<len?a*(len-k)/len:0,yy=cy-COST[(k*8)&63]*amp/256;
                if(k)fline(fb,x+1+k,prev,x+2+k,yy,1);
                prev=yy;}
            break;}
        case 3:draw_dial(fb,x,y,MD_DIAL_DECAY,v);break;
        case 4:{int tp=res_type_index(v);res_type_icon(fb,x+1,y+0,tp);type_dots(fb,x,y,5,4,4,tp);break;}
        case 5:spectrum(fb,x,y,v);break;
        case 6:{
            int n=2+(v*3+63)/127,span=22,px=x+1,py=y+9;
            for(int k=1;k<=n*2;k++){int nx=x+1+k*span/(n*2),ny=k==n*2?y+9:(k&1?y+4:y+14);fline(fb,px,py,nx,ny,1);px=nx;py=ny;}
            break;}
        default:{
            int p=x+2+(v*19+63)/127,base=y+14,top=y+6;
            hdots(fb,x+1,base,23);fline(fb,x+1,base,p,top,1);fline(fb,p,top,x+22,base,1);
            rect(fb,p-1,top-4,3,2,1);pixel(fb,p,top-2,1);
        }}
        break;
    case PG_FILTER:
        switch(i){
        case 0:draw_dial(fb,x,y,MD_DIAL_ATTACK,v);break;
        case 1:draw_dial(fb,x,y,MD_DIAL_DECAY,v);break;
        case 2:{
            vdots(fb,x+5,y+1,17);rect(fb,x+4,y+15,3,3,1);pixel(fb,x+5,y+16,0);
            int s=x+5+(v*17+63)/127;
            if(s>x+5)rect(fb,x+5,y+17,s-x-5,1,1);
            rect(fb,s,y+3,1,15,1);rect(fb,s,y+3,x+23-s,1,1);break;}
        case 3:{
            fuzz_wave(fb,x,y+9,22,7,v,t,1+(v*2+63)/127);
            if(v>100){int k=(v-100)*14/27,f=(int)(t/70);
                for(int a=0;a<24;a++)for(int b=0;b<19;b++)if((int)(hash8(a*31+b*7+f*101)&63)<k)pixel(fb,x+a,y+b,0);}
            break;}
        case 6:{
            int base=y+17,w=7-v*5/127,h=v*16/127,prev=base;hdots(fb,x+1,base,23);
            for(int k=0;k<=22;k++){int d=k-11,yy=base-h*w*w*(121-d*d)/(121*(w*w+d*d));if(k)fline(fb,x+k,prev,x+1+k,yy,1);prev=yy;}
            break;}
        default:draw_dial(fb,x,y,MD_DIAL_BIPOLAR,v);
        }
        break;
    case PG_AMP:
        switch(i){
        case 0:draw_dial(fb,x,y,MD_DIAL_ATTACK,v);break;
        case 1:draw_dial(fb,x,y,MD_DIAL_DECAY,v);break;
        case 2:{struct plot_ctx c={v,y+17,0,0,0,0,0};
            for(int k=0;k<=22;k+=3)pixel(fb,x+1+k,y+17-k*16/22,1);
            plot(fb,x+1,22,plot_curve,&c);break;}
        case 3:{int tp=amp_type_index(v);amp_type_icon(fb,x+1,y+1,tp);type_dots(fb,x,y,3,4,8,tp);break;}
        case 4:{
            int d=vals[5],p=amf_pos(v);
            half_gauge(fb,x,y,p);
            rframe(fb,x+26,y+1,25,17);hdots(fb,x+28,y+9,21);
            struct plot_ctx c={y+9,6,d,p,(int)t,0,0};
            plot(fb,x+28,20,plot_am,&c);break;}
        case 6:center_bar(fb,x,y,v);break;
        default:draw_dial(fb,x,y,MD_DIAL_REGULAR,v);
        }
        break;
    case PG_DELAY:reverb_send(fb,x,y,v);break;
    case PG_REVERB:
        if(i==0){
            vdots(fb,x+5,y+1,17);rect(fb,x+4,y+15,3,3,1);pixel(fb,x+5,y+16,0);
            int s=x+5+(v*17+63)/127;
            if(s>x+5)rect(fb,x+5,y+17,s-x-5,1,1);
            rect(fb,s,y+3,1,15,1);rect(fb,s,y+3,x+23-s,1,1);
        }else draw_dial(fb,x,y,MD_DIAL_DECAY,v);
        break;
    case PG_TRIG:
        switch(i){
        case 0:piano_octave(fb,x,y,v,0,127);break;
        case 1:level_bar(fb,x,y,v);break;
        case 2:draw_dial(fb,x,y,MD_DIAL_REGULAR,v);break;
        case 3:value_box(fb,x,y,CONDS[eidx(v,18)],0);break;
        case 4:pulse_dots(fb,x,y,v);break;
        case 5:value_box(fb,x,y,RATES[eidx(v,8)],0);break;
        case 6:center_bar(fb,x,y,v);break;
        default:gate_icon(fb,x,y,eidx(v,4));
        }
        break;
    default:
        switch(i){
        case 0:{
            fuzz_wave(fb,x,y+9,22,7,v,t,1+(v*2+63)/127);
            if(v>100){int k=(v-100)*14/27,f=(int)(t/70);
                for(int a=0;a<24;a++)for(int b=0;b<19;b++)if((int)(hash8(a*31+b*7+f*101)&63)<k)pixel(fb,x+a,y+b,0);}
            break;}
        case 1:center_bar(fb,x,y,v);break;
        case 2:spectrum(fb,x,y,v);break;
        case 3:{int k=drive_type_index(v);fx_type_icon(fb,x+1,y+1,k);type_dots(fb,x,y,6,3,4,k);break;}
        case 4:delay_send(fb,x,y,v);break;
        case 5:reverb_send(fb,x,y,v);break;
        default:draw_dial(fb,x,y,MD_DIAL_REGULAR,v);
        }
    }
}
/* drawPageDials(): sel = selected tile or 255, vals = 8 raw values (selected one already replaced by the edit value) */
static void page_draw(uint8_t *fb,int page,const int *vals,unsigned t,int sel){
    int n=page_count(page),clamped[8];
    for(int i=0;i<8;i++)clamped[i]=imin(127,vals[i]);
    if(page_own_labels(page))for(int i=0;i<n;i++){
        int x=20+(i%4)*27,y=i<4?11:39,v=clamped[i];
        rect(fb,x-1,y,26,25,0);
        if(sel==i){char buf[12]={0};own_value(buf,page,i,v);rrect(fb,x,y+19,24,6,1);ctext(fb,x+12,y+20,buf,0);}
        else{const char *lab=tile_label(page,i,v);ctext(fb,x+12,y+20,lab?lab:page==PG_TRIG?trig_page_labels[i]:fx_page_labels[i],1);}
    }
    for(int i=0;i<n;i++){
        if(tile_mode(page,i)<=0)continue;
        int x=20+(i%4)*27,y=i<4?11:39,w=tile_span(page,i)*27-3;
        rect(fb,x-1,y,w+2,19,0);
        tile_draw(fb,page,i,x,y,clamped[i],t,clamped);
        const char *lab=tile_label(page,i,vals[i]);
        if(lab&&sel!=i){rect(fb,x,y+19,24,6,0);ctext(fb,x+12,y+20,lab,1);}
    }
}
/* ---- two-column browser window (browser.js) ---- */
static void list_scrollbar(uint8_t *fb,int x,int y,int w,int h,int count,int cursor,int visible){
    for(int j=0;j<h;j++)for(int i=1;i<w-1;i++)if((i+j)&1)pixel(fb,x+i,y+j,1);
    int th=count<=visible?h:imin(h,imax(14,2*h*visible/count)),t=count<=visible?0:(h-th)*cursor/(count-1);
    rect(fb,x,y+t,w,th,0);rect(fb,x,y+t,w,1,1);rect(fb,x,y+t+th-1,w,1,1);rect(fb,x,y+t,1,th,1);rect(fb,x+w-1,y+t,1,th,1);
}
struct columns{const char *title;const char *const *folders;int nf;const char *const *items;int ni;int widest,fi,li,col,pick,count,cursor;};
static void browser_column(uint8_t *fb,const char *const *items,int n,int cur,int x,int w,int active,int top,int rows){
    int first=imax(0,imin(cur-(rows>>1),n-rows));
    for(int r=0;r<rows&&first+r<n;r++){
        int k=first+r,ry=top+r*9+1,on=k==cur;
        if(on&&active){rect(fb,x-1,ry,w,7,1);textp(fb,x+1,ry+1,items[k],0);}
        else{textp(fb,x+1,ry+1,items[k],1);if(on){rect(fb,x-1,ry-1,w,1,1);rect(fb,x-1,ry+7,w,1,1);}}
    }
}
static void columns_overlay(uint8_t *fb,const struct columns *c){
    int top=10,rows=(64-top)/9,fw=0;
    for(int i=0;i<c->nf;i++)fw=imax(fw,textp_width(c->folders[i]));
    fw+=4;
    int pw=c->widest+4,right=128-5-2,x0=imax(20,right-pw-4-fw-3),fx=x0+3,px=fx+fw+4;
    rect(fb,x0-1,0,129-x0,64,0);rect(fb,x0,0,1,64,1);
    char title[24]={0};if(c->pick)scat(title,"PICK ");scat(title,c->title);
    textp(fb,fx,2,title,1);
    for(int i=0;i<right-1-fx;i+=2)pixel(fb,fx+i,8,1);
    vdots(fb,px-3,top,64-top);
    browser_column(fb,c->folders,c->nf,c->fi,fx,fw,c->col==0||!c->pick,top,rows);
    browser_column(fb,c->items,c->ni,c->li,px,right-px,c->col==1||!c->pick,top,rows);
    list_scrollbar(fb,128-5,0,5,64,c->count,c->cursor,rows);
}
/* ---- LFO page (lfo.js) ---- */
static const char *const lfo_wave_names[7]={"TRI","SINE","SQR","SAW","EXPO","RAMP","RAND"};
static const char *const lfo_mode_names[5]={"FREE","TRIG","HOLD","ONE","HALF"};
static const int8_t EXPO_T[64]={32,28,23,20,16,13,10,7,4,2,-1,-3,-5,-7,-8,-10,-12,-13,-14,-16,-17,-18,-19,-20,-20,-21,-22,-23,-23,-24,-24,-25,-25,-26,-26,-27,-27,-27,-28,-28,-28,-29,-29,-29,-29,-29,-30,-30,-30,-30,-30,-30,-30,-31,-31,-31,-31,-31,-31,-31,-31,-31,-31,-31};
static const int8_t RAND_T[8]={18,-12,28,-26,6,-30,22,-4};
static int wave_at(int w,int p){
    p&=63;
    switch(w){
    case 0:return p<16?p*2:p<48?32-(p-16)*2:(p-64)*2;
    case 1:return SINT[p]>>3;
    case 2:return p<32?28:-28;
    case 3:return 32-p;
    case 4:return EXPO_T[p];
    case 5:return p-32;
    default:return RAND_T[p>>3];
    }
}
static int wave_y(int w,int p,int y,int h){int half=(h-1)/2;return y+half-wave_at(w,p)*half/32;}
static const char *const lfo_dest_all[41]={"OFF","SYN A","SYN B","SYN C","SYN D","SYN E","SYN F","SYN G","SYN H","BASE","WIDTH","RES","F.DLY","F.ATK","F.DEC","F.ENV","F.DRV","TYPE","TUNE","R.DEC","R.MIX","TONE","STRCT","POS","EXCT","A.ATK","A.DEC","A.TYP","CURVE","AMF","AMD","PAN","VOL","SRR","DRIVE","BIAS","DEL","REV","LEVEL","TONE","BITS"};
static const char *const lfo_mult_all[24]={"B1","B2","B4","B8","B16","B32","B64","B128","B256","B512","B1K","B2K","F1","F2","F4","F8","F16","F32","F64","F128","F256","F512","F1K","F2K"};
static const char *const lfo_section_short[5]={"SYN","FLT","RES","AMP","FX"};
static const int lfo_section_from[5]={1,9,17,25,33};
static const char *const lfo_section_names[4][8]={{"BASE","WIDTH","RES","DELAY","ATTCK","DECAY","ENV","DRIVE"},{"TYPE","TUNE","DECAY","MIX","TONE","STRCT","POS","EXCIT"},{"ATTCK","DECAY","TYPE","CURVE","AMF","AMD","PAN","VOL"},{"SRR","DRIVE","BIAS","DELAY","REVRB","LEVEL","TONE","BITS"}};
struct dest_info{int sec;const char *shortn,*name;};
static struct dest_info dest_info(int d,const char *const *machine_labels){
    struct dest_info r={-1,"","OFF"};
    if(d<=0)return r;
    for(int s=4;s>=0;s--)if(d>=lfo_section_from[s]){
        int k=d-lfo_section_from[s];r.sec=s;r.shortn=lfo_section_short[s];
        r.name=s==0?(machine_labels[k]&&machine_labels[k][0]?machine_labels[k]:lfo_dest_all[d]):lfo_section_names[s-1][k];
        return r;
    }
    return r;
}
struct lfo_state{int spd,mult,fade,dest,wave,sph,mode,dep;unsigned t;int dest_hot,phase_hot;const char *const *labels;};
static void fade_box(uint8_t *fb,int x,int y,int val,int sel){
    int bx=x,by=y,ink=!sel;
    rbox(fb,bx,by,24,19,sel);
    int x0=bx+2,iw=20,yt=by+2,yb=by+16,f=val-64,L=iabs(f)*(iw-1)/64;
    if(f==0){ctext(fb,x+12,by+7,"OFF",ink);return;}
    for(int i=0;i<iw;i+=2)pixel(fb,x0+i,yb,ink);
    if(f<0){fline(fb,x0,yb,x0+L,yt,ink);rect(fb,x0+L,yt,iw-L,1,ink);}
    else{rect(fb,x0,yt,iw-L,1,ink);fline(fb,x0+iw-1-L,yt,x0+iw-1,yb,ink);}
}
static void wave_wide(uint8_t *fb,int x,int y,const struct lfo_state *c){
    int W=51,p0=c->sph>>1,h=15,wy=y+2,have=0,py=0;
    hdots(fb,x,wy+(h-1)/2,W);
    for(int i=0;i<W;i++){int yy=wave_y(c->wave,p0+i*64/W,wy,h);
        if(!have)pixel(fb,x,yy,1);else fline(fb,x+i-1,py,x+i,yy,1);py=yy;have=1;}
    int play=(p0+(int)(c->t*(unsigned)imax(1,iabs(c->spd-64))/1600u))&63;
    disc(fb,x+(((play-p0)&63)*W)/64,wave_y(c->wave,play,wy,h),1);
}
static void dest_box(uint8_t *fb,int x,int y,const struct lfo_state *c,int sel){
    struct dest_info info=dest_info(c->dest,c->labels);int ink=!sel,w=box_width(info.name),bx=x+12-(w>>1);
    rbox(fb,bx,y,w,19,sel);
    if(info.sec<0){ctext(fb,x+12,y+7,"OFF",ink);return;}
    rect(fb,bx+1,y+1,w-2,7,!sel);
    ctext(fb,x+12,y+2,info.shortn,sel);
    ctext(fb,x+12,y+11,info.name,ink);
}
static void dest_list_overlay(uint8_t *fb,const struct lfo_state *c){
    const char *folders[6]={"OFF","SYNTH","FILTER","RESONATOR","AMP","FX"};
    const char *items[41];int n=0,widest=0;
    struct dest_info cur=dest_info(c->dest,c->labels);
    for(int k=0;k<41;k++)widest=imax(widest,textp_width(dest_info(k,c->labels).name));
    for(int k=0;k<41;k++)if(dest_info(k,c->labels).sec==cur.sec)items[n++]=dest_info(k,c->labels).name;
    int li=0;for(int k=0,j=0;k<41;k++)if(dest_info(k,c->labels).sec==cur.sec){if(k==c->dest)li=j;j++;}
    struct columns cc={"DESTINATION",folders,6,items,n,widest,cur.sec+1,li,1,0,41,c->dest};
    columns_overlay(fb,&cc);
}
/* selected: 0..7 = parameter index (SPD MULT FADE DEST WAVE SPH MODE DEP), 255 none; lock bit tiles are inverted by the caller */
static void lfo_page(uint8_t *fb,const struct lfo_state *c,int selected){
    rect(fb,19,8,109,56,0);
    static const int8_t plan[8]={0,1,2,3,4,-1,6,7};
    for(int i=0;i<8;i++){
        int name=plan[i];if(name<0)continue;
        int x=20+(i%4)*27,y=i<4?11:39,ly=y+20,sel=selected==name;
        char buf[12]={0};
        switch(name){
        case 0:half_gauge(fb,x,y,c->spd);if(sel)signed_str(buf,c->spd-64);label_row(fb,x,ly,sel?buf:"SPD",sel);break;
        case 1:value_box(fb,x,y,lfo_mult_all[c->mult],sel);label_row(fb,x,ly,"MULT",sel);break;
        case 2:fade_box(fb,x,y,c->fade,sel);if(sel)signed_str(buf,c->fade-64);label_row(fb,x,ly,sel?buf:"FADE",sel);break;
        case 3:dest_box(fb,x,y,c,sel);label_row(fb,x,ly,"DEST",sel);break;
        case 4:{
            int selw=selected==4,selp=selected==5;
            wave_wide(fb,x,y,c);
            label_row(fb,x,ly,lfo_wave_names[c->wave],selw);
            if(selp||c->phase_hot)istr(buf,c->sph);
            label_row(fb,x+27,ly,selp||c->phase_hot?buf:"PHASE",selp);
            break;}
        case 6:value_box(fb,x,y,lfo_mode_names[c->mode],sel);label_row(fb,x,ly,"MODE",sel);break;
        default:draw_dial(fb,x,y,MD_DIAL_BIPOLAR,c->dep);if(sel)signed_str(buf,c->dep-64);label_row(fb,x,ly,sel?buf:"DEP",sel);
        }
    }
    if(c->dest_hot)dest_list_overlay(fb,c);
}
#endif
