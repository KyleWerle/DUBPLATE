/* SPDX-License-Identifier: GPL-3.0-only */
/* THE PLAY SCREEN (the TEMPO page's main area, and the pages without a picture of their own): the section row over
 * the style's scene. Part of the unity build, included by ui.c.
 *
 * The section row says where the piece is, in text as DARK-1 did: the section now, the next section that is sure to
 * start (one asked for starts on the next bar, a build drops when its bars run out, the auto-DJ has a plan), and a
 * small timer of the bar's sixteen steps. The engine plans nothing, so with nothing asked for the row names no next
 * section. The row and the scene sit in the same place on every screen that shows them, so the picture stays still
 * when the page changes.
 *
 * The scene is the style's picture with one thing in it moving to the music (scene.c). The five parts stand in a row
 * over its top, the recorded ones and those in hand marked (rec.c), and the chord's name hangs on a sign under them, as
 * it did over DARK-1's visualizer. A take covers the scene with its own view (rec.c). */

#define PL_ROW_H 18                            /* the section row, at the top of the main area: its text, and the auto-DJ's plan under it */
#define PL_SCN_Y 14                            /* the scene's top: the row covers its first rows of sky */
#define PL_CITY_Y PL_ROW_H                     /* the scene as it shows under the row */
#define PL_CITY_H (MAIN_H - PL_ROW_H)
#define PL_TEXT_Y 1                            /* the row's text, and the plan's segments under it */
#define PL_PLAN_Y 15
#define PARTS_ROW_H 13                         /* the parts over the scene's top (rec.c), the chord's sign under them */

/* the sections, as SAVE's ring names and colours them (ui.c): the groove is A until a part is chosen */
#define PS_GROOVE SR_A
#define PS_BREAK SR_BREAK
#define PS_BUILD SR_BUILD
#define PS_DROP SR_DROP
#define PS_NAME SAVE_NAME
#define PS_COL SECTION_COL
#define TIMER_X (236 - 16 * 4)                   /* the step timer's left edge: sixteen steps of 4 px, ending at 236 */
static const char *const BM_NAME[EN_NBM] = {"SUB OUT", "SWEEP", "RISER", "STUTTER", "STRIP", "CALL", "CLOSE"};          /* the build moves (EN_BM_*) */
static const char *const DM_NAME[EN_NDM] = {"DROP", "DROP OUT", "TAPE STOP", "HALF TIME", "BLOOM", "NEW BASS"};       /* the drops (EN_DM_*): the slam is plain DROP */

/* ------------------------------------------------------------- shapes --- */
static int32_t isqrt(int32_t v)                /* the integer square root, for the big discs */
{
    int32_t r = 0, b = 1 << 14;
    while (b > v)
        b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
    }
    return r;
}
static void cv_big_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* a filled circle of any radius */
{
    int32_t j;
    for (j = -r; j <= r; j++) {
        const int32_t w = isqrt(r * r - j * j);
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}
static void cv_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)      /* a circle's outline (the midpoint way) */
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        cv_pset(cx + x, cy + y, c), cv_pset(cx - x, cy + y, c), cv_pset(cx + x, cy - y, c), cv_pset(cx - x, cy - y, c);
        cv_pset(cx + y, cy + x, c), cv_pset(cx - y, cy + x, c), cv_pset(cx + y, cy - x, c), cv_pset(cx - y, cy - x, c);
        y++;
        if (e < 0) {
            e += 2 * y + 1;
        } else {
            x--;
            e += 2 * (y - x) + 1;
        }
    }
}
static void cv_tint(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int t)   /* what is drawn there, t/16 of the way to c */
{
    int32_t i, j;
    if (x < 0)
        w += x, x = 0;
    if (y < 0)
        h += y, y = 0;
    if (x + w > (int32_t)cv_w)
        w = (int32_t)cv_w - x;
    if (y + h > (int32_t)cv_h)
        h = (int32_t)cv_h - y;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            uint16_t *p = &cv_px[(uint32_t)(y + j) * cv_w + (uint32_t)(x + i)];
            *p = swap16(mix(swap16(*p), c, t));
        }
}

/* ------------------------------------------------------------- the metro --- */
typedef struct {
    int16_t at;                                /* bars from the start of this bar */
    uint8_t kind;                              /* the section that starts there: PS_* */
} station_t;

#define PS_MAX 6                                 /* stations at most: a part asked for, two planned, the breakdown, the build, the drop */
#define NEXT_PART(r) ((r) == SR_A ? SR_B : (r) == SR_B ? SR_C : SR_A)   /* (as dj_next_part) */

static int mix_stations(station_t *s)           /* a mix's sections: its OUTRO or breakdown from the phrase line, the build, the landing */
{
    const int wait = mx.state == MX_WAIT, from = mx_start_at();
    int n = 0;
    if (mx.cut) {
        s[0].at = 1, s[0].kind = SR_A;
        return 1;
    }
    if (wait)
        s[n].at = (int16_t)from, s[n++].kind = mx.span == MX_BREAK ? PS_BREAK : SR_OUTRO;
    if (mx.span == MX_BREAK) {
        if (from + mx.blen >= 1)
            s[n].at = (int16_t)(from + mx.blen), s[n++].kind = PS_BUILD;
        s[n].at = (int16_t)(from + mx.bars), s[n++].kind = PS_DROP;
    } else {
        s[n].at = (int16_t)(from + mx.bars), s[n++].kind = SR_A;
    }
    return n;
}

static int play_stations(station_t *s)          /* the sections sure to come, nearest first */
{
    const int k = ring_queued(), part = k == SR_A || k == SR_B || k == SR_C;
    const int plan = ui.dj_on && ui.dj_len != 4 && en_sec == EN_SEC_GROOVE && (k == PS_BREAK || part);
    int n = 0;
    if (mixing() && k < 0)
        return mix_stations(s);
    if (k >= 0 && !plan) {                     /* asked for: it starts on the next bar (a build's drop four bars on) */
        s[n].at = 1, s[n++].kind = (uint8_t)k;
        if (k == PS_BUILD)
            s[n].at = 5, s[n++].kind = PS_DROP;
        return n;
    }
    if (part)                                  /* the groove's next part, and the auto-DJ's plan on past it */
        s[n].at = 1, s[n++].kind = (uint8_t)k;
    if (en_sec == EN_SEC_BUILD && en_sec_bars) {
        s[n].at = en_sec_bars, s[n++].kind = PS_DROP;
        return n;
    }
    if (ui.dj_on && ui.dj_len != 4) {          /* the auto-DJ's plan, the way this groove ends: the breakdown, the build (unless it goes straight to the drop), the drop */
        const int by_hand = k == PS_BREAK && ui.dj_way == DJ_WAY_ON;   /* SAVE's breakdown in a groove planned to go on: the full way (dj_bar) */
        const int way = by_hand ? DJ_WAY_FULL : ui.dj_way;
        int at = k == PS_BREAK ? 1 : dj_groove_end(DJ_G()) - (int)ui.dj_n + 1;   /* (the DJ asks on a bar; the engine moves on the next bar line) */
        int from = part ? k : ring_now(), b, shown = 0;
        at = at < 1 ? 1 : at;
        if (en_sec == EN_SEC_GROOVE && k != PS_BREAK)   /* the phrases planned in the next part (dj_parts), the first two shown */
            for (b = (int)ui.dj_n + 1; b < DJ_G(); b++)
                if (dj_part_at(b, DJ_G())) {
                    from = NEXT_PART(from);
                    if (shown++ < 2)
                        s[n].at = (int16_t)(b - (int)ui.dj_n + 1), s[n++].kind = (uint8_t)from;
                }
        if (en_sec == EN_SEC_GROOVE && way == DJ_WAY_ON) {   /* no breakdown: the groove goes on in its next part (dj_next_part) */
            s[n].at = (int16_t)at, s[n++].kind = (uint8_t)NEXT_PART(from);
            return n;
        } else if (en_sec == EN_SEC_GROOVE) {
            const int blen = by_hand ? dj_break_len(DJ_G()) : dj_break_bars();
            s[n].at = (int16_t)at, s[n++].kind = PS_BREAK;
            const int pb = k == PS_BREAK ? (en_phrase_bar() + 1) % 4 : dj_groove_end(DJ_G()) % 4;   /* its first bar in the phrase (a groove counts from a phrase's first) */
            at += way == DJ_WAY_FULL ? dj_full_bars(blen, pb) : blen;
        } else if (en_sec == EN_SEC_BREAK) {
            at = dj_break_bars() - (int)ui.dj_n + 1;
            at = at < 1 ? 1 : at;
        } else {
            return n;
        }
        if (way != DJ_WAY_SHORT) {
            s[n].at = (int16_t)at, s[n++].kind = PS_BUILD;
            at += 4;
        }
        s[n].at = (int16_t)at, s[n++].kind = PS_DROP;
    }
    return n;
}

