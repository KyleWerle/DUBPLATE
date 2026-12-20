/* SPDX-License-Identifier: GPL-3.0-only */
/* The change routine FLIP and CHANGE share: the pressing (the piece's seeds) and wander (knobs gliding to new places). Part of the unity build: ui.c includes it. */
/* -------------------------------------------------- THE CHANGE ROUTINE --- */
/* What FLIP and CHANGE do to the music (DARK-1's Wander, without its own timer): swap a drum's kit or a part's sound; send some
 * knobs gliding to new places; sit a few layers out. Nothing it does touches the stored piece: its sounds and knob offsets sit
 * on top of the piece, like Mood, and a new piece starts clean (SAVE makes them the piece's own). The player's own mutes stay. */
#define WK_TEMPO (NWK - 1)                     /* the last: the tempo, kept the player's (FLIP and CHANGE leave it; the auto-DJ's ramp rides on it) */
#define NWR WK_TEMPO                           /* the knobs that roam their style's ranges (en_roam) */
#define NWS 8
static const uint16_t W_KNOB[NWK] = {P_BRIGHT, P_DETUNE, P_PE_ATK, P_PE_HOLD, P_PE_REL, P_PL_DEPTH, P_PL_RATE, P_MOTION,   /* the pad */
                                     P_DR_CUT, P_DR_RES, P_DE_DEC, P_BL_LEN, P_BL_MOVE, P_BL_GLIDE,                      /* the bass */
                                     P_AC_CUT, P_AC_DENS, P_AC_RES, P_AC_ENV, P_AC_DEC, P_AC_SLIDE,                      /* the lead */
                                     P_CM_DENS, P_CM_DEC, P_CM_VU, P_CM_MOTIF, P_CM_LEAP,                                /* the pluck */
                                     P_DRIVE, P_LK_KICK, P_LK_SNARE, P_LK_HAT, P_SWING, P_GHOST, P_HUMAN,                /* the drums and their feel */
                                     P_DENS, P_DENS1, P_DENS2, P_DENS3, P_DENS4, P_DENS5,                                /* the lanes the style lets move (DK_LANE_ROAM) */
                                     P_REVERB, P_ECHO, P_SIZE, P_SEND, P_SEND1, P_SEND2, P_SEND3, P_SEND4,               /* the space */
                                     P_PAN, P_PAN1, P_PAN2, P_PAN3, P_PAN4,
                                     P_DR_GEN,                                                                           /* the drum slots' generated share */
                                     P_TEMPO};
_Static_assert(sizeof ui.w_off == NWK && sizeof ui.w_tgt == NWK && NWK <= 64, "an offset for every wandering knob");
static const uint16_t W_SND[NWS] = {P_KIT_KICK, P_KIT_SNARE, P_KIT_HAT, P_KIT_PERC, P_PADTONE, P_DR_INST, P_AC_WAVE, P_CM_SND};
enum { WQ_BASS, WQ_PLUCK, WQ_PATTERN, WQ_ANSWER, WQ_AC_LEN, WQ_LSRC, WQ_COND = WQ_LSRC + EN_NLANE, WQ_ETIME = WQ_COND + 2, WQ_RV_TYPE };   /* (the conditions: the open hat's and the perc's) */
static const uint16_t W_SEQ[NWQ] = {P_BL_MODE, P_CM_STYLE, P_PATTERN, P_AC_RESP, P_AC_LEN, P_LSRC, P_LSRC1, P_LSRC2, P_LSRC3, P_LSRC4, P_LSRC5, P_COND4, P_COND5,
                                    P_ETIME, P_RV_TYPE};
_Static_assert(WQ_RV_TYPE + 1 == NWQ, "a sequence setting for each slot");
/* The tree of seeds, the UI's part (amb.h). With a root, the UI's streams start from it and every climb reseeds what it touches
 * from the climb stream. Root 0 is DUBPLATE without a root: the streams at their constants, the climbs on the clock.
 * Two roots: the session's (this power-on's, with the core) feeds every climb; the streams' root is the playing piece's pressing
 * (THE PRESSING, below). So a saved piece replays its own streams, and every climb after its load is still new. */
