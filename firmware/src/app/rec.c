/* SPDX-License-Identifier: GPL-3.0-only */
/* THE TAKE ON THE SCREEN: what a take records, from the count-in until REC is pressed again, and the recorded parts on the
 * Play screen. Part of the unity build, included by ui.c after play.c.
 *
 * On the Play screen the take covers the scene under the section row. The count-in counts the bar before down in four
 * beats. Then the part the keys play shows its window: the lead, the pluck and the bass as notes on rows (a row a note of
 * the line, the highest at the top), the drums as their six lanes, the pad as the progression's bars, a chord each, the
 * chord playing large. A note, a hit or a chord this take wrote is lit in the part's colour; what the part held before is
 * dim. The playhead is red. On every other page the take folds to a band under the header, so the page stays usable. Red
 * means recording and nothing else.
 *
 * Over the scene's top, when no take runs, the five parts stand in a row: a recorded part has a red dot, a part in hand
 * (the composer's line for it resting) is framed in its colour. */

#define TAKE_TITLE_H 20                          /* the title row: the dot, REC, the part, and on the right what the take does */
#define TAKE_X0 6                                /* the window's left edge and width */
#define TAKE_W 228
#define TAKE_ROLL_H 84                           /* the notes' rows */
#define TAKE_LANE_H 13                           /* a drum lane */
#define TAKE_LANE_X0 40                          /* the drum lanes' steps, after the lanes' names */
#define TAKE_BAND_H 17                           /* the band on other pages */

static uint16_t jv_col(int part)
{
    switch (part) {
    case JV_PAD: return K_PAD;
    case JV_BASS: return K_BASS;
    case JV_ACID: return K_ACID;
    case JV_PLUCK: return PLUCK_COL;
    default: return K_PULSE;
    }
}

static int take_len(int part)                    /* the part's window: steps (the pad's: bars) */
{
    switch (part) {
    case JV_ACID: return proj.par[P_AC_LEN] < 1 ? 1 : proj.par[P_AC_LEN] > 16 ? 16 : proj.par[P_AC_LEN];
    case JV_PLUCK: return cm_loop_len();
    case JV_PAD: return en_prog_n ? en_prog_n : 1;
    default: return 16;
    }
}
static int take_pos(int part)                    /* the step (the bar) playing in the part's window */
{
    switch (part) {
    case JV_ACID: return en_acid_pos % take_len(part);
    case JV_PLUCK: return en_cm_pos % take_len(part);
    case JV_PAD: return en_prog_pos % take_len(part);
    default: return en_drum_pos & 15;
    }
}
static int take_mine(int part, int s)            /* this take wrote step (bar) s */
{
    int l;
    switch (part) {
    case JV_ACID: return ui.take_ac >> s & 1u;
    case JV_PLUCK: return ui.take_cm[s >> 5 & 1] >> (s & 31) & 1u;
    case JV_BASS: return ui.take_bl >> s & 1u;
    case JV_PAD: return ui.take_pr >> s & 1u;
    default:
        for (l = 0; l < EN_NLANE; l++)
            if (ui.take_dr[l] >> s & 1u)
                return 1;
        return 0;
    }
}
static int take_note(int part, int s, int *row)  /* a step of the lead, pluck or bass: its strength (0 a rest, 1 soft, 2 a note, 3 an accent, 4 a note sliding into the next) and its row */
{
    if (part == JV_ACID) {
        static const uint8_t STRENGTH[5] = {0, 2, 3, 4, 4};
        *row = ui.as_off[s] + 7 * ui.as_oct[s];
        return STRENGTH[as_kind(s)];
    }
    if (part == JV_BASS) {
        *row = proj.bll[s] - EN_BL_ZERO;
        return proj.bll[s] ? 2 : 0;
    }
    *row = en_cm_rung[s];
    return en_cm_lvl[s];
}
static int take_hold(int part, int s)            /* the steps a note holds (the bass's ties) */
{
    int n = 1;
    if (part == JV_BASS)
        while (s + n < EN_BL_STEPS && (bl_ties() >> (s + n) & 1u))
            n++;
    return n;
}
static int take_root_row(int part, int r)        /* a row of the chord's root (the lead's every seventh, the bass's every twelfth) */
{
    return part == JV_ACID ? r % 7 == 0 : part == JV_BASS ? (r % 12 + 12) % 12 == 0 : 0;
}
static int32_t take_x(int s, int len, int32_t x0, int32_t w) { return x0 + s * w / len; }
static uint32_t take_sig(void)                   /* what the take's drawing shows, for the pages that redraw only on a change */
{
    uint32_t h = hash(en_bars, (uint32_t)ui.jam_voice | (uint32_t)ui.jst_arm << 4 | (uint32_t)en_playing << 5 | ui.take_ac << 8);
    int l;
    h = hash(hash(h, ui.take_cm[0]), ui.take_cm[1]);
    h = hash(h, ui.take_bl | (uint32_t)ui.take_pr << 16 | (uint32_t)en_prog_pos << 24);
    for (l = 0; l < EN_NLANE; l++)
        h = hash(h, ui.take_dr[l]);
    return h;
}

