#pragma once
/* Diagnosis screens, drawn with the emulator's display code (simulator/display).
 * No hardware access, so the same file renders on the Mac for previews. */
#include <stdint.h>
enum { SCREEN_BUTTONS, SCREEN_POWER, SCREEN_LIGHTS, SCREEN_KNOBS, SCREEN_PIXELS, SCREEN_EMULATOR, SCREENS };
typedef struct{uint8_t sw;int8_t x,y;} Key;           /* designator, mm from board centre */
extern const Key keys[36];
extern const struct LedAt{float x,y;} led_at[26];
struct diag {
    uint8_t screen,view;                              /* view: emulator page 0..15 */
    uint64_t held,seen;                               /* bit = switch designator */
    uint8_t held_count,most_held,seen_count,last_sw,last_row,last_column;
    uint16_t vbus,vdda,seed; int8_t temperature; uint8_t fault,power_ok; int8_t usb_current; /* 0..3, -1 unknown */
    uint8_t level,dark; const char* effect; uint8_t led[26];
    int16_t knob[9]; uint16_t knob_push,pot;
    uint32_t time,frames;
};
void diag_render(const struct diag* d,uint8_t fb[1024]);
