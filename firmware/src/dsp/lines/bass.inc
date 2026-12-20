/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE BASS'S MOTION (DUBPLATE): the drone LFO's cycle changes beat by beat from the style's table, the LFO restarted on the beat, so the wobble is
 * part of the groove; and now and then a lift, a fill in the bass: the filter opens and the resonance rises for a bar or its second half. */
static const dk_bm_t BM[] = DK_BM_TABLE;
STYLE_ROWS(BM);
static const float BM_BEATS[6] = {4.0f, 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 2.0f};
static const uint8_t BM_SHAPE[7] = {0, 0, 1, 2, LFO_SAW_DOWN, 3, LFO_DIP};   /* a beat's shape (DK_BM_*): the knob's, sine, triangle, saw up, saw down, square (a gate), dip */
static uint8_t bm_code, bm_shape, bm_left, bm_plan, bm_row;   /* the wobble's cycle now (0: the Rate knob's) and its shape (0: the Shape knob's); the lift's sixteenths left; this bar's lift (0 none, 1 whole, 2 second half); this bar's row */
static uint8_t bm_ab[2], bm_turn, bm_part = 0xFF;   /* the phrase's two bars and its turnaround; the part they were drawn for */
static float bm_lift, bm_lift_tgt;                   /* the lift, gliding to its target */
static int bl_pick(int n);
static void bm_bar(const dk_bm_t *m, uint32_t bar)   /* the bar's row of the bank: A B A and a turnaround, the part's set (DK_BM_TABLE) */
{
    const uint32_t pos = bar & 3u;
    const int ans = part == EN_PART_B && m->nans, from = ans ? m->nhome : 0, n = ans ? m->nans : m->nhome;
    const int fresh = part != bm_part;
    if (fresh || pos == 0u) {
        if (fresh || (bar & 7u) == 0u) {
            bm_ab[0] = (uint8_t)(from + (fresh || n < 2 ? 0 : bl_pick(n)));
            bm_ab[1] = (uint8_t)(from + (n < 2 ? 0 : (bm_ab[0] - from + 1 + bl_pick(n - 1)) % n));
        }
        bm_turn = (uint8_t)(m->nturn ? m->nhome + m->nans + bl_pick(m->nturn) : bm_ab[1]);
        bm_part = part;
    }
    if (pos == 3u)
        bm_row = bm_turn;
    else if (n > 1 && frand() < 0.25f * evolve)  /* Evolve: now and then another bar of the set */
        bm_row = (uint8_t)(from + bl_pick(n));
    else
        bm_row = bm_ab[pos & 1u];
}
static float bm_ph0;                                /* the wobble's phase as the bar began (the Bass page's picture) */
static void bm_step(int st)
{
    const dk_bm_t *m = &BM[sty(PS_BASS)];
    uint32_t bar;
    if (!lane_at(SL_WOBBLE, &st, &bar))
        return;
    if (st == 0)
        bm_ph0 = drone_lfo.ph;
    if (bm_left && !--bm_left)
        bm_lift_tgt = 0.0f;
    if (!en_playing || sec == SEC_BREAK || (!par[P_DL_DEPTH] && !m->oct)) {
        bm_code = bm_shape = bm_left = bm_plan = 0;
        bm_lift_tgt = 0.0f;
        return;
    }
    if (st == 0) {
        const int end = (bar & 3u) == 3u, pct = end ? m->end : m->any;
        bm_bar(m, bar);
        bm_plan = (uint8_t)(!bm_left && sec == SEC_GROOVE && frand() * 100.0f < (float)pct ? (frand() < 0.5f ? 1 : 2) : 0);
    }
    if ((st == 0 && bm_plan == 1) || (st == 8 && bm_plan == 2)) {
        bm_left = (uint8_t)(16 - st);
        bm_lift_tgt = 1.0f;
    }
    if (!(st & 3)) {                            /* a beat: its wobble */
        const int cell = m->beat[bm_row % DK_BM_NROW][st >> 2], code = bm_left && m->code ? m->code : cell & 7;
        if (code && !(code == 5 && (st & 4)))
            drone_lfo.ph = 0.0f;
        bm_code = (uint8_t)code;
        bm_shape = (uint8_t)(cell >> 4 < 7 ? cell >> 4 : 0);
    }
}

