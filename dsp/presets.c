/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* The factory sounds: each INIT with what it changes, in the instrument's own units. The wavetables by family:
 * RESO 0-7, PULSE 8-15, SYNC 16-23, VOX 24-31, ORGAN 32-39, METAL 40-47, FM 48-55, PD 56-63, FOLD 64-71,
 * DIGITAL 72-79, STACK 80-87, COMB 88-95. Cutoff on the hardware's scale: 50 is C6 (1046.5 Hz). */
#include "presets.h"
#include "EnvReach.h"

#define E { -1, 0 }
#define O1(p) P_OSC(0, OP_##p)
#define O2(p) P_OSC(1, OP_##p)
#define W1(tbl, wave, env) { O1(WT), tbl }, { O1(WAVE), wave }, { O1(ENVAMT), env }
#define W2(tbl, wave, env) { O2(WT), tbl }, { O2(WAVE), wave }, { O2(ENVAMT), env }
#define FENV(a, d, s, r) { P_FE_A, a }, { P_FE_D, d }, { P_FE_S, s }, { P_FE_R, r }
#define AENV(a, d, s, r) { P_AE_A, a }, { P_AE_D, d }, { P_AE_S, s }, { P_AE_R, r }
/* the WAVE envelope: four points to the key off point (the rest falls back to level 4's place) */
#define WENV4(t1, l1, t2, l2, t3, l3, t4, l4) { P_WE_T1, t1 }, { P_WE_L1, l1 }, { P_WE_T1 + 1, t2 }, { P_WE_L1 + 1, l2 }, \
    { P_WE_T1 + 2, t3 }, { P_WE_L1 + 2, l3 }, { P_WE_T1 + 3, t4 }, { P_WE_L1 + 3, l4 }
#define WREL(t5, l5) { P_WE_T1 + 4, t5 }, { P_WE_L1 + 4, l5 }, { P_WE_T1 + 5, 0 }, { P_WE_L1 + 5, l5 }, \
    { P_WE_T1 + 6, 0 }, { P_WE_L1 + 6, l5 }, { P_WE_T1 + 7, 0 }, { P_WE_L1 + 7, l5 }
#define FREE(t1, l1, t2, l2, t3, l3, t4, l4) { P_FR_T1, t1 }, { P_FR_L1, l1 }, { P_FR_T1 + 1, t2 }, { P_FR_L1 + 1, l2 }, \
    { P_FR_T1 + 2, t3 }, { P_FR_L1 + 2, l3 }, { P_FR_T1 + 3, t4 }, { P_FR_L1 + 3, l4 }
#define MODERN { P_OSCMODE, MODE_MODERN }
#define VIB { O1(PM_SRC), MS_LFO1 }, { O1(PM_CTRL), MC_WHEEL }, { O1(PM_AMT), 10 }, { O2(PM_SRC), MS_LFO1 }, { O2(PM_CTRL), MC_WHEEL }, { O2(PM_AMT), 10 }
#define ARP(mode, clk, pat, dir, rng) { P_AR_MODE, mode }, { P_AR_CLOCK, clk }, { P_AR_PATTERN, pat }, { P_AR_DIR, dir }, { P_AR_RANGE, rng }

static const um_set_t S_INIT[] = { E };

/* -------------------------------------------------------------------- PADS --- */
static const um_set_t S_MWPAD[] = {   /* the classic: two stepped digital tables a hair apart, the wave envelope scanning slowly */
    W1(72, 4, 38), W2(73, 10, 30), { O2(DETUNE), 9 }, { P_MIX_O1, 78 }, { P_MIX_O2, 70 }, { P_CUTOFF, 62 }, { P_RES, 18 },
    { P_F_ENVAMT, 10 }, FENV(70, 80, 70, 70), AENV(64, 70, 120, 76), WENV4(90, 127, 90, 60, 100, 100, 80, 80), WREL(90, 30), VIB, E };
