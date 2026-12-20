/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument: HYP-1, hypnotic techno and acid for the FM-1 (a fork of AMB-1), built like a small
 * modular: generative voices you shape over time, over drums you sequence. The voices draw on one pool
 * of notes (a scale) and one chord that drifts slowly through it:
 *
 *   PAD     four breathing voices (Rhodes or Voices), each breath its own envelope (attack, hold, release,
 *           rest) and the chord forming and dissolving through them; an LFO on its filter, level, pan or pitch.
 *   NOISE   a bed of noise in eight colours (white to black), filtered, pumping with the kick.
 *   DRONE   three detuned saws and a sub-octave through a 24 dB low-pass, on the chord's root; an envelope
 *           on its filter (on each chord, or every 1 .. 8 bars) and an LFO (16 bars, a sine, by default).
 *   ACID    a generative 303-style line: a loop of 1 .. 16 sixteenths of chord tones with accents and
 *           slides, a resonant low-pass with an envelope; MUTATE re-rolls its steps as it goes.
 *   DRUMS   a sixteen-step sequencer, six lanes (kick, snare, clap, closed hat, open hat, perc), six
 *           patterns; a new pattern waits for the end of the bar. The kick ducks everything else.
 *
 * The sections are the player's: a breakdown, a build, the drop (en_section). Over it all the ARC, a slow
 * tide between sparse and full (MOTION). Then a tempo-synced tape echo and an Echoplex, Dattorro's plate,
 * and the held performance effects (en_fx).
 *
 * Threads: en_render() runs in the audio interrupt. Everything else posts commands, which the render
 * drains at the start of a block; the state below marked (UI) is written by the render and only read
 * elsewhere (the drum patterns, en_pats, are the exception: the UI edits them, the render reads them).
 * Float only, no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define EN_SR 44100.0f
#define EN_NDRUM 6                     /* the drum lanes: kick, snare, clap, closed hat, open hat, perc */
#define EN_NLANE EN_NDRUM
#define EN_NPAT 6                      /* drum patterns */
#define EN_NSTEP 16
#define EN_NPAD 4                      /* pad voices */
#define EN_NTHEME 6                    /* the screen's colour themes (the UI's; kept with the settings) */
#define EN_NSTYLE 5                    /* the old styles (before 1.0.27): a stored piece's is turned into sounds
                                        * and a kit (en_style_sounds); they were kits 0..4 */
#define EN_NSOUND 30                   /* the sounds each of pad and drone can play */
#define EN_NACID 37                    /* the acid's (more: supersaws, CZs, minis) */
#define EN_NFMFACT 48                  /* the DX7 voices of fm6.inc built in */
#define EN_NUSER 2                      /* and the ones the player loads (SysEx, en_user_voice), after them */
#define EN_NCMFM (EN_NFMFACT + EN_NUSER)   /* the counter-melody's six-operator FM sounds: after the plain ones */
#define EN_NCMDRAW (12 + EN_NCMFM)     /* the pluck sounds a draw outside the styles' pools ranges over */
#define EN_NCMSND (EN_NCMDRAW + 1)     /* the counter-melody's sounds: then FOG PIANO, the felt piano, reached by a style's pool or by hand */
#define EN_NCMSTYLE 6                  /* its styles */
#define EN_NKIT 22                      /* the sounds each drum (kick, snare + clap, hats, perc) can play */
enum { EN_V_PAD, EN_V_DRONE, EN_V_ACID, EN_V_PLUCK, EN_V_ARP, EN_V_DRUM };   /* the voices the keys can play (en_note); EN_V_DRUM's note: a lane (EN_NDRUM) | semitones up << 3 */

/* modes: pools relative to the root (bit i: root + i semitones) */
enum { MODE_IONIAN, MODE_DORIAN, MODE_PHRYGIAN, MODE_LYDIAN, MODE_MIXOLYDIAN, MODE_AEOLIAN, MODE_PENT_MAJ,
       MODE_PENT_MIN,
       /* DARK-1: the dark scales, after the original eight so a stored mode number keeps its meaning */
       MODE_LOCRIAN, MODE_HARM_MIN, MODE_PHRYG_DOM, MODE_DBL_HARM, MODE_WHOLE_TONE, MODE_BLUES_MIN,
       /* 1.0.2: Hungarian minor, Neapolitan minor, the diminished (whole-half) scale, Persian */
       MODE_HUNG_MIN, MODE_NEAP_MIN, MODE_DIMIN, MODE_PERSIAN,
       /* the microtonal scales: a twelve-tone pool with each pitch class retuned in cents (mtof); every mode before them is twelve-tone */
       MODE_JUST_MAJ, MODE_JUST_MIN, MODE_SEPTIMAL, MODE_RAST, MODE_BAYATI, MODE_SLENDRO, MODE_PELOG, EN_NMODES };
extern const char *const EN_MODE_NAME[EN_NMODES];
extern const uint16_t EN_MODE_POOL[EN_NMODES];
extern const char *const EN_NOTE_NAME[12];
extern const char *const EN_LANE_NAME[EN_NLANE];
extern const char *const EN_PAD_SOUND[EN_NSOUND], *const EN_DRONE_SOUND[EN_NSOUND], *const EN_ACID_SOUND[EN_NACID];
extern const char *const EN_KIT_NAME[EN_NKIT];
extern const char *EN_CM_SOUND[EN_NCMSND];     /* (the user voices' names change as they are loaded) */
extern const char *const EN_CM_STYLE[EN_NCMSTYLE], *const EN_CM_RATE[5];
/* the player's own DX7 voices: up to EN_NUSER, 128-byte packed records (the DX7's bulk-dump format: a 32-voice bank is 32 of them). en_user_voice may be
 * called from the main loop; the engine takes the voice between chunks. Slots fill in order (a slot may be replaced, or appended at en_user_count()). */
int en_user_voice(int slot, const uint8_t *packed128);   /* 1 taken; 0 not (busy, or slot past the end) */
void en_user_clear(void);                      /* all of them gone */
int en_user_count(void);                       /* how many are loaded */
int en_user_next(void);                        /* the slot a single voice goes to: the next free one, or the last when all are in use */
int en_ncm_snd(void);                          /* how many pluck sounds can be chosen now: the plain ones, the built-in DX voices, the loaded ones (FOG PIANO, the last, is not counted) */
const uint8_t *en_user_get(int slot);          /* a loaded voice's 128 bytes (to store) */
void en_voice_unpack(const uint8_t *packed128, uint8_t *voice155);   /* the DX7's two formats: for single-voice dumps (155 bytes and a 0 after the name: 156) and the tests */
void en_voice_pack(const uint8_t *voice155, uint8_t *packed128);
extern volatile float en_cm_level;             /* the counter-melody's level, for the screen */
void en_style_sounds(int16_t *par);             /* a piece stored with a style (before 1.0.27): its sounds and
                                                 * kit set as the style had them, the style cleared */