/* THE SUB MOTION (DK_SM_TABLE): the sub's own movement inside the bass voice, apart from the top's wobble, so the notes stay and
 * the sub moves under them. Bars of four beats in three groups, picked as the wobble's are (home in every part but B, answer in B, turn on a phrase's last bar),
 * each beat a move and how long it takes. A pitch move (a dive from above into the note, a bend away and back, a drop to the octave
 * below) waits for the beat's next struck note; a level move (a swell, a fade, a dip, a gate on every other sixteenth, a pulse: the sub ducked
 * and let back up every cycle through the beat) starts on the beat.
 * A hold beat lets a move run on; a fade stays down until the next note. The moves set two targets once a chunk, read by render_bass:
 * sl_pitch (semitones, the whole bass) and sl_lvl (the sub's gain, through its 5 ms smoother). Its own random stream: a style whose
 * rows are all hold renders as it did. The close (DK_SM_TABLE's close, close_t), the dub bass's bloom: each struck note starts its
 * filter at the piece's cutoff and closes it that many octaves under until the next note; sm_strike sets it going, render_bass adds
 * it to the cutoff. The piece's depth (the Bass page's Sub move, en_sub_depth) scales every move's size; an octave
 * drop cannot be half a drop, so it plays whole from half depth up and not under it. */
