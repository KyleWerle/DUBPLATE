/* SPDX-License-Identifier: GPL-3.0-only */
/* The header: the page's name, the beat bar, the chips. Part of the unity build: ui.c includes it. */
/* THE HEADER'S EXTRAS: the header has a beat bar along its top (sixteen ticks, the beats taller, the step
 * playing lit) and a thin line along its bottom that brightens on the kick. */
#define PLUCK_COL (th->pluck)                    /* the pluck's colour in the theme */

static void header_extras(void)
{
    const float kg = fm_clampf(en_drum_glow[0], 0.0f, 1.0f);
    const uint16_t cc = mix(K_LINE, K_BASS, 7 + q16(kg) * 9 / 16);
    int i;
    for (i = 0; i < 16; i++) {                   /* the bar's sixteen steps; with AUTO-DJ on they are the frame's top edge (band_blit) */
        const int lit = en_playing && i == (int)en_drum_pos;
        if (ui.dj_on)
            cv_rect(i * 15 + 1, 0, 13, i % 4 ? DJ_FRAME_W : DJ_FRAME_W + 1, lit ? K_TEXT : STYLE_COL);
        else
            cv_rect(i * 15 + 1, 0, 13, i % 4 ? 1 : 2, lit ? K_ACC : K_LINE);
    }
    if (!page_header() || ui.view == V_PERF || !draw_rail(25))   /* a page: the sections sure to come along the bottom, when any are (PERFORM's route says them) */
        cv_rect(0, 26, 240, 1, cc);
}

static uint16_t tb_col(int i)                    /* a tab's colour */
{
    const uint16_t col[10] = {K_TEXT, K_PAD, K_BASS, K_ACID, PLUCK_COL, K_PULSE, K_FROST, K_DIM, K_TEXT, KC_MOVE};
    return col[i];
}


/* the header is a readout strip: cells right to left, a short divider after each; a cell a dim label over a bright
 * value, or a status word alone */
#define HDR_DIV_Y 5                              /* the dividers: rows 5 .. 22 */
#define HDR_DIV_H 18
#define HDR_LABEL_Y 1                            /* a cell's label (capitals 4 .. 10) and its value (13 .. 22) */
#define HDR_VALUE_Y 10
static void hdr_div(int32_t *x)
{
    *x -= 5;
    cv_rect(*x, HDR_DIV_Y, 1, HDR_DIV_H, K_LINE);
    *x -= 5;
}
static void hdr_cell(int32_t *x, const char *label, const char *value, uint16_t c)   /* label over value, right-aligned */
{
    const int32_t lw = text_w(&FONT_XS, label), vw = text_w(&FONT_B, value);
    cv_text(*x - lw, HDR_LABEL_Y, &FONT_XS, label, K_DIM);
    cv_text(*x - vw, HDR_VALUE_Y, &FONT_B, value, c);
    *x -= lw > vw ? lw : vw;
}
static void hdr_tag(int32_t *x, int32_t left, const char *s, uint16_t c)   /* a status word, right to left; dropped if it would run into the left side */
{
    const int32_t w = text_w(&FONT_XS, s);
    if (*x - w < left + 6)
        return;
    *x -= w;
    cv_text(*x, 7, &FONT_XS, s, c);              /* (capitals 10 .. 16: the dividers' middle) */
    hdr_div(x);
}

#define HDR_CHIP_PAD 4
static int hdr_chip(int32_t *x, int32_t left, const char *s, int done, int of, uint16_t c)   /* a state that takes the eye (a mix): its word on a
                                                                                            * chip filled in c as far as done of of (of 0: framed
                                                                                            * only, waiting); 0 if it would run into the left side */
{
    const int32_t w = text_w(&FONT_XS, s) + 2 * HDR_CHIP_PAD, fw = of ? w * done / of : 0;
    if (*x - w < left + 6)
        return 0;
    *x -= w;
    if (of) {
        cv_rect(*x, HDR_DIV_Y, w, HDR_DIV_H, mix(K_BG, c, 5));
        cv_rect(*x, HDR_DIV_Y, fw, HDR_DIV_H, c);
    } else {
        cv_frame(*x, HDR_DIV_Y, w, HDR_DIV_H, c);
    }
    cv_text(*x + HDR_CHIP_PAD, 7, &FONT_XS, s, of ? K_TEXT : c);
    cv_recolor(*x, HDR_DIV_Y, fw, HDR_DIV_H, K_TEXT, K_BG);   /* (dark over the fill) */
    hdr_div(x);
    return 1;
}

