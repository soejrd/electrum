#pragma once
/* Diagnosis screens, drawn with the emulator's display code (simulator/display).
 * No hardware access, so the same file renders on the Mac for previews. */
#include <stdint.h>
#include "../common/beats.h"
enum { SCREEN_BUTTONS, SCREEN_POWER, SCREEN_LIGHTS, SCREEN_KNOBS, SCREEN_PIXELS, SCREEN_EMULATOR, SCREEN_BEATS, SCREEN_SETTINGS, SCREENS };
enum { SET_SCREEN, SET_INVERT, SET_SLEEP, SET_LIGHT, SET_COLOURS, SET_EFFECT, SET_SPEED, SETTINGS };
#define SCHEMES 8
extern const uint8_t setting_count[SETTINGS],setting_default[SETTINGS];
extern const char* const scheme_name[SCHEMES];
/* Effects 0-4 react to buttons, 5-12 are running light patterns. */
#define EFFECTS 13
#define FIRST_PATTERN 5
extern const char* const effect_name[EFFECTS];
typedef struct{uint8_t sw;int8_t x,y;} Key;           /* designator, mm from board centre */
extern const Key keys[36];
extern const struct LedAt{float x,y;} led_at[26];
struct diag {
    uint8_t screen,view;                              /* view: emulator page 0..15 */
    uint64_t held,seen;                               /* bit = switch designator */
    uint8_t held_count,most_held,seen_count,last_sw,last_row,last_column;
    uint16_t vbus,vdda,seed; int8_t temperature; uint8_t fault,power_ok,asleep; int8_t usb_current; /* 0..3, -1 unknown */
    uint8_t level,dark; uint8_t led[26];
    uint8_t beat,step,volume,bpm,kit_bank;                     /* beat 0 = off, 1..19; playing step 0..15 */
    uint8_t beat_lights,sound;                        /* lights follow the beat; the Seed is answering */
    uint8_t set[SETTINGS],row;                        /* chosen values, all from 0 */
    int16_t knob[9]; uint16_t knob_push,pot;
    uint32_t time,frames;
};
void diag_render(const struct diag* d,uint8_t fb[1024]);