static const dk_sm_t SM[] = DK_SM_TABLE;
STYLE_ROWS(SM);
enum { SM_HOLD, SM_DIVE, SM_BEND, SM_DROP, SM_SWELL, SM_FADE, SM_DIP, SM_GATE, SM_PULSE };
static const uint8_t SM_STEPS[5] = {1, 2, 4, 8, 16};   /* a move's length in sixteenths: 1/16, 1/8, 1/4, 1/2, a bar */
#define SM_SEED 0x7F4A7C15u
static uint32_t sm_rng = SM_SEED;
static uint8_t sm_ab[2], sm_turn, sm_row, sm_part = 0xFF, sm_arm, sm_pc, sm_lc;   /* the phrase's bars, this bar's row; the armed pitch move; the moves running */
static float sm_pa, sm_la;                       /* the pitch move's and the level move's age, in sixteenths */
static float sl_pitch, sl_lvl = 1.0f;          /* the sub motion's targets: the bass's pitch (semitones), the sub's gain */
static float sm_close, sm_close_to, sm_close_k;  /* the close: octaves under the piece's cutoff now, where it heads, its step each 32 samples (render_bass) */
static float sm_depth = 1.0f;                   /* the piece's depth: 0 a solid wall .. 1 the style's whole motion */
static int sm_pick(int n)
{
    sm_rng ^= sm_rng << 13;
    sm_rng ^= sm_rng >> 17;
    sm_rng ^= sm_rng << 5;
    return (int)((sm_rng >> 8) % (uint32_t)n);
}
static void sm_bar(const dk_sm_t *m, uint32_t bar)
{
    const uint32_t pos = bar & 3u;
    const int ans = part == EN_PART_B && m->nans, from = ans ? m->nhome : 0, n = ans ? m->nans : m->nhome;
    if (part != sm_part || (bar & 7u) == 0u) {
        sm_ab[0] = (uint8_t)(from + (n < 2 ? 0 : sm_pick(n)));
        sm_ab[1] = (uint8_t)(from + (n < 2 ? 0 : (sm_ab[0] - from + 1 + sm_pick(n - 1)) % n));
        sm_part = part;
    }
    if (pos == 0u)
        sm_turn = (uint8_t)(m->nturn ? m->nhome + m->nans + sm_pick(m->nturn) : sm_ab[1]);
    sm_row = pos == 3u ? sm_turn : sm_ab[pos & 1u];
}
static void sm_step(int st)                     /* each sixteenth, before the bass plays it */
{
    const dk_sm_t *m = &SM[sty(PS_BASS)];
    uint32_t bar;
    if (!lane_at(SL_BASS, &st, &bar))
        return;
    if (!m->nhome || !en_playing) {
        sm_arm = sm_pc = sm_lc = 0;
        return;
    }
    if (st == 0)
        sm_bar(m, bar);
    if (!(st & 3)) {
        const uint8_t cell = m->beat[sm_row % DK_BM_NROW][st >> 2];
        const int mv = cell >> 4;
        sm_arm = 0;
        if (mv >= SM_DIVE && mv <= SM_DROP)
            sm_arm = cell;
        else if (mv) {
            sm_lc = cell;
            sm_la = 0.0f;
        }
    }
}
static void sm_strike(void)                     /* the bass struck a note: its filter opens for the close; an armed pitch move starts; a fade that has run lets go */
{
    const dk_sm_t *m = &SM[sty(PS_BASS)];
    if (m->close) {
        sm_close = 0.0f;
        sm_close_to = -0.1f * (float)m->close * sm_depth;
        sm_close_k = 1.0f - fm_expf(-32.0f / ((float)(m->close_t ? m->close_t : 1) * 0.01f * EN_SR));
    } else {
        sm_close = sm_close_to = 0.0f;          /* (a style without one: none left over from the last style) */
    }
    if (sm_arm) {
        sm_pc = sm_arm;
        sm_pa = 0.0f;
        sm_arm = 0;
    }
    if (sm_lc >> 4 == SM_FADE && sm_la >= (float)SM_STEPS[(sm_lc & 15) % 5])
        sm_lc = 0;
}
static int sm_pitch_at(const dk_sm_t *m, int cell, float age, float *p, float *drop)   /* a pitch move's semitones at its age (sixteenths); 0: it has run */
{
    const float len = (float)SM_STEPS[(cell & 15) % 5], t = age / len;
    if (t >= 1.0f)
        return 0;
    if (cell >> 4 == SM_DIVE)
        *p = 0.1f * (float)m->dive * (1.0f - t) * (1.0f - t);
    else if (cell >> 4 == SM_BEND)
        *p = -0.4f * (float)m->bend * t * (1.0f - t);
    else if (sm_depth >= 0.5f)
        *drop = -12.0f;
    return 1;
}
static int sm_level_at(const dk_sm_t *m, int cell, float age, float *db)   /* a level move's dB at its age; 0: it has run (a fade holds) */
{
    const int mv = cell >> 4;
    const float len = (float)SM_STEPS[(cell & 15) % 5], t = fm_minf(age / (mv == SM_PULSE ? 4.0f : len), 1.0f);
    switch (mv) {
    case SM_SWELL: *db = -(float)m->swell * (1.0f - t); break;
    case SM_FADE: *db = -(float)m->fade * t; break;
    case SM_DIP: *db = -4.0f * (float)m->dip * t * (1.0f - t); break;
    case SM_PULSE: {                            /* down on each cycle's start, back up across it: the beat through */
        const float u = age / len - (float)(int)(age / len);
        *db = t < 1.0f ? -(float)m->pulse * (1.0f - u) * (1.0f - u) : 0.0f;
        break;
    }
    default: *db = t < 1.0f && ((int)age & 1) ? -(float)m->gate : 0.0f; break;   /* the gate: every other sixteenth down */
    }
    return t < 1.0f || mv == SM_FADE;
}
static void sm_update(uint32_t n)               /* once a chunk: the moves' targets for render_bass */
{
    const dk_sm_t *m = &SM[sty(PS_BASS)];
    const float adv = (float)n / lane_len(SL_BASS);
    float p = 0.0f, drop = 0.0f, db = 0.0f;
    if (sm_pc) {
        if (!sm_pitch_at(m, sm_pc, sm_pa, &p, &drop))
            sm_pc = 0;
        sm_pa += adv;
    }
    if (sm_lc) {
        if (!sm_level_at(m, sm_lc, sm_la, &db))
            sm_lc = 0;
        sm_la += adv;
    }
    sl_pitch = p * sm_depth + drop;
    db *= sm_depth;
    sl_lvl = db < 0.0f ? fm_db2lin(db) : 1.0f;
#ifdef EN_HOST
    en_sm_moved += sl_pitch != 0.0f || sl_lvl != 1.0f || sm_close != 0.0f;
#endif
}
#ifdef EN_HOST
uint32_t en_sm_moved;
#endif

