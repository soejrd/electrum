/* SPDX-License-Identifier: MIT
 * MDTrigger.sc - gate helper for the MD voice UGens.
 *
 * A voice UGen starts a hit on a non-positive to positive crossing of its
 * trigger input. Two cases come up constantly:
 *
 *   * a stream of short impulses (a step sequencer or Impulse) that must each
 *     produce a hit, and
 *   * a held gate (a key or pad) where the hit happens once, on press.
 *
 * *gate covers both: each impulse opens a gate for `dur` seconds, and a held
 * input stays open. Because the voice only reacts to the rising edge, holding
 * the gate does not retrigger.
 */
MDTrigger {
    *gate { arg trig = 1, dur = 0.002;
        /* Trig1 is set by each trigger and holds for `dur`; a value already
         * above zero stays above zero. */
        ^Trig1.ar(trig, dur)
    }

    /* Gate opened `offset` seconds after `trig`, for microtiming. The whole
     * sample offset is applied ahead of the voice, so the voice's internal
     * 32-sample control cadence is unchanged. */
    *gateAt { arg trig = 1, dur = 0.002, offset = 0;
        ^TDelay.ar(Trig1.ar(trig, dur), T2A.ar(offset))
    }
}