static void take_ruler(int32_t y, int len, int pos, int32_t x0, int32_t w)   /* the window's steps: the bars tallest, the beats taller, the step playing red */
{
    int k;
    for (k = 0; k < len; k++) {
        const int bar = k % 16 == 0, beat = k % 4 == 0;
        cv_rect(take_x(k, len, x0, w), y + (bar ? 0 : beat ? 2 : 4), 1, bar ? 7 : beat ? 5 : 3, k == pos ? REC_RED : bar ? K_TEXT : beat ? K_DIM : K_LINE);
    }
    if (len > 16)
        for (k = 0; k < len / 16; k++) {
            char t[8] = "BAR ";
            itoa_u((uint32_t)k + 1u, t + 4);
            cv_text(take_x(k * 16, len, x0, w) + 3, y + 7, &FONT_XS, t, K_DIM);
        }
}

static void take_title(int32_t y, int part, const char *right)   /* the dot (a ring in the count-in), REC, the part; on the right what the take does */
{
    int32_t x;
    cv_disc(10, y + 8, 5, REC_RED);
    if (ui.jst_arm)
        cv_disc(10, y + 8, 3, K_BG);
    x = cv_text(20, y, &FONT_B, ui.jst_arm ? "COUNT-IN" : "REC", ui.jst_arm ? K_TEXT : REC_RED);
    cv_text(x + 6, y, &FONT_B, JV_NAME[part], jv_col(part));
    cv_text(236 - text_w(&FONT_XS, right), y + 4, &FONT_XS, right, K_DIM);
}

static const char *take_does(int part)           /* the take on this part: a first take starts empty, a recorded part takes the notes on top */
{
    if (!en_playing)
        return "PRESS PLAY";
    if (part == JV_PAD)
        return "A CHORD A BAR";
    return ui.rec_fresh >> part & 1u ? "STARTS EMPTY" : "ADDS";
}

static void take_count(int32_t y, int part)      /* the count-in: the bar before in four beats, and what the take will do */
{
    const int beat = (int)(en_bars & 15u) / 4;
    char t[48];
    int b, j = 0, n = 0, s, row;
    take_title(y, part, take_does(part));
    for (b = 0; b < 4; b++) {
        const int32_t x = 30 + b * 46, by = y + 26;
        const char d[2] = {(char)('4' - b), 0};
        if (b <= beat)
            cv_rect(x, by, 40, 40, b == 3 ? REC_RED : K_TEXT);
        else
            cv_frame(x, by, 40, 40, K_LINE);
        text_c(x + 20, by + 8, &FONT_M, d, b <= beat ? K_BG : K_LINE);
    }
    text_c(120, y + 76, &FONT_XS, "RECORDING STARTS ON THE NEXT BAR LINE", K_DIM);
    if (part == JV_DRUMS) {
        for (b = 0; b < EN_NLANE; b++)
            for (s = 0; s < 16; s++)
                n += en_pats[en_pat_now % EN_NPAT][b] >> s & 1u;
    } else if (part != JV_PAD) {
        as_sync();
        for (s = 0; s < take_len(part); s++)
            n += take_note(part, s, &row) != 0;
    }
    append(t, &j, JV_NAME[part]);
    append(t, &j, " - ");
    itoa_u((uint32_t)take_len(part), t + j);
    while (t[j])
        j++;
    if (part == JV_PAD) {
        append(t, &j, " BARS - FROM THE CHORDS PLAYING");
    } else if (ui.rec_fresh >> part & 1u) {
        append(t, &j, " STEPS - STARTS EMPTY");
    } else {
        append(t, &j, " STEPS - ");
        itoa_u((uint32_t)n, t + j);
        while (t[j])
            j++;
        append(t, &j, n == 1 ? " NOTE THERE" : " NOTES THERE");
    }
    text_c(120, y + 88, &FONT_XS, t, K_DIM);
}