static uint64_t sess_root, seed_root;
static uint32_t stir, climbs;                    /* each control event's tick folded in; the climbs since the root was set */
#define DJ_SEED 0x9E3779B9u
static uint32_t dj_rng = DJ_SEED;                /* the auto-DJ's dice */
void ui_root(uint64_t root)
{
    sess_root = seed_root = root;
    stir = climbs = 0;
    dj_rng = root ? (uint32_t)en_mix64(root, EN_SD_DJ) | 1u : DJ_SEED;
    ui.w_rng = ui.ap_rng = 0;                    /* (each starts from the root at its first draw) */
    en_root(root);
    project_press(root);                         /* (the power-on piece, unless it is saved: the session's pressing) */
}
static void stir_in(void)                        /* a control event: its exact tick into the stir */
{
    stir = (stir ^ plat_ticks()) * 2654435761u;
    stir ^= stir >> 15;
}
static uint32_t root_seed(uint32_t label, uint32_t clock)   /* a UI stream's start: from the root and its label; root 0: from the clock */
{
    return seed_root ? (uint32_t)en_mix64(seed_root, label) | 1u : clock;
}
static uint64_t climb64(uint32_t label)          /* a climb: the session's root, the stir, the climbs so far, the lane it reseeds; counts one */
{
    const uint64_t c = en_mix64(en_mix64(en_mix64(sess_root, stir), climbs++), label);
    return c ? c : 1u;
}
static uint32_t climb(uint32_t label) { return (uint32_t)climb64(label) | 1u; }
static void climb_engine(uint32_t label, int clock)   /* a climb into the engine's shared stream; root 0: the clock's low 16 bits
                                                       * where the clock stirred it (clock 1), nothing where it did not */
{
    if (sess_root)
        en_seed(climb(label));
    else if (clock)
        en_seed(plat_ms() & 0xFFFFu);
}
/* THE PRESSING: the streams' root a piece's material came from, kept with the piece when it is saved (project.c). A saved piece
 * taken up reseeds every stream from its pressing, and the engine counts the time hashes' bars from there, so from its load it
 * plays its own fills, ghosts and variations again. A piece not saved, and a regrow, is a climb: a new pressing, every stream
 * reseeded from it, which a save then keeps. A piece saved before pressings were kept gets one from the session's root and its
 * place, the same at every load until the power goes. Root 0: no pressings, the climbs as they were. */
static void press(uint64_t p)
{
    seed_root = p;
    ui.w_rng = ui.ap_rng = 0;
    en_root(p);
    project_press(p);
}
static uint64_t saved_pressing(void)             /* the playing piece's own pressing (0: not saved) */
{
    uint64_t p;
    if (!project_saved(proj.piece))
        return 0;
    p = project_saved_pressing(proj.piece);
    if (!p)
        p = en_mix64(sess_root, (uint64_t)EN_SD_PRESS << 8 | (uint64_t)proj.genre << 4 | proj.piece);
    return p ? p : 1u;
}
static void piece_press(uint32_t label, int clock)   /* a piece taken up (EN_SD_PIECE) or regrown; clock: as climb_engine's */
{
    uint64_t p;
    if (!sess_root) {
        climb_engine(label, clock);
        return;
    }
    p = label == EN_SD_PIECE ? saved_pressing() : 0;
    press(p ? p : climb64(label));
}
void ui_press_start(void)                        /* power-on, after ui_root: the start piece's own pressing, if it is saved */
{
    const uint64_t p = sess_root ? saved_pressing() : 0;
    if (p)
        press(p);
}
static void play_seed(void)                      /* PLAY: no climb; with a root the piece plays from its pressing again, as a record from
                                                  * the top, whatever its streams drew while stopped (the press is in the stir) */
{
    if (!sess_root)
        en_seed(plat_ms() & 0xFFFFu);
    else
        press(seed_root);
}
static int32_t enc_read(int role)               /* an encoder's detents; a turn stirs */
{
    const int32_t d = plat_enc(role);
    if (d)
        stir_in();
    return d;
}

static const uint8_t W_PCT[3] = {15, 30, 60};          /* how far a knob moves at a time, in percent of its range (subtle, medium, wild) */
static uint32_t w_rnd(void)
{
    uint32_t x = ui.w_rng ? ui.w_rng : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ui.w_rng = x;
    return x;
}
static int composer_off(void) { return proj.par[P_BLANK] != 0; }   /* SETTINGS' Composer off: every part empty until the player records into it */
static int w_cat(void)                           /* the categories on, as bits: 1 kits, 2 sounds, 4 knobs, 8 layers (none sit out with the composer off) */
{
    return (ui.w_kits ? 1 : 0) | (ui.w_voices ? 2 : 0) | (ui.w_knobs ? 4 : 0) | (ui.w_layers && !composer_off() ? 8 : 0);
}
/* Each knob roams its style's range (en_roam; the tempo its band), widened to the piece's own value: a move is a step from where the
 * knob is, and a step past an end bounces back in, so a value travels without settling at an end, and SAVE (which makes the value the
 * piece's) never walks it out of the style. */