/* parameters: value ranges in en_param_info() */
enum {
    P_PAD, P_ACID, P_BASS, P_PULSE, P_NOISE,              /* the layers' levels (the drone, the drums, and the vinyl) */
    P_TEMPO, P_EVOLVE, P_MOTION, P_DRIFT,                 /* tempo */
    P_BRIGHT, P_PADTONE, P_DETUNE,                        /* pad */
    P_PE_ATK, P_PE_HOLD, P_PE_REL, P_PE_REST,             /* pad envelope (the breath) */
    P_PL_RATE, P_PL_DEPTH, P_PL_SHAPE, P_PL_DEST,         /* pad LFO */
    P_NZ_COLOR, P_AC_EVERY, P_NZ_PUMP,                    /* the vinyl (P_NOISE is its level): its wear, (P_AC_EVERY sits here because the bank is full: the acid's answer, every 2nd .. 8th time round), how hard the kick ducks it */
    P_BASSOCT, P_DR_CUT, P_DR_RES,                        /* drone */
    P_DE_TRIG, P_DE_ATK, P_DE_DEC, P_DE_AMT,              /* drone envelope */
    P_DL_RATE, P_DL_DEPTH, P_DL_SHAPE, P_DL_DEST,         /* drone LFO */
    P_AC_CUT, P_AC_RES, P_AC_ENV,                         /* acid */
    P_AC_DEC, P_AC_ACC, P_AC_SLIDE, P_AC_WAVE,            /* acid envelope */
    P_AC_DENS, P_AC_LEN, P_AC_RANGE, P_AC_MUT,            /* acid line */
    P_AC_OCT,                                             /* OCT- / OCT+ */
    P_DRIVE, P_SWING, P_PATTERN,                          /* drums */
    P_LANE,                                               /* each lane's level, tune, decay: P_LANE + 3 * lane + 0..2 */
    P_ECHO = P_LANE + 3 * EN_NLANE, P_ETIME, P_REVERB, P_SIZE,   /* space */
    P_ROOT, P_MODE, P_TUNE, P_MIDI, P_THEME,              /* global (the mode on ALGORITHM) */
    P_STYLE,                                              /* kept for the bank's layout: a piece stored before
                                                           * 1.0.27 has its style here (read once, then 0) */
    P_LINKS, P_LK_KICK, P_LK_SNARE, P_LK_HAT, P_LK_PERC,  /* the drums into the voices: P_LINKS 1 (the amounts are the switch);
                                                           * kick > drone, snare and clap > pad, hats > acid
                                                           * accents, perc > the acid's clock */
    P_OCT, P_PAD_OCT,                                     /* the whole song's octave; the pad's (OCT- / OCT+;
                                                           * the drone's is P_BASSOCT, the acid's P_AC_OCT) */
    P_DR_INST,                                            /* the drone's sound (the pad's: P_PADTONE, the acid's:
                                                           * P_AC_WAVE) */
    P_KIT_KICK, P_KIT_SNARE, P_KIT_HAT, P_KIT_PERC,       /* the kit: each drum's sound (snare: and the clap;
                                                           * hats: closed and open) */
    P_DR_GEN, P_BLANK, P_FREE_3,                          /* the drum slots' refills' tops drawn by the generator, % (the rest the style's own figures:
                                                           * en_pat_roll; a stored 0, as before it, is the style's figures alone); the composer off
                                                           * (1: every part empty until the player records into it; the player's, stored in the glob,
                                                           * a piece's stored value ignored); free: kept so a stored piece keeps its layout */
    P_CHORD, P_VOICING,                                   /* the pad's chords: their kind (EN_CH_*), close or
                                                           * open (drop 2) */
    P_DD_CHANGE, P_DD_EVERY, P_DD_POOL, P_DD_MUTATE,      /* drum drift: the patterns change by themselves (Off,
                                                           * Next, Random), when (with the chord, or every 4-64
                                                           * bars), from patterns 1..pool, a fill the bar before;
                                                           * and mutate (Off, Shift, Morph): hits move, come, go */
    P_CM_LVL, P_CM_SND, P_CM_DENS, P_CM_OCT,              /* the counter-melody (PLUCK): level, sound, density, octave */
    P_CM_DEC, P_CM_STYLE, P_CM_RATE, P_CM_RANGE,          /* decay, style (up, down, ..), rate (1/4, 3/16, 1/8, 1/16, 1/2), range in octaves */
    P_PROB, P_PROB1, P_PROB2, P_PROB3, P_PROB4, P_PROB5,  /* each drum lane's chance a hit sounds (P_PROB + lane), 100 always: thinned from the sequencer */
    P_PAN, P_PAN1, P_PAN2, P_PAN3, P_PAN4,                /* the mixer: each layer's place (pad, drone, acid, pluck, drums; 50 the middle) */
    P_SEND, P_SEND1, P_SEND2, P_SEND3, P_SEND4,           /* and how much of it goes to the echo and the reverb (50 as it was) */
    P_FREE_4,                                             /* free, likewise */
    P_RV_TYPE, P_RV_DAMP, P_RV_PRE, P_RV_X,               /* the reverb: Plate / Shimmer / Gated, its damping, its predelay, and the type's own amount (the shimmer's, the gate's hold) */
    P_PL_CHO,                                             /* the pad's ensemble chorus: three modulated delays a side, how much of them */
    P_MC_RATIO, P_MC_THR, P_MC_MAKE, P_ML_CEIL,           /* the master bus: compressor ratio (Off .. 10:1), threshold, make-up gain, and the limiter's ceiling */
    P_LLEN, P_LLEN1, P_LLEN2, P_LLEN3, P_LLEN4, P_LLEN5,  /* each drum lane's length in steps (P_LLEN + lane), 16 the bar: shorter ones run against it (polymeter) */
    P_DENS, P_DENS1, P_DENS2, P_DENS3, P_DENS4, P_DENS5,  /* each drum lane's busyness (P_DENS + lane): 50 plays the pattern as written, less takes the least important hits out, more puts hits on the most important empty steps (the pattern itself is never edited) */
    P_LSRC, P_LSRC1, P_LSRC2, P_LSRC3, P_LSRC4, P_LSRC5,  /* the pattern each lane plays (P_LSRC + lane): 0 follows the piece's pattern, 1..6 holds that pattern's lane (from the next bar) */
    P_CH_LOOP,                                            /* the progression: 0 a fresh walk, 1..3 the last 2, 4 or 8 chords repeat, 4..6 the same with now and then one drawn anew */
    P_AC_RESP,                                            /* the acid's answer: every second time round the line is transformed (type * 5 + direction: 0 off; types 1 octave, 2 fifth, 3 third (in the scale), 4 mirror, 5 reverse, 6 rotate, 7 sparse, 8 accents; direction 0 .. 4: down 2, down, same, up, up 2) */
    P_BL_MODE, P_BL_LEN, P_BL_MOVE, P_BL_GLIDE,           /* the drone as a bass line: its mode (0 drone, 1 root on the genre's rhythm, 2 on the kick, 3 eighths, 4 off-beat, 5 walking, 6 the genre's riff), how long a note holds, how much it moves (octaves, fifths, approach notes), its glide */
    P_CM_VU, P_CM_LOOP, P_CM_LEAP,                        /* the pluck's deja vu: how often a note is the one the loop heard last time round (0 always new .. 100 locked), the loop's length in notes (4, 8, 16, 32), and how often a new note leaps an octave */
    P_AC_CHG,                                             /* what the acid's Mutate changes: 0 everything, 1 the notes, 2 the rhythm, 3 the accents and slides */
    P_PAD_COMP,                                           /* the pad's comping: 0 auto (a stab sound plays its genre's rhythm), 1 hold (never stabs), 2 .. 8 stabs on a rhythm (off-beat, on-beat, 3-3-2, Charleston, syncopated, sparse, eighths) */
    P_GHOST, P_ACCENT, P_HUMAN,                           /* the feel: how often the genre's ghost notes sound (snare, kick), how much the steps' accents and ghosts (en_mod levels) count (50 as marked), and a little looseness in time and velocity */
    P_CHAIN, P_SLICE, P_TIME,                             /* the phrase: a chain of patterns by bar (0 off, 1 .. 9 a preset), a slice permutation of the drum steps (0 off, 1 .. 8, 9 a new one each fourth bar), the pattern's time (0 normal, 1 half, 2 double) */
    P_COND, P_COND1, P_COND2, P_COND3, P_COND4, P_COND5,  /* each drum lane's condition (P_COND + lane): 0 always, 1 odd bars, 2 even bars, 1 of 4, 4 of 4, 1 of 8, fill bars only, not in fills */
    P_AC_LOCK,                                            /* the acid line held: 0 free (it evolves with Mutate, a new one with each piece), 1 frozen (as it is: Mutate leaves it, and it is stored with the piece) */
    P_CM_MOTIF,                                           /* the pluck's motif (0.14.9): how often a bar of an 8-bar phrase develops the phrase's first bar (its rhythm and intervals: sequenced, inverted, re-ended, restated) instead of inventing; 0 off */
    P_CM_LOCK,                                            /* the pluck line held (0.14.21): 0 free (deja vu's loop comes and goes), 1 frozen (the loop's first sixteen slots are the line, a sixteenth a step, stored with the piece) */
    P_NPARAMS
};
#define P_AC_CHANCE P_STYLE                           /* the acid answer's sync (0: it counts bars, 1: loops of the line); it shares the old style's slot, which only the oldest banks store */
#define P_LANE_LVL(l) (P_LANE + 3 * (l))
#define P_LANE_TUNE(l) (P_LANE + 3 * (l) + 1)
#define P_LANE_DEC(l) (P_LANE + 3 * (l) + 2)
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} en_param_t;
const en_param_t *en_param_info(int i);
void en_param_text(int i, int v, char *buf);   /* the value as the screen shows it (16 bytes) */

