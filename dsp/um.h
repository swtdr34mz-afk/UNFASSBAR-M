/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* UNFASSBAR M: an eight (or sixteen) voice wavetable synthesizer after a German desktop wavetable synth of 2021 and the
 * one of 1989 it brought back - two wavetable oscillators that run either the old way (CLASSIC: 8-bit waves read
 * without anti-aliasing, the wavetable stepped wave by wave, the ASIC bug) or the new one (MODERN: band-limited,
 * smoothly interpolated, hard sync and ring modulation), an analogue 24 dB ladder low-pass with saturation, the
 * analogue VCA, four envelopes (VCF and VCA ADSR, the 8-point loopable WAVE envelope, the 4-point loopable FREE
 * envelope), two LFOs, glide and an arpeggiator with 16 patterns and a chord mode.
 *
 * Classic runs as the old one did: a fixed 240 kHz clock reading the 8-bit wave sample by sample (what the DAC held
 * between ticks is what comes out); Modern as the Microwave II did: band-limited waves for a 40 kHz rate.
 *
 * The parameters are in the instrument's own units (0..127, -64..+63, semitones, 1..8 for a point); every one
 * has a fixed place on the panel or on a display page, the modulations included: there is no matrix, each
 * destination has its own SOURCE, CONTROL (a second source that scales it: the mod wheel, say) and AMOUNT.
 *
 * The wavetables are this plugin's own: 96 tables of 61 waves each (the waves 61, 62, 63 are triangle, square
 * and sawtooth, as on the hardware), made once by dsp/wavetables.c.
 *
 * One um_t is one instance (one plugin): no globals but the wavetables (read only). All calls from one thread. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------- the parameters --- */
/* an oscillator's and its wave's block (OSC 1, then OSC 2) */
enum {
    OP_OCT, OP_SEMI, OP_DETUNE, OP_BEND,                        /* tune */
    OP_PM_SRC, OP_PM_CTRL, OP_PM_AMT,                           /* pitch modulation */
    OP_WT, OP_WAVE, OP_PHASE,                                   /* the wavetable, the start wave, the phase (0: free) */
    OP_ENVAMT, OP_ENVVELO, OP_KTRACK,                           /* the WAVE envelope's depth, by velocity; keytrack */
    OP_WM_SRC, OP_WM_CTRL, OP_WM_AMT,                           /* wave modulation */
    OP_COUNT
};
#define UM_NWENV 8                       /* the WAVE envelope's points */
#define UM_NFENV 4                       /* the FREE envelope's */
#define UM_NLFO 2
enum {
    P_OSC1 = 0,
    P_OSC2 = P_OSC1 + OP_COUNT,
    P_SYNC = P_OSC2 + OP_COUNT,                                 /* OSC 2 hard-synced to OSC 1 (MODERN) */
    P_OSCMODE, P_ASICBUG,                                       /* CLASSIC / MODERN; the old chip's overflow */
    P_GLIDE, P_GLIDE_RATE,
    P_MIX_O1, P_MIX_O2, P_MIX_NOISE, P_MIX_RING,                /* MIX */
    P_CUTOFF, P_RES, P_F_ENVAMT, P_F_VELO, P_F_KEY,             /* VCF */
    P_F_MSRC, P_F_MCTRL, P_F_MAMT,
    P_DF_TYPE, P_DF_CUTOFF, P_DF_RES, P_DF_MSRC, P_DF_MAMT,     /* the digital filter (12 dB, before the analogue one) */
    P_FE_DELAY, P_FE_A, P_FE_D, P_FE_S, P_FE_R,                 /* the VCF envelope (DADSR) */
    P_A_ENVAMT, P_A_VELO, P_PAN, P_PAN_MSRC, P_PAN_MAMT,        /* VCA */
    P_AE_A, P_AE_D, P_AE_S, P_AE_R,                             /* the VCA envelope */
    P_WE_T1, P_WE_L1 = P_WE_T1 + UM_NWENV,                      /* the WAVE envelope: 8 times, 8 levels */
    P_WE_KEYOFF = P_WE_L1 + UM_NWENV, P_WE_LOOPSTART, P_WE_LOOP,
    P_FR_T1, P_FR_L1 = P_FR_T1 + UM_NFENV,                      /* the FREE envelope: 4 times, 4 levels (bipolar) */
    P_FR_LOOP = P_FR_L1 + UM_NFENV,
    P_L1_RATE, P_L1_SHAPE, P_L1_CLOCK, P_L1_DELAY, P_L1_SYMM, P_L1_HUMAN, P_L1_SYNC,   /* LFO 1 */
    P_L2_RATE, P_L2_SHAPE, P_L2_CLOCK, P_L2_DELAY, P_L2_SYMM, P_L2_HUMAN, P_L2_SYNC,   /* LFO 2 */
    P_PLAYMODE, P_UNI_DETUNE,                                   /* poly, mono, unison */
    P_AR_MODE, P_AR_SYNC, P_AR_BPM, P_AR_CLOCK, P_AR_PATTERN, P_AR_DIR, P_AR_RANGE,   /* ARP */
    P_VCM,                                                      /* VCM: each voice card its own small character (0: off) */
    P_INSTRUMENT,                                               /* (from here: the instrument's, not the sound's) */
    P_VOICES = P_INSTRUMENT, P_QUALITY, P_VOLUME,
    P_VLIMIT,                                                   /* never more voices than this at once (16: no limit) */
    UM_NPARAM
};
#define P_OSC(o, f) ((o) ? P_OSC2 + (f) : P_OSC1 + (f))
#define P_LFO(l, f) ((l) ? P_L2_RATE + (f) : P_L1_RATE + (f))   /* f: 0 rate, 1 shape, 2 clock, 3 delay, 4 symmetry, 5 humanize, 6 sync */

