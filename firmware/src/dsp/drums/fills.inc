/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE FILLS: a fill is a gesture on the snare, made new each time from its own random numbers, landing off the grid where it wants (the
 * fill queue below, timed like a swung hit). From the gesture's first step to the bar line the pattern's snare and clap give way to it and
 * the hats thin out.
 *   RUSH     a run of hits that speeds up (or slows down) into the bar line, louder as it goes
 *   DRAG     one or two grace notes just before a main hit
 *   STUMBLE  a hit early and one late around a beat: the drummer leaning on the time
 *   DROPOUT  the snare stops for a beat or two, then one hard hit
 *   SPLIT    a snare broken into a triplet or a 32nd pair
 *   THIN     no hits of its own: the bar's last beat or half bar keeps only the kick, the snare and the clap (fq_thin), so the downbeat
 *            lands bigger; an asked breakdown's release is one too
 *   STUTTER  no hits of its own: the bar's last beat or half bar reads the drum steps in a slice's order (pat_bit: a beat again, the
 *            first half again, backwards), the drums only: a cut at the phrase end
 *   ROLL     the snare on 32nds through the whole last beat, louder as it goes, the hats out under it
 *   KICK OUT the kick out for the bar (in a fill bar of the style's own; the DJ and VAR's kick_out ask for it too)
 * Each style weights them (FG_W) and sets a rush's size; DRILL's rushes fall on triplet 32nds, GRIME's on 32nds (hard-quantized).
 * With the composer off a gesture aims at the player's recorded snare and clap (fq_aim) in place of the fixed steps: DRAG's main hits are
 * the recorded ones in the back half, STUMBLE leans on the one nearest beat 3 or 4, SPLIT breaks a late one, DROPOUT's hit lands on the
 * last one. With no snare or clap recorded, the gesture plays on the busiest recorded lane; with nothing recorded, no fill. */
enum { FG_ANY, FG_RUSH, FG_DRAG, FG_STUMBLE, FG_DROPOUT, FG_SPLIT, FG_KICK = FILL_KICK_OUT, FG_THIN, FG_STUTTER, FG_ROLL, FG_N };   /* (en_fill_kind's numbers) */
enum { FQ_ROLL, FQ_GRACE, FQ_MAIN };            /* an event's snare role */
static const uint8_t FG_W[][FG_N] = {  /* the weights of RUSH .. ROLL (FG_ANY's column unused) */
    {0, 2, 4, 1, 3, 0, 0, 2, 0, 0},             /* HEAVY: drags, dropouts, a slow rush, a thinning into the drop */
    {0, 0, 1, 3, 3, 3, 0, 2, 0, 0},             /* MINIMAL: small: stumbles, dropouts, splits, thinnings */
    {0, 1, 4, 4, 1, 1, 0, 1, 0, 0},             /* GHOST: garage drags and stumbles */
    {0, 4, 0, 1, 1, 4, 0, 1, 0, 0},             /* FOOTWORK: fast rushes, splits */
    {0, 4, 1, 1, 1, 3, 0, 1, 0, 0},             /* BATTLE */
    {0, 4, 1, 1, 1, 2, 0, 1, 0, 0},             /* DRILL: rushes through the ratchets */
    {0, 1, 1, 1, 1, 1, 0, 1, 0, 0},             /* ATMOS (the FILL key only) */
    {0, 1, 3, 0, 1, 4, 0, 1, 0, 0},             /* GRIME: splits and drags */
    {0, 2, 3, 2, 1, 2, 0, 1, 0, 0},             /* DAYBREAK: drags and small rushes, a split now and then */
    {0, 0, 4, 1, 3, 1, 0, 2, 0, 0},             /* ROOTS: drags most, a dropout into the echo, a thinning, a stumble or a split rarely, no rush */
    {0, 3, 4, 1, 1, 2, 1, 1, 2, 2},             /* UPDRAFT: drags and 32nd rushes into the bar line, a split now and then; the jungle's
                                                 * phrase-end edits: a cut, a roll, the kick out */
    {0, 0, 0, 0, 3, 0, 2, 3, 0, 0}};            /* TRACE: fills that leave space: a dropout, the kick out, a thinning; no hits added */
