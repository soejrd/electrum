#pragma once
/* The panel beats, shared by the panel (screen and lights) and the Seed (sound).
 * One bar of sixteenths per row: X accent, x normal, o soft, . rest, 0 = row unused.
 * swing: how late every second sixteenth is, in percent of a step. */
enum { BEAT_BD, BEAT_SD, BEAT_CP, BEAT_CH, BEAT_OH, BEAT_CB, BEAT_CL, BEAT_MA, BEAT_RS, BEAT_CY, BEAT_XT, BEAT_EFM_BD, BEAT_EFM_SD, BEAT_EFM_HH, BEAT_EFM_XT, BEAT_PI_BD, BEAT_PI_SD, BEAT_PI_MA, BEAT_PI_MT, BEAT_TRACKS };
enum { TRX_BEATS=16, STRESS_BEAT=19, FIRST_FX=20, BEATS=22, BEAT_BPM_MIN=60, BEAT_BPM_MAX=190 };
typedef struct { const char* name; unsigned char bpm,swing; const char* row[BEAT_TRACKS]; } Beat;
#ifdef __cplusplus
inline constexpr
#else
static const
#endif
Beat beats[BEATS]={
/*                          BD                 SD                 CP                 CH                 OH                 CB                 CL                 MA                 RS                 CY                 XT */
{"FOUR FLOOR", 128, 0,{"X...X...X...X...",0,                "....X.......X...","x.o.x.o.x.o.x.oo","..x...x...x...x.",0,                0,                 0,                0,                "o...............",0}},
{"ELECTRO",    130, 0,{"X..x..x...x.....","....X.......X...","............x...","x.o.x.oox.o.x..o","..............x.","...o..x.....o..x",0,                0,                0,                0,                0}},
{"HOUSE",      124,14,{"X...X...X...X...",0,                "....X.......X...","o.o.o.o.o.o.o.o.","..X...X...X...X.",0,                0,                "oxooxoooxxooxoox",".x.x..x..x.x..x.",0,                0}},
{"TECHNO",     134, 0,{"X...X...X...X...",0,                "............x...","oooooooooooooooo","..X...X...X...X.",0,                0,                0,                "x..x..x..x..x.x.",0,                "..........o..o.."}},
{"BREAKBEAT",  136, 8,{"X.x.......xx....","....X..o.o..X..o",0,                "x.x.x.x.x.x.x...","..............x.",0,                0,                0,                0,                0,                0}},
{"TRAP",       140, 0,{"X......x..x.....",0,                "........X.......","x.x.xoxox.xxx.xo","..............x.",0,                "...o.......o....",0,                0,                0,                0}},
{"DEMBOW",      96, 0,{"X...X...X...X...","...x..x....x..x.",0,                "x.o.x.o.x.o.x.o.",0,                0,                0,                "o.o.o.o.o.o.o.o.",0,                0,                "..............oo"}},
{"BOSSA",      124, 0,{"X..xX..xX..xX..x",0,                0,                "xoxoxoxoxoxoxoxo",0,                0,                0,                "o.oxo.oxo.oxo.ox","x..x..x...x..x..",0,                0}},
{"DISCO",      118, 0,{"X...X...X...X...","....X.......X...",0,                "x.o.x.o.x.o.x.o.","..X...X...X...X.","o..o..o...o..o..",0,                0,                0,                0,                "..............xx"}},
{"BOOM BAP",    90,26,{"X......x.xx.....","....X.......X..o",0,                "x.x.x.x.x.x.x.x.",".......o........",0,                0,                0,                0,                0,                0}},
{"GARAGE",     132,28,{"X.........x.....","....X.......X...","....o.......x...","..x..ox...x..ox.","..............x.",0,                0,                "oooooooooooooooo",".......x.x.....o",0,                0}},
{"MIAMI BASS", 128, 0,{"X..x..X...x.....",0,                "....X.......X...","xoxxxoxxxoxxxoxx",0,                "x.x..x.x..x.....",0,                0,                0,                0,                0}},
{"AFRO",       112,10,{"X.....x...X..x..","....o.......x...",0,                "x.xxx.xxx.xxx.xx",0,                "x...x...x...x...","x..x..x...x.x...","o.x.o.x.o.x.o.x.",0,                0,                "......x.......xx"}},
{"SAMBA",      126, 0,{"x..XX..Xx..XX..X",0,                0,                "xooxxooxxooxxoox",0,                "x.x..x.x.xx..x.x",0,                "xooxxooxxooxxoox","x.xx.x.xx.x.xx.x",0,                "....x.......X..."}},
{"DRUM N BASS",172, 0,{"X.........x.....","....X..o.o..X..o",0,                "x.x.x.x.x.x.x.x.","..............o.",0,                0,                0,                0,                "o...............",0}},
{"MOTORIK",    152, 0,{"X.x.X.x.X.x.X.x.","....X.......X...",0,                "X.x.X.x.X.x.X.x.",0,                0,                0,                0,                0,                "o...............",0}},
{"EFM PULSE",128,4,{0,0,0,0,0,0,0,0,0,0,0,
    "X..x..x.X..x..x.","....X..o....X...","xoxoXoxoXoxoxoxx","..o......x...o.X"}},
{"PI GROOVE",112,12,{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    "X....x..X.x...o.","....X..o....X..o","oxoxooXooxoxooXo","..x....o.x...x.."}},
{"STRESS 16",130,0,{
    "x...x...x...x...","o...X.......X...","o...x.......x...","oooooooooooooooo",
    "o.x...x...x...x.","o....o....o....o","o..x...o...x...o","oxoxoxoxoxoxoxox",0,0,0,
    "o..x..o.o..x..o.","o......o....x...","oxoxoxoxoxoxoxox","o....o....x....x",
    "o....o..o.x...o.","o...x......oX...","oooooooooooooooo","o.x....o.x...x.."}},
{"EFM FX",128,4,{0,0,0,0,0,0,0,0,0,0,0,
    "X..x..x.X..x..x.","....X..o....X...","xoxoXoxoXoxoxoxx","..o......x...o.X"}},
{"PI FX",112,12,{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    "X....x..X.x...o.","....X..o....X..o","oxoxooXooxoxooXo","..x....o.x...x.."}},
{"FX EIGHT",126,6,{0,0,0,0,0,0,"o......o......x.",0,0,0,"o..o..x...x.....",
    "X...x...X...x...","....X.......X...","xoxoXoxoXoxoxoxx","o..x.....o...x..",
    0,0,"oxoxooXooxoxooXo","o.x....o.x...x.."}}
};
static inline unsigned beat_lane(unsigned k){
    if(k>=BEAT_EFM_BD)return (k-BEAT_EFM_BD)%4;
    return k==BEAT_BD?0:k==BEAT_SD||k==BEAT_CP?1:k==BEAT_CH||k==BEAT_OH||k==BEAT_CY?2:3;
}
static inline int beat_hit(unsigned n,unsigned track,unsigned step){ /* 0 rest, else velocity */
    const char* r=beats[n].row[track]; const char c=r?r[step&15]:'.';
    return c=='X'?127:c=='x'?100:c=='o'?55:0;
}
