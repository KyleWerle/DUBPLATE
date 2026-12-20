/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ---------------------------------------------------------------- drums --- */
/* The sequencer: six lanes of sixteen steps, six patterns (en_pats, the UI's to edit). A new pattern
 * (Pattern) waits for the end of the bar, so turning through several on the way plays none of them.
 * SWING delays the off sixteenths.
 *
 * The sections are the player's (en_section, SAVE on the FM-1): a breakdown on the next bar, the drums
 * gone, the drone's filter closing and the pad rising, for as long as it is left; then a build of four
 * bars that takes tracks away or rises (the style's build move: the snare climbing, the filter opening);
 * or the drop at once. The drop often brings a new chord. */
enum { L_KICK, L_SNARE, L_CLAP, L_HAT, L_OHAT, L_PERC };
enum { SEC_GROOVE = EN_SEC_GROOVE, SEC_BREAK = EN_SEC_BREAK, SEC_BUILD = EN_SEC_BUILD };
static int sec, sec_bars, sec_req, pat_now, pat_next;   /* sec_bars: a build's bars left; sec_req: cmd + 1 */
static uint32_t bars;                           /* bars played (the drone's envelope counts them) */
static uint8_t fill_hold;
#include "../lines/expansion.inc"
/* THE GROOVE'S PARTS (SAVE): INTRO, A, B, C, OUTRO, each leaving some tracks out and playing a pattern (DK_PART_TABLE) */
static const dk_part_t PART[][DK_NPART] = DK_PART_TABLE;
STYLE_ROWS(PART);
static uint8_t part = EN_PART_A, drops;            /* the part playing; the drops since the top (every other one lands in B) */
volatile uint8_t en_part = EN_PART_A;
/* THE OPENING (DK_OPEN_TABLE): Play from the top, and the style or a piece of it coming in while playing (en_open), plays the INTRO part for the
 * style's bars, then drops into A, on a slam or after a snare roll through the opening's last beat. The Intro setting, when on, takes its place;
 * a part, a breakdown or a build asked for during it ends it. */
static const dk_open_t OPEN[] = DK_OPEN_TABLE;
STYLE_ROWS(OPEN);
static uint8_t open_left, open_n, open_roll, open_q;   /* the opening's bars to go (0: none), its length, its entry a roll; one asked for (from the next bar) */
static uint32_t open_at;                        /* the bar it started on */
volatile uint8_t en_open_left;
/* the Intro setting's order, by style: where each track starts, in hundredths of its length (DK_IN_AT_TABLE) */
static const uint8_t IN_AT[][EN_NTRACK] = DK_IN_AT_TABLE;
STYLE_ROWS(IN_AT);
/* THE DROP SYSTEMS: a build and a drop picked from the style's (DK_MOVE_TABLE). The build plays through its bars; the drop's own move plays in
 * the bar before it (the drop-out, the tape stop), on it (a new bass), or after it (half time: the drums at half speed for four bars; the bloom:
 * no slam, the tracks coming back one at a time as the top opens) */
static const uint8_t MOVES[][2] = DK_MOVE_TABLE;
STYLE_ROWS(MOVES);
static uint8_t build_move, drop_move, half_left, half_n;   /* half_left: half time's bars to go; half_n: its bars so far */
volatile uint8_t en_build_move, en_drop_move, en_newbass;
#define BLOOM_BARS 4
static int32_t bloom_len, bloom_t;              /* the bloom's length and how far it is, samples (0 length: none) */
#define NB_SEED 0x6C078965u
static uint32_t nb_rng = NB_SEED;               /* NEW BASS's own random numbers (a climb reseeds them: en_seed_lane) */
static void newbass_take(void);
/* THE SLOW CLOCK (DK_SLOW_TABLE): a style's slow lanes play at half the drums' speed. A slow bar is two fast bars, its sixteenths on the
 * even fast ones (the HALF move's map), so its phrases, holds and beats are twice as long while the drums, the fills and the DJ keep the
 * fast bar. A drop on a slow bar's second half starts a new slow bar (slow_sh); a part asked for there starts with the next slow bar,
 * as the lanes plan their bars on the slow bar line. */