STYLE_ROWS(FG_W);
static const struct { uint8_t lo, hi, wlo, whi; float q; } FG_RUSH_SZ[] = {   /* a rush's hits, its length in steps, its grid (0: free) */
    {3, 5, 4, 8, 0.0f}, {3, 5, 2, 4, 0.0f}, {4, 6, 3, 5, 0.0f}, {6, 9, 2, 4, 0.0f},
    {5, 8, 2, 5, 0.0f}, {5, 8, 2, 4, 1.0f / 3.0f}, {3, 5, 3, 6, 0.0f}, {4, 6, 2, 4, 0.5f},
    {4, 6, 3, 5, 0.0f}, {3, 5, 2, 4, 0.0f}, {6, 9, 3, 5, 0.5f}, {3, 5, 3, 6, 0.0f}};   /* .. UPDRAFT: on 32nds; TRACE: ATMOS's (it never rushes) */
STYLE_ROWS(FG_RUSH_SZ);
#define FQ_N 12
static struct { int32_t at; float vel; uint8_t role; } fq[FQ_N];   /* the gesture's hits: samples from its plan, velocity, role */
static uint8_t fq_n, fq_i, fq_last = FG_N;      /* its hits, the next, the last gesture's kind */
static int32_t fq_t;                            /* samples since the plan */
static int8_t fq_from = -1;                     /* the step from which the gesture owns the snare this bar (-1: none) */
static int8_t fq_thin = -1;                     /* THIN: the step from which only the kick, the snare and the clap play this bar (-1: none) */
static int8_t fq_cut = -1;                      /* STUTTER: the step from which the drums read the slice fq_cut_row this bar (-1: none) */
static uint8_t fq_cut_row;                      /* (slice_perm's numbers: 1 + a SLICE row) */
static uint8_t fq_hats_out;                     /* ROLL: the hats and the open hat out under the gesture */
static uint8_t fq_lane = L_SNARE;               /* the lane the gesture plays (the composer off: the snare, the clap or the busiest recorded) */
static uint16_t fq_aim;                         /* the composer off: the recorded steps the gesture aims at (0: the style's fixed steps) */
#ifdef EN_HOST
static int8_t fq_st;                            /* the step the gesture was planned from */
uint32_t en_fill_aimed, en_fill_away, en_fill_kinds[FG_N];
uint8_t en_fill_lane;
#endif
#define FQ_SEED 0xF111u
static uint32_t fq_rng = FQ_SEED;               /* the fills' own random numbers (off frand) */

static float fq_rand(void)
{
    fq_rng = fq_rng * 1664525u + 1013904223u;
    return (float)(fq_rng >> 8) * (1.0f / 16777216.0f);
}

static float fq_range(float lo, float hi) { return lo + (hi - lo) * fq_rand(); }

static void fq_add(float step, float vel, uint8_t role, int st)   /* a hit at a step of the bar (a fraction: off the grid) */
{
    int k;
    if (fq_n >= FQ_N || step < (float)st)
        return;
    for (k = fq_n; k > 0 && (float)fq[k - 1].at > (step - (float)st) * step_len; k--)   /* in time order */
        fq[k] = fq[k - 1];
    fq[k].at = (int32_t)((step - (float)st) * step_len);
    fq[k].vel = fm_clampf(vel, 0.1f, 1.0f);
    fq[k].role = role;
    fq_n++;
}

static int fill_aim(int blank)                  /* the gesture's lane and its aim (the composer off: the recorded steps); 0: nothing recorded, no fill */
{
    uint16_t m[EN_NDRUM];
    int l, best = -1, most = 0;
    fq_lane = L_SNARE;
    fq_aim = 0;
    if (!blank)
        return 1;
    for (l = 0; l < EN_NDRUM; l++)
        m[l] = en_lane_mask(l, lane_src[l], par[P_DENS + l]);
    if (m[L_SNARE] | m[L_CLAP]) {               /* the snare and the clap, one backbone */
        fq_lane = m[L_SNARE] ? L_SNARE : L_CLAP;
        fq_aim = (uint16_t)(m[L_SNARE] | m[L_CLAP]);
        return 1;
    }
    for (l = 0; l < EN_NDRUM; l++)
        if (bits16(m[l]) > most)
            most = bits16(m[l]), best = l;
    if (best < 0)
        return 0;
    fq_lane = (uint8_t)best;
    fq_aim = m[best];
    return 1;
}

static int fq_aims(int lo, int st, uint8_t *at) /* the aimed steps from lo (and st) to the bar line, in order */
{
    int s, n = 0;
    for (s = lo > st ? lo : st; s < 16; s++)
        if (fq_aim >> s & 1u)
            at[n++] = (uint8_t)s;
    return n;
}

