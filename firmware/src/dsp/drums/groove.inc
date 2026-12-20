/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE GROOVE'S VARIATION (DUBPLATE): what keeps a style's drums moving while the piece stays itself. Ghost notes on the hats and the perc, hits
 * dropped now and then (never the downbeat, the snare or the clap), a fill at some phrase ends and now and then elsewhere, a bar on a sibling
 * pattern, and after a drop another of the piece's main patterns. Only in the groove, and not in a fill the player or the DJ asked for. */
static const dk_var_t VAR[] = DK_VAR_TABLE;
STYLE_ROWS(VAR);
/* A number in [0, 1) from a bar (counted from the piece's load: bar_base) and a step, the same each time for a root: for a style's own
 * choices, off the shared random numbers */
static float step_hash(uint32_t bar, uint32_t step)
{
    uint32_t h = (((bar - bar_base) * 17u + step) * 2654435761u) ^ step_salt;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (float)(h >> 8) * (1.0f / 16777216.0f);
}
static int8_t var_alt = -1;                     /* this bar's sibling pattern for the kick, the hats and the perc (-1: the bar's own) */
static uint8_t fig_on;                          /* this phrase plays the four-bar figure: A B A C, B and C the piece's siblings, every lane */
static int fig_sibling(int nth)                 /* the figure's nth sibling (0: the 2nd bar's, 1: the 4th's), skipping the main pattern */
{
    static const uint8_t SIB[3] = {1, 2, 4};
    int i;
    for (i = 0; i < 3; i++)
        if (SIB[i] != pat_now && nth-- == 0)
            return SIB[i];
    return SIB[0];
}
static void var_bar(void)                       /* at the bar line, once the bar's pattern is taken */
{
    const dk_var_t *v = &VAR[sty(PS_MIX)];
    const uint32_t ph = bars & 3u;              /* where in the four-bar phrase (`bars` is this bar's number until the bar block ends) */
    var_alt = -1;
    if (ph == 0u)
        fig_on = (uint8_t)(v->figure && frand() * 100.0f < (float)v->figure);   /* (a style without it draws no number) */
    if (sec != SEC_GROOVE || !en_playing || fill_hold || drop_hit)
        return;
    if (!fill_bar && frand() * 100.0f < (float)(ph == 3u ? v->fill_end : v->fill_any)) {
        fill_bar = 1;                           /* the kick out, or a gesture by the style's weights (THE FILLS; the composer off: on the recording) */
        fill_kind = v->kick_out && step_hash(bars, 16u) * 100.0f < (float)v->kick_out ? FILL_KICK_OUT : 0;
    }
    if (par[P_BLANK])                           /* (the composer off: the pattern as recorded) */
        return;
    if (fig_on) {
        if ((ph & 1u) && !fill_bar)
            var_alt = (int8_t)fig_sibling((int)(ph >> 1));
    } else if ((ph == 1u || ph == 2u) && !fill_bar && frand() * 100.0f < (float)v->swap) {
        static const uint8_t SIB[3] = {1, 2, 4};
        int a = SIB[irand(3)];
        if (a == pat_now)
            a = pat_now == 4 ? 1 : 4;
        var_alt = (int8_t)a;
    }
}
static int var_step(int l, int ls, int st, int hit, float *vel, int blank, uint16_t nb)   /* a lane's hit with the variation on it (the composer off:
                                                                                         * the recorded hits all kept, ghosts only next to them, nb) */
{
    const dk_var_t *v = &VAR[sty(PS_MIX)];
    if (sec != SEC_GROOVE || fill_hold || fill_bar || drop_hit)
        return hit;
    if (hit && blank)
        return 1;
    if (hit) {
        if (l == L_KICK && (v->pair_out >> ls & 1u) && ((bars - 1u) & 1u))
            return 0;                           /* the second bar of each pair: the kick's figure thinned */
        const int pct = l == L_HAT || l == L_OHAT || l == L_PERC ? v->drop : l == L_KICK && st != 0 ? v->drop / 2 : 0;
        return !(pct && frand() * 100.0f < (float)pct);
    }
    if (((l != L_PERC && l != L_HAT ? 0u : blank ? nb : l == L_PERC ? v->gh_perc : v->gh_hat) >> ls & 1u) && frand() * 100.0f < (float)v->ghost) {
        *vel = 0.18f + 0.18f * frand();
        return 1;
    }
    return 0;
}

