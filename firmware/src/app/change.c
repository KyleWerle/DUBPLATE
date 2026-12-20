/* SPDX-License-Identifier: GPL-3.0-only */
/* CHANGE (PERFORM's third knob, the piece's Evolve): a new section or a new part of the groove on every turn. Part of the unity build: ui.c includes it. */
/* CHANGE (PERFORM's third knob, the piece's Evolve): on every turn, a new section or a new part of the groove, made by the
 * auto-DJ or by SAVE, FLIP's kind of changes, as many as the amount says: none at 0, one now and then at 25, one at 50, one
 * or two at 75, two at 100, and one more on a big turn (into the groove from a breakdown or a build). The CHANGE page says
 * what it may touch. A frozen part is the player's alone. What sat out or rolled comes back at the next turn. */
static void dv_swap(void)                        /* the rolled steps and what they were, swapped: twice is as before */
{
    int k;
    for (k = 0; k < ui.dv_n; k++) {
        volatile uint8_t *m = &en_mod[ui.dv_lane[k] % EN_NLANE][ui.dv_step[k] & 15];
        const uint8_t t = *m;
        *m = ui.dv_orig[k];
        ui.dv_orig[k] = t;
    }
}
static int store_val(int p)                      /* parameter p as SAVE stores it: as heard, FLIP's and CHANGE's moves and the mood's the piece's own */
{
    int s;
    if (p == P_PATTERN && ui.pat_rev)            /* a pattern key held: the pattern it goes back to */
        return ui.pat_rev - 1;
    if (p == P_ROOT)                             /* the auto-DJ's root walk (the drop's key change is the drop's alone) */
        return (proj.par[p] + ui.dj_walk) % 12;
    for (s = 0; s < NWQ; s++)
        if (W_SEQ[s] == p && (ui.ch_seqm >> s & 1u))   /* CHANGE holds it for this part: what it goes back to */
            return ui.ch_seqv[s] >= 0 ? ui.ch_seqv[s] : proj.par[p];
    return mood_move(p, wander_val(p, proj.par[p]));
}
static int climb_far(void)                       /* the piece as SAVE would store it (piece_store), against the piece as stored */
{
    slot_t now;
    int p, l, k;
    for (p = 0; p < P_NPARAMS; p++)
        now.par[p] = (int16_t)store_val(p);
    now.pool = proj.pool;
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            now.pats[p][l] = en_pats[p][l];      /* (the refills and rolls as they play) */
    for (l = 0; l < EN_NLANE; l++)
        for (p = 0; p < 16; p++)
            now.mod[l][p] = en_mod[l][p];
    for (k = 0; k < ui.dv_n; k++)                /* (without CHANGE's rolls, as SAVE stores it) */
        now.mod[ui.dv_lane[k] % EN_NLANE][ui.dv_step[k] & 15] = ui.dv_orig[k];
    memset(now.acl, 0, sizeof now.acl);
    memset(now.cml, 0, sizeof now.cml);
    memset(now.cmt, 0, sizeof now.cmt);
    memcpy(now.chl, proj.chl, sizeof now.chl);
    memcpy(now.bll, proj.bll, sizeof now.bll);
    if (proj.par[P_AC_LOCK])
        en_acid_pack(now.acl);
    if (proj.par[P_CM_LOCK]) {
        en_pluck_pack(now.cml);
        en_pluck_pack_tail(now.cmt);
    }
    now.recd = proj.recd;
    now.bft = proj.bft;
    now.sub_flat = proj.sub_flat;
    now.blf = 0;
    return project_far(&now, ui.lines_moved);
}
static void climb_tick(void)                     /* the climb mark, a few times a second */
{
    if (ui.frame % 4u == 0u)
        ui.far = (uint8_t)climb_far();
}
static void change_rolls(void)                   /* a few hits of the groove get a ratchet, a flam or a swell for this part */
{
    const int want = 1 + (int)(w_rnd() >> 8) % 3, pat = en_pat_now % EN_NPAT;
    int tries;
    for (tries = 0; tries < 24 && ui.dv_n < want; tries++) {
        const uint32_t r32 = w_rnd();
        const int lane = 1 + (int)((r32 >> 4) % 5u), step = (int)((r32 >> 12) & 15u);
        int r = (int)((r32 >> 18) % 4u);
        if (!(en_pats[pat][lane] >> step & 1u) || en_mod[lane][step])
            continue;
        if (lane == 3 || lane == 4)
            r = r == 3 ? 4 : 1 + r % 3;          /* hats: x2, x3, x4 (now and then x6) */
        else if (lane == 1 || lane == 2)
            r = r == 0 ? 5 : r == 1 ? 6 : r == 2 ? 1 : 7;   /* snare and clap: a flam, swells, x2 */
        else
            r = r == 0 ? 5 : r == 1 ? 1 : r == 2 ? 2 : 6;   /* perc */
        ui.dv_lane[ui.dv_n] = (uint8_t)lane;
        ui.dv_step[ui.dv_n] = (uint8_t)step;
        ui.dv_orig[ui.dv_n++] = en_mod[lane][step];
        en_mod[lane][step] = (uint8_t)r;
    }
}
static int change_amt(void)                      /* CHANGE's amount as heard: the piece's Evolve, moved by the mood and the auto-DJ's arc (0 stays 0) */
{
    const int v = mood_val(P_EVOLVE, proj.par[P_EVOLVE]), e = v + (ui.dj_on ? ui.dj_eoff : 0);
    return v <= 0 ? 0 : e < 0 ? 0 : e > 100 ? 100 : e;
}
/* CHANGE moves knobs on: each turn a few knobs take a step on the way each is drifting, so the sound keeps evolving over a long run;
 * a knob bounces back at its range's ends and now and then turns round by itself. Its amount sets how often, how many and how far: at
 * 25 one knob every other turn, at 50 one or two a turn, at 75 one to three, at 100 three; a step is 11 % of the range at 25, 20 % at 100. */
