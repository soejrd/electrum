/* SPDX-License-Identifier: MIT
 * SEQ page (SHIFT+TRIGGER), preset browser and toast. Port of simulator/playground/lib/seqpage.js.
 * Display only: the generators and the editing model live with whoever fills the state bytes (see source.h, bytes 87..106).
 */
#ifndef MD_DISPLAY_SEQ_H
#define MD_DISPLAY_SEQ_H
static const char *const seq_modes[4]={"EUCL","GRID","XFRM","PRST"};
static const char *const seq_layers[3]={"BD","SD","HH"};
static const char *const seq_flips[4]={"NONE","REV","INV","MIRR"};
static const char *const seq_folders[5]={"BEATS","KICK","SNARE","HATS","PERC"};
static const int seq_folder_size[5]={6,4,3,4,3};
static const int seq_folder_start[5]={0,6,10,13,17};
static const char *const seq_preset_names[20]={"4FLR","BACK","OFFB","8THS","16TH","SYNC","4FLR","BROKN","HALF","SYNC","BACK","GHOST","ROLL","8THS","OFFB","16TH","SWING","CLAP","TOMS","CLAVE"};
static const int seq_preset_folder[20]={0,0,0,0,0,0,1,1,1,1,2,2,2,3,3,3,3,4,4,4};
/* Toast IDs (state byte 99). 10 = ASSIGNED is composed from the track and its machine: "TRACK nn  FAM ROLE". */
static const char *const toast_texts[35]={"","SEQ WRITTEN","LIVE ON","LIVE OFF","UNDONE","CLEARED","SAVED","RELOADED","NO SAVED PATTERN","STORAGE ERROR",
    "","SORT BY SOUND","SORT BY ENGINE","RENAMED","NAME IS EMPTY","SETTING SAVED","COPIED","PASTED","NOTHING COPIED",
    "LOADED","WRITE PROTECTED","EMPTY SLOT","SLOT IN USE","DELETED","PROTECTED","UNPROTECTED","PROJECT IN USE","PRESET LOCKED","LOCK REMOVED","NO ROOM","CPU FULL","LIVE REC","QUANTIZE ON","QUANTIZE OFF","RESTARTED"};
#define SEQ_TOAST_MS 1500
static int seq_hits(int v){return (v*16+63)/127;}
static int seq_rot(int v){return v*16/128-8;}
static int seq_preset_index(int v){return imin(19,v*20/128);}
static int seq_widest(void){int w=0;for(int i=0;i<20;i++)w=imax(w,textp_width(seq_preset_names[i]));return w;}
static void preset_box(uint8_t *fb,int x,int y,int d,int sel){
    int k=seq_preset_index(d);const char *folder=seq_folders[seq_preset_folder[k]],*name=seq_preset_names[k];
    int w=box_width(name),bx=x+12-(w>>1),ink=!sel;
    rbox(fb,bx,y,w,19,sel);rect(fb,bx+1,y+1,w-2,7,!sel);
    ctext(fb,x+12,y+2,folder,sel);ctext(fb,x+12,y+11,name,ink);
}
/* kinds: 0 num, 1 bipolar, 2 box, 3 preset, 4 hits, 5 x, 6 y */
struct seq_param{const char *label;int slot,kind,index;};
static const struct seq_param seq_params[4][4]={
    {{"HITS",1,4,0},{"ROT",2,1,1},{0,0,0,0},{0,0,0,0}},
    {{"X",1,5,0},{"Y",2,6,1},{"DENS",3,0,2},{"LAYER",4,2,3}},
    {{"ROT",1,1,0},{"FLIP",2,2,1},{"THIN",3,0,2},{"FILL",4,0,3}},
    {{"PRST",3,3,0},{"VEL",4,0,1},{0,0,0,0},{0,0,0,0}}};
