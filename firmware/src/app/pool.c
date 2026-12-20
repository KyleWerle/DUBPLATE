/* SPDX-License-Identifier: GPL-3.0-only */
/* The pool: the notes of the scale and the style's sounds, a style or piece picked (also from the browser). Part of the unity build: ui.c includes it. */
/* ------------------------------------------------------------- the pool --- */
static void toggle_note(int pc)                 /* a key: its note in or out of the scale */
{
    int rel = (pc - sound_root() + 12) % 12;
    uint32_t p = proj.pool ^ (1u << rel);
    if (rel == 0) {
        say("THE ROOT STAYS", "(GLOBAL)");
        return;
    }
    if (pool_count(p) < 3) {
        say("3 NOTES", "AT LEAST");
        return;
    }
    proj.pool = (uint16_t)p;
    en_pool(p);
    say(p >> rel & 1u ? "ADDED" : "REMOVED", EN_NOTE_NAME[pc]);
}

static void set_mode(int m)
{
    m = (m % EN_NMODES + EN_NMODES) % EN_NMODES;
    proj.par[P_MODE] = (int16_t)m;
    proj.pool = EN_MODE_POOL[m];
    en_set(P_MODE, m);
    en_pool(proj.pool);
    say("SCALE", EN_MODE_NAME[m]);
}


/* the piece's title (dk_styles.h): "the lake took a breath" */
static const char *piece_title(void) { return en_piece_title_g(proj.genre, proj.piece); }

static void set_piece(int i)                    /* the piece playing kept as it is; piece i as it was left */
{
    if (ui.rec_keys)
        rec_stop();
    ui.dj_round = 0;                             /* (the auto-DJ's rounds and its ramp start over with the piece) */
    dj_roll_rounds();
    ui.dj_toff = 0;
    ui.own_ok = 0;                               /* (its own drums are what it loads) */
    ui.dj_walk = 0;                              /* (the root walk sets the key after, for a piece the DJ brings in) */
    dv_restore();                                /* (CHANGE's rolls off the piece left, before it is kept) */
    roll_restore();                              /* (and the rolling window's refills) */
    wander_state_clear(7);                       /* (a new piece starts clean: what FLIP and CHANGE put on the old one goes, its layers too) */
    ui.ch_part = EN_PART_INTRO;                  /* (its first turn is its start: CHANGE waits for the next) */
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    ui.w_n = 0;
    project_piece(i);
    ui.key_on = 0;                               /* (project_apply puts the key back) */
    project_apply();
    mood_apply();
    piece_press(EN_SD_PIECE, 1);                 /* its pressing, or a new piece: a climb */
    en_regrow();
    en_open();                                   /* (while playing, a piece of a style with an opening plays it out before its groove; the auto-DJ's too) */
    {
        char t[12] = "PIECE ";
        caps(t + 6, now_name(), 4);
        say(t, 0);                               /* (its title on the white label; STORED or FACTORY is on the Global page) */
        label_show();
    }
}

/* DARK-1: pick a genre and a piece directly (the browser's preset list; the same two steps the UI's genre and piece controls take).
 * ui_sel_log counts what happened, for the page's tests: [0] genre steps taken, [1] refused while a store was being written, [2] taken but the genre did not change. */
uint32_t ui_sel_log[4];
uint32_t ui_sel_ring[32][3];                     /* the last 32 genre events: ms, from, to (to | 0x100: a step of ui_select_preset; 0x200: a change seen in ui_frame) */
static uint32_t ui_sel_n;
static void sel_note(uint32_t a, uint32_t b)
{
    uint32_t *r = ui_sel_ring[ui_sel_n++ & 31u];
    r[0] = plat_ms(), r[1] = a, r[2] = b;
}
void ui_select_preset(int g, int i)
{
    g = ((g % EN_NGENRE) + EN_NGENRE) % EN_NGENRE;
    i = ((i % NPIECES) + NPIECES) % NPIECES;
    if (g != proj.genre) {
        if (ui.store_wait) {
            ui_sel_log[1]++;
            return;                              /* the caller asks again in a moment */
        }
        sel_note(proj.genre, 0x100u | (uint32_t)g);
        genre_set(g);                            /* (the browser's list: at once, as it asks) */
        sel_note(proj.genre, 0x100u | (uint32_t)g);
        ui_sel_log[0]++;
        if (proj.genre != g)
            ui_sel_log[2]++;
    }
    set_piece(i);
}

/* the genres (GLO held + PRESETS): another bank of ten pieces, the same number playing; the bank's effects come with it
 * (the lofi one: the vinyl and the tape latched on, a gentler wobble and dust). The first bank is the one that is stored. */
static void fxs_put(int i, int v)
{
    ui.fxs[i] = (uint8_t)v;
    en_fxs(i, v);
}
static const uint8_t GENRE_FXS[12] = {EN_FXS_TP_WOW, EN_FXS_TP_FLUT, EN_FXS_TP_DRIVE, EN_FXS_TP_DULL,   /* the settings a genre sets (and a stored set leaves to it) */
                                      EN_FXS_VN_LEVEL, EN_FXS_VN_CRACK, EN_FXS_VN_HISS, EN_FXS_VN_TONE,
                                      EN_FXS_PM_DEPTH, EN_FXS_PM_REL, EN_FXS_PM_RATE, EN_FXS_PM_TGT};