static int fq_aim_near(int to, int st)          /* the aimed step from st nearest step `to` (-1: none) */
{
    int s, best = -1;
    for (s = st; s < 16; s++)
        if ((fq_aim >> s & 1u) && (best < 0 || (s > to ? s - to : to - s) < (best > to ? best - to : to - best)))
            best = s;
    return best;
}

static int fg_pick(int kick_ok)                 /* a gesture by the style's weights, not the last one again if it can help it; the kick out
                                                 * only in a bar that is the fill's own (kick_ok) */
{
    uint8_t w[FG_N];
    int tries, k;
    for (k = 0; k < FG_N; k++)
        w[k] = FG_W[sty(PS_BEAT)][k];
    if (!kick_ok)
        w[FG_KICK] = 0;
    for (tries = 0; tries < 2; tries++) {
        int sum = 0, r;
        for (k = 1; k < FG_N; k++)
            sum += w[k];
        r = (int)(fq_rand() * (float)sum);
        if (r >= sum)                           /* (the last weighted kind, never a weightless one past it) */
            r = sum - 1;
        for (k = 1; k < FG_N - 1 && r >= w[k]; k++)
            r -= w[k];
        if (k != fq_last || !w[k] || tries)
            return k;
    }
    return FG_RUSH;
}

static float fg_q(float t)                      /* the style's grid for a rush (DRILL's triplet 32nds, GRIME's 32nds) */
{
    const float q = FG_RUSH_SZ[sty(PS_BEAT)].q;
    return q > 0.0f ? q * (float)(int)(t / q + 0.5f) : t;
}

