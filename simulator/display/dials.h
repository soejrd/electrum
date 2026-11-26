/* SPDX-License-Identifier: MIT
 * Reusable pixel templates, authored in a 24x19 tile. Integer value-driven
 * animation: 0..127, bipolar neutral=64. No mutable state or platform clock.
 * Included after the renderer's pixel(), rect() and legacy knob() helpers.
 */
#ifndef MD_DISPLAY_DIALS_H
#define MD_DISPLAY_DIALS_H
#define MD_DIAL_WIDTH 24
#define MD_DIAL_HEIGHT 19
#define MD_DIAL_PAIR_WIDTH (MD_DIAL_WIDTH*2+2)
enum md_dial_kind { MD_DIAL_REGULAR, MD_DIAL_BIPOLAR, MD_DIAL_ATTACK,
    MD_DIAL_DECAY, MD_DIAL_HIGHPASS, MD_DIAL_LOWPASS, MD_DIAL_MODEL,
    MD_DIAL_TONE, MD_DIAL_STRUCTURE, MD_DIAL_POSITION, MD_DIAL_EXCITE,
    MD_DIAL_RESONANCE, MD_DIAL_DRIVE, MD_DIAL_CURVE, MD_DIAL_SWITCH3, MD_DIAL_SWITCH2,
    MD_DIAL_DELAY, MD_DIAL_REVERB, MD_DIAL_PAN };
static void dial_line(uint8_t *fb,int x,int y,int tx,int ty) {
    int dx=tx>x?tx-x:x-tx, sx=x<tx?1:-1;
    int dy=ty>y?y-ty:ty-y, sy=y<ty?1:-1, error=dx+dy;
    for(;;) {
        pixel(fb,x,y,1);
        if(x==tx && y==ty)break;
        int twice=2*error;
        if(twice>=dy){error+=dy;x+=sx;}
        if(twice<=dx){error+=dx;y+=sy;}
    }
}
static void dial_ring(uint8_t *fb,int cx,int cy,int radius){
    int dx=radius,dy=0,error=1-radius;
    while(dx>=dy){
        pixel(fb,cx+dx,cy+dy,1);pixel(fb,cx+dy,cy+dx,1);
        pixel(fb,cx-dy,cy+dx,1);pixel(fb,cx-dx,cy+dy,1);
        pixel(fb,cx-dx,cy-dy,1);pixel(fb,cx-dy,cy-dx,1);
        pixel(fb,cx+dy,cy-dx,1);pixel(fb,cx+dx,cy-dy,1);
        ++dy;if(error<0)error+=2*dy+1;else {--dx;error+=2*(dy-dx)+1;}
    }
}
/* Two adjacent parameter slots with one graph. BASE moves the low edge;
 * WIDTH moves the high edge relative to it, clipping at the guide limit.
 * Dotted guides identify the two independently editable cutoff positions.
 */
