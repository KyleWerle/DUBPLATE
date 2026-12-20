/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE ARRANGEMENT BY DENSITY: the composer and the auto-DJ take a track out and bring it back by how many of its steps play, never by a mute.
 * Each track has a stage: every step, the quarters alone, or none. A track leaving takes two bars (the quarters, then none) and comes back
 * the same way; its notes keep their tails, and at none the pad's chord and the drone let go. What takes a track out: the groove's part (its
 * out list), CHANGE's sit-out, a dub breakdown's bass, and a build's move, which thins its tracks over the build's bars. The drop and Play
 * put every track where it belongs at once. The player's own mutes and held effects, DROPOUT and TAPESTOP stay mutes.
 *
 * IN HAND: a part the player plays from the keys (a drum lane, for the drums) is in hand until a phrase after its last note. From the next bar
 * line the composer's own line for it rests (a drum lane alone steps aside: finger the snare and the composer's snare yields), and the
 * automation leaves it be: the breakdown does not close a bass in hand, NEW BASS does not swap it, SUB OUT does not take its sub; the UI's
 * FLIP, CHANGE and auto-DJ read en_hand and leave its sound, its knobs and its presence. When the hand lets go, the line comes back by its
 * stages. A part a take writes into is in hand while the take does and a phrase after (en_take). A part whose
 * line is the player's recording (a frozen lead or pluck, recorded drums) plays it on while in hand: only the automation keeps off.
 *
 * THE COMPOSER OFF (P_BLANK): a track with no line of the player's (ar_owned, and the pad once a progression is recorded) is out, so the
 * piece plays what was recorded alone; the arrangement moves the recorded tracks as it moves the composer's. A track the player has in
 * hand plays every step at once (there is nothing of the composer's to fade from). */
enum { AR_OUT, AR_QUARTERS, AR_ALL };
static const uint8_t AR_CUT[3] = {0, 4, 16};
static const uint8_t STEP_PLACE[16] = {0, 8, 4, 9, 2, 10, 6, 11, 1, 12, 5, 13, 3, 14, 7, 15};   /* each step's place, most important first */
static uint8_t ar_stage[EN_NTRACK] = {AR_ALL, AR_ALL, AR_ALL, AR_ALL, AR_ALL, AR_ALL, AR_ALL, AR_ALL};
static uint8_t ar_sit;                          /* the tracks CHANGE sat out (en_sitout) */
static uint8_t ar_mix_in;                       /* a mix: the tracks the incoming piece plays now, which its part's out list leaves in (en_mix_in) */
static uint8_t ar_snap = 1;                     /* the next bar puts every track in its place at once (Play, the drop) */
static uint8_t ar_build_bars;                   /* the build's length, for its thinning */
#define HAND_BARS 4                             /* a part stays in hand for a phrase after its last note */
static uint32_t hand_at[EN_NTRACK], hand_lane_at[EN_NLANE];   /* the bar of a part's (a drum lane's) last note from the keys, plus 1 (0: none) */
static uint8_t ar_hand, ar_hand_lanes;          /* in hand now (the UI's en_hand), and the drum lanes yielding from the bar line */
static uint8_t ar_take, ar_owned;               /* the parts a take writes into, and those whose line is the player's recording (en_take) */
volatile uint8_t en_hand, en_hand_lanes;

EN_INL int ar_ok(int t, int st) { return STEP_PLACE[st & 15] < AR_CUT[ar_stage[t]]; }
EN_INL int ar_in(int t) { return ar_stage[t] != AR_OUT; }
EN_INL int ar_held(int t) { return ar_hand >> t & 1u; }
static int ar_track(int l) { return l == L_KICK ? EN_TR_KICK : l == L_SNARE || l == L_CLAP ? EN_TR_SNARE : l == L_PERC ? EN_TR_PERC : EN_TR_HATS; }
static int ar_lane_ok(int l, int st) { return ar_ok(ar_track(l), st) && !(ar_hand_lanes >> l & 1u); }
static uint32_t ar_quiet(void)                  /* (a part in hand is the player's, not quiet) */
{
    uint32_t q = 0;
    int t;
    for (t = 0; t < EN_NTRACK; t++)
        q |= (uint32_t)(!ar_in(t) && !ar_held(t)) << t;
    return q;
}
static void ar_drop(int t)                      /* the composer off and the player's line cleared: track t out now, not in hand (nothing of the composer's plays until the bar line) */
{
    ar_stage[t] = AR_OUT;
    hand_at[t] = 0;
    ar_hand &= (uint8_t)~(1u << t);
    en_hand = ar_hand;
}
static void ar_played(int t, int lane)          /* a note from the keys: track t (and drum lane, or -1) in hand now */
{
    hand_at[t] = bars + 1u;
    ar_hand |= (uint8_t)(1u << t);
    if (lane >= 0)
        hand_lane_at[lane] = bars + 1u;
    en_hand = ar_hand;
}
static void ar_reset(void)                      /* every track in, none in hand, nothing sat out */
{
    int t;
    for (t = 0; t < EN_NTRACK; t++)
        ar_stage[t] = AR_ALL, hand_at[t] = 0;
    for (t = 0; t < EN_NLANE; t++)
        hand_lane_at[t] = 0;
    ar_sit = ar_hand = ar_hand_lanes = ar_build_bars = ar_take = ar_owned = 0;
    ar_snap = 1;
    en_hand = en_hand_lanes = 0;
}
static int hand_on(uint32_t at) { return at && bars + 1u - at <= HAND_BARS; }
static void ar_hand_bar(void)                   /* at the bar line: who is still in hand, and which drum lanes yield (a recorded drum line never does) */
{
    int t;
    ar_hand = ar_take;
    ar_hand_lanes = 0;
    for (t = 0; t < EN_NTRACK; t++)
        ar_hand |= (uint8_t)(hand_on(hand_at[t]) << t);
    for (t = 0; t < EN_NLANE; t++)
        ar_hand_lanes |= (uint8_t)((hand_on(hand_lane_at[t]) && !(ar_owned >> ar_track(t) & 1u)) << t);
    en_hand = ar_hand;
    en_hand_lanes = ar_hand_lanes;
}
static void ar_take_set(uint8_t take, uint8_t owned)   /* en_take: a part the take leaves stays in hand a phrase from here */
{
    const uint8_t left = (uint8_t)(ar_take & ~take);
    int t;
    for (t = 0; t < EN_NTRACK; t++)
        if (left >> t & 1u)
            hand_at[t] = bars + 1u;
    ar_take = take;
    ar_owned = owned;
    ar_hand |= take;
    en_hand = ar_hand;
}

/* At each bar line, after the section and the part are taken. A build's move: SUBOUT and STRIP thin their tracks over the build, CLOSE the hats
 * and the perc; CALL's bar of silence and CLOSE's last bar (the pad alone) are out at once, and CALL's last bar brings the snare and the mids
 * straight back in. */
static void ar_bar(void)
{
    uint32_t out = ar_sit, thin = 0, now_out = 0, now_in = 0;
    const uint32_t mine = ar_owned | (pr_n ? DK_T_PAD : 0u);   /* the tracks playing the player's line (the composer off) */
    const int blank = par[P_BLANK] != 0, mix = sty(PS_MIX);
    int t;
    ar_hand_bar();
    if (sec == SEC_GROOVE)
        out |= PART[mix][part].out & ~(uint32_t)ar_mix_in;
    else if (SECT[mix].dub || (sec == SEC_BREAK && SECT[mix].bass != DK_BD_HELD))
        out |= DK_T_BASS;                       /* a dub breakdown and its build, or a style's breakdown without its bass: the bass out, back on the drop */
    if (sec != SEC_BUILD)
        ar_build_bars = 0;
    else if (!ar_build_bars)
        ar_build_bars = (uint8_t)(sec_bars > 0 ? sec_bars : 1);
    if (sec == SEC_BUILD) {
        if (build_move == EN_BM_SUBOUT)
            thin = DK_T_BASS;
        else if (build_move == EN_BM_STRIP)
            thin = DK_T_KICK | DK_T_BASS;
        else if (build_move == EN_BM_CALL && sec_bars == 2)
            now_out = 0xFFu;
        else if (build_move == EN_BM_CALL && sec_bars == 1)
            now_out = DK_T_KICK | DK_T_HATS | DK_T_PERC | DK_T_BASS, now_in = 0xFFu & ~now_out;
        else if (build_move == EN_BM_CLOSE)
            thin = DK_T_HATS | DK_T_PERC, now_out = sec_bars == 1 ? 0xFFu & ~(uint32_t)DK_T_PAD : 0u;
    }
    for (t = 0; t < EN_NTRACK; t++) {
        const int want = (out | thin | now_out) >> t & 1u ? AR_OUT : AR_ALL;
        int s = ar_stage[t];
        if (blank && !(mine >> t & 1u))
            s = AR_OUT;
        else if (blank && ar_held(t))
            s = AR_ALL;
        else if (ar_held(t))                       /* the composer's line yields to the player's (the drums by lane: ar_lane_ok); a recorded line plays on, and no move thins it */
            s = t >= EN_TR_DRONE && !(ar_owned >> t & 1u) ? AR_OUT : s < AR_ALL ? s + 1 : AR_ALL;
        else if (now_out >> t & 1u)
            s = AR_OUT;
        else if (now_in >> t & 1u || ar_snap)
            s = want;
        else if (thin >> t & 1u && !(out >> t & 1u)) {   /* the build's thinning: a little thinner each bar, none by its last */
            const int by_bar = AR_ALL * (sec_bars - 1) / ar_build_bars;
            s = by_bar < s ? by_bar : s;
        } else if (s < want)
            s++;
        else if (s > want)
            s--;
        ar_stage[t] = (uint8_t)s;
    }
    ar_snap = 0;
}
