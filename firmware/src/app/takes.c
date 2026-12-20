/* SPDX-License-Identifier: GPL-3.0-only */
/* Recording: the line's notes and chords, Hold, the composer off and back, clearing. Part of the unity build: ui.c includes it. */
static void jst_clear_line(int line)             /* a line emptied (kept, so it stays empty) */
{
    int s;
    if (line) {
        as_sync();
        for (s = 0; s < 16; s++)
            as_put(s, 0, 0, 0);
    } else {
        ps_freeze();
        for (s = 0; s < 16; s++)
            en_pluck_step(s, 0, 0);
    }
}
static int rec_step(int pos, int len)            /* the nearest sixteenth to a key played now: the one coming, in the playing one's second half */
{
    const uint32_t e = plat_ms() - ui.jst_pt;
    if ((uint8_t)pos != ui.jst_pos)
        return pos % len;                        /* (a step the frame has not timed yet has only just begun) */
    return (ui.jst_dt && e * 2u > ui.jst_dt ? pos + 1 : pos) % len;
}
static int line_len(int part)                    /* the steps of the line a take writes part into */
{
    if (part == JV_ACID)
        return proj.par[P_AC_LEN] > 0 ? proj.par[P_AC_LEN] : 16;
    return part == JV_PLUCK ? cm_loop_len() : EN_BL_STEPS;
}
static int line_pos(int part) { return part == JV_ACID ? en_acid_pos : part == JV_PLUCK ? en_cm_pos : en_drum_pos; }
static int jst_record(int note)                  /* a key played while recording, onto its line -> the step */
{
    const int part = ui.jst_line ? JV_ACID : JV_PLUCK, s = rec_step(line_pos(part), line_len(part));
    if (ui.jst_line) {
        ui.hd_acc = (uint8_t)en_acid_key_accent(s);
        en_acid_capture(s, note, ui.hd_acc, 0);
        ui.take_ac |= (uint16_t)(1u << s);
    } else {
        en_pluck_capture(s, note);
        ui.take_cm[s >> 5 & 1] |= 1u << (s & 31);
    }
    jst_sel(s);
    ui.as_t = 0;
    return s;
}

/* REC: a take. A tap arms it; playing, a count-in to the next bar, then the keys write into the part they play on the nearest sixteenth:
 * the lead over its Length, the pluck over its loop, the drums into the pattern playing, the bass over a bar (each note from the chord's
 * root, as long as its key was held, so the line follows the chords), the pad a chord a bar into the piece's progression (the lowest key
 * held is the chord's degree; a chord in a bar's last eighth is the next bar's). The take follows the keys: on another part's page, or
 * with KEYS turned, it writes into that part from there on. Each part keeps its own first-take rule: a lead, pluck or bass not yet
 * recorded starts empty, a recorded one takes the new notes on top, and the drums always do; a first progression starts from the chords
 * just heard (as many bars as the chords' Loop, else four). A recorded part is the player's: FLIP and CHANGE leave it alone. Every part a
 * take writes into is in hand while it does and a phrase after REC stops (take_tick). A key held writes the note on over the steps it
 * passes (hold_tick). REC again stops; REC held a second clears the keys' part, the composer's again, and recording stays on at once (none going:
 * one starts, with no count-in; a count-in under way ends); the first key played into the part makes it a first take (rec_clear). REC tapped twice clears every part of the piece playing and records on at once, each part a first take
 * again; the stored piece keeps its recordings until SAVE. The screen shows the take from the count-in on, what it wrote lit (rec.c). */
