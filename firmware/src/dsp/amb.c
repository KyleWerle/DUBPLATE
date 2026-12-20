/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument (amb.h). One compilation unit, -O2. */
#include "amb.h"
#include "fastmath.h"

#ifdef EN_HOST
#define EN_POOL
#define EN_HOT
#define EN_HOT_CALL(fn) fn
#else
#define EN_POOL __attribute__((section(".pool")))
/* Hot render code runs from RAM (.ram_hot, copied there at boot): from the flash a big loop is fetched cold through the cache every
 * chunk. A pi32v2 call cannot reach between RAM and the flash, so a hot function makes no calls (tools/build.py checks) and is called
 * through a pointer. */
#define EN_HOT __attribute__((section(".ram_hot"), noinline))
static inline void *en_far(void *p) { void *volatile q = p; return q; }
#define EN_HOT_CALL(fn) ((__typeof__(&fn))en_far((void *)&fn))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")
#define EN_INL static inline __attribute__((always_inline))   /* a helper of hot code (EN_HOT): it makes no call of its own */

const char *const EN_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
const char *const EN_MODE_NAME[EN_NMODES] = {"Ionian", "Dorian", "Phrygian", "Lydian", "Mixolyd.", "Aeolian",
                                             "Pent maj", "Pent min", "Locrian", "Harm min", "Phryg dom", "Dbl harm", "Wholetone", "Blues min",
                                             "Hung min", "Neapol. m", "Dim W-H", "Persian",
                                             "Just maj", "Just min", "Septimal", "Rast", "Bayati", "Slendro", "Pelog"};
#define B(a, b, c, d, e, f, g) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d) | 1u << (e) | 1u << (f) | 1u << (g))
const uint16_t EN_MODE_POOL[EN_NMODES] = {
    B(0, 2, 4, 5, 7, 9, 11), B(0, 2, 3, 5, 7, 9, 10), B(0, 1, 3, 5, 7, 8, 10), B(0, 2, 4, 6, 7, 9, 11),
    B(0, 2, 4, 5, 7, 9, 10), B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 4, 7, 9, 9, 9),  B(0, 3, 5, 7, 10, 10, 10),
    /* DARK-1: Locrian (b2 b5: the unstable one), harmonic minor, Phrygian dominant, double harmonic (the "Arabic" scale), whole tone, minor blues */
    B(0, 1, 3, 5, 6, 8, 10), B(0, 2, 3, 5, 7, 8, 11), B(0, 1, 4, 5, 7, 8, 10), B(0, 1, 4, 5, 7, 8, 11),
    B(0, 2, 4, 6, 8, 10, 10), B(0, 3, 5, 6, 7, 10, 10),
    /* 1.0.2: Hungarian minor, Neapolitan minor, diminished whole-half (eight notes), Persian */
    B(0, 2, 3, 6, 7, 8, 11), B(0, 1, 3, 5, 7, 8, 11), B(0, 2, 3, 5, 6, 8, 9) | 1u << 11, B(0, 1, 4, 5, 6, 8, 11),
    /* the microtonal scales, each on the twelve-tone mode it is played as (a neutral note on the side it is written on) */
    B(0, 2, 4, 5, 7, 9, 11), B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 4, 5, 7, 9, 11),
    B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 5, 7, 10, 10, 10), B(0, 1, 3, 5, 7, 8, 10)};
#undef B
/* the microtonal scales' tuning: cents off the twelve-tone note, by pitch class from the root. The notes out of the scale
 * are tuned too, for the keys and the passing notes: in the just scales to the nearest ratio of their limit */
static const float MODE_CENTS[EN_NMODES - MODE_JUST_MAJ][12] = {
    {0, 11.73f, 3.91f, 15.64f, -13.69f, -1.96f, -9.78f, 1.96f, 13.69f, -15.64f, 17.60f, -11.73f},       /* 1 9/8 5/4 4/3 3/2 5/3 15/8 */
    {0, 11.73f, 3.91f, 15.64f, -13.69f, -1.96f, -9.78f, 1.96f, 13.69f, -15.64f, 17.60f, -11.73f},       /* 1 9/8 6/5 4/3 3/2 8/5 9/5 */
    {0, 19.44f, 31.17f, -33.13f, 35.08f, -1.96f, -17.49f, 1.96f, -35.08f, 33.13f, -31.17f, -11.73f},    /* 1 8/7 7/6 4/3 3/2 14/9 7/4 */
    {0, 0, 0, 0, -50.0f, 0, 0, 0, 0, 0, 0, -50.0f},                  /* 0 200 350 500 700 900 1050 */
    {0, 0, -50.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0},                       /* 0 150 300 500 700 800 1000 */
    {0, 0, 40.0f, 0, 0, -20.0f, 0, 20.0f, 0, 0, -40.0f, 0},          /* 0 240 480 720 960 */
    {0, 20.0f, 0, -30.0f, 0, 40.0f, 0, -30.0f, -15.0f, 0, -50.0f, 0}};   /* 0 120 270 540 670 785 950 */
const char *const EN_LANE_NAME[EN_NLANE] = {"Kick", "Snare", "Clap", "Hat", "Open hat", "Perc"};