static void fill_plan(int st, int kind)         /* the gesture for the rest of this bar, from step st */
{
    const float room = (float)(16 - st);
    float first = 16.0f;
    int k;
    fq_n = fq_i = 0;
    fq_t = 0;
    if (kind <= FG_ANY || kind >= FG_N || kind == FG_KICK)
        kind = fg_pick(fill_bar && !fill_hold);
    fq_last = (uint8_t)kind;
#ifdef EN_HOST
    en_fill_kinds[kind]++;
#endif
    switch (kind) {
    case FG_RUSH: {
        const int g = sty(PS_BEAT);
        const int n = FG_RUSH_SZ[g].lo + (int)(fq_rand() * (float)(FG_RUSH_SZ[g].hi - FG_RUSH_SZ[g].lo + 1));
        const float win = fm_minf(room, fq_range(FG_RUSH_SZ[g].wlo, FG_RUSH_SZ[g].whi)), s0 = 16.0f - win;
        const float p = fq_rand() < 0.75f ? fq_range(0.5f, 0.85f) : fq_range(1.2f, 1.6f);   /* mostly speeding up, now and then slowing */
        const float v0 = fq_range(0.35f, 0.5f), v1 = fq_range(0.85f, 1.0f);
        for (k = 0; k < n; k++) {
            float t = s0 + (k ? win * fm_powf((float)k / (float)n, p) : 0.0f);
            if (k == n - 1)
                t -= 0.15f * fq_rand();         /* the last may land a little early */
            fq_add(fg_q(t), v0 + (v1 - v0) * (float)k / (float)(n > 1 ? n - 1 : 1) + 0.08f * (fq_rand() - 0.5f), FQ_ROLL, st);
        }
        first = s0;
        break;
    }
    case FG_DRAG: {
        static const uint8_t MAINS[4][2] = {{12, 0}, {8, 12}, {12, 14}, {14, 0}};
        uint8_t m[2] = {0, 0}, at[16];
        int nm = 0;
        if (fq_aim) {                           /* the recorded hits in the back half (none: the latest), one or two running */
            int n = fq_aims(8, st, at);
            if (!n && (n = fq_aims(0, st, at)) > 0)
                at[0] = at[n - 1], n = 1;
            if (n) {
                const int two = n > 1 && fq_rand() < 0.5f, a = (int)(fq_rand() * (float)(n - two)) % (n - two);
                m[0] = at[a];
                m[1] = at[a + two];
                nm = 1 + two;
            }
        } else {
            const uint8_t *mm = MAINS[(int)(fq_rand() * 4.0f) & 3];
            m[0] = mm[0];
            m[1] = mm[1];
            nm = mm[1] ? 2 : 1;
        }
        for (k = 0; k < nm; k++) {
            const float b = (float)m[k];
            const int g = 1 + (fq_rand() < 0.5f);
            for (int i = g; i >= 1; i--)
                fq_add(b - (0.17f + 0.06f * fq_rand()) * (float)i, fq_range(0.3f, 0.45f), FQ_GRACE, st);
            fq_add(b, fq_range(0.85f, 1.0f), FQ_MAIN, st);
            first = fm_minf(first, b - 1.0f);
        }
        break;
    }
    case FG_STUMBLE: {
        float b = room >= 8.0f && fq_rand() < 0.4f ? 8.0f : 12.0f;
        int third = 14;
        if (fq_aim) {                           /* the recorded hit nearest the beat, then the next recorded one */
            const int a = fq_aim_near((int)b, st);
            uint8_t at[16];
            if (a < 0)
                break;
            b = (float)a;
            third = fq_aims(a + 1, st, at) ? at[0] : -1;
        }
        fq_add(b - fq_range(0.15f, 0.35f), fq_range(0.65f, 0.8f), FQ_MAIN, st);
        fq_add(b + 0.5f + fq_range(0.1f, 0.3f), fq_range(0.55f, 0.7f), FQ_ROLL, st);
        if (fq_rand() < 0.6f && third >= 0)
            fq_add((float)third + fq_range(0.0f, 0.25f), fq_range(0.75f, 0.9f), FQ_MAIN, st);
        first = b - 1.0f;
        break;
    }
    case FG_DROPOUT: {
        const float span = fq_rand() < 0.5f ? 4.0f : 8.0f;
        float hit = fq_rand() < 0.6f ? 15.0f : 14.5f;
        if (fq_aim) {                           /* the last recorded hit (none in the back half: 15) */
            uint8_t at[16];
            const int n = fq_aims(8, st, at);
            hit = n ? (float)at[n - 1] : 15.0f;
        }
        const float s0 = fm_maxf((fq_aim ? hit + 1.0f : 16.0f) - span, (float)st);
        if (fq_rand() < 0.4f)
            fq_add(hit - 0.2f, fq_range(0.3f, 0.45f), FQ_GRACE, st);
        fq_add(hit, 1.0f, FQ_MAIN, st);
        first = s0;
        break;
    }
    case FG_THIN: {                             /* no hits: from the bar's last beat or half bar, the kick, the snare and the clap alone */
        const int from = fq_rand() < 0.5f ? 12 : 8;
        if (fq_thin < 0 || fq_thin > (from > st ? from : st))
            fq_thin = (int8_t)(from > st ? from : st);
        break;
    }
    case FG_KICK:                               /* no hits: the kick out for the bar (tick) */
        fill_kind = FILL_KICK_OUT;
        break;
    case FG_STUTTER: {                          /* no hits: from the bar's last beat or half bar, the drum steps in a slice's order */
        static const uint8_t CUT[3] = {2, 7, 3};   /* the slices Stutter (a beat again), Double (the first half again), Reverse */
        const int from = fq_rand() < 0.5f ? 12 : 8;
        fq_cut = (int8_t)(from > st ? from : st);
        fq_cut_row = CUT[(int)(fq_rand() * 3.0f) % 3];
        break;
    }
    case FG_ROLL: {                             /* the whole last beat on 32nds, louder as it goes, the hats out under it */
        const float v0 = fq_range(0.3f, 0.45f), v1 = fq_range(0.85f, 1.0f);
        for (k = 0; k < 8; k++)
            fq_add(12.0f + 0.5f * (float)k, v0 + (v1 - v0) * (float)k / 7.0f, FQ_ROLL, st);
        first = 12.0f;
        fq_hats_out = 1;
        break;
    }
    default: {                                  /* FG_SPLIT */
        static const uint8_t AT[3] = {12, 14, 15};
        uint8_t at[16];
        const uint8_t *ats = AT;
        int n = 3;
        if (fq_aim) {                           /* the recorded hits on the last beat (none: the latest) */
            ats = at;
            if (!(n = fq_aims(12, st, at)) && (n = fq_aims(0, st, at)) > 0)
                at[0] = at[n - 1], n = 1;
            if (!n)
                break;
        }
        const int a = (int)(fq_rand() * (float)n) % n, nsplit = 1 + (fq_rand() < 0.4f && a < n - 1);
        for (k = 0; k < nsplit; k++) {
            const float b = (float)ats[a + k];
            const int trip = fq_rand() < 0.5f;
            fq_add(b, fq_range(0.75f, 0.9f), FQ_MAIN, st);
            fq_add(b + (trip ? 0.3333f : 0.5f), fq_range(0.55f, 0.7f), FQ_ROLL, st);
            if (trip)
                fq_add(b + 0.6667f, fq_range(0.6f, 0.75f), FQ_ROLL, st);
            first = fm_minf(first, b);
        }
        break;
    }
    }
    fq_from = (int8_t)(first >= 16.0f ? -1 : first < (float)st ? st : (int)first);
#ifdef EN_HOST
    fq_st = (int8_t)st;
    en_fill_lane = fq_lane;
#endif
}