static int w_range(int i, int base, int *lo, int *hi)   /* knob i's range for a piece's value base: 0 when the knob stays put in this style */
{
    if (!en_roam(proj.genre, W_KNOB[i], lo, hi))
        return 0;
    if (base < *lo)
        *lo = base;
    if (base > *hi)
        *hi = base;
    return 1;
}
static int w_bounce(int v, int lo, int hi)
{
    if (hi <= lo)
        return lo;
    while (v < lo || v > hi)
        v = v < lo ? 2 * lo - v : 2 * hi - v;
    return v;
}
static int w_knob_val(int i, int base)           /* knob i's value now: the piece's, with FLIP's and CHANGE's offset, inside its range */
{
    const en_param_t *pi = en_param_info(W_KNOB[i]);
    int lo, hi, v = base + ui.w_off[i];
    if (w_range(i, base, &lo, &hi))
        v = w_bounce(v, lo, hi);
    return v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
}
/* knob i sets off for a new place (it glides there: wander_tick): up to span either way from where it is now; one time in home (0:
 * never) back to the piece's own value instead */
static void w_move(int i, int span, int home)
{
    const int base = proj.par[W_KNOB[i]];
    int lo, hi;
    if (!w_range(i, base, &lo, &hi))
        return;
    if (span < 1)
        span = 1;
    if (home && (int)(w_rnd() >> 8) % home == 0)
        ui.w_tgt[i] = 0;
    else
        ui.w_tgt[i] = (int8_t)(w_bounce(base + ui.w_off[i] + (int)(w_rnd() >> 8) % (2 * span + 1) - span, lo, hi) - base);
}
static int w_part_of(int p)                      /* the part a sound or knob shapes (EN_TR_*), -1 for the shared ones */
{
    switch (p) {
    case P_KIT_KICK: return EN_TR_KICK;
    case P_KIT_SNARE: return EN_TR_SNARE;
    case P_KIT_HAT: return EN_TR_HATS;
    case P_KIT_PERC: return EN_TR_PERC;
    case P_PADTONE: case P_BRIGHT: case P_DETUNE: case P_PE_ATK: case P_PE_HOLD: case P_PE_REL: case P_PL_DEPTH: case P_PL_RATE: case P_MOTION:
        return EN_TR_PAD;
    case P_DR_INST: case P_DR_CUT: case P_DR_RES: case P_DE_DEC: case P_BL_LEN: case P_BL_MOVE: case P_BL_GLIDE: return EN_TR_DRONE;
    case P_AC_WAVE: case P_AC_CUT: case P_AC_DENS: case P_AC_RES: case P_AC_ENV: case P_AC_DEC: case P_AC_SLIDE: return EN_TR_ACID;
    case P_CM_SND: case P_CM_DENS: case P_CM_DEC: case P_CM_VU: case P_CM_MOTIF: case P_CM_LEAP: return EN_TR_PLUCK;
    default: return -1;
    }
}
static int w_in_hand(int p)                      /* p shapes a part the player has in hand: FLIP, CHANGE and the auto-DJ leave it */
{
    const int t = w_part_of(p);
    if (p >= P_DENS && p < P_DENS + EN_NLANE)
        return en_hand_lanes >> (p - P_DENS) & 1u;
    return t >= 0 && (en_hand >> t & 1u);
}
static int w_free(int i)                         /* knob i may move: a frozen pluck keeps its character, a part in hand its shape */
{
    const int p = W_KNOB[i];
    return !((p == P_CM_VU || p == P_CM_MOTIF || p == P_CM_LEAP) && proj.par[P_CM_LOCK]) && !w_in_hand(p);
}
static int w_span(int i, int pct)                /* pct percent of knob i's range in this style */
{
    int lo, hi;
    return w_range(i, proj.par[W_KNOB[i]], &lo, &hi) ? (hi - lo) * pct / 100 : 0;
}
#define W_LIVE (ui.w_dice)                     /* FLIP or CHANGE has put something on the piece (until another piece) */
static int wander_val(int p, int v)              /* the engine's value of a parameter: the piece's, with what FLIP and CHANGE have put on it */
{
    int i;
    if (!W_LIVE)
        return v;
    for (i = 0; i < NWS; i++)
        if (W_SND[i] == p)
            return ui.w_ovr[i] >= 0 ? ui.w_ovr[i] : v;
    for (i = 0; i < NWQ; i++)
        if (W_SEQ[i] == p)
            return ui.w_seq[i] >= 0 ? ui.w_seq[i] : v;
    for (i = 0; i < NWK; i++)
        if (W_KNOB[i] == p && ui.w_off[i])
            return w_knob_val(i, v);
    return v;
}
static void wander_release(int p)                /* the player turned a knob a FLIP was moving: it is theirs now */
{
    int i;
    for (i = 0; i < NWS; i++)
        if (W_SND[i] == p)
            ui.w_ovr[i] = -1;
    for (i = 0; i < NWQ; i++)
        if (W_SEQ[i] == p) {
            ui.w_seq[i] = -1;
            ui.ch_seqm &= (uint16_t)~(1u << i);   /* (and the next turn leaves it alone) */
        }
    for (i = 0; i < NWK; i++)
        if (W_KNOB[i] == p)
            ui.w_off[i] = ui.w_tgt[i] = 0;
}
static void wander_send(int p)                   /* a parameter to the engine as it is now (the piece's, FLIP's and CHANGE's, the mood's) */
{
    en_set(p, mood_val(p, proj.par[p]));
}
static void trk_send(void)                       /* the player's mutes, and the layers CHANGE sat out (they thin out, never muted) */
{
    en_trk(ui.trk_m, ui.trk_s);
    en_sitout(ui.w_mute);
}
static void wander_state_clear(int mask)         /* forget what FLIP and CHANGE did (1 kits, 2 sounds and FLIP's sequences and lines, 4 knobs, 8 layers); nothing is sent */
{
    int i;
    if (mask & 1)
        for (i = 0; i < 4; i++)
            ui.w_ovr[i] = -1;
    if (mask & 2) {
        for (i = 4; i < NWS; i++)
            ui.w_ovr[i] = -1;
        for (i = 0; i < NWQ; i++)
            ui.w_seq[i] = -1;
        ui.ch_seqm = 0;
        ui.lines_moved = 0;
    }
    if (mask & 4) {
        for (i = 0; i < NWK; i++)
            ui.w_off[i] = ui.w_tgt[i] = 0;
        ui.w_fast = 0;
    }
    if (mask & 8)
        ui.w_mute = 0;
    if ((mask & 7) == 7)
        ui.w_dice = 0;
}
/* what a FLIP changed, for its card (play.c): a line a change, "BASS > GNARL"; the same thing changed twice keeps its last */
#define FLIP_N 5
static char flip_what[FLIP_N][8], flip_to[FLIP_N][20];
static uint8_t flip_n, flip_rec;
static uint32_t flip_until, crate_until;         /* (crate_until: E1's crate, shown after a change of style) */
static uint8_t flip_side;                        /* the record's side up on the FLIP card: 0 A, 1 B (each FLIP turns it over) */
static uint32_t label_t0;                        /* the white label (play.c draw_label): when it came up, 0 when it is down */
static int piece_cued(void)                      /* a piece chosen by hand while playing, not come yet: the label shows it, cued */
{
    return en_playing && ui.piece_q;
}
static void label_show(void)                     /* a piece come in: its label, after the style picker if that is up */
{
    const uint32_t now = plat_ms();
    label_t0 = (crate_until > now ? crate_until : now) | 1u;
}
static void flip_note(const char *what, const char *to)
{
    int i, j;
    if (!flip_rec)
        return;
    for (i = 0; i < flip_n && !nm_eq(flip_what[i], what); i++)
        ;
    if (i == FLIP_N)
        return;
    for (j = 0; j < 7 && what[j]; j++)
        flip_what[i][j] = what[j];
    flip_what[i][j] = 0;
    caps(flip_to[i], to, 20);
    if (i == flip_n)
        flip_n++;
}
static const char *const W_WHAT[NWS] = {"KICK", "SNARE", "HATS", "PERC", "PAD", "BASS", "LEAD", "PLUCK"};

