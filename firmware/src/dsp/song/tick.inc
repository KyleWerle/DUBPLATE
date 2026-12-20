/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE PHRASE. Chain: from the bar line the pattern is the chain's next (the bars of 1 2 / 1 1 1 2 / 1 1 2 3 / 1 1 3 4 / 1 2 1 3 / 1 2 3 4 / 1 2 3 2 / 1 1 1 5 /
 * all six), so a piece has a phrase of its own and drum drift's changes give way to it. Slice: the drum steps read in another order (halves swapped, a beat stuttered,
 * the bar backwards ...), the drums only. Time: half reads the pattern over two bars, double twice in a bar (an odd step joins the one before). A lane with its own
 * length (polymeter) keeps its steps. Cond: a lane's hits sound only in some bars (odd, even, the first or last of four, the first of eight) or only in fills. */
static const uint8_t CHAIN[9][7] = {{2, 1, 2}, {4, 1, 1, 1, 2}, {4, 1, 1, 2, 3}, {4, 1, 1, 3, 4}, {4, 1, 2, 1, 3}, {4, 1, 2, 3, 4}, {4, 1, 2, 3, 2}, {4, 1, 1, 1, 5}, {6, 1, 2, 3, 4, 5, 6}};
static const uint8_t SLICE[8][16] = {
    {8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7},   {0, 1, 2, 3, 0, 1, 2, 3, 8, 9, 10, 11, 8, 9, 10, 11}, {15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0},
    {0, 1, 2, 3, 4, 5, 6, 7, 6, 7, 8, 9, 10, 11, 12, 13},    {0, 1, 2, 3, 8, 9, 10, 11, 4, 5, 6, 7, 12, 13, 14, 15}, {0, 1, 2, 3, 4, 5, 6, 7, 7, 6, 5, 4, 3, 2, 1, 0},
    {0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7},        {4, 5, 6, 7, 0, 1, 2, 3, 12, 13, 14, 15, 8, 9, 10, 11}};
static uint8_t chain_i, slice_perm;              /* the chain's place; the slice in force this bar (0 none) */
static uint16_t rec_nb(uint16_t m, int len)     /* the steps next to a lane's hits, round the lane's length (the hits' own not) */
{
    const uint32_t full = (1u << len) - 1u, w = m & full;
    return (uint16_t)(((w << 1) | (w >> 1) | (w >> (len - 1)) | (w << (len - 1))) & full & ~w);
}
static int pat_bit(uint16_t m, int ls, int poly) /* the lane's hit on step ls of its bar */
{
    const int tm = par[P_TIME];
    if (poly)
        return m >> ls & 1;
    if (tm == 1) {
        if (sixteenth & 1u)                     /* (each step is two sixteenths long: it sounds on the first) */
            return 0;
        ls = (int)(sixteenth >> 1 & 15u);
    } else if (tm == 2) {
        const int s2 = (ls & 7) * 2;
        return ((m >> s2) | (m >> (s2 + 1))) & 1;
    }
    if (fq_cut >= 0 && (ls & 15) >= fq_cut) {   /* a STUTTER fill: the bar's end in its slice's order, on top of the player's */
        const int at = SLICE[fq_cut_row - 1][ls & 15];
        ls = slice_perm ? SLICE[slice_perm - 1][at] : at;
    } else if (slice_perm) {
        ls = SLICE[slice_perm - 1][ls & 15];
    }
    return m >> ls & 1;
}
static int cond_ok(int l, int fill)              /* the lane's condition (bars counted from the start; `bars` has moved on at the bar line) */
{
    const uint32_t n = bars - 1u;
    switch (par[P_COND + l]) {
    case 1: return !(n & 1u);
    case 2: return n & 1u;
    case 3: return n % 4u == 0u;
    case 4: return n % 4u == 3u;
    case 5: return n % 8u == 0u;
    case 6: return fill;
    case 7: return !fill;
    default: return 1;
    }
}