static void draw_base_width(uint8_t *fb,int x,int y,int base,int width) {
    if(base<0)base=0;
    if(base>127)base=127;
    if(width<0)width=0;
    if(width>127)width=127;
    /* Reserve both shoulders inside the frame at every value. At 0/127,
     * guides are x=12/38, matching the supplied default artwork. Map the
     * sum before rounding so the high edge follows BASE+WIDTH consistently.
     */
    int low=12+(base*26+63)/127;
    int high=12+((base+width)*26+63)/127;
    if(high>38)high=38;
    rect(fb,x+1,y+1,48,1,1);rect(fb,x+1,y+17,48,1,1);
    rect(fb,x+1,y+2,1,15,1);rect(fb,x+48,y+2,1,15,1);
    for(int j=3;j<17;j+=2){pixel(fb,x+low,y+j,1);pixel(fb,x+high,y+j,1);}
    int left=low-10,right=high+9;
    dial_line(fb,x+left,y+16,x+low,y+7);
    dial_line(fb,x+low,y+7,x+high,y+7);
    dial_line(fb,x+high,y+7,x+right,y+16);
}
/* Paired absolute HP/LP cutoffs; retain independent edges even when crossed. */
static void draw_frequency_pair(uint8_t *fb,int x,int y,int highpass,int lowpass){
    int low=12+(highpass*26+63)/127,high=12+(lowpass*26+63)/127;
    rect(fb,x+1,y+1,48,1,1);rect(fb,x+1,y+17,48,1,1);
    rect(fb,x+1,y+2,1,15,1);rect(fb,x+48,y+2,1,15,1);
    for(int j=3;j<17;j+=2){pixel(fb,x+low,y+j,1);pixel(fb,x+high,y+j,1);}
    dial_line(fb,x+low-10,y+16,x+low,y+7);
    if(low<=high)dial_line(fb,x+low,y+7,x+high,y+7);
    dial_line(fb,x+high,y+7,x+high+9,y+16);
}
/* Feedback shelf from the supplied FREQ/GAIN reference, in a 50x19 tile. */
static void draw_shelf(uint8_t *fb,int x,int y,int frequency,int gain){
    int knee=5+(frequency*35+63)/127,right=3+((127-gain)*12+63)/127;
    rect(fb,x+1,y+1,48,1,1);rect(fb,x+1,y+17,48,1,1);
    rect(fb,x+1,y+2,1,15,1);rect(fb,x+48,y+2,1,15,1);
    for(int j=3;j<17;j+=2)pixel(fb,x+knee+2,y+j,1);
    dial_line(fb,x+2,y+3,x+knee,y+3);
    dial_line(fb,x+knee,y+3,x+knee+4,y+right);
    dial_line(fb,x+knee+4,y+right,x+47,y+right);
}
static void draw_dial(uint8_t *fb,int x,int y,enum md_dial_kind kind,int value) {
    if(value<0)value=0;
    if(value>127)value=127;
    if(kind==MD_DIAL_DELAY){
        /* Digitone-style concentric echoes, increasing from the centre out. */
        dial_ring(fb,x+12,y+9,8);
        if(value>=32)dial_ring(fb,x+12,y+9,6);
        if(value>=64)dial_ring(fb,x+12,y+9,4);
        if(value>=96)dial_ring(fb,x+12,y+9,2);
    }else if(kind==MD_DIAL_REVERB){
        /* Transparent room/cube, filling from its floor with the parameter. */
        int height=value*11/127,top=17-height;
        rect(fb,x+4,y+top,11,height,1);
        for(int column=16;column<20;++column){
            int bottom=17-(column-15)*4/5,ceiling=5-(column-15)*4/5;
            int first=bottom-height;if(first<ceiling+1)first=ceiling+1;
            rect(fb,x+column,y+first,1,bottom-first,1);
        }
        dial_line(fb,x+3,y+5,x+8,y+1);dial_line(fb,x+8,y+1,x+20,y+1);
        dial_line(fb,x+20,y+1,x+15,y+5);dial_line(fb,x+15,y+5,x+3,y+5);
        dial_line(fb,x+3,y+5,x+3,y+17);dial_line(fb,x+3,y+17,x+15,y+17);
        dial_line(fb,x+15,y+5,x+15,y+17);dial_line(fb,x+20,y+1,x+20,y+13);
        dial_line(fb,x+15,y+17,x+20,y+13);
        if(height){for(int dot=5;dot<15;dot+=3)pixel(fb,x+dot,y+16,0);}
        else {dial_line(fb,x+8,y+1,x+8,y+13);dial_line(fb,x+8,y+13,x+20,y+13);}
    }else if(kind==MD_DIAL_PAN){
        /* Simple balance line and one moving vertical indicator. */
        int indicator=value<=64?3+value*9/64:12+(value-64)*9/63;
        rect(fb,x+3,y+9,19,1,1);rect(fb,x+indicator,y+4,1,11,1);
    }else if(kind==MD_DIAL_SWITCH3||kind==MD_DIAL_SWITCH2) {
        /* Exact supplied 24x19 SVG outline; three translated thumb positions. */
        rect(fb,x+4,y+4,16,1,1);rect(fb,x+4,y+12,16,1,1);
        rect(fb,x+2,y+6,1,5,1);rect(fb,x+21,y+6,1,5,1);
        pixel(fb,x+3,y+5,1);pixel(fb,x+20,y+5,1);
        pixel(fb,x+3,y+11,1);pixel(fb,x+20,y+11,1);
        int offset=(kind==MD_DIAL_SWITCH2?(value?2:0):(value<3?value:2))*6;
        rect(fb,x+4+offset,y+6,4,5,1);
        rect(fb,x+3+offset,y+7,1,3,1);rect(fb,x+8+offset,y+7,1,3,1);
    } else if(kind==MD_DIAL_CURVE) {
        /* Dotted guide without a handle. Blend linear with cubic ease-in/out
         * for pronounced curvature while retaining fixed endpoints. */
        for(int j=1;j<18;j+=2)pixel(fb,x+5,y+j,1);
        int previous=4;
        int weight=value<64?64-value:value-64;
        for(int i=0;i<=14;i++){
            int linear=i*14*14;
            int curved=value<64?i*i*i:14*14*14-(14-i)*(14-i)*(14-i);
            int next=4+13*(linear*(64-weight)+curved*weight)/(14*14*14*64);
            if(i)dial_line(fb,x+5+i,y+previous,x+6+i,y+next);
            previous=next;
        }
    } else if(kind==MD_DIAL_EXCITE) {
        /* Packets enter a resonant body; its charged core grows with EXCITE. */
        static const int8_t body[][2]={{14,3},{19,3},{22,6},{22,12},{19,15},{14,15},{11,12},{11,6},{14,3}};
        for(int i=0;i<8;i++)dial_line(fb,x+body[i][0],y+body[i][1],x+body[i+1][0],y+body[i+1][1]);
        if(value){
            for(int i=0;i<3;i++){int p=1+((value/4+i*3)%8);rect(fb,x+p,y+7+i*2,value>64?2:1,1,1);}
            int radius=1+value*3/127;
            dial_line(fb,x+16,y+9-radius,x+16+radius,y+9);
            dial_line(fb,x+16+radius,y+9,x+16,y+9+radius);
            dial_line(fb,x+16,y+9+radius,x+16-radius,y+9);
            dial_line(fb,x+16-radius,y+9,x+16,y+9-radius);
            pixel(fb,x+16,y+9,1);
        }
    } else if(kind==MD_DIAL_RESONANCE) {
        rect(fb,x+1,y+1,21,1,1);rect(fb,x+1,y+17,21,1,1);
        rect(fb,x+1,y+2,1,15,1);rect(fb,x+21,y+2,1,15,1);
        int peak=9-value*7/127;
        dial_line(fb,x+2,y+16,x+5,y+peak);dial_line(fb,x+5,y+peak,x+8,y+9);
        dial_line(fb,x+8,y+9,x+15,y+9);
        dial_line(fb,x+15,y+9,x+18,y+peak);dial_line(fb,x+18,y+peak,x+20,y+16);
    } else if(kind==MD_DIAL_DRIVE) {
        /* A growing wave presses into the clipping rails. */
        for(int i=2;i<23;i+=2){pixel(fb,x+i,y+3,1);pixel(fb,x+i,y+15,1);}
        int previous=9;
        for(int i=0;i<20;i++){
            int phase=i%16,triangle=phase<4?phase:phase<12?8-phase:phase-16;
            int sample=triangle*(3+value*9/127)/4;
            if(sample>6)sample=6;
            if(sample< -6)sample=-6;
            int next=9-sample;
            if(i)dial_line(fb,x+1+i,y+previous,x+2+i,y+next);
            previous=next;
        }
    } else if(kind==MD_DIAL_MODEL) {
        /* Four active resonator modes, plus OFF with no enlarged dot. */
        for(int i=0;i<4;i++) {
            int cx=x+7+(i%2)*10,cy=y+5+(i/2)*9;
            if(value==i+1) {
                rect(fb,cx-1,cy-2,3,5,1);rect(fb,cx-2,cy-1,5,3,1);
            } else pixel(fb,cx,cy,1);
        }
        if(!value)rect(fb,x+10,y+9,5,1,1);
    } else if(kind==MD_DIAL_TONE) {
        /* Glass bulb: a rising filament and emerging rays indicate brightness. */
        static const int8_t glass[][2]={{9,1},{15,1},{18,4},{18,8},{15,12},
            {15,14},{9,14},{9,12},{6,8},{6,4},{9,1}};
        for(int i=0;i<10;i++)dial_line(fb,x+glass[i][0],y+glass[i][1],x+glass[i+1][0],y+glass[i+1][1]);
        rect(fb,x+9,y+16,7,1,1);rect(fb,x+10,y+17,5,1,1);
        rect(fb,x+8,y+4,1,3,1);pixel(fb,x+9,y+3,1);
        int glow=12-(value*7+63)/127;
        dial_line(fb,x+10,y+12,x+11,y+glow);
        dial_line(fb,x+11,y+glow,x+13,y+glow);
        dial_line(fb,x+13,y+glow,x+14,y+12);
        if(value>=32){rect(fb,x+2,y+7,2,1,1);rect(fb,x+21,y+7,2,1,1);}
        if(value>=64){dial_line(fb,x+3,y+2,x+4,y+3);dial_line(fb,x+20,y+3,x+21,y+2);}
        if(value>=96){dial_line(fb,x+3,y+12,x+4,y+11);dial_line(fb,x+20,y+11,x+21,y+12);}
    } else if(kind==MD_DIAL_STRUCTURE) {
        /* Flexible diamond becomes a broad, braced crystal lattice. */
        int rx=3+(value*5+63)/127,ry=7-(value*3+63)/127;
        int cx=x+12,cy=y+9;
        dial_line(fb,cx,cy-ry,cx+rx,cy);dial_line(fb,cx+rx,cy,cx,cy+ry);
        dial_line(fb,cx,cy+ry,cx-rx,cy);dial_line(fb,cx-rx,cy,cx,cy-ry);
        dial_line(fb,cx,cy-ry,cx,cy+ry);dial_line(fb,cx-rx,cy,cx+rx,cy);
        int brace=(value*4+63)/127;
        if(brace) {
            dial_line(fb,cx-rx,cy,cx+brace,cy-ry);
            dial_line(fb,cx+brace,cy-ry,cx+rx,cy);
            dial_line(fb,cx+rx,cy,cx-brace,cy+ry);
            dial_line(fb,cx-brace,cy+ry,cx-rx,cy);
        }
    } else if(kind==MD_DIAL_POSITION) {
        /* A moving pickup samples a standing string wave. */
        static const int8_t wave[]={0,-1,-2,-3,-2,-1,0,1,2,3,2,1,0,-1,-2,-3,-2,-1,0};
        for(int i=0;i<18;i++)dial_line(fb,x+3+i,y+11+wave[i],x+4+i,y+11+wave[i+1]);
        rect(fb,x+2,y+7,1,9,1);rect(fb,x+22,y+7,1,9,1);
        int pickup=4+(value*16+63)/127;
        rect(fb,x+pickup-1,y+1,3,3,1);pixel(fb,x+pickup,y+2,0);
        for(int j=5;j<17;j+=2)pixel(fb,x+pickup,y+j,1);
    } else if(kind==MD_DIAL_REGULAR || kind==MD_DIAL_BIPOLAR) {
        /* Keep the supplied 17px outline and its 1px vertical lock margin. */
        for(int j=0;j<17;j++)for(int i=0;i<17;i++)
            if(circle[j]&(1u<<i))pixel(fb,x+4+i,y+1+j,1);
        int n=kind==MD_DIAL_BIPOLAR
            ?(value<=64?value*8/64:8+(value-64)*8/63):value*16/127;
        dial_line(fb,x+12,y+9,x+12+needle[n][0],y+9+needle[n][1]);
        if(kind==MD_DIAL_BIPOLAR) {
            rect(fb,x+1,y+15,3,1,1);rect(fb,x+21,y+15,3,1,1);
            rect(fb,x+22,y+14,1,3,1);
        }
    } else if(kind==MD_DIAL_ATTACK || kind==MD_DIAL_DECAY) {
        for(int j=1;j<18;j+=2)pixel(fb,x+5,y+j,1);
        int marker=kind==MD_DIAL_ATTACK?15:1;
        rect(fb,x+4,y+marker,3,3,1);pixel(fb,x+5,y+marker+1,0);
        if(kind==MD_DIAL_ATTACK) {
            int end=5+(value*15+63)/127;
            if(value)dial_line(fb,x+5,y+17,x+end,y+1);
            dial_line(fb,x+end,y+1,x+20,y+1);
        } else {
            int end=6+(value*14+63)/127;
            dial_line(fb,x+6,y+4,x+end,y+17);
            dial_line(fb,x+end,y+17,x+20,y+17);
        }
        /* Keep the hollow handle visible where the animated segment meets it. */
        pixel(fb,x+5,y+marker+1,0);
    } else {
        rect(fb,x+1,y+1,21,1,1);rect(fb,x+1,y+17,21,1,1);
        rect(fb,x+1,y+2,1,15,1);rect(fb,x+21,y+2,1,15,1);
        int peak=9-(value*(kind==MD_DIAL_LOWPASS?10:8)+63)/127;
        if(peak<2)peak=2;
        if(kind==MD_DIAL_LOWPASS) {
            dial_line(fb,x+2,y+9,x+6,y+9);
            int shoulder=9-(value*4+63)/127;
            dial_line(fb,x+6,y+9,x+11,y+shoulder);
            dial_line(fb,x+11,y+shoulder,x+14,y+peak);
            dial_line(fb,x+14,y+peak,x+20,y+16);
        } else {
            dial_line(fb,x+2,y+16,x+8,y+peak);
            dial_line(fb,x+8,y+peak,x+13,y+9);
            dial_line(fb,x+13,y+9,x+20,y+9);
        }
    }
}
#endif
