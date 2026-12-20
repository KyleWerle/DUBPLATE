/* SPDX-License-Identifier: GPL-3.0-only */
/* The auto-DJ: each groove's length and ending, its fills, the next piece and the mix into it (mix.c). Part of the unity build: ui.c includes it. */
/* --------------------------------------------------------------- auto-DJ --- */
/* On (GLO held, F5): the sections run by themselves, on the bar clock. A groove (8, 16 or 32 bars, F#5), with a
 * fill or the next part now and then at its phrase ends; the bar before it ends a drum fill; then one of four ways
 * on (dj_way): the full breakdown (half as long, 4 bars at least), a build (four bars, the engine dropping by
 * itself) and the groove again; a bar or two of breakdown straight into the drop; two bars of breakdown and the
 * build; or no breakdown at all, the groove going on in its next part. With new pieces on (G5), the next piece comes
 * in on that fill's bar and always gets a breakdown, so the breakdown and the drop belong to it. It follows the
 * engine's section, so SAVE pressed by hand just moves it on from there. */
#define SAVE_NFILL 7                             /* the first seven black keys: the fills (the engine's kinds, the kick out last); then the specials, then FLIP */
#define NFILL 8                                  /* the engine's fill kinds (FILL_NAME): the black keys' seven and THIN, on the white key after the sections */
#define FILL_NOW 0x10                            /* (ui.fill_q: the fill asked for is playing) */
#define FILL_KICK (SAVE_NFILL - 1)               /* the kick out, the last of the black keys' fills */
#define FILL_THIN 7                              /* THIN: the bar's end to the kick, the snare and the clap */
static int dj_fill(int kick_out, int edge)       /* the auto-DJ's fill: the style's pick (THIN among its gestures), now and then the kick out where it may,
                                                  * and at a groove's last bar (edge) now and then THIN */
{
    int r;
    if (!kick_out && !edge)
        return 0;
    r = dj_rand(SAVE_NFILL);
    return kick_out && r == 0 ? FILL_KICK : edge && r == 1 ? FILL_THIN : 0;
}
static void fill_ask(int kind)                  /* a drum fill of FILL_NAME's kind on the next bar line, noted so the screens can show it waiting */
{
    en_fill_kind(kind);
    if (en_playing)
        ui.fill_q = (uint8_t)(kind + 1);
}
static int dj_rand(int n)                       /* 0 .. n-1 (root 0: the clock stirred into each) */
{
    uint32_t r = dj_rng;
    if (!sess_root)
        r ^= plat_ms();
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    dj_rng = r;
    return (int)(r % (uint32_t)n);
}
static void dj_roll_rounds(void)                /* the rounds the piece coming in gets: Pieces' range, plain random */
{
    const int lv = ui.dj_rounds % 3u, lo = DJ_ROUNDS_LO[lv];
    ui.dj_nr = (uint8_t)(lo + dj_rand(DJ_ROUNDS_HI[lv] - lo + 1));
}
static int dj_part_at(int n, int g)             /* bar n of a g-bar groove opens a phrase the plan moves to the next part */
{
    return n % 8 == 0 && n / 8 < 8 && n + 1 < g && (ui.dj_parts >> (n / 8) & 1u);
}
static void dj_choose(int g, int must_break)     /* this groove's plan: a phrase now and then in the next part; it ends in the full cycle most, a short break often, no breakdown now and then (never twice running) */
{
    const int r = dj_rand(100), was_on = ui.dj_way == DJ_WAY_ON;
    int p;
    ui.dj_parts = 0;
    for (p = 1; p < 8; p++)
        if (dj_rand(100) < 30)
            ui.dj_parts |= (uint8_t)(1u << p);
    {   /* SHAPE 0: full 15, short 35, a build 12, none 38 (in a hundred); 50: about 40, 28, 12, 20; 100: 65, 20, 12, 3 */
        const int sh = dj_shape_now(), full = 15 + sh / 2, shrt = full + 35 - sh * 15 / 100, bld = shrt + 12;
        ui.dj_way = r < full ? DJ_WAY_FULL : r < shrt ? DJ_WAY_SHORT : r < bld ? DJ_WAY_BUILD : DJ_WAY_ON;
    }
    if (ui.dj_way == DJ_WAY_ON && (must_break || was_on))
        ui.dj_way = DJ_WAY_SHORT;
    ui.dj_blen = (uint8_t)(ui.dj_way == DJ_WAY_FULL ? dj_break_len(g) : ui.dj_way == DJ_WAY_SHORT ? 1 + (dj_rand(3) == 0) : 2);
    ui.dj_fk = (uint8_t)(1 + dj_fill(ui.dj_way == DJ_WAY_ON, 1));   /* the last bar's fill (no breakdown to come: the kick out too) */
    ui.dj_mto = 0;
    if (must_break && !composer_off())         /* the piece's last round: the mix it ends in, chosen now so the route shows it from the groove's first bar */
        dj_mix_plan(g);
}
static void sec_ask(int cmd)                    /* a section from the next bar, held as asked until the engine takes it, so the plan on the screen never
                                                 * drops it for the block between */
{
    en_section(cmd);
    ui.sec_ask = (uint8_t)(en_playing ? cmd + 1 : 0);
    ui.sec_ask_bar = en_bars;
}
static void dj_next_part(void)                  /* the groove's next part, A B C round (from the intro or the outro, A) */
{
    sec_ask(en_part == EN_PART_A ? EN_CMD_B : en_part == EN_PART_B ? EN_CMD_C : EN_CMD_A);
}
/* the DJ's arc, a step each round around the player's settings, bouncing at its ends so a long run never settles: the groove a length
 * shorter or longer now and then; SHAPE and CHANGE's amount up to 20 either way */