/* THE ACID'S PHRASES (Answer: Style): the line asks and answers as the bass's bank does, A B A and a turnaround. A plays the call, B an
 * answer and the turnaround another, drawn again every eight bars and on a new part; the third bar takes B's answer now and then; part B's
 * home bars play a third answer; C, the intro and the outro the call alone. The style's weights pick the answers (DK_AC_ANS_TABLE). */
static const uint8_t AC_ANSW[][8] = DK_AC_ANS_TABLE;
STYLE_ROWS(AC_ANSW);
static uint8_t ac_ph_ans[3], ac_ph_part = 0xFF;   /* this phrase's answers (B, the turnaround, part B's home); the part they are for */
#define AC_PH_SEED 0x9E3779B9u
static uint32_t ac_ph_rnd = AC_PH_SEED;         /* the phrases' own random numbers: drawing them leaves the engine's (the line's drift) as it was */
static float ac_ph_frand(void)
{
    ac_ph_rnd ^= ac_ph_rnd << 13;
    ac_ph_rnd ^= ac_ph_rnd >> 17;
    ac_ph_rnd ^= ac_ph_rnd << 5;
    return (float)(ac_ph_rnd >> 8) * (1.0f / 16777216.0f);
}
static int ac_ans_pick(int g)                   /* an answer, type * 5 + direction: the octave, fifth and third up or down a step, the rest in place */
{
    uint8_t w[8];
    int k, sum = 0, r;
    for (k = 0; k < 8; k++)
        w[k] = AC_ANSW[g][k];
    if (__builtin_popcount(ac_gate & 0x5555u) < 2)   /* sparse and accents only where they leave two notes or more */
        w[6] = 0;
    if (__builtin_popcount(ac_gate & ac_accent) < 2)
        w[7] = 0;
    for (k = 0; k < 8; k++)
        sum += w[k];
    if (!sum)
        return 0;
    r = (int)(ac_ph_frand() * (float)sum);
    for (k = 0; r >= w[k]; k++)
        r -= w[k];
    return (k + 1) * 5 + (k < 3 ? (ac_ph_frand() < 0.6f ? 3 : 1) : 2);
}
int en_ac_answer(int g, uint32_t r)              /* FLIP's and CHANGE's answer: a type by the style's weights, its direction as ac_ans_pick's */
{
    int k, sum = 0, n;
    g = (unsigned)g < EN_NGENRE ? g : 0;
    for (k = 0; k < 8; k++)
        sum += AC_ANSW[g][k];
    if (!sum)
        return 0;
    n = (int)(r % (uint32_t)sum);
    for (k = 0; n >= AC_ANSW[g][k]; k++)
        n -= AC_ANSW[g][k];
    return (k + 1) * 5 + (k < 3 ? ((r >> 16) % 10u < 6u ? 3 : 1) : 2);
}
static int ac_phrase(void)                      /* at a bar's start (bars: the bars before it): this bar's answer, 0 the call */
{
    const int g = sty(PS_LEAD), pos = (int)(bars & 3u);
    int k;
    if (part != ac_ph_part || (bars & 7u) == 0u) {
        ac_ph_part = part;
        for (k = 0; k < 3; k++)
            ac_ph_ans[k] = (uint8_t)ac_ans_pick(g);
    }
    if (part == EN_PART_C || part == EN_PART_INTRO || part == EN_PART_OUTRO)
        return 0;
    if (pos == 1 || (pos == 2 && ac_ph_frand() < 0.25f))
        return ac_ph_ans[0];
    if (pos == 3)
        return ac_ph_ans[1];
    return part == EN_PART_B ? ac_ph_ans[2] : 0;
}