enum { SL_BASS, SL_WOBBLE, SL_PLUCK };
static const uint8_t SLOW[] = DK_SLOW_TABLE;
STYLE_ROWS(SLOW);
static uint8_t slow_sh;                         /* 1: the slow bars start on the odd fast bars */
static int lane_slow(int lane)                  /* (a bass line on the kicks keeps the kick's clock) */
{
    return SLOW[sty(lane == SL_PLUCK ? PS_PLUCK : PS_BASS)] >> lane & 1u && !(lane == SL_BASS && par[P_BL_MODE] == 2);
}
static int lane_at(int lane, int *st, uint32_t *bar)   /* a lane's sixteenth (st, given the fast one) and its bar just begun; 0: no sixteenth of the lane here */
{
    const uint32_t b = bars - 1u + slow_sh;     /* (`bars` counts the bar just begun) */
    if (!lane_slow(lane)) {
        *bar = bars - 1u;
        return 1;
    }
    if (*st & 1)
        return 0;
    *st = (int)((b & 1u) << 3 | (uint32_t)*st >> 1);
    *bar = b >> 1;
    return 1;
}
static float lane_len(int lane) { return lane_slow(lane) ? 2.0f * step_len : step_len; }   /* a lane's sixteenth, in samples */
#include "../song/arrange.inc"
#ifdef EN_HOST
void en_ar_out(int t) { ar_drop(t); }
#endif
static int build_rises(void)                    /* a build that rises (the snare climbing, the bass opening); the others take tracks away */
{
    return sec == SEC_BUILD && (build_move == EN_BM_SWEEP || build_move == EN_BM_RISER || build_move == EN_BM_STUTTER);
}
volatile uint8_t en_sec, en_sec_req;
volatile uint8_t en_sec_bars;                   /* a build's bars left (the header's countdown) */
volatile uint8_t en_trk_quiet;                  /* the tracks silent now: muted (by hand, Wander, an effect, the part, a move) or soloed out */
volatile uint8_t en_cm_note, en_cm_count;       /* the pluck's last note and a count of its notes (the sigil's runes) */

/* DRUM DRIFT, as GRAV-1's Drift and LOF-1's: at each bar, a count to the next change; the bar before it a
 * fill (the snare and hats rolling in its second half); then the next pattern, or another from 1..Pool.
 * Mutate, at the same moments: Shift moves a hit or two a step (never the kick's: the floor stays), Morph
 * also adds or takes one. What it changes stays in the pattern (the UI saves en_pats). With Every on Chord,
 * a chord change starts the count: the fill next bar, the change the bar after. */
static int8_t dd_in = -1;                        /* bar lines to the change, -1 none */
static uint8_t dd_fill;                          /* this bar ends in a fill */
static uint32_t dd_bars;
volatile int8_t en_dd_left = -1;
volatile uint32_t en_dd_changes, en_dd_mutations;
static int dd_len(void) { static const uint8_t L[6] = {0, 4, 8, 16, 32, 64}; return L[(unsigned)par[P_DD_EVERY] < 6u ? par[P_DD_EVERY] : 0]; }
static int bits16(uint32_t b) { int n = 0; while (b) { n += (int)(b & 1u); b >>= 1; } return n; }
volatile uint8_t en_lane_src[EN_NLANE];
static uint8_t lane_src[EN_NLANE];              /* the pattern each lane plays (P_LSRC, taken at the bar) */
/* a lane of a pattern as it plays at a density: 50 as written; below, the hits of least importance go first (the off sixteenths, then the off
 * eighths, the quarters last); above, hits arrive on the most important empty steps (up to half of them, at 100). The pattern is never edited. */
uint16_t en_lane_mask(int l, int pat, int dens)
{
    static const uint8_t STEP_RANK[16] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 3, 5, 7, 9, 11, 13, 15};   /* the steps, most important first */
    uint32_t b = en_pats[(unsigned)pat < EN_NPAT ? pat : 0][(unsigned)l < EN_NLANE ? l : 0];
    int pop = bits16(b), n, k;
    if (dens > 50 && par[P_BLANK])
        dens = 50;                              /* (the composer off: thinned, never a hit the player did not play) */
    if (dens == 50)
        return (uint16_t)b;
    if (dens < 50) {
        n = (pop * (50 - dens) + 25) / 50;
        for (k = 15; k >= 0 && n > 0; k--)
            if (b >> STEP_RANK[k] & 1u) {
                b &= ~(1u << STEP_RANK[k]);
                n--;
            }
    } else {
        n = ((16 - pop) * (dens - 50) + 50) / 100;
        for (k = 0; k < 16 && n > 0; k++)
            if (!(b >> STEP_RANK[k] & 1u)) {
                b |= 1u << STEP_RANK[k];
                n--;
            }
    }
    return (uint16_t)b;
}

