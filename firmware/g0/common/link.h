#pragma once
/* Panel link, shared by the instrument programs on both chips. 115200 8N1.
 *
 * Seed to panel: LINK_START, type, payload, check. The panel shows the newest good
 * packet of each type; the Seed repeats both, so a lost one heals by itself.
 *   LINK_LIGHTS   one enum light per LED of the chain
 *   LINK_SCREEN   display state of simulator/display/source.h (the panel adds the time)
 * Panel to Seed, as a text line so that logging can share the wire:
 *   !hXXXXXXXXXXXXCC   held switches, bit = SW number, 12 hex digits, then the check.
 *   Sent twice on every change and every quarter second.
 *   !kXXXXXXXXXXXXXXXXXXPPPCC   the nine knobs: a count of quarter steps for each, two hex digits that go round,
 *   then the pushes (bit 0 = A, 8 = LEVEL / DATA) and the check. While they turn and four times a second.
 *   !cPPPPPPPPRRRRRRRR   once after a start: where the panel had stopped (0: nowhere) and its RCC_CSR, why it started.
 *   !vUUUUSSSSCC   the lowest USB voltage and 3.3 V supply of the last second in mV. Once a second.
 *   !pTTTTCC   the volume pot in thousandths, four hex digits, then the check. When it turns and four times a second.
 *   !sDDSSLLCCNNKK   the panel's look (display, screen saver, lights, colours) and the knob speed, two hex digits
 *   each, then the check over those ten digits. Once a second. */
#include <stdint.h>
enum { LINK_START=0xA5, LINK_LIGHTS='L', LINK_SCREEN='D', LINK_LIGHT_BYTES=26, LINK_SCREEN_BYTES=133 };
enum light { LIGHT_OFF, LIGHT_TRIG, LIGHT_PLAYHEAD, LIGHT_HIT, LIGHT_RECORD, LIGHT_PAGE, LIGHT_DIM, LIGHT_LEVEL, LIGHTS };
static inline uint8_t link_check(uint8_t sum,uint8_t byte){ sum=(uint8_t)(sum<<1|sum>>7); return (uint8_t)(sum+byte+0x3D); }