static void seq_value_text(char *out,int mode,const struct seq_param *sp,int v){
    if(mode==0&&sp->index==0){istr(out,seq_hits(v));return;}
    if(sp->kind==1){int r=seq_rot(v);if(r>0){out[0]='+';istr(out+1,r);}else istr(out,r);return;}
    if(mode==1&&sp->index==3){scat(out,seq_layers[v*3/128]);return;}
    if(mode==2&&sp->index==1){scat(out,seq_flips[v*4/128]);return;}
    if(mode==3&&sp->index==0){scat(out,seq_preset_names[seq_preset_index(v)]);return;}
    if(mode==3&&sp->index==1){istr(out,v*100/64);scat(out,"%");return;}
    istr(out,v);
}
static void seq_tile(uint8_t *fb,int mode,const struct seq_param *sp,int x,int y,int v){
    switch(sp->kind){
    case 0:draw_dial(fb,x,y,MD_DIAL_REGULAR,v);break;
    case 1:draw_dial(fb,x,y,MD_DIAL_BIPOLAR,v);break;
    case 2:value_box(fb,x,y,mode==1?seq_layers[v*3/128]:seq_flips[v*4/128],0);break;
    case 4:{
        int n=seq_hits(v),cx=x+12,cy=y+9;char buf[4];
        for(int j=0;j<16;j++){int px=ax_(cx,8,j*4),py=ay_(cy,8,j*4);
            if(n&&(j*n)%16<n)rect(fb,px-1,py-1,3,3,1);else pixel(fb,px,py,1);}
        istr(buf,n);ctext(fb,cx,cy-2,buf,1);break;}
    case 5:{int m=x+2+v*17/127;hdots(fb,x+1,y+9,22);rect(fb,m,y+5,3,9,1);break;}
    case 6:{int m=y+16-v*13/127;vdots(fb,x+12,y+1,18);rect(fb,x+8,m-1,9,3,1);break;}
    }
}
static void draw_toast(uint8_t *fb,const char *str,int age){
    int a=age*45/SEQ_TOAST_MS,total=45,lift=a<5?5-a:a>total-5?5-(total-a):0,y=55+lift,w=textp_width(str)+8,x=128-w;
    rect(fb,x-1,y-1,w+1,10,0);rect(fb,x,y,w,9,1);textp(fb,x+4,y+2,str,0);
}
/* Toast on its own: the SEQ page uses it, and so can menus and overlays on any other page. */
static void toast_overlay(uint8_t *fb,const uint8_t *s){
    int id=s[99],age=s[100]|(s[101]<<8);char str[40];str[0]=0;
    if(id<1||id>34||age>=SEQ_TOAST_MS)return;
    if(id==10){
        int m=-1;for(int i=0;i<(int)(sizeof machines/sizeof *machines);i++)if(machines[i].id==s[3])m=i;
        if(m<0)return;
        int t=s[2]>99?99:s[2];char num[3]={(char)('0'+t/10),(char)('0'+t%10),0};
        scat(str,"TRACK ");scat(str,num);scat(str,"  ");scat(str,machines[m].family);scat(str," ");scat(str,machines[m].role);
    }else scat(str,toast_texts[id]);
    if(str[0])draw_toast(fb,str,age);
}
/* s[92] mode, s[93] selected slot (255 none), s[94] live, s[95] bit0 pick bit1 list hot, s[96..98] pick folder/item/column, s[102..105] mode values */
static void seq_page(uint8_t *fb,const uint8_t *s){
    int mode=s[92]&3,sel=s[93],p[4];
    for(int i=0;i<4;i++)p[i]=imin(127,s[102+i]);
    rect(fb,20,0,75,8,0);text_base(fb,20,1,"SEQ",1,5);
    if(s[94])text_base(fb,45,1,"LIVE",1,5);
    rect(fb,20,8,108,56,0);
    value_box(fb,20,11,seq_modes[mode],sel==0);label_row(fb,20,31,sel==0?seq_modes[mode]:"MODE",sel==0);
    for(int k=0;k<4;k++){
        const struct seq_param *sp=&seq_params[mode][k];if(!sp->label)continue;
        int x=20+(sp->slot&3)*27,y=sp->slot<4?11:39,v=p[sp->index],on=sel==sp->slot;
        char buf[16]={0};
        if(sp->kind==3)preset_box(fb,x,y,v,on);else seq_tile(fb,mode,sp,x,y,v);
        if(on)seq_value_text(buf,mode,sp,v);
        label_row(fb,x,y+20,on?buf:sp->label,on);
    }
    if(mode==3&&(s[95]&3)){
        struct columns c;const char *items[6];int pick=s[95]&1,fi,li,col;
        if(pick){fi=imin(4,s[96]);li=s[97];col=s[98]&1;}
        else{int k=seq_preset_index(p[0]);fi=seq_preset_folder[k];li=k-seq_folder_start[fi];col=1;}
        li=imin(li,seq_folder_size[fi]-1);
        for(int i=0;i<seq_folder_size[fi];i++)items[i]=seq_preset_names[seq_folder_start[fi]+i];
        c=(struct columns){"PRESET",seq_folders,5,items,seq_folder_size[fi],seq_widest(),fi,li,col,pick,20,seq_folder_start[fi]+li};
        columns_overlay(fb,&c);
    }
    toast_overlay(fb,s);
}