/* THE BASS PAGE'S PICTURE (app/draw/scope.c): this bar as its rows plan it. Each beat's cells, for the names (a wobble left to the Bass LFO
 * page's own while bm_step rests); 0: the style has no sub motion. */
int en_bass_motion_cells(uint8_t sub_cells[4], uint8_t wob_cells[4])
{
    const int g = sty(PS_BASS);
    const dk_sm_t *m = &SM[g];
    const dk_bm_t *w = &BM[g];
    const int wob_on = en_playing && sec != SEC_BREAK && (par[P_DL_DEPTH] || w->oct);
    int b;
    for (b = 0; b < 4; b++) {
        sub_cells[b] = m->nhome ? m->beat[sm_row % DK_BM_NROW][b] : 0;
        wob_cells[b] = wob_on ? w->beat[bm_row % DK_BM_NROW][b] : 0;
    }
    return m->nhome != 0;
}
/* the bar at s sixteenths in: the sub's level (dB) and pitch (semitones) at the piece's depth, a pitch move drawn from its beat (the
 * engine starts it on the beat's next note) and a fade held to the bar's end; and the top's wobble (0 .. 1, before the Wobble knob's
 * depth), from the phase the bar began on, each beat's cycle restarted as bm_step restarts it */
void en_bass_motion_at(const uint8_t sub_cells[4], const uint8_t wob_cells[4], float s, float *db, float *st, float *wob)
{
    const dk_sm_t *m = &SM[sty(PS_BASS)];
    const int beat = (int)s >> 2 > 3 ? 3 : (int)s >> 2;
    int k, pc = 0, lc = 0, pb = 0, lb = 0, shape = par[P_DL_SHAPE];
    float p = 0.0f, drop = 0.0f, d = 0.0f, ph = bm_ph0;
    for (k = 0; k <= beat; k++) {
        const int mv = sub_cells[k] >> 4, code = wob_cells[k] & 7, sh = wob_cells[k] >> 4 < 7 ? wob_cells[k] >> 4 : 0;
        const float cyc = code ? BM_BEATS[code] : LFO_RATE_BEATS[par[P_DL_RATE] & 7];
        if (mv >= SM_DIVE && mv <= SM_DROP)
            pc = sub_cells[k], pb = k;
        else if (mv)
            lc = sub_cells[k], lb = k;
        if (code && !(code == 5 && (k & 1)))
            ph = 0.0f;
        ph += (k < beat ? 4.0f : s - 4.0f * (float)k) / (4.0f * cyc);
        shape = sh ? BM_SHAPE[sh] : par[P_DL_SHAPE];
    }
    if (pc)
        sm_pitch_at(m, pc, s - 4.0f * (float)pb, &p, &drop);
    if (lc)
        sm_level_at(m, lc, s - 4.0f * (float)lb, &d);
    *st = p * sm_depth + drop;
    *db = d * sm_depth;
    *wob = 0.5f + 0.5f * lfo_shape(&drone_lfo, shape, ph - fm_floorf(ph));
}

static int bl_snap(int n)                       /* n if the scale has it, else the scale note below */
{
    return pool >> (((n - par[P_ROOT]) % 12 + 12) % 12) & 1u ? n : bl_below(n);
}
/* The bank's semitones as written (bank_snap off), but for the key's major third in a minor scale: the semitone under a fourth's
 * root and the flat second over a third's land there, and the key would read major. It falls to the scale. */