static const um_set_t S_GLASSCHOIR[] = {   /* vowels, the wave envelope looping between two of them */
    MODERN, W1(26, 0, 50), W2(28, 6, 44), { O2(OCT), 1 }, { O2(DETUNE), 6 }, { P_MIX_O1, 80 }, { P_MIX_O2, 56 }, { P_CUTOFF, 74 },
    FENV(60, 70, 90, 70), AENV(60, 60, 116, 80), WENV4(80, 127, 86, 40, 86, 110, 86, 40), { P_WE_KEYOFF, 3 }, { P_WE_LOOPSTART, 1 },
    { P_WE_LOOP, 1 }, WREL(80, 0), VIB, E };
static const um_set_t S_DAWN[] = {   /* a table that steps (DIGITAL 5), LFO 2 walking it */
    W1(76, 20, 0), W2(77, 12, 0), { O2(DETUNE), 12 }, { P_MIX_O1, 76 }, { P_MIX_O2, 66 }, { O1(WM_SRC), MS_LFO2 }, { O1(WM_AMT), 22 },
    { O2(WM_SRC), MS_LFO2 }, { O2(WM_AMT), -18 }, { P_L2_RATE, 30 }, { P_L2_SHAPE, LS_TRI }, { P_CUTOFF, 66 }, { P_RES, 24 },
    AENV(58, 70, 118, 74), FENV(60, 70, 80, 70), { P_F_ENVAMT, 8 }, VIB, E };
static const um_set_t S_STRINGS[] = {   /* harmonics stacking, a slow filter swell */
    MODERN, W1(80, 46, 0), W2(80, 52, 0), { O2(DETUNE), -10 }, { O1(DETUNE), 6 }, { P_MIX_O1, 74 }, { P_MIX_O2, 74 }, { P_CUTOFF, 40 },
    { P_F_ENVAMT, 22 }, FENV(70, 80, 60, 70), AENV(66, 60, 120, 74), { O1(WM_SRC), MS_LFO1 }, { O1(WM_AMT), 6 }, { P_L1_RATE, 54 }, VIB, E };
static const um_set_t S_FROZENCOMB[] = {   /* notches drifting through a saw, the free envelope looping */
    MODERN, W1(88, 10, 0), W2(90, 30, 0), { O2(OCT), -1 }, { O2(DETUNE), 4 }, { P_MIX_O1, 76 }, { P_MIX_O2, 60 },
    { O1(WM_SRC), MS_FREEENV }, { O1(WM_AMT), 40 }, { O2(WM_SRC), MS_FREEENV }, { O2(WM_AMT), -36 },
    FREE(90, 63, 96, -40, 90, 50, 80, 0), { P_FR_LOOP, FL_LOOP }, { P_CUTOFF, 70 }, AENV(74, 70, 118, 84), E };
static const um_set_t S_DRIFT[] = {   /* partials sliding up and down, very slowly */
    MODERN, W1(42, 0, 0), W2(46, 20, 0), { O2(DETUNE), 7 }, { P_MIX_O1, 70 }, { P_MIX_O2, 58 }, { O1(WM_SRC), MS_LFO2 }, { O1(WM_AMT), 40 },
    { O2(WM_SRC), MS_LFO1 }, { O2(WM_AMT), 30 }, { P_L1_RATE, 18 }, { P_L2_RATE, 12 }, { P_L1_SHAPE, LS_RANDOM }, { P_CUTOFF, 68 },
    AENV(80, 70, 120, 88), E };
static const um_set_t S_SLOWSCAN[] = {   /* the wave envelope crossing a whole PD table and back */
    W1(58, 0, 60), W2(61, 0, 58), { O2(DETUNE), 10 }, { P_MIX_O1, 72 }, { P_MIX_O2, 64 }, { P_CUTOFF, 64 }, { P_RES, 20 },
    WENV4(108, 127, 108, 0, 108, 127, 108, 0), { P_WE_KEYOFF, 3 }, { P_WE_LOOPSTART, 0 }, { P_WE_LOOP, 1 }, WREL(90, 0),
    AENV(70, 70, 120, 82), E };

