/* SPDX-License-Identifier: GPL-3.0-only */
/* HYP-1 app: the project (the pieces as they are while the power is on; the bank, saved) and the app's entry points. Included by the unity
 * build after gfx.c (drawing helpers in scope) and by the host simulator. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "../dsp/amb.h"

#ifndef EN_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define EN_VERSION "0.9.1"
#endif
#define NPIECES EN_NPIECES

#define RECD_DRUMS 1                     /* the drums are recorded: FLIP and CHANGE leave them alone */
#define RECD_BASS 2                      /* the bass plays the player's line (bll) */
#define RECD_CHORDS 4                    /* the chords are the player's progression (chl, a degree a bar) */
#define BLL_LEN (EN_BL_STEPS + 2)        /* a bass line stored: a byte a step, then the ties (two bytes) */

typedef struct {
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint16_t pats[EN_NPAT][EN_NLANE];    /* its six drum patterns */
    uint8_t mod[EN_NLANE][16];           /* its step tricks (en_mod): a lane's ratchet, push and level on each of its steps */
    uint8_t acl[18];                     /* the acid line as it was when the piece was left */
    uint8_t cml[12];                     /* the pluck line, likewise (its sixteen steps, six bits each) */
    uint8_t chl[4];                      /* the chords it was stored with (en_chords_pack: eight nibbles, 15 none), or the player's progression */
    uint8_t bll[BLL_LEN];                /* the player's bass line (RECD_BASS) */
    uint8_t kept;                        /* the drum slots edited in the sequencer (bits): the rolling window never refills them */
    uint8_t cmt[EN_CM_TAIL];             /* the pluck line's steps past sixteen (a recorded 32 or 64) */
    uint8_t recd;                        /* RECD_*: what the player recorded */
    uint8_t bft;                         /* the bass filter's type (EN_BF_*): 0, its sound's own */
    uint8_t sub_flat;                    /* the sub motion flattened, % (the Bass page's Sub move is 100 less): 0, the style's whole motion */
    uint16_t blf;                        /* the bass's figures (en_bass_figs): 0, the plan's own */
} slot_t;

typedef struct {
    int16_t par[P_NPARAMS];              /* the piece playing, as it is now (amb.h P_*); its patterns are en_pats */
    uint16_t pool;                       /* its scale, relative to the root (bit 0 = the root) */
    uint8_t acl[18];                     /* the piece's frozen acid line (a slot's, while it plays) */
    uint8_t cml[12];                     /* and its pluck line */
    uint8_t chl[4];                      /* and the chords it was stored with */
    uint8_t bll[BLL_LEN];                /* and the player's bass line */
    uint8_t kept;                        /* and the drum slots edited in the sequencer */
    uint8_t cmt[EN_CM_TAIL];             /* and its pluck steps past sixteen */
    uint8_t recd;                        /* RECD_*: what the player recorded */
    uint8_t bft;                         /* the bass filter's type (EN_BF_*): 0, its sound's own */
    uint8_t sub_flat;                    /* and the sub motion flattened */
    uint16_t blf;                        /* and the bass's figures */
    uint8_t leds;                        /* lights: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint8_t piece;                       /* which piece */
    uint8_t genre;                       /* which bank of ten pieces (EN_NGENRE): the original, lofi; the others are factory sets */
    slot_t slot[NPIECES];                /* every piece as it was left while the power is on */
} project_t;

extern project_t proj;

/* Power-on: each piece as it was saved (Global, SAVE), or its recipe if never saved; a piece at
 * random, nudged a little if it was never saved. Nothing changes the flash but SAVE (and the theme,
 * Tune, MIDI out, which save themselves): the bank is written while stopped. */
