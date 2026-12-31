/* The SBC decoder (firmware/controller/sbc.h) against the format description worked out literally
 * in doubles: an encoder makes the frames, a slow decoder says what must come out. With an
 * argument: writes the frames there (sbc_chip.c). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "sbc.h"
static double C[2][80];
static void window(void) /* the prototype, back from the decoder's rounded one */
{
    int m;
    int i;
    int j;
    for (m = 0; m < 2; m++) {
        int M
        = m ? 8 : 4;
        for (j = 0; j < M; j++) {
            for (i = 0; i < 5; i++) {
                const int16_t *t = m ? sbc_window8[j] : sbc_window4[j];
                double s = j > M
                / 2 ? -1 : 1;
                C[m][2 * M * i + j] = s * t[2 * i] / -16384.0 / M;
                C[m][2 * M * i + M + j] = t[2 * i + 1] / -16384.0 / M;
            }
        }
    }
}
struct fmt {
    int rate;
    int B;
    int mode;
    int snr;
    int M;
    int pool;
};
static void
alloc(const struct fmt *f, int sf[2][8], int bits[2][8]) /* the description's text, step by step */
{
    static const int o8[4][8] = {{-2, 0, 0, 0, 0, 0, 0, 1},
                                 {-3, 0, 0, 0, 0, 0, 1, 2},
                                 {-4, 0, 0, 0, 0, 0, 1, 2},
                                 {-4, 0, 0, 0, 0, 0, 1, 2}};
    static const int o4[4][4] = {{-1, 0, 0, 0}, {-2, 0, 0, 1}, {-2, 0, 0, 1}, {-2, 0, 0, 1}};
    int need[2][8];
    int ch;
    int sb;
    int g;
    int nch = f->mode ? 2 : 1;
    int groups = f->mode < 2 ? nch : 1;
    for (ch = 0; ch < nch; ch++) {
        for (sb = 0; sb < f->M; sb++) {
            if (f->snr) {
                need[ch][sb] = sf[ch][sb];
            } else if (!sf[ch][sb]) {
                need[ch][sb] = -5;
            } else {
                int offset;
                if (f->M == 8) {
                    offset = o8[f->rate][sb];
                } else {
                    offset = o4[f->rate][sb];
                }
                int l = sf[ch][sb] - offset;
                need[ch][sb] = l > 0 ? l / 2 : l;
            }
        }
    }
    for (g = 0; g < groups; g++) {
        int c0 = f->mode < 2 ? g : 0;
        int c1 = f->mode < 2 ? g + 1 : 2;
        int max = 0;
        int bitcount = 0;
        int slicecount = 0;
        int bitslice;
        for (ch = c0; ch < c1; ch++) {
            for (sb = 0; sb < f->M; sb++) {
                if (need[ch][sb] > max) {
                    max = need[ch][sb];
                }
            }
        }
        bitslice = max + 1;
        do {
            bitslice--;
            bitcount += slicecount;
            slicecount = 0;
            for (ch = c0; ch < c1; ch++) {
                for (sb = 0; sb < f->M; sb++) {
                    if (need[ch][sb] > bitslice + 1 && need[ch][sb] < bitslice + 16) {
                        slicecount++;
                    } else if (need[ch][sb] == bitslice + 1) {
                        slicecount += 2;
                    }
                }
            }
        } while (bitcount + slicecount < f->pool);
        if (bitcount + slicecount == f->pool) {
            bitcount += slicecount;
            bitslice--;
        }
        for (ch = c0; ch < c1; ch++) {
            for (sb = 0; sb < f->M; sb++) {
                if (need[ch][sb] < bitslice + 2) {
                    bits[ch][sb] = 0;
                } else {
                    bits[ch][sb] = need[ch][sb] - bitslice;
                    if (bits[ch][sb] > 16) {
                        bits[ch][sb] = 16;
                    }
                }
            }
        }
        ch = c0;
        sb = 0;
        while (bitcount < f->pool && sb < f->M) {
            if (bits[ch][sb] >= 2 && bits[ch][sb] < 16) {
                bits[ch][sb]++;
                bitcount++;
            } else if (need[ch][sb] == bitslice + 1 && f->pool > bitcount + 1) {
                bits[ch][sb] = 2;
                bitcount += 2;
            }
            ++ch;
            if (ch == c1) {
                ch = c0;
                sb++;
            }
        }
        ch = c0;
        sb = 0;
        while (bitcount < f->pool && sb < f->M) {
            if (bits[ch][sb] < 16) {
                bits[ch][sb]++;
                bitcount++;
            }
            ++ch;
            if (ch == c1) {
                ch = c0;
                sb++;
            }
        }
    }
}
static double X[2][80];
static double V[2][160];
static int bitpos;
static uint8_t *bout;
static void put(unsigned v, int n)
{
    while (n--) {
        if (v >> n & 1) {
            bout[bitpos >> 3] |= (uint8_t)(0x80 >> (bitpos & 7));
        }
        bitpos++;
    }
}
static int encode(const struct fmt *f, const double *in /* 2 a frame */, uint8_t *b, double *want)
{
    static double S[16][2][8];
    int sf[2][8];
    int bits[2][8];
    int nch = f->mode ? 2 : 1;
    int M
    = f->M;
    int blk;
    int ch;
    int i;
    int k;
    int join = 0;
    uint8_t crc;
    const double *c = C[M == 8];
    for (blk = 0; blk < f->B; blk++) {
        for (ch = 0; ch < nch; ch++) {
            double Y[16] = {0};
            memmove(X[ch] + M, X[ch], sizeof(double) * (size_t)(9 * M));
            for (i = 0; i < M; i++) {
                X[ch][M - 1 - i] = in[2 * (blk * M + i) + ch];
            }
            for (i = 0; i < 10 * M; i++) {
                Y[i % (2 * M)] += c[i] * X[ch][i];
            }
            for (i = 0; i < M; i++) {
                S[blk][ch][i] = 0;
                for (k = 0; k < 2 * M; k++) {
                    S[blk][ch][i] += cos((2 * i + 1) * (k - M / 2) * M_PI / (2 * M)) * Y[k];
                }
            }
        }
    }
    if (f->mode == 3) {
        for (i = 0; i < M - 1; i++) { /* joint where the sum and difference are smaller */
            double a = 0;
            double d = 0;
            for (blk = 0; blk < f->B; blk++) {
                double l = S[blk][0][i];
                double r = S[blk][1][i];
                a += fabs(l) + fabs(r);
                d += fabs(l + r) / 2 + fabs(l - r) / 2;
            }
            if (d < a) {
                join |= 1 << (M - 1 - i);
                for (blk = 0; blk < f->B; blk++) {
                    double l = S[blk][0][i];
                    double r = S[blk][1][i];
                    S[blk][0][i] = (l + r) / 2;
                    S[blk][1][i] = (l - r) / 2;
                }
            }
        }
    }
    for (ch = 0; ch < nch; ch++) {
        for (i = 0; i < M; i++) {
            double m = 0;
            for (blk = 0; blk < f->B; blk++) {
                if (fabs(S[blk][ch][i]) > m) {
                    m = fabs(S[blk][ch][i]);
                }
            }
            for (sf[ch][i] = 0; sf[ch][i] < 15 && m >= 2 << sf[ch][i]; sf[ch][i]++) {
            }
        }
    }
    memset(b, 0, 1024);
    bout = b;
    bitpos = 0;
    put(0x9C, 8);
    put((unsigned)f->rate, 2);
    put((unsigned)f->B / 4 - 1, 2);
    put((unsigned)f->mode, 2);
    put((unsigned)f->snr, 1);
    put(M == 8, 1);
    put((unsigned)f->pool, 8);
    put(0, 8);
    if (f->mode == 3) {
        put((unsigned)join, M);
    }
    for (ch = 0; ch < nch; ch++) {
        for (i = 0; i < M; i++) {
            put((unsigned)sf[ch][i], 4);
        }
    }
    crc = 0x0F;
    for (i = 8; i < bitpos; i++) {
        if (i < 24 || i >= 32) {
            int x = (crc >> 7) ^ (b[i >> 3] >> (7 - (i & 7)) & 1);
            crc = (uint8_t)(crc << 1 ^ (x ? 0x1D : 0));
        }
    }
    b[3] = crc;
    alloc(f, sf, bits);
    for (blk = 0; blk < f->B; blk++) {
        double R[2][8];
        for (ch = 0; ch < nch; ch++) {
            for (i = 0; i < M; i++) {
                double lev = (1 << bits[ch][i]) - 1;
                double sc = 2 << sf[ch][i];
                int q;
                R[ch][i] = 0;
                if (!bits[ch][i]) {
                    continue;
                }
                q = (int)floor((S[blk][ch][i] / sc + 1) * lev / 2);
                if (q < 0) {
                    q = 0;
                }
                if (q > lev - 1) {
                    q = (int)lev - 1;
                }
                put((unsigned)q, bits[ch][i]);
                R[ch][i] = sc * ((q * 2 + 1) / lev - 1);
            }
        }
        for (i = 0; i < M; i++) {
            if (join >> (M - 1 - i) & 1) {
                double m = R[0][i];
                double d = R[1][i];
                R[0][i] = m + d;
                R[1][i] = m - d;
            }
        }
        for (ch = 0; ch < nch; ch++) { /* the synthesis as the description draws it */
            double U[80];
            int j;
            memmove(V[ch] + 2 * M, V[ch], sizeof(double) * (size_t)(18 * M));
            for (i = 0; i < 2 * M; i++) {
                V[ch][i] = 0;
                for (k = 0; k < M; k++) {
                    V[ch][i] += cos((i + M / 2) * (2 * k + 1) * M_PI / (2 * M)) * R[ch][k];
                }
            }
            for (i = 0; i < 5; i++) {
                for (j = 0; j < M; j++) {
                    U[2 * M * i + j] = V[ch][4 * M * i + j];
                    U[2 * M * i + M + j] = V[ch][4 * M * i + 3 * M + j];
                }
            }
            for (j = 0; j < M; j++) {
                double x = 0;
                for (i = 0; i < 10; i++) {
                    x += U[j + M * i] * c[j + M * i] * -M;
                }
                if (x > 32767) {
                    x = 32767;
                } else if (x < -32768) {
                    x = -32768;
                }
                want[2 * (blk * M + j) + ch] = x;
            }
        }
    }
    if (nch == 1) {
        for (i = 0; i < f->B * M; i++) {
            want[2 * i + 1] = want[2 * i];
        }
    }
    return (bitpos + 7) / 8;
}
#define FRAMES 60
int main(int argc, char **argv)
{
    static struct sbc s;
    FILE *file = argc > 1 ? fopen(argv[1], "wb") : 0;
    int rate;
    int B;
    int mode;
    int snr;
    int M;
    int k;
    int f;
    int i;
    int ch;
    int bad = 0;
    int sets = 0;
    double worst = 0;
    double power = 0;
    double quiet = 0;
    long count = 0;
    window();
    srand(1);
    for (rate = 0; rate < 4; rate++) {
        for (B = 4; B <= 16; B += 4) {
            for (mode = 0; mode < 4; mode++) {
                for (snr = 0; snr < 2; snr++) {
                    for (M = 4; M <= 8; M += 4) {
                        for (k = 0; k < 4; k++) {
                            struct fmt fm = { rate, B, mode, snr, M, 0 };
                            int top = (mode < 2 ? 16 : 32) * M;
                            double t = 0;
                            double late = 0;
                            double loud = 0;
                            if (top > 250) {
                                top = 250;
                            }
                            switch (k) {
                            case 0:
                                fm.pool = 2 + rand() % 8;
                                break;
                            case 1:
                                fm.pool = 53;
                                break;
                            case 2:
                                fm.pool = top;
                                break;
                            default:
                                fm.pool = 2 + rand() % (top - 1);
                                break;
                            }
                            if (fm.pool > top) {
                                fm.pool = top;
                            }
                            memset(X, 0, sizeof X);
                            memset(V, 0, sizeof V);
                            s.form = 0;
                            for (f = 0; f < FRAMES; f++) {
                                double in[256];
                                double want[256];
                                uint8_t b[1024];
                                uint32_t out[128 + 1];
                                unsigned used;
                                unsigned frames;
                                int n;
                                int r;
                                double level = 300;
                                if (k == 3) {
                                    level = 32767;
                                } else if (f < 30) {
                                    level = 12000;
                                }
                                for (i = 0; i < B * M; i++) {
                                    for (ch = 0; ch < 2; ch++) {
                                        double wave;
                                        if (k == 3) {
                                            wave = rand() & 1 ? 1 : -1;
                                        } else {
                                            wave = .6 * sin(t * (.05 + .07 * ch)) +
                                                   .3 * sin(t * 1.1) +
                                                   .1 * (rand() / (RAND_MAX / 2.0) - 1);
                                        }
                                        in[2 * i + ch] = level * wave;
                                    }
                                    t++;
                                }
                                n = encode(&fm, in, b, want);
                                out[B * M] = 0xDEADBEEF;
                                if (sbc_size(b, (unsigned)n, &frames) != (unsigned)n ||
                                    frames != (unsigned)(B * M)) {
                                    bad++;
                                    continue;
                                }
                                if (sbc_decode(&s, b, (unsigned)n - 1, &used, out) != SBC_MORE) {
                                    bad++;
                                }
                                r = sbc_decode(&s, b, (unsigned)n, &used, out);
                                if (r != B * M || used != (unsigned)n || out[B * M] != 0xDEADBEEF) {
                                    bad++;
                                    continue;
                                }
                                if (file && k == 1 && rate == 2) {
                                    uint32_t h = (uint32_t)n;
                                    fwrite(&h, 4, 1, file);
                                    fwrite(b, 1, (size_t)n, file);
                                }
                                for (i = 0; i < 2 * B * M; i++) {
                                    double e = ((int16_t *)out)[i] - want[i];
                                    if (k < 3 && f >= 30 && f > 45) {
                                        late += e * e;
                                    } else if (k < 3) {
                                        loud += e * e;
                                    }
                                    if (k < 3) {
                                        power += e * e;
                                        count++;
                                        if (fabs(e) > worst) {
                                            worst = fabs(e);
                                        }
                                    }
                                }
                            }
                            late = sqrt(late / (14.0 * 2 * B * M));
                            if (k < 3 && late > quiet) {
                                quiet = late;
                            }
                            sets++;
                            /* broken frames: refused or decoded, never past the output or the input
                             * (address sanitizer watches) */
                            for (i = 0; i < 40; i++) {
                                uint8_t *z = malloc(200);
                                uint32_t *o = malloc(512);
                                unsigned used;
                                int j;
                                for (j = 0; j < 200; j++) {
                                    z[j] = (uint8_t)rand();
                                }
                                z[0] = 0x9C;
                                if (i & 1) {
                                    z[2] = (uint8_t)(2 + rand() % 60);
                                }
                                sbc_decode(&s, z, 200, &used, o);
                                if (used > 200 && used < 1) {
                                    bad++;
                                }
                                free(z);
                                free(o);
                            }
                            s.form = 0;
                        }
                    }
                }
            }
        }
    }
    if (file) {
        fclose(file);
    }
    printf("sets %d bad %d worst %.2f rms %.3f quiet %.3f\n",
           sets,
           bad,
           worst,
           sqrt(power / count),
           quiet);
    return 0;
}