static void dd_mutate(int p)
{
    static const uint8_t LN[4] = {L_SNARE, L_HAT, L_OHAT, L_PERC};   /* the kick and the clap stay as written */
    int c;
    for (c = 0; c < 2; c++) {                   /* a hit or two, a step either way */
        int l = LN[irand(4)], on[16], m = 0, st;
        uint32_t b = en_pats[p][l];
        const uint32_t keep = l == L_SNARE ? 0x1111u : 0u;   /* the snare on a beat (the backbeat, or 3 in half time) stays where it is */
        for (st = 0; st < 16; st++)
            if ((b & ~keep) >> st & 1u)
                on[m++] = st;
        if (m) {
            int k = on[irand(m)], to = (k + (frand() < 0.5f ? 15 : 1)) & 15;
            if (!(b >> to & 1u))
                en_pats[p][l] = (uint16_t)((b & ~(1u << k)) | 1u << to);
        }
    }
    if (par[P_DD_MUTATE] == 2) {                /* Morph: one more, or one fewer */
        int l = LN[irand(4)], st;
        uint32_t b = en_pats[p][l];
        int h = bits16(b);
        const uint32_t keep = l == L_SNARE ? 0x1111u : 0u, free_ = b & ~keep;   /* (a snare on a beat is never the one taken) */
        if (((frand() < 0.5f && h > 1) || h >= 10) && free_) {
            for (st = irand(16); !(free_ >> st & 1u); st = (st + 1) & 15)
                ;
            b &= ~(1u << st);
        } else if (h < 10) {
            for (st = irand(16); b >> st & 1u; st = (st + 1) & 15)
                ;
            b |= 1u << st;
        }
        en_pats[p][l] = (uint16_t)b;
    }
    en_dd_mutations++;
}

static void dd_bar(void)                        /* at each bar line, before the new pattern is taken */
{
    int len = dd_len();
    if ((!par[P_DD_CHANGE] && !par[P_DD_MUTATE]) || par[P_BLANK]) {   /* (the composer off: the patterns as recorded) */
        dd_in = en_dd_left = -1;
        dd_fill = 0;
        dd_bars = 0;
        return;
    }
    if (dd_in > 0)
        dd_in--;
    if (dd_in == 0) {
        int pool = par[P_DD_POOL] < 2 ? 2 : par[P_DD_POOL] > EN_NPAT ? EN_NPAT : par[P_DD_POOL], nb = pat_now;
        if (par[P_DD_CHANGE] == 1)
            nb = pat_now + 1 >= pool ? 0 : pat_now + 1;
        else if (par[P_DD_CHANGE] == 2)
            do
                nb = irand(pool);
            while (nb == pat_now);
        if (par[P_DD_CHANGE]) {
            pat_next = nb;
            par[P_PATTERN] = (int16_t)nb;
            en_dd_changes++;
        }
        if (par[P_DD_MUTATE])
            dd_mutate(pat_next);
        dd_in = -1;
        dd_bars = 0;
    } else if (len && dd_in < 0 && ++dd_bars >= (uint32_t)len - 1u) {
        dd_in = 1;
    }
    dd_fill = dd_in == 1 && par[P_DD_CHANGE];
    en_dd_left = (int8_t)(dd_in >= 0 ? dd_in : len ? len - (int)dd_bars : -1);
}

static void drum_publish(void)
{
    en_pulse_rest = (uint8_t)(sec == SEC_BREAK);
    en_sec = (uint8_t)sec;
    en_sec_bars = (uint8_t)(sec == SEC_BUILD ? sec_bars : 0);
    en_sec_req = (uint8_t)sec_req;
    en_pat_now = (uint8_t)pat_now;
    en_pat_next = (uint8_t)pat_next;
}

#include "groove.inc"

#include "drums.inc"

/* THE PERC (PMAT): the piece's perc (pp) is picked inside its kit's material from a seed of the kit, the style and the root. Each hit is a
 * strike or a ghost (a soft hit: shorter, darker, less noise) and varies a little from the last, all its numbers moving together as a harder
 * or softer strike would. Now and then, on a phrase's last bar in the dub styles, one perc hit rings longer into the echo (a throw). */