void project_start(uint32_t seed);       /* power-on (seed 0: the first piece, exact) */
void ui_select_preset(int g, int i);    /* DARK-1: genre g, piece i, as the UI would take them */
extern uint32_t ui_sel_log[4], ui_sel_ring[32][3];
void project_apply(void);                /* every value to the engine (boot, a piece) */
#define PG_PLAYER PS_N                   /* the player's own settings (the globals): in no style group */
#define PG_PIECE ((1u << (PS_N + 1)) - 1u)   /* every style group and the player's own: a whole piece */
int project_par_group(int p);            /* the style group a setting belongs to (PS_*), or PG_PLAYER */
void project_apply_groups(unsigned groups);   /* the groups' values (a bit each, PS_* and PG_PLAYER) to the engine */
void project_apply_groups_g(unsigned groups, int g);   /* the same, the groups played in style g (a style mix) */
void project_keep(void);                 /* the piece playing, into its slot (a mix's start) */
int project_load_style(int g);           /* a style mix's start: the piece kept, style g's bank in the slots, the style heard kept; -1 as project_set_genre */
void project_take_groups(int i, unsigned groups);   /* piece i's style groups from its slot into play (a mix, a group at a time) */
void project_land(int i);                /* piece i is the piece playing (a mix's landing, every group taken) */
const char *piece_name(int i);           /* slot i's name, "H01" (the style the slots hold) */
void project_piece(int i);               /* the playing piece kept as it is, piece i taken up as it was left */
int project_set_genre(int g);            /* another bank: the pieces as they were left in it (or their recipes), the same number playing; -1 when a piece saved in the old one did not write */
int project_piece_save(void);            /* the playing piece, as it is, into the bank; -1: the style is locked (project_locked) */
int project_piece_factory(void);         /* the playing piece back to its recipe, and out of the bank; -1: locked */
int project_far(const slot_t *now, int moved);   /* how far now (as SAVE would store it) is from the piece as stored: 0 the same, 1 .. 5;
                                                 * moved: FLIP or CHANGE wrote new lines (one change) */
int project_locked(void);                /* the style's saves are a later firmware's: kept, never written over */
void project_globals(void);              /* the theme, Tune or MIDI out changed: into the bank */
int project_saved(int i);                /* piece i is in the bank */
int project_pending(void);               /* the bank has changes not yet in flash */
int project_flush(void);                 /* and into flash (call while stopped): 0 = written */
int project_pending_globals(void);       /* the theme, Tune or MIDI out changed, not yet in flash */
int project_flush_globals(void);         /* those alone into flash (while playing too): 0 = written */
/* The boot counter and the neural core (OBJ_GLOB). Power-on, after project_start: project_boot, plat_root(count), project_core(root),
 * ui_root(en_pressing(root, digest)), and project_boot_write before PLAY. */
uint32_t project_boot(void);             /* this power-on counted: the count */
uint32_t project_boots(void);            /* the count */
uint64_t project_core(uint64_t root);    /* this power-on's rewrite of the core from the root: the core's digest */
uint64_t project_core_now(void);         /* the core's digest as project_core left it */
uint64_t project_core_digest(const uint8_t *core);   /* a core's digest (0: this unit's) */
const uint8_t *project_core_cells(void); /* the core's 256 bytes */
int project_boot_write(void);            /* the count and the core into flash (stopped): 0 = written */
uint64_t project_pressing(void);         /* the playing piece's pressing: the streams' root its material came from (0: root 0) */
void project_press(uint64_t p);          /* the playing piece's pressing now (app/wander.c): a save keeps it with the piece */
uint64_t project_saved_pressing(int i);  /* saved piece i's pressing (0: not saved, or saved before pressings were kept) */

void ui_init(void);
void ui_root(uint64_t root);             /* the root of every random stream, the engine's and the UI's (at power-on after project_start; 0: their constants) */
void ui_press_start(void);               /* power-on, after ui_root: a saved start piece's streams from its own pressing */
int ui_restore_valid(uint32_t obj, const uint8_t *b, uint32_t len);   /* a backup's object, as its loader would take it (1) */
void ui_restore_start(uint32_t obj, const uint8_t *b, uint32_t len);    /* write it (the music fades out for it) */
int ui_restore_state(void);              /* 0 none, 1 waiting, 2 written, 3 not written */
void ui_flush(void);                    /* before an update session: a store or autosave in flight written now, the fade undone */
void ui_frame(void);
void ui_input_only(void);
int ui_remote(void);                   /* remote (SEL + GLO): the panel plays the browser over USB */
extern uint32_t ui_splash_ms;            /* the RedtailWorks card's time at power-on (0: none) */
int ui_dirty(void);
int ui_dj_on(void);                     /* AUTO-DJ on (telemetry) */
void ui_say(const char *a, const char *b);
void ui_param_set(int p, int v);                 /* the editor: a parameter, as its knob sets it */
void ui_trk_set(int mute, int solo);             /* the tracks' mutes and solos (EN_TR_* bits), as the player's own */
int ui_param_get(int p);
void ui_voices_changed(int n, int kind);   /* the player's DX7 voices changed (main_fm1.c dx_service): say so, and keep them (kind 1 bulk, 2 single, 3 one slot, 4 cleared; n: the voices taken, -1 a bad checksum, -2 not taken) */