/* -------------------------------------------------------------------- KEYS --- */
static const um_set_t S_WAVEPIANO[] = {   /* FM: bright at the strike, the wave envelope closing it */
    MODERN, W1(48, 0, 50), W2(49, 0, 30), { O2(DETUNE), 3 }, { P_MIX_O1, 80 }, { P_MIX_O2, 40 }, { O1(ENVVELO), 40 },
    WENV4(0, 70, 66, 10, 80, 0, 0, 0), { P_WE_KEYOFF, 2 }, WREL(40, 0), { P_CUTOFF, 78 }, AENV(0, 82, 0, 62), { P_A_VELO, 40 }, E };
static const um_set_t S_ORGAN[] = {   /* drawbars, the old way */
    W1(32, 10, 0), W2(33, 30, 0), { O2(OCT), 1 }, { P_MIX_O1, 76 }, { P_MIX_O2, 48 }, { P_CUTOFF, 90 }, AENV(0, 60, 127, 18),
    { P_A_VELO, 0 }, { O1(PM_SRC), MS_LFO1 }, { O1(PM_CTRL), MC_WHEEL }, { O1(PM_AMT), 14 }, { P_L1_RATE, 84 }, E };
static const um_set_t S_EPIANO[] = {   /* a tine: FM with a fast decaying index */
    MODERN, W1(49, 0, 40), W2(51, 0, 20), { O2(SEMI), 0 }, { O2(DETUNE), 4 }, { P_MIX_O1, 80 }, { P_MIX_O2, 30 }, { O1(ENVVELO), 50 },
    WENV4(0, 60, 54, 6, 60, 0, 0, 0), { P_WE_KEYOFF, 2 }, WREL(40, 0), { P_CUTOFF, 82 }, AENV(0, 86, 0, 60), { P_A_VELO, 40 },
    { P_PAN_MSRC, MS_LFO1 }, { P_PAN_MAMT, 24 }, { P_L1_RATE, 70 }, E };
static const um_set_t S_BELLS[] = {   /* clustered partials, a long ring */
    MODERN, W1(40, 30, -20), W2(44, 50, 0), { O2(OCT), 1 }, { O2(DETUNE), 9 }, { P_MIX_O1, 72 }, { P_MIX_O2, 50 },
    WENV4(0, 127, 80, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 }, WREL(60, 0), { P_CUTOFF, 86 }, AENV(0, 96, 0, 92), E };
static const um_set_t S_HARPSI[] = {   /* 8-bit pulses, plucked */
    W1(9, 10, 26), W2(14, 0, 0), { O2(OCT), 1 }, { P_MIX_O1, 76 }, { P_MIX_O2, 44 }, WENV4(0, 127, 50, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 },
    { P_CUTOFF, 54 }, { P_F_ENVAMT, 30 }, { P_F_KEY, 40 }, FENV(0, 58, 10, 50), AENV(0, 70, 0, 56), E };

/* -------------------------------------------------------------------- BASS --- */
static const um_set_t S_RESOBASS[] = {   /* the RESO table's peak sweeping down with the note, the ladder behind it */
    W1(1, 8, 44), W2(0, 4, 30), { O2(OCT), -1 }, { O1(OCT), -1 }, { O2(DETUNE), 5 }, { P_MIX_O1, 84 }, { P_MIX_O2, 74 },
    WENV4(0, 127, 44, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 }, WREL(20, 0), { P_CUTOFF, 18 }, { P_RES, 46 }, { P_F_ENVAMT, 34 },
    FENV(0, 56, 20, 40), AENV(0, 64, 110, 30), E };
static const um_set_t S_SYNCBASS[] = {   /* hard sync (MODERN), the slave's pitch on the VCF envelope */
    MODERN, { P_SYNC, 1 }, W1(0, 63, 0), W2(16, 63, 0), { O1(OCT), -1 }, { O2(OCT), -1 }, { O2(SEMI), 7 },
    { O2(PM_SRC), MS_VCFENV }, { O2(PM_CTRL), MC_MAX }, { O2(PM_AMT), 34 }, { P_MIX_O1, 30 }, { P_MIX_O2, 86 },
    { P_CUTOFF, 30 }, { P_RES, 28 }, { P_F_ENVAMT, 30 }, FENV(0, 58, 14, 40), AENV(0, 60, 116, 30), E };