static int bl_minor(int n) { return ((n - par[P_ROOT]) % 12 + 12) % 12 == 4 ? bl_snap(n) : n; }
/* A note the lead takes from the bass: in the scale. A bank that plays its semitones as written keeps them in the bass, so the
 * mids stay in the key. */
static int bl_in_scale(int n) { return BL_SNAP[sty(PS_BASS)] ? n : bl_snap(n); }
static int bl_pick(int n) { const int k = (int)(frand() * (float)n); return k < n ? k : n - 1; }

/* THE BANK'S PHRASES. A style with a bank plays its figures as phrases of four bars, A B A and a turnaround, and develops them the way a
 * producer would rather than by chance note by note:
 *  - the part picks the set: part B plays the answering set (DK_BL_SET onward; an eight-bar switch), the others the home set;
 *  - a part's first phrase states the home figure plain; A and B are drawn again every eight bars, the home figure coming back now and then;
 *  - each phrase may change the repeat of A (its third bar) and, half as often, B: thinned to the beats, held long, its second half lifted an
 *    octave, a pickup into the next bar, pushed a sixteenth late, or its second half resting. The chance grows with each phrase of the part
 *    (and with Move); the style's weights pick which (DK_BL_OP_TABLE);
 *  - C, the intro and the outro hold every note to the next: the bass stripped to long weight;
 *  - a figure of three hits or fewer always holds to the next hit: a minimal figure is long notes and space;
 *  - in a style with a drone (DK_BL_DRONE_TABLE) and a chord that holds sixteen bars or more, a phrase may open on the root held for bars. */
enum { BLO_NONE, BLO_THIN, BLO_HOLD, BLO_LIFT, BLO_PICKUP, BLO_SHIFT, BLO_REST, BLO_N };
static const uint8_t BL_OPW[][BLO_N - 1] = DK_BL_OP_TABLE;
STYLE_ROWS(BL_OPW);
static const dk_drone_t BL_DRONE[] = DK_BL_DRONE_TABLE;
STYLE_ROWS(BL_DRONE);
static uint8_t bl_drone;                        /* the bars of this phrase the drone's long note holds (0: none) */
typedef struct { uint8_t n, st[8], len[8]; int8_t iv[8]; } bl_cur_t;
static bl_cur_t bl_cur;                         /* the bar being played: its hits, their intervals and holds */
static uint8_t bl_part = 0xFF, bl_ph, bl_ops[2];   /* the part the plan is for, the phrases played in it, this phrase's changes (to A's repeat, to B) */
static uint8_t bl_away;                         /* the next phrase opens away from home (NEW BASS) */