#define PERC_LEVEL 0.35f                        /* the perc's level against the mix */
#define PERC_RV 0.3f                            /* its usual sends */
#define PERC_EC 0.25f
#define PERC_ATTACK_TOP 10000.0f                /* Hz: the highest sideband (Carson's width) at the strike, at its raised pitch */
#define PERC_TOP 6000.0f                        /* Hz: the highest the share of the index that stays may reach: the ring under it */
#define PERC_GESTURE_STYLES (1u << DK_HEAVY | 1u << DK_MINIMAL | 1u << DK_GHOST | 1u << DK_ATMOS | 1u << DK_DAYBREAK | 1u << DK_ROOTS | 1u << DK_UPDRAFT)   /* the styles whose phrases may end on a perc into the echo */
#define PERC_GESTURE_CHANCE 0.25f               /* a phrase's chance of it */
static struct { float pa, pt, dec, ix, ixs, md, nz, nd, nb, nq, rv, ec, gain; } pp;
static uint8_t pp_bars;                         /* the bars of the four-bar phrase the piece's perc plays (bit b: bar b + 1) */
static uint16_t pp_ghost;                       /* the steps its perc plays as ghosts (bit s: step s) */
static const uint8_t PERC_PLACE[][6] = DK_PERC_PLACE_TABLE;
STYLE_ROWS(PERC_PLACE);
static uint32_t pp_key = ~0u;                   /* the kit, style and root pp was picked for */
#define PC_SEED 0x9E37u
static uint32_t pc_rng = PC_SEED, pc_gest_phrase = ~0u;   /* the perc's own random numbers (off frand); the phrase its throw was rolled for */
static struct { float pe, pc, is, ie, ic, ng, nc, nf, nq, s1, s2, rs, es, g, ring; } pv;   /* the sounding hit (the drum_t holds the phases); ring: its level at the last chunk's end */

static float pc_rand(void)
{
    pc_rng = pc_rng * 1664525u + 1013904223u;
    return (float)(pc_rng >> 8) * (1.0f / 16777216.0f);
}

static uint32_t perc_key(void)                  /* what the piece's perc is picked from: the kit, the style, the root */
{
    return (uint32_t)(KP - KITS) | (uint32_t)sty(PS_TOP) << 8 | (uint32_t)par[P_ROOT] << 12;
}

static void perc_shape(uint32_t key)
{
    const pmat_t *m = &PMAT[KP->pmat < DM_N && PMAT[KP->pmat].gain.hi > 0.0f ? KP->pmat : DM_SKIN];
    uint32_t s = key * 2246822519u;
    pp.pa = kr_pick(m->pa, &s);
    pp.pt = kr_pick(m->pt, &s);
    pp.dec = kr_pick(m->dec, &s);
    pp.ix = kr_pick(m->ix, &s);
    pp.ixs = kr_pick(m->ixs, &s);
    pp.md = kr_pick(m->md, &s);
    pp.nz = kr_pick(m->nz, &s);
    pp.nd = kr_pick(m->nd, &s);
    pp.nb = kr_pick(m->nb, &s);
    pp.nq = kr_pick(m->nq, &s);
    pp.rv = kr_pick(m->rv, &s);
    pp.ec = kr_pick(m->ec, &s);
    pp.gain = kr_pick(m->gain, &s);
    {   /* where it plays: from its own seed, so the sound's picks above stay as they were */
        static const uint8_t BARS[5] = {0xF, 0xD, 0x5, 0xA, 0x8};   /* all; but the second; first and third; second and fourth; the fourth */
        const uint8_t *w = PERC_PLACE[sty(PS_TOP)];
        uint32_t q = key * 2654435761u ^ 0x5EC0u, tot = 0u, k, pick;
        for (k = 0; k < 5u; k++)
            tot += w[k];
        q = q * 1664525u + 1013904223u;
        pick = tot ? (q >> 8) % tot : 0u;
        for (k = 0; k < 4u && pick >= w[k]; k++)
            pick -= w[k];
        pp_bars = BARS[k];
        pp_ghost = 0;
        for (k = 0; k < 16u; k++) {
            q = q * 1664525u + 1013904223u;
            if ((k & 3u) && (q >> 8) % 100u < w[5])
                pp_ghost |= (uint16_t)(1u << k);
        }
    }
    pp_key = key;
}