static void genre_fx(int g)
{
#define SET GENRE_FXS
    /* each genre's tape, vinyl and pump settings (255: the default) and what is latched on come from dk_styles.h through the engine */
    uint8_t fx[12];
    int i;
    const int lock = en_genre_fx(g, fx);          /* 1 vinyl, 2 tape, 4 pump, 8 phaser */
    ui.fx_lock &= ~(FXB(FX_VINYL) | FXB(FX_TAPE) | FXB(FX_PUMP) | FXB(FX_PHASER));
    for (i = 0; i < 12; i++)
        fxs_put(SET[i], fx[i] == 255 ? EN_FXS_DEF[SET[i]] : fx[i]);
    ui.fx_lock |= ((lock & 1) ? FXB(FX_VINYL) : 0u) | ((lock & 2) ? FXB(FX_TAPE) : 0u) | ((lock & 4) ? FXB(FX_PUMP) : 0u) | ((lock & 8) ? FXB(FX_PHASER) : 0u);
#undef SET
}
static void genre_set(int g)                     /* the style now: its first piece, its picture in the crate */
{
    if (ui.store_wait) {                         /* a store is being written (the fade): the genre's object is the one it goes to */
        say("STORING", "ONE MOMENT");
        return;
    }
    dv_restore();                                /* (CHANGE's rolls off the piece left, before it is kept) */
    roll_restore();                              /* (and the rolling window's refills) */
    wander_state_clear(7);
    ui.ch_part = EN_PART_INTRO;                  /* (the style's first turn is its start: CHANGE waits for the next, as for a piece) */
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    ui.w_n = 0;
    ui.dj_toff = 0;
    ui.own_ok = 0;
    ui.dj_walk = 0;
    ui.dj_order = 0;                             /* (a new style: a new round of pieces) */
    ui.dj_mto = 0;
    const int written = project_set_genre(g) == 0;
    en_genre(g);
    ui.key_on = 0;
    project_apply();
    mood_apply();
    piece_press(EN_SD_PIECE, 1);                 /* its pressing, or a new style: a climb */
    en_regrow();
    sec_ask(EN_CMD_INTRO);                    /* a new style comes in on its intro: the pad, the sub and the hats */
    en_open();                                   /* (while playing, a style with an opening plays it out before its groove) */
    ui.piece_q = 0, ui.piece_at = 0;
    genre_fx(g);
    say(en_genre_name(g), written ? 0 : "NOT WRITTEN");
    crate_until = plat_ms() + 1500u;
    label_show();                                /* (its first piece's title, after the picker) */
}


static int pool_count(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}

static int sound_root(void)                     /* the root that sounds: the piece's, or while the drop's key change is on, moved up (the keys, the ring and JAM follow it) */
{
    return (proj.par[P_ROOT] + ui.dj_walk + (ui.key_on ? KEY_SH[ui.key_set % 6] : 0)) % 12;
}

static uint32_t pool_abs(void)                 /* the pool as absolute pitch classes */
{
    uint32_t p = proj.pool, r = (uint32_t)sound_root();
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}

static const char *mode_name(void)
{
    return proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom";
}

static const char *mode_short(int m, uint32_t pool)   /* a mode as the readouts that take three letters spell it: "Just maj" and "Just min" apart */
{
    static const char *const TAG[EN_NMODES - MODE_JUST_MAJ] = {"JMA", "JMI", "SEP", "RAS", "BAY", "SLE", "PEL"};
    return pool != EN_MODE_POOL[m] ? "Custom" : m >= MODE_JUST_MAJ ? TAG[m - MODE_JUST_MAJ] : EN_MODE_NAME[m];
}

/* FLIP and CHANGE take a part's sound from the style's pool (en_sound_pool), never the one playing; the piece's own counts as going
 * home. A rare sound (Clang, Shiver: old school, not overused) is taken one time in three it comes up. The Sound knobs still reach
 * every sound. */
static int pool_size(int p)                      /* the style's pool for sound parameter p: 0 when the part has none */
{
    int n = 0;
    while (en_sound_pool(p, proj.genre, n) >= 0) /* (-1 past the pool's end) */
        n++;
    return n;
}

static int sound_from_pool(int p, int cur, uint32_t r)
{
    const int n = pool_size(p);
    int k, v, rare;
    for (k = 0; k < n; k++) {
        v = en_sound_pool(p, proj.genre, (int)((r + (uint32_t)k) % (uint32_t)n));
        rare = v & EN_POOL_RARE;
        v &= ~EN_POOL_RARE;
        if (v == cur || (rare && (r >> 12) % 3u))
            continue;
        return v == proj.par[p] ? -1 : v;
    }
    return -1;
}