/* ---- ACCENT / SLIDE windows (window IDs 4 / 5; playground/lib/patterns.js) ---- */
/* Halo (locked 17 Dec 2026): a 2px black margin that follows the outline of the window and its hard shadow, rounded and stepped
 * corners included: every pixel within a rounded 5x5 neighbourhood (its corners left out) of the window/shadow shape is cleared. */
static int in_window_shape(int px,int py,int x,int y,int w,int h){
    for(int k=0;k<4;k+=2){int rx=x+k,ry=y+k;
        if(px>=rx&&px<rx+w&&py>=ry&&py<ry+h&&!((px==rx||px==rx+w-1)&&(py==ry||py==ry+h-1)))return 1;}
    return 0;
}
static void halo(uint8_t *fb,int x,int y,int w,int h){
    for(int py=y-2;py<y+h+4;py++)for(int px=x-2;px<x+w+4;px++){
        if(px>x+2&&px<x+w-1&&py>y+2&&py<y+h-1)continue;
        if(in_window_shape(px,py,x,y,w,h))continue;
        int near=0;
        for(int dy=-2;dy<=2&&!near;dy++)for(int dx=-2;dx<=2;dx++){
            if((dx==2||dx==-2)&&(dy==2||dy==-2))continue;
            if(in_window_shape(px+dx,py+dy,x,y,w,h)){near=1;break;}
        }
        if(near)pixel(fb,px,py,0);
    }
}
static void window_chrome(uint8_t *fb,int x,int y,int w,int h,const char *title){
    halo(fb,x,y,w,h);rrect(fb,x+2,y+2,w,h,1);rrect(fb,x,y,w,h,0);rframe(fb,x,y,w,h);
    rect(fb,x,y,w,8,1);pixel(fb,x,y,0);pixel(fb,x+w-1,y,0);textp(fb,x+3,y+2,title,0);
}
static int step_x(int i){return 9+i*7;}
static void cursor_mark(uint8_t *fb,int i,int y){rect(fb,step_x(i)+1,y,3,1,1);pixel(fb,step_x(i)+2,y+1,1);}
/* s[107] scope, 108 track, 109 cursor step, 110 accent level 0..15, 111..112 steps of the shown scope, 113..114 tracks with an own pattern,
 * 115..116 level chip age in ms (accent), 117..132 slide values (255 = no lock) */