/* a perc hit of the groove's own pattern (not a fill's, a drop's or one the player marked). A perc that played every bar of the
 * last phrase is placed: 0 in a bar of the phrase the piece leaves out; a ghost (8-11 dB under, the perc's soft strike) on the
 * piece's ghost steps. A sparse perc, or one its pattern already phrases, plays as written. */
static int perc_place(int ls, float *vel)
{
    static uint32_t phrase = ~0u;
    static uint8_t would, full;                 /* the bars of this phrase the pattern had a perc in; the last phrase had all four */
    const uint32_t key = perc_key(), b = bars - 1u;
    if (key != pp_key)
        perc_shape(key);
    if (b >> 2 != phrase) {
        full = (uint8_t)(phrase == (b >> 2) - 1u && would == 0xFu);
        would = 0;
        phrase = b >> 2;
    }
    would |= (uint8_t)(1u << (b & 3u));
    if (!full)
        return 1;
    if (!(pp_bars >> (b & 3u) & 1u))
        return 0;
    if (pp_ghost >> (ls & 15) & 1u)
        *vel = 0.28f + 0.12f * pc_rand();
    return 1;
}

static void perc_fire(drum_t *v, float vel, float tf, float dec)
{
    const uint32_t key = perc_key();
    if (key != pp_key)
        perc_shape(key);
    const pmat_t *m = &PMAT[KP->pmat < DM_N && PMAT[KP->pmat].gain.hi > 0.0f ? KP->pmat : DM_SKIN];
    const float vv = fm_clampf(vel, 0.05f, 1.0f), ex = vv * vv, ghost = vv < 0.45f ? 1.0f : 0.0f;
    const float e = 2.0f * pc_rand() - 1.0f;    /* this strike's excitation against the usual, -1 .. 1: pitch, index and level move together */
    float dk = pp.dec * (0.5f + dec) * ((1.0f - m->vd) + m->vd * vv) * (0.92f + 0.16f * pc_rand()) * (1.0f - 0.4f * ghost), echo = 1.0f;
    if (!ghost && (PERC_GESTURE_STYLES >> sty(PS_TOP) & 1u) && ((bars - 1u) & 7u) == 7u && ((bars - 1u) >> 3) != pc_gest_phrase) {
        pc_gest_phrase = (bars - 1u) >> 3;      /* the phrase's last bar: its first perc may ring into the echo */
        if (pc_rand() < PERC_GESTURE_CHANCE) {
            dk *= 1.6f;
            echo = 4.0f;
        }
    }
    float f0 = KP->p_freq * tf;
    while (f0 < m->lo)                          /* up by octaves into the material's register (woods 520-850 Hz, skins over 150) */
        f0 *= 2.0f;
    const float f = f0 * (1.0f + 0.012f * (2.0f * pc_rand() - 1.0f)),
                pe = (fm_exp2f(pp.pa * ((1.0f - m->vp) + m->vp * vv) * (1.0f + 0.1f * e) * (1.0f / 12.0f)) - 1.0f),
                fa = f * (1.0f + pe),
                cap = fm_maxf(((PERC_ATTACK_TOP - fa) / (fa * KP->p_ratio) - 1.0f) * (1.0f / 6.2831853f), 0.0f),   /* turns */
                cap_ring = fm_maxf(((PERC_TOP - f) / (f * KP->p_ratio) - 1.0f) * (1.0f / 6.2831853f), 0.0f);
    const float idx = fm_minf(KP->p_idx * pp.ix * ((1.0f - m->vi) + m->vi * ex) * (1.0f + 0.1f * e) * (1.0f - 0.5f * ghost), fm_minf(cap, 3.5f)),
                is = fm_minf(idx * pp.ixs, cap_ring);   /* the ring's share, under PERC_TOP; the strike has the rest and falls to it */
    if (pv.ring < 0.02f)                        /* from silence the hit starts its phases at 0; over a ringing one it keeps them (no click) */
        v->ph = v->ph2 = 0.0f;
    else
        v->att = 1.0f;
    v->inc = f * (1.0f / EN_SR);
    v->inc2 = KP->p_ratio;
    v->adec = T26(dk);
    pv.pe = pe;
    pv.pc = T1E(pp.pt);
    pv.is = is;
    pv.ie = idx - is;
    pv.ic = T26(pp.md);
    pv.ng = pp.nz * ((1.0f - m->vn) + m->vn * ex) * (1.0f + 0.12f * e) * (1.0f - 0.5f * ghost);
    pv.nc = T26(pp.nd);
    pv.nf = fm_clampf(2.0f * fm_sinf(3.14159265f * pp.nb * (1.0f - 0.2f * ghost) * (1.0f / EN_SR)), 0.05f, 0.95f);
    pv.nq = pp.nq;
    pv.rs = PERC_RV * pp.rv;
    pv.es = PERC_EC * pp.ec * echo;
    pv.g = pp.gain * (1.0f + 0.06f * e);
}