/* commands (main loop -> render) */
void en_init(void);
/* The experimental second core: the plate reverb as a job another core can run (see render_chunk). submit runs
 * fn(ctx) there and returns 1, or returns 0 (run it here); join returns 1 when the job is done, 0 when that core was
 * lost (its results are dropped, the reverb restarts). Without it, or after a loss, the same job runs in place. fence publishes
 * memory between the cores (the job's stages); alive says whether the other core still runs (0: join it, it is retired). */
void en_core2_attach(int (*submit)(void (*fn)(void *), void *ctx), int (*join)(void), void (*fence)(void), int (*alive)(void));
extern volatile float en_comp_gr, en_lim_gr, en_out_peak;
extern volatile uint32_t en_master_bad;           /* samples that reached the master not a number (or absurd), taken out (each heals the filters before it) */
/* the output (1.0 is full scale), for the Play screen's meter: the peak held
 * (falling 20 dB a second) and the mean square over about 300 ms */
extern volatile float en_out_pk, en_out_ms;
extern volatile float en_dbus_pk, en_bbus_pk;   /* the drum and bass buses' peaks into their clips, held until read (telemetry) */
#ifdef EN_HOST
/* the mix's peaks on its way to the master, held until read (tests/dark/fuzz_silence.mjs): the mix before the echoes, the echoes' return,
 * the reverb's return, after the master effects, after the low cuts (mid, side) */
enum { EN_PROBE_MIX, EN_PROBE_ECHO, EN_PROBE_VERB, EN_PROBE_FX, EN_PROBE_CUT, EN_PROBE_N };
extern float en_probe[EN_PROBE_N];
#endif
/* the output's recent shape, for the Play screen's street: the loudest sample of every EN_SCOPE_DIV frames (0..255 of full
 * scale), in a ring; en_scope_pos is the next slot written */
#define EN_SCOPE_N 128u
#define EN_SCOPE_DIV 110u                       /* 2.5 ms at 44.1 kHz: the ring holds about a third of a second */
extern volatile uint8_t en_scope[EN_SCOPE_N];
extern volatile uint8_t en_scope_pos;   /* the master bus now: the compressor's and the limiter's gain reduction (dB, positive), the output's peak (0..1 of full scale) */
void en_shed(int level);                       /* the load is too high: 0 none, 1 the DX voices to four and no chorus, 2 to two, 3 also no Echoplex, no vinyl noise and the cheap output clip (the UI watches the CPU and says) */
extern volatile uint8_t en_shed_level;
void en_flex_select(int pat);                  /* the Flex Beat pattern the FX_FLEX bit plays (0..EN_NFLEX-1): sent before the bit is set */
#define EN_NFLEX 27                            /* a pattern for each of the 27 keys */
void en_flx_hold(int on);                      /* a Flex Beat pad is held down (not latched): a one shot goes on, bar after bar, while it is, and ends on the bar line after it is let go */
void en_fill_next(void);                       /* a drum fill in the next bar (the auto-DJ asks one bar ahead: the fill is the last bar before the break) */
void en_intro(int secs);                       /* the intro (a setting): from Play the tracks come in one by one over this many seconds (the pad first, then hats, perc, kick, snare, bass, pluck, acid); 0 none */
extern volatile float en_intro_k;              /* how far the intro is, 0..1 (1: in, or none) */
extern volatile float en_drift_bars;           /* bars to the next chord change (the drift's), 99 when none is coming */
extern uint32_t en_c2_jobs, en_c2_lost;          /* chunks reverbed on the other core; times it was lost */
void en_set(int param, int value);
void en_pool(uint32_t pool);                   /* the scale, relative to the root (bit 0 always set) */
void en_play(int on);                          /* play / stop (the tails ring on) */
void en_next(void);                            /* the next chord: on the next bar (now while resting) */
void en_freeze(int on);
void en_seed(uint32_t s);                      /* stir some entropy into the generators (all 32 bits: the shared stream) */
void en_seed_lane(int lane, uint32_t s);       /* the same into one stream: EN_SEED_* */
enum { EN_SEED_SHARED, EN_SEED_NEWBASS };
void en_root(uint64_t root);                   /* the root of every random stream, each from the root and its label (0: each at its
                                                * constant, and the time hashes without a salt) */

/* The tree of seeds: every random stream in the engine and the UI starts from the root and its own label, never from another
 * stream, so a root replays (a test, a bug) and two roots differ. The climbs (FLIP, a CHANGE turn, the auto-DJ's plan, a regrow,
 * a new piece, NEW BASS) draw from the climb stream: the root, the stir of the controls' ticks, the climbs so far. */
enum { EN_SD_RNG = 1, EN_SD_PAD, EN_SD_FAM, EN_SD_ROLES, EN_SD_PERC, EN_SD_PLUCK, EN_SD_PHRASE, EN_SD_KICK, EN_SD_SNARE,
       EN_SD_EXP, EN_SD_FILLS, EN_SD_NEWBASS, EN_SD_STEP, EN_SD_MOTION, EN_SD_SUB, EN_SD_SIG,
       EN_SD_WANDER = 32, EN_SD_DJ, EN_SD_ARP, EN_SD_FLIP, EN_SD_CHANGE, EN_SD_REGROW, EN_SD_PIECE, EN_SD_UNIT, EN_SD_CORE, EN_SD_PRESS };
uint64_t en_mix64(uint64_t v, uint64_t label);   /* splitmix64's finaliser over the value and a label: well spread, the same each time */
uint64_t en_pressing(uint64_t root, uint64_t core);   /* the streams' root from a root and a neural core's digest (root 0: 0, every stream at its constant) */
void en_arp_cfg(int what, int v);               /* the arp's own voice: 0 sound (0: the line's own, 1..12), 1 decay, 2 level (0..100), 3 tone (0 dark, 1 darker, 2 darkest, 3 open) */
void en_note(int voice, int note, int on);      /* a key played (EN_V_*, MIDI note, on / off): its part in hand
                                                 * while playing (arrange.inc) */
void en_mute(int on);                          /* remote: silent, no MIDI out (1) or back (0), in turn */
void en_hush(int on);                          /* a store while playing: fade out (1), back in (0) */
extern volatile uint8_t en_hushed;             /* faded right out (the flash can be written) */
void en_panic(void);                           /* everything quiet, now */
void en_regrow(void);                          /* a new piece: fresh loops, the home chord */