static void take_roll(int32_t y, int part)       /* the lead, the pluck or the bass: the window's notes on rows, this take's lit */
{
    const int len = take_len(part), pos = take_pos(part);
    const int32_t y0 = y + TAKE_TITLE_H + 2;
    const uint16_t col = jv_col(part);
    int lo = 99, hi = -1, s, r, rows;
    int32_t rh;
    char t[16];
    as_sync();
    for (s = 0; s < len; s++)                    /* the rows: the line's notes, at least an octave of them */
        if (take_note(part, s, &r)) {
            lo = r < lo ? r : lo;
            hi = r > hi ? r : hi;
        }
    if (hi < 0)
        lo = 0, hi = 7;
    if (hi - lo < 7)
        hi = lo + 7;
    rows = hi - lo + 1;
    rh = TAKE_ROLL_H / rows;
    itoa_u((uint32_t)len, t);
    s = 0;
    while (t[s])
        s++;
    append(t, &s, " STEPS");
    take_title(y, part, en_playing ? t : "PRESS PLAY");
    for (r = 0; r < rows; r++)
        cv_rect(TAKE_X0, y0 + (rows - r) * rh - 1, TAKE_W, 1, take_root_row(part, lo + r) ? mix(K_BG, K_LINE, 12) : mix(K_BG, K_LINE, 5));
    for (s = 0; s <= len; s += 4)
        cv_rect(take_x(s, len, TAKE_X0, TAKE_W), y0, 1, rows * rh, s % 16 == 0 ? K_LINE : mix(K_BG, K_LINE, 8));
    for (s = 0; s < len; s++) {
        const int k = take_note(part, s, &r), mine = take_mine(part, s);
        const int32_t x = take_x(s, len, TAKE_X0, TAKE_W) + 1, ny = y0 + (rows - 1 - (r - lo)) * rh + 1;
        int32_t nw = take_x(s + take_hold(part, s), len, TAKE_X0, TAKE_W) - x - (k == 4 ? -1 : 1);
        uint16_t c;
        if (!k)
            continue;
        c = k == 3 ? mix(col, K_TEXT, 6) : k == 1 ? mix(K_BG, col, 10) : col;
        cv_rect(x, ny, nw < 1 ? 1 : nw, rh > 2 ? rh - 2 : 1, mine ? c : mix(K_BG, c, 5));
        if (mine && en_playing && s == pos)      /* sounding now */
            cv_rect(x, ny - 1, nw < 1 ? 1 : nw, 1, K_TEXT);
    }
    if (en_playing)
        cv_rect(take_x(pos, len, TAKE_X0, TAKE_W), y0 - 2, 1, rows * rh + 3, REC_RED);
    take_ruler(y0 + rows * rh + 3, len, en_playing ? pos : -1, TAKE_X0, TAKE_W);
}

static void take_drums(int32_t y)                /* the drums: the six lanes of the pattern playing, this take's hits lit, a lane hit this take edged in red */
{
    const int pos = take_pos(JV_DRUMS);
    const int32_t y0 = y + TAKE_TITLE_H + 2, w = 236 - TAKE_LANE_X0;
    int l, k;
    take_title(y, JV_DRUMS, en_playing ? "16 STEPS" : "PRESS PLAY");
    for (l = 0; l < EN_NLANE; l++) {
        const int32_t ly = y0 + l * TAKE_LANE_H;
        const uint16_t lc = LANE_COL(l), pat = en_pats[en_pat_now % EN_NPAT][l], mine = ui.take_dr[l];
        cv_text(TAKE_X0, ly + 2, &FONT_XS, LANE_SHORT[l], mine ? lc : K_DIM);
        if (mine)
            cv_rect(0, ly + 1, 2, TAKE_LANE_H - 2, REC_RED);
        for (k = 0; k < 16; k++) {
            const int32_t x = take_x(k, 16, TAKE_LANE_X0, w) + 1, cw = take_x(k + 1, 16, TAKE_LANE_X0, w) - x - 2;
            const uint16_t c = mine >> k & 1u ? lc : pat >> k & 1u ? mix(K_BG, lc, 5) : k % 4 == 0 ? mix(K_BG, K_LINE, 9) : mix(K_BG, K_LINE, 5);
            cv_rect(x, ly + 2, cw, TAKE_LANE_H - 4, c);
        }
    }
    if (en_playing)
        cv_rect(take_x(pos, 16, TAKE_LANE_X0, w), y0 - 2, 1, EN_NLANE * TAKE_LANE_H + 3, REC_RED);
    take_ruler(y0 + EN_NLANE * TAKE_LANE_H + 3, 16, en_playing ? pos : -1, TAKE_LANE_X0, w);
}

static void deg_name(int d, char *nm)            /* the scale's triad on degree d, named */
{
    const uint32_t pool = pool_abs();
    int tones[12], n = 0, m, pcs[3];
    for (m = 0; m < 12; m++)
        if (pool >> ((sound_root() + m) % 12) & 1u)
            tones[n++] = (sound_root() + m) % 12;
    if (n < 3) {
        nm[0] = 0;
        return;
    }
    pcs[0] = tones[d % n], pcs[1] = tones[(d + 2) % n], pcs[2] = tones[(d + 4) % n];
    en_chord_name(pcs, 3, nm);
}

