/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The parameters: one table, built once - the two oscillators' blocks (tune, pitch mod, wave, wave envelope depth,
 * wave mod), then the mixer, the filter, the four envelopes, the LFOs, the arpeggiator and the instrument's settings.
 * Each: its stable id, its name for the host, its words on the display, its range, INIT's value, its choices. */
#include "um.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const OFFON[] = { "Off", "On" };
static const char *const MODES[] = { "Classic", "Modern" };
static const char *const SRCS[NMS] = { "Off", "LFO 1", "LFO 2", "VCF Env", "VCA Env", "Wave Env", "Free Env", "Velocity",
                                       "Keytrack", "Modwheel", "Aftertouch", "Pitchbend", "Breath" };
static const char *const CTRLS[NMC] = { "Max", "Modwheel", "Aftertouch", "Velocity", "Breath", "Free Env", "LFO 2" };
static const char *const LSHAPES[NLS] = { "Sine", "Triangle", "Pulse", "Random", "S&H" };
static const char *const LCLOCKS[UM_NLCLK] = { "Off", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/4 T", "1/8 .", "1/8",
                                               "1/8 T", "1/16", "1/16 T", "1/32" };
static const char *const FLOOPS[] = { "Off", "Loop", "Release loop" };
static const char *const PLAYM[] = { "Poly", "Mono Retrig", "Mono Legato", "Unison" };
static const char *const DFTYPES[] = { "Off", "Lowpass", "Bandpass", "Highpass" };
static const char *const AMODES[] = { "Off", "Normal", "One shot", "Hold" };
static const char *const ASYNCS[] = { "Internal", "Host" };
static const char *const ACLOCKS[UM_NACLK] = { "1/1", "1/1 .", "1/1 T", "1/2", "1/2 .", "1/2 T", "1/4", "1/4 .", "1/4 T",
                                               "1/8", "1/8 .", "1/8 T", "1/16", "1/16 .", "1/16 T", "1/32", "1/32 .", "1/32 T" };
static const char *APATS[UM_NPATTERN];
static char apat_txt[UM_NPATTERN][12];
static const char *const ADIRS[NAD] = { "Up", "Down", "Alt up", "Alt down", "Move up", "Chord" };
static const char *const VOICES[] = { "8", "16" };
static const char *const QUAL[] = { "Eco 2x", "High 4x", "Ultra 8x" };
static const char *POINTS[UM_NWENV];
static char point_txt[UM_NWENV][4];
static const char *TABLES[UM_NTABLES];

/* --------------------------------------------------------------------------------- the table --- */
static um_param_t table[UM_NPARAM];
static char ids[UM_NPARAM][32], names[UM_NPARAM][48], disp[UM_NPARAM][32];
static int built = 0;

static void set(int p, const char *id, const char *name, const char *display, int kind, int lo, int hi, int def, const char *const *ch)
{
    snprintf(ids[p], sizeof ids[p], "%s", id);
    snprintf(names[p], sizeof names[p], "%s", name);
    snprintf(disp[p], sizeof disp[p], "%s", display);
    table[p].id = ids[p];
    table[p].name = names[p];
    table[p].display = disp[p];
    table[p].kind = (uint8_t)kind;
    table[p].min = (int16_t)lo;
    table[p].max = (int16_t)hi;
    table[p].def = (int16_t)def;
    table[p].choice = ch;
}
#define INT(p, id, name, d, lo, hi, def) set(p, id, name, d, PK_INT, lo, hi, def, 0)
#define CHO(p, id, name, d, ch, n, def) set(p, id, name, d, PK_CHOICE, 0, (n) - 1, def, ch)