static int bl_count(int g, int from, int n)     /* the filled figures of a run of the bank */
{
    int k = 0;
    while (k < n && BL_BANK[g][from + k].mask)
        k++;
    return k;
}
static int bl_op_pick(int g)
{
    int k, sum = 0, r;
    for (k = 0; k < BLO_N - 1; k++)
        sum += BL_OPW[g][k];
    if (!sum)
        return BLO_NONE;
    r = bl_pick(sum);
    for (k = 0; r >= BL_OPW[g][k]; k++)
        r -= BL_OPW[g][k];
    return k + 1;
}
static void bl_keep(bl_cur_t *c, uint32_t keep)   /* the hits whose bit is set in keep, in order */
{
    int i, k = 0;
    for (i = 0; i < c->n; i++)
        if (keep >> i & 1u) {
            c->st[k] = c->st[i];
            c->iv[k] = c->iv[i];
            k++;
        }
    c->n = (uint8_t)k;
}
static void bl_make(const bl_bar_t *f, int op, int hold)   /* the bar from a figure and a change */
{
    bl_cur_t c;
    uint32_t keep = 0;
    int s, i, notes = 0, rests = 0;
    c.n = 0;
    for (s = 0; s < 16 && c.n < 8; s++)
        if (f->mask >> s & 1u) {
            c.st[c.n] = (uint8_t)s;
            c.iv[c.n] = f->iv[c.n];
            if (c.iv[c.n] == DK_BL_OFF)
                rests++;
            else
                notes++;
            c.n++;
        }
    switch (op) {
    case BLO_THIN:                              /* the beats and the first hit */
        for (i = 0; i < c.n; i++)
            if (!i || !(c.st[i] & 3u))
                keep |= 1u << i;
        if (__builtin_popcount(keep) >= 2)
            bl_keep(&c, keep);
        break;
    case BLO_HOLD:
        for (i = 0; i < c.n; i++)               /* a note repeated is held instead */
            if (!i || c.iv[i] != c.iv[i - 1])
                keep |= 1u << i;
        bl_keep(&c, keep);
        hold = 1;
        break;
    case BLO_LIFT:
        for (i = 0; i < c.n; i++)
            if (c.st[i] >= 8u && c.iv[i] != DK_BL_OFF)
                c.iv[i] = (int8_t)(c.iv[i] + 12);
        break;
    case BLO_PICKUP:                            /* the last eighth: an octave flick into the bar to come */
        for (i = 0; i < c.n; i++)
            if (c.st[i] < 14u)
                keep |= 1u << i;
        bl_keep(&c, keep);
        if (c.n < 8)
            c.st[c.n] = 14, c.iv[c.n] = 12, c.n++;
        break;
    case BLO_SHIFT:                             /* everything but the downbeat a sixteenth late */
        for (i = c.n - 1; i > 0; i--)
            if (c.st[i] < 15u && (i == c.n - 1 || c.st[i] + 1u < c.st[i + 1]))
                c.st[i]++;
        break;
    case BLO_REST:                              /* the second half silent */
        for (i = 0; i < c.n; i++)
            if (c.st[i] < 8u)
                keep |= 1u << i;
        if (keep) {
            bl_keep(&c, keep);
            if (c.n < 8 && c.iv[c.n - 1] != DK_BL_OFF)   /* a held note stops at the half */
                c.st[c.n] = 8, c.iv[c.n] = DK_BL_OFF, c.n++;
        }
        break;
    }
    hold = hold || notes <= 3 || rests;
    for (i = 0; i < c.n; i++)
        c.len[i] = (uint8_t)(hold ? (i + 1 < c.n ? c.st[i + 1] : 16u) - c.st[i] : 0u);
    bl_cur = c;
}
/* A stored piece's figures (blf): bit 15, the home set's pair, figures a (bits 0-3) and b (4-7) of the set; bit 14, the answer set's,
 * a (bits 8-9) and b (10-11). A piece stored before each set had its own pair (bit 14 clear) plays the home pair in both sets, as it
 * did when it was stored. */