static void wander_fire(void)                    /* one change: one to three things, by how much it is told to do */
{
    const int amt = ui.w_amt % 3, cats = w_cat();
    int acts = 1 + (amt > 0 ? (int)(w_rnd() >> 9 & 1u) : 0) + (amt > 1 ? (int)(w_rnd() >> 9 & 1u) + 1 + (int)(w_rnd() >> 9 & 1u) : 0), a;   /* (wild: two to five things at once) */
    if (!cats)
        return;
    for (a = 0; a < acts; a++) {
        int k, n = 0, pick[4];
        for (k = 0; k < 4; k++)
            if (cats >> k & 1)
                pick[n++] = k;
        k = pick[(int)(w_rnd() >> 8) % n];
        if (k == 0 || k == 1) {                  /* a drum's kit, or a part's sound */
            const int s0 = k == 0 ? (int)(w_rnd() >> 8) % 4 : 4 + (int)(w_rnd() >> 8) % 4,
                      s = (s0 == 6 && proj.par[P_AC_LOCK]) || (s0 == 7 && proj.par[P_CM_LOCK]) ? 4 + (int)(w_rnd() >> 8) % 2 : s0;   /* (a frozen part's sound is the player's: the pad's or the bass's instead) */
            const en_param_t *pi = en_param_info(W_SND[s]);
            if (w_in_hand(W_SND[s]))
                continue;                        /* (a part in hand keeps its sound) */
            const int hi = W_SND[s] == P_CM_SND ? EN_NCMDRAW - 1 : pi->hi,   /* (FOG PIANO comes by a style's pool only) */
                      cur = ui.w_ovr[s] >= 0 ? ui.w_ovr[s] : proj.par[W_SND[s]];
            int v;
            if (pool_size(W_SND[s])) {           /* a part with pools: from the style's, or sometimes home */
                v = (int)(w_rnd() >> 8) % 4 == 0 && ui.w_ovr[s] >= 0 ? -1 : sound_from_pool(W_SND[s], cur, w_rnd() >> 8);
            } else {
                v = (int)(w_rnd() >> 8) % (hi + 1);
                if ((int)(w_rnd() >> 8) % 4 == 0 || v == proj.par[W_SND[s]])
                    v = -1;                      /* sometimes home: the piece's own sound again */
                if (v == cur || (v < 0 && ui.w_ovr[s] < 0)) {
                    v = (cur + 1 + (int)(w_rnd() >> 8) % hi) % (hi + 1);   /* (not the sound that is playing) */
                    if (v == proj.par[W_SND[s]])
                        v = -1;
                }
            }
            ui.w_ovr[s] = (int16_t)v;
            wander_send(W_SND[s]);
            if (v >= 0) {
                const char *nm = W_SND[s] == P_PADTONE ? EN_PAD_SOUND[v] : W_SND[s] == P_DR_INST ? EN_DRONE_SOUND[v] : W_SND[s] == P_AC_WAVE ? EN_ACID_SOUND[v] :
                                 W_SND[s] == P_CM_SND ? EN_CM_SOUND[v] : EN_KIT_NAME[v];
                say(k == 0 ? "NEW KIT" : "NEW SOUND", nm);
                flip_note(W_WHAT[s], nm);
            } else {
                flip_note(W_WHAT[s], "its own");
            }
        } else if (k == 2) {                     /* some knobs set off for new places, a step from where they are (one in six: back home) */
            int j, cnt = 2 + amt + (int)(w_rnd() >> 8) % 2 + (amt == 2 ? 3 : 0);   /* (wild: seven or eight knobs) */
            for (j = 0; j < cnt; j++) {
                const int i = (int)(w_rnd() >> 8) % NWR;
                if (!w_free(i))
                    continue;
                w_move(i, w_span(i, W_PCT[amt]), 6);
                ui.w_fast |= 1ull << i;
            }
            say("FLIP", "KNOBS MOVING");
            flip_note("KNOBS", "moving");
        } else {                                 /* a few layers sit out for a while, thinning out (the drums' kick and snare always play) */
            static const uint8_t LAYER[6] = {1, 3, 5, 6, 7, 4};   /* hats, perc, acid, pad, pluck, bass: the bass only when wild */
            const int pool = amt == 2 ? 6 : 5, most = 1 + amt;
            int cnt = (int)(w_rnd() >> 8) % (most + 1), j;
            ui.w_mute = 0;
            for (j = 0; j < cnt; j++)
                ui.w_mute |= (uint8_t)(1u << LAYER[(int)(w_rnd() >> 8) % pool]);
            ui.w_mute &= (uint8_t)~(en_hand | players_tracks());   /* (a part in hand, recorded or frozen stays: the player has it) */
            trk_send();
            say("CHANGE", ui.w_mute ? "PARTS SIT OUT" : "ALL PARTS IN");
            if (ui.w_mute) {                     /* the layers out, by the mixer's names: "HAT ACD OUT" */
                static const char *const TN[8] = {"KCK", "HAT", "SNR", "PRC", "BAS", "ACD", "PAD", "PLK"};
                char out[20];
                int n = 0, b, named = 0, more = 0;
                for (b = 0; b < 8; b++)          /* one name fits the card's line, the rest as a count: "HAT +2 OUT" */
                    if (ui.w_mute >> b & 1u) {
                        const char *q = TN[b];
                        if (named == 1) {
                            more++;
                            continue;
                        }
                        named++;
                        while (*q)
                            out[n++] = *q++;
                        out[n++] = ' ';
                    }
                if (more)
                    out[n++] = '+', out[n++] = (char)('0' + more), out[n++] = ' ';
                out[n++] = 'O', out[n++] = 'U', out[n++] = 'T', out[n] = 0;
                flip_note("LAYERS", out);
            } else {
                flip_note("LAYERS", "all in");
            }
        }
    }
}
/* FLIP's sequence moves, one a call, inside the style: another of its pieces lends its drums, or the piece plays another of its patterns; another
 * piece's bass mode, or fresh figures; a new acid line; another piece's pluck style and a new pluck line; a new chord walk. The drums lent are
 * an edit of the piece (kept while the power is on, stored with it); the rest sits on the piece as FLIP's sounds do. */