static void build(void)
{
    if (built) return;
    for (int k = 0; k < UM_NPATTERN; k++) { if (k) snprintf(apat_txt[k], sizeof apat_txt[k], "%d", k); else snprintf(apat_txt[k], sizeof apat_txt[k], "Off"); APATS[k] = apat_txt[k]; }
    for (int k = 0; k < UM_NWENV; k++) { snprintf(point_txt[k], sizeof point_txt[k], "%d", k + 1); POINTS[k] = point_txt[k]; }
    um_tables_init();
    for (int k = 0; k < UM_NTABLES; k++) TABLES[k] = um_table_name(k);
    char a[48], b[48];
    for (int o = 0; o < 2; o++) {
        int B = P_OSC(o, 0);
#define OSC(f, id, nm, d, lo, hi, def) do { snprintf(a, sizeof a, "osc%d_%s", o + 1, id); snprintf(b, sizeof b, "OSC %d %s", o + 1, nm); INT(B + f, a, b, d, lo, hi, def); } while (0)
#define OSCC(f, id, nm, d, ch, n, def) do { snprintf(a, sizeof a, "osc%d_%s", o + 1, id); snprintf(b, sizeof b, "OSC %d %s", o + 1, nm); CHO(B + f, a, b, d, ch, n, def); } while (0)
#define WAV(f, id, nm, d, lo, hi, def) do { snprintf(a, sizeof a, "wave%d_%s", o + 1, id); snprintf(b, sizeof b, "WAVE %d %s", o + 1, nm); INT(B + f, a, b, d, lo, hi, def); } while (0)
#define WAVC(f, id, nm, d, ch, n, def) do { snprintf(a, sizeof a, "wave%d_%s", o + 1, id); snprintf(b, sizeof b, "WAVE %d %s", o + 1, nm); CHO(B + f, a, b, d, ch, n, def); } while (0)
        OSC(OP_OCT, "oct", "OCTAVE", "Octave", -3, 3, 0);
        OSC(OP_SEMI, "semi", "SEMITONE", "Semitone", -12, 12, 0);
        OSC(OP_DETUNE, "detune", "DETUNE", "Detune", -64, 63, o ? 4 : 0);
        OSC(OP_BEND, "bend", "BEND RANGE", "B.Range", 0, 12, 2);
        OSCC(OP_PM_SRC, "pm_src", "PITCH MOD SOURCE", "Mod Src", SRCS, NMS, MS_LFO1);
        OSCC(OP_PM_CTRL, "pm_ctrl", "PITCH MOD CONTROL", "Mod Ctrl", CTRLS, NMC, MC_WHEEL);
        OSC(OP_PM_AMT, "pm_amt", "PITCH MOD AMOUNT", "Mod Amt", -64, 63, 8);
        WAVC(OP_WT, "table", "WAVETABLE", "Wavetable", TABLES, UM_NTABLES, 0);
        WAV(OP_WAVE, "start", "START WAVE", "Wave", 0, 63, 0);
        WAV(OP_PHASE, "phase", "PHASE", "Phase", 0, 127, 0);
        WAV(OP_ENVAMT, "envamt", "ENV AMOUNT", "Env Amt", -64, 63, 0);
        WAV(OP_ENVVELO, "envvelo", "ENV VELOCITY", "Env Velo", -64, 63, 0);
        WAV(OP_KTRACK, "ktrack", "KEYTRACK", "Keytrack", -64, 63, 0);
        WAVC(OP_WM_SRC, "wm_src", "MOD SOURCE", "Mod Src", SRCS, NMS, MS_OFF);
        WAVC(OP_WM_CTRL, "wm_ctrl", "MOD CONTROL", "Mod Ctrl", CTRLS, NMC, MC_MAX);
        WAV(OP_WM_AMT, "wm_amt", "MOD AMOUNT", "Mod Amt", -64, 63, 0);
    }
    CHO(P_SYNC, "osc2_sync", "OSC 2 SYNC", "H.Sync", OFFON, 2, 0);
    CHO(P_OSCMODE, "osc_mode", "OSC MODE", "Osc Mode", MODES, 2, MODE_CLASSIC);
    CHO(P_ASICBUG, "asic_bug", "ASIC BUG", "ASIC Bug", OFFON, 2, 0);
    CHO(P_GLIDE, "glide", "GLIDE", "Glide", OFFON, 2, 0);
    INT(P_GLIDE_RATE, "glide_rate", "GLIDE RATE", "Gl.Rate", 0, 127, 40);
    INT(P_MIX_O1, "mix_osc1", "MIX OSC 1", "Osc 1", 0, 127, 80);
    INT(P_MIX_O2, "mix_osc2", "MIX OSC 2", "Osc 2", 0, 127, 0);
    INT(P_MIX_NOISE, "mix_noise", "MIX NOISE", "Noise", 0, 127, 0);
    INT(P_MIX_RING, "mix_ring", "MIX RING MOD", "Ring Mod", 0, 127, 0);
    INT(P_CUTOFF, "vcf_cutoff", "VCF CUTOFF", "Cutoff", 0, 127, 110);
    INT(P_RES, "vcf_res", "VCF RESONANCE", "Resonance", 0, 127, 0);
    INT(P_F_ENVAMT, "vcf_envamt", "VCF ENV AMOUNT", "Env Amt", -64, 63, 0);
    INT(P_F_VELO, "vcf_velo", "VCF VELOCITY", "Velocity", -64, 63, 0);
    INT(P_F_KEY, "vcf_key", "VCF KEYTRACK", "Keytrack", -64, 63, 32);
    CHO(P_F_MSRC, "vcf_msrc", "VCF MOD SOURCE", "Mod Src", SRCS, NMS, MS_OFF);
    CHO(P_F_MCTRL, "vcf_mctrl", "VCF MOD CONTROL", "Mod Ctrl", CTRLS, NMC, MC_MAX);
    INT(P_F_MAMT, "vcf_mamt", "VCF MOD AMOUNT", "Mod Amt", -64, 63, 0);
    CHO(P_DF_TYPE, "dfilter_type", "DIGITAL FILTER TYPE", "Type", DFTYPES, 4, DF_OFF);
    INT(P_DF_CUTOFF, "dfilter_cutoff", "DIGITAL FILTER CUTOFF", "D.Cutoff", 0, 127, 90);
    INT(P_DF_RES, "dfilter_res", "DIGITAL FILTER RESONANCE", "D.Reso", 0, 127, 20);
    CHO(P_DF_MSRC, "dfilter_msrc", "DIGITAL FILTER MOD SOURCE", "Mod Src", SRCS, NMS, MS_OFF);
    INT(P_DF_MAMT, "dfilter_mamt", "DIGITAL FILTER MOD AMOUNT", "Mod Amt", -64, 63, 0);
    INT(P_FE_DELAY, "vcfenv_delay", "VCF ENV DELAY", "Delay", 0, 127, 0);
    INT(P_FE_A, "vcfenv_a", "VCF ENV ATTACK", "Attack", 0, 127, 0);
    INT(P_FE_D, "vcfenv_d", "VCF ENV DECAY", "Decay", 0, 127, 60);
    INT(P_FE_S, "vcfenv_s", "VCF ENV SUSTAIN", "Sustain", 0, 127, 64);
    INT(P_FE_R, "vcfenv_r", "VCF ENV RELEASE", "Release", 0, 127, 40);
    INT(P_A_ENVAMT, "vca_envamt", "VCA ENV AMOUNT", "Env Amt", 0, 127, 127);
    INT(P_A_VELO, "vca_velo", "VCA VELOCITY", "Velocity", -64, 63, 20);
    INT(P_PAN, "vca_pan", "PANNING", "Pan", -64, 63, 0);
    CHO(P_PAN_MSRC, "vca_pan_msrc", "PAN MOD SOURCE", "Pan Src", SRCS, NMS, MS_OFF);
    INT(P_PAN_MAMT, "vca_pan_mamt", "PAN MOD AMOUNT", "Pan Amt", -64, 63, 0);
    INT(P_AE_A, "vcaenv_a", "VCA ENV ATTACK", "Attack", 0, 127, 0);
    INT(P_AE_D, "vcaenv_d", "VCA ENV DECAY", "Decay", 0, 127, 60);
    INT(P_AE_S, "vcaenv_s", "VCA ENV SUSTAIN", "Sustain", 0, 127, 127);
    INT(P_AE_R, "vcaenv_r", "VCA ENV RELEASE", "Release", 0, 127, 30);
    for (int k = 0; k < UM_NWENV; k++) {
        static const int DT[UM_NWENV] = { 40, 40, 40, 40, 40, 40, 40, 40 }, DL[UM_NWENV] = { 127, 96, 64, 64, 64, 64, 64, 0 };
        snprintf(a, sizeof a, "waveenv_t%d", k + 1); snprintf(b, sizeof b, "WAVE ENV TIME %d", k + 1);
        char d[16]; snprintf(d, sizeof d, "Time %d", k + 1);
        INT(P_WE_T1 + k, a, b, d, 0, 127, DT[k]);
        snprintf(a, sizeof a, "waveenv_l%d", k + 1); snprintf(b, sizeof b, "WAVE ENV LEVEL %d", k + 1); snprintf(d, sizeof d, "Level %d", k + 1);
        INT(P_WE_L1 + k, a, b, d, 0, 127, DL[k]);
    }
    CHO(P_WE_KEYOFF, "waveenv_keyoff", "WAVE ENV KEY OFF POINT", "Key Off", POINTS, UM_NWENV, 3);
    CHO(P_WE_LOOPSTART, "waveenv_loopstart", "WAVE ENV LOOP START", "Loop Start", POINTS, UM_NWENV, 0);
    CHO(P_WE_LOOP, "waveenv_loop", "WAVE ENV LOOP", "Loop", OFFON, 2, 0);
    for (int k = 0; k < UM_NFENV; k++) {
        static const int DT[UM_NFENV] = { 30, 50, 60, 50 }, DL[UM_NFENV] = { 63, 20, 0, 0 };
        char d[16];
        snprintf(a, sizeof a, "freeenv_t%d", k + 1); snprintf(b, sizeof b, "FREE ENV TIME %d", k + 1); snprintf(d, sizeof d, "Time %d", k + 1);
        INT(P_FR_T1 + k, a, b, d, 0, 127, DT[k]);
        snprintf(a, sizeof a, "freeenv_l%d", k + 1); snprintf(b, sizeof b, "FREE ENV LEVEL %d", k + 1); snprintf(d, sizeof d, "Level %d", k + 1);
        INT(P_FR_L1 + k, a, b, d, -64, 63, DL[k]);
    }
    CHO(P_FR_LOOP, "freeenv_loop", "FREE ENV LOOP", "Loop", FLOOPS, 3, FL_OFF);
    for (int l = 0; l < UM_NLFO; l++) {
        char d[16];
        snprintf(a, sizeof a, "lfo%d_rate", l + 1); snprintf(b, sizeof b, "LFO %d RATE", l + 1); INT(P_LFO(l, 0), a, b, "Rate", 0, 127, l ? 40 : 76);
        snprintf(a, sizeof a, "lfo%d_shape", l + 1); snprintf(b, sizeof b, "LFO %d SHAPE", l + 1); CHO(P_LFO(l, 1), a, b, "Shape", LSHAPES, NLS, l ? LS_TRI : LS_SINE);
        snprintf(a, sizeof a, "lfo%d_clock", l + 1); snprintf(b, sizeof b, "LFO %d CLOCK", l + 1); CHO(P_LFO(l, 2), a, b, "Clock", LCLOCKS, UM_NLCLK, 0);
        snprintf(a, sizeof a, "lfo%d_delay", l + 1); snprintf(b, sizeof b, "LFO %d DELAY", l + 1); snprintf(d, sizeof d, "Delay");
        INT(P_LFO(l, 3), a, b, d, 0, 127, 0);
        snprintf(a, sizeof a, "lfo%d_symm", l + 1); snprintf(b, sizeof b, "LFO %d SYMMETRY", l + 1); INT(P_LFO(l, 4), a, b, "Symm", -64, 63, 0);
        snprintf(a, sizeof a, "lfo%d_humanize", l + 1); snprintf(b, sizeof b, "LFO %d HUMANIZE", l + 1); INT(P_LFO(l, 5), a, b, "Humanize", 0, 127, 0);
        snprintf(a, sizeof a, "lfo%d_sync", l + 1); snprintf(b, sizeof b, "LFO %d SYNC", l + 1); CHO(P_LFO(l, 6), a, b, "Sync", OFFON, 2, 0);
    }
    CHO(P_PLAYMODE, "play_mode", "PLAY MODE", "Play Mode", PLAYM, 4, PM_POLY);
    INT(P_UNI_DETUNE, "unison_detune", "UNISON DETUNE", "Uni Detune", 0, 127, 24);
    INT(P_VCM, "vcm", "VCM", "VCM", 0, 127, 0);
    CHO(P_AR_MODE, "arp_mode", "ARP MODE", "Mode", AMODES, 4, AM_OFF);
    CHO(P_AR_SYNC, "arp_sync", "ARP CLOCK SOURCE", "Clock Src", ASYNCS, 2, AS_HOST);
    INT(P_AR_BPM, "arp_bpm", "ARP SPEED", "BPM", 40, 300, 120);
    CHO(P_AR_CLOCK, "arp_clock", "ARP CLOCK", "Clock", ACLOCKS, UM_NACLK, 12);
    CHO(P_AR_PATTERN, "arp_pattern", "ARP PATTERN", "Pattern", APATS, UM_NPATTERN, 0);
    CHO(P_AR_DIR, "arp_dir", "ARP DIRECTION", "Play Dir", ADIRS, NAD, AD_UP);
    INT(P_AR_RANGE, "arp_range", "ARP RANGE", "Range", 1, 4, 1);
    CHO(P_VOICES, "voices", "VOICES", "Voices", VOICES, 2, V_8);
    CHO(P_QUALITY, "quality", "QUALITY", "Quality", QUAL, NQ, Q_HIGH);
    INT(P_VOLUME, "volume", "MASTER VOLUME", "Volume", 0, 127, 100);
    INT(P_VLIMIT, "voice_limit", "VOICE LIMIT", "Limit", 1, UM_MAXVOICES, UM_MAXVOICES);
    built = 1;
}

