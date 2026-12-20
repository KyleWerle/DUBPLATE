/* SPDX-License-Identifier: GPL-3.0-only */
/* DUBPLATE factory content: the styles, their pieces and their per-style engine tables.
 *
 * Each style lives in one file, presets/styles/<style>.toml, every value under a named key (docs/PRESETS.md tells what each
 * means). tools/presets/gen.py (`just presets`) checks the files and writes dk_styles.h, the tables every build reads:
 * amb.c (recipes, drum patterns, chord habits, sections, bass figures, ghosts, step tricks), app/draw/canvas.c and app/pool.c (the style line on the
 * screen, the style's latched effects) and the web page (style and piece lists via the web_genre_name / web_piece_name
 * exports). This header holds what the engine and the generated tables share: the tables' C types and the engine's
 * constants. No other file may carry a style name or a factory recipe. The engine calls a style a genre.
 *
 * A piece is the style's base list (parameter, value pairs, -1 ends) and then one dk_row_t (key, mode, chord, the sounds,
 * the kits, the bass mode and the levels), both applied over the engine's defaults by en_piece_g().
 *
 * Based on DARK-1 by Polystellarflow and PERF-1 by deamonSLINKY (GPL-3.0-only). */
#pragma once
#include <stdint.h>
#include "../resources/dk_styles.h"

_Static_assert(DK_NSTYLE == DK_NGENRE, "a name for every style");
#define DK_NPIECE 10

static const char *const DK_GENRE_NAME[] = {
#define DK_GENRE(i, name, letter, desc) name,
    DK_GENRES
#undef DK_GENRE
};
STYLE_ROWS(DK_GENRE_NAME);
static const char DK_PIECE_LETTER[] = {
#define DK_GENRE(i, name, letter, desc) letter,
    DK_GENRES
#undef DK_GENRE
};
STYLE_ROWS(DK_PIECE_LETTER);

/* ------------------------------------------------------------------------------------------ the pieces --- */
typedef struct {
    uint8_t tempo, root, mode, chord;          /* BPM, key (0 = C), mode (EN_MODE_*), chord kind (EN_CH_*) */
    uint8_t pad, drone, acid, pluck;           /* the sounds: the pad's, the bass's, the lead line's, the pluck's (0..11 plain, 12.. FM voices) */
    uint8_t kk, ks, kh, kp;                    /* the drum kits: kick, snare + clap, hats, perc */
    uint8_t bass;                              /* the bass line mode (P_BL_MODE) */
    uint8_t plvl, alvl, blvl;                  /* levels: pad, lead line, bass */
    uint8_t drive, rev, echo;                  /* drum drive, reverb, echo */
    uint8_t adens, cdens, evolve;              /* the lead line's density, the pluck's density, Evolve */
} dk_row_t;
static const dk_row_t DK_ROWS[][DK_NPIECE] = DK_ROWS_TABLE;
STYLE_ROWS(DK_ROWS);
typedef struct { uint8_t drift; int8_t oct; uint8_t wob, prate; } dk_pharm_t;   /* piece: drift, octave, wobble, pluck_rate (the rate + 1; 0: the style's) */