static void append(char *t, int *j, const char *q)
{
    while (*q)
        t[(*j)++] = *q++;
    t[*j] = 0;
}

static void plan_bar(const station_t *st, int n, int now, int32_t y, int32_t x0)   /* a bar a segment in its section's colour, a tick where one starts; y is the segments' top */
{
    const int32_t ppb = 12;
    int b, j;
    for (b = 0; b < 20; b++) {
        int kind = now;
        for (j = 0; j < n; j++)
            if (st[j].at <= b)
                kind = st[j].kind == PS_DROP ? PS_GROOVE : st[j].kind;
        cv_rect(x0 + b * ppb, y, ppb - 1, 2, mix(K_BG, PS_COL[kind], kind == PS_BREAK ? 8 : 12));
    }
    for (j = 0; j < n; j++)
        cv_rect(x0 + st[j].at * ppb - 1, y - 2, 2, 4, PS_COL[st[j].kind]);
}

static int draw_rail(int32_t y)                /* a page's header: the sections sure to come, a bar a segment, stepping on the bar */
{
    station_t st[PS_MAX];
    const int n = play_stations(st), now = ring_now();
    if (!n)
        return 0;
    plan_bar(st, n, now, y, 0);
    return 1;
}

static void draw_section_row(int plan)          /* plan: the auto-DJ's plan thin under the row (PERFORM draws its own) */
{
    station_t st[PS_MAX];
    const int n = play_stations(st), now = ring_now();
    const int32_t y = PL_TEXT_Y;
    int32_t x = cv_text(4, y, &FONT_XS, PS_NAME[now], PS_COL[now]);
    int k;
    if (now == PS_BUILD)                       /* the build names its move: "BUILD SWEEP" */
        x = cv_text(x + 5, y, &FONT_XS, BM_NAME[en_build_move % EN_NBM], PS_COL[now]);
    if (n) {                                   /* the next section sure to come, and when: "> DROP IN 3", "> BREAK NEXT BAR" */
        char t[24], num[3] = {0, 0, 0};
        int j = 0, name_end;
        append(t, &j, "> ");
        append(t, &j, st[0].kind == PS_DROP ? DM_NAME[en_drop_move % EN_NDM] : PS_NAME[st[0].kind]);   /* a drop by its move: "> HALF TIME IN 3" */
        name_end = j;
        if (st[0].at <= 1) {
            append(t, &j, " NEXT BAR");
        } else {
            num[0] = (char)('0' + st[0].at / 10 % 10), num[1] = (char)('0' + st[0].at % 10);
            append(t, &j, " IN ");
            append(t, &j, st[0].at >= 10 ? num : num + 1);
        }
        if (x + 8 + text_w(&FONT_XS, t) > TIMER_X - 4)   /* short of the timer: the name alone, the header counting the bars */
            t[name_end] = 0;
        cv_text(x + 8, y, &FONT_XS, t, PS_COL[st[0].kind]);
        if (st[0].at <= 1)                     /* coming on the bar line: framed, the frame closing to it */
            cv_frame_closing(x + 4, y, text_w(&FONT_XS, t) + 7, 12, PS_COL[st[0].kind]);
    }
    if (plan && ui.dj_on && n)                 /* the auto-DJ's plan, thin under the row */
        plan_bar(st, n, now, PL_PLAN_Y, 4 - (en_playing ? (int32_t)(en_drum_pos & 15u) * 12 / 16 : 0));
    if (!en_playing) {                         /* stopped: the way in, in the timer's place */
        static const char PP[] = "PRESS PLAY";
        if ((plat_ms() / 400u) % 2u == 0u)
            cv_text(236 - text_w(&FONT_XS, PP), y, &FONT_XS, PP, RGB(61, 255, 110));
        return;
    }
    for (k = 0; k < 16; k++) {                 /* the timer: the bar's sixteen steps, the beats taller, the step now lit */
        const int32_t tx = TIMER_X + k * 4, on = k == (int)(en_drum_pos & 15u), beat = k % 4 == 0;
        cv_rect(tx, y + (beat ? 3 : 5), 2, beat ? 7 : 5, on ? STYLE_COL : beat ? K_DIM : K_LINE);
    }
}

/* ------------------------------------------------------------- the scene --- */
#include "scene.c"

static void draw_chord_sign(int32_t y0)   /* the chord's name on a sign over the city */
{
    char nm[16];
    int pcs[EN_NPAD + 1], k;
    int32_t w;
    pcs[0] = en_chord_root;
    for (k = 0; k < EN_NPAD; k++)
        pcs[k + 1] = en_chord[k] % 12;
    en_chord_name(pcs, EN_NPAD + 1, nm);
    w = text_w(&FONT_B, nm);
    cv_round(120 - w / 2 - 7, y0 + 6, w + 14, 24, 3, K_BG);   /* (the frame's cut corners: the city shows past them) */
    cv_frame(120 - w / 2 - 7, y0 + 6, w + 14, 24, mix(K_BG, STYLE_COL, 10));
    text_c(120, y0 + 10, &FONT_B, nm, K_TEXT);
}

/* The output meter along the scene's foot reads the output as it goes into the soft clip: 0 dB is the clip's full scale, and
 * over it the clip is rounding the signal. The bar is the level averaged over about 300 ms (the loudness heard); a segment
 * held for a second is the peak (the headroom). Segments of 2 dB from -30 dB to +6 dB: the style's colour, lighter from
 * -6 dB, white over 0 dB, with ticks over the strip at -18, -12, -6 and 0 dB. The scene shows dimmed through the segments
 * not lit. The square at the end lights white while the clip takes more than 1 dB off a peak. */