const um_param_t *um_param_info(int p)
{
    build();
    if (p < 0 || p >= UM_NPARAM) return 0;
    return &table[p];
}
float um_param_min(int p) { const um_param_t *i = um_param_info(p); return i ? (float)i->min : 0.0f; }
float um_param_max(int p) { const um_param_t *i = um_param_info(p); return i ? (float)i->max : 1.0f; }
int um_param_find(const char *id)
{
    build();
    for (int p = 0; p < UM_NPARAM; p++) if (strcmp(table[p].id, id) == 0) return p;
    return -1;
}

/* an envelope's time in words (the engine's curve: see um.c) */
static void time_text(float k, char *out, int len)
{
    float s = 0.0015f * expf(k * 0.0835f);
    if (k <= 0) snprintf(out, (size_t)len, "0 ms");
    else if (s < 1.0f) snprintf(out, (size_t)len, "%d ms", (int)lroundf(s * 1000.0f));
    else snprintf(out, (size_t)len, "%.1f s", s);
}

void um_value_text(int p, float v, char *out, int len)
{
    const um_param_t *d = um_param_info(p);
    if (!d) { snprintf(out, (size_t)len, "?"); return; }
    int k = (int)lroundf(v);
    if (k < d->min) k = d->min;
    if (k > d->max) k = d->max;
    if (d->kind == PK_CHOICE) { snprintf(out, (size_t)len, "%s", d->choice[k]); return; }
    if (p == P_VLIMIT && k == UM_MAXVOICES) { snprintf(out, (size_t)len, "Off"); return; }
    for (int o = 0; o < 2; o++) {
        int B = P_OSC(o, 0);
        if (p == B + OP_WAVE) {
            if (k == 61) snprintf(out, (size_t)len, "Triangle");
            else if (k == 62) snprintf(out, (size_t)len, "Square");
            else if (k == 63) snprintf(out, (size_t)len, "Sawtooth");
            else snprintf(out, (size_t)len, "%d", k);
            return;
        }
        if (p == B + OP_PHASE) { if (k == 0) snprintf(out, (size_t)len, "Free"); else snprintf(out, (size_t)len, "%d deg", (int)lroundf((float)(k - 1) * 360.0f / 127.0f)); return; }
        if (p == B + OP_BEND) { snprintf(out, (size_t)len, "%d semis", k); return; }
        if (p == B + OP_OCT || p == B + OP_SEMI) { snprintf(out, (size_t)len, "%+d", k); return; }
    }
    if (p == P_FE_DELAY && k == 0) { snprintf(out, (size_t)len, "Off"); return; }
    if (p == P_FE_DELAY || p == P_FE_A || p == P_FE_D || p == P_FE_R || p == P_AE_A || p == P_AE_D || p == P_AE_R ||
        (p >= P_WE_T1 && p < P_WE_T1 + UM_NWENV) || (p >= P_FR_T1 && p < P_FR_T1 + UM_NFENV)) { time_text((float)k, out, len); return; }
    if (p == P_L1_RATE || p == P_L2_RATE) {
        float hz = 0.02f * powf(2500.0f, (float)k / 127.0f);
        if (hz < 1.0f) snprintf(out, (size_t)len, "%.2f Hz", hz); else snprintf(out, (size_t)len, "%.1f Hz", hz);
        return;
    }
    if (p == P_AR_BPM) { snprintf(out, (size_t)len, "%d BPM", k); return; }
    if (p == P_AR_RANGE) { snprintf(out, (size_t)len, "%d oct", k); return; }
    if (p == P_PAN) { if (k == 0) snprintf(out, (size_t)len, "Center"); else snprintf(out, (size_t)len, "%c%d", k < 0 ? 'L' : 'R', k < 0 ? -k : k); return; }
    if (p == P_L1_DELAY || p == P_L2_DELAY) { if (k == 0) { snprintf(out, (size_t)len, "Off"); return; } }
    if (d->min < 0) snprintf(out, (size_t)len, "%+d", k);
    else snprintf(out, (size_t)len, "%d", k);
}
