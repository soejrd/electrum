/* SPDX-License-Identifier: MIT */
#ifndef MD_SOURCE_DISPLAY_H
#define MD_SOURCE_DISPLAY_H
#include <stdint.h>
#define MD_DISPLAY_WIDTH 128
#define MD_DISPLAY_HEIGHT 64
#define MD_DISPLAY_BYTES 1024
#define MD_DISPLAY_STATE_BYTES 50
enum md_display_view { MD_VIEW_SOURCE=0, MD_VIEW_TRIGGER=1, MD_VIEW_PICKER=2 };
/* Byte ABI, deliberately independent of struct padding/endian on each target.
 0 version=4 (legacy 2/3 accepted); 1 connected; 2 track(1..99); 3 machine ID; 4 playing;
 5 transient edited value(0..127); 6 selected parameter(0..7,255 none);
 7 edit step(0..15,255 none); 8 locks enabled; 9 stored lock bitmask;
 10..11 tempo in tenths, little endian; 12..19 base; 20..27 stored lock;
 28..35 application-resolved effective values; 36 volume,37 delay,38 reverb
 (0..127,255 unavailable); 39 displayed bar(1..8,255 unavailable); 40 explicit view ID in v4; 41 picker folder (255 root,0 MD,1 M2K);
 42 picker cursor; 43 family (0 TRX,1 EFM,2 PI); 44 focused column (0 family,1 voice); 45 overlay window ID (0 none,1 mute);
 46..47 muted track mask; 48..49 pending toggle mask (little endian).
 */
int md_source_render(const uint8_t state[MD_DISPLAY_STATE_BYTES], uint8_t out[MD_DISPLAY_BYTES]);
/* Wrappers allow a browser adapter to copy state into WASM without libc. */
uint8_t *md_state_ptr(void);
uint8_t *md_framebuffer_ptr(void);
int md_render(void);
#endif