static const uint8_t MAIN_PAT[4] = {0, 1, 2, 4};   /* the piece's main patterns (not the breath, not the build) */
static int w_index(int p)                        /* the W_KNOB slot of parameter p */
{
    int i;
    for (i = 0; i < NWK && W_KNOB[i] != p; i++)
        ;
    return i;
}
static void seq_set(int s, int v, int part)      /* sequence slot s plays v (the piece's own: back home); part: CHANGE's, for this part only */
{
    if (part && !(ui.ch_seqm >> s & 1u)) {
        ui.ch_seqv[s] = ui.w_seq[s];
        ui.ch_seqm |= (uint16_t)(1u << s);
    } else if (!part) {
        ui.ch_seqm &= (uint16_t)~(1u << s);      /* (FLIP's stays) */
    }
    ui.w_seq[s] = (int16_t)(v == proj.par[W_SEQ[s]] ? -1 : v);
    wander_send(W_SEQ[s]);
}
static void change_seq_restore(void)             /* the lanes CHANGE moved for the part just over, back as they were */
{
    int s;
    for (s = 0; s < NWQ; s++)
        if (ui.ch_seqm >> s & 1u) {
            ui.w_seq[s] = ui.ch_seqv[s];
            wander_send(W_SEQ[s]);
        }
    ui.ch_seqm = 0;
}
/* a drum lane the style lets move (DK_LANE_ROAM): thinned or filled (its density bouncing inside 25 .. 75, kept), held on another of the
 * piece's own patterns, or the open hat or the perc on some bars only; CHANGE's hold and bars last the part, FLIP's stay */
