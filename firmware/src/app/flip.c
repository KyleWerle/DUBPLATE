/* SPDX-License-Identifier: GPL-3.0-only */
/* FLIP (F#5) and the dice: a flip pooled for the next bar, the rolling window that refills the drums' slots. Part of the unity build: ui.c includes it. */
/* FLIP (F#5): each tap pools a flip for the next bar, up to FLIP_POOL; on the bar they all land, each a mix by chance of the change routine's wild changes
 * (sounds, kits, knobs, layers) and sequence moves, one on top of the last, so the music always goes somewhere new. During a mix a tap brings the
 * next wave of the incoming piece instead, until every wave is over or on its way */
#define FLIP_POOL 3
static void dice_roll(void)
{
    static const char *const Q[FLIP_POOL + 1] = {"", "NEXT BAR", "X2 NEXT BAR", "X3 NEXT BAR"};
    if (!en_playing) {                           /* (any section: a breakdown or a build flips too) */
        say("FLIP", "PLAY FIRST");
        return;
    }
    if (mx_flip())
        return;
    if (!sess_root) {                            /* (with a root the tap's tick is in the stir, and the flips climb as they land) */
        if (!ui.w_rng)
            ui.w_rng = plat_ms() * 2654435761u + 1u;
        ui.w_rng ^= plat_ms();
    }
    ui.w_dice = 1;
    if (ui.flip_taps < FLIP_POOL)
        ui.flip_taps++;
    say("FLIP", Q[ui.flip_taps]);
}
#define FLIP_GROOVE_PCT 50                       /* the chance a landing tap rolls pattern 1's top (the auto-DJ rolls it every round) */
static void flip_apply(void)                     /* the bar after FLIP: the pooled flips land */
{
    const uint8_t sa = ui.w_amt, sk = ui.w_kits, sv = ui.w_voices, sn = ui.w_knobs, sl = ui.w_layers;
    int t, i;
    flip_n = 0;
    if (sess_root)
        ui.w_rng = climb(EN_SD_FLIP);
    ui.w_amt = 2, ui.w_kits = ui.w_voices = ui.w_knobs = ui.w_layers = 1;
    flip_rec = 1;
    for (t = 0; t < ui.flip_taps; t++) {
        const int nseq = (int)(w_rnd() >> 8) % 3, nsnd = 1 + (int)(w_rnd() >> 8) % (nseq ? 2 : 3);
        if (roll_free(0) && en_mix64(w_rnd(), 0x47524F4Fu) % 100u < FLIP_GROOVE_PCT) {   /* a move of its own, so the sequence moves keep
                                                                               * their odds; first, so the card has its row before the sounds fill it.
                                                                               * (Hashed: the stream's third draw after a climb runs high.) */
            groove_roll();
            flip_note("GROOVE", "NEW TOP");
        }
        for (i = 0; i < nsnd; i++)
            wander_fire();
        for (i = 0; i < nseq; i++)
            flip_seq_move((int)(w_rnd() >> 8) % 14);
    }
    flip_rec = 0;
    ui.flip_taps = 0;
    ui.w_amt = sa, ui.w_kits = sk, ui.w_voices = sv, ui.w_knobs = sn, ui.w_layers = sl;
    if (en_sec != EN_SEC_GROOVE)
        en_moves_reroll();                       /* in a breakdown or a build: another build and drop too */
    say("FLIP", "FLIPPED");
    flip_until = plat_ms() + 2000u;
    flip_side ^= 1u;
}
static int dice_key(uint32_t btn)                /* F#5 rolls the dice, except where the keys are notes or SEL or GLO holds them */
{
    return !(btn >> B_SEL & 1u) && !(btn >> B_GLO & 1u) && ui.view != V_SEQ && ui.view != V_JAM;
}
static void wander_tick(void)                    /* each frame: a NEW BASS drop, and the knobs FLIP and CHANGE sent gliding to where they are going */
{
    const uint32_t now = plat_ms();
    int i;
    if (en_newbass) {                            /* NEW BASS: the drop took another bass; it stays on the piece as a FLIP's sound does, off the stored one */
        const int v = en_newbass - 1;
        en_newbass = 0;
        if (!W_LIVE) {
            wander_state_clear(15);
            ui.w_dice = 1;
        }
        ui.w_ovr[5] = (int16_t)(v == proj.par[P_DR_INST] ? -1 : v);
        say("NEW BASS", EN_DRONE_SOUND[v]);
        if (sess_root)                           /* a climb: the next NEW BASS draws from it */
            en_seed_lane(EN_SEED_NEWBASS, climb(EN_SD_NEWBASS));
    }
    if (!ui.w_rng)
        ui.w_rng = root_seed(EN_SD_WANDER, now * 2654435761u + 1u);
    if (!W_LIVE || !en_playing || now - ui.w_t < 220u)
        return;
    ui.w_t = now;
    for (i = 0; i < NWK; i++)
        if (ui.w_off[i] != ui.w_tgt[i] && w_free(i) && (i != WK_TEMPO || (now >> 8 & 3u) == 0)) {   /* (the tempo creeps at a quarter of the pace; a part in hand holds still) */
            const int d = ui.w_tgt[i] - ui.w_off[i], stp = (ui.w_fast >> i & 1u) && (d > 1 || d < -1) ? 2 : 1;   /* (FLIP's: two steps a tick; CHANGE's drift one) */
            ui.w_off[i] = (int8_t)(ui.w_off[i] + (d > 0 ? stp : -stp));
            wander_send(W_KNOB[i]);
        }
}
static int mood_keeps_off(int p)                 /* a level MOOD leaves at 0: a pluck, drums, a hat or perc lane set to nothing stays nothing */
{
    return p == P_CM_LVL || p == P_PULSE || p == P_LANE_LVL(3) || p == P_LANE_LVL(4) || p == P_LANE_LVL(5);
}
static int mood_move(int p, int v)               /* v moved by the mood: its share of the distance from 50, kept in range (MOOD's list, and the style's own row) */
{
    const en_param_t *pi;
    int i, d, sd;
    if (ui.mood == 50 || (v == 0 && mood_keeps_off(p)))
        return v;
    for (i = 0; i < NMOOD && MOOD[i].p != p; i++)
        ;
    d = i < NMOOD ? MOOD[i].d : 0;
    if (en_style_mood(proj.genre, &sd) == p)
        d += sd;
    else if (i == NMOOD)
        return v;
    pi = en_param_info(p);
    v += d * (ui.mood - 50) / 50;
    return v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
}
static int mood_val(int p, int v)
{
    v = wander_val(p, v);
    if (p == P_TEMPO && ui.dj_toff) {            /* the auto-DJ's ramp, on top (SAVE stores the tempo without it) */
        const en_param_t *pi = en_param_info(p);
        v += ui.dj_toff;
        return v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
    }
    return mood_move(p, v);
}
/* CHANGE's effects, by the amount they first come at (below 40, 40 to 74, 75 up): the washes and sweeps; then gates, filters and
 * repeats; then the stops, scratches and scatters. Each fits some sections. Held with the same bit the keys use. */