/* the sections: a breakdown, a build, the drop, each taken on the next bar. A breakdown lasts until
 * a build (four bars, then the drop) or a drop is asked for; a build cut short by a drop drops. */
enum { EN_SEC_GROOVE, EN_SEC_BREAK, EN_SEC_BUILD };
enum { EN_CMD_BREAK, EN_CMD_BUILD, EN_CMD_DROP, EN_CMD_INTRO, EN_CMD_A, EN_CMD_B, EN_CMD_C, EN_CMD_OUTRO };
/* the groove's parts (EN_CMD_INTRO .. EN_CMD_OUTRO, from a breakdown or a build by way of the drop): each leaves some tracks out and plays a
 * pattern, from the style's DK_PART_TABLE */
enum { EN_PART_INTRO, EN_PART_A, EN_PART_B, EN_PART_C, EN_PART_OUTRO };
void en_section(int cmd);
extern volatile uint8_t en_sec;                /* the section now: EN_SEC_* (UI) */
extern volatile uint8_t en_part;               /* the groove's part now: EN_PART_* (UI) */
extern volatile uint8_t en_open_left;          /* the style's opening (its INTRO part from Play, or as it comes in) has this many bars to go; 0: none (UI: the DJ waits, the countdown) */
void en_open(void);                            /* a style or a piece comes in while playing: its opening from the next bar, if it has one and the Intro setting is off */
/* the drop systems: the build and the drop the engine has picked from the style's (DK_MOVE_TABLE), as a breakdown or a build begins */
enum { EN_BM_SUBOUT, EN_BM_SWEEP, EN_BM_RISER, EN_BM_STUTTER, EN_BM_STRIP, EN_BM_CALL, EN_BM_CLOSE, EN_NBM };
enum { EN_DM_SLAM, EN_DM_DROPOUT, EN_DM_TAPESTOP, EN_DM_HALF, EN_DM_BLOOM, EN_DM_NEWBASS, EN_NDM };
extern volatile uint8_t en_build_move, en_drop_move;   /* (UI) */
extern volatile uint8_t en_newbass;            /* NEW BASS: the bass sound the drop took, + 1; the UI keeps it as a FLIP's and clears this */
void en_moves_reroll(void);                    /* FLIP in a breakdown or a build: another build and drop */
enum { EN_FS_ACID, EN_FS_BASS, EN_FS_CHORDS, EN_FS_PLUCK };
void en_flip_seq(int what);                    /* FLIP's sequence moves: a new acid line, fresh bass figures, a new chord walk, a new pluck line */
/* the bass filter's type: by its sound (each bass sound has its own), or one for every sound */
enum { EN_BF_SOUND, EN_BF_LP24, EN_BF_LP48, EN_BF_LADDER, EN_BF_N };
extern const char *const EN_BF_NAME[EN_BF_N];
void en_bass_filter(int type);
/* the sub motion's depth (the piece's, the Bass page's Sub move): 0 a solid wall .. 100 the style's whole motion */
void en_sub_depth(int pct);
/* the Bass page's picture, this bar's motion as planned: each beat's cells (sub: move << 4 | length; wobble: shape << 4 | cycle;
 * returns 0 for a style with no sub motion), then the bar at s sixteenths in (the sub's level in dB and pitch in semitones, the
 * top's wobble 0 .. 1 before its depth) */
int en_bass_motion_cells(uint8_t sub_cells[4], uint8_t wob_cells[4]);
void en_bass_motion_at(const uint8_t sub_cells[4], const uint8_t wob_cells[4], float s, float *db, float *st, float *wob);
/* the bass level is set for home, the sound playing when the piece is taken up: after the piece's parameters (project_apply) or after
 * its level is moved to the sound playing (a store). A sound swapped in after plays at home's loudness */
void en_bass_home(void);
int en_bass_swap_db(int g, int home, int snd); /* the dB a sound snd plays at, home's level in style g (0 when either is no sound) */
int en_chords_pack(uint8_t *b4);               /* the last eight chords heard, oldest first, a nibble each (15: none); returns how many */
void en_chords_seed(const uint8_t *b4);        /* a stored set (as packed): the next regrow's progression loop starts from it */
void en_prog(const uint8_t *b4);               /* the player's progression (as packed: a scale degree a bar, 15 ends it): from the next bar line every
                                                * bar plays its chord, the walk off; NULL: the walk again from the chord playing */
void en_prog_set(int k, int d);                /* bar k of the progression is degree d (the bar playing: the chord now) */
extern volatile uint8_t en_prog_n, en_prog_pos;   /* the progression's bars (0: none) and the bar playing */
#define EN_BL_STEPS 16
void en_bass_line(int s, int v, int tie);      /* the player's bass line, step s: v semitones from the chord's root + EN_BL_ZERO (0 a rest), tie: the
                                                * step goes on with the note before it */
void en_bass_line_on(int on);                  /* the bass plays the player's line (its mode's off) */
#define EN_BL_ZERO 32
void en_fill_kind(int kind);                   /* a fill in the next bar: 0 the style's pick, 1..5 RUSH DRAG STUMBLE DROPOUT SPLIT, 6 the kick out, 7 THIN,
                                                * 8 STUTTER, 9 ROLL */
extern volatile uint8_t en_sec_bars;           /* a build's bars left, 0 otherwise (UI) */
extern volatile uint8_t en_trk_quiet;          /* the tracks (a bit each, EN_TR_*) silent now: muted by hand or Wander, left out by the part or a move, soloed out (UI) */
extern volatile uint8_t en_cm_note, en_cm_count;   /* the pluck's last note, and a count of its notes (UI) */
extern volatile uint8_t en_sec_req;            /* a command waiting for the bar: EN_CMD_* + 1, or 0 (UI) */

/* performance effects, held: one bit each, all at once as a mask (the UI sends it every frame). The
 * tracks, for mute and solo: kick; hats (closed and open); snare (snare and clap); perc; drone; acid;
 * pad (and the vinyl). The FX menu holds the four drums' mutes; every track's mute and solo, latched,
 * is en_trk (GLO held, on the keys). Bits 59..62 are spare; 63 is the UI's "no effect". */