static void dj_arc(void)
{
    if (dj_rand(2))
        ui.dj_gstep = (int8_t)w_bounce(ui.dj_gstep + (dj_rand(2) ? 1 : -1), -1, 1);
    ui.dj_shoff = (int8_t)w_bounce(ui.dj_shoff + dj_rand(21) - 10, -20, 20);
    ui.dj_eoff = (int8_t)w_bounce(ui.dj_eoff + dj_rand(21) - 10, -20, 20);
}
static int dj_next_piece(void)                  /* the next piece: one of the style's not played since the round of pieces began, never the one playing */
{
    int left[NPIECES], n = 0, i;
    ui.dj_order |= (uint16_t)(1u << proj.piece);
    for (i = 0; i < NPIECES; i++)
        if (!(ui.dj_order >> i & 1u))
            left[n++] = i;
    if (!n) {                                    /* (all played: a new round of pieces) */
        ui.dj_order = (uint16_t)(1u << proj.piece);
        for (i = 0; i < NPIECES; i++)
            if (i != proj.piece)
                left[n++] = i;
    }
    return left[dj_rand(n)] + 1;
}
/* the root walk (Key: WALK): a piece the DJ brings in sounds a fourth or a fifth from the root heard before, one that its scale pool has; the
 * piece's own root stays as it is stored */