#define REC_CLEAR_HOLD 1000u
#define REC_TWICE 350u                           /* a second REC tap within this (ms): every part cleared */
#define REC_HINT_HOLD 300u
static int rec_part(void) { return ui.jam_voice % NJV; }
static int drums_recorded(void) { return proj.recd & RECD_DRUMS; }
static int rec_recorded(int part)
{
    switch (part) {
    case JV_ACID: return proj.par[P_AC_LOCK] != 0;
    case JV_PLUCK: return proj.par[P_CM_LOCK] != 0;
    case JV_BASS: return (proj.recd & RECD_BASS) != 0;
    case JV_PAD: return (proj.recd & RECD_CHORDS) != 0;
    default: return drums_recorded();
    }
}
static unsigned players_tracks(void)              /* the player's parts as tracks (recorded or frozen): FLIP and CHANGE never sit them out */
{
    return (drums_recorded() ? 1u << EN_TR_KICK | 1u << EN_TR_HATS | 1u << EN_TR_SNARE | 1u << EN_TR_PERC : 0u) |
           (proj.recd & RECD_BASS ? 1u << EN_TR_DRONE : 0u) | (proj.recd & RECD_CHORDS ? 1u << EN_TR_PAD : 0u) |
           (proj.par[P_AC_LOCK] ? 1u << EN_TR_ACID : 0u) | (proj.par[P_CM_LOCK] ? 1u << EN_TR_PLUCK : 0u);
}
static uint32_t bl_ties(void) { return (uint32_t)proj.bll[EN_BL_STEPS] | (uint32_t)proj.bll[EN_BL_STEPS + 1] << 8; }
static void bl_put(int s, int v, int tie)        /* a step of the player's bass line, kept and sent */
{
    const uint32_t t = (bl_ties() & ~(1u << s)) | (uint32_t)(tie != 0) << s;
    proj.bll[s] = (uint8_t)v;
    proj.bll[EN_BL_STEPS] = (uint8_t)t;
    proj.bll[EN_BL_STEPS + 1] = (uint8_t)(t >> 8);
    en_bass_line(s, v, tie);
}
static void bl_untie(int s)                      /* the steps after s that went on with an older note now rest */
{
    for (s++; s < EN_BL_STEPS && (bl_ties() >> s & 1u); s++)
        bl_put(s, 0, 0);
}
static int prog_deg(int k) { return proj.chl[k >> 1] >> (4 * (k & 1)) & 15; }   /* the progression's bar k (15: none) */
static void prog_put(int k, int d)
{
    proj.chl[k >> 1] = (uint8_t)((proj.chl[k >> 1] & ~(15u << (4 * (k & 1)))) | (uint32_t)d << (4 * (k & 1)));
}
static int scale_n(void)                         /* the notes in the scale */
{
    uint32_t p = pool_abs();
    int n = 0;
    for (; p; p &= p - 1u)
        n++;
    return n ? n : 1;
}
static void prog_start(void)                     /* a first progression: the chords just heard, as many bars as the chords' Loop, else four */
{
    const int lp = proj.par[P_CH_LOOP], n = lp ? 2 << ((lp - 1) % 3) : 4;
    uint8_t heard[4];
    const int got = en_chords_pack(heard);
    int k;
    memset(proj.chl, 0xFF, sizeof proj.chl);
    for (k = 0; k < n; k++) {
        const int h = got - n + k, at = h < 0 ? got - 1 : h;
        const int d = at >= 0 && !composer_off() ? heard[at >> 1] >> (4 * (at & 1)) & 15 : 0;   /* (the composer off: the home chord) */
        prog_put(k, d < 15 ? d : 0);
    }
    proj.recd |= RECD_CHORDS;
    en_prog(proj.chl);
}
static int rec_writes(int part)                  /* a note on part goes into the take */
{
    return ui.rec_keys && ui.jst_rec && !ui.jst_arm && en_playing && (ui.rec_parts >> part & 1u);
}
static void rec_stop(void)
{
    ui.jst_rec = ui.jst_arm = ui.rec_keys = ui.rec_fresh = ui.rec_parts = 0;
    lt_release();
}
static void rec_begin(void)                      /* the count-in over, or none: a lead, pluck or bass the take found unrecorded empties */
{
    int s;
    if (ui.rec_fresh >> JV_ACID & 1u)
        jst_clear_line(1);
    if (ui.rec_fresh >> JV_PLUCK & 1u)
        for (s = 0; s < cm_loop_len(); s++)
            en_pluck_step(s, 0, 0);
    if (ui.rec_fresh >> JV_BASS & 1u)
        for (s = 0; s < EN_BL_STEPS; s++)
            bl_put(s, 0, 0);
    ui.rec_fresh = 0;
}
static void rec_enter(int part)                  /* the take into part, from here: the part made ready once a take */
{
    if (part == JV_ACID || part == JV_PLUCK)
        ui.jst_line = (uint8_t)(part == JV_ACID);
    if (ui.rec_parts >> part & 1u)
        return;
    ui.rec_parts |= (uint8_t)(1u << part);
    mx_rec(part);                                /* (during a mix: the part comes over first, so the take is the incoming piece's) */
    if (!rec_recorded(part) && part != JV_PAD)
        ui.rec_fresh |= (uint8_t)(1u << part);
    if (part == JV_ACID) {
        knob_set(P_AC_LOCK, 1);
    } else if (part == JV_PLUCK) {
        ps_hold(proj.par[P_CM_LOOP]);            /* (over its own length, 4 to 64) */
        if (proj.par[P_CM_LVL] < 15)
            knob_set(P_CM_LVL, 40);              /* (the pluck has to be audible to be played) */
    } else if (part == JV_BASS) {
        proj.recd |= RECD_BASS;
        en_bass_line_on(1);
    } else if (part == JV_PAD) {
        if (!rec_recorded(JV_PAD))
            prog_start();
    } else {
        if (composer_off() && !drums_recorded())
            blank_drums();
        proj.recd |= RECD_DRUMS;
    }
    if (!ui.jst_arm)
        rec_begin();
}
static int rec_bass_down(int key)                /* a bass key while recording: its note from the chord's root, on the nearest sixteenth -> the step */
{
    const int s = rec_step(en_drum_pos, EN_BL_STEPS), v = key - 60 - en_chord_root % 12 + EN_BL_ZERO;
    bl_put(s, v < 1 ? 1 : v > 63 ? 63 : v, 0);
    bl_untie(s);
    ui.take_bl |= (uint16_t)(1u << s);
    return s;
}

