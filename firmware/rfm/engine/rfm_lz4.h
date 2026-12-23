/* SPDX-License-Identifier: GPL-3.0-only */
/* A plain LZ4 block decoder (https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md), for blocks as
 * tools/lz4blk.py writes them. The n bytes at s into d, cap bytes at most: the bytes written, or -1 when the block is
 * damaged (it ends early, a match reaches before d, or more than cap would come out). Whatever the bytes, nothing is
 * read past s + n and nothing is written past d + cap. (cap: up to INT_MAX) */
#ifndef RFM_LZ4_H
#define RFM_LZ4_H
#include <stdint.h>

static int rfm_lz4(const uint8_t *s, unsigned n, uint8_t *d, unsigned cap)
{
    unsigned i = 0, o = 0;                               /* read so far, written so far: i <= n, o <= cap */
    for (;;) {
        unsigned tok, len, off, b;
        if (i >= n)
            return -1;
        tok = s[i++];
        len = tok >> 4;                                  /* the literals */
        if (len == 15u)
            do {
                if (i >= n)
                    return -1;
                b = s[i++];
                len += b;
                if (len > cap)                           /* (here: a long row of 255 cannot wrap it round) */
                    return -1;
            } while (b == 255u);
        if (len > n - i || len > cap - o)
            return -1;
        while (len--)
            d[o++] = s[i++];
        if (i == n)                                      /* (the last sequence: literals only) */
            return (int)o;
        if (n - i < 2u)
            return -1;
        off = s[i] | (unsigned)s[i + 1u] << 8;
        i += 2u;
        if (!off || off > o)
            return -1;
        len = tok & 15u;                                 /* the match */
        if (len == 15u)
            do {
                if (i >= n)
                    return -1;
                b = s[i++];
                len += b;
                if (len > cap)
                    return -1;
            } while (b == 255u);
        len += 4u;
        if (len > cap - o)
            return -1;
        while (len--) {                                  /* (byte by byte: it may overlap what it writes) */
            d[o] = d[o - off];
            o++;
        }
    }
}
#endif
