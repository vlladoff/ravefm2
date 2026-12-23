/* SPDX-License-Identifier: GPL-3.0-only */
/* OTT (firmware/rfm/engine/tb_ott.c) on the PC (tools/host/tests/extra/ott.py, with the sanitizers):
 *   ott_test off | up | down | silence | split | max      prints what it measured, returns 0 when it is as it should */
#include "tb_ins.h"
#include "tb_dsp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS TB_FS
#define MAXN (4 * FS)

static tb_ins_t st;
static int32_t in[MAXN], out[MAXN], ref[MAXN];
static uint32_t seed = 0x2545F491u;                      /* (fixed: the same noise every run) */

static int32_t noise(int32_t amp) { return (int32_t)(tb_noise(&seed) % (2u * (uint32_t)amp + 1u)) - amp; }
static double rms(const int32_t *x, int n)               /* dBFS */
{
    double s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += (double)x[i] * x[i];
    return 10 * log10(s / n / (32768.0 * 32768.0) + 1e-20);
}
static void sine(int32_t *x, int n, double hz, double dbfs)
{
    double a = 32767 * pow(10, dbfs / 20);
    int i;
    for (i = 0; i < n; i++)
        x[i] = (int32_t)lrint(a * sin(6.283185307179586 * hz * i / FS));
}
/* in[] through it into o; blk 0: blocks of 1 .. 128 at random. (each block in its own malloc: a write past it is seen) */
static void go(int32_t *o, int n, unsigned depth, unsigned time, unsigned xover, int blk)
{
    int at, m;
    for (at = 0; at < n; at += m) {
        int32_t *b;
        m = blk ? blk : 1 + (int)(tb_noise(&seed) % 128u);
        m = m > n - at ? n - at : m;
        b = malloc((size_t)m * sizeof *b);
        if (!b)
            exit(2);
        memcpy(b, in + at, (size_t)m * sizeof *b);
        tb_ott_run(&st, depth, time, xover, b, (unsigned)m);
        memcpy(o + at, b, (size_t)m * sizeof *b);
        free(b);
    }
}

static int t_off(void)
{
    static const tb_ins_t zero;
    int i, diff = 0, clear;
    for (i = 0; i < FS; i++)
        in[i] = noise(32767);
    go(out, FS / 10, 127, 48, 47, 128);                  /* (its state set first: DEPTH turned down to 0) */
    go(out, FS, 0, 48, 47, 128);
    for (i = 0; i < FS; i++)
        diff += out[i] != in[i];
    clear = !memcmp(&st, &zero, sizeof st);
    printf("%d of %d samples differ, state %s\n", diff, FS, clear ? "cleared" : "NOT cleared");
    return diff || !clear;
}
static int t_up(void)
{
    double a, b;
    sine(in, FS, 1000, -46);
    go(out, FS, 127, 48, 47, 128);
    a = rms(in + FS / 2, FS / 2), b = rms(out + FS / 2, FS / 2);
    printf("in %.1f dB, out %.1f dB: %+.1f dB\n", a, b, b - a);
    return b - a < 20;
}
static int t_down(void)
{
    double a, b;
    sine(in, FS, 100, 0);
    sine(in + FS, 2 * FS, 100, -20);
    go(out, 3 * FS, 100, 48, 47, 128);
    a = rms(out + FS / 2, FS / 2), b = rms(out + 2 * FS, FS);
    printf("0 dBFS out at %.1f dB, -20 dBFS at %.1f dB: %.1f dB apart\n", a, b, fabs(a - b));
    return fabs(a - b) >= 8;
}
static int t_silence(void)
{
    static const uint8_t D[3] = {40, 100, 127};
    int i, k, late = 0, last = 0;
    for (k = 0; k < 9; k++) {
        memset(&st, 0, sizeof st);
        for (i = 0; i < FS; i++)
            in[i] = noise(32767);
        memset(in + FS, 0, 2 * FS * sizeof *in);
        go(out, 3 * FS, D[k / 3], 127, (unsigned)(k % 3) * 127u / 2u, 128);
        for (i = FS; i < 3 * FS; i++)
            if (out[i]) {
                last = i - FS > last ? i - FS : last;
                late += i - FS >= FS / 2;
            }
    }
    printf("the last sound %.1f ms after the noise's end, %d samples not 0 after 500 ms\n", last * 1000.0 / FS, late);
    return late != 0;
}
static int t_split(void)
{
    static const uint8_t T[3] = {0, 48, 127}, D[3] = {60, 100, 127};
    double worst = 0, whole = 0;
    int i, k, w = FS / 10;
    for (i = 0; i < 4 * FS; i++)                         /* loud, quiet, loud, quiet: the gains move */
        in[i] = noise(i / FS & 1 ? 500 : 20000);
    for (k = 0; k < 9; k++) {
        double d;
        memset(&st, 0, sizeof st);
        go(ref, 4 * FS, D[k / 3], T[k % 3], 47, 128);
        memset(&st, 0, sizeof st);
        go(out, 4 * FS, D[k / 3], T[k % 3], 47, 0);
        d = fabs(rms(ref, 4 * FS) - rms(out, 4 * FS));
        whole = d > whole ? d : whole;
        for (i = 0; i + w <= 4 * FS; i += w) {
            d = fabs(rms(ref + i, w) - rms(out + i, w));
            worst = d > worst ? d : worst;
        }
    }
    printf("blocks of 128 and of 1 .. 128: %.2f dB apart, any 100 ms %.2f dB\n", whole, worst);
    return whole >= 1 || worst >= 1;
}
static int t_max(void)
{
    static const int HZ[3] = {40, 400, 4000};
    int32_t top = 0;
    int f, i, runs = 0, n = FS / 4;
    unsigned d, t, xo;
    for (f = 0; f < 3; f++) {
        for (i = 0; i < n; i++)
            in[i] = (int)((int64_t)i * HZ[f] * 2 / FS) & 1 ? -32768 : 32767;
        for (d = 0; d <= 127u; d += 5u)
            for (t = 0; t <= 127u; t += 127u)
                for (xo = 0; xo <= 127u; xo += xo ? 80u : 47u, runs++) {
                    memset(&st, 0, sizeof st);
                    go(out, n, d, t, xo, 128);
                    for (i = 0; d && i < n; i++)         /* (DEPTH 0: the sound itself, -32768 too) */
                        top = abs(out[i]) > top ? abs(out[i]) : top;
                }
    }
    printf("%d runs, the largest output %d\n", runs, (int)top);
    return top > 32767;
}

int main(int argc, char **argv)
{
    static const struct { const char *name; int (*fn)(void); } M[6] = {
        {"off", t_off}, {"up", t_up}, {"down", t_down}, {"silence", t_silence}, {"split", t_split}, {"max", t_max}};
    int i;
    for (i = 0; i < 6; i++)
        if (argc > 1 && !strcmp(argv[1], M[i].name))
            return M[i].fn();
    return 2;
}
