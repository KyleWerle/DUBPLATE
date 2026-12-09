/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------------------ the bass line --- */
/* The drone as a bass line (P_BL_MODE): a note on the steps its mode chooses, on the chord's root (or a chord tone, an octave, an approach note), held
 * for Length and let go; each note opens the filter again (the Drone env page's attack and decay). 1 Root: the genre's rhythm. 2 Kick: where the kick
 * hits. 3 Eighths. 4 Off-beat. 5 Walk: a note a beat, root, third or fifth, fifth, then an approach to the next. 6 Riff: the genre's figure.
 * 7 .. 15: a figure by name, whatever the genre (BL_FIG). A figure is a mask of the bar's sixteenths and four intervals, one a hit (the fifth hit
 * takes the first again), so a figure of four hits plays the same each bar. Move is how often a note goes up an octave, to the fifth or to the
 * scale note below the root instead. The fifth is the perfect fifth unless the chord has an altered one (bl_fifth; a 9th, Dub or Fourths chord
 * leaves the fifth out of its voicing). A breakdown plays none. */
static const uint16_t BL_ROOT[] = DK_BL_ROOT_TABLE;   /* from dk_styles.h */
STYLE_ROWS(BL_ROOT);
typedef struct { uint16_t mask; int8_t iv[4]; } bl_fig_t;
static const bl_fig_t BL_RIFF[] = DK_BL_RIFF_TABLE;   /* from dk_styles.h */
STYLE_ROWS(BL_RIFF);
typedef struct { uint16_t mask; int8_t iv[8]; } bl_bar_t;
static const bl_bar_t BL_BANK[][DK_BL_NBANK] = DK_BL_BANK_TABLE;
STYLE_ROWS(BL_BANK);
static const uint8_t BL_SNAP[] = DK_BL_SNAP_TABLE;   /* 1: the bank's notes snap to the scale; 0: its semitones as written */
STYLE_ROWS(BL_SNAP);
static uint8_t bl_ab[2], bl_turn, bl_fig = 0xFF;   /* the bank's plan: this phrase's two mains and its turnaround; this bar's figure (0xFF: none yet) */
static const bl_fig_t BL_FIG[EN_NBLFIG] = {      /* the figures by name (the bass line's modes 7 ..): see BL_FIG_NAME */
    {0x5555, {0, 12, 0, 12}},                   /* Octaves: eighths, root and octave (disco) */
    {0x0441, {0, 0, 12, 0}},                    /* Two-step: 1, and-of-2, and-of-3 (garage, drum and bass) */
    {0x0149, {0, 0, 7, 5}},                     /* One-drop: 1, a-of-1, and-of-2, 3 (reggae) */
    {0x2449, {0, 0, 7, 0}},                     /* Log drum: 1, a-of-1, and-of-2, and-of-3, a-of-4 (amapiano) */
    {0x0449, {0, 7, 0, 12}},                    /* Skippy: 1, a-of-1, and-of-2, and-of-3, up to the fifth and the octave */
    {0x0509, {0, 12, 7, 0}},                    /* Funk: 1, a-of-1, 3, and-of-3 */
    {0x1121, {0, 0, 12, 7}},                    /* Big beat: 1, e-of-2, 3, 4 */
    {0x0501, {0, 0, 7, 5}},                     /* Dub: 1, 3, and-of-3 */
    {0x7777, {0, 0, 0, 12}},                    /* Gallop: three sixteenths a beat, an octave moving through them */
};
static int bl_fit(int n)
{
    while (n < 24)
        n += 12;
    while (n > 83)
        n -= 12;
    return n;
}
static int bl_below(int root)                   /* the scale note just below the root (a semitone below if the scale has none within two) */
{
    int d;
    for (d = 1; d <= 2; d++)
        if (pool >> (((root - d - par[P_ROOT]) % 12 + 12) % 12) & 1u)
            return root - d;
    return root - 1;
}
static const uint8_t BL_FALL[] = DK_BL_FALL_TABLE;
STYLE_ROWS(BL_FALL);
typedef struct { int8_t ghosts, restrikes, spread_db, cut_spread; uint8_t sub_under_db; } bl_roles_t;
static const bl_roles_t BL_ROLES[] = DK_BL_ROLES_TABLE;
STYLE_ROWS(BL_ROLES);
static const int8_t BL_END[][END_N] = DK_BL_END_TABLE;
STYLE_ROWS(BL_END);
static float bl_rand(void);
static int bl_end_pick(void)                    /* the phrase's end: a gesture by the style's weights, not the last one again */
{
    const int8_t *w = BL_END[sty(PS_BASS)];
    int k, sum = 0, r;
    if (bl_rand() * 100.0f >= (float)w[END_N - 1])
        return END_NONE;
    for (k = 0; k < END_N - 1; k++)
        sum += k + 1 == bl_end_last ? 0 : w[k];
    if (!sum)
        return END_NONE;
    r = (int)(bl_rand() * (float)sum);
    for (k = 0; k < END_N - 2; k++) {
        const int wk = k + 1 == bl_end_last ? 0 : w[k];
        if (r < wk)
            break;
        r -= wk;
    }
    bl_end_last = (uint8_t)(k + 1);
    bl_end_iv = bl_rand() < 0.7f ? 12 : 7;
    return k + 1;
}
static float bl_rand(void)
{
    bl_rng ^= bl_rng << 13;
    bl_rng ^= bl_rng >> 17;
    bl_rng ^= bl_rng << 5;
    return (float)(bl_rng >> 8) * (1.0f / 16777216.0f);
}
static void bl_shape(int role, int st)         /* the note's levels and filter start, by its role and its place in the bar */
{
    const int g = sty(PS_BASS);
    const bl_roles_t *r = &BL_ROLES[g];
    const int fam = bass_fam();
    if (role == BR_DROP) {                      /* darker and longer, not louder */
        bl_top_g = bl_sub_g = 1.0f;
        bl_cut = -0.5f;
    } else if (role == BR_GHOST) {              /* the same bass played softer */
        bl_top_g = 0.5f;
        bl_sub_g = 0.32f;
        bl_cut = -0.75f;
    } else {                                    /* a riff note: the same step sounds the same each bar (the sound, the style and the root pick it) */
        const uint32_t h = mix32(((uint32_t)st * 2654435761u) ^ ((uint32_t)par[P_DR_INST] * 40503u + (uint32_t)g * 977u + (uint32_t)chord_pcs[0] * 131u));
        const float place = (st & 3) == 0 ? 1.0f : (st & 1) ? -1.0f : 0.0f;
        const float u = fm_clampf(0.3f * place + 0.6f * ((float)(h & 1023u) * (1.0f / 1023.0f) - 0.5f), -0.5f, 0.5f);   /* louder is brighter */
        bl_top_g = fm_db2lin((float)r->spread_db * BFAM[fam].spread * u);
        bl_sub_g = fm_db2lin(BFAM[fam].sub_db * place);
        if (r->sub_under_db && role != BR_DEEP)
            bl_sub_g *= fm_db2lin(-(float)r->sub_under_db);
        bl_cut = 0.1f * (float)r->cut_spread * BFAM[fam].spread * u;
    }
}
#ifdef EN_HOST
uint32_t en_bl_drops;
float en_bl_env(void) { return bl_env; }
#endif
int en_phrase_bar(void) { return (int)((bars - 1u) & 3u); }
int en_build_bars(void) { return SECT[sty(PS_MIX)].build; }
static float bl_sl;                             /* a held figure's sixteenth, samples: the slow clock's on a slow line (Length stays in fast sixteenths) */
static void bl_note(int n, int hold, int role, int st)   /* hold: sixteenths the note holds at least (a held figure); 0: Length alone */
{
    const float len = (0.25f + 0.0475f * (float)par[P_BL_LEN]) * step_len;
    const int fall = BL_FALL[sty(PS_BASS)];
    bl_fall = fall ? 1.0f - 1.0f / (0.1f * (float)fall * EN_SR) : 0.99994785f;
    sb_fall = 1.0f - 0.5f * (1.0f - bl_fall);
    n = bl_fit(n);
    bass.target = (float)n;
    sm_strike();
    if (!par[P_BL_GLIDE] || bass.note < 1.0f)
        bass.note = (float)n;
    midi(0x82, bass.midi_note, 0);
    bl_dive_k = 0.0f;
    bl_shape(role, st);
#ifdef EN_HOST
    en_bl_drops += role == BR_DROP;
#endif
    midi(0x92, (uint32_t)n, role == BR_GHOST ? 50 : 90);
    bass.midi_note = (uint8_t)n;
    bass.env_up = 1;
    bl_up = 1;
    sb_up = 1;
    if (role == BR_DROP && hold < 4)
        hold = 4;
    bl_gate = role == BR_GHOST ? 0.3f * step_len : hold ? fm_maxf(len, ((float)hold - 0.15f) * bl_sl) :
              len * BFAM[bass_fam()].gate;
}
static void bl_go(int n, int hold, int32_t w, int st, int role)
{
    if (!ar_ok(EN_TR_DRONE, st))
        return;                                 /* the arrangement thins it */
    if (bl_endg == END_UP && st >= 12 && role != BR_GHOST)
        n += bl_end_iv;                         /* UP's beat: the figure lifted */
    if (role != BR_GHOST) {
        bl_struck = 1;
        bl_age = 0;
        bl_moved = (uint8_t)(n != bl_last_n);
        bl_last_n = n;
    }
    if (bl_wait > 0) {                          /* the last one is still waiting: it sounds now */
        bl_wait = 0;
        bl_note(bl_pn, bl_phold, bl_prole, bl_pst);
    }
    if (w > 0) {
        bl_pn = n;
        bl_phold = hold;
        bl_prole = role;
        bl_pst = st;
        bl_wait = w;
    } else {
        bl_note(n, hold, role, st);
    }
}
static int bl_fifth(void)                       /* the fifth above the root, semitones: the chord's altered fifth if it has one (diminished, augmented), else the perfect fifth (a 9th chord leaves it out of the voicing, not the harmony), or the scale's if that is not in the scale */
{
    int k;
    for (k = 1; k < chord_nt; k++) {
        const int d = (chord_pcs[k] - chord_pcs[0] + 12) % 12;
        if (d == 7)
            return 7;
        if (d == 6 || d == 8)
            return d;
    }
    return pool >> (((chord_pcs[0] + 7 - par[P_ROOT]) % 12 + 12) % 12) & 1u ? 7 : 6;
}
#include "../dubplate/bass.inc"