static const en_param_t PARAMS[P_NPARAMS] = {
    [P_PAD] = {"Pad", 0, 100, 45},          [P_ACID] = {"Lead", 0, 100, 55},       [P_BASS] = {"Bass", 0, 100, 65},
    [P_PULSE] = {"Drums", 0, 100, 75},      [P_NOISE] = {"Vinyl", 0, 100, 20},
    [P_TEMPO] = {"Tempo", 56, 190, 128},   [P_EVOLVE] = {"Evolve", 0, 100, 40},   [P_MOTION] = {"Motion", 0, 100, 60},
    [P_DRIFT] = {"Drift", 0, 100, 60},
    [P_BRIGHT] = {"Bright", 0, 100, 35},    [P_PADTONE] = {"Sound", 0, EN_NSOUND - 1, 1},     [P_DETUNE] = {"Detune", 0, 100, 30},
    [P_PE_ATK] = {"Attack", 0, 100, 45},    [P_PE_HOLD] = {"Hold", 0, 100, 35},    [P_PE_REL] = {"Release", 0, 100, 55},
    [P_PE_REST] = {"Rest", 0, 100, 20},
    [P_PL_RATE] = {"Rate", 0, 7, 4},        [P_PL_DEPTH] = {"Depth", 0, 100, 25},  [P_PL_SHAPE] = {"Shape", 0, 5, 0},
    [P_PL_DEST] = {"Target", 0, 3, 0},
    [P_NZ_COLOR] = {"Wear", 0, 7, 1},     [P_AC_EVERY] = {"Every", 0, 7, 0},    [P_NZ_PUMP] = {"Pump", 0, 100, 60},
    [P_BASSOCT] = {"Octave", -3, 3, 0},     [P_DR_CUT] = {"Cutoff", 0, 100, 45},   [P_DR_RES] = {"Reso", 0, 100, 45},
    [P_DE_TRIG] = {"Trigger", 0, 5, 0},     [P_DE_ATK] = {"Attack", 0, 100, 25},   [P_DE_DEC] = {"Decay", 0, 100, 55},
    [P_DE_AMT] = {"Amount", 0, 100, 35},
    [P_DL_RATE] = {"Rate", 0, 7, 6},        [P_DL_DEPTH] = {"Depth", 0, 100, 55},  [P_DL_SHAPE] = {"Shape", 0, 5, 0},
    [P_DL_DEST] = {"Target", 0, 3, 0},
    [P_AC_CUT] = {"Cutoff", 0, 100, 35},    [P_AC_RES] = {"Reso", 0, 100, 70},     [P_AC_ENV] = {"Env mod", 0, 100, 55},
    [P_AC_DEC] = {"Decay", 0, 100, 40},     [P_AC_ACC] = {"Accent", 0, 100, 50},   [P_AC_SLIDE] = {"Slide", 0, 100, 30},
    [P_AC_WAVE] = {"Sound", 0, EN_NACID - 1, 0},
    [P_AC_DENS] = {"Density", 0, 100, 60},  [P_AC_LEN] = {"Length", 1, 16, 16},    [P_AC_RANGE] = {"Range", 1, 3, 1},
    [P_AC_MUT] = {"Mutate", 0, 100, 25},    [P_AC_OCT] = {"Lead oct", -3, 3, 0},
    [P_DRIVE] = {"Drive", 0, 100, 40},      [P_SWING] = {"Swing", 0, 100, 0},      [P_PATTERN] = {"Pattern", 0, EN_NPAT - 1, 0},
    [P_LANE_LVL(0)] = {"Level", 0, 100, 85}, [P_LANE_TUNE(0)] = {"Tune", -50, 50, 0}, [P_LANE_DEC(0)] = {"Decay", 0, 100, 50},
    [P_LANE_LVL(1)] = {"Level", 0, 100, 60}, [P_LANE_TUNE(1)] = {"Tune", -50, 50, 0}, [P_LANE_DEC(1)] = {"Decay", 0, 100, 45},
    [P_LANE_LVL(2)] = {"Level", 0, 100, 65}, [P_LANE_TUNE(2)] = {"Tune", -50, 50, 0}, [P_LANE_DEC(2)] = {"Decay", 0, 100, 45},
    [P_LANE_LVL(3)] = {"Level", 0, 100, 55}, [P_LANE_TUNE(3)] = {"Tune", -50, 50, 0}, [P_LANE_DEC(3)] = {"Decay", 0, 100, 35},
    [P_LANE_LVL(4)] = {"Level", 0, 100, 50}, [P_LANE_TUNE(4)] = {"Tune", -50, 50, 0}, [P_LANE_DEC(4)] = {"Decay", 0, 100, 50},
    [P_LANE_LVL(5)] = {"Level", 0, 100, 50}, [P_LANE_TUNE(5)] = {"Tune", -50, 50, 0}, [P_LANE_DEC(5)] = {"Decay", 0, 100, 40},
    [P_ECHO] = {"Echo", 0, 100, 45},        [P_ETIME] = {"Echo time", 0, 5, 1},    [P_REVERB] = {"Reverb", 0, 100, 40},
    [P_SIZE] = {"Size", 0, 100, 70},
    [P_ROOT] = {"Root", 0, 11, 9},          [P_MODE] = {"Mode", 0, EN_NMODES - 1, 5}, [P_TUNE] = {"Tune", -50, 50, 0},
    [P_MIDI] = {"MIDI out", 0, 1, 1},       [P_THEME] = {"Theme", 0, EN_NTHEME - 1, 0},
    [P_STYLE] = {"Sync", 0, 1, 0},            /* the acid answer's sync, P_AC_CHANCE: 0 the bar, 1 the loop (the oldest banks keep their style here) */
    [P_LINKS] = {"Links", 0, 1, 1},         [P_LK_KICK] = {"Kick", 0, 100, 0},     [P_LK_SNARE] = {"Snare", 0, 100, 0},
    [P_LK_HAT] = {"Hats", 0, 100, 0},       [P_LK_PERC] = {"Perc", 0, 1, 0},
    [P_OCT] = {"Song oct", -3, 3, 0},       [P_PAD_OCT] = {"Pad oct", -3, 3, 0},
    [P_DR_INST] = {"Sound", 0, EN_NSOUND - 1, 0},
    [P_KIT_KICK] = {"Kick", 0, EN_NKIT - 1, 0}, [P_KIT_SNARE] = {"Snare", 0, EN_NKIT - 1, 0},
    [P_KIT_HAT] = {"Hats", 0, EN_NKIT - 1, 0},  [P_KIT_PERC] = {"Perc", 0, EN_NKIT - 1, 0},
    [P_DR_GEN] = {"Generated", 0, 100, 0},       [P_BLANK] = {"Composer", 0, 1, 0},[P_FREE_3] = {"Free 3", 0, 1, 0},
    [P_CHORD] = {"Chord", 0, EN_NCHORD - 1, 0}, [P_VOICING] = {"Voicing", 0, 1, 0},
    [P_DD_CHANGE] = {"Change", 0, 2, 0}, [P_DD_EVERY] = {"Every", 0, 5, 2}, [P_DD_POOL] = {"Pool", 2, EN_NPAT, 4},
    [P_DD_MUTATE] = {"Mutate", 0, 2, 0},
    [P_CM_LVL] = {"Pluck", 0, 100, 30},     [P_CM_SND] = {"Sound", 0, EN_NCMSND - 1, 1}, [P_CM_DENS] = {"Density", 0, 100, 45},
    [P_CM_OCT] = {"Pluck oct", -2, 2, 0},   [P_CM_DEC] = {"Decay", 0, 100, 45},          [P_CM_STYLE] = {"Style", 0, EN_NCMSTYLE - 1, 0},
    [P_CM_RATE] = {"Rate", 0, 4, 2},        [P_CM_RANGE] = {"Range", 1, 4, 2},
    [P_PROB] = {"Prob", 0, 100, 100},     [P_PROB1] = {"Prob", 0, 100, 100},   [P_PROB2] = {"Prob", 0, 100, 100},
    [P_PROB3] = {"Prob", 0, 100, 100},    [P_PROB4] = {"Prob", 0, 100, 100},   [P_PROB5] = {"Prob", 0, 100, 100},
    [P_PAN] = {"Pan", 0, 100, 50},          [P_PAN1] = {"Pan", 0, 100, 50},        [P_PAN2] = {"Pan", 0, 100, 50},       [P_PAN3] = {"Pan", 0, 100, 50},
    [P_PAN4] = {"Pan", 0, 100, 50},         [P_SEND] = {"Send", 0, 100, 50},       [P_SEND1] = {"Send", 0, 100, 50},     [P_SEND2] = {"Send", 0, 100, 50},
    [P_SEND3] = {"Send", 0, 100, 50},       [P_SEND4] = {"Send", 0, 100, 50},
    [P_FREE_4] = {"Free 4", 0, 1, 0},
    [P_RV_TYPE] = {"Type", 0, 2, 0},       [P_RV_DAMP] = {"Damping", 0, 100, 47}, [P_RV_PRE] = {"Predelay", 0, 100, 100}, [P_RV_X] = {"Amount", 0, 100, 30},
    [P_PL_CHO] = {"Chorus", 0, 100, 0},
    [P_MC_RATIO] = {"Ratio", 0, 6, 1},     [P_MC_THR] = {"Thresh", 0, 100, 60}, [P_MC_MAKE] = {"Make-up", 0, 100, 10}, [P_ML_CEIL] = {"Ceiling", 0, 100, 100},
    [P_LLEN] = {"Length", 1, 16, 16},      [P_LLEN1] = {"Length", 1, 16, 16},   [P_LLEN2] = {"Length", 1, 16, 16},
    [P_LLEN3] = {"Length", 1, 16, 16},     [P_LLEN4] = {"Length", 1, 16, 16},   [P_LLEN5] = {"Length", 1, 16, 16},
    [P_DENS] = {"Density", 0, 100, 50},    [P_DENS1] = {"Density", 0, 100, 50}, [P_DENS2] = {"Density", 0, 100, 50},
    [P_DENS3] = {"Density", 0, 100, 50},   [P_DENS4] = {"Density", 0, 100, 50}, [P_DENS5] = {"Density", 0, 100, 50},
    [P_LSRC] = {"Source", 0, 6, 0},        [P_LSRC1] = {"Source", 0, 6, 0},     [P_LSRC2] = {"Source", 0, 6, 0},
    [P_LSRC3] = {"Source", 0, 6, 0},       [P_LSRC4] = {"Source", 0, 6, 0},     [P_LSRC5] = {"Source", 0, 6, 0},
    [P_CH_LOOP] = {"Loop", 0, 6, 0},
    [P_AC_RESP] = {"Answer", 0, 44, 0},
    [P_CM_VU] = {"Deja vu", 0, 100, 0},   [P_CM_LOOP] = {"Loop", 0, 4, 2},       [P_CM_LEAP] = {"Leaps", 0, 100, 0},   [P_AC_CHG] = {"Mutates", 0, 3, 0},
    [P_CM_MOTIF] = {"Motif", 0, 100, 60},   [P_CM_LOCK] = {"Frozen", 0, 1, 0},
    [P_PAD_COMP] = {"Comp", 0, 8, 0},     [P_GHOST] = {"Ghosts", 0, 100, 0},   [P_ACCENT] = {"Accents", 0, 100, 50}, [P_HUMAN] = {"Humanize", 0, 100, 0},
    [P_CHAIN] = {"Chain", 0, 9, 0},         [P_SLICE] = {"Slice", 0, 9, 0},       [P_TIME] = {"Time", 0, 2, 0},
    [P_COND] = {"Cond", 0, 7, 0},           [P_COND1] = {"Cond", 0, 7, 0},        [P_COND2] = {"Cond", 0, 7, 0},          [P_COND3] = {"Cond", 0, 7, 0},
    [P_COND4] = {"Cond", 0, 7, 0},          [P_COND5] = {"Cond", 0, 7, 0},
    [P_AC_LOCK] = {"Frozen", 0, 1, 0},
    [P_BL_MODE] = {"Mode", 0, 15, 0},       [P_BL_LEN] = {"Length", 0, 100, 50},  [P_BL_MOVE] = {"Move", 0, 100, 30},  [P_BL_GLIDE] = {"Glide", 0, 100, 0},
};
const en_param_t *en_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }
int en_par_global(int p) { return p == P_TUNE || p == P_MIDI || p == P_THEME || p == P_BLANK; }
int en_par_sticky(int p) { return en_par_global(p); }

volatile uint16_t en_pats[EN_NPAT][EN_NLANE];
volatile uint8_t en_mod[EN_NLANE][16];          /* a piece's step tricks, a byte a lane step: ratchet (bits 0-2), push (3-5), level (6-7); 0: none (the UI edits) */

#define EN_NBLFIG 9                             /* the bass line's figures by name (modes 7 ..; the table BL_FIG is with the bass line) */
static const char *const BL_FIG_NAME[EN_NBLFIG] = {"Octaves", "Two-step", "One-drop", "Log drum", "Skippy", "Funk", "Big beat", "Dub", "Gallop"};

/* the pieces: each the defaults above with a few changed (a parameter, its value; -1 ends), its own
 * kit's sound (the lanes) among them. Numbered on the screen; the names are for reading here. */
#define LV(l) P_LANE_LVL(l)
#define TU(l) P_LANE_TUNE(l)
#define DE(l) P_LANE_DEC(l)
/* ===================================================================================================================
 * The factory pieces. Every genre name, recipe, drum pattern and per-genre engine table is in dk_styles.h, generated from
 * presets/styles/<style>.toml; dark_presets.h holds their types (one source for the firmware, the host simulator and the browser).
 * A piece is its genre's base list plus its row, nothing else.
 * =================================================================================================================== */
