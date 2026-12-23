/* SPDX-License-Identifier: GPL-3.0-only */
/* THUNDERBOX: the insert OTT (tb_ins.h), a two-band upward and downward compressor: what is quiet comes up, what is
 * loud goes down, in a low and a high band, then both are driven into a soft clip.
 * The law is JIANT FM V10.8.73's ott_block (firmware/src/fx.c, GPL-3.0-only, by Juan Ignacio Antonucci):
 * https://github.com/juanjiant-bit/JIANT
 * Out of the RAM code's room (not in tools/build_ravefm.py's HOT_FNS): called from tb_ins_run, once a block. */
#include "tb_ins.h"
#include "tb_dsp.h"

#define SUB 32u                       /* the gains are worked out once a sub-block of at most this */
/* levels and gains: log2 Q8 (256 = 6 dB); the sound: x4, full scale 2^17 */
#define FULL 4352                     /* full scale */
#define T_UP (FULL - 765)             /* -18 dBFS: under it up */
#define T_DN (FULL - 935)             /* -22 dBFS: over it down */
#define FLOOR (FULL - 2806)           /* -66 dBFS: under it the way up fades out (no hiss brought up) */
#define G_MAX 1531                    /* 36 dB, up or down */
#define DRIVE 383                     /* 9 dB */
#define ATTACK 33816                  /* 1 ms over 32 samples, Q16: 1 - e^(-0.7256) */

static int32_t lg2(uint32_t p)        /* log2 Q8 of p >= 1 (within ~0.1 dB) */
{
    uint32_t e = 31u - (uint32_t)__builtin_clz(p), m = ((p << (31u - e)) >> 23) & 255u;
    return (int32_t)(e * 256u + m + ((m * (256u - m) * 89u) >> 16));
}
static int32_t lin(int32_t g) { return (int32_t)(tb_exp2(g * 256) << 8); }   /* a gain, Q24 (36 dB: 1.06e9 < 2^31) */
static int32_t weight(int32_t d)      /* DEPTH 0 .. 100: 0 .. 10000, squared to 70, 1 - (1 - u)^3 above (80: 8489) */
{
    int32_t v = 100 - d;
    return d <= 70 ? d * d : 10000 - ((v * v * v * 12379) >> 16);
}

/* s->ap[0], [1]: the bands' levels' fractions, 16 bits under ott_lv's (a slow release moves less than one of its units
 * a sub-block) */