static void dj_walk_root(int was, uint16_t pool)
{
    const int a = dj_rand(2) ? 5 : 7, b = 12 - a, step = pool >> a & 1u ? a : pool >> b & 1u ? b : 0, to = (was + step) % 12;
    ui.dj_walk = (uint8_t)((to - proj.par[P_ROOT] + 12) % 12);
    if (ui.dj_walk)
        en_set(P_ROOT, to);
}
#include "mix.c"
static void dj_mix_plan(int g)                  /* the piece's last round: its groove ends into a mix with the next piece, through the OUTRO three times in
                                                  * four, else through the breakdown and build (when they make 8 bars) */
{
    const int brk = dj_break_bars() + en_build_bars();
    ui.dj_mto = (uint8_t)dj_next_piece();
    ui.dj_mspan = (uint8_t)(dj_rand(4) == 0 && brk >= 8 ? MX_BREAK : MX_OUTRO);
    ui.dj_mbars = (uint8_t)(ui.dj_mspan == MX_BREAK ? brk : g);
}
static mx_shape_t dj_mix_shape(void)            /* the planned mix's span as it would start now (a tempo a jump away goes by the breakdown) */
{
    return mx_shape(mx_tempo_now(), proj.slot[ui.dj_mto - 1].par[P_TEMPO], ui.dj_mspan, ui.dj_mbars);
}
static void dj_mix(int g)                       /* the mix planned (or, with none planned, one chosen now) */
{
    if (!ui.dj_mto)
        dj_mix_plan(g);
    mx_start(ui.dj_mto - 1, ui.dj_mspan, ui.dj_mbars, 1);
    ui.dj_mto = 0;
}
static void dj_groove_start(int rounds)         /* a round done, a groove begun: how it ends is chosen now, so the forecast shows it from its first bar */
{
    if (sess_root)                               /* the auto-DJ's change: a climb */
        dj_rng = climb(EN_SD_DJ);
    ui.dj_round++;
    ui.roll_due = 1;
    ui.dj_n = 0;
    dj_arc();
    dj_choose(DJ_G(), ui.dj_piece && ui.dj_round + 1 >= rounds);
}
static void dj_bar(void)                       /* a new bar (while playing) */
{
    const int g = DJ_G(), b = dj_break_len(g), rounds = ui.dj_nr ? ui.dj_nr : 1;
    const int ph = en_sec == EN_SEC_GROOVE ? 0 : en_sec == EN_SEC_BREAK ? 1 : 2;
    if (ph != ui.dj_phase) {                   /* the engine moved on (the DJ's request, or SAVE): so does the count */
        if (ph == 0)
            dj_groove_start(rounds);           /* back in the groove */
        if (ph == 1 && (ui.dj_way == DJ_WAY_ON || !ui.dj_blen))   /* a breakdown from SAVE, or in a groove planned to go on: the DJ's usual length, then the build */
            ui.dj_way = DJ_WAY_FULL, ui.dj_blen = (uint8_t)b;
        if (ph == 1 && ui.dj_way == DJ_WAY_FULL)
            ui.dj_blen = (uint8_t)dj_full_bars(ui.dj_blen, en_phrase_bar());
        ui.dj_phase = (uint8_t)ph;
        ui.dj_n = 0;
    }
    if (en_intro_k < 1.0f || en_open_left || (ph == 0 && !ui.dj_n && en_phrase_bar() != 0)) {   /* the intro (or the style's opening), then to a phrase's first bar: the groove counts from there */
        ui.dj_n = 0;
        return;
    }
    ui.dj_n++;
    if (ph == 0 && ui.dj_n == 1) {             /* a groove's first bar: a round's start rolls pattern 1's top, except in a piece's first groove */
        if (ui.roll_due && !ui.roll_fresh && roll_free(0))
            groove_roll();
        ui.roll_due = ui.roll_fresh = 0;
    }
    if (ph == 0) {                             /* the ramp: the tempo up over the first half of the piece's rounds of groove and back down over the second, on the player's tempo */
        int off = 0;
        if (ui.dj_ramp) {
            const int bpm = RAMP_BPM[ui.dj_ramp % 5u], total = rounds * g, prog = ((int)ui.dj_round * g + (int)ui.dj_n) % total;
            off = bpm * (prog * 2 <= total ? prog * 2 : (total - prog) * 2) / total;
        }
        if (off != ui.dj_toff) {
            ui.dj_toff = (int8_t)off;
            wander_send(P_TEMPO);
        }
    }
    if (ph == 0) {
        const int new_piece = ui.dj_piece && !composer_off() && ui.dj_round + 1 >= rounds;   /* the piece's last round: the next piece follows its drop (the composer off: the player's piece stays) */
        const int gend = dj_groove_end(g);
        if (!ui.dj_fk)                         /* (the auto-DJ turned on in a groove: its last bar's fill chosen now) */
            ui.dj_fk = (uint8_t)(1 + dj_fill(0, 1));
        if (ui.dj_n == (uint16_t)(gend - 1)) { /* the fill is the LAST bar of the groove (asked a bar ahead: the engine starts it on the bar line); the way on follows at once */
            fill_ask(ui.dj_fk - 1);        /* (the one the plan has shown since the groove began) */
            if (new_piece && !ui.piece_q)
                dj_mix(g);
        } else if (ui.dj_n % 4u == 3u && dj_rand(100) < (ui.dj_n % 8u == 7u ? 35 : 12)) {
            fill_ask(dj_fill(1, 0));           /* a phrase's last bar: now and then a fill or the kick out */
        } else if (dj_part_at(ui.dj_n, g) && !en_sec_req) {
            dj_next_part();                    /* a new phrase in the next part, as planned */
        }
        if (ui.dj_n >= (uint16_t)gend && !en_sec_req) {
            if (ui.dj_way == DJ_WAY_ON) {      /* no breakdown: the groove goes on in its next part, a round done */
                dj_next_part();
                dj_groove_start(rounds);
            } else {
                sec_ask(EN_CMD_BREAK);
            }
        }
    } else if (ph == 1) {
        if (ui.dj_n >= (uint16_t)ui.dj_blen && !en_sec_req) {
            sec_ask(ui.dj_way == DJ_WAY_SHORT ? EN_CMD_DROP : EN_CMD_BUILD);
            ui.dj_blen = 0;
        }
    }
}
static void dj_tick(void)                    /* each new bar while playing: a scene waiting, the auto-DJ's count */
{
    static uint8_t last = 255;
    uint8_t p = en_drum_pos;
    if (ui.pat_rev && ui.pat_up && (!en_playing || en_pat_now == ui.pat_held)) {   /* a held pattern, let go: the one before, from the next bar */
        char t[16];
        knob_set(P_PATTERN, ui.pat_rev - 1);
        pat_name(ui.pat_rev - 1, t);
        say(t, en_playing ? "BACK, NEXT BAR" : 0);
        ui.pat_rev = ui.pat_up = 0;
    }
    {   /* the intro's length to the engine when the setting changes (and once at boot) */
        static uint8_t isent = 255;
        if (ui.intro != isent) {
            isent = ui.intro;
            en_intro(INTRO_S[ui.intro % 5u]);
        }
    }
    if (!en_playing) {
        last = 255;
        ui.fill_q = 0;
        ui.flip_taps = 0;
        ui.dj_hold = 0;
        return;
    }
    if (p != last) {
        if (p == 0 && last != 255) {
            ui.fill_q = (uint8_t)(ui.fill_q && !(ui.fill_q & FILL_NOW) ? ui.fill_q | FILL_NOW : 0);   /* the fill asked for plays this bar; the one played is over */
            if (ui.dj_on && !ui.dj_hold && !mixing())
                dj_bar();
            wander_bar();
        }
        last = p;
    }
}