#include "dark_presets.h"
#if DK_NGENRE != EN_NGENRE || DK_NPIECE != EN_NPIECES
#error "dk_styles.h must define exactly EN_NGENRE genres of EN_NPIECES pieces"
#endif
static const int16_t DKB_0[] = {DK_B_HEAVY, -1}, DKB_1[] = {DK_B_MINIMAL, -1}, DKB_2[] = {DK_B_GHOST, -1}, DKB_3[] = {DK_B_FOOTWORK, -1},
    DKB_4[] = {DK_B_BATTLE, -1}, DKB_5[] = {DK_B_DRILL, -1}, DKB_6[] = {DK_B_ATMOS, -1}, DKB_7[] = {DK_B_GRIME, -1},
    DKB_8[] = {DK_B_DAYBREAK, -1}, DKB_9[] = {DK_B_ROOTS, -1}, DKB_10[] = {DK_B_UPDRAFT, -1}, DKB_11[] = {DK_B_TRACE, -1};
static const int16_t *const DK_BASE[] = {DKB_0, DKB_1, DKB_2, DKB_3, DKB_4, DKB_5, DKB_6, DKB_7, DKB_8, DKB_9, DKB_10, DKB_11};
STYLE_ROWS(DK_BASE);
static const int16_t DK_PSET[] = DK_PIECE_SET_LIST;             /* the pieces' own settings (piece.set), each piece's pairs ended by -1 */
static const uint16_t DK_PSET_AT[][DK_NPIECE] = DK_PIECE_SET_TABLE;   /* each piece's first pair in DK_PSET (0: none) */
STYLE_ROWS(DK_PSET_AT);
static const dk_pat_t DK_PATS[] = DK_PAT_TABLE;
STYLE_ROWS(DK_PATS);
#undef LV
#undef TU
#undef DE

const char *en_piece_name(int i) { static char b[4]; b[0] = DK_PIECE_LETTER[0]; b[1] = (char)('0' + (i + 1) / 10); b[2] = (char)('0' + (i + 1) % 10); b[3] = 0; return b; }
const char *en_genre_name(int g) { return DK_GENRE_NAME[(unsigned)g < EN_NGENRE ? g : 0]; }
static const uint8_t STYLE_ORDER[] = DK_STYLE_ORDER_TABLE;
STYLE_ROWS(STYLE_ORDER);
int en_style_at(int pos) { return STYLE_ORDER[((pos % EN_NGENRE) + EN_NGENRE) % EN_NGENRE]; }   /* the style at a place in the knob's order (wrapping) */
int en_style_pos(int g)                          /* a style's place in the knob's order */
{
    int i;
    for (i = 0; i < EN_NGENRE; i++)
        if (STYLE_ORDER[i] == g)
            return i;
    return 0;
}
static const uint8_t PLUCK_POOL[][DK_NPOOL] = DK_PLUCK_POOL_TABLE;
STYLE_ROWS(PLUCK_POOL);
static const uint8_t PAD_POOL[][DK_NPOOL] = DK_PAD_POOL_TABLE;
STYLE_ROWS(PAD_POOL);
static const uint8_t BASS_POOL[][DK_NPOOL] = DK_BASS_POOL_TABLE;
STYLE_ROWS(BASS_POOL);
static const uint8_t PERC_POOL[][DK_NPOOL] = DK_PERC_POOL_TABLE;
STYLE_ROWS(PERC_POOL);
static const uint8_t HAT_POOL[][DK_NPOOL] = DK_HAT_POOL_TABLE;
STYLE_ROWS(HAT_POOL);
static const uint8_t SNARE_POOL[][DK_NPOOL] = DK_SNARE_POOL_TABLE;
STYLE_ROWS(SNARE_POOL);
static const uint8_t KICK_POOL[][DK_NPOOL] = DK_KICK_POOL_TABLE;
STYLE_ROWS(KICK_POOL);
static const uint8_t ACID_POOL[][DK_NPOOL] = DK_ACID_POOL_TABLE;
STYLE_ROWS(ACID_POOL);
static const uint8_t POOL_KIN[][EN_NGENRE - 1] = DK_POOL_KIN_TABLE;
STYLE_ROWS(POOL_KIN);
static const uint64_t BASS_NEVER[] = DK_BASS_NEVER_TABLE;
STYLE_ROWS(BASS_NEVER);
int en_sound_pool(int p, int g, int k)          /* the style's own picks, then its kin's (DK_POOL_KIN_TABLE), up to DK_NPOOL */
{
    const uint8_t (*pool)[DK_NPOOL] = p == P_CM_SND ? PLUCK_POOL : p == P_PADTONE ? PAD_POOL : p == P_DR_INST ? BASS_POOL :
                                      p == P_KIT_PERC ? PERC_POOL : p == P_KIT_HAT ? HAT_POOL : p == P_KIT_SNARE ? SNARE_POOL :
                                      p == P_KIT_KICK ? KICK_POOL : p == P_AC_WAVE ? ACID_POOL : 0;
    uint64_t seen;                              /* (every sound number is under 64); a style's never-list counts as seen */
    int n = 0, i, j;
    if (!pool || (unsigned)g >= EN_NGENRE || (unsigned)k >= DK_NPOOL)
        return -1;
    seen = p == P_DR_INST ? BASS_NEVER[g] : 0u;
    for (j = 0; j < DK_NPOOL && pool[g][j] != 255; j++, n++) {
        if (n == k)
            return pool[g][j];
        seen |= 1ull << (pool[g][j] & 63);
    }
    for (i = 0; i < EN_NGENRE - 1 && POOL_KIN[g][i] != 255; i++)
        for (j = 0; j < DK_NPOOL && pool[POOL_KIN[g][i]][j] != 255; j++) {
            const int v = pool[POOL_KIN[g][i]][j] & ~EN_POOL_RARE;
            if (seen >> v & 1u)
                continue;
            seen |= 1ull << v;
            if (n == k)
                return v | EN_POOL_RARE;
            if (++n >= DK_NPOOL)
                return -1;
        }
    return -1;
}
const char *en_piece_name_g(int g, int i)         /* "T01" .. "X10": the genre's letter and the piece's number (the screen shows 4 characters) */
{
    static char b[EN_NGENRE][10][4];
    g = (unsigned)g < EN_NGENRE ? g : 0;
    i = (unsigned)i < EN_NPIECES ? i : 0;
    b[g][i][0] = DK_PIECE_LETTER[g];
    b[g][i][1] = (char)('0' + (i + 1) / 10);
    b[g][i][2] = (char)('0' + (i + 1) % 10);
    b[g][i][3] = 0;
    return b[g][i];
}
const char *en_piece_title_g(int g, int i)
{
    static const char *const T[][EN_NPIECES] = DK_PIECE_TITLE_TABLE;
    STYLE_ROWS(T);
    return T[(unsigned)g < EN_NGENRE ? g : 0][(unsigned)i < EN_NPIECES ? i : 0];
}
int en_genre_fx(int g, uint8_t out[12])
{
    static const uint8_t T[][12] = DK_FX_TABLE;
    STYLE_ROWS(T);
    static const uint8_t L[] = DK_FX_LOCK_TABLE;
    STYLE_ROWS(L);
    int i;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    for (i = 0; i < 12; i++)
        out[i] = T[g][i];
    return L[g];
}
/* FLIP's and CHANGE's ranges in a style (dark_presets.h): 1 and the range when p roams there */
static const uint16_t ROAM_KNOB[] = DK_ROAM_KNOBS;
static const dk_roam_t ROAM[][sizeof ROAM_KNOB / sizeof ROAM_KNOB[0]] = DK_ROAM_TABLE;
STYLE_ROWS(ROAM);
static const dk_roam_t TEMPO_BAND[] = DK_TEMPO_TABLE;
STYLE_ROWS(TEMPO_BAND);
static const uint8_t LANE_ROAM[] = DK_LANE_ROAM;
STYLE_ROWS(LANE_ROAM);
int en_roam(int g, int p, int *lo, int *hi)
{
    int k;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    if (p == P_TEMPO) {
        *lo = TEMPO_BAND[g].lo, *hi = TEMPO_BAND[g].hi;
        return 1;
    }
    if (p >= P_DENS && p < P_DENS + EN_NLANE) {
        *lo = 25, *hi = 75;
        return LANE_ROAM[g] >> (p - P_DENS) & 1u;
    }
    for (k = 0; k < (int)(sizeof ROAM_KNOB / sizeof ROAM_KNOB[0]); k++)
        if (ROAM_KNOB[k] == p) {
            *lo = ROAM[g][k].lo, *hi = ROAM[g][k].hi;
            return *lo < *hi;
        }
    return 0;
}
int en_roam_set(int g, int p)
{
    static const uint32_t AC_LEN_SET[] = DK_AC_LEN_TABLE;
    STYLE_ROWS(AC_LEN_SET);
    static const uint8_t ETIME_SET[] = DK_ETIME_TABLE;
    STYLE_ROWS(ETIME_SET);
    static const uint8_t RV_TYPE_SET[] = DK_RV_TYPE_TABLE;
    STYLE_ROWS(RV_TYPE_SET);
    g = (unsigned)g < EN_NGENRE ? g : 0;
    return p == P_AC_LEN ? (int)AC_LEN_SET[g] : p == P_ETIME ? ETIME_SET[g] : p == P_RV_TYPE ? RV_TYPE_SET[g] : p == P_DENS ? LANE_ROAM[g] : 0;
}
static const uint8_t PLUCK_RATE[] = DK_PLUCK_RATE_TABLE;   /* the pluck's rate by genre: 1/4 (0), 3/16 (1), 1/8 (2), 1/16 (3), 1/2 (4) */
STYLE_ROWS(PLUCK_RATE);
static const dk_pharm_t PIECE_HARM[][DK_NPIECE] = DK_PIECE_HARM_TABLE;   /* a piece's harmonic pace, bass register, wobble and pluck rate, where it sets its own */
STYLE_ROWS(PIECE_HARM);

