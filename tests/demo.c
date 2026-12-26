/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The engine's tests: every factory sound played (a line, then a chord held), checked for silence, clipping, NaN
 * and the CPU it takes; CLASSIC against MODERN (the old one's grit above the band, the new one's not); the ASIC bug;
 * hard sync; the filter's self-oscillation; CC 74 around the cutoff; 16 voices; the arpeggiator. Demo sounds as
 * WAVs in out/.     (cc -O2 -o demo demo.c ../dsp/[a-z]*.c -lm) && ./demo                                       */
#include "../dsp/um.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

#define SR 48000
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    int32_t hdr[11] = { 0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00020001, SR, SR * 4, 0x00100004, 0x61746164, bytes };
    fwrite(hdr, 4, 11, f);
    for (int i = 0; i < n; i++) {
        int16_t s[2] = { (int16_t)lrintf(fmaxf(-1, fminf(1, l[i])) * 32767), (int16_t)lrintf(fmaxf(-1, fminf(1, r[i])) * 32767) };
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

static void load(um_t *u, int preset)
{
    float v[UM_NPARAM];
    um_legacy_values(preset, v);
    for (int i = 0; i < P_INSTRUMENT; i++) um_param(u, i, v[i]);
}

typedef struct { float peak, rms; int nan; } stats_t;
static stats_t stats(const float *l, const float *r, int n)
{
    stats_t s = { 0, 0, 0 };
    double acc = 0;
    for (int i = 0; i < n; i++) {
        if (!isfinite(l[i]) || !isfinite(r[i])) { s.nan = 1; continue; }
        float a = fabsf(l[i]) > fabsf(r[i]) ? fabsf(l[i]) : fabsf(r[i]);
        if (a > s.peak) s.peak = a;
        acc += (double)l[i] * l[i] + (double)r[i] * r[i];
    }
    s.rms = (float)sqrt(acc / (2.0 * n));
    return s;
}

/* render n samples in blocks of 256 */
static void run(um_t *u, float *l, float *r, int n)
{
    for (int i = 0; i < n; i += 256) um_render(u, l + i, r + i, n - i < 256 ? n - i : 256);
}

/* the energy above f (Hz) against the whole, by a plain DFT over a window */
static float above(const float *x, int n, float f)
{
    double hi = 0, all = 0;
    for (int k = 1; k < n / 2; k += 3) {
        double re = 0, im = 0;
        for (int i = 0; i < n; i++) {
            double w = 0.5 - 0.5 * cos(2 * M_PI * i / n);
            re += x[i] * w * cos(2 * M_PI * k * i / n);
            im += x[i] * w * sin(2 * M_PI * k * i / n);
        }
        double e = re * re + im * im;
        all += e;
        if ((float)k * SR / n > f) hi += e;
    }
    return all > 0 ? (float)(hi / all) : 0.0f;
}

/* no two wavetables the same, none standing still (a user found dupes once): each table as its spectra (harmonics
 * 1..32, magnitudes, normalized) at nine places; two tables alike above 0.985 or a table moving less than 0.025 fail */
#define WT_NH 32
static void wt_spec(int t, int w, float *m)
{
    float x[UM_WAVELEN], nrm = 1e-9f;
    um_table_wave(t, w, 0, x);
    for (int h = 1; h <= WT_NH; h++) {
        double re = 0, im = 0;
        for (int n = 0; n < UM_WAVELEN; n++) { double ph = 6.283185307179586 * h * n / UM_WAVELEN; re += x[n] * cos(ph); im += x[n] * sin(ph); }
        m[h - 1] = (float)sqrt(re * re + im * im); nrm += m[h - 1] * m[h - 1];
    }
    nrm = sqrtf(nrm);
    for (int h = 0; h < WT_NH; h++) m[h] /= nrm;
}
static void wavetables_distinct(void)
{
    static float sp[UM_NTABLES][61][WT_NH], ft[UM_NTABLES][9 * WT_NH];
    for (int t = 0; t < UM_NTABLES; t++) for (int w = 0; w < 61; w++) wt_spec(t, w, sp[t][w]);
    for (int t = 0; t < UM_NTABLES; t++) {
        for (int i = 0; i < 9; i++) memcpy(ft[t] + i * WT_NH, sp[t][i * 60 / 8], sizeof(float) * WT_NH);
        double mv = 0;
        for (int w = 0; w < 61; w += 6) { double d = 0; for (int h = 0; h < WT_NH; h++) d += sp[t][0][h] * sp[t][w][h]; mv += d; }
        mv = 1.0 - mv / 11.0;
        CHECK(mv >= 0.025, "wavetable %s hardly moves (%.3f)", um_table_name(t), mv);
    }
    int alike = 0;
    for (int a = 0; a < UM_NTABLES; a++)
        for (int b = a + 1; b < UM_NTABLES; b++) {
            double d = 0;
            for (int k = 0; k < 9 * WT_NH; k++) d += ft[a][k] * ft[b][k];
            d /= 9.0;
            if (d > 0.985) { alike++; printf("FAIL: wavetables %s and %s sound the same (%.3f)\n", um_table_name(a), um_table_name(b), d); }
        }
    fails += alike;
}

int main(void)
{
    CHECK(UM_NPRESETS == 4, "factory: INIT + 3 SIGNATURE");
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
    clock_t t0 = clock();
    um_tables_init();
    printf("wavetables made in %.0f ms\n", (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC);
    wavetables_distinct();
    const int N = SR * 4;
    float *l = malloc(sizeof(float) * N), *r = malloc(sizeof(float) * N);
    um_t *u = um_new(SR);

    /* every factory sound */
    double cpu_worst = 0;
    for (int p = 0; p < UM_NLEGACY; p++) {
        um_all_off(u);
        load(u, p);
        um_transport(u, 120, 0, 0);
        clock_t c0 = clock();
        int pos = 0;
        const int line[4] = { 48, 55, 60, 64 };
        for (int k = 0; k < 4; k++) { um_note_on(u, line[k], 0.8f); run(u, l + pos, r + pos, SR / 4); pos += SR / 4; um_note_off(u, line[k]); }
        um_note_on(u, 48, 0.9f); um_note_on(u, 55, 0.8f); um_note_on(u, 60, 0.8f); um_note_on(u, 63, 0.8f);
        run(u, l + pos, r + pos, SR * 2); pos += SR * 2;
        um_note_off(u, 48); um_note_off(u, 55); um_note_off(u, 60); um_note_off(u, 63);
        run(u, l + pos, r + pos, N - pos);
        double secs = (double)(clock() - c0) / CLOCKS_PER_SEC;
        double cpu = secs / 4.0 * 100.0;
        if (cpu > cpu_worst) cpu_worst = cpu;
        stats_t s = stats(l, r, SR * 3);
        printf("  %2d %-16s peak %.2f  rms %.3f  cpu %.1f %%\n", p, UM_LEGACY[p].name, s.peak, s.rms, cpu);
        CHECK(!s.nan, "%s: NaN", UM_LEGACY[p].name);
        CHECK(s.rms > 0.01f, "%s: (almost) silent, rms %.4f", UM_LEGACY[p].name, s.rms);
        CHECK(s.peak < 0.99f, "%s: clips, peak %.2f", UM_LEGACY[p].name, s.peak);
        char path[96];
        snprintf(path, sizeof path, "out/%02d-%s.wav", p, UM_LEGACY[p].name);
        for (char *c = path + 4; *c; c++) if (*c == ' ') *c = '_';
        wav(path, l, r, N);
    }
    printf("worst CPU (one core, 8 voices, High 4x): %.1f %%\n", cpu_worst);

    /* CLASSIC against MODERN: a saw-like table played high - the classic's 8 bits and no anti-aliasing put energy
       where the modern one has none (above the played note's top harmonic the modern is band-limited) */
    {
        float e[2];
        for (int m = 0; m < 2; m++) {
            um_all_off(u); load(u, 0);
            um_param(u, P_OSCMODE, m); um_param(u, P_OSC(0, OP_WT), 80); um_param(u, P_OSC(0, OP_WAVE), 60);
            um_param(u, P_CUTOFF, 127); um_param(u, P_F_KEY, 0);
            um_note_on(u, 96, 1.0f);
            run(u, l, r, 8192);
            run(u, l, r, 4096);
            /* (note 96: 2093 Hz; harmonics fall at multiples - the energy between 2nd and 3rd harmonic region and up
               is what aliasing leaves; take everything above 18 kHz) */
            e[m] = above(l, 4096, 18000.0f);
        }
        printf("energy above 18 kHz at C7: classic %.4f, modern %.4f\n", e[0], e[1]);
        CHECK(e[1] < e[0], "MODERN is not cleaner than CLASSIC above the band");
    }
    /* the ASIC bug: two hot triangles - with the bug their sum wraps into hard steps (much more energy up high) */
    {
        float e[2];
        for (int b = 0; b < 2; b++) {
            um_all_off(u); load(u, 0);
            um_param(u, P_ASICBUG, b); um_param(u, P_MIX_O1, 127); um_param(u, P_MIX_O2, 127);
            um_param(u, P_OSC(1, OP_WT), 0); um_param(u, P_OSC(1, OP_WAVE), 61); um_param(u, P_OSC(0, OP_WAVE), 61);
            um_param(u, P_CUTOFF, 127);
            um_note_on(u, 45, 1.0f);
            run(u, l, r, 8192);
            run(u, l, r, 4096);
            e[b] = above(l, 4096, 4000.0f);
        }
        printf("ASIC bug: energy above 4 kHz off %.5f, on %.5f\n", e[0], e[1]);
        CHECK(e[1] > e[0] * 1.2f, "the ASIC bug changes nothing");
    }
    /* hard sync (MODERN): the slave a fifth up, synced - its spectrum changes */
    {
        float e[2];
        for (int s = 0; s < 2; s++) {
            um_all_off(u); load(u, 0);
            um_param(u, P_OSCMODE, MODE_MODERN); um_param(u, P_SYNC, s);
            um_param(u, P_MIX_O1, 0); um_param(u, P_MIX_O2, 100); um_param(u, P_OSC(1, OP_SEMI), 7);
            um_param(u, P_OSC(1, OP_WAVE), 61); um_param(u, P_CUTOFF, 127);
            um_note_on(u, 48, 1.0f);
            run(u, l, r, 8192); run(u, l, r, 4096);
            e[s] = above(l, 4096, 2000.0f);
        }
        printf("sync: energy above 2 kHz off %.4f, on %.4f\n", e[0], e[1]);
        CHECK(e[1] > e[0] * 2.0f, "hard sync does nothing");
    }
    /* the filter self-oscillates from about 80 */
    {
        um_all_off(u); load(u, 0);
        um_param(u, P_MIX_O1, 0); um_param(u, P_RES, 110); um_param(u, P_CUTOFF, 70);
        um_note_on(u, 60, 1.0f);
        run(u, l, r, SR);
        stats_t s = stats(l + SR / 2, r + SR / 2, SR / 2);
        printf("self-oscillation (no oscillator, resonance 110): rms %.3f\n", s.rms);
        CHECK(s.rms > 0.02f, "the filter does not self-oscillate");
        um_all_off(u); um_param(u, P_RES, 40);
        um_note_on(u, 60, 1.0f);
        run(u, l, r, SR);
        s = stats(l + SR / 2, r + SR / 2, SR / 2);
        CHECK(s.rms < 0.005f, "the filter rings without an input at resonance 40 (rms %.4f)", s.rms);
    }
    /* like the hardware: cutoff 50 with the resonance high sings a C6 (1046.5 Hz); it starts singing from about 80 */
    {
        int onset = -1;
        for (int res = 60; res <= 100 && onset < 0; res += 2) {
            um_all_off(u); load(u, 0);
            um_param(u, P_MIX_O1, 0); um_param(u, P_MIX_O2, 0); um_param(u, P_F_ENVAMT, 0);
            um_param(u, P_CUTOFF, 50); um_param(u, P_RES, (float)res);
            um_note_on(u, 60, 1.0f);
            run(u, l, r, SR);
            stats_t s = stats(l + SR / 2, r + SR / 2, SR / 2);
            if (s.rms > 0.01f) onset = res;
        }
        printf("self-oscillation starts at resonance %d\n", onset);
        CHECK(onset >= 74 && onset <= 86, "self-oscillation starts at %d, not about 80", onset);
        um_all_off(u); load(u, 0);
        um_param(u, P_MIX_O1, 0); um_param(u, P_MIX_O2, 0); um_param(u, P_F_ENVAMT, 0);
        um_param(u, P_CUTOFF, 50); um_param(u, P_RES, 100);
        um_note_on(u, 60, 1.0f);
        run(u, l, r, SR);
        int zc = 0, first = -1, last = -1;
        for (int i = SR / 2 + 1; i < SR; i++)
            if (l[i - 1] <= 0.0f && l[i] > 0.0f) { if (first < 0) first = i; last = i; zc++; }
        float hz = zc > 1 ? (float)(zc - 1) * SR / (float)(last - first) : 0.0f;
        printf("cutoff 50, resonance 100: sings at %.1f Hz (C6 = 1046.5)\n", hz);
        CHECK(hz > 1046.5f * 0.94f && hz < 1046.5f * 1.06f, "cutoff 50 sings at %.1f Hz, not C6", hz);
    }
    /* the analogue path saturates from oscillator level 75: clean below it, compressing above */
    {
        float g[3]; const int lv[3] = { 40, 75, 127 };
        for (int k = 0; k < 3; k++) {
            um_all_off(u); load(u, 0);
            um_param(u, P_OSCMODE, 1); um_param(u, P_OSC(0, OP_WT), 0); um_param(u, P_OSC(0, OP_WAVE), 61);
            um_param(u, P_MIX_O2, 0); um_param(u, P_MIX_O1, (float)lv[k]); um_param(u, P_CUTOFF, 127); um_param(u, P_RES, 0);
            um_param(u, P_VOLUME, 40);
            um_note_on(u, 45, 1.0f);
            run(u, l, r, 8192); run(u, l, r, 4096);
            stats_t s = stats(l, r, 4096);
            g[k] = s.rms / (float)lv[k];
        }
        printf("gain per level step 40 / 75 / 127: %.5f / %.5f / %.5f\n", g[0], g[1], g[2]);
        CHECK(g[1] > g[0] * 0.9f, "already squashed at level 75");
        CHECK(g[2] < g[0] * 0.85f, "no saturation at level 127");
    }
    /* CC 74: around the cutoff knob, not instead of it */
    {
        float e[3];
        for (int k = 0; k < 3; k++) {
            um_all_off(u); load(u, 0);
            um_param(u, P_OSC(0, OP_WAVE), 63); um_param(u, P_CUTOFF, 60);
            um_brightness(u, k * 0.5f);
            um_note_on(u, 48, 1.0f);
            run(u, l, r, 8192); run(u, l, r, 4096);
            e[k] = above(l, 4096, 1500.0f);
        }
        um_brightness(u, 0.5f);
        printf("CC 74 0 / 64 / 127: energy above 1.5 kHz %.4f / %.4f / %.4f\n", e[0], e[1], e[2]);
        CHECK(e[0] < e[1] && e[1] < e[2], "CC 74 does not move the cutoff around the knob");
        CHECK(um_get(u, P_CUTOFF) == 60, "CC 74 moved the knob itself");
    }
    /* 16 voices: 16 notes at once sound */
    {
        um_all_off(u); load(u, 1);
        um_param(u, P_VOICES, V_16);
        for (int k = 0; k < 16; k++) um_note_on(u, 40 + k * 2, 0.8f);
        run(u, l, r, SR / 2);
        CHECK(um_active(u) == 16, "16 voices: %d sounding", um_active(u));
        /* VOICE LIMIT: turned down while they sound, the rest let go; then never more than that */
        um_param(u, P_VLIMIT, 4);
        for (int k = 0; k < 12; k++) run(u, l, r, SR);
        CHECK(um_active(u) <= 4, "limit 4, 16 keys held: %d sounding", um_active(u));
        for (int lim = 1; lim <= 6; lim++) {
            um_all_off(u); for (int k = 0; k < 12; k++) run(u, l, r, SR);
            um_param(u, P_VLIMIT, (float)lim);
            for (int k = 0; k < 10; k++) { um_note_on(u, 40 + k * 3, 0.8f); run(u, l, r, 512); if (k & 1) um_note_off(u, 40 + k * 3); }
            CHECK(um_active(u) == lim, "limit %d: %d sounding", lim, um_active(u));
            CHECK(!stats(l, r, 512).nan && stats(l, r, 512).rms > 0.0005f, "limit %d: no sound", lim);
        }
        um_param(u, P_VLIMIT, UM_MAXVOICES);
        um_param(u, P_VOICES, V_8);
        um_all_off(u);
        for (int k = 0; k < 12; k++) um_note_on(u, 40 + k * 2, 0.8f);
        run(u, l, r, SR / 4);
        CHECK(um_active(u) <= 8, "8 voices: %d sounding", um_active(u));
    }
    /* the arpeggiator: three keys, sixteenths at 120 BPM - about eight notes a second */
    {
        um_all_off(u); load(u, 0);
        um_param(u, P_AR_MODE, AM_NORMAL); um_param(u, P_AR_SYNC, AS_INTERNAL); um_param(u, P_AR_BPM, 120); um_param(u, P_AR_CLOCK, 12);
        um_param(u, P_AE_D, 30); um_param(u, P_AE_S, 0); um_param(u, P_AE_R, 10);
        um_note_on(u, 60, 0.8f); um_note_on(u, 64, 0.8f); um_note_on(u, 67, 0.8f);
        int steps = 0, last = -2;
        for (int b = 0; b < SR / 256; b++) {
            um_render(u, l, r, 256);
            int s = um_arp_step(u);
            if (s != last) { steps++; last = s; }
        }
        printf("arp: %d steps in a second\n", steps);
        CHECK(steps >= 7 && steps <= 9, "the arp's sixteenths at 120 BPM: %d steps a second", steps);
        um_param(u, P_AR_MODE, AM_OFF);
    }
    um_free(u);
    free(l); free(r);
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        um_t *w = um_new(SR); load(w, 0);
        um_param(w, P_AE_S, 127.0f); um_param(w, P_AE_R, 127.0f);   /* (0..127) */
        static float l[SR], r[SR];
        um_render(w, l, r, SR / 10); um_note_on(w, 60, 0.8f); um_render(w, l, r, SR / 2); um_note_off(w, 60);
        um_render(w, l, r, SR); um_render(w, l, r, SR / 10);
        double s2 = 0; for (int k = 0; k < SR / 10; k++) s2 += l[k] * l[k] + r[k] * r[k];
        double rms = sqrt(s2 / (SR / 5));
        printf("release max: %.4f rms a second after the key\n", rms);
        CHECK(rms > 0.001, "VCA ENV RELEASE at max: silent a second after the key (%.5f)", rms);
        um_free(w);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        static float hl[1024], hr[1024], hv[UM_NPARAM];
        for (int k = 0; k < UM_NLEGACY; k++) {
            int k2 = (k + 1) % UM_NLEGACY;
            double res[2];
            for (int pass = 0; pass < 2; pass++) {
                um_t *w = um_new(SR);
                um_legacy_values(pass ? k2 : k, hv);
                for (int i = 0; i < UM_NPARAM; i++) um_param(w, i, hv[i]);
                double s2 = 0;
                int total = SR / 10 + (pass ? 0 : SR / 10) + SR / 20 + SR * 12 + SR / 10;
                for (int t = 0, step = 0; t < total; step++) {
                    if (step == 0) { int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; um_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 1) { um_note_on(w, 60, 0.8f); um_note_on(w, 64, 0.8f); int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; um_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 2) {
                        if (!pass) { um_legacy_values(k2, hv); for (int i = 0; i < UM_NPARAM; i++) um_param(w, i, hv[i]); }
                        int M = SR / 20; while (M > 0) { int m = M > 1024 ? 1024 : M; um_render(w, hl, hr, m); M -= m; t += m; }
                        um_note_off(w, 60); um_note_off(w, 64);
                        continue;
                    }
                    int m = total - t > 1024 ? 1024 : total - t;
                    um_render(w, hl, hr, m);
                    t += m;
                    if (t > total - SR / 10)
                        for (int i = 0; i < m; i++) s2 += (double)hl[i] * hl[i] + (double)hr[i] * hr[i];
                }
                res[pass] = sqrt(s2 / (SR / 5));
                um_free(w);
            }
            double a = res[0], b = res[1];
            char what[160];
            snprintf(what, sizeof what, "patch %d -> %d while keys are held: %.5f rms 12 s after the keys (%.5f without the change)", k, k2, a, b);
            if (a > b * 2.0 + 1e-4) printf("FAIL held %s\n", what);
            CHECK(a <= b * 2.0 + 1e-4, "%s", what);
        }
    }
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    #define NOTE(n_) um_note_on(w, n_, 0.9f)
    /* crackle and NaN check (as pluginval does): every parameter at random, presets and automation; a NaN fails */
    {
        unsigned seed = 0x1234567u;
        #define RNDU() (seed = seed * 1664525u + 1013904223u, (float)(seed >> 8) / 16777216.0f)
        #define RNDV(p_) ((float)(int)(um_param_info(p_)->min + RNDU() * (um_param_info(p_)->max - um_param_info(p_)->min + 0.999f)))
        int nanAt = -1;
        static float fl[64], fr[64], pv[UM_NPARAM];
        for (int it = 0; it < 120; it++) {
            um_t *w = um_new(48000.0f);
            um_legacy_values(it % UM_NLEGACY, pv);
            for (int i = 0; i < UM_NPARAM; i++) um_param(w, i, it >= 30 ? RNDV(i) : pv[i]);
            NOTE(48); NOTE(55); NOTE(60); NOTE(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = (int)(RNDU() * UM_NPARAM) % UM_NPARAM; um_param(w, k, RNDV(k)); }
                um_render(w, fl, fr, 64);
                for (int i = 0; i < 64; i++)
                    if ((!isfinite(fl[i]) || !isfinite(fr[i])) && nanAt < 0) nanAt = it;
            }
            um_free(w);
        }
        if (nanAt >= 0) { printf("FAIL: fuzz: NaN or infinity (run %d)\n", nanAt); fails++; }
        #undef RNDU
        #undef RNDV
    }
    /* clicks: a switch while a chord sounds (a wave, the effects in and out, a cutoff jump). Measured as the hiss of
       the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of its loudest burst before) - a click stands out */
    {
        struct { const char *what; int p; float from, to; } evs[] = {
            {"WAVE", P_OSC1 + OP_WAVE, 0.0f, 60.0f},
            {"CUTOFF jump", P_CUTOFF, 127.0f, 60.0f}
        };
        static float cl[48000], cr[48000], pv[UM_NPARAM];
        float worst = 0.0f;
        const char *worstWhat = "";
        for (unsigned e = 0; e < sizeof evs / sizeof evs[0]; e++) {
            um_t *w = um_new(48000.0f);
            um_legacy_values(0, pv);
            pv[evs[e].p] = evs[e].from;
            for (int i = 0; i < UM_NPARAM; i++) um_param(w, i, pv[i]);
            NOTE(48); NOTE(55); NOTE(60);
            const int W = 64;
            #define HF(w_) ({ double s_ = 0; for (int i_ = (w_) * W + 2; i_ < ((w_) + 1) * W; i_++) { float a_ = cl[i_] - 2 * cl[i_ - 1] + cl[i_ - 2], b_ = cr[i_] - 2 * cr[i_ - 1] + cr[i_ - 2]; s_ += a_ * a_ + b_ * b_; } s_; })
            for (int k = 0; k < 24000; k += 1000) um_render(w, cl, cr, 1000);
            um_render(w, cl, cr, 1777);
            double bef[64]; int nb = 0;
            for (int q = 0; q < 1777 / W; q++) bef[nb++] = HF(q);
            um_param(w, evs[e].p, evs[e].to);
            um_render(w, cl, cr, 4800);
            double burst = 0, aft[64]; int na = 0;
            for (int q = 0; q < 720 / W + 1; q++) if (HF(q) > burst) burst = HF(q);
            for (int q = 1440 / W; q < 3840 / W; q++) aft[na++] = HF(q);
            #undef HF
            /* the medians */
            for (int i = 0; i < nb; i++) for (int j = i + 1; j < nb; j++) if (bef[j] < bef[i]) { double t = bef[i]; bef[i] = bef[j]; bef[j] = t; }
            for (int i = 0; i < na; i++) for (int j = i + 1; j < na; j++) if (aft[j] < aft[i]) { double t = aft[i]; aft[i] = aft[j]; aft[j] = t; }
            double usual = (bef[nb / 2] > aft[na / 2] ? bef[nb / 2] : aft[na / 2]) + 1e-9;
            if (bef[nb - 1] / 4 > usual) usual = bef[nb - 1] / 4;   /* (a sharp low wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            printf("  click %-16s %.1f x\n", evs[e].what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = evs[e].what; }
            um_free(w);
        }
        printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        if (worst >= 20.0f) { printf("FAIL: a click: %s, %.1f x the sound's usual hiss\n", worstWhat, worst); fails++; }
    }
    #undef NOTE

    /* MPE: a note's own bend and slide (on its channel) move that note only; another channel leaves it alone; with
       MPE off a bend on any channel moves every note, as before */
    {
        const int n_ = 24000;
        float *l1 = malloc(sizeof(float) * n_), *r1 = malloc(sizeof(float) * n_), *l2 = malloc(sizeof(float) * n_), *r2 = malloc(sizeof(float) * n_);
        double res[4] = { 0, 0, 0, 0 };
        for (int t = 0; t < 4; t++) {
            for (int pass = 0; pass < 2; pass++) {
                um_t *w = um_new(SR); load(w, 0);
                um_mpe(w, t < 3);
                um_note_on_ch(w, 60, 0.8f, 3);
                if (pass) {
                    if (t == 0) { um_bend_ch(w, 0.5f, 2); um_slide(w, 2, 0.0f); }
                    if (t == 1) um_bend_ch(w, 0.5f, 3);
                    if (t == 2) um_slide(w, 3, 0.0f);
                    if (t == 3) um_bend_ch(w, 0.5f, 2);
                }
                for (int i = 0; i < n_; i += 256) um_render(w, (pass ? l2 : l1) + i, (pass ? r2 : r1) + i, n_ - i < 256 ? n_ - i : 256);
                um_free(w);
            }
            for (int i = 0; i < n_; i++) res[t] += fabs((double)l1[i] - l2[i]);
        }
        printf("  MPE: other channel %.6f, own bend %.2f, own slide %.2f, MPE off %.2f\n", res[0], res[1], res[2], res[3]);
        if (!(res[0] < 1e-6)) { printf("FAIL: MPE: another channel moved the note\n"); fails++; }
        if (!(res[1] > 1.0)) { printf("FAIL: MPE: the note's own bend did nothing\n"); fails++; }
        if (!(res[2] > 0.1)) { printf("FAIL: MPE: the note's own slide did nothing\n"); fails++; }
        if (!(res[3] > 1.0)) { printf("FAIL: MPE off: a bend should move every note\n"); fails++; }
        free(l1); free(r1); free(l2); free(r2);
    }
    return fails ? 1 : 0;
}