static void change_knobs(int amt, int big)
{
    const int span_pct = 8 + amt / 8;
    int n, j;
    if ((int)(w_rnd() >> 8) % 100 >= amt * 2)
        return;
    n = 1 + ((int)(w_rnd() >> 8) % 100 < amt) + (amt > 50 && (int)(w_rnd() >> 8) % 100 < (amt - 50) * 2) + (big ? 1 : 0);
    for (j = 0; j < (n > 3 ? 3 : n); j++) {
        const int i = (int)(w_rnd() >> 8) % NWR, base = proj.par[W_KNOB[i]];
        int lo, hi, span, step, v;
        if (!w_free(i) || !w_range(i, base, &lo, &hi))
            continue;
        span = (hi - lo) * span_pct / 100;
        step = 1 + (span > 1 ? (int)(w_rnd() >> 8) % span : 0);
        if ((int)(w_rnd() >> 8) % 5 == 0)
            ui.w_down ^= 1ull << i;              /* (now and then it turns round) */
        v = base + ui.w_tgt[i] + ((ui.w_down >> i & 1u) ? -step : step);
        if (v < lo || v > hi)
            ui.w_down ^= 1ull << i;              /* (at an end it bounces back) */
        ui.w_tgt[i] = (int8_t)(w_bounce(v, lo, hi) - base);
        ui.w_fast &= ~(1ull << i);
    }
}
static void change_fx(int big)                   /* an effect over the part's first bars, one that fits the section */
{
    static const uint8_t LEN16[4] = {4, 8, 16, 32};
    uint8_t cand[40];
    const int amt = change_amt(), lvl = amt < 40 ? 0 : amt < 75 ? 1 : 2;
    int n = 0, i, pick, len;
    if (ui.fx_hand || ui.fx_menu)                /* the player's effects first: none over a held one, nor while the FX menu is open */
        return;
    for (i = 0; i < (int)(sizeof AFX / sizeof AFX[0]); i++)
        if (AFX[i].lvl <= lvl && (AFX[i].sec >> en_sec & 1u) && AFX[i].fx != ui.af_last)
            cand[n++] = (uint8_t)i;
    if (!n)
        return;
    pick = cand[(int)(w_rnd() >> 8) % n];
    len = big ? 2 + (int)(w_rnd() >> 9 & 1u) : (int)(w_rnd() >> 9 & 1u);   /* (a big turn: a bar or two; else a beat or half a bar) */
    if (len > AFX[pick].len)
        len = AFX[pick].len;
    ui.af_last = AFX[pick].fx;
    ui.af_mask = FXB(AFX[pick].fx);
    ui.af_end = en_bars + LEN16[len];
    say("CHANGE", EN_FX_NAME[AFX[pick].fx]);
}
static void change_one(void)                     /* one change, of a kind the CHANGE page allows */
{
    int kinds[4], n = 0, k;
    if (ui.ch_snd & 1)
        kinds[n++] = 0;
    kinds[n++] = 1;                              /* a line: always */
    if (ui.ch_drum)
        kinds[n++] = 2;
    if (ui.ch_parts && !composer_off())          /* (the composer off: no part sits out but by the arrangement) */
        kinds[n++] = 3;
    k = kinds[(int)(w_rnd() >> 8) % n];
    ui.w_amt = 0, ui.w_knobs = 0;
    ui.w_kits = ui.w_voices = (uint8_t)(k == 0);
    ui.w_layers = (uint8_t)(k == 3);
    ui.ch_now = 1;
    if (k == 0 || k == 3) {
        wander_fire();
    } else if (k == 1) {                         /* the bass, the acid, the pluck or the chords; the lead's answer or length, the pluck's character */
        const int m = 3 + (int)(w_rnd() >> 8) % 9;
        flip_seq_move(m < 10 ? m : m + 1);
    } else {                                     /* another of the piece's drum patterns, or a kin piece's; or a lane */
        const int m = (int)(w_rnd() >> 8) % 4;
        flip_seq_move(m < 3 ? m : 10);
        if (ui.ch_drum == 2 && !drums_recorded())
            change_rolls();
    }
    ui.ch_now = 0;
}
#define CHANGE_MOST 3
static int change_count(int amt, int big)        /* how many changes a turn makes: amount 0..100 is 0..2 on average, one more on a big turn */
{
    const int whole = amt * 2 / 100, chance = amt * 2 % 100;
    const int n = whole + ((int)(w_rnd() >> 8) % 100 < chance) + (big ? 1 : 0);
    return n > CHANGE_MOST ? CHANGE_MOST : n;
}
static void change_turn(int big)
{
    const int amt = change_amt();
    int n, i;
    dv_restore();                                /* what rolled, the lanes held and what sat out last part comes back */
    change_seq_restore();
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    if (amt <= 0)
        return;
    if (sess_root)
        ui.w_rng = climb(EN_SD_CHANGE);
    n = change_count(amt, big);
    if ((n || (ui.ch_snd & 2)) && !W_LIVE) {
        wander_state_clear(15);
        ui.w_dice = 1;
    }
    for (i = 0; i < n; i++)
        change_one();
    if (ui.ch_snd & 2)
        change_knobs(amt, big);
    if ((ui.ch_fx == 2 || (ui.ch_fx == 1 && amt >= 75)) && (big || (int)(w_rnd() >> 8) % 100 < amt))
        change_fx(big);
}
static void wander_bar(void)                     /* a new bar (while playing): FLIP's pooled taps; a turn, CHANGE */
{
    const uint8_t sec = (uint8_t)en_sec, part = (uint8_t)en_part;
    if (ui.flip_taps)
        flip_apply();
    if (sec == ui.ch_sec && part == ui.ch_part)
        return;
    {
        const int big = sec == EN_SEC_GROOVE && ui.ch_sec != EN_SEC_GROOVE, first = ui.ch_part == EN_PART_INTRO;   /* (out of the intro: the piece starts as itself) */
        ui.ch_sec = sec;
        ui.ch_part = part;
        if (en_intro_k >= 1.0f && !en_open_left && !ui.piece_q && !first && !mixing())   /* (a mix is the change: both pieces play as they are) */
            change_turn(big);
    }
}
static void mood_apply(void)
{
    int i, sd;
    const int sp = en_style_mood(proj.genre, &sd);   /* (the style's own row: copy.mood) */
    for (i = 0; i < NMOOD; i++)
        en_set(MOOD[i].p, mood_val(MOOD[i].p, proj.par[MOOD[i].p]));
    if (sp >= 0)
        en_set(sp, mood_val(sp, proj.par[sp]));
}