static void so_beat(void);                     /* SUB OUT let go: back on the beat */
static void tick(void)
{
    static const uint8_t TRIG_BARS[6] = {0, 1, 2, 4, 8, 0};
    int l, st = (int)(sixteenth & 15u);
    const float pa = fm_clampf(1.0f + 0.4f * arcm, 0.6f, 1.1f);   /* the arc: the hats a little softer */
    const int32_t sw = (st & 1) ? (int32_t)(fm_minf(swing, 0.5f) * step_len) : 0;
    const float chop = KK->chop * (0.4f + 0.6f * evolve);   /* breakcore: how much the drums are chopped */
    int perc_hit = 0;
    step_t = 0;
    pad_climate(st);
    flx_tick(st);                               /* Flex Beat: its step, or its start */
    if (var_exit) {                             /* a brake let go, spun up: back to the live mix on the grid */
        ring_leave();
        var_exit = 0;
    }
    if (stop_exit && (st & 3) == 0) {           /* a tape stop let go: back to the live mix on the beat */
        ring_leave();
        stop_exit = 0;
    }
    rpt_refresh(st);                            /* the slip refresh: a repeat's slice is the newest again on the beat (or the bar) */
    if (st == 0) {                              /* a bar */
        int tb = TRIG_BARS[(unsigned)par[P_DE_TRIG] < 6u ? par[P_DE_TRIG] : 0];
        if (half_left) {                        /* half time: a bar of it done (a drop on this bar starts it again, below) */
            half_left--;
            half_n++;
        }
        fill_bar = fill_q;                      /* the fill the DJ asked for a bar ahead */
        fill_q = 0;
        fill_kind = fill_q_kind ? (uint8_t)(fill_q_kind - 1u) : 0u;   /* this bar's fill: the one asked for, or a gesture by the style's weights */
        fill_q_kind = 0;
        if (sec == SEC_BUILD && --sec_bars <= 0)
            section_cmd(EN_CMD_DROP);           /* the build's end: the drop */
        if (sec_req) {
            section_cmd(sec_req - 1);
            sec_req = 0;
        }
        if (open_q && sec == SEC_GROOVE)
            open_start();
        open_q = 0;
        if (open_left)
            open_bar();
        ar_bar();                               /* the tracks thinning out or filling in */
        dd_bar();                               /* drum drift: a fill coming, or a change now */
        {   /* the acid's answer, Sync: Bar: this bar? (every 2nd .. 8th bar, or the bar before the drums change); Sync: Loop is decided where the line starts (acid_step) */
            const int rv = par[P_AC_RESP], ev = par[P_AC_EVERY];
            if (ac_resync_bar) {                /* the answer's settings changed: its count starts at this bar */
                ac_bar0 = bars;
                ac_resync_bar = 0;
            }
            ac_fill_bar = dd_fill;
            if (!par[P_AC_CHANCE]) {
                int due = 0;
                if (!rv) {                      /* Style: the style's phrases */
                    ac_style_v = (uint8_t)ac_phrase();
                    due = ac_style_v != 0;
                } else if (rv >= 5) {
                    if (ev >= 7)
                        due = dd_fill ? 1 : (!par[P_DD_CHANGE] && (bars - ac_bar0) % 8u == 7u);   /* (with drum drift not changing patterns: every 8th bar) */
                    else
                        due = (bars - ac_bar0) % ((uint32_t)ev + 2u) == (uint32_t)ev + 1u;
                }
                ac_ans_bar = en_acid_ans = (uint8_t)(due && !par[P_BLANK]);   /* (the composer off: the line as recorded) */
            }
        }
        if (par[P_CHAIN] > 0 && par[P_CHAIN] <= 9 && !par[P_BLANK]) {   /* the chain: this bar's pattern, whatever was asked (the composer off: the player's) */
            const uint8_t *ch = CHAIN[par[P_CHAIN] - 1];
            pat_next = (int)ch[1 + chain_i % ch[0]] - 1;
            chain_i = (uint8_t)((chain_i + 1u) % ch[0]);
        }
        slice_perm = (uint8_t)(par[P_BLANK] ? 0 : par[P_SLICE] == 9 ? (bars % 4u == 3u ? 1 + irand(8) : 0) : par[P_SLICE]);
        pat_now = pat_next;                     /* a new pattern: on the bar */
        for (l = 0; l < EN_NLANE; l++)          /* each lane's own source, from this bar (the composer off: the recorded pattern) */
            en_lane_src[l] = lane_src[l] = (uint8_t)(par[P_LSRC + l] && !par[P_BLANK] ? par[P_LSRC + l] - 1 : pat_now);
        var_bar();
        for (l = 0; var_alt >= 0 && l < EN_NLANE; l++)   /* a bar on a sibling pattern: the kick, the hats and the perc (the snare and the clap keep
                                                          * the backbone), every lane in the four-bar figure */
            if (!par[P_LSRC + l] && (fig_on || l == L_KICK || l == L_HAT || l == L_OHAT || l == L_PERC))
                en_lane_src[l] = lane_src[l] = (uint8_t)var_alt;
        if (tb && bars % (uint32_t)tb == 0u)
            bass.env_up = 1;                    /* the drone's envelope: every 1 .. 8 bars */
        if (sn_drop)
            sn_drop--;
        bars++;
        sig_bar();
    }
    drum_publish();
    lk_hat = 0;
    const int beat = sty(PS_BEAT), mix = sty(PS_MIX), blank = par[P_BLANK] != 0;   /* blank: the composer is off */
    const int dk_beat = (int)(DK_DRUMLESS >> beat & 1u), dk_top = (int)(DK_DRUMLESS >> sty(PS_TOP) & 1u);   /* the style composes no kick, snare, clap; no hats, perc */
    {   /* a fill: its gesture planned once, from the step it starts (the FILL key, held, plans each bar again; the composer off: on the recording) */
        static uint8_t fq_planned;
        const int gest = fill_hold || (open_left ? fill_bar && fill_kind == FG_ROLL :   /* (the opening: drumless but for its entry's roll) */
                                       (fill_bar && fill_kind != FILL_KICK_OUT && (blank || !dk_beat)) || (!(dk_beat || blank) && dd_fill && st >= 8 && sec == SEC_GROOVE));
        if (st == 0) {
            fq_from = fq_thin = fq_cut = -1, fq_planned = fq_hats_out = 0;
#ifdef EN_HOST
            en_fill_kinds[FG_KICK] += fill_bar && fill_kind == FILL_KICK_OUT;
#endif
        }
        if (gest && !fq_planned) {
            fq_planned = 1;
            if (fill_aim(blank)) {
                fill_plan(st, fill_bar && !fill_hold ? fill_kind : FG_ANY);
                fq_fire(0);
            }
        }
        if (sec == SEC_GROOVE && sec_req == EN_CMD_BREAK + 1 && (fq_thin < 0 || fq_thin > (st > 8 ? st : 8)))
            fq_thin = (int8_t)(st > 8 ? st : 8);   /* the break is asked for: a THIN over the bar's back half, so it comes as a release */
    }
    snr_rise = build_rises() ? 7.0f * (float)((sec_n - sec_bars) * 16 + st) / (float)(sec_n * 16) : 0.0f;   /* the snare climbs a fifth through a rising build */
    const int32_t late = beat_late();           /* the beat's lateness: the tonal parts land with the loose kick */
    int32_t kick_late = 0;                      /* the loose kick's lateness on this step: a bass note struck with it waits as long, so the two do not flam */
    for (l = 0; l < EN_NDRUM; l++) {
        const int llen = par[P_LLEN + l] < 16 && par[P_LLEN + l] >= 1 ? par[P_LLEN + l] : 16;
        const int half = half_left && llen == 16 && sec == SEC_GROOVE;   /* half time: the bar's sixteen steps over two bars, on the even sixteenths */
        const int ls = half ? (int)((((half_n & 1u) << 4) | (uint32_t)st) >> 1) : llen < 16 ? (int)(sixteenth % (uint32_t)llen) : st;   /* a shorter lane runs against the bar: polymeter */
        const uint16_t lm = en_lane_mask(l, lane_src[l], par[P_DENS + l]), nb = blank ? rec_nb(lm, llen) : 0u;   /* the lane as it plays; the composer off: the steps next to its hits */
        int hit = (!half || !(st & 1)) && pat_bit(lm, ls, llen < 16) && (!par[P_COND + l] || cond_ok(l, fill_hold || fill_bar || (dd_fill && st >= 8))), dbl = 0;   /* dbl: a roll's extra hits (1: one at half a step; 2: two, in triplets; 3: a flam) */
        const int dk_none = l >= L_HAT ? dk_top : dk_beat;   /* the lane's own style composes no drums */
        const int drumless = dk_none || blank;  /* (the style's own hits: none) */
        en_lane_pos[l] = (uint8_t)ls;
        const uint64_t fxm = fx_on;
        float vel = l == L_KICK ? kick_place_vel(st) : 0.9f;
        int32_t push = 0, plate = 0;            /* plate: the plan's hit's own lateness */
        int rat = 0, ghost = 0;                 /* ghost: a ghost snare, late by the style's ghost lateness */
        const int plan = !drumless && sig_planned(l);   /* the style's signals play the lane from their plan (voices/signals.inc): it is the hits */
        int pk = 0;
        if (plan) {
            const int written = (l == L_KICK || l == L_SNARE) && hit;   /* (the kick and the snare keep their own) */
            const uint32_t cyc = llen < 16 ? (sixteenth - 16u * bar_base) / (uint32_t)llen : bars - 1u - bar_base;
            pk = sig_plan(l, ls, llen, cyc, written, &vel, &plate);
            hit = pk && (written || !par[P_COND + l] || cond_ok(l, fill_hold || fill_bar || (dd_fill && st >= 8)));
        }
        if (sec == SEC_BREAK) {                 /* the breakdown: the drums stop, but for what the genre keeps (the kick, the hats). A build plays them as written: its move takes tracks away (move_fx) */
            hit = hit && ((l == L_KICK && SECT[mix].kick) || (l == L_HAT && SECT[mix].hat) ||
                          (l == L_SNARE && SECT[mix].dub && ls == 8));   /* (a dub breakdown: the snare on 3, into the echo) */
        }
        if (fill_bar && fill_kind == FILL_KICK_OUT && l == L_KICK)
            hit = 0;
        if (fq_from >= 0 && st >= fq_from && (l == fq_lane || ((fq_lane == L_SNARE || fq_lane == L_CLAP) && (l == L_SNARE || l == L_CLAP)) || (l == L_HAT && (st & 1)) ||
                                             (fq_hats_out && (l == L_HAT || l == L_OHAT))))
            hit = 0;                            /* the fill's gesture has its lane (the snare's: the snare and the clap); the hats thin out under it
                                                 * (a ROLL: out) */
        if (chop > 0.0f && sec == SEC_GROOVE && !fill_hold && !drumless) {   /* breakcore: ghosts, and some hits rolled */
            if (!hit && l == L_SNARE && frand() < 0.16f * chop) {
                hit = 1;
                vel = 0.25f + 0.25f * frand();
            } else if (!hit && l == L_KICK && (st & 1) && frand() < 0.1f * chop) {
                hit = 1;
                vel = 0.7f;
            } else if (l == L_HAT && frand() < 0.25f * chop) {
                hit = !hit;
                vel = 0.5f;
            }
        }
        if (!hit && !dk_none && par[P_GHOST] && sec == SEC_GROOVE && !fill_hold && !fill_bar && !(dd_fill && st >= 8) && (l == L_SNARE || l == L_KICK) &&
            ((blank ? nb : l == L_SNARE ? GHOST_SN[beat] : GHOST_KK[beat]) >> ls & 1u) && frand() * 100.0f < 0.6f * (float)par[P_GHOST]) {   /* a ghost note (the composer off: next to the player's hits) */
            hit = ghost = 1;
            vel = 0.22f + 0.2f * frand();
        } else if (hit && l == L_SNARE && (DK_MODS[beat] & DKM_WRITTEN_GHOSTS) && (GHOST_SN[beat] >> ls & 1u) && !blank &&
                   sec == SEC_GROOVE && !fill_hold && !fill_bar && !drop_hit) {
            ghost = 1;                          /* a written snare on a ghost step: the pattern's own ghost */
            vel = 0.22f + 0.2f * frand();
        }
        if (!(dd_fill && st >= 8) && !dk_none)
            hit = var_step(l, ls, st, hit, &vel, blank, nb);
        if (hit && l == L_PERC && !plan && sec == SEC_GROOVE && !fill_hold && !fill_bar && !(dd_fill && st >= 8) && !drumless &&
            !(en_mod[l][ls & 15] >> 6 & 3u))   /* (a step the player gave a level keeps it) */
            hit = perc_place(ls, &vel);
        if (hit && fq_thin >= 0 && st >= fq_thin && l != L_KICK && l != L_SNARE && l != L_CLAP) {
            hit = 0;                            /* THIN: the kick, the snare and the clap alone (the hits stop, no lane is muted) */
#ifdef EN_HOST
            en_thin_gated++;
#endif
        }
        if (hit && par[P_PROB + l] < 100 && frand() * 100.0f >= (float)par[P_PROB + l])   /* the lane's probability: some hits do not sound */
            hit = 0;
        if (drop_hit && !drumless && st == 0 && (l == L_KICK || l == L_CLAP || l == L_OHAT)) {   /* the drop lands */
            hit = 1;
            vel = l == L_KICK ? 1.0f : 0.95f;
            if (l == L_OHAT)
                crash_next = 1;                 /* the open hat is a crash: it rings */
        }
        if (l == L_KICK) {
            int arrival = 0;
            if (KACC[beat].intro && sec == SEC_GROOVE && !drumless) {
                if (part == EN_PART_INTRO)
                    vel *= (float)KACC[beat].intro * 0.01f;   /* the intro's light kick */
                else if (intro_left && st == 0) {   /* the first downbeat after it: the full kick arrives with the sub */
                    hit = arrival = 1;
                    vel = 1.0f;
                }
            }
            if (st == 0)
                intro_left = 0;
            bl_kick = (uint8_t)(hit != 0);
            kick_st = (uint8_t)st;
            kick_drop = (uint8_t)((drop_hit || arrival) && st == 0);
            if (hit)
                kick_age = 0.0f;
        }
        if (l == L_HAT && (fxm & (FXB(FX_HATROLL) | FXB(FX_HATTRIP)))) {     /* HAT ROLL / HAT TRIP: every step, in 32nds or triplets */
            hit = 1;
            vel = (st & 1) ? 0.5f : 0.65f;
            dbl = (fxm & FXB(FX_HATTRIP)) ? 2 : 1;
        }
        if (l == L_SNARE && (fxm & FXB(FX_SNROLL))) {                      /* SN ROLL: every step, louder through the bar, doubled on the odd ones */
            hit = 1;
            vel = 0.3f + 0.045f * (float)st;
            dbl = (st & 1) ? 1 : 0;
        }
        hit = hit && ar_lane_ok(l, st);       /* the arrangement's thinning, and a lane the player plays */
        if (hit && (l == L_SNARE || l == L_CLAP) && (fxm & FXB(FX_FLAM)))   /* FLAM: a grace note just before it */
            dbl = 3;
        if (hit && l == L_KICK && (fxm & FXB(FX_DBLKICK)))                  /* DBL KICK: and again half a step on */
            dbl = 1;
        if (l == L_SNARE)                       /* the snare's role: a rolled hit's are rolls (a fill's take theirs from the gesture) */
            sn_roll = (uint8_t)(dbl == 1 || dbl == 2);
        if (hit && sec == SEC_GROOVE && !fill_hold && !fill_bar && !(dd_fill && st >= 8) && !drop_hit) {   /* the step's tricks: its level, push and ratchet (not in a fill, a build or the drop's own hits) */
            const uint32_t md = en_mod[l][ls & 15];
            vel = dr_marked(vel, md);
            push = (int32_t)((float)(md >> 3 & 7u) * step_len * (1.0f / 12.0f));
            rat = (int)(md & 7u);
        }
        if (hit && par[P_HUMAN]) {              /* looseness: a little softer, a little late, never on the same terms twice */
            const float hm = (float)par[P_HUMAN] * 0.01f;
            vel *= 1.0f - 0.2f * hm * frand();
            push += (int32_t)(frand() * hm * 0.12f * step_len);
        }
        if (hit && l == L_KICK && !kick_drop) {  /* the style's loose kick: late by the style, each hit its own few ms more */
            kick_late = lane_late(l, st);
            push += kick_late;
        } else if (hit && l != L_KICK && !drop_hit) {
            push += lane_late(l, st);           /* the style's place for the snare, the hats and the perc */
        }
        if (hit && pk)
            push += plate;
        if (hit && ghost) {
            const int32_t gl = ghost_late();
            push += gl;
#ifdef EN_HOST
            en_ghost_hits++;
            en_ghost_late += (uint32_t)gl;
#endif
        }
        if (hit && (l == L_HAT || l == L_OHAT))
            lk_hat = 1;
        if (hit && l == L_PERC)
            perc_hit = 1;
#ifdef EN_HOST
        if (hit && blank && !(lm >> ls & 1u)) {  /* a hit the player did not record, and one away from the recorded */
            en_rec_extra++;
            en_rec_away += !(nb >> ls & 1u);
        }
        if (hit && fq_thin >= 0 && st >= fq_thin) {   /* a hit in a THIN: the kick's, the snare's or the clap's, or another lane's */
            en_thin_keep += l == L_KICK || l == L_SNARE || l == L_CLAP;
            en_thin_cut += l != L_KICK && l != L_SNARE && l != L_CLAP;
        }
#endif
        if (hit) {
            sig_step[l] = (uint8_t)(ls & 15);   /* (the signals' clicks take their place by it) */
            drum[l].rn = 0;                     /* a ratchet still coming ends where a new hit lands */
            if (drum[l].wait > 0) {             /* a pushed hit still waiting sounds now, not lost (one slot a lane) */
                drum[l].wait = 0;
                drum_fire(l, drum[l].pend);
            }
            if (drum[l].wait2 > 0) {
                drum[l].wait2 = 0;
                drum_fire(l, drum[l].pend2);
            }
            sig_pl[l] = (uint8_t)(!plan ? 0 : pk ? pk : l == L_KICK ? SPK_KICK : 0);   /* (a drop's or an arrival's kick: a kick) */
            vel *= l == L_HAT || l == L_OHAT ? pa : 1.0f;
            if (dbl == 3) {                     /* a flam: the grace note now, the hit 20 ms on */
                sn_grace = (uint8_t)(l == L_SNARE);
                drum_fire(l, vel * 0.4f);
                drum[l].wait = (int32_t)(0.02f * EN_SR);
                drum[l].pend = vel;
            } else if (dbl) {                   /* a roll: the hit, and its echoes within the step */
                drum_fire(l, vel);
                drum[l].wait = (int32_t)(step_len * (dbl == 2 ? 0.3333f : 0.5f));
                drum[l].pend = vel * 0.7f;
                if (dbl == 2) {
                    drum[l].wait2 = (int32_t)(step_len * 0.6667f);
                    drum[l].pend2 = vel * 0.6f;
                }
            } else if (rat && !dbl) {           /* the step's ratchet */
                drum_ratchet(l, vel, sw + push, rat);
            } else if (chop > 0.0f && !sw && !push && (l == L_SNARE || l == L_KICK || l == L_HAT) && frand() < 0.2f * chop) {
                drum_fire(l, vel);              /* a 32nd roll: the hit, and again half a step on */
                drum[l].wait = (int32_t)(0.5f * step_len);
                drum[l].pend = vel * 0.7f;
            } else {
                drum_hit(l, vel, sw + push);
            }
        }
    }
    if (st == 0 && pr_n && en_playing && !en_frozen)   /* the player's progression: the bar's chord */
        prog_bar();
    else if (st == 0 && par[P_BLANK] && !en_frozen) {   /* the composer off: the home chord until the player records a progression */
        change_pending = drop_tonic = 0;
        if (deg)
            chord_to(0);
    } else if (st == 0 && change_pending && !en_frozen) {   /* chords move on the bar, before the bass, the pad, the lead and the pluck read the chord */
        change_pending = 0;
        chord_change();
        if (!par[P_DD_EVERY] && (par[P_DD_CHANGE] || par[P_DD_MUTATE]) && dd_in < 0)
            dd_in = 2;                          /* drum drift with the chord: a fill next bar, the change after */
    }
    bm_step(st);
    sm_step(st);
    bl_step(st, loose(sw, 4.0f) + (kick_late ? kick_late : late));
    if (pad_stabs() && en_playing && ar_ok(EN_TR_PAD, st) &&   /* the pad's stabs: a rhythm (Comp; Auto: the genre's), the off-beats with more with Evolve; in a breakdown
                                                           * the rhythm alone, softer (0.15.4: none fired there, so an all-stab genre had the pluck alone) */
        (comp_hit(st) || (sec != SEC_BREAK && comp_mask() == 0x4444u && par[P_PAD_COMP] == 0 && (st == 7 || st == 15) && frand() < 0.35f * evolve))) {
        const int32_t w = loose(sw, 8.0f) + late;
        const float pe = (st & 1 ? 0.7f : 1.0f) * (sec == SEC_BREAK ? 0.8f : 1.0f);
        if (stab_wait > 0) {                    /* the last stab is still waiting: it sounds now */
            stab_wait = 0;
            stab_fire(stab_pe);
        }
        if (w > 0) {
            stab_wait = w;
            stab_pe = pe;
        } else {
            stab_fire(pe);
        }
    }
    en_drum_pos = (uint8_t)st;
    if (!(st & 3))
        so_beat();
    drop_hit = 0;
    if (st == 0)
        ax_bar(part);
    if (links_on() && par[P_LK_PERC] && sec == SEC_GROOVE) {
        if (perc_hit)
            acid_step(loose(sw, 6.0f) + late);  /* the links: the perc lane is the acid's clock */
    } else {
        acid_step(loose(sw, 6.0f) + late);
    }
    cm_step(st, sw + late);
    if (st == 0 && CM_SPARSE[sty(PS_PLUCK)].tone_pct)
        tn_bar();                               /* a steady tone may start on the bar line (voices/steady.inc) */
    if (st == 0 && en_playing && !en_frozen && hr_bars()) {   /* the genre's harmonic rhythm: this bar counted; the chord's last bar asks for the change on the next bar line */
        if (hr_left > 0)
            hr_left--;
        if (hr_left == 0 && deg == 0 && step_hash(bars, 16u) * 100.0f < (float)CHT[sty(PS_HARM)].stay)
            hr_left = hr_bars();                /* the home chord holds for another round (its own hash: off the shared random numbers) */
        else if (hr_left == 0)
            change_pending = 1;
        drift_total = (float)hr_bars() * 16.0f * step_len;   /* the way to the next chord, for the screen and the DJ */
        drift_left = (float)(hr_left + 1) * 16.0f * step_len;
    }
    sixteenth++;
    en_bars = sixteenth;
}