#define OM_SEGS 18
#define OM_H 6
#define OM_X 6
#define OM_PITCH 12                            /* a segment and its gap */
#define OM_DB_LO (-30.0f)
#define OM_LIM_DB 2.0f                         /* the lamp: the limiter takes more than this (dB) */
static int om_seg(float db)                    /* the segment a level falls in: -1 under the scale */
{
    const int k = db <= OM_DB_LO ? -1 : (int)((db - OM_DB_LO) * 0.5f);
    return k > OM_SEGS - 1 ? OM_SEGS - 1 : k;
}

static void draw_out_meter(int32_t y)
{
    static const int8_t TICK_DB[4] = {-18, -12, -6, 0};
    static int peak = -1, clip;
    static uint32_t peak_ms, clip_ms;
    const uint32_t now = plat_ms();
    const float pk = en_out_pk, ms = en_out_ms;
    const int lvl = en_playing && ms > 1e-6f ? om_seg(3.0103f * fm_log2f(ms)) : -1;    /* (10 log10 = 3.01 log2) */
    const int p = en_playing && pk > 0.03f ? om_seg(6.0206f * fm_log2f(pk)) : -1;     /* (20 log10 = 6.02 log2) */
    const uint16_t body = mix(K_BG, STYLE_COL, 12), hot = mix(STYLE_COL, K_TEXT, 7);
    int k;
    if (p >= peak || now - peak_ms > 1000u)
        peak = p, peak_ms = now;
    if (en_playing && en_lim_gr > OM_LIM_DB)
        clip = 1, clip_ms = now;
    else if (now - clip_ms > 600u)
        clip = 0;
    cv_tint(OM_X - 1, y - 1, 240 - 2 * (OM_X - 1), OM_H + 2, K_BG, 6);
    for (k = 0; k < 4; k++)
        cv_rect(OM_X + (TICK_DB[k] - (int)OM_DB_LO) / 2 * OM_PITCH - 1, y - 4, 1, 2, TICK_DB[k] ? mix(K_BG, K_TEXT, 8) : K_TEXT);
    for (k = 0; k < OM_SEGS; k++) {
        const int32_t x = OM_X + k * OM_PITCH;
        const int edge = (int)OM_DB_LO + 2 * k;  /* the segment's bottom, dB */
        const uint16_t c = edge >= 0 ? K_TEXT : edge >= -6 ? hot : body;
        if (k == peak)
            cv_rect(x, y, OM_PITCH - 1, OM_H, edge >= 0 ? K_TEXT : edge >= -6 ? mix(STYLE_COL, K_TEXT, 11) : STYLE_COL);
        else if (k <= lvl)
            cv_rect(x, y, OM_PITCH - 1, OM_H, c);
        else
            cv_tint(x, y, OM_PITCH - 1, OM_H, K_BG, 8);
    }
    if (clip)
        cv_rect(240 - OM_X - OM_H, y, OM_H, OM_H, K_TEXT);
    else
        cv_tint(240 - OM_X - OM_H, y, OM_H, OM_H, K_TEXT, 3);
}

static void draw_backdrop(void)                /* behind a page's own graph: the scene, still, at a quarter of its light */
{
    draw_scene(PL_SCN_Y, 1);                   /* (where the Play screen has it, so the picture stays put when the page changes) */
}

/* E1: for a moment after the style changes, the style picker: the style's scene full width where the Play screen
 * has it, moving; its name large on a see-through band over the scene's foot; slivers of the styles before and after
 * at the edges, dimmed; along the top, where it sits among the eight */
#define CR_SLIVER 7                            /* a neighbour's sliver, in cells */
#define CR_BAND_H 44                           /* the name's band: the name, and under it the piece's title in marker */
#define CR_TAB_H 14                            /* the tab on the band's rule: the piece and its tempo, or NEXT BAR */
static void draw_crate(void)                    /* the style picker: the style coming (turned while playing, it waits for the bar) or the one just come */
{
    const int ga = style_ahead(), g = ui.genre_q ? ui.genre_q - 1 : ga < EN_NGENRE ? ga : 0, pos = en_style_pos(g);
    const uint16_t gc = STYLE_ACC[g];
    const int32_t band = PL_SCN_Y + SCN_H * 2 - CR_BAND_H, sw = CR_SLIVER * 2;
    char t[24];
    int n = 0, j;
    const char *q = now_name();
    cv_begin(240, MAIN_H, K_BG);
    draw_scene_of(g, PL_SCN_Y, 0);
    scn_columns(en_style_at(pos - 1), SCN_W - CR_SLIVER, SCN_W, 0, PL_SCN_Y);   /* the style before on the knob, its right edge */
    scn_columns(en_style_at(pos + 1), 0, CR_SLIVER, 240 - sw, PL_SCN_Y);         /* the style after, its left edge */
    cv_tint(0, PL_SCN_Y, sw, SCN_H * 2, K_BG, 8);
    cv_tint(240 - sw, PL_SCN_Y, sw, SCN_H * 2, K_BG, 8);
    cv_rect(sw, PL_SCN_Y, 2, SCN_H * 2, K_BG);
    cv_rect(240 - sw - 2, PL_SCN_Y, 2, SCN_H * 2, K_BG);
    cv_tint(sw + 2, band, 240 - 2 * sw - 4, CR_BAND_H, K_BG, 11);   /* the name's band: dark, the scene still showing through */
    cv_rect(sw + 2, band, 240 - 2 * sw - 4, 1, gc);
    cv_text(sw + 8, band + 4, &FONT_M, en_genre_name(g), gc);   /* (its capitals band + 5 .. 24: the middle of the band under its rule) */
    if (ui.genre_q) {                          /* chosen: its state, in place of the piece, on a tab over the rule's right end (FOOTWORK fills the name's line) */
        char c[12] = "CUEING";
        int32_t nw, tx;
        if (ui.genre_at) {                     /* locked: the bars to go, while there are any (past its bar it waits on a store: NEXT BAR) */
            const int left = sel_bars_left(ui.genre_at);
            j = 0;
            append(c, &j, left > 0 ? "IN " : "NEXT BAR");
            if (left > 0) {
                itoa_u((uint32_t)left, c + j);
                while (c[j])
                    j++;
                append(c, &j, left == 1 ? " BAR" : " BARS");
            }
        }
        nw = text_w(&FONT_XS, c), tx = 240 - sw - 12 - nw;
        cv_tint(tx - 1, band - CR_TAB_H, nw + 9, CR_TAB_H, K_BG, 11);
        if (ui.genre_at) {                     /* locked: the tab filled in the style's colour */
            cv_rect(tx, band - CR_TAB_H + 1, nw + 7, 12, gc);
            cv_text(tx + 4, band - CR_TAB_H + 1, &FONT_XS, c, K_BG);
        } else {                               /* resting: framed, a line along its foot filling until it locks */
            const uint32_t rest = plat_ms() - ui.genre_t;
            cv_frame(tx, band - CR_TAB_H + 1, nw + 7, 12, gc);
            cv_rect(tx, band - CR_TAB_H + 12, (nw + 7) * (int32_t)(rest < SEL_REST_MS ? rest : SEL_REST_MS) / (int32_t)SEL_REST_MS, 1, K_TEXT);
            cv_text(tx + 4, band - CR_TAB_H + 1, &FONT_XS, c, gc);
        }
    } else {
        while (*q && n < 6)                    /* the piece and its tempo: "H01  142 BPM" */
            t[n++] = *q++;
        t[n++] = ' ', t[n++] = ' ';
        itoa_u((uint32_t)en_par_now(P_TEMPO), t + n);
        while (t[n])
            n++;
        t[n++] = ' ', t[n++] = 'B', t[n++] = 'P', t[n++] = 'M', t[n] = 0;
        cv_tint(240 - sw - 13 - text_w(&FONT_XS, t), band - CR_TAB_H, text_w(&FONT_XS, t) + 9, CR_TAB_H, K_BG, 11);
        cv_text(240 - sw - 8 - text_w(&FONT_XS, t), band - CR_TAB_H + 1, &FONT_XS, t, K_TEXT);
    }
    cv_text(sw + 8, band + 26, &FONT_MK, ui.genre_q ? en_piece_title_g(g, 0) : piece_title(), K_TEXT);   /* the piece's title in marker, under the name (a style coming: its first piece's) */
    cv_text(4, 1, &FONT_XS, "STYLE", K_DIM);   /* along the top: every style, this one lit (the one playing marked), and its number */
    for (j = 0; j < EN_NGENRE; j++)              /* (in the knob's order) */
        cv_rect(120 - EN_NGENRE * 5 + j * 10, 5, 8, 3, en_style_at(j) == g ? gc : en_style_at(j) == proj.genre ? K_DIM : K_LINE);
    j = 0;
    if (pos + 1 >= 10)
        t[j++] = (char)('0' + (pos + 1) / 10);
    t[j++] = (char)('0' + (pos + 1) % 10), t[j++] = '/';
    if (EN_NGENRE >= 10)
        t[j++] = (char)('0' + EN_NGENRE / 10);
    t[j++] = (char)('0' + EN_NGENRE % 10), t[j] = 0;
    cv_text(236 - text_w(&FONT_XS, t), 1, &FONT_XS, t, K_DIM);
    band_blit(MAIN_Y);
}