static const um_set_t S_FOLDBASS[] = {   /* a wavefolder closing as the note dies */
    MODERN, W1(64, 30, 30), W2(64, 0, 0), { O1(OCT), -1 }, { O2(OCT), -2 }, { P_MIX_O1, 80 }, { P_MIX_O2, 60 },
    WENV4(0, 127, 52, 10, 0, 10, 0, 10), { P_WE_KEYOFF, 2 }, WREL(30, 0), { P_CUTOFF, 48 }, { P_RES, 20 }, { P_F_ENVAMT, 14 },
    FENV(0, 60, 40, 40), AENV(0, 60, 116, 30), E };
static const um_set_t S_SUBWAVE[] = {   /* a round sub under a touch of a stacked wave */
    MODERN, W1(80, 6, 0), W2(80, 0, 0), { O1(OCT), -1 }, { O2(OCT), -2 }, { P_MIX_O1, 64 }, { P_MIX_O2, 86 }, { P_CUTOFF, 36 },
    { P_F_ENVAMT, 18 }, FENV(0, 60, 30, 40), AENV(0, 60, 120, 28), { P_GLIDE, 1 }, { P_GLIDE_RATE, 30 }, { P_PLAYMODE, PM_LEGATO }, E };
static const um_set_t S_ASICGROWL[] = {   /* CLASSIC with the ASIC bug: both oscillators hot, the sum wrapping */
    { P_ASICBUG, 1 }, W1(2, 20, 24), W2(18, 10, 20), { O1(OCT), -1 }, { O2(OCT), -1 }, { O2(DETUNE), 14 }, { P_MIX_O1, 110 },
    { P_MIX_O2, 104 }, WENV4(0, 127, 60, 20, 0, 20, 0, 20), { P_WE_KEYOFF, 2 }, WREL(30, 0), { P_CUTOFF, 40 }, { P_RES, 30 },
    { P_F_ENVAMT, 20 }, FENV(0, 60, 40, 40), AENV(0, 60, 116, 30), { P_PLAYMODE, PM_LEGATO }, E };
static const um_set_t S_ACIDTABLE[] = {   /* a resonant pulse table, the arp's sixteenths, glide in between */
    W1(13, 6, 20), { O1(OCT), -1 }, { P_MIX_O1, 90 }, WENV4(0, 127, 40, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 }, { P_CUTOFF, 12 },
    { P_RES, 88 }, { P_F_ENVAMT, 40 }, { P_F_VELO, 30 }, FENV(0, 50, 4, 40), AENV(0, 60, 127, 26), { P_PLAYMODE, PM_LEGATO },
    { P_GLIDE, 1 }, { P_GLIDE_RATE, 34 }, E };

/* -------------------------------------------------------------------- LEADS --- */
static const um_set_t S_SYNCLEAD[] = {   /* the slave swept by the free envelope, vibrato on the wheel */
    MODERN, { P_SYNC, 1 }, W1(0, 63, 0), W2(0, 63, 0), { O2(SEMI), 12 }, { O2(PM_SRC), MS_FREEENV }, { O2(PM_CTRL), MC_MAX },
    { O2(PM_AMT), 40 }, FREE(30, 63, 70, 20, 80, 10, 60, 0), { P_MIX_O1, 40 }, { P_MIX_O2, 84 }, { P_CUTOFF, 70 }, { P_RES, 14 },
    AENV(4, 70, 116, 44), { O1(PM_SRC), MS_LFO1 }, { O1(PM_CTRL), MC_WHEEL }, { O1(PM_AMT), 12 }, { P_PLAYMODE, PM_LEGATO },
    { P_GLIDE, 1 }, { P_GLIDE_RATE, 24 }, E };
static const um_set_t S_VOXLEAD[] = {   /* a voice: LFO 1 on the vowel, delayed */
    MODERN, W1(25, 20, 0), W2(25, 26, 0), { O2(DETUNE), 8 }, { P_MIX_O1, 80 }, { P_MIX_O2, 64 }, { O1(WM_SRC), MS_LFO1 },
    { O1(WM_AMT), 16 }, { O2(WM_SRC), MS_LFO1 }, { O2(WM_AMT), 16 }, { P_L1_RATE, 66 }, { P_L1_DELAY, 70 }, { P_CUTOFF, 74 },
    AENV(10, 70, 116, 50), VIB, { P_PLAYMODE, PM_LEGATO }, { P_GLIDE, 1 }, { P_GLIDE_RATE, 30 }, E };