/* the key change on the drop (the DROP page: SAME, +2, +3, +5, +7 semitones): when a breakdown or a build gives way to the groove, the
 * root rises for the round; the next breakdown (or a stop, or another piece) puts it back. The engine alone moves; the piece's
 * own root (the Global page) stays. */
static void key_tick(void)
{
    const int sec = en_playing ? en_sec : EN_SEC_GROOVE, sh = KEY_SH[ui.key_set % 6];
    if (sec != ui.sec_last) {
        if (sec == EN_SEC_GROOVE && ui.sec_last != EN_SEC_GROOVE && sh && en_playing && !ui.key_on) {
            char t[8] = "+0";
            ui.key_on = 1;
            en_set(P_ROOT, (proj.par[P_ROOT] + ui.dj_walk + sh) % 12);
            t[1] = (char)('0' + sh);
            say("KEY CHANGE", t);
        } else if (sec == EN_SEC_BREAK && ui.key_on) {
            ui.key_on = 0;
            en_set(P_ROOT, (proj.par[P_ROOT] + ui.dj_walk) % 12);
        }
        ui.sec_last = (uint8_t)sec;
    }
    if (!en_playing && ui.key_on) {
        ui.key_on = 0;
        en_set(P_ROOT, (proj.par[P_ROOT] + ui.dj_walk) % 12);
    }
}