/* A held key: while it is down, each sixteenth the playhead reaches (on the nearest sixteenth, as a key's start) is written as the
 * note going on, over what the line had there: the lead's step before slides into the same note (no new attack), the bass ties,
 * the pluck rests so the note rings. The hold goes round the line's end to its start, and stops back at the note; the arp's notes are its own. */
static void hold_start(int part, int i, int note, int s)
{
    ui.hd_key = ui.arp_mode ? 0 : (uint8_t)(i + 1);
    ui.hd_part = (uint8_t)part;
    ui.hd_note = (uint8_t)note;
    ui.hd_s = ui.hd_at = (uint8_t)s;
}
static void hold_step(int s)                     /* step s under the held note */
{
    if (ui.hd_part == JV_ACID) {
        en_acid_capture(ui.hd_at, ui.hd_note, ui.hd_at == ui.hd_s ? ui.hd_acc : 0, 1);
        en_acid_capture(s, ui.hd_note, 0, 0);
        ui.take_ac |= (uint16_t)(1u << s);
    } else if (ui.hd_part == JV_PLUCK) {
        en_pluck_capture(s, -1);
        ui.take_cm[s >> 5 & 1] |= 1u << (s & 31);
    } else {
        bl_put(s, 0, 1);
        ui.take_bl |= (uint16_t)(1u << s);
    }
    ui.hd_at = (uint8_t)s;
}
static void hold_tick(void)
{
    if (!ui.hd_key)
        return;
    if (!rec_writes(ui.hd_part) || ui.hd_part != rec_part()) {
        ui.hd_key = 0;                           /* (the take stopped, or the keys play another part) */
        return;
    }
    {
        const int len = line_len(ui.hd_part), next = (ui.hd_at + 1) % len;
        if (rec_step(line_pos(ui.hd_part), len) != next)
            return;
        if (next == ui.hd_s)                     /* held all the way round: the whole line is the note */
            ui.hd_key = 0;
        else
            hold_step(next);                     /* (round the line's end to its start) */
    }
}
static void hold_end(int i)                      /* its key up: an older bass note's tie after it rests */
{
    if (ui.hd_key != i + 1)
        return;
    ui.hd_key = 0;
    if (ui.hd_part == JV_BASS && ui.hd_at + 1 < EN_BL_STEPS && (bl_ties() >> (ui.hd_at + 1) & 1u))
        bl_untie(ui.hd_at);
}
static void rec_chord(void)                      /* a pad key while recording: the lowest key held is the bar's chord (in the bar's last eighth, the next bar's) */
{
    const int n = en_prog_n;
    int s, low = -1, k, d;
    if (!n)
        return;
    for (s = 0; s < 16 && low < 0; s++)
        if (ui.jam_n[WHITE_KEY[s]])
            low = s;
    if (low < 0)
        return;
    k = (en_prog_pos + (en_drum_pos >= 14 ? 1 : 0)) % n;
    d = low % scale_n();
    prog_put(k, d);
    ui.take_pr |= (uint8_t)(1u << k);
    en_prog_set(k, d);
}
static void prog_tick(void)                      /* a chord held into the bar's last eighth is the next bar's too, written before its bar line */
{
    static int8_t ahead = -1;
    const int n = en_prog_n;
    int next;
    if (!rec_writes(JV_PAD) || !n || en_drum_pos < 14) {
        ahead = -1;
        return;
    }
    next = (en_prog_pos + 1) % n;
    if (ahead != next) {
        ahead = (int8_t)next;
        rec_chord();
    }
}
static void rec_note(int part, int i, int key)   /* a key on part while recording: into its line, its bar or its pattern */
{
    if (part == JV_ACID || part == JV_PLUCK)
        hold_start(part, i, key, jst_record(key));
    else if (part == JV_BASS)
        hold_start(part, i, key, rec_bass_down(key));
    else if (part == JV_PAD)
        rec_chord();
}
static void keys_to(int part)                    /* the keys play another part: what Hold kept lets go, and a take follows */
{
    if (part == ui.jam_voice)
        return;
    ui.jam_voice = (uint8_t)part;
    lt_release();
    if (ui.rec_keys)
        rec_enter(part);
}
static void rec_open(int count_in)              /* a take with no part entered yet, counting in to the next bar if asked and playing */
{
    ui.rec_keys = ui.jst_rec = 1;
    ui.take_ac = ui.take_bl = ui.take_pr = 0;
    memset(ui.take_dr, 0, sizeof ui.take_dr);
    ui.take_cm[0] = ui.take_cm[1] = 0;
    ui.jst_arm = (uint8_t)(count_in && en_playing);
}
static void rec_start(int count_in)              /* a take on the keys' part */
{
    rec_open(count_in);
    rec_enter(rec_part());
}
static void rec_join(int part)                   /* a key on a part the take has not entered (cleared during it): the part enters now */
{
    if (ui.rec_keys && ui.jst_rec && !ui.jst_arm && en_playing && !(ui.rec_parts >> part & 1u))
        rec_enter(part);
}
static void rec_toggle(void)                     /* REC tapped: a take starts or stops; tapped twice, every part cleared */
{
    const uint32_t now = plat_ms(), last = ui.rec_tap_t;
    ui.rec_tap_t = now;
    if (last && now - last < REC_TWICE) {
        ui.rec_tap_t = 0;                        /* (a third tap starts or stops as one) */
        rec_clear_all();
        return;
    }
    if (ui.jst_rec) {
        rec_stop();
        say("STOPPED", "THE PART KEEPS IT");
        return;
    }
    rec_start(1);
}
static uint32_t part_tracks(int part)            /* a part's tracks (EN_TR_* bits) */
{
    static const uint8_t TR[NJV] = {1u << EN_TR_PLUCK, 1u << EN_TR_PAD, 1u << EN_TR_ACID, 1u << EN_TR_DRONE,
                                    1u << EN_TR_KICK | 1u << EN_TR_SNARE | 1u << EN_TR_HATS | 1u << EN_TR_PERC};
    return TR[part % NJV];
}
static void take_tick(void)                      /* the engine told which parts the take writes into and which lines are recorded (en_take) */
{
    static uint32_t sent = 0xFFFFFFFFu;
    uint32_t take = 0, owned, now;
    int p;
    prog_tick();
    hold_tick();
    for (p = 0; p < NJV; p++)
        if (ui.rec_keys && (ui.rec_parts >> p & 1u))
            take |= part_tracks(p);
    owned = (rec_recorded(JV_ACID) ? part_tracks(JV_ACID) : 0u) | (rec_recorded(JV_PLUCK) ? part_tracks(JV_PLUCK) : 0u) |
            (rec_recorded(JV_DRUMS) ? part_tracks(JV_DRUMS) : 0u) | (rec_recorded(JV_BASS) ? part_tracks(JV_BASS) : 0u);   /* (the pad's chords are the player's, its voicing the composer's) */
    now = take | owned << 8;
    if (now != sent) {
        sent = now;
        en_take(take, owned);
    }
}
static void rec_drum(int lane)                   /* a drum key played while recording: a hit in the pattern playing */
{
    const int s = rec_step(en_drum_pos, 16);
    en_pats[en_pat_now % EN_NPAT][lane] |= (uint16_t)(1u << s);
    ui.take_dr[lane] |= (uint16_t)(1u << s);
}
static void composer_back(int part)              /* part the composer's: its line regrown, the piece's drums, the composer's bass */
{
    static uint16_t pats[EN_NPAT][EN_NLANE];
    int p, l;
    if (part == JV_ACID) {
        en_flip_seq(EN_FS_ACID);
    } else if (part == JV_PLUCK) {
        en_flip_seq(EN_FS_PLUCK);
    } else if (part == JV_BASS) {
        en_bass_line_on(0);
    } else if (part == JV_DRUMS) {
        en_piece_pats_g(proj.genre, proj.piece, pats);
        for (p = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[p][l] = pats[p][l];
        ui.rolled = 0;
    }
}
/* A recorded part cleared: the composer's again. With the composer off it clears to empty at once (an empty line, empty drum slots, the bass
 * line on and resting), so nothing of the composer's plays or shows; the composer gets the part back when it is turned on (composer_on). */
static void rec_wipe(int part)
{
    int s;
    if (part == JV_ACID)
        knob_set(P_AC_LOCK, 0);
    else if (part == JV_PLUCK)
        knob_set(P_CM_LOCK, 0);
    else if (part == JV_BASS)
        proj.recd &= (uint8_t)~RECD_BASS, memset(proj.bll, 0, sizeof proj.bll);
    else if (part == JV_PAD)
        proj.recd &= (uint8_t)~RECD_CHORDS;
    else
        proj.recd &= (uint8_t)~RECD_DRUMS;
    if (part == JV_PAD) {
        en_prog(0);                              /* (the walk goes on from the chord playing; the composer off, the pad goes with the chords) */
    } else if (!composer_off()) {
        composer_back(part);
    } else {
        ui.blank_wiped |= (uint8_t)(1u << part);
        if (part == JV_ACID) {
            for (s = 0; s < 16; s++)
                as_put(s, 0, 0, 0);
            knob_set(P_AC_LOCK, 0);              /* (as_put holds an edited line: this one is nobody's) */
        } else if (part == JV_PLUCK) {
            for (s = 0; s < cm_loop_len(); s++)
                en_pluck_step(s, 0, 0);
        } else if (part == JV_BASS) {
            for (s = 0; s < EN_BL_STEPS; s++)
                bl_put(s, 0, 0);
            en_bass_line_on(1);
        } else {
            blank_drums();
        }
    }
}
static void composer_on(void)                    /* the composer on again: the parts cleared while it was off are its own again */
{
    int p;
    for (p = 0; p < NJV; p++)
        if (ui.blank_wiped >> p & 1u && !rec_recorded(p))
            composer_back(p);
    ui.blank_wiped = 0;
}
static void take_marks_clear(int part)          /* nothing of part lit in the take's view */
{
    switch (part) {
    case JV_ACID: ui.take_ac = 0; break;
    case JV_PLUCK: ui.take_cm[0] = ui.take_cm[1] = 0; break;
    case JV_BASS: ui.take_bl = 0; break;
    case JV_PAD: ui.take_pr = 0; break;
    default: memset(ui.take_dr, 0, sizeof ui.take_dr); break;
    }
}
/* REC held a second: the keys' part cleared, the composer's again (empty with the composer off), and recording on. The part is out of
 * the take until a key plays into it, which makes it a first take: stopped before that, the composer keeps it. */
static void rec_clear(void)
{
    const int part = rec_part();
    const int cleared = rec_recorded(part);
    if (cleared)
        rec_wipe(part);
    if (!ui.jst_rec) {                           /* a clear records on at once: no count-in, and one under way ends */
        rec_open(0);
    } else if (ui.jst_arm) {
        ui.jst_arm = 0;
        rec_begin();
    }
    ui.hd_key = 0;
    take_marks_clear(part);
    ui.rec_parts &= (uint8_t)~(1u << part);
    say(cleared ? "CLEARED" : "NOTHING TO CLEAR", "RECORDING");
}
static void rec_clear_all(void)                  /* REC double-tapped: every recorded part cleared, the take going on */
{
    int p;
    rec_stop();
    for (p = 0; p < NJV; p++)
        if (rec_recorded(p))
            rec_wipe(p);
    rec_open(0);                                 /* (each part enters the take at its first key: stopped before that, the composer keeps it) */
    say("ALL CLEARED", "SAVE TO KEEP IT");
}
static void rec_tick(uint32_t btn)               /* REC held: a clear once the hold reaches a second */
{
    uint32_t held;
    if (!(btn >> B_REC & 1u) || (ui.btn_used >> B_REC & 1u) || ui.fx_menu) {
        ui.rec_hint = 0;
        return;
    }
    held = plat_ms() - ui.down_t[B_REC];
    if (held >= REC_CLEAR_HOLD) {
        ui.btn_used |= 1u << B_REC;
        ui.rec_hint = 0;
        rec_clear();
    } else if (held >= REC_HINT_HOLD && !ui.rec_hint) {
        ui.rec_hint = 1;
        say("KEEP HOLDING:", "CLEAR THE PART");
    }
}


static void jst_sel(int s)                       /* the step chosen (both lines' step pages follow it) */
{
    ui.jst_s = (uint8_t)(s & 15);
    ui.astp = ui.pstp = ui.jst_s;
}