enum {
    FX_RPT2, FX_RPT4, FX_RPT6, FX_RPT8, FX_RPT16, FX_RPT32,   /* beat repeat: the last 1/2 .. 1/32 note, looped */
    FX_REV, FX_STOP,                                          /* reverse; tape stop */
    FX_MUTE_KICK, FX_MUTE_HATS, FX_MUTE_SNARE, FX_MUTE_PERC,  /* the drums' mutes (momentary) */
    FX_LP, FX_HP,                                             /* the filters closing in */
    FX_GATE16, FX_GATE8, FX_GATEX,                            /* a trance gate on the synths: 1/16, 1/8, a pattern */
    FX_THROW, FX_FILL,                                        /* an echo throw; a drum fill */
    FX_PHASER, FX_FLANGER, FX_TAPE,                           /* a phaser; a flanger; tape wow and flutter */
    FX_ROLL, FX_PUMP, FX_RISER, FX_VINYL,                     /* a roll that speeds up; a sidechain pump; a build; vinyl dust */
    FX_SCATTER, FX_BRAKE, FX_SPIN, FX_HALF,                   /* the last slices shuffled; a vinyl brake; a spin-back; half time */
    FX_SWEEP,                                                 /* a filter swept in time with the tempo */
    FX_SCRATCH, FX_FREEZE, FX_RVSWELL, FX_RING,               /* an automatic scratch; a granular freeze; a reverse swell; a ring modulator */
    FX_RPT8T, FX_RPT16T,                                      /* beat repeats in triplets: 1/8, 1/16 */
    FX_FLEX,                                                  /* Flex Beat: one bit; the pattern (a one-bar table, en_flex_step) is en_flex_select's */
    FX_SUBOUT, FX_SPIRAL, FX_SPLASH, FX_SPARE4, FX_SPARE5, FX_SPARE6, FX_SPARE7,   /* the sub cut; the echo's spiral; the snare's splash; eleven bits free */
    FX_SPARE8, FX_SPARE9, FX_SPARE10, FX_SPARE11, FX_SPARE12, FX_SPARE13, FX_SPARE14,
    FX_TALK, FX_WAH,                                          /* a vowel filter sweeping across everything; an auto-wah that follows the loudness */
    FX_HATROLL, FX_HATTRIP, FX_SNROLL, FX_FLAM, FX_DBLKICK,   /* drum rolls (held): the hats in 32nds; in triplets; a snare roll; flams on snare and clap; a double kick */
    EN_NFX = 64                                               /* the mask is 64 bits: FXB(bit) */
};
#define FXB(x) (1ull << (x))
enum { EN_TR_KICK, EN_TR_HATS, EN_TR_SNARE, EN_TR_PERC, EN_TR_DRONE, EN_TR_ACID, EN_TR_PAD, EN_TR_PLUCK, EN_NTRACK };
extern const char *const EN_FX_NAME[EN_NFX];   /* short names, for the screen */
void en_fx(uint64_t mask);
void en_trk(uint32_t mute, uint32_t solo);     /* the tracks' mutes and solos, a bit a track (EN_TR_*), latched */
extern volatile uint8_t en_hand, en_hand_lanes; /* the parts in hand (EN_TR_* bits): played from the keys, until a phrase after the last note;
                                                   en_hand_lanes the drum lanes (EN_NDRUM) yielding to the player's hits */
void en_sitout(uint32_t tracks);                /* the tracks CHANGE sits out, a bit a track: they thin out by the bar and come back the same way */
void en_mix_in(uint32_t tracks);                /* a mix: the tracks the incoming piece plays now, a bit a track; the groove's part leaves them in (0: none) */
void en_take(uint32_t take, uint32_t owned);    /* the parts a take writes into (in hand while it does, and a phrase after), and the parts whose line is the
                                                   player's recording (EN_TR_* bits): in hand, a recorded line plays on and its lanes never yield */
void en_gate_pat(uint32_t steps);              /* the pattern gate (FX_GATEX): bit s, step s of its loop open */
/* the effects'' settings (the player''s, not a piece''s; not stored): en_fxs(i, v). Gate: the loop''s length in
 * sixteenths (2..16; the pattern, en_gate_pat, repeats every that many: 12 or 10 against a bar of 16 is a
 * polymeter), the tracks it closes (a bit a track, EN_TR_*), how far it closes them (0..100); the rest 0..100:
 * the phaser''s rate, depth, feedback and mix; the flanger''s; the vinyl''s level, crackle (pops a second),
 * hiss and tone. */
enum {
    EN_FXS_GX_LEN, EN_FXS_GX_TGT, EN_FXS_GX_DEPTH,
    EN_FXS_PH_RATE, EN_FXS_PH_DEPTH, EN_FXS_PH_FB, EN_FXS_PH_MIX,
    EN_FXS_FL_RATE, EN_FXS_FL_DEPTH, EN_FXS_FL_FB, EN_FXS_FL_MIX,
    EN_FXS_VN_LEVEL, EN_FXS_VN_CRACK, EN_FXS_VN_HISS, EN_FXS_VN_TONE,
    EN_FXS_TP_WOW, EN_FXS_TP_FLUT, EN_FXS_TP_DRIVE, EN_FXS_TP_DULL,      /* the tape: slow wobble, flutter, drive, dullness */
    EN_FXS_RL_START, EN_FXS_RL_END, EN_FXS_RL_TIME, EN_FXS_RL_SWELL,     /* the roll: its first and last rate (0..6: 1/2 .. 1/32, 1/64),
                                                                          * beats at each (0..3: 1/2, 1, 2, 4), its swell */
    EN_FXS_PM_DEPTH, EN_FXS_PM_REL, EN_FXS_PM_RATE, EN_FXS_PM_TGT,       /* the pump: depth, release, its period (0..3: 1/2 note,
                                                                          * 1/4, 1/8, 1/16), the tracks (a bit a track) */
    EN_FXS_RS_TIME, EN_FXS_RS_FILT, EN_FXS_RS_WASH, EN_FXS_RS_ECHO,      /* the riser: time to the top, high-pass, reverb, echo */
    EN_FXS_SC_CHAOS, EN_FXS_SC_REV, EN_FXS_SC_SIZE, EN_FXS_SC_LEN,       /* the scatter: how many slices move, how many play backwards,
                                                                          * the slice (0..2: 1/32, 1/16, 1/8), how many slices (2..8) */
    EN_FXS_BR_TIME, EN_FXS_BR_BACK, EN_FXS_BR_RET, EN_FXS_BR_DULL,       /* the brake and the spin-back: time to stop, the spin-back's speed,
                                                                          * time to spin back up, how dull it goes as it slows */
    EN_FXS_HF_SPEED, EN_FXS_HF_SLIDE,                                    /* half time: its speed (0..2: x1.5, x2, x4), the slide into it */
    EN_FXS_SW_RATE, EN_FXS_SW_DEPTH, EN_FXS_SW_RESO, EN_FXS_SW_TYPE,     /* the sweep: its period (0..4: 2 bars, 1 bar, 1/2, 1/4, 1/8),
                                                                          * how far (to 7 octaves), resonance, low-pass / high-pass / band-pass (0..2) */
    EN_FXS_SR_EVERY, EN_FXS_SR_REACH, EN_FXS_SR_STYLE,                   /* the scratch: its period (0..3: 1/4, 1/8, 1/16, 1/32 note), how much of
                                                                          * the past it works (0..3: 1/16, 1/8, 1/4, 1/2 note), baby or pull (0..1) */
    EN_FXS_FZ_SIZE, EN_FXS_FZ_SPREAD, EN_FXS_FZ_GRAINS,                  /* the freeze: grain size, how far back it draws, how many grains (0..3: 1..4) */
    EN_FXS_RV_LEN, EN_FXS_RV_MIX,                                        /* the reverse swell: its length (0..2: 1/2, 1, 2 beats), how much it replaces */
    EN_FXS_RM_FREQ, EN_FXS_RM_MIX,                                       /* the ring mod: its tone (40 .. 800 Hz), its mix */
    EN_FXS_FX_QUANT, EN_FXS_FX_MODE, EN_FXS_FX_MIX,                      /* Flex Beat: when it starts (0 off, 1 beat, 2 bar), one shot (0) or loop (1), its mix (0..100) */
    EN_FXS_TK_RATE, EN_FXS_TK_DEPTH, EN_FXS_TK_RESO, EN_FXS_TK_MIX,      /* talk: its period (0..4: 2 bars .. 1/8), how far through the vowels, resonance, mix */
    EN_FXS_WH_SENS, EN_FXS_WH_RANGE, EN_FXS_WH_RESO, EN_FXS_WH_MIX,      /* wah: how it follows the loudness, how far it sweeps, resonance, mix */
    EN_FXS_FREE0, EN_FXS_FREE1, EN_FXS_FREE2, EN_FXS_FREE3,              /* unused: four stored settings, kept so the settings record keeps its layout */
    EN_FXS_RP_PITCH, EN_FXS_RP_DECAY, EN_FXS_RP_GATE, EN_FXS_RP_REFRESH,   /* the beat repeats (0.14.10): the pitch reached over four beats held (0..24: -12..+12 semitones), a decay a repeat (0..100: 0..6 dB), the gate (0..3: all, 3/4, half, a quarter of the slice), the slip refresh (0 off, 1 each beat, 2 each bar: the slice is the newest again) */
    EN_NFXS
};
#define EN_FXS_DEFAULTS {16, 0xF0, 100, 40, 80, 55, 100, 35, 50, 50, 70, 40, 45, 40, 45, \
                         70, 45, 20, 50, 3, 5, 1, 0, 88, 35, 1, 0xF0, 56, 100, 100, 0, \
                         60, 25, 1, 4, 55, 50, 30, 50, 1, 30, 3, 70, 55, 0, \
                         1, 2, 0, 50, 60, 2, 1, 70, 45, 100, 2, 0, 100, 1, 70, 60, 100, 60, 60, 55, 100, 0, 1, 1, 80, \
                         12, 0, 0, 0}