static int lane_move(void)
{
    static const uint8_t COND_PICK[6] = {0, 1, 2, 3, 4, 7};   /* always, odd bars, even bars, 1 of 4, 4 of 4, not in fills */
    static const char *const COND_NAME[8] = {"EVERY BAR", "ODD BARS", "EVEN BARS", "1 OF 4", "4 OF 4", "1 OF 8", "FILLS", "NO FILLS"};
    const int mask = en_roam_set(proj.genre, P_DENS), part = ui.ch_now;
    int lanes[EN_NLANE], n = 0, l, r, j;
    const char *what;
    char t[20], hold[10] = "PATTERN ";
    for (l = 0; l < EN_NLANE; l++)
        if (mask >> l & 1)
            lanes[n++] = l;
    if (!n)
        return 0;
    l = lanes[(int)(w_rnd() >> 8) % n];
    r = (int)(w_rnd() >> 8) % 3;
    if (r == 0) {
        const int i = w_index(P_DENS + l);
        w_move(i, w_span(i, part ? 30 : 60), 6);
        if (!part)
            ui.w_fast |= 1ull << i;
        what = ui.w_tgt[i] > ui.w_off[i] ? "BUSIER" : "THINNER";
    } else if (r == 1 || l < 4) {
        const int v = (int)(w_rnd() >> 8) % 4 == 0 ? 0 : 1 + MAIN_PAT[(int)(w_rnd() >> 8) % 4];   /* (one in four: the pattern's own lane) */
        seq_set(WQ_LSRC + l, v, part);
        hold[8] = (char)('0' + v), hold[9] = 0;
        what = v ? hold : "FREE";
    } else {
        const int v = COND_PICK[(int)(w_rnd() >> 8) % 6];
        seq_set(WQ_COND + l - 4, v, part);
        what = COND_NAME[v];
    }
    caps(t, EN_LANE_NAME[l], 9);                 /* "PERC ODD BARS", "HAT PATTERN 3" */
    for (n = 0; t[n]; n++)
        ;
    t[n++] = ' ';
    for (j = 0; what[j] && n < 19; j++)
        t[n++] = what[j];
    t[n] = 0;
    flip_note("DRUMS", t);
    if (part)
        say("CHANGE", t);
    return 1;
}
/* the lead's answer (P_AC_RESP: a type by the style's weights, or the style's own phrases) or its length (a style's set); the pluck's
 * character (deja vu, motif, leaps: each bouncing inside 0 .. 80) */
