/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The wavetables: 96 of them, this plugin's own, in twelve families of eight - RESO (a resonant filter swept
 * through a saw or a square), PULSE (pulse widths), SYNC (hard-synced slaves), VOX (vowels), ORGAN (drawbars),
 * METAL (clustered partials sliding up), FM, PD (phase distortion), FOLD (wavefolding), DIGITAL (spectra morphing
 * the way the old digital tables did), STACK (harmonics added one by one), COMB (a comb filter's delay swept: moving notches or peaks). Each table:
 * 61 waves (0..60), then triangle, square and sawtooth (61, 62, 63).
 *
 * A wave is made once as 64 harmonics (sine and cosine parts) and kept twice: for MODERN as seven band-limited
 * versions (64, 32, 16 .. 1 harmonics, the oscillator picks two by its pitch and blends them), for CLASSIC as the
 * full wave in 8 bits (read without interpolation, without anti-aliasing: the old grit). */
#include "um.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265358979f
#define NH 64                            /* harmonics */
#define GL 256                           /* a time-domain wave's length while making it */
#define NLEV 7                           /* MODERN's versions: 64, 32, 16, 8, 4, 2, 1 harmonics */

static float *mip = 0;                   /* [table][wave][level][UM_WAVELEN] */
static int8_t *cls = 0;                  /* [table][wave][UM_WAVELEN] */
static volatile int ready = 0;
static char tname[UM_NTABLES][16];

static const char *const FAM[12] = { "RESO", "PULSE", "SYNC", "VOX", "ORGAN", "METAL", "FM", "PD", "FOLD", "DIGITAL", "STACK", "COMB" };

/* ----------------------------------------------------------------------------------- helpers --- */
static inline uint32_t hsh(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static inline float rnd01(uint32_t s) { return (float)(hsh(s) >> 8) / 16777216.0f; }
static inline float fr(float x) { return x - floorf(x); }
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float smooth(float x) { x = clampf(x, 0, 1); return x * x * (3.0f - 2.0f * x); }

static float SIN_T[GL], COS_T[GL];

/* a wave as harmonics: a[h] cosine, b[h] sine parts, h = 1..NH (index h-1) */
typedef struct { float a[NH], b[NH]; } spec_t;

static void dft(const float *x, spec_t *s)
{
    for (int h = 1; h <= NH; h++) {
        float re = 0, im = 0;
        for (int n = 0; n < GL; n++) {
            int k = (h * n) & (GL - 1);
            re += x[n] * COS_T[k];
            im += x[n] * SIN_T[k];
        }
        s->a[h - 1] = re * (2.0f / GL);
        s->b[h - 1] = im * (2.0f / GL);
    }
}

/* ------------------------------------------------------------------------------ the families --- */
/* spectral ones fill s; time-domain ones fill x (GL samples, one cycle) and return 1 */
static int make(int tbl, float t, float *x, spec_t *s)
{
    const int f = tbl / 8, v = tbl % 8;
    const uint32_t seed = 0x51A7u + (uint32_t)tbl * 977u;
    memset(s, 0, sizeof *s);
    switch (f) {
    case 0: {   /* RESO: a resonant low-pass swept through a saw (v < 4) or a square, narrower peaks further on */
        int sq = v >= 4;
        float q = 0.6f + 0.55f * (float)(v % 4), fc = 1.2f + t * (22.0f + 9.0f * (float)(v % 4));
        float w = 0.9f + 0.35f * (float)(3 - v % 4);
        for (int h = 1; h <= NH; h++) {
            float base = sq ? ((h & 1) ? 1.0f / (float)h : 0.0f) : 1.0f / (float)h;
            float lp = 1.0f / sqrtf(1.0f + powf((float)h / fc, 8.0f));
            float pk = q * expf(-((float)h - fc) * ((float)h - fc) / (w * w)) / sqrtf(fc);
            s->b[h - 1] = base * lp + pk;
        }
        return 0;
    }
    case 1: {   /* PULSE: the width swept (each variant its own way) */
        float pw;
        switch (v) {
        case 0: pw = 0.5f - 0.47f * t; break;
        case 1: pw = 0.25f - 0.23f * t; break;
        case 2: pw = 0.5f - 0.42f * (1.0f - fabsf(2.0f * t - 1.0f)); break;
        case 3: pw = 0.5f - 0.45f * t * t; break;
        default: pw = 0.5f - 0.46f * t; break;
        }
        if (v == 7) pw = 0.5f;
        for (int h = 1; h <= NH; h++) {
            float a = 2.0f / (PI_F * (float)h) * sinf(PI_F * (float)h * pw);
            if (v == 4) a *= 1.0f + 4.0f * expf(-((float)h - 9.0f) * ((float)h - 9.0f) / 6.0f);           /* through a fixed formant */
            if (v == 5) a *= 1.0f / sqrtf(1.0f + powf((float)h / (4.0f + 40.0f * (1.0f - t)), 4.0f)); /* darkening as it narrows */
            if (v == 6) a += 2.0f / (PI_F * (float)h) * sinf(PI_F * (float)h * (0.5f - 0.2f * t)) * 0.7f; /* two pulses */
            if (v == 7) a = (h & 1) ? 4.0f / (PI_F * (float)h) * (1.0f - 0.5f * t) : 2.0f / (PI_F * (float)h) * t; /* square into saw */
            s->a[h - 1] = a;
        }
        return 0;
    }
    case 2: {   /* SYNC: a slave reset by the master; the ratio rises */
        float r = 1.0f + t * (3.0f + 2.5f * (float)(v % 4));
        for (int n = 0; n < GL; n++) {
            float p = (float)n / GL, q = fr(p * r);
            float y;
            if (v < 2) y = 2.0f * q - 1.0f;
            else if (v < 4) y = q < 0.5f ? 1.0f : -1.0f;
            else if (v < 6) y = sinf(2.0f * PI_F * q);
            else y = 1.0f - 4.0f * fabsf(q - 0.5f);
            if (v & 1) y *= 1.0f - p * 0.85f;            /* a decaying slave, as with a VCA on the master */
            x[n] = y;
        }
        return 1;
    }
    case 3: {   /* VOX: a voice gliding through the vowels; pitch and breath by variant */
        static const float F[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 280, 2250, 2900 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        static const float G[3] = { 1.0f, 0.6f, 0.35f };
        static const int ORDER[8][5] = { { 0, 1, 2, 3, 4 }, { 0, 3, 4, 3, 0 }, { 2, 1, 0, 3, 4 }, { 4, 3, 0, 1, 2 },
                                         { 0, 2, 0, 2, 0 }, { 3, 2, 3, 2, 3 }, { 1, 0, 1, 0, 1 }, { 4, 0, 2, 1, 3 } };
        float f0 = 90.0f * powf(1.6f, (float)(v % 4) * 0.5f);
        float pos = t * 4.0f;
        int i0 = (int)floorf(pos); if (i0 > 3) i0 = 3;
        float k = smooth(pos - (float)i0);
        const int *o = ORDER[v];
        float bw = 60.0f + 30.0f * (float)(v / 4);
        for (int h = 1; h <= NH; h++) {
            float fh = f0 * (float)h, a = 0;
            for (int j = 0; j < 3; j++) {
                float fc = F[o[i0]][j] + (F[o[i0 + 1]][j] - F[o[i0]][j]) * k;
                float b = bw * (1.0f + (float)j);
                a += G[j] * expf(-(fh - fc) * (fh - fc) / (2.0f * b * b));
            }
            s->b[h - 1] = a / sqrtf((float)h) + (h == 1 ? 0.15f : 0.0f);
        }
        return 0;
    }
    case 4: {   /* ORGAN: four drawbar registrations per table, pulled in turn; the character by variant */
        static const int HR[9] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
        static const char *const REG[8][4] = {
            { "880000000", "888000000", "888880000", "888888888" },   /* 1 pulled out bar by bar */
            { "800000000", "080000000", "000800000", "000000080" },   /* 2 one flute walking up */
            { "868000000", "806000004", "800000888", "008000080" },   /* 3 jazz, gospel, whistle */
            { "838000000", "006800000", "000000568", "000000008" },   /* 4 tibia to piccolo */
            { "880000000", "880000000", "880000000", "880000000" },   /* 5 percussion dying away */
            { "800000000", "888000000", "808080800", "008008008" },   /* 6 combo organ (odd overtones) */
            { "806040300", "868060400", "888886666", "888888888" },   /* 7 principal into full mixture */
            { "888000000", "888800000", "888800008", "888888888" } }; /* 8 overdriven, with leakage */
        float pos = t * 3.0f;
        int i0 = (int)floorf(pos); if (i0 > 2) i0 = 2;
        float k = smooth(pos - (float)i0);
        float amp[NH + 1];
        memset(amp, 0, sizeof amp);
        for (int j = 0; j < 9; j++) {
            int l0 = REG[v][i0][j] - '0', l1 = REG[v][i0 + 1][j] - '0';
            float a0 = l0 ? powf(10.0f, (float)(l0 - 8) * 0.15f) : 0.0f, a1 = l1 ? powf(10.0f, (float)(l1 - 8) * 0.15f) : 0.0f;
            float a = a0 + (a1 - a0) * k;
            if (v == 5) { for (int o = 1; HR[j] * o <= NH; o += 2) amp[HR[j] * o] += a / (float)o; }   /* each bar a soft square */
            else amp[HR[j]] += a;
        }
        if (v == 4) { float pc = (1.0f - t) * (1.0f - t); amp[3] += 1.2f * pc; amp[2] += 0.3f * pc; }    /* the percussion's third */
        if (v == 7) {   /* leakage, then a drive rising: made in time */
            for (int h = 1; h <= NH; h++) amp[h] += 0.01f * t * rnd01(seed + (uint32_t)h);
            float g = 1.0f + t * 6.0f, nrm = 0;
            for (int h = 1; h <= NH; h++) nrm += amp[h];
            for (int n = 0; n < GL; n++) {
                float y = 0;
                for (int h = 1; h <= NH; h++) if (amp[h] != 0.0f) y += amp[h] * SIN_T[(h * n) & (GL - 1)];
                x[n] = tanhf(g * y / nrm * 1.5f);
            }
            return 1;
        }
        for (int h = 1; h <= NH; h++) s->b[h - 1] = amp[h];
        return 0;
    }
    case 5: {   /* METAL: clusters of partials sliding up through the spectrum */
        int np = 4 + v % 4;
        for (int j = 0; j < np; j++) {
            float base = 1.0f + rnd01(seed + (uint32_t)j) * 10.0f;
            float sp = 1.0f + rnd01(seed + 100u + (uint32_t)j) * (v < 4 ? 3.5f : 5.5f);
            float hp = base * (1.0f + t * sp);
            int h0 = (int)floorf(hp);
            float k = hp - (float)h0;
            float amp = 1.0f / sqrtf(hp) * (0.5f + 0.5f * rnd01(seed + 200u + (uint32_t)j));
            if (h0 >= 1 && h0 <= NH) s->b[h0 - 1] += amp * (1.0f - k);
            if (h0 + 1 >= 1 && h0 + 1 <= NH) s->b[h0] += amp * k;
        }
        s->b[0] += 0.5f;
        return 0;
    }
    case 6: {   /* FM: the index rises; the ratio by variant (the last two with feedback) */
        static const float R[8] = { 1, 2, 3, 4, 5, 7, 1, 2 };
        float I = t * (3.0f + 0.8f * (float)v);
        for (int n = 0; n < GL; n++) {
            float p = 2.0f * PI_F * (float)n / GL;
            float m = sinf(R[v] * p);
            if (v >= 6) m = sinf(R[v] * p + 0.7f * I * sinf(R[v] * p));
            x[n] = sinf(p + I * m);
        }
        return 1;
    }
    case 7: {   /* PD: phase distortion, the knee sharpening; resonant windows from v 2 */
        for (int n = 0; n < GL; n++) {
            float p = (float)n / GL, y;
            float d = 0.5f - 0.49f * t;
            switch (v) {
            case 0: { float q = p < d ? p / d * 0.5f : 0.5f + (p - d) / (1.0f - d) * 0.5f; y = -cosf(2.0f * PI_F * q); break; }
            case 1: { float q = fr(p * 2.0f); float w = q < d ? q / d * 0.5f : 0.5f + (q - d) / (1.0f - d) * 0.5f;
                      y = -cosf(2.0f * PI_F * w) * (p < 0.5f ? 1.0f : -1.0f); break; }
            case 2: y = sinf(2.0f * PI_F * p * (1.0f + t * 14.0f)) * (1.0f - p); break;
            case 3: y = sinf(2.0f * PI_F * p * (1.0f + t * 14.0f)) * (1.0f - fabsf(2.0f * p - 1.0f)); break;
            case 4: y = sinf(2.0f * PI_F * p * (1.0f + t * 14.0f)) * (p < 0.5f ? 1.0f : 0.0f); break;
            case 5: { float q = powf(p, 1.0f + t * 5.0f); y = sinf(2.0f * PI_F * q); break; }
            case 6: { float sp = p < 0.5f ? p : p - 0.5f, ph = clampf(sp / d, 0, 1) * 0.5f;           /* sine into square */
                      y = -cosf(2.0f * PI_F * ((p < 0.5f ? 0.0f : 0.5f) + ph)); break; }
            default: y = sinf(2.0f * PI_F * p * (1.0f + t * 10.0f)) * clampf(3.0f * (1.0f - fabsf(2.0f * p - 1.0f)), 0, 1); break;
            }
            x[n] = y;
        }
        return 1;
    }
    case 8: {   /* FOLD: a wavefolder's gain rising; its input and bias by variant */
        float g = 1.0f + t * (5.0f + (float)v);
        float bias = v >= 4 ? 0.3f * t : 0.0f;
        for (int n = 0; n < GL; n++) {
            float p = (float)n / GL, in;
            switch (v % 4) {
            case 0: in = sinf(2.0f * PI_F * p); break;
            case 1: in = 1.0f - 4.0f * fabsf(p - 0.5f); break;
            case 2: in = sinf(2.0f * PI_F * p) + 0.5f * sinf(4.0f * PI_F * p); break;
            default: in = 2.0f * p - 1.0f; in = in * (1.0f - in * in) * 2.6f; break;
            }
            x[n] = sinf(PI_F * 0.5f * (in * g + bias));
        }
        return 1;
    }
    case 9: {   /* DIGITAL: eight seeded spectra, the table blending from one to the next */
        float pos = t * 7.0f;
        int i0 = (int)floorf(pos); if (i0 > 6) i0 = 6;
        float k = pos - (float)i0;
        if (v >= 4) k = k < 0.5f ? 0.0f : 1.0f;          /* (half of them step, as old tables did) */
        int sparse = 2 + v % 4;
        for (int h = 1; h <= NH; h++) {
            float am[2], ph[2];
            for (int j = 0; j < 2; j++) {
                uint32_t sd = seed + (uint32_t)(i0 + j) * 7919u + (uint32_t)h * 131u;
                float q = rnd01(sd);
                am[j] = (hsh(sd + 3u) % (uint32_t)sparse == 0) ? q * q / powf((float)h, 0.55f) : 0.0f;
                ph[j] = rnd01(sd + 9u) * 2.0f * PI_F;
            }
            if (h == 1) am[0] = am[1] = 0.8f;
            float a0 = am[0] * cosf(ph[0]), b0 = am[0] * sinf(ph[0]), a1 = am[1] * cosf(ph[1]), b1 = am[1] * sinf(ph[1]);
            s->a[h - 1] = a0 + (a1 - a0) * k;
            s->b[h - 1] = b0 + (b1 - b0) * k;
        }
        return 0;
    }
    case 10: {  /* STACK: harmonics added one by one, the edge soft */
        float n = 1.0f + t * (float)(NH - 1);
        for (int h = 1; h <= NH; h++) {
            int use = 1;
            if (v == 1) use = h & 1;
            if (v == 2) use = h == 1 || !(h & 1);
            float slope = v == 3 ? 1.0f / sqrtf((float)h) : 1.0f / (float)h;
            if (v == 5) slope = 1.0f / sqrtf((float)h);
            float on = clampf(n - (float)h + 1.0f, 0, 1);
            if (v == 6) on = rnd01(seed + (uint32_t)h) < t ? 1.0f : 0.0f;
            if (v == 4) slope += 0.6f * clampf(1.0f - fabsf(n - (float)h) / 2.0f, 0, 1);   /* the newest ones ringing out */
            if (v == 5) on = clampf((float)h - ((float)NH + 1.0f - n) + 1.0f, 0, 1);   /* from the top down */
            if (v == 7) { int pr = h == 1 || h == 2; for (int d = 2; d * d <= h && h > 2; d++) { if (h % d == 0) { pr = 0; break; } pr = 1; }
                          if (h == 3) pr = 1;
                          on = pr ? clampf(n - (float)h + 1.0f, 0, 1) : 0.0f; }               /* primes only */
            s->b[h - 1] = use ? slope * on : 0.0f;
        }
        return 0;
    }
    default: {  /* COMB: a comb filter's delay swept through a wave - notches (feed-forward) or peaks (feedback) */
        static const float D0[8] = { 0.02f, 0.05f, 0.03f, 0.50f, 0.03f, 0.02f, 0.25f, 0.02f };
        static const float D1[8] = { 0.50f, 0.45f, 0.50f, 0.03f, 0.40f, 0.50f, 0.04f, 0.90f };
        float D = D0[v] + (D1[v] - D0[v]) * t;
        for (int h = 1; h <= NH; h++) {
            float base = v == 1 ? ((h & 1) ? 1.0f / (float)h : 0.0f) : v == 4 ? 1.0f / sqrtf((float)h)
                       : v == 6 ? 2.0f / (PI_F * (float)h) * fabsf(sinf(PI_F * (float)h * 0.25f)) : 1.0f / (float)h;
            float c = cosf(2.0f * PI_F * (float)h * D), sn = sinf(2.0f * PI_F * (float)h * D), m;
            if (v == 2 || v == 3 || v == 6) {           /* feedback: resonant peaks */
                float g = v == 3 ? -0.8f : v == 6 ? 0.9f : 0.8f;
                m = 1.0f / sqrtf((1.0f - g * c) * (1.0f - g * c) + g * g * sn * sn) * (1.0f - fabsf(g));
            } else {                                    /* feed-forward: notches */
                float g = v == 5 ? -0.95f : 0.95f;               /* (5: notches on the harmonics, a saw into a square) */
                m = sqrtf((1.0f + g * c) * (1.0f + g * c) + g * g * sn * sn) * 0.5f;
                if (v == 4) { float c2 = cosf(3.0f * PI_F * (float)h * D), s2 = sinf(3.0f * PI_F * (float)h * D);
                              m *= sqrtf((1.0f + g * c2) * (1.0f + g * c2) + g * g * s2 * s2) * 0.5f; }
            }
            s->b[h - 1] = base * m;
        }
        return 0;
    }
    }
}

/* the three fixed waves: triangle, square, sawtooth */
static void fixed(int w, spec_t *s, float *naive)
{
    memset(s, 0, sizeof *s);
    for (int h = 1; h <= NH; h++) {
        if (w == 61) { if (h & 1) s->b[h - 1] = 8.0f / (PI_F * PI_F * (float)(h * h)) * ((((h - 1) / 2) & 1) ? -1.0f : 1.0f); }
        else if (w == 62) { if (h & 1) s->b[h - 1] = 4.0f / (PI_F * (float)h); }
        else s->b[h - 1] = -2.0f / (PI_F * (float)h) * ((h & 1) ? -1.0f : 1.0f);
    }
    for (int n = 0; n < UM_WAVELEN; n++) {
        float p = (float)n / UM_WAVELEN;
        naive[n] = w == 61 ? (p < 0.25f ? 4.0f * p : p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f)
                 : w == 62 ? (p < 0.5f ? 1.0f : -1.0f) : 2.0f * fr(p + 0.5f) - 1.0f;
    }
}

/* ------------------------------------------------------------------------------- making them --- */
static void store(int tbl, int w, const spec_t *s, const float *naive)
{
    static const int HL[NLEV] = { 64, 32, 16, 8, 4, 2, 1 };
    float lev[NLEV][UM_WAVELEN];
    float acc[UM_WAVELEN];
    memset(acc, 0, sizeof acc);
    /* add harmonic by harmonic; at each level's limit keep a copy */
    int next = NLEV - 1;
    for (int h = 1; h <= NH; h++) {
        float a = s->a[h - 1], b = s->b[h - 1];
        if (a != 0.0f || b != 0.0f)
            for (int n = 0; n < UM_WAVELEN; n++) {
                int k = (h * n * (GL / UM_WAVELEN)) & (GL - 1);
                acc[n] += a * COS_T[k] + b * SIN_T[k];
            }
        while (next >= 0 && HL[next] == h) { memcpy(lev[next], acc, sizeof acc); next--; }
    }
    /* the level by the full wave's peak (so every wave plays about as loud) */
    float pk = 1e-6f, mean = 0;
    for (int n = 0; n < UM_WAVELEN; n++) mean += lev[0][n];
    mean /= UM_WAVELEN;
    for (int n = 0; n < UM_WAVELEN; n++) if (fabsf(lev[0][n] - mean) > pk) pk = fabsf(lev[0][n] - mean);
    float g = 0.95f / pk;
    float *m = mip + (((size_t)tbl * UM_NWAVES + (size_t)w) * NLEV) * UM_WAVELEN;
    for (int l = 0; l < NLEV; l++)
        for (int n = 0; n < UM_WAVELEN; n++) m[(size_t)l * UM_WAVELEN + (size_t)n] = (lev[l][n] - mean) * g;
    int8_t *c = cls + ((size_t)tbl * UM_NWAVES + (size_t)w) * UM_WAVELEN;
    for (int n = 0; n < UM_WAVELEN; n++) {
        float y = naive ? naive[n] * 0.95f : (lev[0][n] - mean) * g;
        int q = (int)lroundf(y * 127.0f);
        c[n] = (int8_t)(q < -127 ? -127 : q > 127 ? 127 : q);
    }
}

void um_tables_init(void)
{
    if (ready) return;
    float *m = (float *)malloc(sizeof(float) * (size_t)UM_NTABLES * UM_NWAVES * NLEV * UM_WAVELEN);
    int8_t *c = (int8_t *)malloc((size_t)UM_NTABLES * UM_NWAVES * UM_WAVELEN);
    if (!m || !c) { free(m); free(c); return; }
    mip = m; cls = c;
    for (int n = 0; n < GL; n++) { SIN_T[n] = sinf(2.0f * PI_F * (float)n / GL); COS_T[n] = cosf(2.0f * PI_F * (float)n / GL); }
    float x[GL], naive[UM_WAVELEN];
    spec_t s;
    for (int tbl = 0; tbl < UM_NTABLES; tbl++) {
        snprintf(tname[tbl], sizeof tname[tbl], "%s %d", FAM[tbl / 8], tbl % 8 + 1);
        for (int w = 0; w < 61; w++) {
            if (make(tbl, (float)w / 60.0f, x, &s)) dft(x, &s);
            store(tbl, w, &s, 0);
        }
        for (int w = 61; w < UM_NWAVES; w++) { fixed(w, &s, naive); store(tbl, w, &s, naive); }
    }
    ready = 1;
}

const char *um_table_name(int t)
{
    um_tables_init();
    return t >= 0 && t < UM_NTABLES ? tname[t] : "?";
}

/* for the engine (um.c) */
const float *um__mip(int t, int w, int level)
{
    return mip + (((size_t)t * UM_NWAVES + (size_t)w) * NLEV + (size_t)level) * UM_WAVELEN;
}
const int8_t *um__cls(int t, int w) { return cls + ((size_t)t * UM_NWAVES + (size_t)w) * UM_WAVELEN; }

void um_table_wave(int t, int w, int classic, float *out)
{
    um_tables_init();
    if (t < 0) t = 0;
    if (t >= UM_NTABLES) t = UM_NTABLES - 1;
    if (w < 0) w = 0;
    if (w >= UM_NWAVES) w = UM_NWAVES - 1;
    if (!ready) { memset(out, 0, sizeof(float) * UM_WAVELEN); return; }
    if (classic) { const int8_t *c = um__cls(t, w); for (int n = 0; n < UM_WAVELEN; n++) out[n] = (float)c[n] / 127.0f; }
    else memcpy(out, um__mip(t, w, 0), sizeof(float) * UM_WAVELEN);
}