extern const int16_t EN_FXS_DEF[EN_NFXS];
void en_fxs(int i, int v);
uint8_t en_flex_step(int pat, int step);       /* Flex Beat pattern pat (0..EN_NFLEX-1), step 0..15: e | rev << 4 | mute << 5 | div << 6 (e 15: live) */
extern volatile uint8_t en_flx_state;          /* 0 idle, 1 armed, 2 playing */
extern volatile uint32_t en_flx_done;          /* one shots played out so far */
void en_spectrum(float *out, int nb);          /* the master's spectrum, nb bands (70 Hz .. 10 kHz), each 0..1: for the screen */
/* the FX knobs: 0 filter (-50 low-pass .. +50 high-pass, 0 off), 1 crush, 2 throw, 3 wash (0..100) */
enum { EN_FXK_FILTER, EN_FXK_CRUSH, EN_FXK_THROW, EN_FXK_WASH, EN_NFXK };
void en_fxk(int k, int v);
/* the MIX fader (the player's, not stored): 0..100, 50 the full mix; right of it the tonal parts fade, left of it the drums (the style's
 * drums: DK_MIX_DRUMS_TABLE). The faded parts play on, their sends with them */
void en_mix(int pos);
#ifdef EN_HOST
int en_trk_gain(int t);                        /* the host simulator: track t's gain now, 0..100 */
int en_mix_gain(int t);                        /* ... and the MIX fader's share of it, 0..100 */
int en_deg(void);                              /* ... the chord's scale degree now */
int en_bass_line_playing(void);                /* ... the bass plays the player's line */
extern uint32_t en_drum_hits, en_fill_hits, en_fill_off;   /* drum hits sounded; a fill's hits, and those off the sixteenths */
extern uint32_t en_fill_aimed, en_fill_away;   /* the composer off: a fill's main hits, and those not on or next to a recorded step */
extern uint8_t en_fill_lane;                   /* the lane the last fill played */
extern uint32_t en_fill_kinds[10];             /* the fills played, by kind (en_fill_kind's numbers) */
extern uint32_t en_ohat_chokes;                /* the closed hat's hits that choked the open hat (none where the style plays a ride) */
extern uint32_t en_thin_cut, en_thin_keep, en_thin_gated;   /* in a THIN: the other lanes' hits sounded, the kick's, snare's and clap's, the hits it stopped */
extern uint32_t en_rec_extra, en_rec_away;     /* the composer off: hits on steps the player did not record, and those not next to a recorded one */
extern uint32_t en_ghost_hits, en_ghost_late;  /* ghost snares sounded, and their lateness (samples) summed */
extern uint32_t en_bl_ends;                    /* the bass's phrase-end gestures played */
extern uint32_t en_acid_fired;                 /* the acid voice's notes (its own line or the bass's expansion) */
float en_bl_env(void);                         /* the bass line's top's envelope now, 0..1 */
float en_note_hz(float note);                  /* a MIDI note's frequency as the voices play it: the root, the scale's tuning, Tune */
float en_cm_vel(int slot);                     /* the pluck loop's velocity in slot, 0..1 (0: it rests) */
void en_ar_out(int t);                         /* the arrangement takes track t out now (EN_TR_*), until the bar line puts it back */
extern uint32_t en_bl_drops;                  /* the bass line's notes played as the phrase's drop (BR_DROP) */
extern uint32_t en_sm_moved;                  /* the chunks the sub motion moved anything in: the pitch, the sub's level, the close */
extern int en_key_lvl[EN_V_DRUM + 1], en_key_st[EN_V_DRUM + 1];   /* the last note from the keys by voice (EN_V_*): its level x 100 (the acid: its accent; the bass: its role), its step (the pluck: its slot) */
#endif
/* the signal voices (voices/signals.inc), by kind */
enum { EN_SIG_CLICK, EN_SIG_HAT, EN_SIG_BURST, EN_SIG_KICK, EN_SIG_PULSE, EN_SIG_BLEEP, EN_SIG_LINE, EN_SIG_FSK, EN_SIG_MORSE, EN_SIG_DATA,
       EN_SIG_DIAL, EN_SIG_N };
#ifdef EN_HOST
extern uint32_t en_sig_hits[EN_SIG_N], en_sig_cuts;   /* the host: the signals' events played, by kind; data events a later hit cut short */
int en_sig_shot(int voice, float *l, float *r, int n);   /* ... one event of a kind alone, n frames into l and r, every signal on */
int en_sig_plan(int l, uint32_t cyc, int ls, int written);   /* ... a lane's sparse plan at a step of a cycle (its bar), the voices quiet: its kind (0 none) */
int en_sig_click_k(void);                       /* ... the clicks' euclidean k in the plan last asked for */
#endif
int en_phrase_bar(void);                       /* the bar playing in its phrase of four, 0 .. 3 */
int en_build_bars(void);                       /* the style's build: its bars (the drop after them) */
/* MIDI clock in (core/sync.inc): the 1/16 grid follows it (6 ticks a step) while it keeps coming. t: when the message came, in frames
 * as heard, the clock en_frames counts as rendered. One caller at a time, an interrupt may be it. v: EN_CLK_POS's place, sixteenths. */