static void line_move(int pluck)
{
    if (pluck) {
        static const uint16_t CM_CHAR[3] = {P_CM_VU, P_CM_MOTIF, P_CM_LEAP};
        int j;
        for (j = 0; j < 1 + (int)(w_rnd() >> 9 & 1u); j++) {
            const int i = w_index(CM_CHAR[(int)(w_rnd() >> 8) % 3]);
            w_move(i, w_span(i, ui.ch_now ? 30 : 60), 6);
            if (!ui.ch_now)
                ui.w_fast |= 1ull << i;
        }
        flip_note("PLUCK", "NEW CHARACTER");
    } else if (w_rnd() >> 9 & 1u) {
        seq_set(WQ_ANSWER, (int)(w_rnd() >> 8) % 4 == 0 ? 0 : en_ac_answer(proj.genre, w_rnd()), 0);
        flip_note("LEAD", "NEW ANSWER");
    } else {
        const int set = en_roam_set(proj.genre, P_AC_LEN), cur = wander_val(P_AC_LEN, proj.par[P_AC_LEN]);
        int len, tries;
        for (tries = 0, len = cur; tries < 8 && (len == cur || !(set >> len & 1)); tries++)
            len = 4 << (int)((w_rnd() >> 8) % 3u);
        if (len != cur && (set >> len & 1)) {
            seq_set(WQ_AC_LEN, len, 0);
            flip_note("LEAD", len == 4 ? "4 STEPS" : len == 8 ? "8 STEPS" : "16 STEPS");
        } else {
            seq_set(WQ_ANSWER, en_ac_answer(proj.genre, w_rnd()), 0);
            flip_note("LEAD", "NEW ANSWER");
        }
    }
}
static void space_move(void)                     /* FLIP's space: the echo's time or the reverb's type, from the style's own (DK_ETIME_TABLE, DK_RV_TYPE_TABLE) */
{
    const int rv = w_rnd() >> 9 & 1u, s = rv ? WQ_RV_TYPE : WQ_ETIME, p = W_SEQ[s], set = en_roam_set(proj.genre, p),
              cur = wander_val(p, proj.par[p]), n = en_param_info(p)->hi + 1;
    int v = (int)(w_rnd() >> 8) % n, tries;
    for (tries = 0; tries < n && (v == cur || !(set >> v & 1)); tries++)
        v = (v + 1) % n;
    if (v == cur || !(set >> v & 1))
        return;
    seq_set(s, v, 0);
    flip_note("SPACE", rv ? (v == 0 ? "PLATE" : v == 1 ? "SHIMMER" : "GATED") : "NEW ECHO");
}
static int accent_move(void)                     /* FLIP with the composer off: a few hits of the pattern playing take another level (where the dynamics fall) */
{
    const int want = 1 + (int)(w_rnd() >> 8) % 3, pat = en_pat_now % EN_NPAT;
    int tries, n = 0;
    for (tries = 0; tries < 24 && n < want; tries++) {
        const uint32_t r32 = w_rnd();
        const int lane = (int)((r32 >> 4) % (uint32_t)EN_NLANE), step = (int)((r32 >> 12) & 15u);
        const uint8_t m = en_mod[lane][step];
        int lv = 1 + (int)((r32 >> 18) % 3u);    /* a ghost, softer, an accent (en_mod's level) */
        if (!(en_pats[pat][lane] >> step & 1u))
            continue;
        if (lv == (m >> 6 & 3))
            lv = 0;                              /* (one already there: as written again) */
        en_mod[lane][step] = (uint8_t)((m & 0x3Fu) | (uint32_t)lv << 6);
        n++;
    }
    if (n)
        flip_note("DRUMS", "NEW ACCENTS");
    return n;
}
/* k: 0..2 the drums, 3..4 the bass, 5..6 the acid, 7 the pluck, 8..9 the chords, 10 a drum lane, 11 the lead's answer or length, 12 the
 * pluck's character, 13 the space (FLIP's only); a frozen or recorded part is left alone (the chords move instead, or the space if the
 * chords are the player's). With the composer off no line moves: a drum move moves the recorded drums' accents (FLIP's stay, CHANGE's
 * are rolls that come back at the next turn), and the rest is the space. */