static const struct {
    uint8_t fx, lvl, sec, len;                   /* the effect; the amount it first appears at; the sections it fits (1 groove, 2 breakdown, 4 build); the longest it stays (0 a beat .. 3 two bars) */
} AFX[] = {
    {FX_PHASER, 0, 3, 3}, {FX_FLANGER, 0, 3, 3}, {FX_TAPE, 0, 7, 3}, {FX_WAH, 0, 1, 3}, {FX_TALK, 0, 1, 3}, {FX_SWEEP, 0, 5, 3}, {FX_THROW, 0, 3, 0},
    {FX_RVSWELL, 0, 2, 3}, {FX_RISER, 0, 4, 3}, {FX_FILL, 0, 5, 0},
    {FX_GATE8, 1, 1, 2}, {FX_GATE16, 1, 1, 2}, {FX_PUMP, 1, 1, 3}, {FX_LP, 1, 3, 2}, {FX_HP, 1, 5, 2}, {FX_RING, 1, 1, 1}, {FX_RPT8, 1, 1, 0},
    {FX_RPT16, 1, 1, 0}, {FX_ROLL, 1, 4, 2}, {FX_FREEZE, 1, 3, 1}, {FX_HATROLL, 1, 1, 1},
    {FX_SCATTER, 2, 1, 1}, {FX_REV, 2, 1, 0}, {FX_STOP, 2, 1, 0}, {FX_BRAKE, 2, 3, 0}, {FX_SPIN, 2, 1, 0}, {FX_HALF, 2, 1, 2}, {FX_SCRATCH, 2, 1, 1},
    {FX_DBLKICK, 2, 1, 1}, {FX_SNROLL, 2, 4, 1}};