static void fq_fire(int32_t k)                  /* k samples went by: the gesture's hits that are due */
{
    if (fq_i >= fq_n)
        return;
    fq_t += k;
    while (fq_i < fq_n && fq[fq_i].at <= fq_t) {
        sn_grace = (uint8_t)(fq[fq_i].role == FQ_GRACE && fq_lane == L_SNARE);
        sn_roll = (uint8_t)(fq[fq_i].role == FQ_ROLL);
#ifdef EN_HOST
        {
            const float s = (float)fq[fq_i].at / step_len;
            en_fill_hits++;
            en_fill_off += fm_fabsf(s - (float)(int)(s + 0.5f)) > 0.05f;
            if (fq_aim && fq[fq_i].role == FQ_MAIN) {   /* a main hit on or next to a recorded step */
                const int at = ((int)(s + 0.5f) + fq_st) & 15;
                en_fill_aimed++;
                en_fill_away += !((fq_aim | fq_aim << 1 | fq_aim >> 1 | fq_aim << 15 | fq_aim >> 15) >> at & 1u);
            }
        }
#endif
        drum_fire(fq_lane, fq[fq_i].vel);
        sn_roll = 0;
        fq_i++;
    }
}
static int32_t drums_wait(void)                 /* samples to the next hit that waits; 0: none */
{
    int32_t m = cm_wait > 0 ? cm_wait : 0;
    int d;
    if (cm_wait2 > 0 && (!m || cm_wait2 < m))
        m = cm_wait2;
    if (ac_wait > 0 && (!m || ac_wait < m))
        m = ac_wait;
    if (bl_wait > 0 && (!m || bl_wait < m))
        m = bl_wait;
    if (stab_wait > 0 && (!m || stab_wait < m))
        m = stab_wait;
    for (d = 0; d < EN_NDRUM; d++) {
        if (drum[d].wait > 0 && (!m || drum[d].wait < m))
            m = drum[d].wait;
        if (drum[d].wait2 > 0 && (!m || drum[d].wait2 < m))
            m = drum[d].wait2;
    }
    if (fq_i < fq_n) {                          /* the fill's next hit */
        const int32_t w = fq[fq_i].at - fq_t > 0 ? fq[fq_i].at - fq_t : 1;
        if (!m || w < m)
            m = w;
    }
    return m;
}

static void drums_wait_step(int32_t k)          /* k samples went by: hits whose wait is over */
{
    int d;
    fq_fire(k);
    if (cm_wait > 0 && (cm_wait -= k) <= 0) {   /* the swung pluck note */
        cm_wait = 0;
        cm_trigger(cm_pnote, cm_pvel, cm_part);
    }
    if (cm_wait2 > 0 && (cm_wait2 -= k) <= 0) {  /* the second strike of a note played twice */
        cm_wait2 = 0;
        cm_trigger(cm_note2, cm_vel2, ART_AGAIN);
    }
    if (ac_wait > 0 && (ac_wait -= k) <= 0) {   /* the acid, the bass line and the pad's stab that waited */
        ac_wait = 0;
        acid_fire();
    }
    if (bl_wait > 0 && (bl_wait -= k) <= 0) {
        bl_wait = 0;
        bl_note(bl_pn, bl_phold, bl_prole, bl_pst);
    }
    if (stab_wait > 0 && (stab_wait -= k) <= 0) {
        stab_wait = 0;
        stab_fire(stab_pe);
    }
    for (d = 0; d < EN_NDRUM; d++) {
        if (drum[d].wait > 0 && (drum[d].wait -= k) <= 0) {
            const float pv = drum[d].pend;
            drum[d].wait = 0;
            drum_fire(d, pv);
            drum_chain(d, pv);
        }
        if (drum[d].wait2 > 0 && (drum[d].wait2 -= k) <= 0) {
            drum[d].wait2 = 0;
            drum_fire(d, drum[d].pend2);
        }
    }
}