static void flip_seq_move(int k)
{
    const int sib = (proj.piece + 1 + (int)(w_rnd() >> 8) % (NPIECES - 1)) % NPIECES;
    if (composer_off()) {
        const int drums = (k < 3 || k == 10) && drums_recorded(), had = ui.dv_n;
        if (drums && ui.ch_now)
            change_rolls();
        if (!drums || (ui.ch_now ? ui.dv_n == had : !accent_move()))
            space_move();
        return;
    }
    if (((k == 5 || k == 6 || k == 11) && proj.par[P_AC_LOCK]) || ((k == 7 || k == 12) && proj.par[P_CM_LOCK]) || ((k < 3 || k == 10) && drums_recorded()) ||
        ((k == 3 || k == 4) && (proj.recd & RECD_BASS)))
        k = 8;
    if (k == 10 && lane_move())
        return;
    if (k == 11 || k == 12) {
        line_move(k == 12);
        return;
    }
    if (k == 13) {
        space_move();
        return;
    }
    if (k == 10)
        k = 8;
    if (k < 2) {                                 /* a kin piece lends its drums; once lent, one time in three the piece's own come back */
        uint16_t pats[EN_NPAT][EN_NLANE];
        int p, l;
        const int own = ui.own_ok && (int)(w_rnd() >> 8) % 3 == 0;
        if (!ui.own_ok) {
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    ui.own_pats[p][l] = en_pats[p][l];
            ui.own_ok = 1;
        }
        if (own)
            memcpy(pats, ui.own_pats, sizeof pats);
        else
            en_piece_pats_g(proj.genre, sib, pats);
        for (p = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[p][l] = pats[p][l];
        ui.rolled = 0;                           /* (the drums lent are the piece's own now) */
        flip_note("DRUMS", own ? "ITS OWN" : piece_name(sib));
    } else if (k == 2) {
        const int cur = wander_val(P_PATTERN, proj.par[P_PATTERN]);
        int v = MAIN_PAT[(int)(w_rnd() >> 8) % 4];
        char t[10] = "PATTERN ";
        if (v == cur)
            v = MAIN_PAT[(v == 4 ? 0 : v + 1)];
        ui.w_seq[WQ_PATTERN] = (int16_t)(v == proj.par[P_PATTERN] ? -1 : v);
        wander_send(P_PATTERN);
        t[8] = (char)('1' + v);
        t[9] = 0;
        flip_note("DRUMS", t);
    } else if (k < 5) {
        const int v = en_piece_seq_g(proj.genre, sib, P_BL_MODE);
        if (v != wander_val(P_BL_MODE, proj.par[P_BL_MODE]) && (w_rnd() >> 8 & 1u)) {
            ui.w_seq[WQ_BASS] = (int16_t)(v == proj.par[P_BL_MODE] ? -1 : v);
            wander_send(P_BL_MODE);
            flip_note("BASS", piece_name(sib));
        } else if (wander_val(P_BL_MODE, proj.par[P_BL_MODE]) == 6) {
            en_flip_seq(EN_FS_BASS);             /* (the style's riff: another of its bank's figures) */
            ui.lines_moved = 1;
            flip_note("BASS", "NEW FIGURES");
        } else {                                 /* any other mode: how the line moves, holds and glides, inside the style */
            static const uint16_t BL_FEEL[3] = {P_BL_MOVE, P_BL_LEN, P_BL_GLIDE};
            int j;
            for (j = 0; j < 2; j++) {
                const int i = w_index(BL_FEEL[(int)(w_rnd() >> 8) % 3]);
                w_move(i, w_span(i, ui.ch_now ? 30 : 60), 6);
                if (!ui.ch_now)
                    ui.w_fast |= 1ull << i;
            }
            flip_note("BASS", "NEW MOTION");
        }
    } else if (k < 7) {
        en_flip_seq(EN_FS_ACID);
        ui.lines_moved = 1;
        flip_note("LEAD", "NEW LINE");
    } else if (k == 7) {
        const int v = en_piece_seq_g(proj.genre, sib, P_CM_STYLE);
        ui.w_seq[WQ_PLUCK] = (int16_t)(v == proj.par[P_CM_STYLE] ? -1 : v);
        wander_send(P_CM_STYLE);
        en_flip_seq(EN_FS_PLUCK);
        ui.lines_moved = 1;
        flip_note("PLUCK", "NEW LINE");
    } else if (proj.recd & RECD_CHORDS) {        /* the player's chords stay: the space moves instead */
        space_move();
    } else {
        en_flip_seq(EN_FS_CHORDS);
        ui.lines_moved = 1;
        flip_note("CHORDS", "NEW WALK");
    }
}
