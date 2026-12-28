/* SPDX-License-Identifier: MIT */
#ifndef MD_SOURCE_DISPLAY_H
#define MD_SOURCE_DISPLAY_H
#include <stdint.h>
#define MD_DISPLAY_WIDTH 128
#define MD_DISPLAY_HEIGHT 64
#define MD_DISPLAY_BYTES 1024
#define MD_DISPLAY_STATE_BYTES 133
enum md_display_view { MD_VIEW_SOURCE=0, MD_VIEW_TRIGGER=1, MD_VIEW_PICKER=2, MD_VIEW_FILTER=3, MD_VIEW_RESONATOR=4, MD_VIEW_AMP=5, MD_VIEW_FX=6, MD_VIEW_LFO1=7, MD_VIEW_LFO2=8, MD_VIEW_MIXER1=9, MD_VIEW_MIXER2=10, MD_VIEW_MASTER=11, MD_VIEW_COMPRESSOR=12, MD_VIEW_DELAY=13, MD_VIEW_REVERB=14, MD_VIEW_SEQ=15, MD_VIEW_BOOT=16, MD_VIEW_SETTINGS=17, MD_VIEW_PRESETS=18 };
/* Byte ABI, deliberately independent of struct padding/endian on each target.
 0 version=6 (legacy 2/3/4/5 accepted); 1 connected; 2 track(1..99); 3 machine ID; 4 playing;
 5 transient edited value(0..127); 6 selected parameter(0..7,255 none);
 7 edit step(0..63,255 none); 8 locks enabled; 9 stored lock bitmask;
 10..11 tempo in tenths, little endian; 12..19 base; 20..27 stored lock;
 28..35 application-resolved effective values; 36 volume,37 delay,38 reverb
 (0..127,255 unavailable); 39 displayed bar(1..8,255 unavailable), or from 0x11 on: pages of the track (high four bits, 1..4) and the page the step keys show (low, from 1); 40 explicit view ID in v4;
 PICKER (view 2, ui.h): 41 bit0 style (0 TABS, 1 CAROUSEL) / bit1 sort (0 SOUND, 1 ENGINE); 42 machine ID under the cursor; 43 machine ID under
 the cursor before the last move; 44 time since that move in 10 ms (255 settled); 91 time since YES in 10 ms (255 none). The track header shows byte 3.
 45 overlay window ID (0 none, 1 mute, 4 accent, 5 slide, 6 pattern, 7 page setup, 8 tempo, 9 punch in; 2 and 3, the old storage and notice boxes, are retired and return -4);
 46..47 muted track mask; 48..49 pending toggle mask (little endian).
 50..51 nominal lower filter cutoff Hz; 52..53 nominal upper cutoff Hz,
 little-endian uint16, 0 unavailable, 65535 bypass/OPEN (v5 only). Supplied by
 the application: absolute 20..14700 Hz before envelope/resonance compensation.
 AMP reuses 50..51 for AMF Hz, 52..53 for division denominator (0 = Hz),
 byte 41 for the hundredths of a Hz below 10 Hz; AMF dial is frequency-projected.
 Pages with dials and the mixer (v6): 91 hundredths of the edited value, from 1; 0 or 255 = a whole one.
 54..86 ASCII pattern name (NUL terminated, v6 only).
 v6 extension, all zero when absent (older senders stay valid):
 87..89 frame time in ms, 24 bit little endian (animated dials; wraps every 4.6 hours);
 90 flags: bit0 LFO destination list open, bit1 LFO phase value shown; 91 picker YES flash (above);
 SEQ page (view 15, drawn over the TRIGGER frame): 92 mode (0 EUCL,1 GRID,2 XFRM,3 PRST), 93 selected slot (0..7, 255 none),
 94 live, 95 bit0 pick (encoder pushed) / bit1 preset list open, 96 pick folder, 97 pick item, 98 pick column (0 folders, 1 items),
 102..105 the four values of the current mode (0..127);
 MUTE window (window ID 1, v6): 46..49 are the shown mode, 107 mode (0 GLOBAL, 1 PATTERN), 108..109 tracks muted by the other mode;
 ACCENT / SLIDE windows (window ID 4 / 5, v6): 107 tab (0 ALL, 1 TRACK), 108 track 0..15, 109 cursor step, 110 accent level 0..15 (all of the page in 39),
 111..112 steps shown (bit per step), 113..114 tracks with their own pattern, 115..116 level chip age in ms (shown below 1000), 117..132 slide values (255 none);
 BOOT (view 16, v6): 92..93 ms since power-on (BURST, done after 1730). SETTINGS (view 17, v6): 92 screen (0 SETTINGS, 1 PATTERN, 2 SYSTEM,
 3 RENAME), 93 cursor (list row, PATTERN cell row*2+column, RENAME character), 94 first row, 95 confirm open, 96 confirm on OK, 97 picker style,
 98 boot animation, 107..118 RENAME characters, 119 wheel direction (1 up, 2 down), 120 wheel and 121 SHIFT+YES ages (10 ms, 255 none),
122 display level (0..9), 123 screen saver (0 OFF, 1 1 MIN, 2 5 MIN, 3 15 MIN), 124 LED level (0..9), 125 LED colours (0..7), 91 knob speed from 1 (OFF) to 10,
126 slide direction (0 none, 1 deeper, 2 back), 127 slide age (10 ms, done at 14), 128..130 screen, cursor and first row it left.
 SETTINGS also has screens 4 PROJECT and 5 the project slots: five visible rows of twelve characters in 12..35 and 50..85, their flags in
 102..106 (bit 0 used, 1 protected, 2 loaded), 131 slots mode (0 SAVE AS, 1 LOAD, 2 NEW, 3 DELETE), 132 bit 0 projects exist, 1 unsaved changes,
 2 protected. For screen 3, byte 94 is the title (0 RENAME, 1 SAVE AS, 2 NEW PROJECT, 3 RENAME PROJECT, 4 SAVE PRESET, 5 SAVE KIT).
 A confirmation on screen 5 names the project in 107..118.
 PRESETS (view 18, v6): 92..93 cursor, 94 and 97 first row (low, high), 108..109 count, 95 delete confirmation (name in 107..118), 96 confirm on OK, 98 list (0 presets, 1 kits); 7 step a preset is locked to; rows as above.
 PATTERN window (window ID 6, v6): 107 waiting for a bank, 108 queued pattern (255 none), 109 playing pattern, 110 bank, 111..112 patterns with steps.
 PAGE SETUP window (window ID 7, v6): 107 PER TRACK, 108 track 0..15, 109 field (0 LENGTH, 1 SPEED, 2 CHANGE, 3 RESET), 110 length 1..64,
 111 speed (0..6: 1/8X 1/4X 1/2X 3/4X 1X 3/2X 2X), 112..113 CHANGE (0 OFF), 114..115 RESET (0 INF).
 TEMPO window (window ID 8, v6): 109 field (0 BPM, 1 SWING), 110 swing 50..80; the tempo is in 10..11.
 PUNCH IN window (window ID 9, v6): 111..112 the step keys that are held.
 toast on any view: 99 id (0 none, 1 SEQ WRITTEN, 2 LIVE ON, 3 LIVE OFF, 4 UNDONE, 5 CLEARED, 6 SAVED, 7 RELOADED, 8 NO SAVED PATTERN, 9 STORAGE ERROR,
 10 ASSIGNED = "TRACK nn  FAM ROLE" from bytes 2/3, 11 SORT BY SOUND, 12 SORT BY ENGINE, 13 RENAMED, 14 NAME IS EMPTY, 15 SETTING SAVED, 16 COPIED, 17 PASTED, 18 NOTHING COPIED,
 19 LOADED, 20 WRITE PROTECTED, 21 EMPTY SLOT, 22 SLOT IN USE, 23 DELETED, 24 PROTECTED, 25 UNPROTECTED, 26 PROJECT IN USE,
 27 PRESET LOCKED, 28 LOCK REMOVED, 29 NO ROOM, 30 CPU FULL, 31 LIVE REC, 32 QUANTIZE ON, 33 QUANTIZE OFF, 34 RESTARTED), 100..101 age in ms (shown below 1500).
 Pages with page dials (TRIGGER, FILTER, RESONATOR, AMP, FX, DELAY, REVERB, MASTER, LFO 1/2) draw them over the base frame; locks are
 inverted on the finished tile. Enum values are indices (LFO MULT 0..23, DEST 0..38, WAVE 0..6, MODE 0..4).
 */
int md_source_render(const uint8_t state[MD_DISPLAY_STATE_BYTES], uint8_t out[MD_DISPLAY_BYTES]);
/* Wrappers allow a browser adapter to copy state into WASM without libc. */
uint8_t *md_state_ptr(void);
uint8_t *md_framebuffer_ptr(void);
int md_render(void);
#endif