static void take_chords(int32_t y)               /* the pad: the progression's bars, a chord each, the chord playing large; this take's chords lit */
{
    const int n = take_len(JV_PAD), now = take_pos(JV_PAD), st = en_drum_pos & 15;
    const int32_t cw = 232 / n, yc = y + 62;
    const felucca_font_t *f = n <= 4 ? &FONT_B : &FONT_XS;
    char t[16];
    int pcs[EN_NPAD + 1], k;
    itoa_u((uint32_t)n, t);
    k = 0;
    while (t[k])
        k++;
    append(t, &k, " BARS");
    take_title(y, JV_PAD, en_playing ? t : "PRESS PLAY");
    pcs[0] = en_chord_root;                      /* the chord playing, as the sign over the scene names it */
    for (k = 0; k < EN_NPAD; k++)
        pcs[k + 1] = en_chord[k] % 12;
    en_chord_name(pcs, EN_NPAD + 1, t);
    text_c(120, y + 24, &FONT_B, t, K_PAD);
    text_c(120, y + 48, &FONT_XS, "THE LOWEST KEY HELD - EVERY PART FOLLOWS", K_DIM);
    for (k = 0; k < n; k++) {
        const int32_t x = 4 + k * cw;
        const int d = prog_deg(k), mine = take_mine(JV_PAD, k), cur = en_playing && k == now;
        cv_frame(x + 1, yc, cw - 2, 26, cur ? REC_RED : mine ? K_PAD : K_LINE);
        deg_name(d < 15 ? d : 0, t);
        text_c(x + cw / 2, yc + (f == &FONT_B ? 4 : 8), f, t, cur ? K_TEXT : mine ? K_PAD : K_DIM);
        if (cur)
            cv_rect(x + 3, yc + 22, (cw - 6) * st / 16, 2, REC_RED);
    }
}

static void draw_take(int32_t y)                 /* the whole view, from y to the main area's foot (the Play screen) */
{
    const int part = rec_part();
    cv_rect(0, y, 240, MAIN_H - y, K_BG);
    cv_rect(0, y, 240, 1, K_LINE);
    if (ui.jst_arm)
        take_count(y + 3, part);
    else if (part == JV_DRUMS)
        take_drums(y + 3);
    else if (part == JV_PAD)
        take_chords(y + 3);
    else
        take_roll(y + 3, part);
}

static void draw_take_band(void)                 /* the take folded to a band at the main area's top (every other page) */
{
    const int part = rec_part(), len = take_len(part), pos = take_pos(part);
    const uint16_t col = jv_col(part);
    int32_t x, x0;
    int k;
    cv_rect(0, 0, 240, TAKE_BAND_H, K_BG);
    cv_rect(0, TAKE_BAND_H, 240, 1, K_LINE);
    cv_disc(9, 8, 4, REC_RED);
    if (ui.jst_arm) {
        const char d[2] = {(char)('4' - (int)(en_bars & 15u) / 4), 0};
        cv_disc(9, 8, 2, K_BG);
        x = cv_text(17, 3, &FONT_XS, "COUNT-IN", K_TEXT);
        x = cv_text(x + 5, 3, &FONT_XS, d, REC_RED);
    } else {
        x = cv_text(17, 3, &FONT_XS, "REC", REC_RED);
    }
    x = cv_text(x + 5, 3, &FONT_XS, JV_NAME[part], col);
    x0 = x + 8;
    for (k = 0; k < len; k++) {
        const int32_t sx = take_x(k, len, x0, 236 - x0), sw = take_x(k + 1, len, x0, 236 - x0) - sx - 1;
        cv_rect(sx, 7, sw < 1 ? 1 : sw, 3, en_playing && k == pos ? REC_RED : take_mine(part, k) ? col : k % 4 == 0 ? K_DIM : K_LINE);
    }
}

static void draw_parts_row(int32_t y)            /* the five parts over the scene's top: a recorded one dotted, one in hand framed; in a mix,
                                                  * one come over lit in the incoming piece's colour */
{
    static const uint8_t ORDER[5] = {JV_PAD, JV_BASS, JV_ACID, JV_PLUCK, JV_DRUMS};
    const uint32_t came = mixing() ? mx_tracks(mx.over) : 0u;
    int32_t x = 4;
    int i;
    cv_tint(0, y, 240, PARTS_ROW_H, K_BG, 12);
    for (i = 0; i < 5; i++) {
        const int p = ORDER[i], rec = rec_recorded(p), hand = (en_hand & part_tracks(p)) != 0;
        int32_t nx;
        if (rec) {
            cv_disc(x + 3, y + 6, 2, REC_RED);
            x += hand ? 11 : 8;
        }
        nx = cv_text(x, y + 1, &FONT_XS, JV_NAME[p], rec || hand ? jv_col(p) : came & part_tracks(p) ? mx_col() : K_DIM);
        if (hand)
            cv_frame(x - 3, y, nx - x + 5, PARTS_ROW_H, jv_col(p));
        x = nx + 9;
    }
}