static const um_set_t S_RINGLEAD[] = {   /* ring modulation (MODERN): metal on a lead */
    MODERN, W1(0, 63, 0), W2(48, 20, 0), { O2(SEMI), 7 }, { O2(DETUNE), 3 }, { P_MIX_O1, 66 }, { P_MIX_O2, 20 }, { P_MIX_RING, 74 },
    { P_CUTOFF, 68 }, { P_RES, 20 }, { P_F_ENVAMT, 10 }, FENV(0, 70, 60, 50), AENV(2, 70, 112, 46), VIB, { P_PLAYMODE, PM_LEGATO }, E };
static const um_set_t S_MONOGLIDE[] = {   /* unison: every voice on the note, spread */
    W1(80, 40, 0), W2(80, 44, 0), { O2(DETUNE), 6 }, { P_MIX_O1, 70 }, { P_MIX_O2, 70 }, { P_CUTOFF, 52 }, { P_RES, 24 },
    { P_F_ENVAMT, 20 }, FENV(0, 70, 60, 50), AENV(0, 70, 120, 44), { P_PLAYMODE, PM_UNISON }, { P_UNI_DETUNE, 30 },
    { P_GLIDE, 1 }, { P_GLIDE_RATE, 40 }, VIB, E };
static const um_set_t S_SCREAM[] = {   /* 8-bit, the ASIC bug on a lead */
    { P_ASICBUG, 1 }, W1(20, 30, 20), W2(10, 20, 0), { O2(SEMI), 12 }, { P_MIX_O1, 104 }, { P_MIX_O2, 92 },
    WENV4(0, 127, 70, 40, 0, 40, 0, 40), { P_WE_KEYOFF, 2 }, WREL(30, 0), { P_CUTOFF, 62 }, { P_RES, 30 }, AENV(0, 70, 116, 40), VIB,
    { P_PLAYMODE, PM_LEGATO }, { P_GLIDE, 1 }, { P_GLIDE_RATE, 20 }, E };

/* -------------------------------------------------------------------- ARPS, PLUCKS --- */
static const um_set_t S_PLUCK[] = {   /* a digital pluck, the wave envelope's snap */
    MODERN, W1(75, 0, 50), W2(74, 0, 40), { O2(DETUNE), 8 }, { P_MIX_O1, 80 }, { P_MIX_O2, 60 }, WENV4(0, 127, 46, 0, 0, 0, 0, 0),
    { P_WE_KEYOFF, 1 }, WREL(30, 0), { P_CUTOFF, 48 }, { P_F_ENVAMT, 30 }, FENV(0, 54, 0, 50), AENV(0, 66, 0, 60), E };
static const um_set_t S_ARPSEQ[] = {   /* the arp: up two octaves, sixteenths, pattern 2 */
    W1(3, 10, 40), W2(5, 20, 20), { O2(DETUNE), 6 }, { P_MIX_O1, 80 }, { P_MIX_O2, 54 }, WENV4(0, 127, 44, 0, 0, 0, 0, 0),
    { P_WE_KEYOFF, 1 }, { P_CUTOFF, 34 }, { P_RES, 50 }, { P_F_ENVAMT, 30 }, FENV(0, 50, 0, 40), AENV(0, 56, 0, 44),
    ARP(AM_NORMAL, 12, 2, AD_UP, 2), E };
static const um_set_t S_CHORDARP[] = {   /* CHORD: the held keys at once, up the octaves */
    MODERN, W1(81, 30, 30), W2(83, 20, 20), { O2(DETUNE), 8 }, { P_MIX_O1, 70 }, { P_MIX_O2, 60 }, WENV4(0, 127, 40, 0, 0, 0, 0, 0),
    { P_WE_KEYOFF, 1 }, { P_CUTOFF, 52 }, { P_F_ENVAMT, 20 }, FENV(0, 50, 10, 40), AENV(0, 58, 0, 46), ARP(AM_NORMAL, 11, 3, AD_CHORD, 2), E };
