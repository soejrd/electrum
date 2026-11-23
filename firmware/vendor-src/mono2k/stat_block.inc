// SPDX-License-Identifier: GPL-3.0-only
// MONO2K 95d5763 m2k_dsp.c M_FMS body; unchanged arithmetic.
        /* after the Monomachine's FM+STAT, measured on its OS (tools/ref/chain_fm25.spec): a sine carrier on the note,
         * half GND-SIN's level, phase-modulated by two sine operators side by side. Each operator's ratio on one 24-step
         * table (1/64 .. 4); the first's fine-tuned by 0.75 .. 1.25 and fed back on itself; 1ENV its depth up to 64
         * (index 0 .. 1.56), above 64 that depth decaying from the trig (10 s .. 5 ms); 2VOL the second's depth, the same
         * law to 64 and on to index 14 at 127; both through a lowpass, TONE its cutoff (30 Hz at 0, 1.37 kHz at 64, open at
         * 127), so a high modulator goes in shallower; TUNE +-2 semitones */
        uint32_t inc = inc_of(pitch + (PB8(t, P_SYN + 7) >> 7));
        uint32_t r1 = mulu_hi(T_FMR24[fr24(P7(t, P_SYN + 0))], 192 * 256 + (uint32_t)P8(t, P_SYN + 1), 16);
        uint32_t r2 = T_FMR24[fr24(P7(t, P_SYN + 4))];
        uint32_t i1 = mulu_hi(inc, r1, 16), i2 = mulu_hi(inc, r2, 16);
        int32_t env = P8(t, P_SYN + 2);
        uint32_t k1 = tq_u32(T_FMB, env < 64 * 256 ? env : 64 * 256);
        if (env >= 65 * 256) {         /* the depth from the trig, decaying (T_FMB[64] 32837: a word) */
            k1 = (T_FMB[64] * (t->menv[0] >> 15)) >> 15;
            t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_FMEC, env - 64 * 256), 31);
        }
        uint32_t k2 = tq_u32(T_FMB, P8(t, P_SYN + 5));
        int32_t lp = tq_u16(T_FMLP, P8(t, P_SYN + 6));
        uint32_t kf = tq_u32(T_FMFB, P8(t, P_SYN + 3));
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t m1 = sinp(t->ph[1] + (uint32_t)((t->ms[0] + t->ms[1]) >> 1) * kf);   /* the low word alone */
            t->ms[1] = t->ms[0];
            t->ms[0] = m1;
            /* each modulator through two one-poles at TONE's cutoff on its way to the carrier (at 64, 1.37 kHz: its
             * depth measured 0.88 at 523 Hz, 0.30 at 2 kHz, 0.10 at 4 kHz; the feedback taken before), states Q23 */
            uint64_t d = mul2_q15(lp, m1 * 256 - t->ms[2], sinp(t->ph[2]) * 256 - t->ms[4]);   /* the two firsts */
            t->ms[2] += (int32_t)d;
            t->ms[4] += (int32_t)(d >> 32);
            d = mul2_q15(lp, t->ms[2] - t->ms[3], t->ms[4] - t->ms[5]);                       /* and seconds */
            t->ms[3] += (int32_t)d;
            t->ms[5] += (int32_t)(d >> 32);
            uint32_t pm = (uint32_t)mul_sh(t->ms[3], (int32_t)k1, 8) + (uint32_t)mul_sh(t->ms[5], (int32_t)k2, 8);
            o[i] = (int16_t)(sinp(t->ph[0] + pm) >> 1);
            t->ph[0] += inc;
            t->ph[1] += i1;
            t->ph[2] += i2;
        }