static uint8_t intro_left;                      /* the intro has just ended: the next downbeat may be the arrival (DK_KICK_ACCENT_TABLE intro) */
static void part_take(int p)                    /* a part of the groove: its tracks out (fx_control), its pattern from the next bar */
{
    const int pat = PART[sty(PS_MIX)][p].pat;
    intro_left = (uint8_t)(part == EN_PART_INTRO && p != EN_PART_INTRO);
    part = (uint8_t)p;
    en_part = part;
    if (pat != DK_KEEP && !par[P_BLANK]) {      /* (the composer off: the pattern the player recorded into) */
        pat_next = pat;
        par[P_PATTERN] = (int16_t)pat;
    }
}

static int move_pick(unsigned mask, int last)    /* one of the moves in the mask, not the last one if there is another */
{
    int n = 0, i, k;
    for (i = 0; i < 8; i++)
        n += (int)(mask >> i & 1u) && (i != last || (mask & ~(1u << i)) == 0u);
    if (!n)
        return 0;
    k = irand(n);
    for (i = 0; i < 8; i++)
        if ((mask >> i & 1u) && (i != last || (mask & ~(1u << i)) == 0u) && k-- == 0)
            return i;
    return 0;
}
static void moves_pick(void)
{
    const int mix = sty(PS_MIX);
    build_move = (uint8_t)move_pick(MOVES[mix][0], build_move);
    drop_move = (uint8_t)move_pick(MOVES[mix][1], drop_move);
    en_build_move = build_move;
    en_drop_move = drop_move;
}

static void section_cmd(int c)                  /* the player's: on the bar */
{
    const int mix = sty(PS_MIX);
    if (c == EN_CMD_BREAK) {
        if (sec == SEC_GROOVE)
            moves_pick();
        sec = SEC_BREAK;
    } else if (c == EN_CMD_BUILD) {
        if (sec != SEC_BUILD) {                 /* from the breakdown, or straight out of the groove */
            if (sec == SEC_GROOVE)
                moves_pick();
            sec = SEC_BUILD;
            sec_n = sec_bars = SECT[mix].build;
        }
    } else if (c >= EN_CMD_INTRO) {             /* a part: out of a breakdown or a build, by way of the drop */
        if (sec != SEC_GROOVE)
            section_cmd(EN_CMD_DROP);
        part_take(c - EN_CMD_INTRO);
    } else if (sec != SEC_GROOVE) {             /* the drop: at once the full groove (the breakdown's swell and the build's dip gone, not eased out), the kick, clap and open hat on the one */
        drops++;                                /* the second drop switches up, as in a dubstep track: B (the banks' answers) half the time, the others now and then */
        if (frand() < ((drops & 1u) ? 0.1f : 0.5f)) {
            part_take(EN_PART_B);
        } else {
            part = EN_PART_A;
            en_part = part;
        }
        sec = SEC_GROOVE;
        brk = 0.0f;
        ar_snap = 1;                            /* every track back in its place on the one */
        if (drop_move == EN_DM_BLOOM) {         /* no impact on the one: the groove grows back in */
            bloom_len = (int32_t)((float)(BLOOM_BARS * 16) * step_len);
            bloom_t = 0;
        } else {
            drop_hit = 1;
            sn_drop = 2;
        }
        if (drop_move == EN_DM_HALF)            /* half time: the drums at half speed for four bars */
            half_left = 4, half_n = 0;
        if ((bars + slow_sh) & 1u)              /* a drop on a slow bar's second half starts a new slow bar (on the bar line, `bars` not yet counting the new bar) */
            slow_sh ^= 1u;
        if (drop_move == EN_DM_NEWBASS && !ar_held(EN_TR_DRONE))   /* (a bass in hand keeps its sound) */
            newbass_take();
        riser_cut = 1;
        drop_tonic = 0;
        if (frand() * 100.0f < (float)VAR[mix].drop_pat && !par[P_BLANK]) {   /* the groove after the drop: now and then another of the piece's main patterns */
            static const uint8_t MAIN_PAT[4] = {0, 1, 2, 4};
            int nb = MAIN_PAT[irand(4)];
            if (nb == pat_next)
                nb = MAIN_PAT[(irand(3) + 1 + (nb == 4 ? 3 : nb)) % 4];
            pat_next = nb;
            par[P_PATTERN] = (int16_t)nb;
        }
        if (deg != 0 && nsteps > 1 && frand() < 0.7f) {   /* the drop lands at home, mostly */
            drop_tonic = 1;
            change_pending = 1;
        } else if (frand() < 0.4f + 0.5f * evolve) {
            change_pending = 1;
        }
    }
}