/* the FX edit pages' values: a setting, or the gate's pattern / targets (a name), kept here and sent (en_fxs) */
#define FXP_CTL(k) (FXP[((k) - K_FXP) / 4].c[((k) - K_FXP) % 4])
static void gx_load(int p)                     /* a pattern, and its natural length */
{
    const uint16_t pat = GX_PRE[p].euc ? (uint16_t)en_euclid(GX_PRE[p].euc, GX_PRE[p].len, 0) : GX_PRE[p].pat;
    ui.gx_preset = (uint8_t)p;
    ui.gx_pat = pat;
    ui.fxs[EN_FXS_GX_LEN] = GX_PRE[p].len;
    en_gate_pat(pat);
    en_fxs(EN_FXS_GX_LEN, GX_PRE[p].len);
}
static void gx_step(int s)                     /* a step of the gate's pattern on or off: the pattern is then the keys' own */
{
    ui.set_dirty = 1;
    ui.gx_pat ^= (uint16_t)(1u << s);
    ui.gx_preset = NGXP - 1;
    en_gate_pat(ui.gx_pat);
}
#define FXP_UI(k) (FXP[((k) - K_FXP) / 4].bit == 63)   /* the PERFORM page: no effect, the UI's own settings */
static void pieces_bars(int lv, char *b)          /* Pieces in bars at LENGTH: MID at 16 BARS reads 32-64 (1024 reads 1K; the help line names the bars) */
{
    const int len = DJ_LEN[ui.dj_len % 5u], ends[2] = {DJ_ROUNDS_LO[lv] * len, DJ_ROUNDS_HI[lv] * len};
    int n = 0, e;
    for (e = 0; e < 2; e++) {
        if (ends[e] >= 1024) {
            itoa_u((uint32_t)(ends[e] / 1024), b + n);
            while (b[n])
                n++;
            b[n++] = 'K';
        } else {
            itoa_u((uint32_t)ends[e], b + n);
            while (b[n])
                n++;
        }
        if (!e)
            b[n++] = '-';
    }
    b[n] = 0;
}