/* NEW BASS: the drop brings another of the style's basses (from its pool, as FLIP takes one: a rare sound one time in three) and a phrase
 * that opens away from home. Its own random stream, so the engine's is the same with or without it. */
static void newbass_take(void)
{
    const int g = sty(PS_BASS);
    uint32_t r;
    int n = 0, k, v;
    while (en_sound_pool(P_DR_INST, g, n) >= 0)
        n++;
    r = nb_rng = nb_rng * 1664525u + 1013904223u;
    for (k = 0; k < n; k++) {
        v = en_sound_pool(P_DR_INST, g, (int)(((r >> 16) + (uint32_t)k) % (uint32_t)n));
        if ((v & EN_POOL_RARE) && (r >> 8) % 3u)
            continue;
        v &= ~EN_POOL_RARE;
        if (v == par[P_DR_INST])
            continue;
        par[P_DR_INST] = (int16_t)v;
        en_newbass = (uint8_t)(v + 1);
        break;
    }
    if (par[P_BL_MODE] == 6 && BL_BANK[g][0].mask) {
        bl_fig = 0xFF;
        bl_away = 1;
    }
}

static int bl_role_at(int st, uint32_t bar)    /* a note's role by its place: the phrase's first beat (or a drop's) the drop, else a riff note */
{
    return st == 0 && (drop_hit || !(bar & 3u)) ? BR_DROP : BR_RIFF;
}
static void bl_step(int st, int32_t w)
{
    const int mode = par[P_BL_MODE], g = sty(PS_BASS);
    static const uint16_t STRIKES[5] = {0x0000, 0x0001, 0x0101, 0x1101, 0x1111};   /* the beats a held note's top is struck on, by count */
    int hit = 0, iv = 0, root, bank, role, ls = st;
    uint32_t bar;
    const int on = lane_at(SL_BASS, &ls, &bar);   /* (the player's line keeps the fast bar it was written on) */
    bl_struck = 0;
    if (bl_age < 255)
        bl_age++;
    if (bass.play || !en_playing || !nsteps)
        return;
    if (on && ls == 0 && bl_endg) {             /* the gesture's beat is over */
        if (bl_endg == END_DIVE && !mode)
            bass.target += 12.0f;   /* the drone comes back up */
        bl_endg = bl_subout = 0;
        bl_dive_k = 0.0f;
    }
    if (blr_on) {                               /* the player's line: its notes from the chord's root, each as long as it was held, each its place's role */
        int hold = 1;
        if (!blr[st])
            return;
        while (st + hold < EN_BL_STEPS && (blr_tie >> (st + hold) & 1u))
            hold++;
        bl_sl = step_len;
        bl_go(36 + chord_pcs[0] % 12 + 12 * (par[P_BASSOCT] + par[P_OCT]) + blr[st] - EN_BL_ZERO, hold, w, st, bl_role_at(st, bars - 1u));
        return;
    }
    if (!on)
        return;
    st = ls;
    bl_sl = lane_len(SL_BASS);
    if (st == 12 && (bar & 3u) == 3u && sec == SEC_GROOVE && !fill_hold) {
        bl_endg = (uint8_t)bl_end_pick();
#ifdef EN_HOST
        en_bl_ends += bl_endg != END_NONE;
#endif
        if (bl_endg == END_UP && !mode)
            bl_endg = END_NONE;    /* (the drone has no note to lift: it holds the chord) */
        if (bl_endg == END_DIVE && (!mode || bl_gate > 0.0f)) {   /* the note sounding falls an octave */
            bass.target -= 12.0f;
            bl_dive_k = 1.0f / (0.15f * EN_SR);
        }
        bl_subout = (uint8_t)(bl_endg == END_SUBOUT);
    }
    if (st == 0 && !(bar & 3u)) {               /* the phrase: the piece's strikes in or out */
        const int most = BL_ROLES[g].restrikes + BFAM[bass_fam()].strikes;
        const uint32_t h = mix32((uint32_t)par[P_DR_INST] * 40503u ^ (uint32_t)par[P_TEMPO] * 977u ^ (uint32_t)mode * 131u ^
                                 (uint32_t)par[P_DR_CUT] * 2654435761u ^ (uint32_t)g);   /* the piece, by what it holds */
        const int in = (BASS_ARR[g].strike_parts >> part & 1u) && bl_rand() * 100.0f < (float)BASS_ARR[g].strike_odds;
        bl_strike_n = (uint8_t)(in && most ? 1 + (int)(h % (uint32_t)most) : 0);
    }
    if (!mode) {                                /* the drone: its top struck on the piece's beats, the sub holding */
        if (sec != SEC_BREAK && STRIKES[bl_strike_n < 4 ? bl_strike_n : 4] >> st & 1 && ar_ok(EN_TR_DRONE, st)) {
            bass.env_up = 1;
            bl_cut = BL_STRIKE_CUT;
            bl_struck = 1;
            bl_age = 0;
            bl_moved = (uint8_t)((int)bass.target != bl_last_n);
            bl_last_n = (int)bass.target;
        }
        return;
    }
    bank = mode == 6 && BL_BANK[g][0].mask;
    if (st == 0) {
        bl_beat = 0;
        bl_ghosts = (uint8_t)BL_ROLES[g].ghosts;
        bl_strikes = bl_strike_n;
        if (bank)
            bl_plan(bar);
    }
    bank = bank && bl_fig != 0xFF;
    if (sec == SEC_BREAK) {                     /* no new notes; the style's breakdown lets the note sounding fall away, or lets it go (the arrangement takes the drone) */
        const int breakdown = SECT[sty(PS_MIX)].bass;
        if (breakdown == DK_BD_OUT && !ar_held(EN_TR_DRONE))
            bl_gate = 0.0f, bl_wait = 0;
        else if (breakdown == DK_BD_FALLS && bl_gate > 0.0f && !ar_held(EN_TR_DRONE))
            bl_gate = fm_maxf(bl_gate, 8.0f * EN_SR);   /* held on, it fades by the style's fall */
        return;
    }
    switch (mode) {
    case 1: hit = BL_ROOT[g] >> st & 1; break;
    case 2: hit = bl_kick && sec != SEC_BUILD; break;
    case 3: hit = !(st & 1); break;
    case 4: hit = (st & 3) == 2; break;
    case 5: hit = !(st & 3); break;
    case 6: hit = bank ? bl_beat < bl_cur.n && bl_cur.st[bl_beat] == st : BL_RIFF[g].mask >> st & 1; break;
    default: hit = BL_FIG[(mode - 7) % EN_NBLFIG].mask >> st & 1; break;
    }
    if (drop_hit && st == 0)
        hit = 1;
    if (bl_endg == END_DIVE && st > 12)
        return;                                 /* the dive has the beat */
    if (!hit && st == 12 && bl_endg == END_UP && bl_last_n) {   /* UP on a held note: a new one over it */
        bl_go(bl_last_n, 0, w, st, BR_RIFF);
        return;
    }
    if (!hit) {
        if (!(st & 3) && bl_strikes && bl_gate > 2.0f * bl_sl && ar_ok(EN_TR_DRONE, st)) {   /* a held note: its top struck again, the sub holds */
            bl_strikes--;
            bass.env_up = 1;
            bl_cut = BL_STRIKE_CUT;
        } else if ((st & 3) && st < 15 && mode != 5 && bl_ghosts && bl_gate <= 0.0f && bass.target > 0.0f && bl_rand() < BL_GHOST_P) {
            bl_ghosts--;                        /* a ghost in a gap: the last note again, softer */
            bl_go((int)bass.target, 0, w, st, BR_GHOST);
        }
        return;
    }
    role = bl_role_at(st, bar);
    root = bl_fit(36 + chord_pcs[0] % 12 + 12 * (par[P_BASSOCT] + par[P_OCT]));
    if (mode == 5) {                            /* the walk */
        const int beat = st >> 2, three = chord_nt > 1 ? root + (chord_pcs[1] - chord_pcs[0] + 12) % 12 : root + 3,
                  five = root + bl_fifth();
        int n = root;
        if (beat == 1)
            n = frand() < 0.5f ? three : five;
        else if (beat == 2)
            n = five;
        else if (beat == 3 && frand() * 100.0f < (float)par[P_BL_MOVE] + 20.0f)
            n = bl_below(root);
        bl_go(n, 0, w, st, role);
        bl_beat++;
        return;
    }
    if (bank) {                                 /* the bank's bar: its phrases develop it (bl_plan), no moves by chance */
        if (bl_beat < bl_cur.n && bl_cur.st[bl_beat] == st) {
            const int iv = bl_cur.iv[bl_beat], len = bl_cur.len[bl_beat];
            bl_beat++;
            if (iv != DK_BL_OFF)
                bl_go(BL_SNAP[g] ? bl_snap(root + iv) : bl_minor(root + iv), len, w, st, role == BR_RIFF && (st == 0 || iv <= -11) ? BR_DEEP : role);
            else if (drop_hit && st == 0)       /* a drop's downbeat sounds over a rest */
                bl_go(root, 0, w, st, role);
        } else {
            bl_go(root, 0, w, st, role);        /* (a drop's downbeat the figure lacks) */
        }
        return;
    }
    if (mode == 6)
        iv = BL_RIFF[g].iv[bl_beat & 3];
    else if (mode > 6)
        iv = BL_FIG[(mode - 7) % EN_NBLFIG].iv[bl_beat & 3];
    if (frand() * 100.0f < (float)par[P_BL_MOVE]) {   /* a move: the octave, the fifth, or the note below the root */
        const float r = frand();
        iv = r < 0.5f ? 12 : r < 0.8f ? bl_fifth() : bl_below(root) - root;
    }
    bl_go(root + iv, 0, w, st, role);
    bl_beat++;
}