static int kick_note(void) { return 28 + (par[P_ROOT] + 8) % 12; }   /* E1 .. Eb2, on the piece's root */

static const dk_kacc_t KACC[] = DK_KICK_ACCENT_TABLE;
STYLE_ROWS(KACC);
static const dk_late_t LATE[] = DK_LATE_TABLE;
STYLE_ROWS(LATE);

/* The beat's lateness (samples): the style's kick lateness, which the bass, the lead, the pluck and the pad's stabs share. */
static int32_t beat_late(void) { return (int32_t)((float)LATE[sty(PS_BEAT)].kick * (0.001f * EN_SR)); }

/* The style's feel: how late (samples) lane l's hit lands. Each lane sits at its own fixed place against the beat, the same every hit and
 * every bar, so the drums repeat one feel (the swing and Humanize add theirs on top); the clap takes the snare's place, the open hat the
 * closed hat's. The kick adds kick_accent.loose_ms of its own, each hit a different amount, off the shared random numbers. */
/* A ghost snare's lateness (samples): each its own amount, from 40 % of the style's ghost lateness up to all of it (a style without
 * one draws no number) */
static int32_t ghost_late(void)
{
    const float g = (float)LATE[sty(PS_BEAT)].ghost;
    return g > 0.0f ? (int32_t)(g * (0.4f + 0.6f * frand()) * (0.001f * EN_SR)) : 0;
}

static int32_t lane_late(int l, int st)
{
    const int beat = sty(PS_BEAT);
    const dk_late_t *lt = &LATE[beat];
    const int key = l == L_CLAP ? L_SNARE : l == L_OHAT ? L_HAT : l;
    if (key == L_KICK)
        return (int32_t)(((float)lt->kick + step_hash(bars, (uint32_t)st) * (float)KACC[beat].loose) * (0.001f * EN_SR));
    return (int32_t)((float)(key == L_SNARE ? lt->snare : key == L_HAT ? lt->hat : key == L_PERC ? lt->perc : 0) * (0.001f * EN_SR));
}

/* A written kick's velocity by its place: the bar's downbeat hardest, then the beats, the off-beat eighths, the sixteenths softest; the
 * second bar of each pair softer by the style (a strong bar, then a weak one). Called in the step, after the bar line has counted the bar. */
static float kick_place_vel(int st)
{
    static const float PLACE[4] = {0.82f, 0.58f, 0.7f, 0.58f};   /* a beat, the "e", the "and", the "a" */
    const float v = st == 0 ? 1.0f : PLACE[st & 3];
    return (bars - 1u) & 1u ? (float)KACC[sty(PS_BEAT)].pair / 100.0f * v : v;
}