static const um_set_t S_STEPTABLE[] = {   /* a stepping DIGITAL table under an arp in pattern 6 */
    W1(78, 0, 60), WENV4(0, 0, 54, 127, 0, 127, 0, 127), { P_WE_KEYOFF, 2 }, { P_MIX_O1, 84 }, { P_CUTOFF, 58 }, { P_RES, 30 },
    AENV(0, 60, 0, 40), ARP(AM_NORMAL, 12, 6, AD_ALTUP, 3), E };
static const um_set_t S_BERLIN[] = {   /* a sequencer bass in eighths, held: HOLD */
    W1(0, 0, 40), W2(16, 10, 0), { O1(OCT), -1 }, { O2(OCT), -1 }, { O2(DETUNE), 6 }, { P_MIX_O1, 84 }, { P_MIX_O2, 60 },
    WENV4(0, 127, 40, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 }, { P_CUTOFF, 18 }, { P_RES, 60 }, { P_F_ENVAMT, 36 }, FENV(0, 50, 0, 40),
    AENV(0, 54, 0, 40), ARP(AM_HOLD, 9, 0, AD_UP, 1), E };

/* -------------------------------------------------------------------- FX, DRUMS --- */
static const um_set_t S_LASER[] = {   /* the wave envelope and the pitch down together */
    MODERN, W1(17, 60, -60), { O1(OCT), 1 }, { O1(PM_SRC), MS_VCFENV }, { O1(PM_CTRL), MC_MAX }, { O1(PM_AMT), 50 }, { P_MIX_O1, 90 },
    WENV4(0, 127, 60, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 }, FENV(0, 66, 0, 60), { P_CUTOFF, 88 }, AENV(0, 70, 0, 60), E };
static const um_set_t S_NOISESTORM[] = {   /* noise through a resonant filter, LFOs moving it */
    { P_MIX_O1, 0 }, { P_MIX_NOISE, 96 }, { P_CUTOFF, 38 }, { P_RES, 96 }, { P_F_MSRC, MS_LFO1 }, { P_F_MAMT, 40 }, { P_L1_RATE, 30 },
    { P_L1_SHAPE, LS_RANDOM }, { P_PAN_MSRC, MS_LFO2 }, { P_PAN_MAMT, 50 }, { P_L2_RATE, 50 }, AENV(70, 70, 120, 80), E };
static const um_set_t S_METALHIT[] = {   /* a struck plate: METAL and ring modulation */
    MODERN, W1(45, 40, 0), W2(43, 30, 0), { O2(SEMI), 5 }, { O2(DETUNE), 20 }, { P_MIX_O1, 50 }, { P_MIX_O2, 40 }, { P_MIX_RING, 70 },
    { P_MIX_NOISE, 20 }, { P_CUTOFF, 82 }, AENV(0, 76, 0, 70), E };
static const um_set_t S_KICK[] = {   /* a sine falling two octaves */
    MODERN, W1(0, 61, 0), { O1(OCT), -2 }, { O1(PM_SRC), MS_VCFENV }, { O1(PM_CTRL), MC_MAX }, { O1(PM_AMT), 46 }, FENV(0, 40, 0, 40),
    { P_MIX_O1, 100 }, { P_CUTOFF, 78 }, AENV(0, 56, 0, 50), { P_A_VELO, 30 }, E };
static const um_set_t S_ZAP[] = {   /* an FM zap: the index and the pitch falling */
    MODERN, W1(52, 60, -60), WENV4(0, 127, 30, 0, 0, 0, 0, 0), { P_WE_KEYOFF, 1 }, { O1(PM_SRC), MS_WAVEENV }, { O1(PM_CTRL), MC_MAX },
    { O1(PM_AMT), 40 }, { P_MIX_O1, 90 }, { P_CUTOFF, 88 }, AENV(0, 50, 0, 40), E };
static const um_set_t S_TOYBOX[] = {   /* a music box in 8 bits: the classic square, a high bell */
    W1(0, 62, 0), W2(40, 20, 0), { O1(OCT), 1 }, { O2(OCT), 2 }, { P_MIX_O1, 64 }, { P_MIX_O2, 40 }, { P_CUTOFF, 78 },
    AENV(0, 74, 0, 70), E };