static void stab_fire(float envv)
{
    int i;
    stab_env = envv;
    stab_k = fm_expf(-6.9f * 32.0f / (0.08f * fm_exp2f((float)par[P_PE_REL] * 0.04f) * EN_SR));
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        if (v->play)                            /* played from the keys: not stabbed */
            continue;
        if (v->midi_note)
            midi(0x80, v->midi_note, 0);
        v->note = v->target;
        v->hand = 0;
        v->hf = 1.0f;
        v->voices = (uint8_t)pad_osc();
        v->midi_note = (uint8_t)v->target;
        midi(0x90, v->midi_note, (uint32_t)(60.0f + 40.0f * stab_env));
    }
}
static int32_t loose(int32_t sw, float ms)      /* the swing's delay and a little more (Humanize, r*r: mostly small; ms at 100) for a voice that plays on the tick */
{
    if (par[P_HUMAN]) {
        const float r = frand();
        sw += (int32_t)(r * r * (float)par[P_HUMAN] * 0.01f * ms * 0.001f * EN_SR);
    }
    return sw;
}

static float dr_marked(float vel, uint32_t md)  /* a hit's velocity on a step with its level (md: the step's en_mod), as Accents scales it (50: as marked) */
{
    static const float LV[4] = {1.0f, 0.4f, 0.7f, 1.12f};   /* normal, ghost, soft, accent */
    return fm_clampf(vel * (1.0f + (LV[md >> 6 & 3u] - 1.0f) * (float)par[P_ACCENT] * 0.02f), 0.05f, 1.0f);
}