/* the white label: a piece come in (label_show, ui.c), its title written in marker on the record's round label over
 * the scene; in over an eighth of a second, held, dissolved by two and a half; a glint going round the grooves */
#define LB_IN 120u
#define LB_HOLD 2200u
#define LB_END 2500u
#define LB_R 64                                  /* the record */
#define LB_PAPER_R 54                            /* its label */
#define LB_VINYL RGB(10, 10, 12)
#define LB_GROOVE RGB(27, 28, 33)
#define LB_GLINT RGB(90, 93, 102)
#define LB_PAPER RGB(232, 226, 210)
#define LB_INK RGB(25, 27, 34)
#define LB_META RGB(109, 103, 89)
#define LB_STAMP mix(STYLE_COL, LB_INK, 6)           /* rubber-stamp ink: the style's colour, darkened */

static int32_t isqrt_i(int32_t v)
{
    int32_t r = 0;
    while ((r + 1) * (r + 1) <= v)
        r++;
    return r;
}
static void lb_disc(int32_t cx, int32_t cy, int32_t r, int32_t sx, uint16_t c)   /* sx: its width in 64ths (64 round, less as it turns over) */
{
    int32_t y;
    for (y = -r; y <= r; y++) {
        const int32_t w = isqrt_i(r * r - y * y + r) * sx / 64;
        cv_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}
static void lb_grooves(int32_t cx, int32_t cy, int32_t r0, int32_t r1, int32_t sx, int dir)   /* rings every third pixel, lit within ~12 degrees of dir (32 steps a turn); sx as lb_disc's */
{
    static const int8_t DIR[32][2] = {{64, 0}, {63, 12}, {59, 24}, {53, 36}, {45, 45}, {36, 53}, {24, 59}, {12, 63}, {0, 64},
                                      {-12, 63}, {-24, 59}, {-36, 53}, {-45, 45}, {-53, 36}, {-59, 24}, {-63, 12}, {-64, 0},
                                      {-63, -12}, {-59, -24}, {-53, -36}, {-45, -45}, {-36, -53}, {-24, -59}, {-12, -63}, {0, -64},
                                      {12, -63}, {24, -59}, {36, -53}, {45, -45}, {53, -36}, {59, -24}, {63, -12}};
    const int32_t gc = DIR[dir & 31][0], gs = DIR[dir & 31][1];
    int32_t k, a;
    int j;
    for (k = r0; k < r1; k += 3)
        for (a = -k; a <= k; a++) {
            const int32_t b = isqrt_i(k * k - a * a);
            const int32_t p[4][2] = {{a, b}, {a, -b}, {b, a}, {-b, a}};   /* (both ways round, so the steep parts join up) */
            for (j = 0; j < 4; j++)
                cv_pset(cx + p[j][0] * sx / 64, cy + p[j][1], (p[j][0] * gc + p[j][1] * gs) * 50 > k * 64 * 48 ? LB_GLINT : LB_GROOVE);
        }
}
static int lb_lines(const char *s, char ln[2][24])   /* the title in lines of at most 92 px, then into two (the last word or words on the second) */
{
    char w[24];
    int n = 0, i = 0, j;
    ln[0][0] = ln[1][0] = 0;
    for (;;) {
        int k = 0;
        while (s[i] == ' ')
            i++;
        if (!s[i])
            break;
        while (s[i] && s[i] != ' ' && k < 23)
            w[k++] = s[i++];
        w[k] = 0;
        {
            char t[48];
            int m = 0;
            for (j = 0; n && ln[n - 1][j]; j++)
                t[m++] = ln[n - 1][j];
            if (n)
                t[m++] = ' ';
            for (j = 0; w[j]; j++)
                t[m++] = w[j];
            t[m] = 0;
            if (n && text_w(&FONT_MK, t) <= 92 && m < 24) {
                for (j = 0; j <= m; j++)
                    ln[n - 1][j] = t[j];
            } else if (n < 2) {
                for (j = 0; j <= k; j++)
                    ln[n][j] = w[j];
                n++;
            } else {                           /* a third line: onto the second */
                int e = 0;
                while (ln[1][e])
                    e++;
                if (e + 1 + k < 24) {
                    ln[1][e++] = ' ';
                    for (j = 0; j <= k; j++)
                        ln[1][e + j] = w[j];
                }
            }
        }
    }
    return n;
}
/* beside the label while a piece is cued: on the left the piece it comes from; on the right its state, as the style
 * picker's tab: CUEING framed with a line filling along its foot until it locks, then filled, the bars to go */
#define LB_SIDE_W 46
static void draw_label_cue(int32_t cy)
{
    const int32_t lx = 5, rx = 240 - 5 - LB_SIDE_W, y = cy - 14, h = 28;
    char c[8];
    int left;
    cv_tint(lx, y, LB_SIDE_W, h, K_BG, 11);
    text_c(lx + LB_SIDE_W / 2, y + 1, &FONT_XS, "FROM", K_DIM);
    text_c(lx + LB_SIDE_W / 2, y + 14, &FONT_XS, now_name(), K_TEXT);
    cv_tint(rx, y, LB_SIDE_W, h, K_BG, 11);
    if (!ui.piece_at) {
        const uint32_t rest = plat_ms() - ui.piece_t;
        cv_frame(rx, y, LB_SIDE_W, h, STYLE_COL);
        text_c(rx + LB_SIDE_W / 2, y + 8, &FONT_XS, "CUEING", STYLE_COL);
        cv_rect(rx, y + h - 1, LB_SIDE_W * (int32_t)(rest < SEL_REST_MS ? rest : SEL_REST_MS) / (int32_t)SEL_REST_MS, 1, K_TEXT);
        return;
    }
    left = sel_bars_left(ui.piece_at);
    c[0] = 'I', c[1] = 'N', c[2] = ' ';
    itoa_u((uint32_t)(left > 0 ? left : 1), c + 3);
    cv_rect(rx, y, LB_SIDE_W, h, STYLE_COL);
    text_c(rx + LB_SIDE_W / 2, y + 1, &FONT_XS, c, K_BG);
    text_c(rx + LB_SIDE_W / 2, y + 14, &FONT_XS, left == 1 ? "BAR" : "BARS", K_BG);
}

static void draw_label(void)
{
    const uint32_t t = plat_ms() - label_t0;
    const int32_t cx = 120, cy = PL_CITY_Y + PL_CITY_H / 2, r = LB_PAPER_R;
    const uint16_t stamp = LB_STAMP;
    const int cued = piece_cued(), lp = cued ? ui.piece_q - 1 : proj.piece;
    const int16_t *par = cued ? proj.slot[lp].par : proj.par;   /* (a piece cued: as it was left; the one playing: as it is) */
    const uint16_t pool = cued ? proj.slot[lp].pool : proj.pool;
    const char *nm = piece_name(lp), *mn = pool == EN_MODE_POOL[par[P_MODE]] ? EN_MODE_NAME[par[P_MODE]] : "Custom";
    char ln[2][24], m[24];
    int n, j, k = 0;
    int32_t w;
    if (!label_t0 || plat_ms() < label_t0)
        return;
    if (t >= LB_END && !cued) {
        label_t0 = 0;
        return;
    }
    cv_fade = (uint8_t)(t < LB_IN ? t * 16u / LB_IN : t < LB_HOLD || cued ? 16u : (LB_END - t) * 16u / (LB_END - LB_HOLD));
    lb_disc(cx, cy, LB_R, 64, LB_VINYL);
    lb_grooves(cx, cy, r + 3, LB_R - 1, 64, (int)(t * 32u / 1800u));   /* (the glint once round in 1.8 s) */
    lb_disc(cx, cy, r, 64, LB_PAPER);
    lb_disc(cx, cy, 2, 64, LB_VINYL);            /* the spindle hole */
    text_c(cx, cy - r + 4, &FONT_XS, "DUBPLATE", stamp);
    n = lb_lines(en_piece_title_g(proj.genre, lp), ln);
    for (j = 0; j < n; j++)                      /* the title above the hole */
        text_c(cx, cy - 6 - n * 13 + j * 13, &FONT_MK, ln[j], LB_INK);
    w = text_w(&FONT_B, nm) + 6;                 /* below it, the piece stamped, and its tempo and key: "136 / E AEO" */
    cv_frame(cx - w / 2, cy + 7, w, 16, stamp);
    cv_text(cx - w / 2 + 3, cy + 7, &FONT_B, nm, stamp);
    itoa_u((uint32_t)par[P_TEMPO], m);
    while (m[k])
        k++;
    m[k++] = ' ', m[k++] = '/', m[k++] = ' ';
    for (j = 0; j < 3 && EN_NOTE_NAME[par[P_ROOT]][j]; j++)
        m[k++] = EN_NOTE_NAME[par[P_ROOT]][j];
    m[k++] = ' ';
    for (j = 0; j < 3 && mn[j]; j++)
        m[k++] = mn[j] >= 'a' && mn[j] <= 'z' ? (char)(mn[j] - 32) : mn[j];
    m[k] = 0;
    text_c(cx, cy + 26, &FONT_XS, m, LB_META);
    if (cued)
        draw_label_cue(cy);
    cv_fade = 16;
}

/* the FLIP card: for two seconds after a FLIP, over the dimmed scene, the record turning over to its other side (the side's
 * letter stamped on its label), and beside it what changed, a row at a time like a sleeve's track list; then it
 * dissolves. The section row stays as the Play screen has it. */
#define FL_TURN 360u                             /* the turn over */
#define FL_ROW 110u                              /* a row more each */
#define FL_OUT 1700u                             /* dissolving from here to the end */
#define FL_LONG 2000u                            /* (flip_until's) */
#define FL_ROWS_Y 25                             /* the rows under the heading and its rule, a row each 17 */
#define FL_ROW_H 17
#define FL_R 50                                  /* the record, and its label */
#define FL_LABEL_R 22
static void draw_flip_card(void)
{
    const uint32_t t = FL_LONG - (flip_until - plat_ms());
    const int32_t cx = 62, cy = PL_CITY_Y + PL_CITY_H / 2, lx = 122;
    const float turn = t < FL_TURN ? (float)t / (float)FL_TURN : 1.0f;
    const float c = fm_cosf(turn * 3.14159f);
    const int32_t sx = (int32_t)((c < 0.0f ? -c : c) * 64.0f + 0.5f);
    const int side = turn < 0.5f ? !flip_side : flip_side;   /* (the old side up until the record is edge on) */
    const int32_t top = PL_CITY_Y + (PL_CITY_H - (FL_ROWS_Y + (int32_t)flip_n * FL_ROW_H)) / 2;
    int i;
    cv_begin(240, MAIN_H, K_BG);
    draw_backdrop();
    cv_rect(0, 0, 240, PL_ROW_H, K_BG);
    draw_section_row(1);
    cv_fade = (uint8_t)(t < FL_OUT ? 16u : (FL_LONG - t) * 16u / (FL_LONG - FL_OUT));
    lb_disc(cx, cy, FL_R, sx, LB_VINYL);
    lb_grooves(cx, cy, FL_LABEL_R + 3, FL_R - 1, sx, (int)(t * 32u / 1800u));
    lb_disc(cx, cy, FL_LABEL_R, sx, LB_PAPER);
    if (sx > 44) {                               /* face on enough to read: the side, stamped over the spindle */
        const char l[2] = {side ? 'B' : 'A', 0};
        const uint16_t stamp = LB_STAMP;
        cv_frame(cx - 9, cy - 19, 19, 16, stamp);
        text_c(cx, cy - 19, &FONT_B, l, stamp);
        lb_disc(cx, cy, 2, 64, LB_VINYL);
    }
    cv_text(lx, top, &FONT_B, "FLIPPED", STYLE_COL);   /* the list: its heading and a short rule, then a row a change */
    cv_rect(lx, top + 19, 24, 2, STYLE_COL);
    for (i = 0; i < flip_n; i++)                 /* a row: what, dim, and on its baseline what it is now (in the small face when the big one runs off) */
        if (t >= FL_TURN / 2u + (uint32_t)i * FL_ROW) {
            const int32_t y = top + FL_ROWS_Y + i * FL_ROW_H, vx = lx + 44;
            const int big = vx + text_w(&FONT_B, flip_to[i]) <= 238;
            cv_text(lx, y + 3, &FONT_XS, flip_what[i], K_DIM);
            cv_text(vx, big ? y : y + 3, big ? &FONT_B : &FONT_XS, flip_to[i], K_TEXT);
        }
    cv_fade = 16;
    band_blit(MAIN_Y);
}

static void draw_play(void)                    /* the whole main area: the TEMPO page, and the pages without a picture of their own */
{
    cv_begin(240, MAIN_H, K_BG);
    if (ui.jst_rec) {                          /* a take: its view over the scene (rec.c) */
        draw_section_row(1);
        draw_take(PL_CITY_Y);
        take_fold = 0;
        band_blit(MAIN_Y);
        return;
    }
    draw_scene(PL_SCN_Y, 0);
    cv_band(0, MAIN_H);                        /* (the whole canvas again) */
    cv_rect(0, 0, 240, PL_ROW_H, K_BG);
    draw_section_row(1);
    draw_parts_row(PL_CITY_Y);
    if (label_t0 && plat_ms() >= label_t0)
        draw_label();                          /* (over the chord's sign, which waits under it) */
    else
        draw_chord_sign(PL_CITY_Y + PARTS_ROW_H);
    draw_out_meter(PL_CITY_Y + PL_CITY_H - OM_H);
    band_blit(MAIN_Y);
}

/* ------------------------------------------------------------- PERFORM --- */
/* PERFORM (HOME again) draws the composer's plan as a route over the scene. The line runs a bar a step in the colours
 * of the sections it passes through. Where a section starts there is a station: its name over the line, its move or
 * its length under it. A fill, a special or a FLIP is a square on its bar, and a dot for now rides through the bar,
 * a ring round it on each beat. Under the line, what lands on the next bar line waits in a frame that closes to it,
 * and on the right is how the groove ends. The eight tracks' meters stand on the scene's floor, a quiet track's name
 * dimmed. Under them are the effects on (one held down framed), the voice the keys play, and the mood. The scene stands
 * where the Play screen has it, so HOME changes only what is over it. All that is over the scene has a dark ring a pixel
 * wide round its shape, so the picture shows between. */
#define PF_ROW_H 14                            /* the section row (no plan under it: the route is the plan) */
#define PF_LINE_Y 30                           /* the route: 2 px tall, from x 8, a bar each 10 px */
#define PF_X0 8
#define PF_PPB 10
#define PF_BARS 23
#define PF_NEXT_Y 48                           /* what lands on the next bar line */
#define PF_METER_Y 84                          /* the meters: seven segments of 2 px, a 1 px seam between */
#define PF_NAME_Y 104
#define PF_FX_Y 117
#define PF_MOOD_Y 129
enum { PF_FILL, PF_SPECIAL, PF_FLIP, PF_WAVE };
#define PF_NITEM 6                             /* the most next-bar items at once: a fill, a special, the pooled FLIPs, the auto-DJ's fill; in a mix, its
                                                * next waves */

typedef struct {
    int8_t rel;                                /* bars from the start of this bar: 0 playing now, 1 on the next bar line */
    uint8_t kind;                              /* PF_* */
    const char *name;
} pf_item_t;

static int32_t text_ring(int32_t x, int32_t y, const char *s, uint16_t c)   /* small text over the scene, ringed in dark */
{
    static const int8_t D[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    int k;
    for (k = 0; k < 8; k++)
        cv_text(x + D[k][0], y + D[k][1], &FONT_XS, s, K_BG);
    return cv_text(x, y, &FONT_XS, s, c);
}
static void rect_ring(int32_t x, int32_t y, int32_t w, int32_t h)   /* the scene darkened in a 1 px ring round a w x h shape */
{
    cv_tint(x - 1, y - 1, w + 2, 1, K_BG, 12);
    cv_tint(x - 1, y + h, w + 2, 1, K_BG, 12);
    cv_tint(x - 1, y, 1, h, K_BG, 12);
    cv_tint(x + w, y, 1, h, K_BG, 12);
}
static uint16_t pf_col(int kind) { return kind == PF_FILL ? K_PULSE : kind == PF_SPECIAL ? KC_BUILD : kind == PF_WAVE ? mx_col() : STYLE_COL; }   /* (the SAVE map's colours) */
static uint16_t sec_text_col(int k) { return k == PS_BREAK ? K_FROST : PS_COL[k]; }   /* (a name in the break's slate is too dark to read) */

static int pf_items(pf_item_t *it)             /* the one-bar items, nearest first: a fill asked for or playing, a special playing, FLIPs pooled, the auto-DJ's last-bar fill */
{
    static const char *const FLIPS[4] = {"FLIP", "FLIP", "FLIP X2", "FLIP X3"};
    const int to_end = dj_groove_end(DJ_G()) - (int)ui.dj_n;
    int n = 0, i;
    if (ui.fill_q)
        it[n].rel = (int8_t)!(ui.fill_q & FILL_NOW), it[n].kind = PF_FILL, it[n++].name = FILL_NAME[((ui.fill_q & 15) - 1) % NFILL];
    for (i = 0; i < 3 && n < PF_NITEM; i++)
        if (ui.sp_mask == FXB(SPECIAL[i].fx))
            it[n].rel = 0, it[n].kind = PF_SPECIAL, it[n++].name = SPECIAL[i].name;
    if (ui.flip_taps && n < PF_NITEM)
        it[n].rel = 1, it[n].kind = PF_FLIP, it[n++].name = FLIPS[ui.flip_taps & 3];
    if (n < PF_NITEM && !mixing() && ui.dj_on && ui.dj_len != 4 && ui.dj_fk && en_sec == EN_SEC_GROOVE && !en_sec_req && to_end >= 2 && to_end < PF_BARS)
        it[n].rel = (int8_t)to_end, it[n].kind = PF_FILL, it[n++].name = FILL_NAME[(ui.dj_fk - 1) % NFILL];
    if (mixing() && !mx.cut) {                 /* a mix: the incoming waves on the nearest line still to come */
        int near = 255, g;
        for (g = 0; g < PS_N; g++)
            if (MX_WAVE(g) && !(mx.over >> g & 1u) && mx.line[g] != MX_LAND && mx.line[g] < near)
                near = mx.line[g];
        for (g = 0; g < PS_N && near != 255 && n < PF_NITEM; g++)
            if (MX_WAVE(g) && !(mx.over >> g & 1u) && mx.line[g] == near)
                it[n].rel = (int8_t)(mx_start_at() + near), it[n].kind = PF_WAVE, it[n++].name = MX_WAVE_NAME[g];
    }
    return n;
}

#define PF_JUNCTION_DY 14                      /* the incoming piece's line, under the route */
static int32_t pf_x(int bars) { return PF_X0 + (bars < 0 ? 0 : bars > PF_BARS ? PF_BARS : bars) * PF_PPB; }   /* a bar's x on the route, held to it */

static void pf_slant(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* a 2 px line from (x0, y0) to (x1, y1), x1 > x0, ringed in dark */
{
    int32_t x, pass;
    for (pass = 0; pass < 2; pass++)
        for (x = x0; x <= x1; x++) {
            const int32_t yy = y0 + (y1 - y0) * (x - x0) / (x1 - x0);
            if (pass)
                cv_rect(x, yy, 1, 2, c);
            else
                cv_tint(x - 1, yy - 1, 3, 4, K_BG, 12);
        }
}

/* A mix on the route, as a junction: the incoming piece's line leaves the route where the span starts, runs under it and joins it on the
 * landing (the landing's station names the piece). A wave is a dot on it at its bar, filled once it is over. Drawn before the stations,
 * so their names stand over it. */
static void pf_junction(int32_t y)
{
    const int s = mx_start_at(), land = s + mx.bars;
    const unsigned to = (unsigned)(mx.over & ~mx.old);
    const int32_t yi = y + PF_JUNCTION_DY, xs = pf_x(s), xl = pf_x(land);
    const int32_t x0 = xs + (s > 0 ? 6 : 0), x1 = land <= PF_BARS ? xl - 6 : xl;
    const uint16_t c = mx_col();
    int stack[PF_BARS] = {0}, g;
    if (s > 0)                                 /* the branch off the route */
        pf_slant(xs, y, x0, yi, c);
    if (x1 > x0) {
        rect_ring(x0, yi, x1 - x0, 2);
        cv_rect(x0, yi, x1 - x0, 2, c);
    }
    if (land <= PF_BARS)                       /* the join */
        pf_slant(x1, yi, xl, y, c);
    for (g = 0; g < PS_N; g++) {               /* the waves: a dot each at its bar, side by side on a shared bar */
        const int b = mx.line[g] == MX_LAND ? land : s + mx.line[g], on = to >> g & 1u;
        int32_t dx;
        if (!MX_WAVE(g) || b < 0 || b >= PF_BARS)
            continue;
        dx = pf_x(b) + stack[b]++ * 6;
        rect_ring(dx, yi - 2, 5, 6);
        cv_rect(dx, yi - 2, 5, 6, on ? c : K_BG);
        if (!on)
            cv_frame(dx, yi - 2, 5, 6, c);
    }
}

static int32_t pf_junction_key(int32_t y, int32_t below)   /* the key moment to come: the key the bass brings ("F PHR") over its dot, in the row under
                                                           * the route; returns that row's right edge, as `below` */
{
    const int b = mx_start_at() + (mx.line[PS_BASS] == MX_LAND ? mx.bars : mx.line[PS_BASS]);
    const int32_t x = pf_x(b);
    char t[12];
    if (((mx.over & ~mx.old) >> PS_HARM & 1u) || b < 0 || b >= PF_BARS)
        return below;
    mx_key_name(t);
    return x > below + 4 && x + text_w(&FONT_XS, t) <= 238 ? text_ring(x, y + 3, t, mx_col()) : below;
}

static void pf_route(void)
{
    static const char *const WAY[4] = {"FULL BREAKDOWN", "SHORT BREAK", "2-BAR BREAK", "NO BREAK"};   /* (DJ_WAY_*) */
    station_t st[PS_MAX];
    pf_item_t it[PF_NITEM];
    const int n = play_stations(st), ni = pf_items(it), now = ring_now();
    const int32_t y = PF_LINE_Y;
    int32_t above = 0, below = 0, qx = PF_X0, nx;
    int r, j, stack[PF_BARS] = {0};
    char t[24];
    rect_ring(PF_X0, y, PF_BARS * PF_PPB, 2);
    for (r = 0; r < PF_BARS; r++) {            /* the line: a bar a step, in the colour of the section it is in (the drop is the groove at full, as plan_bar has it) */
        int kind = now;
        for (j = 0; j < n; j++)
            if (st[j].at <= r)
                kind = st[j].kind == PS_DROP ? PS_GROOVE : st[j].kind;
        cv_rect(PF_X0 + r * PF_PPB, y, PF_PPB, 2, r ? mix(K_BG, PS_COL[kind], 12) : PS_COL[kind]);
    }
    if (mixing())
        pf_junction(y);
    for (j = 0; j < n && st[j].at < PF_BARS; j++) {   /* a station: the section's name over the line, its move or its length under it */
        const int32_t x = PF_X0 + st[j].at * PF_PPB, ax = x + 3 > above + 4 ? x + 3 : above + 4, bx = x + 3 > below + 4 ? x + 3 : below + 4;
        const int k = st[j].kind, len = j + 1 < n ? st[j + 1].at - st[j].at : k == PS_BREAK ? dj_break_bars() : 0;
        const int landing = mixing() && ring_queued() < 0 && j == n - 1;   /* (a mix's last station: the incoming piece lands, by its name) */
        const char *d = k == PS_BUILD ? BM_NAME[en_build_move % EN_NBM] : k == PS_DROP ? DM_NAME[en_drop_move % EN_NDM] : 0;
        const char *name = landing ? piece_name(mx.to) : PS_NAME[k];
        rect_ring(x - 1, y - 4, 2, 10);
        cv_rect(x - 1, y - 4, 2, 10, PS_COL[k]);
        if (ax + text_w(&FONT_XS, name) > 238)   /* (a label that would run off the screen: the station alone) */
            continue;
        above = text_ring(ax, y - 13, name, landing ? mx_col() : sec_text_col(k));
        if (!d && len > 0) {                   /* "4 BARS", "1 BAR" */
            int m = len > 9 ? 2 : 1;
            itoa_u((uint32_t)len, t);
            append(t, &m, len == 1 ? " BAR" : " BARS");
            d = t;
        }
        if (d && bx + text_w(&FONT_XS, d) <= 238)
            below = text_ring(bx, y + 3, d, K_TEXT);
    }
    if (mixing())
        below = pf_junction_key(y, below);
    for (j = 0; j < ni; j++)                   /* a one-bar item ahead: a square over the line in the middle of its bar, two on a bar stacked (a mix's
                                                * waves have their dots on the junction) */
        if (it[j].rel >= 1 && it[j].rel < PF_BARS && it[j].kind != PF_WAVE) {
            const int32_t x = PF_X0 + it[j].rel * PF_PPB + 3, sy = y - 5 - stack[it[j].rel]++ * 5;
            rect_ring(x, sy, 4, 4);
            cv_rect(x, sy, 4, 4, pf_col(it[j].kind));
        }
    nx = PF_X0 + (en_playing ? (int32_t)(en_drum_pos & 15u) * PF_PPB / 16 : 0) + 1;   /* now: a dot riding the bar, a ring round it on each beat */
    rect_ring(nx - 2, y - 2, 5, 6);
    cv_rect(nx - 2, y - 2, 5, 6, sec_text_col(now));
    if (en_playing && (en_drum_pos & 3u) == 0u)
        cv_ring(nx, y + 1, 5, mix(sec_text_col(now), K_BG, 4));
    for (r = 0; r <= 1; r++)                   /* under the line: what plays now, filled; what lands on the next bar line, framed and closing */
        for (j = 0; j < ni; j++)
            if (it[j].rel == r) {
                const int32_t w = text_w(&FONT_XS, it[j].name);
                const uint16_t c = pf_col(it[j].kind);
                rect_ring(qx - 3, PF_NEXT_Y, w + 6, 12);
                if (r == 0) {
                    cv_round(qx - 3, PF_NEXT_Y, w + 6, 12, 2, c);
                    cv_text(qx, PF_NEXT_Y, &FONT_XS, it[j].name, K_BG);
                } else {
                    cv_frame_closing(qx - 3, PF_NEXT_Y, w + 6, 12, c);
                    text_ring(qx, PF_NEXT_Y, it[j].name, c);
                }
                qx += w + 10;
            }
    for (j = 0; j < ni; j++)                   /* the nearest one further on: "ROLL IN 5" */
        if (it[j].rel > 1) {
            int m = 0;
            append(t, &m, it[j].name);
            append(t, &m, " IN ");
            itoa_u((uint32_t)it[j].rel, t + m);
            qx = text_ring(qx, PF_NEXT_Y, t, pf_col(it[j].kind)) + 8;
            break;
        }
    if (ui.dj_on && en_sec == EN_SEC_GROOVE && !mixing()) {   /* how the groove ends, and the round: "FULL BREAKDOWN R1/2" (a mix ends it its own way) */
        int m = 0;
        append(t, &m, WAY[ui.dj_way & 3]);
        if (ui.dj_nr > 1)
            t[m++] = ' ', t[m++] = 'R', t[m++] = (char)('1' + (ui.dj_round < 8 ? ui.dj_round : 7)), t[m++] = '/', t[m++] = (char)('0' + ui.dj_nr), t[m] = 0;
        if (qx < 232 - text_w(&FONT_XS, t))
            text_ring(232 - text_w(&FONT_XS, t), PF_NEXT_Y, t, K_DIM);
    }
}

static void pf_mixer(void)                     /* the eight tracks' meters on the scene's floor; a quiet track (muted, left out, soloed out) only its name, dimmed;
                                                * in a mix, a track come over lights in the incoming piece's colour */
{
    static const char *const TN[EN_NTRACK] = {"KCK", "HAT", "SNR", "PRC", "BAS", "ACD", "PAD", "PLK"};
    static const uint8_t LN[4] = {0, 3, 1, 5};  /* the drum lane that shows a drum track's hits */
    const unsigned recorded = (drums_recorded() ? 15u : 0u) | (proj.par[P_AC_LOCK] ? 1u << EN_TR_ACID : 0u) | (proj.par[P_CM_LOCK] ? 1u << EN_TR_PLUCK : 0u);
    const uint32_t came = mixing() ? mx_tracks(mx.over) : 0u;
    int i, k;
    for (i = 0; i < EN_NTRACK; i++) {
        const int32_t x = 4 + i * 29, cx = x + 13;
        const int quiet = en_trk_quiet >> i & 1u, soloed = ui.trk_s >> i & 1u;
        const uint16_t own = i < 4 ? LANE_COL(LN[i]) : i == EN_TR_DRONE ? K_BASS : i == EN_TR_ACID ? K_ACID : i == EN_TR_PLUCK ? KC_COLOR : K_PAD;
        const uint16_t tc = came >> i & 1u ? mx_col() : own;
        if (!quiet) {
            const float lvl = i == EN_TR_DRONE ? en_bass_level : i == EN_TR_ACID ? en_acid_level : i == EN_TR_PAD ? en_pad_level :
                              i == EN_TR_PLUCK ? en_cm_level : en_drum_glow[LN[i]];
            const int lit = en_playing ? q16(lvl) * 7 / 16 : 0;
            rect_ring(x + 3, PF_METER_Y, 21, 20);
            for (k = 0; k < 7; k++)
                cv_rect(x + 3, PF_METER_Y + 18 - k * 3, 21, 2, k < lit ? tc : mix(K_BG, K_LINE, 10));
        }
        if (recorded >> i & 1u)                /* the player's part (recorded or frozen): a mark over its meter */
            cv_rect(cx - 1, PF_METER_Y - 5, 3, 3, K_ACC);
        if (soloed) {                          /* a solo: its name on a chip in its colour */
            const int32_t w = text_w(&FONT_XS, TN[i]) + 6;
            cv_round(cx - w / 2, PF_NAME_Y, w, 12, 2, tc);
            text_c(cx, PF_NAME_Y, &FONT_XS, TN[i], K_BG);
        } else {
            text_ring(cx - text_w(&FONT_XS, TN[i]) / 2, PF_NAME_Y, TN[i], quiet ? K_DIM : K_TEXT);
        }
    }
}

static void pf_fx(void)                        /* the effects on, each in its kind's colour, one held down framed; on the right the voice the keys play */
{
    const uint64_t held = ui.fx_mask & ~ui.fx_lock & ~ui.af_mask & ~ui.sp_mask;
    const int32_t vx = 236 - text_w(&FONT_XS, JV_NAME[ui.jam_voice % NJV]);
    int32_t x = 22, kx;
    int bit, n = 0;
    text_ring(vx, PF_FX_Y, JV_NAME[ui.jam_voice % NJV], KC_MOVE);
    kx = vx - 4 - text_w(&FONT_XS, "KEYS");
    text_ring(kx, PF_FX_Y, "KEYS", K_DIM);
    text_ring(4, PF_FX_Y, "FX", K_DIM);
    for (bit = 0; bit < 63; bit++)
        if (ui.fx_mask >> bit & 1u) {
            const char *s = FX_LABEL[bit];
            const int32_t w = s ? text_w(&FONT_XS, s) : 0;
            if (!s || !s[0])
                continue;
            if (x + w > kx - 8) {
                text_ring(x, PF_FX_Y, "+", K_DIM);
                break;
            }
            if (held >> bit & 1u) {
                rect_ring(x - 3, PF_FX_Y, w + 5, 12);
                cv_frame(x - 3, PF_FX_Y, w + 5, 12, fx_color(bit));
            }
            text_ring(x, PF_FX_Y, s, fx_color(bit));
            x += w + 9;
            n++;
        }
    if (!n)
        text_ring(x, PF_FX_Y, "NONE", K_DIM);
}

static void pf_mood(void)                      /* the mood (ALGORITHM): CHILL to PEAK in 58 segments, lit from the middle, the middle marked */
{
    const int m = ((int)ui.mood - 50) * 29 / 50;
    char t[8];
    int32_t x;
    text_ring(4, PF_MOOD_Y, "CHILL", ui.mood < 50 ? K_TEXT : K_DIM);
    text_ring(237 - text_w(&FONT_XS, "PEAK"), PF_MOOD_Y, "PEAK", ui.mood > 50 ? K_TEXT : K_DIM);
    itoa_u(ui.mood, t);
    x = 112 - (text_w(&FONT_XS, "MOOD ") + text_w(&FONT_XS, t)) / 2;
    x = text_ring(x, PF_MOOD_Y, "MOOD ", K_DIM);
    text_ring(x, PF_MOOD_Y, t, K_TEXT);
    rect_ring(4, PF_MOOD_Y + 11, 58 * 4 - 1, 3);
    cv_segs(4, PF_MOOD_Y + 11, 58, 3, m < 0 ? 29 + m : 29, m < 0 ? 29 : 29 + m, STYLE_COL, mix(K_BG, K_LINE, 10));
    cv_rect(119, PF_MOOD_Y + 10, 1, 5, K_TEXT);
}

static void draw_perf(void)
{
    cv_begin(240, MAIN_H, K_BG);
    draw_scene(PL_SCN_Y, 0);
    cv_band(0, MAIN_H);
    cv_rect(0, 0, 240, PF_ROW_H, K_BG);
    draw_section_row(0);
    pf_route();
    pf_mixer();
    pf_fx();
    pf_mood();
    band_blit(MAIN_Y);
}
