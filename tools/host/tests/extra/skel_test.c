/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME's packed skeletons on the PC (tools/host/tests/extra/skel.py, with the sanitizers):
 *   skel_test same    all 32 frames unpacked, dancer 0 then 1: prints their bytes' count and FNV-1a 32
 *   skel_test bound   damaged blocks: each return is -1 or at most cap (every block and buffer malloc'd at its exact
 *                     size, so that a read or a write past it is the sanitizer's to report) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rfm_lz4.h"
#include "rfm_skel.h"

#define CASES 20000

static uint32_t rnd_s = 0x2545F491u;                     /* (a fixed seed: the same cases every run) */
static uint32_t rnd(uint32_t n)                          /* 0 .. n - 1 */
{
    rnd_s ^= rnd_s << 13, rnd_s ^= rnd_s >> 17, rnd_s ^= rnd_s << 5;
    return rnd_s % n;
}

static int same(void)
{
    static uint8_t px[RFM_SKEL_MAX];
    uint32_t h = 0x811c9dc5u, total = 0;
    int d, f, i, r;
    for (d = 0; d < 2; d++)
        for (f = 0; f < RFM_SKEL_NFR; f++) {
            unsigned at = RFM_SKEL_OFF[d][f];
            r = rfm_lz4(RFM_SKEL_LZ[d] + at, RFM_SKEL_OFF[d][f + 1] - at, px, sizeof px);
            if (r < 0) {
                printf("dancer %d, frame %d: -1\n", d, f);
                return 1;
            }
            for (i = 0; i < r; i++)
                h = (h ^ px[i]) * 16777619u;
            total += (uint32_t)r;
        }
    printf("%u bytes, FNV-1a 0x%08x\n", (unsigned)total, (unsigned)h);
    return 0;
}

static int bound(void)
{
    int k, refused = 0;
    for (k = 0; k < CASES; k++) {
        unsigned d = rnd(2), f = rnd(RFM_SKEL_NFR), at = RFM_SKEL_OFF[d][f], n = RFM_SKEL_OFF[d][f + 1] - at;
        unsigned how = rnd(3), i, changes;               /* 0: bytes changed, 1: cut short, 2: both */
        uint8_t *in, *out;
        int r;
        if (how)
            n = rnd(n);
        in = malloc(n ? n : 1u);
        out = malloc(RFM_SKEL_MAX);
        if (!in || !out)
            return 1;
        memcpy(in, RFM_SKEL_LZ[d] + at, n);
        if (how != 1u && n)
            for (i = 0, changes = 1u + rnd(8); i < changes; i++) {
                unsigned where = rnd(n);
                in[where] ^= (uint8_t)(1u + rnd(255));   /* (never the byte it was) */
            }
        /* (n 0: the pointer is put at the end of the 1-byte block, so that any read is past it) */
        r = rfm_lz4(n ? in : in + 1, n, out, RFM_SKEL_MAX);
        free(in);
        free(out);
        if (r < -1 || r > RFM_SKEL_MAX) {
            printf("case %d: returned %d\n", k, r);
            return 1;
        }
        refused += r < 0;
    }
    printf("%d damaged inputs, %d refused, %d within %d bytes\n", CASES, refused, CASES - refused, RFM_SKEL_MAX);
    return 0;
}

int main(int argc, char **argv)
{
    return argc > 1 && !strcmp(argv[1], "bound") ? bound() : same();
}