/* A recipe: the engine's defaults, the genre's base list, the piece's row, then the piece's own settings.  Nothing else touches a factory
 * piece. */
void en_piece_g(int g, int i, int16_t *par, uint16_t *pool)
{
    int p;
    const int16_t *c;
    const dk_row_t *r;
    i = (unsigned)i < EN_NPIECES ? i : 0;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    r = &DK_ROWS[g][i];
    for (p = 0; p < P_NPARAMS; p++)
        par[p] = PARAMS[p].def;
    for (c = DK_BASE[g]; c[0] >= 0; c += 2)
        par[c[0]] = c[1];
    par[P_TEMPO] = r->tempo;
    par[P_ROOT] = r->root;
    par[P_MODE] = r->mode;
    par[P_CHORD] = r->chord;
    par[P_PADTONE] = r->pad;
    par[P_DR_INST] = r->drone;
    par[P_AC_WAVE] = r->acid;
    par[P_CM_SND] = r->pluck;
    par[P_KIT_KICK] = r->kk;
    par[P_KIT_SNARE] = r->ks;
    par[P_KIT_HAT] = r->kh;
    par[P_KIT_PERC] = r->kp;
    par[P_BL_MODE] = r->bass;
    par[P_PAD] = r->plvl;
    par[P_ACID] = r->alvl;
    par[P_BASS] = r->blvl;
    par[P_DRIVE] = r->drive;
    par[P_REVERB] = r->rev;
    par[P_ECHO] = r->echo;
    par[P_AC_DENS] = r->adens;
    par[P_CM_DENS] = r->cdens;
    par[P_EVOLVE] = r->evolve;
    par[P_CM_RATE] = PIECE_HARM[g][i].prate ? PIECE_HARM[g][i].prate - 1 : PLUCK_RATE[g];
    {                                           /* the drums' generated share: inside the style's range, spread over its pieces */
        int lo, hi;
        par[P_DR_GEN] = (int16_t)(en_roam(g, P_DR_GEN, &lo, &hi) ? lo + (hi - lo) * i / (EN_NPIECES - 1) : 0);
    }
    if (PIECE_HARM[g][i].drift)
        par[P_DRIFT] = PIECE_HARM[g][i].drift;
    par[P_BASSOCT] = (int16_t)(par[P_BASSOCT] + PIECE_HARM[g][i].oct);
    if (PIECE_HARM[g][i].wob)
        par[P_DL_DEPTH] = PIECE_HARM[g][i].wob;
    if (i == (g * 3 + 7) % (EN_NPIECES - 1) + 1)
        par[P_PL_RATE] = 2;                     /* one piece a style (never its first): the pad's LFO on the bar, a contrast to the others' slow space */
    par[P_CM_STYLE] = (int16_t)((i * 2 + g) % EN_NCMSTYLE);
    par[P_PAN3] = (int16_t)(50 + ((i & 1) ? -14 : 14));    /* the pluck a little off the middle, the lead line the other way */
    par[P_PAN2] = (int16_t)(50 + ((i & 1) ? 8 : -8));
    for (c = DK_PSET + DK_PSET_AT[g][i]; c[0] >= 0; c += 2)
        par[c[0]] = c[1];
    for (p = 0; p < P_NPARAMS; p++) {                      /* every value inside its range (clamped here so a table typo cannot reach the engine) */
        if (par[p] < PARAMS[p].lo)
            par[p] = PARAMS[p].lo;
        if (par[p] > PARAMS[p].hi)
            par[p] = PARAMS[p].hi;
    }
    *pool = EN_MODE_POOL[par[P_MODE]];
}
void en_piece(int i, int16_t *par, uint16_t *pool) { en_piece_g(0, i, par, pool); }
int en_piece_seq_g(int g, int i, int p)
{
    i = (unsigned)i < EN_NPIECES ? i : 0;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    return p == P_BL_MODE ? DK_ROWS[g][i].bass : p == P_CM_STYLE ? (i * 2 + g) % EN_NCMSTYLE : -1;
}

/* The six drum patterns of a piece: the genre's masks, chosen by (piece, pattern).  Pattern 0 is the core groove; 1 and 2 variations of it; 3 a stripped
 * version (the breath); 4 a busier one; 5 the build/fill version. */
void en_piece_pats_g(int g, int i, uint16_t pats[EN_NPAT][EN_NLANE])
{
    int p;
    const dk_pat_t *b;
    i = (unsigned)i < EN_NPIECES ? i : 0;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    b = &DK_PATS[g];
    for (p = 0; p < EN_NPAT; p++) {
        const int w = i >> 3;                              /* pieces 8 and 9 (the eight-step lists repeat after eight): shifted so they are their own */
        pats[p][0] = b->k[(i * 3 + p * 2 + (p == 3 ? 5 : 0) + w * 5) & 7];
        pats[p][1] = b->s[(i + p + w * 3) & 3];
        pats[p][2] = b->c[(i * 2 + p + w) & 3];
        pats[p][3] = b->h[(i * 5 + p * 3 + w * 3) & 7];
        pats[p][4] = b->o[(i + p * 2 + w * 2) & 3];
        pats[p][5] = b->p[(i * 3 + p * 5 + w * 7) & 7];
        if (p == 3) {                                      /* the breath: no hats, only the kick, one drum of the groove and the perc */
            pats[p][3] = 0;
            pats[p][4] = 0;
            pats[p][2] = 0;
        }
        if (p == 5 && !(DK_DRUMLESS >> g & 1u) && g != DK_TRACE) {   /* the build: the snare rolls, the hats run (TRACE's builds take away) */
            pats[p][1] |= (uint16_t)(g == DK_DRILL ? 0x5555 : 0x8888 | 0x2020);
            pats[p][3] |= 0x5555;
        }
    }
}

/* THE STYLE'S GRAMMAR (the drum slots' rolling window): a slot filled anew. The spine (kick, snare, clap) is one written pairing, the same
 * slot of one of the style's pieces (slot 0, 1, 2 or 4: the breath and the build are roles, not pairings), so a kick and a snare never meet
 * that the style did not write together. The top (hats, open hat, perc) is drawn lane by lane: written (one of the style's own figures for
 * it, any of them) or generated, by the share gen_pct. A generated lane is drawn step by step on the style's weights: a step plays as often
 * as the lane's figures have it (a step all of them hit always plays, one none of them hits never does). The slot keeps its role: the
 * breath (3) has no hats, open hats or clap, the build (5) rolls. Everything is drawn from seed, so a seed gives the same slot, and
 * en_pat_roll's top before the role is en_pat_top's for the same seed. */
static uint32_t roll_next(uint32_t *r) { return *r = *r * 1664525u + 1013904223u; }
void en_pat_top(int g, int gen_pct, uint32_t seed, uint16_t out[EN_NLANE])
{
    const dk_pat_t *b;
    const uint16_t *list[EN_NLANE];
    static const uint8_t LEN[EN_NLANE] = {8, 4, 4, 8, 4, 8};
    uint32_t r = seed * 2654435761u + 0x9E3779B9u;
    int l, s, k;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    b = &DK_PATS[g];
    list[0] = list[1] = list[2] = 0;
    list[3] = b->h, list[4] = b->o, list[5] = b->p;
    for (l = 3; l < EN_NLANE; l++) {
        const int gen = (int)(roll_next(&r) >> 16) % 100 < gen_pct;
        out[l] = list[l][(roll_next(&r) >> 16) % LEN[l]];
        if (!gen || !out[l])
            continue;
        out[l] = 0;
        for (s = 0; s < 16; s++) {
            int n = 0;
            for (k = 0; k < LEN[l]; k++)
                n += list[l][k] >> s & 1u;
            if ((int)((roll_next(&r) >> 16) % (uint32_t)LEN[l]) < n)
                out[l] |= (uint16_t)(1u << s);
        }
        if (!out[l])
            out[l] = list[l][(roll_next(&r) >> 16) % LEN[l]];   /* (never a lane left empty by the draw) */
    }
}
void en_pat_roll(int g, int slot, int gen_pct, uint32_t seed, uint16_t out[EN_NLANE])
{
    static const uint8_t PAIR_SLOT[4] = {0, 1, 2, 4};
    uint16_t pats[EN_NPAT][EN_NLANE];
    uint32_t r = seed * 2246822519u + 0x85EBCA6Bu;   /* (a stream of its own, so the top stays en_pat_top's) */
    int piece, pair;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    piece = (int)((roll_next(&r) >> 16) % EN_NPIECES);
    pair = PAIR_SLOT[(roll_next(&r) >> 16) & 3u];
    en_piece_pats_g(g, piece, pats);
    out[0] = pats[pair][0];
    out[1] = pats[pair][1];
    out[2] = pats[pair][2];
    en_pat_top(g, gen_pct, seed, out);
    if (slot == 3)
        out[2] = out[3] = out[4] = 0;
    if (slot == 5 && !(DK_DRUMLESS >> g & 1u)) {
        out[1] |= (uint16_t)(g == DK_DRILL ? 0x5555 : 0x8888 | 0x2020);
        out[3] |= 0x5555;
    }
}