static uint32_t hat_key(void)                   /* what the piece's hats are picked from: the kit, the style, the root */
{
    return (uint32_t)(KH - KITS) | (uint32_t)sty(PS_TOP) << 8 | (uint32_t)par[P_ROOT] << 12;
}

static void hat_shape(uint32_t key)
{
    const unsigned mat = KH->hmat < DM_N && HMAT[KH->hmat].gain.hi > 0.0f ? KH->hmat : DM_HISS;
    const hmat_t *m = &HMAT[mat];
    uint32_t s = (key * 2654435761u) ^ 6858725u;   /* apart from the snare's seed */
    float mean = 0.0f;
    int k;
    hs.met = kr_pick(m->met, &s);
    hs.spr = kr_pick(m->spr, &s);
    hs.mp = kr_pick(m->mp, &s);
    hs.nz = kr_pick(m->nz, &s);
    hs.hp = kr_pick(m->hp, &s);
    hs.hq = kr_pick(m->hq, &s);
    hs.lp = kr_pick(m->lp, &s);
    hs.atk = kr_pick(m->atk, &s);
    hs.f1 = kr_pick(m->f1, &s);
    hs.tl = kr_pick(m->tl, &s);
    hs.t2 = kr_pick(m->t2, &s);
    hs.ot = kr_pick(m->ot, &s);
    hs.grain = kr_pick(m->grain, &s);
    hs.vb = kr_pick(m->vb, &s);
    hs.vd = kr_pick(m->vd, &s);
    hs.gain = kr_pick(m->gain, &s);
    for (k = 0; k < 4; k++)
        mean += 0.25f * HAT_INC[k];
    for (k = 0; k < 4; k++)
        hat_inc[k] = (mean + (HAT_INC[k] - mean) * hs.spr) * hs.mp * KH->h_metal;
    hs_key = key;
}

static void hat_fire(int d, float vel, float tf, float dec)
{
    const uint32_t key = hat_key();
    const float v = fm_clampf(vel, 0.05f, 1.0f), soft = 1.0f - v;
    const float jit = 0.97f + 0.06f * (float)(noise >> 8) * (1.0f / 16777216.0f);   /* no two hits alike */
    float dk, lp, g;
    hatv_t *h = &hv[d == L_OHAT];
    if (key != hs_key)                          /* the piece's hats first: the hit's numbers come from them */
        hat_shape(key);
    dk = (0.25f + 1.6f * dec) * (1.0f - hs.vd * soft) * jit;
    lp = fm_clampf(hs.lp * tf * (1.0f - hs.vb * soft), 500.0f, 18000.0f);
    g = HAT_LEVEL * hs.gain * vel;
    h->a1 = 1.0f - hs.tl;
    h->a2 = hs.tl;
    h->c1 = T26(hs.f1 * (1.0f - hs.vd * soft) * jit);
    h->c2 = T26((d == L_OHAT ? hs.ot * KH->oh_dec * ride_tail() : hs.t2 * KH->h_dec) * dk);
    h->att = 0.0f;
    h->ac = 1.0f - T1E(hs.atk);
    h->mg = 0.5f * hs.met * g;
    h->ng = hs.nz * (0.4f + 0.6f * fm_clampf(KH->h_noise, 0.0f, 1.0f)) * g * (d == L_OHAT ? ride_noise() : 1.0f);
    h->f = fm_clampf(2.0f * fm_sinf(3.14159265f * hs.hp * tf * (1.0f / EN_SR)), 0.05f, 1.0f);
    h->q = hs.hq;
    h->lk = fm_minf(1.0f - fm_expf(-6.2831853f * lp * (1.0f / EN_SR)), 0.95f);
    h->gc = T26(HAT_GRAIN_MS);
    h->gthr = (uint32_t)(hs.grain * (1000.0f / EN_SR) * 4096.0f);
    if (d == L_HAT && !RIDE[sty(PS_TOP)].tail) {   /* the closed hat chokes the open one (a ride rings on) */
        hv[1].c1 = hv[1].c2 = T26(HAT_CHOKE_MS);
#ifdef EN_HOST
        en_ohat_chokes++;
#endif
    }
}