int ui_dj_on(void) { return ui.dj_on; }

static int dj_g(void)                          /* this round's groove: the player's length, or a step shorter or longer (dj_arc) */
{
    const int k = (int)(ui.dj_len % 5u) + ui.dj_gstep;
    return DJ_LEN[k < 0 ? 0 : k > 4 ? 4 : k];
}

static int dj_shape_now(void)                  /* this round's SHAPE: the player's, moved by dj_arc */
{
    const int v = ui.dj_shape + ui.dj_shoff;
    return v < 0 ? -v : v > 100 ? 200 - v : v;
}

static int dj_break_len(int g)
{
    const int b = 4 + (g - 4) * dj_shape_now() / 100;   /* SHAPE 0: four bars, 50: about half the groove, 100: as long */
    return b < 4 ? 4 : b & ~1;
}

static int dj_break_bars(void)                 /* this breakdown's bars: the way chosen, else the usual */
{
    return ui.dj_blen ? ui.dj_blen : dj_break_len(DJ_G());
}

static int dj_mix_due(void)                    /* the groove ends in the mix planned, the player's choices allowing */
{
    return ui.dj_mto && ui.dj_piece && !composer_off() && !ui.piece_q;
}

static int dj_groove_end(int g)                /* the groove's bars: a short cut keeps its length and ends the groove early, so the drop after it is a phrase's
                                                * first bar; a mix starts on the phrase line */
{
    if (dj_mix_due())
        return g;
    const int cut = ui.dj_way == DJ_WAY_SHORT ? ui.dj_blen : ui.dj_way == DJ_WAY_BUILD ? ui.dj_blen + en_build_bars() : 0;
    return g - cut % 4;
}

static int dj_full_bars(int blen, int pb)      /* a full breakdown begun on phrase bar pb: as long as puts the drop on a phrase's first bar (its build's
                                                * bars after it) */
{
    return blen + (4 - (pb + blen + en_build_bars()) % 4) % 4;
}

static void dj_switch(int on)                  /* the auto-DJ on or off (GLO + F5, the Play screen's third knob), its count from the start */
{
    ui.dj_on = (uint8_t)on;
    dj_roll_rounds();
    ui.dj_hold = 0;
    ui.dj_phase = 0;
    ui.dj_n = 0;
    ui.dj_round = 0;
    ui.dj_way = DJ_WAY_FULL;
    ui.dj_blen = 0;
    ui.dj_parts = 0;
    ui.dj_fk = 0;
    ui.dj_mto = 0;
    ui.dj_gstep = ui.dj_shoff = ui.dj_eoff = 0;   /* (the arc starts at the player's settings) */
    ui.dj_order = 0;
    ui.roll_due = 0;
    if (ui.dj_toff) {                          /* (the ramp's tempo off) */
        ui.dj_toff = 0;
        wander_send(P_TEMPO);
    }
    if (ui.dj_walk) {                          /* (the root walk's key back to the piece's) */
        ui.dj_walk = 0;
        en_set(P_ROOT, proj.par[P_ROOT]);
    }
    ui.set_dirty = 1;                          /* on or off is kept (settings_save) */
    ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;       /* every band drawn again: the frame comes or goes */
    say("AUTO-DJ", on ? "ON" : "OFF");
}