static const uint16_t DK_MODS[] = DK_MOD_TABLE;   /* each style's step tricks (DKM_*) */
STYLE_ROWS(DK_MODS);
/* A genre's factory step tricks (en_mod; the same for each of its pieces): the feel a grid of hits cannot say.  Byte: ratchet | push << 3 | level << 6. */
void en_piece_mods_g(int g, int i, uint8_t mod[EN_NLANE][16])
{
    int s, l;
    unsigned f;
    (void)i;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    f = DK_MODS[g];
    for (l = 0; l < EN_NLANE; l++)
        for (s = 0; s < 16; s++)
            mod[l][s] = 0;
    for (s = 0; s < 16; s++) {
        if ((f & DKM_SOFT_OFFHAT) && (s & 1))
            mod[3][s] = (uint8_t)(2u << 6);                 /* the off-beat hats soft */
        if ((f & DKM_ACCENT_OFFHAT) && (s & 3) == 2)
            mod[3][s] = (uint8_t)(3u << 6);                 /* the open off-beat hats accented */
        if ((f & DKM_ACCENT_BACKBEAT) && (s == 4 || s == 12))
            mod[1][s] = (uint8_t)(3u << 6);                 /* the backbeat accented */
        if ((f & DKM_ACCENT_THREE) && s == 8)
            mod[1][s] = (uint8_t)(3u << 6);                 /* the half-time backbeat (the snare on 3) accented */
        if ((f & DKM_SOFT_SNARE) && s != 8)
            mod[1][s] = (uint8_t)(1u << 6);                 /* the snare full on 3 only, soft anywhere else */
        if ((f & DKM_ACCENT_ONE) && s == 0)
            mod[0][s] = (uint8_t)(3u << 6);                 /* the one accented */
        if (f & DKM_LATE_SNARE)
            mod[1][s] = (uint8_t)(mod[1][s] | (2u << 3));   /* the snare laid back */
        if (f & DKM_LATE_KICK)
            mod[0][s] = (uint8_t)(mod[0][s] | (4u << 3));   /* the kick laid back */
        if ((f & DKM_GHOST_HATS) && (s & 1))
            mod[3][s] = (uint8_t)(1u << 6);                 /* ghosted hats between */
        if ((f & DKM_FLAM_PERC) && (s & 3) == 3)
            mod[5][s] = (uint8_t)(5u);                      /* a flam on the perc's late hits */
    }
    if (f & DKM_HAT_ROLL) {                                 /* the hat's last beat rolls (x3 swell) */
        mod[3][14] = 6u;
        mod[3][15] = 7u;
    }
    if (f & DKM_DRILL_HATS) {                               /* drill's hat ratchets: a triplet, a 1/32 pair, four 1/64s, a six-hit roll */
        mod[3][5] = (uint8_t)(mod[3][5] | 2u);
        mod[3][10] = (uint8_t)(mod[3][10] | 1u);
        mod[3][13] = (uint8_t)(mod[3][13] | 3u);
        mod[3][15] = (uint8_t)(mod[3][15] | 4u);
    }
    if (f & DKM_STUTTER) {                                  /* footwork's stutter: the perc and hats pushed onto the 1/16 triplet grid (a third of a step late
                                                             * on a beat's second sixteenth, seven twelfths on its third), a triplet burst on 3 and 11 */
        for (s = 0; s < 16; s++) {
            const unsigned push = (s & 3) == 1 ? 4u : (s & 3) == 2 ? 7u : 0u;
            mod[5][s] = (uint8_t)(mod[5][s] | push << 3);
            mod[3][s] = (uint8_t)(mod[3][s] | push << 3);
        }
        mod[5][3] = (uint8_t)(mod[5][3] | 2u);
        mod[5][11] = (uint8_t)(mod[5][11] | 2u);
    }
}


static const char *const ETIME_NAME[6] = {"1/8", "3/16", "1/4", "1/4.", "1/2", "1 bar"};
static const float ETIME_BEATS[6] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f};
static const char *const LFO_RATE_NAME[8] = {"1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars"};
static const float LFO_RATE_BEATS[8] = {1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 128.0f};
static const char *const LFO_SHAPE_NAME[6] = {"Sine", "Triangle", "Saw", "Square", "S&H", "Drift"};
static const char *const PAD_DEST_NAME[4] = {"Filter", "Level", "Pan", "Pitch"};
static const char *const DRONE_DEST_NAME[4] = {"Cutoff", "Pitch", "Level", "Drive"};
static const char *const NOISE_NAME[8] = {"Mint", "Clean", "Light", "Used", "Worn", "Scratched", "Dusty", "Trashed"};   /* the vinyl's wear */
static const char *const TRIG_NAME[6] = {"Chord", "1 bar", "2 bars", "4 bars", "8 bars", "Off"};
static const char *const THEME_NAME[EN_NTHEME] = {"Crimson", "Synth", "Acid", "Ice", "Ember", "Phosphor"};
/* the voice bank: what each voice can play (the sounds themselves: PAD_SOUND, DRONE_SOUND, ACID_SOUND, and
 * the kits: the old styles' drums) */
const char *const EN_PAD_SOUND[EN_NSOUND] = {"Tomb", "Choir", "Strings", "Shards", "Cathedral", "Ember", "Stabs", "Abyss",
                                             "Dub", "Eclipse", "Poly", "Hollow", "Toll", "Hits", "Rave", "Sine",
                                             "Wraith", "Mourn", "Mallet", "Brass", "Fat", "Pluck", "Crypt", "Ash",
                                             "Gloam", "Relic", "Frost", "Moth", "Hymn", "Rot"};
const char *const EN_DRONE_SOUND[EN_NSOUND] = {"Saws", "Warm", "Grit", "Dirty", "Reese", "Pulse", "FM", "Organ",
                                               "Rumble", "Sub", "Square", "Hoover", "Fifths", "Metal", "Sync", "Bright",
                                               "Wub", "Bite", "Tine", "Clang", "Gnarl", "Wide", "Power", "Void",
                                               "Boil", "Marsh", "Tar", "Shiver", "Chasm", "Wail"};
const char *const EN_ACID_SOUND[EN_NACID] = {"Saw", "Square", "Driven", "Sync", "Pluck", "PWM", "Chip", "Sub",
                                              "Eclipse", "Bleep", "Fifth", "Toll", "Organ", "Laser", "Fold", "Dusk",
                                              "Marimba", "E.Piano", "Bone", "Brass", "Gong", "Clav", "Vibes", "Digital",
                                              "Super", "CZ", "Mini", "Hyper", "CZ Pulse", "CZ Bell", "Lead",
                                              "Venom", "Static", "Thorn", "Dirge", "Hex", "Raze"};
const char *const EN_KIT_NAME[EN_NKIT] = {"Pound", "Rumble", "Crush", "Anvil", "Ritual", "Coffin", "Slam", "Hangar", "Machine", "Nave", "Void", "Bone", "Neuro", "Dread", "Tomb", "Static", "Piston", "Marrow", "Glacier", "Cathode", "Cairn", "Scrap"};

/* the envelopes' times, from their knobs (0..100), in seconds */
static float pe_atk_s(int v) { return 0.05f * fm_exp2f((float)v * 0.0764f); }        /* 0.05 .. 10 s */
static float pe_hold_s(int v) { return 8.0f * (float)(v * v) * 0.0001f; }              /* 0 .. 8 s */
static float pe_rel_s(int v) { return 0.1f * fm_exp2f((float)v * 0.0691f); }          /* 0.1 .. 12 s */
static float pe_rest_s(int v) { return 6.0f * (float)(v * v) * 0.0001f; }             /* 0 .. 6 s */
static float de_atk_s(int v) { return 0.01f * fm_exp2f((float)v * 0.0864f); }         /* 0.01 .. 4 s */
static float de_dec_s(int v) { return 0.05f * fm_exp2f((float)v * 0.0832f); }         /* 0.05 .. 16 s */

static char *itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg)
        v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}

static void secs_text(float s, char *b)          /* "0.25s", "2.4s", "12s" */
{
    if (s < 1.0f) {
        int ms = (int)(s * 100.0f + 0.5f);
        *b++ = '0';
        *b++ = '.';
        *b++ = (char)('0' + ms / 10 % 10);
        *b++ = (char)('0' + ms % 10);
    } else if (s < 10.0f) {
        int d = (int)(s * 10.0f + 0.5f);
        *b++ = (char)('0' + d / 10);
        *b++ = '.';
        *b++ = (char)('0' + d % 10);
    } else {
        b = itoa_s((int)(s + 0.5f), b);
    }
    *b++ = 's';
    *b = 0;
}

static float drift_secs(int v) { return 20.0f * fm_exp2f((float)v * 0.039069f); }   /* 20 s .. 5 min */
static int hr_bars_v(int v);                    /* the chord's bars in a genre with a harmonic rhythm (0: by Drift's clock) */