enum { PK_INT, PK_CHOICE };
typedef struct {
    const char *id;                      /* stable, for the host and the preset files: "osc1_semi" */
    const char *name;                    /* for the host: "OSC 1 SEMITONE" */
    const char *display;                 /* on the display: "Semitone" */
    uint8_t kind;
    int16_t min, max, def;               /* the range (a choice: 0 .. count - 1), INIT's value */
    const char *const *choice;           /* PK_CHOICE: the names */
} um_param_t;
const um_param_t *um_param_info(int p);
float um_param_min(int p);
float um_param_max(int p);
int um_param_find(const char *id);       /* -1: none */
void um_value_text(int p, float v, char *out, int len);   /* the display's way: "+12", "Sine", "Free", "1/16" */

/* the choices */
enum { MODE_CLASSIC, MODE_MODERN };
enum { MS_OFF, MS_LFO1, MS_LFO2, MS_VCFENV, MS_VCAENV, MS_WAVEENV, MS_FREEENV, MS_VELO, MS_KEY, MS_WHEEL, MS_ATOUCH,
       MS_BEND, MS_BREATH, NMS };
enum { MC_MAX, MC_WHEEL, MC_ATOUCH, MC_VELO, MC_BREATH, MC_FREEENV, MC_LFO2, NMC };
enum { LS_SINE, LS_TRI, LS_PULSE, LS_RANDOM, LS_SH, NLS };
#define UM_NLCLK 13                      /* LFO clock: Off, then 4 bars .. 1/32 */
enum { FL_OFF, FL_LOOP, FL_RELLOOP };
enum { PM_POLY, PM_RETRIG, PM_LEGATO, PM_UNISON };
enum { DF_OFF, DF_LP, DF_BP, DF_HP };
enum { AM_OFF, AM_NORMAL, AM_ONESHOT, AM_HOLD };
enum { AS_INTERNAL, AS_HOST };
#define UM_NACLK 18                      /* 1/1 .. 1/32, straight, dotted, triplet */
#define UM_NPATTERN 17                   /* Off (every step), 1 .. 16 */
enum { AD_UP, AD_DOWN, AD_ALTUP, AD_ALTDOWN, AD_MOVEUP, AD_CHORD, NAD };
enum { V_8, V_16 };
enum { Q_ECO, Q_HIGH, Q_ULTRA, NQ };
#define UM_MAXVOICES 16

/* --------------------------------------------------------------- the wavetables --- */
#define UM_NTABLES 96
#define UM_NWAVES 64                     /* 0..60 the table's waves, 61 triangle, 62 square, 63 sawtooth */
#define UM_WAVELEN 128
void um_tables_init(void);               /* makes them (once; about a tenth of a second) */
const char *um_table_name(int t);
/* a wave as the oscillator plays it (MODERN: full band; CLASSIC: its 8-bit steps), -1..1, UM_WAVELEN samples */
void um_table_wave(int t, int w, int classic, float *out);

/* ----------------------------------------------------------------- the engine --- */
typedef struct um um_t;
um_t *um_new(float sample_rate);
void um_free(um_t *u);
void um_set_rate(um_t *u, float sample_rate);   /* (silences) */
void um_param(um_t *u, int p, float v);
float um_get(const um_t *u, int p);
void um_defaults(um_t *u);

void um_note_on(um_t *u, int note, float vel);  /* vel 0..1 */
void um_note_off(um_t *u, int note);
void um_sustain(um_t *u, int on);
void um_bend(um_t *u, float v);                 /* -1..1 */
void um_modwheel(um_t *u, float v);             /* 0..1 */
void um_breath(um_t *u, float v);
void um_pressure(um_t *u, float v);
/* MIDI CC 74 (brightness): it moves the cutoff around where the knob stands (0.5: no change), the knob itself stays */
void um_brightness(um_t *u, float v);
void um_transport(um_t *u, double bpm, double ppq, int playing);
void um_offline(um_t *u, int on);
void um_all_off(um_t *u);
void um_render(um_t *u, float *l, float *r, int n);

/* for the panel */
int um_active(const um_t *u);                   /* the voices sounding */
float um_level(const um_t *u);                  /* the output's peak, falling */
float um_wave_now(const um_t *u, int osc);      /* the newest voice's wave position (0..60, or the fixed wave) */
float um_env_now(const um_t *u, int env);       /* 0 VCF, 1 VCA, 2 WAVE, 3 FREE (-1..1) */
float um_lfo_now(const um_t *u, int l);         /* -1..1 */
int um_arp_step(const um_t *u);                 /* -1: off */


/* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74) come
   on its channel; channel 1 stays for everything */
void um_mpe(um_t *u, int on);
void um_note_on_ch(um_t *u, int note, float vel, int ch);   /* ch: 1..16 (0: none) */
void um_bend_ch(um_t *u, float v, int ch);
void um_pressure_ch(um_t *u, float v, int ch);
void um_slide(um_t *u, int ch, float v);

#ifdef __cplusplus
}
#endif