/* the grid: one call a sixteenth (MIDI clock: 6 ticks) */
static uint32_t sixteenth;
static int32_t step_t;                          /* samples into this sixteenth (the gate's clock) */
static uint8_t var_exit, stop_exit;             /* a brake or spin-back let go, spun up: leaving on the next sixteenth; a tape stop let go: back on the next beat */
static void rpt_engage(int r);
static void rpt_refresh(int st);
static void ring_leave(void);
static void flx_tick(int st);
static uint64_t fx_on;
/* The pad's comping: the steps of the bar its stabs fall on. Comp 2 .. 8 chooses one; Auto takes the genre's (hypnotic: the off-beats, as ever). */
static const uint16_t COMP_MASK[7] = {0x4444, 0x1111, 0x4949, 0x0041, 0x2448, 0x0401, 0x5555};   /* off-beat, on-beat, 3-3-2, Charleston, syncopated, sparse, eighths */
static const uint16_t COMP_GENRE[] = DK_COMP_TABLE;   /* from dk_styles.h */
STYLE_ROWS(COMP_GENRE);
/* THE PAD'S CLIMATE (padv2.txt 14): the arrangement moves the pad's colour, not its notes. A breakdown opens it slowly, a build
 * lifts it a little, the drop focuses it (darker, then back over about four bars), and while the bass rests (its phrase end's SUB OUT)
 * the pad comes forward. On a phrase's last bar in the dub styles the pad may dissolve into the echo. */