void en_param_text(int i, int v, char *b)
{
    static const char *const ONOFF[2] = {"Off", "On"};
    const char *s = 0;
    switch (i) {
    case P_ETIME: s = ETIME_NAME[(unsigned)v < 6u ? v : 0]; break;
    case P_MIDI: s = ONOFF[v ? 1 : 0]; break;
    case P_PADTONE: s = EN_PAD_SOUND[(unsigned)v < EN_NSOUND ? v : 0]; break;
    case P_DR_INST: s = EN_DRONE_SOUND[(unsigned)v < EN_NSOUND ? v : 0]; break;
    case P_KIT_KICK: case P_KIT_SNARE: case P_KIT_HAT: case P_KIT_PERC: s = EN_KIT_NAME[(unsigned)v < EN_NKIT ? v : 0]; break;
    case P_MODE: s = EN_MODE_NAME[(unsigned)v < EN_NMODES ? v : 0]; break;
    case P_ROOT: s = EN_NOTE_NAME[(unsigned)v < 12u ? v : 0]; break;
    case P_PL_RATE: case P_DL_RATE: s = LFO_RATE_NAME[v & 7]; break;
    case P_PL_SHAPE: case P_DL_SHAPE: s = LFO_SHAPE_NAME[(unsigned)v < 6u ? v : 0]; break;
    case P_PL_DEST: s = PAD_DEST_NAME[v & 3]; break;
    case P_DL_DEST: s = DRONE_DEST_NAME[v & 3]; break;
    case P_NZ_COLOR: s = NOISE_NAME[v & 7]; break;
    case P_DE_TRIG: s = TRIG_NAME[(unsigned)v < 6u ? v : 0]; break;
    case P_AC_WAVE: s = EN_ACID_SOUND[(unsigned)v < EN_NACID ? v : 0]; break;
    case P_CM_SND: s = EN_CM_SOUND[(unsigned)v < EN_NCMSND ? v : 0]; break;
    case P_CM_STYLE: s = EN_CM_STYLE[(unsigned)v < EN_NCMSTYLE ? v : 0]; break;
    case P_CM_RATE: s = EN_CM_RATE[v < 0 ? 0 : v > 4 ? 4 : v]; break;
    case P_LSRC: case P_LSRC1: case P_LSRC2: case P_LSRC3: case P_LSRC4: case P_LSRC5: { static const char *const S[7] = {"Follow", "Pat 1", "Pat 2", "Pat 3", "Pat 4", "Pat 5", "Pat 6"}; s = S[(unsigned)v < 7u ? v : 0]; break; }
    case P_STYLE: s = v ? "Loop" : "Bar"; break;
    case P_AC_EVERY: { static const char *const E[8] = {"2nd", "3rd", "4th", "5th", "6th", "7th", "8th", "Drift"}; s = E[(unsigned)v < 8u ? v : 0]; break; }
    case P_AC_RESP: {                            /* type and direction: "Oct +", "Mirr =", "Rev -2" */
        static const char *const T[9] = {"Off", "Oct", "5th", "3rd", "Mirr", "Rev", "Rot", "Spar", "Acc"}, *const D[5] = {"-2", "-", "=", "+", "+2"};
        const char *q = !v ? "Style" : T[(unsigned)v < 45u ? v / 5 : 0];   /* (0: the style's phrases; 1 .. 4: off) */
        char *o = b;
        while (*q)
            *o++ = *q++;
        if (v >= 5) {
            *o++ = ' ';
            for (q = D[v % 5]; *q; q++)
                *o++ = *q;
        }
        *o = 0;
        return;
    }
    case P_CM_LOOP: { static const char *const L[5] = {"4", "8", "16", "32", "64"}; s = L[(unsigned)v < 5u ? v : 0]; break; }
    case P_AC_CHG: { static const char *const C[4] = {"All", "Notes", "Rhythm", "Accents"}; s = C[(unsigned)v < 4u ? v : 0]; break; }
    case P_PAD_COMP: { static const char *const C[9] = {"Auto", "Hold", "Off-beat", "On-beat", "3-3-2", "Charleston", "Syncop", "Sparse", "Eighths"}; s = C[(unsigned)v < 9u ? v : 0]; break; }
    case P_CHAIN: { static const char *const C[10] = {"Off", "12", "1112", "1123", "1134", "1213", "1234", "1232", "1115", "123456"}; s = C[(unsigned)v < 10u ? v : 0]; break; }
    case P_SLICE: { static const char *const S[10] = {"Off", "Halves", "Stutter", "Reverse", "Delay", "Beats", "Mirror", "Double", "Swap", "Auto"}; s = S[(unsigned)v < 10u ? v : 0]; break; }
    case P_TIME: { static const char *const T[3] = {"Normal", "Half", "Double"}; s = T[(unsigned)v < 3u ? v : 0]; break; }
    case P_COND: case P_COND1: case P_COND2: case P_COND3: case P_COND4: case P_COND5: { static const char *const C[8] = {"Always", "1:2", "2:2", "1:4", "4:4", "1:8", "Fill", "No fill"}; s = C[(unsigned)v < 8u ? v : 0]; break; }
    case P_AC_LOCK: s = v ? "Frozen" : "Free"; break;
    case P_BLANK: s = v ? "Off" : "On"; break;   /* (1: the composer off) */
    case P_CM_LOCK: s = v ? "Frozen" : "Free"; break;
    case P_BL_MODE: { static const char *const M[7] = {"Hold", "Root", "Kick", "Eighths", "Off-beat", "Walk", "Riff"}; s = (unsigned)v < 7u ? M[v] : (unsigned)v < 7u + EN_NBLFIG ? BL_FIG_NAME[v - 7] : M[0]; break; }
    case P_CH_LOOP: { static const char *const C[7] = {"Off", "2", "4", "8", "2 ~", "4 ~", "8 ~"}; s = C[(unsigned)v < 7u ? v : 0]; break; }
    case P_THEME: s = THEME_NAME[(unsigned)v < EN_NTHEME ? v : 0]; break;
    case P_LINKS: s = ONOFF[v ? 1 : 0]; break;
    case P_LK_PERC: s = v ? "Clock" : "Off"; break;
    case P_CHORD: s = EN_CHORD_NAME[(unsigned)v < EN_NCHORD ? v : 0]; break;
    case P_VOICING: s = v ? "Open" : "Close"; break;
    case P_DD_CHANGE: { static const char *const C[3] = {"Off", "Next", "Random"}; s = C[(unsigned)v < 3u ? v : 0]; break; }
    case P_DD_EVERY: { static const char *const E[6] = {"Chord", "4 bars", "8 bars", "16 bars", "32 bars", "64 bars"}; s = E[(unsigned)v < 6u ? v : 0]; break; }
    case P_RV_TYPE: { static const char *const T[3] = {"Plate", "Shimmer", "Gated"}; s = T[(unsigned)v < 3u ? v : 0]; break; }
    case P_RV_PRE: {                              /* 6 .. 30 ms */
        char *p = itoa_s(6 + 24 * v / 100, b);
        *p++ = 'm';
        *p++ = 's';
        *p = 0;
        return;
    }
    case P_PAN: case P_PAN1: case P_PAN2: case P_PAN3: case P_PAN4: {    /* L100 .. C .. R100 */
        char *p = b;
        if (v == 50) {
            b[0] = 'C';
            b[1] = 0;
            return;
        }
        *p++ = v < 50 ? 'L' : 'R';
        p = itoa_s((v < 50 ? 50 - v : v - 50) * 2, p);
        *p = 0;
        return;
    }
    case P_MC_RATIO: { static const char *const R[7] = {"Off", "1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1"}; s = R[(unsigned)v < 7u ? v : 0]; break; }
    case P_MC_THR: case P_MC_MAKE: case P_ML_CEIL: {   /* in dB: -30 .. 0, +0 .. 12 (a decimal), -12 .. 0 */
        const int t10 = i == P_MC_THR ? -300 + 3 * v : i == P_MC_MAKE ? 12 * v / 10 : -120 + 12 * v / 10;
        const int neg = t10 < 0, a = neg ? -t10 : t10;
        char *p = b;
        *p++ = neg ? '-' : i == P_MC_MAKE ? '+' : ' ';
        p = itoa_s(a / 10, p);
        if (i != P_MC_THR) {
            *p++ = '.';
            *p++ = (char)('0' + a % 10);
        }
        *p++ = 'd';
        *p++ = 'B';
        *p = 0;
        return;
    }
    case P_DD_MUTATE: { static const char *const M[3] = {"Off", "Shift", "Morph"}; s = M[(unsigned)v < 3u ? v : 0]; break; }
    default: break;
    }
    if (s) {
        int k = 0;
        while (s[k] && k < 12) {
            b[k] = s[k];
            k++;
        }
        b[k] = 0;
        return;
    }
    if (i == P_DRIFT) {
        int sec = (int)(drift_secs(v) + 0.5f);
        const int hb = hr_bars_v(v);
        if (hb) {                               /* a genre with a harmonic rhythm: bars a chord */
            const char *q = hb == 1 ? " bar" : " bars";
            b = itoa_s(hb, b);
            while (*q)
                *b++ = *q++;
            *b = 0;
            return;
        }
        if (sec < 60) {
            b = itoa_s(sec, b);
            *b++ = 's';
            *b = 0;
        } else {
            b = itoa_s(sec / 60, b);
            *b++ = ':';
            *b++ = (char)('0' + sec % 60 / 10);
            *b++ = (char)('0' + sec % 10);
            *b = 0;
        }
        return;
    }
    switch (i) {
    case P_PE_ATK: secs_text(pe_atk_s(v), b); return;
    case P_PE_HOLD: secs_text(pe_hold_s(v), b); return;
    case P_PE_REL: secs_text(pe_rel_s(v), b); return;
    case P_PE_REST: secs_text(pe_rest_s(v), b); return;
    case P_DE_ATK: secs_text(de_atk_s(v), b); return;
    case P_DE_DEC: secs_text(de_dec_s(v), b); return;
    case P_PATTERN: itoa_s(v + 1, b); return;
    case P_DD_POOL: *b++ = '1'; *b++ = '-'; itoa_s(v, b); return;
    case P_AC_RANGE: b = itoa_s(v, b); *b++ = ' '; *b++ = 'o'; *b++ = 'c'; *b++ = 't'; *b = 0; return;
    case P_SWING: b = itoa_s(50 + v / 4, b); *b++ = '%'; *b = 0; return;
    default: break;
    }
    if ((i == P_TUNE || i == P_AC_OCT || i == P_BASSOCT || i == P_OCT || i == P_PAD_OCT || (i >= P_LANE && i < P_ECHO && (i - P_LANE) % 3 == 1)) && v > 0)
        *b++ = '+';
    itoa_s(v, b);
}