#include "../voices/signals.inc"

static void kit_fire(drum_t *v, int d, float vel, float tf, float dec)   /* a hit on the lane's kit voice */
{
    v->on = 1;
    v->amp = vel;
    v->att = 0.0f;
    v->t = 0.0f;
    switch (d) {
    case L_KICK:
        kick_fire(vel);
        break;
    case L_SNARE:
        snare_fire(vel, tf, dec);
        break;
    case L_CLAP:
        clap_fire(vel, tf, dec);
        break;
    case L_HAT:
    case L_OHAT:
        hat_fire(d, vel, tf, dec);
        break;
    default:                                    /* perc */
        perc_fire(v, vel, tf, dec);
        break;
    }
}

#ifdef EN_HOST
uint32_t en_drum_hits, en_fill_hits, en_fill_off, en_bl_ends, en_rec_extra, en_rec_away;
uint32_t en_thin_cut, en_thin_keep, en_thin_gated;
uint32_t en_ghost_hits, en_ghost_late;
#endif
static void drum_fire(int d, float vel)
{
    drum_t *v = &drum[d];
#ifdef EN_HOST
    en_drum_hits++;
#endif
    const float dec = d == L_OHAT && crash_next ? 1.0f : lane_dec[d], tf = fm_exp2f((lane_tune[d] + (d == L_SNARE ? snr_rise : 0.0f)) * (1.0f / 12.0f));
    if (d == L_OHAT)
        crash_next = 0;
    v->note = DRUM_GM[d];
    if (!sig_fire(d, vel))                      /* the style's signals play the lane, or its kit (voices/signals.inc) */
        kit_fire(v, d, vel, tf, dec);
    if (links_on()) {                           /* the links: the hits into the voices */
        if (d == L_KICK)
            lk_kick = fm_maxf(lk_kick, vel);
        else if (d == L_SNARE || d == L_CLAP)
            lk_snare = fm_maxf(lk_snare, vel);
    }
    en_drum_glow[d] = 1.0f;
    midi(0x99, v->note, (uint32_t)(vel * 100.0f));
    midi(0x89, v->note, 0);
}

static void drum_hit(int d, float vel, int32_t wait)   /* wait: a swung sixteenth's delay */
{
    if (wait > 0) {
        drum[d].wait = wait;
        drum[d].pend = vel;
    } else {
        drum_fire(d, vel);
    }
}

/* A step's ratchet (en_mod): the hit and the hits that follow it inside the step. Each row: the hits to come after the first, the step's
 * division between them (0: a flam's 20 ms), what the first is of the velocity (rf) and each hit of the one before (rm). */
static const struct { uint8_t n, div; float rf, rm; } RATCHET[8] = {
    {0, 0, 1.0f, 1.0f},   {1, 2, 1.0f, 0.8f},  {2, 3, 1.0f, 0.8f},  {3, 4, 1.0f, 0.8f},
    {5, 6, 1.0f, 0.88f},  {1, 0, 0.4f, 2.5f},  {2, 3, 0.5f, 1.4f},  {3, 4, 0.4f, 1.35f}};
static void drum_chain(int d, float vel)        /* a hit of a ratchet has sounded: the next one waits */
{
    drum_t *v = &drum[d];
    if (v->rn) {
        v->rn--;
        v->wait = v->rgap;
        v->pend = vel * v->rmul;
    }
}
static void drum_ratchet(int d, float vel, int32_t wait, int r)   /* wait: the swing and the step's push */
{
    drum_t *v = &drum[d];
    const float v1 = vel * RATCHET[r].rf;
    v->rn = RATCHET[r].n;
    v->rgap = RATCHET[r].div ? (int32_t)(step_len / (float)RATCHET[r].div) : (int32_t)(0.02f * EN_SR);
    v->rmul = RATCHET[r].rm;
    if (wait > 0) {
        v->wait = wait;
        v->pend = v1;
    } else {
        drum_fire(d, v1);
        drum_chain(d, v1);
    }
}