enum { EN_CLK_TICK, EN_CLK_START, EN_CLK_CONTINUE, EN_CLK_STOP, EN_CLK_POS };
enum { EN_CLK_USB = 1, EN_CLK_TRS };
void en_clock(int src, int msg, int v, uint32_t t);
enum { EN_SYNC_AUTO, EN_SYNC_OFF, EN_SYNC_USB, EN_SYNC_TRS };   /* what it follows: the input that ticks first, none, or one of them */
void en_sync(int mode);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
void en_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* MIDI out, from the render: the app sends it (USB); status, data 1, data 2 */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* state for the screen (UI) */
extern volatile uint8_t en_playing, en_frozen, en_ext;   /* en_ext: the grid follows an outside clock */
extern volatile uint8_t en_cued, en_master;    /* a start waiting for the outside clock; the clock's transport runs and its place in the bar is known */
extern volatile uint32_t en_frames;            /* frames rendered since power-on */
extern volatile uint8_t en_chord[EN_NPAD];     /* the chord's notes (MIDI), pad voices' targets */
extern volatile uint8_t en_chord_root;         /* the chord's root, MIDI pitch class 0..11 */
extern volatile uint8_t en_chord_n;            /* its distinct tones: 2 (Fifths) to 4 */
extern volatile float en_drift;                /* 0..1: how far to the next chord */
extern volatile float en_pad_level, en_bass_level;
extern volatile float en_acid_level;
extern volatile uint8_t en_acid_len, en_acid_pos;    /* the acid loop's length and step */
extern volatile uint8_t en_acid_off[EN_NSTEP], en_acid_oct[EN_NSTEP];   /* the line's steps: scale steps above the chord, the octave */
extern volatile uint16_t en_acid_slide;        /* the steps that slide into the next */
void en_acid_step(int s, int off, int oct, int gate, int accent, int slide);   /* set a step of the line (the Acid steps page); the line is then the player's, until a new piece */
void en_pluck_step(int s, int rung, int level);   /* set a step of the pluck's line (the Pluck steps page): a rung of the chord's ladder (0 .. 11) and a level (0 rest, 1 soft, 2 note, 3 accent) */
#define EN_CM_SLOTS 64                          /* the pluck's longest loop */
#define EN_CM_TAIL ((EN_CM_SLOTS - 16) * 6 / 8)  /* its steps past sixteen, packed (36 bytes) */
int en_pluck_pack(uint8_t *b12);               /* the line as stored: 16 steps of six bits (12 bytes); 0 when empty */
void en_pluck_unpack(const uint8_t *b12);      /* and back into the engine (a stored piece's frozen line) */
int en_pluck_pack_tail(uint8_t *b36);          /* the steps past sixteen, likewise (EN_CM_TAIL bytes); 0 when all rests */
void en_pluck_unpack_tail(const uint8_t *b36);
int en_scale_len(void);                        /* the notes in the scale of now (1.0.4: the dots page counts its Note knob in them) */
int en_pluck_len(void);                        /* the rungs of the pluck's ladder now (1 .. 12) */
int en_acid_midi(int s);                       /* the note acid step s sounds now (MIDI), over the chord of now: for the screen's note names */
int en_pluck_midi(int rung);                   /* the note a rung of the chord's ladder is now (MIDI), -1 if there is no chord */
extern volatile uint8_t en_cm_rung[EN_CM_SLOTS], en_cm_lvl[EN_CM_SLOTS], en_cm_pos;   /* the loop's slots: each one's rung and level (0 a rest), and the slot playing */
void en_acid_capture(int s, int note, int accent, int slide);   /* Capture: a note played by hand (MIDI) into step s, as the nearest offset and octave the chord and scale of now give; the step sounds */
int en_acid_key_accent(int s);                  /* the accent a key's note takes on line step s: the step's own if it plays, else the quarters' (1 accented) */
void en_pluck_capture(int s, int note);         /* Capture: a note (or a rest, note < 0) into slot s of the pluck's loop; the loop's slot 0 is the next bar's first step */
int en_acid_pack(uint8_t *b18);                /* the line as stored: 16 steps of nine bits (18 bytes) */
void en_acid_unpack(const uint8_t *b18);       /* and back into the engine (a stored piece's line: the next regrow keeps it) */
extern volatile uint16_t en_acid_gate, en_acid_acc;  /* its steps that play; those accented */
extern volatile float en_acid_glow;
extern volatile uint8_t en_held;              /* keys held playing the voices (en_note) */
#define EN_NPROF 10                            /* the first core's stages (render/render_mix.inc render_chunk PT): ticks summed since cleared, and the chunk count last */
extern volatile uint8_t en_bass_c1;            /* 1: the drone and the acid are rendered by the other core */
extern volatile uint8_t en_usb_fixed;          /* 1: the USB audio is rendered at unity gain (the master knob is the speakers' alone) */
extern volatile uint8_t en_fm_dy;              /* 1: the DY voices (human-made DX7 voices) stand in for the thirty DX voices */
void en_fm_set_dy(int on);                     /* sets it, and the sound names (the engine reloads the patch between chunks) */
extern int16_t *en_usb_out;                    /* where en_render writes that second output (stereo 16-bit frames, the USB stream's scale), or NULL for none this render */
extern volatile uint8_t en_chorus_c0;          /* 1: the pad's chorus runs on the first core (it decides, from its waits); */
void en_fm_float_path(int v);                  /* tests: the DX voices' MARK I on float buses (1), or integer (0, as the firmware runs it) */
void en_balance_force(int v);                  /* tests: -1 it decides, 0 / 1 as told */
extern uint32_t (*en_prof_clock)(void);        /* the firmware's tick counter, for them (0: not measured) */
extern volatile uint32_t en_prof[EN_NPROF];
extern volatile uint32_t en_prof_sm[11];     /* the chunks shorter than 256 frames: their nine stages (ticks), their count, their frames (since cleared) */
#ifndef EN_DIAG
#define EN_DIAG 0                              /* 1 (EN_DIAG=1 at build): the diagnostic frame below and its timers inside the stages (0.14.3's hunt for the fixed cost a chunk); off, the status log's first two frames stay */
#endif
#if EN_DIAG
extern volatile uint32_t en_diag[36];        /* the diagnostic frame: fourteen pieces inside the stages (ticks; all chunks, then the short ones), four chunk sizes, four pieces between chunks */
#endif
extern volatile uint32_t en_peak_stage[9], en_peak_total, en_peak_info;   /* the slowest chunk since cleared: its stage times, total (ticks) and info (step, size, moved work, shed, section) */
extern volatile uint8_t en_drum_pos;           /* the step playing (0..15) */
extern volatile uint8_t en_acid_ans;           /* this bar the acid answers (UI) */
int en_acid_preview(int step, int answer);     /* the acid line's note at a step as the call (answer 0) or an answer (P_AC_RESP's value) would play it, -1: a rest */
uint16_t en_lane_mask(int lane, int pat, int dens);   /* a lane of pattern pat as it plays at density dens (50: as written; the screen's preview too) */
extern volatile uint8_t en_lane_src[EN_NLANE]; /* the pattern each lane plays now */
extern volatile uint8_t en_lane_pos[EN_NLANE]; /* each lane's step (its own length: P_LLEN + lane) */
extern volatile float en_drum_glow[EN_NDRUM];
extern volatile uint8_t en_pat_now, en_pat_next;
extern volatile int8_t en_dd_left;             /* drum drift: bars to the change (1: the fill bar), -1 none */
extern volatile uint32_t en_dd_changes, en_dd_mutations;   /* changes made and mutations since start */      /* the pattern playing; the one waiting for the bar */
extern volatile uint8_t en_mod[EN_NLANE][16];   /* a piece's step tricks: ratchet (bits 0-2: off, x2, x3, x4, x6, flam, swell x3, swell x4), push (3-5: n/12 of a step late), level (6-7: normal, ghost, soft, accent) */
extern volatile uint16_t en_pats[EN_NPAT][EN_NLANE];   /* the patterns: bit s, a hit on step s (the UI edits) */
extern volatile uint32_t en_bars;              /* sixteenths played since start (for tests) */
extern volatile float en_arc;                  /* the arc, -1 sparse .. +1 full (times Motion) */
extern volatile uint8_t en_pulse_rest;         /* the pulse is out (a breakdown) */
extern volatile uint8_t en_pad_note[EN_NPAD];  /* the note each voice sings now (MIDI) */
extern volatile float en_pad_amp[EN_NPAD];     /* and how loud */

/* the pure parts, for the tests and the screen */
uint32_t en_euclid(int k, int n, int rot);     /* Bjorklund's pattern, as a bitmask (bit 0 = step 0) */
int en_par_global(int p);                      /* the player's, not a piece's: Tune, MIDI, Theme, the composer off */
int en_par_now(int p);                         /* the engine's own value of a parameter (what the UI has sent it: the mood's, the JAM page's hand switch) */
int en_par_sticky(int p);                      /* kept across pieces and genres: the player's, and the drum drift's settings */
int en_scale(uint32_t pool, int *steps);       /* the pool's pitch classes (relative), ascending; count */
/* the chord on scale degree deg: its tones (MIDI pitch classes, absolute), 3 or 4 of them (Fifths: 2); count */
int en_chord_tones(uint32_t pool, int root, int deg, int *pcs);
/* the kinds of chord (P_CHORD): as the scale has it (sevenths on a 7-note scale, else triads); triads;
 * sevenths; ninths (1 3 7 9); sus (1 4 5 b7); dub (a minor 9 shape on each degree, the scale or not);
 * fourths (stacked fourths: an m11 sound) */