#include "core/pure.inc"
/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_POOL, C_PLAY, C_NEXT, C_FREEZE, C_SEED, C_PANIC, C_REGROW, C_SECTION, C_FX, C_MUTE, C_NOTE, C_HUSH, C_FXK, C_TRK, C_GATEPAT, C_FXS, C_FILLQ, C_FLXH, C_SHED, C_USERVOICE, C_USERCLEAR, C_ACSTEP, C_ACCAP, C_CMCAP, C_INTRO, C_CMSTEP, C_ARPCFG, C_MOVES, C_FLIPSEQ, C_CHSEED, C_MIX, C_ACKEPT, C_BFILT, C_BHOME, C_ROOT, C_SITOUT, C_TAKE, C_PROG, C_BLINE, C_SUBM, C_OPEN, C_MIXIN, C_SNAP, C_SYNC };
static uint8_t muted;                            /* remote: no sound, no MIDI (C_MUTE, after what's queued) */
static uint8_t hush;                             /* a store while playing: fade out, hold, fade back in (C_HUSH) */
static float hush_g = 1.0f;                      /* its gain, 0..1 */
volatile uint8_t en_hushed;                      /* faded right out: the flash can be written */
#define QN 1024u                                 /* about seven times every parameter at once (project_apply, a piece, a genre): a quick flick of PRESETS filled 256 and dropped commands */
static uint32_t q[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never, at the UI's rate) */
    q[w % QN] = c << 24 | ((uint32_t)a & 0xFFu) << 16 | ((uint32_t)b & 0xFFFFu);
    BARRIER();
    q_w = w + 1;
}
void en_set(int p, int v) { post(C_SET, p, v); }
void en_pool(uint32_t pool) { post(C_POOL, 0, (int)(pool & 0xFFFu)); }
void en_play(int on) { post(C_PLAY, on, 0); }
void en_next(void) { post(C_NEXT, 0, 0); }
void en_freeze(int on) { post(C_FREEZE, on, 0); }
void en_seed_lane(int lane, uint32_t s)         /* the low half, then the high half: the stream takes it with the second */
{
    post(C_SEED, lane << 1, (int)(s & 0xFFFFu));
    post(C_SEED, lane << 1 | 1, (int)(s >> 16));
}
void en_seed(uint32_t s) { en_seed_lane(EN_SEED_SHARED, s); }
void en_root(uint64_t root)                     /* four 16-bit words, lowest first: the streams take it with the last */
{
    int k;
    for (k = 0; k < 4; k++)
        post(C_ROOT, k, (int)(root >> (16 * k) & 0xFFFFu));
}
void en_panic(void) { post(C_PANIC, 0, 0); }
void en_mute(int on) { post(C_MUTE, on, 0); }
void en_hush(int on) { post(C_HUSH, on, 0); }
void en_note(int voice, int note, int on) { post(C_NOTE, voice, (note & 0x7F) | (on ? 0x100 : 0)); }
void en_arp_cfg(int what, int v) { post(C_ARPCFG, what, v); }
void en_sync(int mode) { post(C_SYNC, mode, 0); }
/* the outside clock's messages, beside the queue: they come from the MIDI inputs' interrupt, each with its time (core/sync.inc) */
#define CK_Q 64u
static struct { uint32_t t; int16_t v; uint8_t src, msg; } ck_q[CK_Q];
static volatile uint32_t ck_w, ck_r;
void en_clock(int src, int msg, int v, uint32_t t)
{
    const uint32_t w = ck_w;
    if (w - ck_r >= CK_Q)
        return;
    ck_q[w % CK_Q].t = t;
    ck_q[w % CK_Q].v = (int16_t)v;
    ck_q[w % CK_Q].src = (uint8_t)src;
    ck_q[w % CK_Q].msg = (uint8_t)msg;
    BARRIER();
    ck_w = w + 1;
}
void en_regrow(void) { post(C_REGROW, 0, 0); }
void en_section(int cmd) { post(C_SECTION, cmd, 0); }
void en_open(void) { post(C_OPEN, 0, 0); }
void en_snap_pool(unsigned groups, unsigned pcs) { post(C_SNAP, (int)(groups & 0xFFu), (int)(pcs & 0xFFFu)); }
void en_fx(uint64_t mask)                       /* in four quarters: the queue carries 16 bits */
{
    int q;
    for (q = 0; q < 4; q++)
        post(C_FX, q, (int)(mask >> (16 * q) & 0xFFFFu));
}
void en_fxk(int k, int v) { post(C_FXK, k, v); }
void en_mix(int pos) { post(C_MIX, 0, pos); }
void en_trk(uint32_t mute, uint32_t solo) { post(C_TRK, 0, (int)((mute & 0xFFu) | (solo & 0xFFu) << 8)); }
void en_sitout(uint32_t tracks) { post(C_SITOUT, 0, (int)(tracks & 0xFFu)); }
void en_mix_in(uint32_t tracks) { post(C_MIXIN, 0, (int)(tracks & 0xFFu)); }
void en_take(uint32_t take, uint32_t owned) { post(C_TAKE, (int)(take & 0xFFu), (int)(owned & 0xFFu)); }
void en_gate_pat(uint32_t steps) { post(C_GATEPAT, 0, (int)(steps & 0xFFFFu)); }
void en_fxs(int i, int v) { post(C_FXS, i, v); }
void en_fill_next(void) { post(C_FILLQ, 0, 0); }
void en_fill_kind(int kind) { post(C_FILLQ, kind + 1, 0); }
void en_moves_reroll(void) { post(C_MOVES, 0, 0); }
void en_flip_seq(int what) { post(C_FLIPSEQ, what, 0); }
void en_bass_filter(int type) { post(C_BFILT, type, 0); }
void en_sub_depth(int pct) { post(C_SUBM, pct, 0); }
void en_bass_home(void) { post(C_BHOME, 0, 0); }
void en_chords_seed(const uint8_t *b4)          /* in two halves: a command carries 16 bits in b (a has 8) */
{
    post(C_CHSEED, 0, b4[0] | b4[1] << 8);
    post(C_CHSEED, 1, b4[2] | b4[3] << 8);
}
void en_prog(const uint8_t *b4)                 /* (two halves, as en_chords_seed; a 2: off) */
{
    if (!b4) {
        post(C_PROG, 2, 0);
        return;
    }
    post(C_PROG, 0, b4[0] | b4[1] << 8);
    post(C_PROG, 1, b4[2] | b4[3] << 8);
}
void en_prog_set(int k, int d) { post(C_PROG, 16 + (k & 7), d & 15); }
void en_bass_line(int s, int v, int tie) { post(C_BLINE, s % EN_BL_STEPS, (v & 63) | (tie ? 64 : 0)); }
void en_bass_line_on(int on) { post(C_BLINE, EN_BL_STEPS, on ? 1 : 0); }
void en_flx_hold(int on) { post(C_FLXH, on ? 1 : 0, 0); }
volatile uint8_t en_shed_level;
static uint8_t shed3;                          /* shed level 3 (the chunk's copy): the first core gives up the Echoplex and the vinyl noise */
void en_shed(int level) { post(C_SHED, level < 0 ? 0 : level > 3 ? 3 : level, 0); }
void en_intro(int secs) { post(C_INTRO, secs < 0 ? 0 : secs > 1800 ? 1800 : secs, 0); }
volatile float en_intro_k = 1.0f;
static int32_t intro_len, intro_t;              /* the intro's length and how far it is, samples (0 length: none) */
volatile float en_drift_bars = 99.0f;

/* -------------------------------------------------------------- state --- */
volatile uint8_t en_playing, en_frozen, en_ext, en_cued, en_master;
volatile uint32_t en_frames;
volatile uint8_t en_chord[EN_NPAD], en_chord_root, en_chord_n;
volatile float en_drift, en_pad_level, en_bass_level;
volatile float en_acid_level;
volatile uint8_t en_acid_len = 16, en_acid_pos;
volatile uint16_t en_acid_gate, en_acid_acc;
volatile float en_acid_glow;
volatile uint8_t en_held;
volatile uint8_t en_drum_pos;
volatile uint8_t en_lane_pos[EN_NLANE];         /* and each lane's own (it may be shorter than the bar) */
volatile float en_drum_glow[EN_NDRUM];
volatile uint8_t en_pat_now, en_pat_next;
volatile uint32_t en_bars;
volatile float en_arc;
volatile uint8_t en_pulse_rest;
volatile uint8_t en_pad_note[EN_NPAD];
volatile float en_pad_amp[EN_NPAD];

