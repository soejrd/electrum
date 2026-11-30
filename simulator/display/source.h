/* SPDX-License-Identifier: MIT */
#ifndef MD_SOURCE_DISPLAY_H
#define MD_SOURCE_DISPLAY_H
#include <stdint.h>
#define MD_DISPLAY_WIDTH 128
#define MD_DISPLAY_HEIGHT 64
#define MD_DISPLAY_BYTES 1024
#define MD_DISPLAY_STATE_BYTES 133
enum md_display_view { MD_VIEW_SOURCE=0, MD_VIEW_TRIGGER=1, MD_VIEW_PICKER=2, MD_VIEW_FILTER=3, MD_VIEW_RESONATOR=4, MD_VIEW_AMP=5, MD_VIEW_FX=6, MD_VIEW_LFO1=7, MD_VIEW_LFO2=8, MD_VIEW_MIXER1=9, MD_VIEW_MIXER2=10, MD_VIEW_MASTER=11, MD_VIEW_COMPRESSOR=12, MD_VIEW_DELAY=13, MD_VIEW_REVERB=14, MD_VIEW_SEQ=15 };
/* Byte ABI, deliberately independent of struct padding/endian on each target.
 0 version=6 (legacy 2/3/4/5 accepted); 1 connected; 2 track(1..99); 3 machine ID; 4 playing;
 5 transient edited value(0..127); 6 selected parameter(0..7,255 none);
 7 edit step(0..15,255 none); 8 locks enabled; 9 stored lock bitmask;
 10..11 tempo in tenths, little endian; 12..19 base; 20..27 stored lock;
 28..35 application-resolved effective values; 36 volume,37 delay,38 reverb
 (0..127,255 unavailable); 39 displayed bar(1..8,255 unavailable); 40 explicit view ID in v4; 41 picker folder (255 root,0 MD,1 M2K);
 42 picker cursor; 43 family (0 TRX,1 EFM,2 PI); 44 focused column (0 family,1 voice); 45 overlay window ID (0 none,1 mute,2 storage,3 notice);
 46..47 muted track mask; 48..49 pending toggle mask (little endian); storage uses byte 48 as row 0..5 plus confirmation bit 3; notice uses it as status 1 saved/2 reloaded/3 missing/4 error.
 50..51 nominal lower filter cutoff Hz; 52..53 nominal upper cutoff Hz,
 little-endian uint16, 0 unavailable, 65535 bypass/OPEN (v5 only). Supplied by
 the application: absolute 20..14700 Hz before envelope/resonance compensation.
 AMP reuses 50..51 for AMF Hz, 52..53 for division denominator (0 = Hz),
 byte 41 for fractional Hz tenths below 10 Hz; AMF dial is frequency-projected.
 54..86 ASCII pattern name (NUL terminated, v6 only).
 v6 extension, all zero when absent (older senders stay valid):
 87..89 frame time in ms, 24 bit little endian (animated dials; wraps every 4.6 hours);
 90 flags: bit0 LFO destination list open, bit1 LFO phase value shown; 91 reserved;
 SEQ page (view 15, drawn over the TRIGGER frame): 92 mode (0 EUCL,1 GRID,2 XFRM,3 PRST), 93 selected slot (0..7, 255 none),
 94 live, 95 bit0 pick (encoder pushed) / bit1 preset list open, 96 pick folder, 97 pick item, 98 pick column (0 folders, 1 items),
 102..105 the four values of the current mode (0..127);
 ACCENT / SLIDE windows (window ID 4 / 5, v6): 107 tab (0 ALL, 1 TRACK), 108 track 0..15, 109 cursor step, 110 accent level 0..15,
 111..112 steps shown (bit per step), 113..114 tracks with their own pattern, 115..116 level chip age in ms (shown below 1000), 117..132 slide values (255 none);
 toast on any view: 99 id (0 none, 1 SEQ WRITTEN, 2 LIVE ON, 3 LIVE OFF, 4 UNDONE, 5 CLEARED, 6 SAVED, 7 RELOADED, 8 NO SAVED PATTERN, 9 STORAGE ERROR), 100..101 age in ms (shown below 1500).
 Pages with page dials (TRIGGER, FILTER, RESONATOR, AMP, FX, DELAY, REVERB, MASTER, LFO 1/2) draw them over the base frame; locks are
 inverted on the finished tile. Enum values are indices (LFO MULT 0..23, DEST 0..38, WAVE 0..6, MODE 0..4).
 */
int md_source_render(const uint8_t state[MD_DISPLAY_STATE_BYTES], uint8_t out[MD_DISPLAY_BYTES]);
/* Wrappers allow a browser adapter to copy state into WASM without libc. */
uint8_t *md_state_ptr(void);
uint8_t *md_framebuffer_ptr(void);
int md_render(void);
#endif