static void autofx_tick(void)                   /* CHANGE's effect on a turn: off at its end, with the FX menu open, or stopped (and while the player holds an effect: input) */
{
    if (ui.af_mask && (!en_playing || ui.fx_menu || (int32_t)(en_bars - ui.af_end) >= 0))
        ui.af_mask = 0;
}
/* THE ROLLING WINDOW: when the drums leave a slot, the slot is filled anew (en_pat_roll), by the piece's generated share. Pattern 1 (slot 0,
 * the core groove) is never refilled: with the auto-DJ on, each round's groove rolls its top (groove_roll), and FLIP now and then does. Not a
 * slot edited in the sequencer (proj.kept), not a slot a lane still plays from, not recorded drums, not with the composer off. SAVE stores the
 * slots as they play, refills and rolls too, and the climb mark lights for them; a new piece puts the own ones back (ui.roll_own). */
static void roll_restore(void)                   /* the own patterns back, the window empty */
{
    int p, l;
    for (p = 0; p < EN_NPAT; p++)
        if (ui.rolled >> p & 1u)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[p][l] = ui.roll_own[p][l];
    ui.rolled = 0;
    ui.roll_fresh = 1;
    ui.roll_n = 0;
}
static void roll_keep(int p)                     /* slot p edited in the sequencer: its own now, never refilled */
{
    ui.rolled &= (uint8_t)~(1u << p);
    proj.kept |= (uint8_t)(1u << p);
}
static int roll_free(int p)                      /* slot p may be filled anew: playing, the composer on, the drums not recorded, the slot not kept, no mix (the new piece lands with its own) */
{
    int l;
    if (!en_playing || mixing() || drums_recorded() || composer_off() || (proj.kept >> p & 1u))
        return 0;
    for (l = 0; l < EN_NLANE; l++)
        if (wander_val(P_LSRC + l, proj.par[P_LSRC + l]) == p + 1)
            return 0;                            /* (a lane plays from it) */
    return 1;
}
static uint32_t roll_open(int p)                 /* slot p about to be filled anew: its own pattern kept once; the next seed of the piece's stream */
{
    int l;
    if (!(ui.rolled >> p & 1u)) {
        for (l = 0; l < EN_NLANE; l++)
            ui.roll_own[p][l] = en_pats[p][l];
        ui.rolled |= (uint8_t)(1u << p);
    }
    return (uint32_t)en_mix64(en_mix64(sess_root, (uint64_t)(proj.genre * NPIECES + proj.piece)), ui.roll_n++);
}
static void roll_tick(void)                      /* each frame: a slot the drums just left, filled anew */
{
    static uint8_t seen = 0xFF;
    const int now = en_pat_now % EN_NPAT, was = seen;
    uint16_t out[EN_NLANE];
    int l;
    if (now == was)
        return;
    seen = (uint8_t)now;
    if (was <= 0 || was >= EN_NPAT || was == en_pat_next || !roll_free(was))
        return;
    en_pat_roll(proj.genre, was, wander_val(P_DR_GEN, proj.par[P_DR_GEN]), roll_open(was), out);
    for (l = 0; l < EN_NLANE; l++)
        en_pats[was][l] = out[l];
}
static void groove_roll(void)                    /* pattern 1's top (hats, open hat, perc) drawn anew; its spine (kick, snare, clap) stays */
{
    uint16_t out[EN_NLANE];
    const uint32_t seed = roll_open(0);
    int l;
    ui.roll_fresh = 0;
    for (l = 0; l < EN_NLANE; l++)
        out[l] = en_pats[0][l];
    en_pat_top(proj.genre, wander_val(P_DR_GEN, proj.par[P_DR_GEN]), seed, out);
    for (l = 3; l < EN_NLANE; l++)
        en_pats[0][l] = out[l];
}
static void blank_drums(void)                    /* a first drum take with the composer off: every slot empty, so the take's hits are the only ones */
{
    int p, l;
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            en_pats[p][l] = 0;
    ui.rolled = 0;
}
/* CHANGE's rolls put back */
static void dv_restore(void)
{
    int k;
    for (k = 0; k < ui.dv_n; k++)
        en_mod[ui.dv_lane[k] % EN_NLANE][ui.dv_step[k] & 15] = ui.dv_orig[k];
    ui.dv_n = 0;
}