const um_preset_t UM_LEGACY[] = {
    { "INIT SOUND", "Init", S_INIT },
    { "WELLENSALAT PAD", "Pad", S_MWPAD },
    { "GLASS CHOIR", "Pad", S_GLASSCHOIR },
    { "DIGITAL DAWN", "Pad", S_DAWN },
    { "STACKED STRINGS", "Pad", S_STRINGS },
    { "FROZEN COMB", "Pad", S_FROZENCOMB },
    { "SPECTRAL DRIFT", "Pad", S_DRIFT },
    { "SLOW SCAN", "Pad", S_SLOWSCAN },
    { "WAVE PIANO", "Keys", S_WAVEPIANO },
    { "DRAWBAR ORGAN", "Keys", S_ORGAN },
    { "TINE PIANO", "Keys", S_EPIANO },
    { "BELL TOWER", "Keys", S_BELLS },
    { "8-BIT HARPSI", "Keys", S_HARPSI },
    { "RESO BASS", "Bass", S_RESOBASS },
    { "SYNC BASS", "Bass", S_SYNCBASS },
    { "FOLD BASS", "Bass", S_FOLDBASS },
    { "SUB WAVE", "Bass", S_SUBWAVE },
    { "ASIC GROWL", "Bass", S_ASICGROWL },
    { "ACID TABLE", "Bass", S_ACIDTABLE },
    { "SYNC LEAD", "Lead", S_SYNCLEAD },
    { "VOX LEAD", "Lead", S_VOXLEAD },
    { "RING LEAD", "Lead", S_RINGLEAD },
    { "UNISON GLIDE", "Lead", S_MONOGLIDE },
    { "8-BIT SCREAM", "Lead", S_SCREAM },
    { "DIGI PLUCK", "Arp", S_PLUCK },
    { "ARP SEQUENCE", "Arp", S_ARPSEQ },
    { "CHORD ARP", "Arp", S_CHORDARP },
    { "STEP TABLE", "Arp", S_STEPTABLE },
    { "BERLIN WAVES", "Arp", S_BERLIN },
    { "LASER SCAN", "FX", S_LASER },
    { "NOISE STORM", "FX", S_NOISESTORM },
    { "METAL HIT", "FX", S_METALHIT },
    { "WAVE KICK", "FX", S_KICK },
    { "FM ZAP", "FX", S_ZAP },
    { "TOY BOX", "FX", S_TOYBOX },
};
const int UM_NLEGACY = (int)(sizeof UM_LEGACY / sizeof UM_LEGACY[0]);

void um_legacy_values(int i, float *out)
{
    for (int p = 0; p < UM_NPARAM; p++) out[p] = (float)um_param_info(p)->def;
    if (i < 0 || i >= UM_NLEGACY) return;
    for (const um_set_t *s = UM_LEGACY[i].set; s->p >= 0; s++) out[s->p] = s->v;
    /* (made with the envelope's shorter reach: the same sound on the longer one) */
    out[P_F_ENVAMT] = swtd_reach_upgrade(&ENV_REACH, out[P_F_ENVAMT]);
}

/* the factory: the INIT PATCH and three SIGNATURE sounds to learn from (WELLENSALAT PAD pad, WAVE PIANO poly, RESO BASS bass) -
 * the rest is the player's to make. LEGACY (UM_LEGACY): the old bank, kept as their own programs for players who had it
 * (written once to a Legacy folder), for the MPC and the tests. */
const um_preset_t UM_PRESETS[] = {
    { "INIT PATCH", "Init", S_INIT },
    { "WELLENSALAT PAD", "SIGNATURE", S_MWPAD },
    { "WAVE PIANO", "SIGNATURE", S_WAVEPIANO },
    { "RESO BASS", "SIGNATURE", S_RESOBASS },
};
const int UM_NPRESETS = 4;
static const int UM_PICK[4] = {0, 1, 8, 13};
void um_preset_values(int i, float *out)
{
    um_legacy_values(UM_PICK[i < 0 || i >= 4 ? 0 : i], out);
}