static int page_header(void)                   /* every screen but the Play screen names its page in the header */
{
    return ui.view != V_TEMPO;
}

static int page_tab(char *name, char *place)    /* the page's name and its place in its tab ("2/4", or empty); returns the tab, or -1 */
{
    const int v = ui.view == V_SEQ ? V_DRUMS : (int)ui.view;
    int i;
    caps(name, VIEW_NAME[ui.view], 18);
    place[0] = 0;
    for (i = 0; i < NTB; i++)
        if (v >= TB[i].first && v < TB[i].first + TB[i].n) {
            if (TB[i].n > 1)
                place[0] = (char)('1' + (v - TB[i].first)), place[1] = '/', place[2] = (char)('0' + TB[i].n), place[3] = 0;
            return i;
        }
    return -1;
}

#define CLIMB_W 26                               /* the climb mark and its five segments, after the piece's name */
static void climb_mark(int32_t x, int32_t y)     /* the mark lit (x, y its top left), and how far in five segments */
{
    int k;
    cv_round(x, y, 4, 4, 1, K_ACC);
    for (k = 0; k < 5; k++)
        cv_rect(x + 7 + 4 * k, y - 1, 3, 5, k < ui.far ? K_ACC : K_LINE);
}
static void draw_header(void)
{
    char t[24];
    const int hfx = ui.bk_held ? HOME_FX[ui.bk_named] : FX_NONE;   /* a black key held: its effect named where the style or the page stands */
    int msg = plat_ms() < ui.msg_until && hfx == FX_NONE;
    uint32_t h;
    if (ui.frame % 2u)                          /* (the header is redrawn fifteen times a second) */
        return;
    h = hash(hash(hash(2166136261u, proj.piece | (uint32_t)proj.par[P_ROOT] << 8 | (uint32_t)proj.pool << 12),
                           en_playing | (uint32_t)en_sec << 2 | (uint32_t)en_sec_req << 9 | (uint32_t)msg << 5 |
                               (uint32_t)en_ext << 6 | (uint32_t)proj.par[P_MODE] << 12 | (uint32_t)project_pending() << 16 |
                               (uint32_t)ui.far << 17),
                      (uint32_t)en_par_now(P_TEMPO) | (uint32_t)ui.theme << 8 | (uint32_t)(ui.fx_lock != 0) << 12 | (uint32_t)ui.dj_on << 13 | (uint32_t)ui.key_on << 19 |
                          (uint32_t)((ui.fxk[0] | ui.fxk[1] | ui.fxk[2] | ui.fxk[3]) != 0) << 18);
    h = hash(h, (uint32_t)en_sec_bars | (uint32_t)ui.dj_n << 8 | (uint32_t)ui.dj_len << 24);
    h = hash(h, (uint32_t)(en_intro_k * 64.0f) | (uint32_t)ui.dj_round << 8 | (uint32_t)ui.dj_nr << 12 | (uint32_t)en_open_left << 16);   /* the intro's and the opening's countdowns, the round */
    h = hash(h, (plat_battery() >= 591u ? 3u : plat_battery() >= 561u ? 2u : plat_battery() >= 531u ? 1u : 0u) | (uint32_t)plat_usb_power() << 4 | (uint32_t)(plat_battery() != 0xFFFFFFFFu) << 5);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    h = hash(h, (uint32_t)(en_playing && en_sec == EN_SEC_BUILD ? 1u + (ui.frame / 2u & 1u) : 0u) << 12);
    h = hash(h, (uint32_t)(plat_ms() / 66u) | (uint32_t)q16(en_drum_glow[0]) << 20 | (uint32_t)(en_playing ? en_drum_pos + 1u : 0u) << 25);
    h = hash(h, ui.piece_q | (uint32_t)proj.genre << 8 | (uint32_t)ui.view << 16 | (uint32_t)(ui.piece_at != 0u) << 31);
    h = hash(h, (uint32_t)hfx | (en_cued ? 1u + (ui.frame / 8u & 1u) : 0u) << 16 | (uint32_t)(ui.sync >= EN_SYNC_USB) << 18 | (uint32_t)en_ext << 19);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], K_ACC);
    } else {
        int32_t x = 236, w, left;                 /* the right end: the battery, then the tempo, then the tags leftward until they reach the left side */
        const uint32_t bv = plat_battery();
        const int pg = page_header();
        char pname[24], place[4];
        const int tab = pg ? page_tab(pname, place) : -1;
        const char *name = hfx != FX_NONE ? FX_LABEL[hfx] : pg ? pname : en_genre_name(proj.genre);
        if (hfx != FX_NONE)
            place[0] = 0;
        if (pg)                                   /* a page: the style's letter, the page's name and its place */
            left = 26 + text_w(&FONT_S, name) + (place[0] ? 5 + text_w(&FONT_XS, place) : 0) + (ui.far ? 3 + CLIMB_W : 0);
        else {                                    /* the Play screen: the style's tag, the key and mode over the piece */
            const int32_t km = text_w(&FONT_XS, EN_NOTE_NAME[proj.par[P_ROOT]]) + 3 + text_w(&FONT_XS, mode_name()),
                          pc = text_w(&FONT_XS, now_name()) + (ui.far ? 2 + CLIMB_W : 0) + (ui.piece_q ? 4 + text_w(&FONT_XS, ">H00") : 0);
            left = text_w(&FONT_B, name) + 22 + (km > pc ? km : pc);
        }
        if (bv != 0xFFFFFFFFu && bv > 100u) {      /* the battery: a cell, its charge in three steps (the stock firmware's own: the divider's reading under 531 is the last, 561 and 591 the others), a bolt in it while USB powers the unit */
            const int lvl = bv >= 591u ? 3 : bv >= 561u ? 2 : bv >= 531u ? 1 : 0;
            const uint16_t bc = lvl == 0 ? K_ACC : lvl == 1 ? K_FROST : K_DIM;
            int j;
            cv_rect(x - 14, 12, 12, 7, bc);
            cv_rect(x - 13, 13, 10, 5, K_BG);
            cv_rect(x - 2, 14, 2, 3, bc);
            for (j = 0; j < lvl; j++)
                cv_rect(x - 12 + 3 * j, 14, 2, 3, K_TEXT);
            if (plat_usb_power()) {                /* a bolt over it */
                cv_rect(x - 8, 13, 2, 3, K_ACC);
                cv_rect(x - 9, 15, 4, 1, K_ACC);
                cv_rect(x - 8, 16, 2, 2, K_ACC);
            }
            x -= 22;
        }
        const int only = ui.sync >= EN_SYNC_USB;   /* no clock yet on the input it keeps to: no tempo */
        itoa_u((uint32_t)en_par_now(P_TEMPO), t);  /* the tempo as heard, beside the battery so it never moves; stopped, a play triangle before it */
        hdr_cell(&x, en_ext || only ? "EXT" : "BPM", only && !en_ext ? "--" : t, en_playing ? K_TEXT : K_DIM);
        if (!en_playing) {                         /* stopped: a play triangle before the value, blinking while a start waits for the outside clock */
            int32_t j;
            x -= 8;
            for (j = 0; j < 5; j++)
                cv_rect(x + j, 12 + j, 1, 11 - 2 * j, en_cued && (ui.frame / 8u) & 1u ? K_ACC : K_DIM);
        }
        hdr_div(&x);
        if (pg) {                                  /* a page: the key and mode beside the tempo, "F# DOR" */
            char km[12];
            int j = 0, k;
            const char *mn = mode_short(proj.par[P_MODE], proj.pool);
            for (k = 0; k < 3 && EN_NOTE_NAME[proj.par[P_ROOT]][k]; k++)
                km[j++] = EN_NOTE_NAME[proj.par[P_ROOT]][k];
            km[j++] = ' ';
            for (k = 0; k < 3 && mn[k]; k++)
                km[j++] = mn[k] >= 'a' && mn[k] <= 'z' ? (char)(mn[k] - 32) : mn[k];
            km[j] = 0;
            hdr_cell(&x, "KEY", km, K_TEXT);
            hdr_div(&x);
            if (ui.piece_q) {                      /* a piece waiting for the bar */
                const char *s = piece_name(ui.piece_q - 1);
                char q[8] = ">";
                k = 1;
                while (*s && k < 7)
                    q[k++] = *s++;
                q[k] = 0;
                hdr_tag(&x, left, q, ui.piece_at ? K_ACC : K_DIM);   /* (dim while it is browsed, lit once it is locked) */
            }
        }
        if (project_pending()) {                   /* not yet in flash (the theme, Tune, MIDI out: two seconds on) */
            cv_round(x - 5, 12, 5, 5, 2, K_DIM);
            x -= 11;
        }
        if (mixing()) {                          /* a mix: MIX IN 3 framed, then MIX>H07 3/6 on a chip that fills to the landing; short of room, MIX alone */
            const int run = mx.state == MX_RUN, done = run ? (int)mx.n * 16 + (int)(en_drum_pos & 15u) : 0, of = run ? (int)mx.bars * 16 : 0;
            mx_tag(t);
            if (!hdr_chip(&x, left, t, done, of, mx_col()))
                hdr_chip(&x, left, "MIX", done, of, mx_col());
        } else if (ui.view != V_PERF && en_sec == EN_SEC_GROOVE && !en_sec_req && en_playing && ui.dj_on && (ui.dj_way != DJ_WAY_ON || dj_mix_due()) && dj_groove_end(DJ_G()) - (int)ui.dj_n < 8 && dj_groove_end(DJ_G()) >= (int)ui.dj_n) {   /* the auto-DJ: the last bars before its breakdown or its mix (PERFORM's route says it) */
            const int bars = dj_groove_end(DJ_G()) - (int)ui.dj_n + 1;   /* (it comes on the bar line after the groove's last) */
            const char *q = dj_mix_due() ? "MIX IN " : "BREAK IN ";
            int m = 0;
            while (*q)
                t[m++] = *q++;
            t[m++] = (char)('0' + bars), t[m] = 0;
            hdr_tag(&x, left, t, K_DIM);
        }
        if (en_playing && en_intro_k < 1.0f) {   /* the intro: how long until everything is in */
            const int secs = (int)((1.0f - en_intro_k) * (float)INTRO_S[ui.intro % 5u] + 0.99f), m = secs / 60, s = secs % 60;
            t[0] = 'I', t[1] = 'N', t[2] = 'T', t[3] = 'R', t[4] = 'O', t[5] = ' ', t[6] = (char)('0' + m), t[7] = ':', t[8] = (char)('0' + s / 10), t[9] = (char)('0' + s % 10), t[10] = 0;
            hdr_tag(&x, left, t, K_ACC);
        }
        if (en_playing && en_open_left) {      /* the style's opening: the bars until the groove comes in */
            t[0] = 'O', t[1] = 'P', t[2] = 'E', t[3] = 'N', t[4] = ' ';
            itoa_u(en_open_left, t + 5);
            hdr_tag(&x, left, t, K_ACC);
        }
        if (en_sec != EN_SEC_GROOVE || ring_queued() >= 0) {   /* the section, or the one coming on the bar ("B>") */
            const int qr = ring_queued();
            char qn[8];
            const char *sn = en_sec == EN_SEC_BREAK ? "BREAK" : en_sec == EN_SEC_BUILD ? "BUILD" : "";
            if (qr >= 0) {
                int j = 0;
                const char *q = SAVE_NAME[qr];
                while (*q)
                    qn[j++] = *q++;
                qn[j++] = '>';
                qn[j] = 0;
                sn = qn;
            } else if (en_sec == EN_SEC_BUILD && en_sec_bars) {   /* the build: the bars to the drop */
                t[0] = 'D', t[1] = 'R', t[2] = 'O', t[3] = 'P', t[4] = ' ', t[5] = (char)('0' + (en_sec_bars > 9 ? 9 : en_sec_bars)), t[6] = 0;
                sn = t;
            } else if (en_sec == EN_SEC_BREAK && ui.dj_on && !mixing()) {   /* the auto-DJ's breakdown: the bars to its build (a mix's: its chip) */
                const int bars = dj_break_bars() - (int)ui.dj_n + 1;
                if (bars > 0 && bars <= 9) {
                    t[0] = 'B', t[1] = 'R', t[2] = 'E', t[3] = 'A', t[4] = 'K', t[5] = ' ', t[6] = (char)('0' + bars), t[7] = 0;
                    sn = t;
                }
            }
            if (*sn) {
                hdr_tag(&x, left, sn, K_FROST);
            }
        }
        if (ui.fxk[0] || ui.fxk[1] || ui.fxk[2] || ui.fxk[3]) {   /* an FX knob off its home: said, so a forgotten filter is not a mystery */
            hdr_tag(&x, left, "KNOB", K_FROST);
        }
        if (ui.key_on) {                          /* the drop's key change is on */
            hdr_tag(&x, left, "KEY", K_ACC);
        }
        if (ui.dj_on) {                           /* the auto-DJ is running, or holding */
            hdr_tag(&x, left, ui.dj_hold ? "HOLD" : "DJ", K_ACC);
        }
        if (ui.fx_lock && !ui.fx_menu) {          /* effects locked on, the menu closed: they play on */
            hdr_tag(&x, left, "FX", K_PAD);
        }
        if (pg) {   /* a page: the style's letter on its colour, the page's name in its tab's colour (a held effect's in its kind's), its place in the tab; a mark while the piece has unstored changes */
            char l[2] = {en_genre_name(proj.genre)[0], 0};
            int32_t lx;
            cv_rect(4, 5, 17, 17, STYLE_COL);
            text_c(12, 6, &FONT_S, l, K_BG);
            lx = cv_text(26, 6, &FONT_S, name, hfx != FX_NONE ? fx_color(hfx) : tab >= 0 ? tb_col(tab) : K_TEXT);
            if (place[0])
                lx = cv_text(lx + 5, 9, &FONT_XS, place, K_DIM);   /* (on the name's baseline) */
            if (ui.far)
                climb_mark(lx + 3, 12);
        } else {   /* the style (a held effect), in its colour in a tag with a cut corner; beside it the key and mode, and under them the piece */
            int32_t lx;
            w = text_w(&FONT_B, name) + 12;
            cv_rect(4, 4, w, 20, hfx != FX_NONE ? fx_color(hfx) : STYLE_COL);
            cv_rect(4 + w - 4, 4, 4, 1, K_BG);
            cv_rect(4 + w - 3, 5, 3, 1, K_BG);
            cv_rect(4 + w - 2, 6, 2, 1, K_BG);
            cv_rect(4 + w - 1, 7, 1, 1, K_BG);
            cv_text(10, 6, &FONT_B, name, K_BG);
            lx = cv_text(w + 10, HDR_KEY_Y, &FONT_XS, EN_NOTE_NAME[proj.par[P_ROOT]], K_TEXT);
            cv_text(lx + 3, HDR_KEY_Y, &FONT_XS, mode_name(), K_TEXT);
            lx = cv_text(w + 10, HDR_PIECE_Y, &FONT_XS, now_name(), K_DIM);
            if (ui.far) {                            /* the climb mark: SAVE would store something other than the stored piece */
                climb_mark(lx + 2, HDR_PIECE_Y + 7);
                lx += 2 + CLIMB_W;
            }
            if (ui.piece_q) {                         /* a piece waiting for the bar: H07>H08 */
                char q[8] = ">";
                int j = 1;
                const char *s = piece_name(ui.piece_q - 1);
                while (*s && j < 7)
                    q[j++] = *s++;
                q[j] = 0;
                cv_text(lx + 4, HDR_PIECE_Y, &FONT_XS, q, ui.piece_at ? K_ACC : K_DIM);
            }
        }
    }
    header_extras();
    band_blit(0);
}