static void tab_bar(uint8_t *fb,const uint8_t *s){
    char t[8]="TRK ";int trk=imin(15,s[108]);t[4]=(char)('0'+(trk+1)/10);t[5]=(char)('0'+(trk+1)%10);t[6]=0;
    int wa=textp_width("ALL"),wt=textp_width(t),xt=6+116-5-wt,xa=xt-10-wa;
    for(int k=0;k<2;k++){
        int x=k?xt:xa,w=k?wt:wa,on=k?s[107]!=0:s[107]==0;
        if(on){rect(fb,x-3,7,w+6,8,0);pixel(fb,x-3,7,1);pixel(fb,x+w+2,7,1);}
        textp(fb,x,8,k?t:"ALL",on);
    }
}
static void step_window(uint8_t *fb,const uint8_t *s,int slide){
    unsigned steps=s[111]|((unsigned)s[112]<<8),own=s[113]|((unsigned)s[114]<<8);
    int cur=s[109]&15,scope=s[107]!=0,trk=imin(15,s[108]),amt=imin(15,s[110]);
    int page=s[39]>>4>1&&s[39]<=0x44?(s[39]&15)-1:0;char title[12]={0};
    scat(title,slide?"SLIDE":"ACCENT");
    if(s[39]>>4>1&&s[39]<=0x44){char at[5]={' ',(char)('1'+page),':',(char)('0'+(s[39]>>4)),0};scat(title,at);}
    window_chrome(fb,6,6,116,51,title);tab_bar(fb,s);
    if(!slide){
        for(int t=0;t<16;t++){int x=step_x(t);
            if(own&(1u<<t))rect(fb,x,18,5,5,1);else frame_(fb,x,18,5,5);
            if(scope&&t==trk)rframe(fb,x-1,17,7,7);}
        for(int i=0;i<16;i++){int x=step_x(i),on=(steps>>i)&1,h=on?4+amt*10/15:3;
            rect(fb,x,51-h,5,h,1);if(on)rect(fb,x+1,51-h-3,3,1,1);
            if(i==cur)cursor_mark(fb,i,53);}
        int age=s[115]|(s[116]<<8);
        if(age<1000){rrect(fb,30,26,68,11,0);rframe(fb,30,26,68,11);
            for(int i=0;i<15;i++){if(i<amt)rect(fb,34+i*3,29,2,5,1);else pixel(fb,35+i*3,31,1);}
            number(fb,90,29,(unsigned)amt,1);}
        return;
    }
    const uint8_t *val=s+117;int nodes[16],n=0;
    for(int i=0;i<16;i++){int x=step_x(i),lock=val[i]<=127,on=(steps>>i)&1,y=18;
        if(lock){if(on)rect(fb,x,y,5,5,1);else frame_(fb,x,y,5,5);}
        else if(on)rect(fb,x+1,y+1,3,3,1);else pixel(fb,x+2,y+2,1);
        if(i==cur)cursor_mark(fb,i,y+7);
        if(lock)nodes[n++]=i;}
    for(int k=0;k<n;k++){int i=nodes[k],x0=step_x(i)+2,x1=k+1<n?step_x(nodes[k+1])+2:step_x(15)+2,y0=46-val[i]*17/127;
        if(((steps>>i)&1)&&k+1<n)fline(fb,x0,y0,x1,46-val[nodes[k+1]]*17/127,1);else hdots(fb,x0,y0,x1-x0);}
    for(int k=0;k<n;k++){int i=nodes[k],x=step_x(i)+2,y=46-val[i]*17/127;rrect(fb,x-1,y-1,3,3,1);if(i==cur)rframe(fb,x-3,y-3,7,7);}
    char buf[24]="STEP ";char num[4];istr(num,page*16+cur+1);scat(buf,num);
    /* ALL applies to every track, so there is no single lock to name; the lock readout belongs to the TRACK tab. */
    if(!scope)scat(buf,((steps>>cur)&1)?"  SLIDE":"");
    else scat(buf,val[cur]<=127?(((steps>>cur)&1)?"  SLIDE":"  HOLD"):"  NO LOCK");
    textp(fb,10,50,buf,1);
    if(scope&&val[cur]<=127)number(fb,113,50,val[cur],1);
}
#endif