__attribute__((noinline)) void tb_ott_run(tb_ins_t *s, unsigned depth, unsigned time, unsigned xover, int32_t *x, unsigned n)
{
    int32_t d, w, ex, a, rel, lp, lo[SUB];
    uint32_t hz;
    unsigned i, k, m;
    depth = depth > 127u ? 127u : depth;
    if (s->rest > 44100u) {                           /* the instrument silent for 1 s: DEPTH down to 0 over 1.5 s more. What
                                                       * the effects before it round for ever (a flanger's feedback, some
                                                       * steps) would be brought up into a hum that never ends */
        uint32_t less = (s->rest - 44100u) >> 9;
        depth = less < depth ? depth - less : 0u;
    }
    if (!depth) {
        s->lp = s->ap[0] = s->ap[1] = 0;
        s->ott_lv[0] = s->ott_lv[1] = 0;
        s->ott_g[0] = s->ott_g[1] = s->ott_g[2] = s->ott_g[3] = 0;
        return;
    }
    time = time > 127u ? 127u : time, xover = xover > 127u ? 127u : xover;
    d = (int32_t)(depth * 100u + 63u) / 127;
    w = weight(d);
    ex = d > 80 ? d - 80 : 0;                         /* the extreme zone: a smoothstep, 1023 at 100 */
    ex = (ex * ex * (60 - 2 * ex) * 131) >> 10;
    /* the split's coefficient, 1 - e^(-2 pi f / fs), Q15: 60 Hz .. 4 kHz (hz: Q8; 3449: 2 pi / fs / ln 2, Q24) */
    hz = (60u * tb_exp2((int32_t)xover * 31266 / 10)) >> 8;
    a = 32768 - (int32_t)(tb_exp2(-(int32_t)((hz * 3449u) >> 16)) >> 1);
    /* the release over 32 samples, Q16: 9 ms .. 1.4 s (7623: 32 samples / 9 ms / ln 2, Q16), a quarter of TIME less at
     * the extreme zone's top */
    k = time * 4096u - time * (unsigned)ex;           /* (TIME, Q12) */
    rel = 65536 - (int32_t)tb_exp2(-(int32_t)((7623u * tb_exp2(-(int32_t)((k >> 4) * 3757u >> 8))) >> 16));
    lp = tb_clamp(s->lp, -(1 << 26), 1 << 26);        /* (Q8 under the x4: |lp| <= 2^26) */
    for (; n; n -= m, x += m) {
        int32_t pk[2] = {1, 1}, g[4], dg[4];
        m = n < SUB ? n : SUB;
        for (i = 0; i < m; i++) {                     /* the split and the two bands' peaks */
            int32_t v = tb_clamp(x[i], -65535, 65535) * 4, e = v * 256 - lp, h;
            lp += e > 0 ? -tb_mul15(-e, a) : tb_mul15(e, a);   /* (rounded away from 0: it reaches v, no DC left) */
            lo[i] = lp >> 8;
            h = v - lo[i];
            v = lo[i] < 0 ? -lo[i] : lo[i];
            h = h < 0 ? -h : h;
            pk[0] = v > pk[0] ? v : pk[0];
            pk[1] = h > pk[1] ? h : pk[1];
        }
        for (k = 0; k < 4u; k++) {                    /* the gains: low, high, the drive over 0, under 0 */
            int32_t to;
            if (k < 2u) {
                int32_t p = lg2((uint32_t)pk[k]), L = s->ott_lv[k], c, l, up, dn, q;
                if (L <= 0)                           /* (not yet heard: from here) */
                    L = p, s->ap[k] = 0;
                l = L > p ? L : p;
                up = ((T_UP + ((ex * 3) >> 3) - l) * 248) >> 8;
                dn = ((l - T_DN - ((ex * 3) >> 3)) * 243) >> 8;
                if (l < FLOOR)
                    up -= (FLOOR - l) * 2;
                to = tb_clamp(up, 0, G_MAX) - tb_clamp(dn, 0, G_MAX);
                to = (to * w * 105) >> 20;            /* (105 / 2^20: 1 / 9986) */
                c = ((p > L ? ATTACK : rel) * (int32_t)m) >> 5;
                q = L * 65536 + (s->ap[k] & 65535) + (p - L) * c;   /* (the level followed, Q24) */
                s->ott_lv[k] = (int16_t)(q < 65536 ? 1 : q >> 16);
                s->ap[k] = q & 65535;
            } else
                to = ((DRIVE * w * 105) >> 20) + ((ex * DRIVE) >> 10) - (k == 3u ? ex >> 3 : 0);
            g[k] = lin(s->ott_g[k]);
            dg[k] = lin(to) - g[k];
            if (dg[k] < 0)                            /* down: at once; up: over the sub-block */
                g[k] += dg[k], dg[k] = 0;
            dg[k] /= (int32_t)m;
            s->ott_g[k] = (int16_t)to;
        }
        for (i = 0; i < m; i++) {
            int32_t l = lo[i], h = tb_clamp(x[i], -65535, 65535) * 4 - l, y;
            g[0] += dg[0], g[1] += dg[1], g[2] += dg[2], g[3] += dg[3];
            y = tb_mulsh(l, g[0] >> 12, 12) + tb_mulsh(h, g[1] >> 12, 12);   /* (|l| <= 2^18, |h| <= 2^19, x 63.2) */
            y = tb_clamp(y, -262144, 262143);
            x[i] = tb_tanh(tb_mulsh(y, g[y < 0 ? 3 : 2] >> 12, 14));         /* (the x4 taken back: Q15) */
        }
    }
    s->lp = lp;
}