/* ARTICULATIONS: a pluck note is picked, damped short (muted), let ring (open) or struck twice, by its place in the bar and the style
 * (DK_PLUCK_ART_TABLE). Muted: the decays CM_MUTE_RS rate steps faster (about 2.8 times) and the index CM_MUTE_IX octaves down; open:
 * the decays CM_OPEN_RS steps slower (twice as long) */
enum { ART_PICK, ART_MUTE, ART_OPEN, ART_TWICE, ART_AGAIN };   /* ART_AGAIN: a note's second strike (FM: muted; a string: struck where it rings) */
#define CM_MUTE_RS 6
#define CM_OPEN_RS (-4)
#define CM_MUTE_IX 0.4f
static int32_t cm_wait, cm_pnote, cm_part;       /* a pluck note that waits for the swing, and its articulation */
static float cm_pvel;
static int32_t cm_wait2, cm_note2;               /* the second strike of a note played twice */
static float cm_vel2;
static void cm_trigger(int note, float vel, int art);
/* The pluck on MIDI out, channel 2: every note-on has its note-off booked for when the note has sounded (a plain sound: its decay to silence;
 * a DX voice: the key's time), eight notes at once; the same note again, or the oldest of eight, is let go first; Stop and Panic let go of all. */
#define CM_MN 8
static uint8_t cm_mn[CM_MN];
static int32_t cm_moff[CM_MN];
static void cm_midi_off(int k)
{
    if (cm_mn[k])
        midi(0x81, cm_mn[k], 0);
    cm_mn[k] = 0;
    cm_moff[k] = 0;
}
static void cm_midi_on(int note, uint32_t vel, int32_t len)
{
    int k, slot = -1, oldest = -1;
    for (k = 0; k < CM_MN; k++) {
        if (cm_mn[k] == note)
            cm_midi_off(k);
        if (!cm_mn[k]) {
            if (slot < 0)
                slot = k;
        } else if (oldest < 0 || cm_moff[k] < cm_moff[oldest]) {
            oldest = k;
        }
    }
    if (slot < 0) {
        cm_midi_off(oldest);
        slot = oldest;
    }
    cm_mn[slot] = (uint8_t)note;
    cm_moff[slot] = len;
    midi(0x91, (uint32_t)note, vel);
}
static void cm_midi_step(int32_t k)             /* k samples went by */
{
    int i;
    for (i = 0; i < CM_MN; i++)
        if (cm_mn[i] && (cm_moff[i] -= k) <= 0)
            cm_midi_off(i);
}
static void cm_midi_flush(void)
{
    int i;
    for (i = 0; i < CM_MN; i++)
        cm_midi_off(i);
}

#include "fills.inc"

static void open_start(void)                    /* on a bar line: the opening from this bar, its entry picked now (either: half and half) */
{
    const dk_open_t *o = &OPEN[sty(PS_MIX)];
    open_n = o->bars;
    open_at = bars;
    open_roll = (uint8_t)(o->entry == DK_OPEN_ROLL || (o->entry == DK_OPEN_EITHER && frand() < 0.5f));
    open_left = open_n;
    part_take(EN_PART_INTRO);
    fq_n = fq_i = 0;                            /* (a fill's gesture cut off by Stop, or by the piece left, would play on into the drumless opening) */
}
static void open_bar(void)                      /* at the bar line in the opening: its last bar's roll, then the drop into A with its hit on the one */
{
    const uint32_t in = bars - open_at;
    if (part != EN_PART_INTRO || sec != SEC_GROOVE) {   /* the player (or the DJ) has moved on */
        open_left = 0;
    } else if (in >= open_n) {
        open_left = 0;
        part_take(EN_PART_A);
        ar_snap = 1;
        drop_hit = 1;
        sn_drop = 2;
        if ((bars + slow_sh) & 1u)              /* (an odd opening: the drop starts a new slow bar, as a drop does) */
            slow_sh ^= 1u;
    } else {
        open_left = (uint8_t)(open_n - in);
        if (open_left == 1 && open_roll)
            fill_bar = 1, fill_kind = FG_ROLL;
    }
    en_open_left = open_left;
}