static int16_t par[P_NPARAMS];
static float tempo;                             /* the tempo played: the piece's, or the outside clock's */
int en_par_now(int p) { return p == P_TEMPO ? (int)(tempo + 0.5f) : (unsigned)p < (unsigned)P_NPARAMS ? par[p] : 0; }
static int links_on(void) { return par[P_LK_KICK] || par[P_LK_SNARE] || par[P_LK_HAT] || par[P_LK_PERC]; }   /* the amounts are the switch (P_LINKS: 1, kept for the record) */
static uint32_t pool = 0xAADu;                  /* Ionian until told */
static int nsteps, steps[12];                   /* the scale */
static int deg;                                 /* the chord's scale degree */
static uint8_t dom_on;
static uint8_t dh[8], dh_n, dh_i, dh_ln;        /* the progression loop: its chords, how many, the next, its length */                          /* a dominant in minor: the scale's seventh degree raised a semitone while the chord is V (dom_apply) */
/* THE CHORDS HEARD: the last eight, oldest first when packed, so a stored piece keeps the set it was stored with (en_chords_pack); a seed
 * (en_chords_seed) fills the progression loop from them at the next regrow, and the loop's own drawing-anew lets it evolve from there */
static uint8_t ch_ring[8], ch_ri, ch_cnt, ch_seed[8], ch_seed_n;
/* THE PLAYER'S PROGRESSION (a PAD take, en_prog): a degree a bar, the bars in turn from the bar line after it comes; while it plays the walk,
 * its loop and its timing are off, and every part follows it */
static uint8_t pr[8], pr_n, pr_i;              /* its degrees, its bars (0: none), the bar the next bar line plays */
static uint32_t pr_half;                        /* (the first half of a progression arriving) */
volatile uint8_t en_prog_n, en_prog_pos;
/* THE PLAYER'S BASS LINE (a BASS take, en_bass_line): a bar of sixteen steps, each a note from the chord's root, so it follows the chords */
static uint8_t blr[EN_BL_STEPS], blr_on;       /* a step's note + EN_BL_ZERO (0: none); the line plays */
static uint16_t blr_tie;                        /* the steps that go on with the note before */
EN_INL int bl_lined(void) { return par[P_BL_MODE] || blr_on; }   /* the bass plays notes of its own (a mode's line or the player's), not the drone's held root */
static volatile uint32_t ch_packed = 0xFFFFFFFFu;   /* the ring packed, oldest first, a nibble each (15: none): the UI core reads this one word */
static void ch_heard(int d)
{
    uint32_t w = 0xFFFFFFFFu;
    int k;
    ch_ring[ch_ri] = (uint8_t)d;
    ch_ri = (uint8_t)((ch_ri + 1u) & 7u);
    if (ch_cnt < 8u)
        ch_cnt++;
    for (k = 0; k < ch_cnt; k++)
        w = (w & ~(15u << (4 * k))) | (uint32_t)(ch_ring[(ch_ri + 8u - ch_cnt + (unsigned)k) & 7u] & 15u) << (4 * k);
    ch_packed = w;
}
int en_chords_pack(uint8_t *b4)
{
    const uint32_t w = ch_packed;
    int k, n = 0;
    for (k = 0; k < 4; k++)
        b4[k] = (uint8_t)(w >> (8 * k));
    while (n < 8 && (w >> (4 * n) & 15u) != 15u)
        n++;
    return n;
}
static void ch_seed_take(uint32_t w)            /* a stored set, for the next regrow (15: no chord) */
{
    int k;
    ch_seed_n = 0;
    for (k = 0; k < 8 && (w >> (4 * k) & 15u) != 15u; k++)
        ch_seed[ch_seed_n++] = (uint8_t)(w >> (4 * k) & 15u);
}
static int chord_pcs[4], chord_nt;
/* THE SHARED NOTES (en_snap_pool): in a mix, until the chords come over, the incoming parts of the groups in snap_groups play only the
 * pitch classes both keys share: each note goes to the nearest pitch in snap_pcs (absolute, bit 0 C), the lower one on a tie */
static uint8_t snap_groups;
static uint16_t snap_pcs;
EN_INL int snap_note(int group, int n)
{
    int d;
    if (!(snap_groups >> group & 1u))
        return n;
    for (d = 0; d <= 6; d++) {
        if (snap_pcs >> (n - d + 12) % 12 & 1u)
            return n - d;
        if (snap_pcs >> (n + d) % 12 & 1u)
            return n + d;
    }
    return n;
}
static float tunefac = 1.0f;
#define RNG_SEED 0x9E3779B9u
static uint32_t rng = RNG_SEED;
static uint64_t seed_root;                      /* the root of every stream (en_root; 0: each at its constant) */
static uint32_t step_salt;                      /* the time hashes' salt, from the root (0: none) */
static uint32_t bar_base;                       /* the bar the time hashes count from: the phrase of the last pressing's load, or PLAY from the top */

static uint32_t rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
static float frand(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
/* the pad's own stream: its render may run on the other core, and the shared one would then be taken in whatever order the cores got there */
#define PRNG_SEED 0x2545F491u
static uint32_t prng = PRNG_SEED;
static float pfrand(void)
{
    prng ^= prng << 13;
    prng ^= prng >> 17;
    prng ^= prng << 5;
    return (float)(prng >> 8) * (1.0f / 16777216.0f);
}
static int irand(int n) { return n > 0 ? (int)((rnd() >> 8) % (uint32_t)n) : 0; }
/* the slow motions' own stream (the arc, the slow random motion, the LFOs' random shapes): they draw on their own clock, stopped
 * too, so with a root they keep off the shared stream and a piece's choices do not hang on when it was loaded. Root 0: the
 * shared stream, as before. */
#define MO_SEED 0x6C8E9CF5u
static uint32_t mo_rng = MO_SEED;
static float mfrand(void)
{
    if (!seed_root)
        return frand();
    mo_rng ^= mo_rng << 13;
    mo_rng ^= mo_rng >> 17;
    mo_rng ^= mo_rng << 5;
    return (float)(mo_rng >> 8) * (1.0f / 16777216.0f);
}

static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (par[P_MIDI] && !muted)
        en_midi_out(st, d1, d2);
}

static float mt_semi[13];                       /* a microtonal scale's tuning by absolute pitch class, in semitones ([12]: C again) */
static uint8_t mt_on;                           /* the scale is microtonal: mtof reads mt_semi */
static void mt_set(void)                        /* the scale's tuning turned to the root: at a new scale or root */
{
    const int m = par[P_MODE], r = par[P_ROOT];
    int k;
    mt_on = m >= MODE_JUST_MAJ && m < EN_NMODES;
    for (k = 0; k < 13; k++)
        mt_semi[k] = mt_on ? MODE_CENTS[m - MODE_JUST_MAJ][(k - r + 24) % 12] * 0.01f : 0.0f;
}
EN_INL float mtof(float n)
{
    if (mt_on) {                                /* the note's pitch class retuned; between two (a glide, a bend) the tuning glides too */
        const float x = n + 120.0f;
        const int k = (int)x, pc = k - 12 * ((k * 2731) >> 15);   /* k % 12 without a division (exact below 8000) */
        n += mt_semi[pc] + (mt_semi[pc + 1] - mt_semi[pc]) * (x - (float)k);
    }
    return 440.0f * tunefac * fm_exp2f((n - 69.0f) * (1.0f / 12.0f));
}
float en_note_hz(float note) { return mtof(note); }
static float mt_cents(int n) { return mt_on ? 100.0f * mt_semi[(n + 120) % 12] : 0.0f; }   /* a whole note's retuning, for the voices that take a key number */

/* a sine table: 1024 points a turn, plus one */
#define SN 1024
#include "../resources/sint_tab.h"                   /* SINT: the table, in flash (filled at init it would take 4 KB of RAM) */
EN_INL float sine(float ph)              /* ph in turns, any value >= 0 */
{
    float x = (ph - (float)(int)ph) * (float)SN;
    int i = (int)x;
    float f = x - (float)i;
    return SINT[i] + (SINT[i + 1] - SINT[i]) * f;
}

EN_INL float sine_any(float ph)          /* ph in turns, any value (FM's phases go below 0) */
{
    float fl = (float)(int)ph;
    if (ph < fl)
        fl -= 1.0f;
    return sine(ph - fl);
}

#include "voices/voices.inc"
#include "voices/pad.inc"
#include "voices/drone.inc"
#include "voices/acid_voice.inc"
#include "voices/noise.inc"
#include "voices/drum_voices.inc"
#include "fx/space.inc"
#include "lines/harmony.inc"
#include "fx/copy.inc"
#include "lines/acid_line.inc"
#include "drums/sequencer.inc"
#include "lines/pluck.inc"
#include "lines/bass_line.inc"
#include "song/tick.inc"
#include "fx/reverb.inc"
#include "fx/echo.inc"
#include "fx/key_fx.inc"
#include "core/params.inc"
#include "core/transport.inc"
#include "core/sync.inc"
#include "fx/perf_fx.inc"
#include "fx/master.inc"
#include "core/seeds.inc"
#include "core/commands.inc"
#include "render/render_pad.inc"
#include "render/render_bass.inc"
#include "render/render_tonal.inc"
#include "render/render_noise.inc"
#include "render/render_signals.inc"
#include "render/render_drums.inc"
#include "render/render_mix.inc"