/* DARK-1 adds three fixed shapes after the original seven: Dim7 (1 b3 b5 bb7), MinMaj (1 b3 5 7: the spy chord) and Cluster (1 b2 b5 5: a tritone with its neighbours) */
/* then two open ones with no third, last so a stored piece keeps its kind: Sus2 (1 5 9, the root doubled) and Fifths (1 5, both doubled an
 * octave apart): the floating pads of UPDRAFT */
enum { EN_CH_AUTO, EN_CH_TRIAD, EN_CH_7TH, EN_CH_9TH, EN_CH_SUS, EN_CH_DUB, EN_CH_4THS, EN_CH_DIM7, EN_CH_MINMAJ, EN_CH_CLUSTER, EN_CH_69, EN_CH_SUS2, EN_CH_5THS, EN_NCHORD };
extern const char *const EN_CHORD_NAME[EN_NCHORD];
int en_chord_kind(uint32_t pool, int root, int deg, int kind, int *pcs);   /* en_chord_tones, of a kind */
/* voice leading: new pad notes for the tones, each voice moving as little as possible, all in lo..hi */
void en_voice_lead(const int *from, const int *pcs, int ntones, int *to, int lo, int hi);
const char *en_chord_name(const int *pcs, int n, char *buf);   /* "Em7", "Dsus4", "C" ... */

/* the pieces: recipes for everything but Tune, MIDI out and Theme (the player's), and six drum patterns
 * each. Named by number, 01 .. 10. */
#define EN_NPIECES 10
const char *en_piece_name(int i);
void en_piece(int i, int16_t *par, uint16_t *pool);
/* genres: banks of ten pieces, each with its own recipes and drum patterns (the first, 0, is the original techno and acid
 * set; the others are factory sets, kept in RAM while the power is on). */
#define EN_NGENRE 12
uint16_t en_bass_figs(void);                  /* the bank's pairs heard, the home set's and the answer set's (bass.inc; 0: none), for a stored piece */
void en_bass_figs_set(uint16_t v);            /* a stored piece's figures: each set's home pair (0: the style's own) */
int en_bass_pair(int k);                      /* the pair set k (0 home, 1 answer) last planned: 0x80 | a | b << 2; 0 none since the load */
#define STYLE_ROWS(a) _Static_assert(sizeof(a) / sizeof((a)[0]) == EN_NGENRE, #a " needs a row per style")
const char *en_genre_name(int g);
int en_style_at(int pos);                      /* the style at a place on the STYLE knob (its order: dark_presets.h DK_STYLE_ORDER_TABLE; wraps) */
int en_style_pos(int g);                       /* style g's place on the STYLE knob */
int en_sound_pool(int p, int g, int k);        /* sound parameter p's k-th sound in style g's pool (DK_*_POOL_TABLE), EN_POOL_RARE set on a
                                                * rare one; -1 past the pool's end, or for a parameter with no pools */
#define EN_POOL_RARE 128                       /* (dark_presets.h RARE) */
void en_genre(int g);                         /* the style playing, for every style group: its chords move in its own habits (DK_CHT_TABLE) */
/* THE STYLE GROUPS: the parts that change over together in a mix, each reading its own style. TOP the hats, open hat, ride
 * and perc; BEAT the kick, snare, clap and fills; HARM the chords (they change with the bass: the key moment); MIX the
 * sections, the groove's variation, the duck, the buses and the trim (they change where the new piece lands). */
enum { PS_TOP, PS_BEAT, PS_BASS, PS_HARM, PS_LEAD, PS_PLUCK, PS_PAD, PS_MIX, PS_N };
void en_part_style(int group, int g);         /* one style group's style (en_genre sets them all) */
int en_part_style_of(int group);              /* the style a style group plays in */
void en_snap_pool(unsigned groups, unsigned pcs);   /* in a mix: the tonal parts of groups (a bit a PS_*: LEAD, PLUCK, PAD) play only pitch classes pcs (bit 0 C), each note to the nearest; groups 0: off */
#define EN_LANE_GROUP(l) ((l) >= 3 ? PS_TOP : PS_BEAT)   /* a drum lane's group: kick, snare, clap the beat; hat, open hat, perc the top */
const char *en_piece_name_g(int g, int i);
const char *en_piece_title_g(int g, int i);    /* the piece's title, lower case, up to 23 characters: "the lake took a breath" */
int en_genre_fx(int g, uint8_t out[12]);       /* DARK-1: the genre's tape / vinyl / pump settings (255: default) into out; returns what it latches (1 vinyl, 2 tape, 4 pump, 8 phaser) */
int en_style_mood(int g, int *swing);          /* the parameter MOOD moves in style g on top of its own list (presets: copy.mood), and by how much at
                                                * either end (*swing); -1 none */
#ifdef EN_HOST
void en_copy_force(int levels, int pump_pct, int pad_verb, int floor);   /* the copy pad's settings for every style (fx/copy.inc; levels -1: the styles' own) */
void en_copy_run(int level, int levels, float root_hz, float fc, const float *in, float *out, int n);   /* in through a copy level and the pad bus's
                                                * low-pass at fc (closed as the level closes it), in chunks of 256 */
float en_floor_db(int wear);                   /* the floor's level at a wear (dBFS, RMS a channel; under -199: off) */
void en_floor_run(int wear, float *l, float *r, int n);   /* the floor's noise at a wear, as it reaches the output, in chunks of 256 */
float en_pump_run(int depth_pct, float hit, float *g, int n);   /* the pad pump's gain after a kick as hard as hit, sample by sample; its least */
int en_vinyl_run(int crackle, float *out, int n, float *list, int listmax);   /* one side of the vinyl's pops at a Crackle (0..100), level 1, no hiss, and
                                                * each pop's time (s), peak (dB under the loudest) and length (ms) into list: how many (render_noise.inc) */
#endif
void en_piece_g(int g, int i, int16_t *par, uint16_t *pool);
void en_piece_pats_g(int g, int i, uint16_t pats[EN_NPAT][EN_NLANE]);
void en_pat_roll(int g, int slot, int gen_pct, uint32_t seed, uint16_t out[EN_NLANE]);   /* a drum slot filled anew: the kick, snare and clap
                                                * one written pairing (a piece's slot 0, 1, 2 or 4), the top as en_pat_top; the slot keeps its role
                                                * (3 the breath, 5 the build) */
void en_pat_top(int g, int gen_pct, uint32_t seed, uint16_t out[EN_NLANE]);   /* lanes 3-5 (hats, open hat, perc) of out drawn anew as a
                                                * refill's top: each one of the style's figures, or (gen_pct %) drawn on its weights; lanes 0-2 kept */
int en_piece_seq_g(int g, int i, int p);       /* a piece's own P_BL_MODE or P_CM_STYLE (the sequence settings that differ piece by piece; -1 others) */
void en_piece_mods_g(int g, int i, uint8_t mod[EN_NLANE][16]);   /* its factory step tricks (en_mod) */
int en_roam(int g, int p, int *lo, int *hi);   /* FLIP's and CHANGE's range for p in style g (the knobs, the tempo, the drum lanes' density): 1 when p moves there */
int en_roam_set(int g, int p);                 /* the values FLIP and CHANGE may give p in style g, a bit each (P_AC_LEN, P_ETIME, P_RV_TYPE; P_DENS: the lanes they move) */
int en_ac_answer(int g, uint32_t r);           /* an acid answer (P_AC_RESP) drawn by the style's weights from r */