/* ---------------------------------------------------------------------------- the tables' C types --- */
/* Each type's members in the order of its keys in docs/PRESETS.md. */
#define DK_NPOOL 12                              /* a sound pool's places (schema.py POOL) */
typedef struct { uint8_t from, to, w; } dk_edge_t;
typedef struct { uint8_t tonic, cad_every, cad_to, back, hr, dom; dk_edge_t e[8]; uint8_t stay; } dk_cht_t;   /* chords */
typedef struct { uint8_t kick, hat, build, pad, dub, bass; } dk_sect_t;      /* arrangement.breakdown */
enum { DK_BD_HELD, DK_BD_FALLS, DK_BD_OUT };     /* arrangement.breakdown.bass */
typedef struct { uint8_t bars, entry; } dk_open_t;                          /* arrangement.open */
enum { DK_OPEN_SLAM, DK_OPEN_ROLL, DK_OPEN_EITHER };   /* arrangement.open.entry */
typedef struct { uint16_t mask; int8_t iv[4]; } dk_riff_t;
typedef struct { uint16_t k[8], s[4], c[4], h[8], o[4], p[8]; } dk_pat_t;   /* drums.patterns */
typedef struct { uint8_t out, pat; } dk_part_t;                            /* arrangement.parts */
typedef struct { uint8_t chance, most; } dk_drone_t;                        /* bass.drone */
typedef struct { uint8_t phrase, arrive, pair, loose, intro; } dk_kacc_t;   /* drums.kick_accent */
typedef struct { int8_t punch, body; uint8_t clip, hard; int8_t out; } dk_dbus_t;   /* drums.bus (dB, dB, dB under the ref, %, dB) */
typedef struct { uint8_t clip, hard; int8_t out; } dk_bbus_t;              /* bass.bus (dB under the ref, %, dB) */
typedef struct { uint8_t kick, snare, hat, perc, ghost; } dk_late_t;              /* drums.late_ms */
typedef struct { uint8_t tail, noise; } dk_ride_t;                         /* drums.ride */
typedef struct { int8_t hat, perc; uint8_t pad; } dk_pan_t;                /* space.pan_pct */
typedef struct { uint16_t gh_perc, gh_hat; uint8_t ghost, drop, fill_end, fill_any, swap, drop_pat; uint16_t pair_out; uint8_t kick_out, figure; } dk_var_t;   /* drums.variation */
typedef struct { int8_t phrase, head, half, beat, eighth, sixteenth, ghost; uint8_t ghost_pct; } dk_pdyn_t;   /* pluck.dynamics */
typedef struct { uint8_t open, mute, twice; } dk_pluck_art_t;               /* pluck.articulation */
typedef struct { uint8_t soft_db, loud_pct, tone_pct, tone_bars, tone_db; } dk_psparse_t;   /* pluck.sparse */
#define DK_BM_NROW 8
typedef struct { uint8_t beat[DK_BM_NROW][4]; uint8_t nhome, nans, nturn, end, any, oct, res, code; } dk_bm_t;   /* bass.motion */
typedef struct { uint8_t beat[DK_BM_NROW][4]; uint8_t nhome, nans, nturn, dive, bend, swell, fade, dip, gate, pulse, close, close_t; } dk_sm_t;   /* bass.sub_motion (dive, bend: tenths of a semitone; close: tenths of an octave down, close_t: tens of ms) */
typedef struct { uint8_t lo, hi; } dk_roam_t;                               /* roam, tempo */
typedef struct {
    uint8_t width, kick, pulse, hats;
    uint16_t clk_lo, clk_hi, ratchet;
    uint8_t snare;
    uint16_t bst_lo, bst_hi;
    uint8_t perc, w_fsk, w_morse, w_data, w_dial, lead, bl_high, bl_flip, line, loose;
} dk_sig_t;                                                                 /* signals */
#ifdef EN_HOST
extern const dk_sig_t *en_sig_test;             /* the host's tests: these signals for every style (0: each style's own) */
#endif
typedef struct { uint8_t levels, pump, pad_verb, floor, mood; int8_t swing; } dk_copy_t;   /* copy (mood: a P_*, 255 none) */

/* ------------------------------------------------------------------------- the engine's constants --- */
/* the tracks, a bit each (EN_TR_*'s order): arrangement.parts' out, drums.mix_fader */
#define DK_T_KICK 1
#define DK_T_HATS 2
#define DK_T_SNARE 4
#define DK_T_PERC 8
#define DK_T_BASS 16
#define DK_T_ACID 32
#define DK_T_PAD 64
#define DK_T_PLUCK 128
#define DK_KEEP 255                              /* a part's pattern: the one playing */
#define DK_NPART 5
#define DK_BL_NBANK 12                           /* bass.bank: home, answer and turn, DK_BL_SET figures each */
#define DK_BL_NMAIN 8
#define DK_BL_SET 4
#define DK_BL_OFF (-128)                         /* a bass figure's rest ("-") */
#define DK_KACC_FAMILY 255                       /* drums.kick_accent.phrase_pct "kit": the kit family's chance */
/* drums.step_mods, a bit each (amb.c en_mod: a byte a lane step, ratchet | push << 3 | level << 6) */
enum { DKM_SOFT_OFFHAT = 1, DKM_ACCENT_BACKBEAT = 2, DKM_ACCENT_ONE = 4, DKM_LATE_SNARE = 8, DKM_HAT_ROLL = 16, DKM_GHOST_HATS = 32, DKM_FLAM_PERC = 64,
       DKM_ACCENT_OFFHAT = 128, DKM_DRILL_HATS = 256, DKM_STUTTER = 512, DKM_LATE_KICK = 1024, DKM_SOFT_SNARE = 2048,
       DKM_ACCENT_THREE = 4096, DKM_WRITTEN_GHOSTS = 8192 };

/* the knobs FLIP and CHANGE roam, in the order of each style's roam ranges (presets: roam) */
#define DK_ROAM_KNOBS { \
    P_BRIGHT, P_DETUNE, P_PE_ATK, P_PE_HOLD, P_PE_REL, P_PL_DEPTH, P_PL_RATE, P_MOTION,   /* the pad */ \
    P_DR_CUT, P_DR_RES, P_DE_DEC, P_BL_LEN, P_BL_MOVE, P_BL_GLIDE,   /* the bass */ \
    P_AC_CUT, P_AC_DENS, P_AC_RES, P_AC_ENV, P_AC_DEC, P_AC_SLIDE,   /* the lead */ \
    P_CM_DENS, P_CM_DEC, P_CM_VU, P_CM_MOTIF, P_CM_LEAP,   /* the pluck */ \
    P_DRIVE, P_LK_KICK, P_LK_SNARE, P_LK_HAT, P_SWING, P_GHOST, P_HUMAN, P_DR_GEN,   /* the drums */ \
    P_REVERB, P_ECHO, P_SIZE, P_SEND, P_SEND1, P_SEND2, P_SEND3, P_SEND4, P_PAN, P_PAN1, P_PAN2, P_PAN3, P_PAN4,   /* the space */ \
}