#define PAD_GEST_STYLES (1u << DK_MINIMAL | 1u << DK_GHOST | 1u << DK_ATMOS | 1u << DK_DAYBREAK | 1u << DK_ROOTS | 1u << DK_UPDRAFT)
#define PAD_GEST_CHANCE 0.33f
static void pad_climate(int st)
{
    if (drop_hit && st == 0)
        pad_focus = -0.5f;
    pad_focus *= 0.97f;                         /* (a sixteenth: 4 bars to a seventh) */
    pad_clt = 0.6f * fm_maxf(brk, 0.0f) + (sec == SEC_BUILD ? 0.3f : 0.0f) + (bl_subout ? 0.35f : 0.0f) + pad_focus;
    if (st == 0) {
        pad_ect = 1.0f;
        if ((PAD_GEST_STYLES >> sty(PS_PAD) & 1u) && ((bars - 1u) & 7u) == 7u && ((bars - 1u) >> 3) != pad_gest_phrase) {
            pad_gest_phrase = (bars - 1u) >> 3;
            if (pd_rand() < PAD_GEST_CHANCE)
                pad_ect = 3.0f;
        }
    }
}

static uint16_t comp_mask(void)
{
    const int c = par[P_PAD_COMP];
    return c >= 2 ? COMP_MASK[c - 2] : COMP_GENRE[sty(PS_PAD)];
}
static int comp_hit(int st) { return comp_mask() >> st & 1; }

/* The genre's ghost notes: steps where a soft snare (or kick) may sound that the pattern does not have, with the chance Ghosts gives (at 100: six in ten). */
static const uint16_t GHOST_SN[] = DK_GHOST_SN_TABLE;
STYLE_ROWS(GHOST_SN);
static const uint16_t GHOST_KK[] = DK_GHOST_KK_TABLE;
STYLE_ROWS(GHOST_KK);