static uint16_t bl_home;
static uint8_t bl_pair[2];                      /* the pair each set (home, answer) last planned: bit 7 set, a | b << 2; 0 none since the load */
static int bl_stored(int k, int *a, int *b)     /* set k's pair as the piece was stored: 1 if it has one */
{
    if (k && (bl_home & 0x4000u)) {
        *a = bl_home >> 8 & 3u;
        *b = bl_home >> 10 & 3u;
        return 1;
    }
    *a = bl_home & 15u;
    *b = bl_home >> 4 & 15u;
    return (bl_home & 0x8000u) != 0;
}
uint16_t en_bass_figs(void)                     /* each set's pair as heard last; a set not played since the load keeps its stored pair */
{
    uint32_t v = 0;
    int k, a, b;
    for (k = 0; k < 2; k++) {
        if (bl_pair[k]) {
            a = bl_pair[k] & 3u;
            b = bl_pair[k] >> 2 & 3u;
        } else if (!bl_stored(k, &a, &b)) {
            continue;
        }
        v |= k ? 0x4000u | (uint32_t)(a & 3) << 8 | (uint32_t)(b & 3) << 10 : 0x8000u | (uint32_t)a | (uint32_t)b << 4;
    }
    return (uint16_t)v;
}
void en_bass_figs_set(uint16_t v)
{
    bl_home = v;
    bl_pair[0] = bl_pair[1] = 0;
    bl_fig = 0xFF;                              /* (the next bar plans afresh: a piece loaded opens on its own pair) */
}
int en_bass_pair(int k) { return bl_pair[k & 1]; }
static void bl_plan(uint32_t b)                  /* at a bar's start (b, the bass's bar just begun): the bank's figure for it and its change */
{
    const uint32_t pos = b & 3u;
    const int g = sty(PS_BASS), ans = bl_count(g, DK_BL_SET, DK_BL_SET);
    const int set = part == EN_PART_B && ans ? DK_BL_SET : 0, nset = set ? ans : bl_count(g, 0, DK_BL_SET);
    const int fresh = bl_fig == 0xFF || part != bl_part, nturn = bl_count(g, DK_BL_NMAIN, DK_BL_NBANK - DK_BL_NMAIN);
    int op = BLO_NONE;
    if (fresh) {
        bl_part = part;
        bl_ph = 0;
    }
    if (fresh || pos == 0u) {
        float p;
        if (!fresh)
            bl_ph = (uint8_t)(bl_ph < 255u ? bl_ph + 1u : 255u);
        if (fresh || (b & 7u) == 0u) {
            const int home = !bl_away && (!bl_ph || frand() < 0.35f);
            int a, b;
            if (home && bl_stored(set != 0, &a, &b) && nset >= 1) {   /* the stored piece's own pair for this set */
                bl_ab[0] = (uint8_t)(set + a % nset);
                bl_ab[1] = (uint8_t)(set + b % nset);
                bl_away = 0;
            } else {
                bl_ab[0] = (uint8_t)(set + (home || nset < 2 ? 0 : bl_away ? 1 + bl_pick(nset - 1) : bl_pick(nset)));
                bl_away = 0;
                bl_ab[1] = (uint8_t)(set + (nset < 2 ? 0 : (bl_ab[0] - set + 1 + bl_pick(nset - 1)) % nset));
            }
            bl_pair[set != 0] = (uint8_t)(0x80u | (uint32_t)(bl_ab[0] - set) | (uint32_t)(bl_ab[1] - set) << 2);
        }
        bl_turn = (uint8_t)(nturn ? DK_BL_NMAIN + bl_pick(nturn) : bl_ab[1]);
        p = bl_ph ? 0.25f + 0.2f * (float)(bl_ph < 3u ? bl_ph : 3u) + 0.005f * (float)par[P_BL_MOVE] : 0.0f;
        bl_ops[0] = (uint8_t)(frand() < p ? bl_op_pick(g) : BLO_NONE);
        bl_ops[1] = (uint8_t)(frand() < 0.5f * p ? bl_op_pick(g) : BLO_NONE);
    }
    bl_fig = pos == 3u ? bl_turn : bl_ab[pos & 1u];
    if (pos == 2u)
        op = bl_ops[0];
    else if (pos == 1u)
        op = bl_ops[1];
    if (pos == 0u && BL_DRONE[g].chance && !set && hr_bars() >= 16 &&
        step_hash(b, 32u + (uint32_t)par[P_ROOT]) * 100.0f < (float)BL_DRONE[g].chance)   /* (off the shared random numbers; each key its own) */
        bl_drone = (uint8_t)(2 + (int)(step_hash(b, 48u + (uint32_t)par[P_ROOT]) * (float)(BL_DRONE[g].most - 1)));
    else if (pos == 0u || set || drop_hit)
        bl_drone = 0;                           /* (part B's answers and a drop play their figures) */
    if (pos < bl_drone) {                       /* the drone's long note: the root struck on the phrase's first bar, held through the rest */
        bl_cur.n = (uint8_t)(pos == 0u);
        bl_cur.st[0] = 0;
        bl_cur.iv[0] = 0;
        bl_cur.len[0] = (uint8_t)(16u * bl_drone);
        return;
    }
    bl_make(&BL_BANK[g][bl_fig], op, part == EN_PART_C || part == EN_PART_INTRO || part == EN_PART_OUTRO);
}
