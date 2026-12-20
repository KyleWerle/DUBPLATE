/* SPDX-License-Identifier: GPL-3.0-only */
/* The pages' main areas: the sequencer, help, the effects, the save map, shift, the mixer. Part of the unity build: ui.c includes it. */
/* the flow: the scale as a ring of twelve, the chord lit in it; the acid loop around it, its steps (the
 * notes, the accents bigger) and its playhead; the layers' levels on the left; the drum pattern on the
 * right, sixteen steps by six lanes, the playhead going across */
#define CX 112
#define CY 74


/* the sequencer: six lanes of sixteen steps, the lane the keys edit on a tinted band; the playhead a
 * tinted column; the pattern edited above, and the one playing if they differ */
static void draw_seq(void)
{
    int l, s, pat = seq_pat();
    char t[24] = "PATTERN ";
    itoa_u((uint32_t)pat + 1u, t + 8);
    cv_text(6, 1, &FONT_XS, t, K_ACC);
    if (en_pat_now != pat || en_pat_next != pat) {
        char u[24] = "PLAYING ";
        itoa_u((uint32_t)en_pat_now + 1u, u + 8);
        cv_text(120, 1, &FONT_XS, u, K_DIM);
    }
    for (l = 0; l < EN_NLANE; l++) {
        uint16_t bits = en_pats[pat][l];
        int32_t y = 18 + l * 20, sel = l == ui.lane;
        if (sel)                                /* the keys' lane */
            cv_rect(0, y + 1, 240, 17, K_PANEL);
        {
            const int32_t nx = cv_text(4, y + 3, &FONT_XS, LANE_SHORT[l], sel ? K_TEXT : K_DIM);
            if (proj.par[P_LSRC + l]) {          /* its own pattern's lane: the number after the name */
                char d[2] = {(char)('0' + proj.par[P_LSRC + l]), 0};
                cv_text(nx + 1, y + 3, &FONT_XS, d, K_ACC);
            }
        }
        if (proj.par[P_PROB + l] < 100) {        /* thinned: its chance, under the name */
            char pt[6];
            int j = 0;
            itoa_u((uint32_t)proj.par[P_PROB + l], pt);
            while (pt[j])
                j++;
            pt[j++] = '%';
            pt[j] = 0;
            cv_text(4, y + 11, &FONT_XS, pt, K_ACC);
        }
        if (sel)
            cv_rect(1, y + 4, 2, 9, K_ACC);
        {
            const int ll = proj.par[P_LLEN + l];
            if (ll < 16) {                       /* a shorter lane: its length, and where it stops */
                char lt[5] = "L";
                itoa_u((uint32_t)ll, lt + 1);
                cv_text(27, y + 11, &FONT_XS, lt, K_ACC);
                cv_rect(44 + ll * 12 - 3, y, 1, 18, K_ACC);
            }
        }
        for (s = 0; s < 16; s++) {
            int32_t x = 44 + s * 12;
            int on = (int)(bits >> s & 1u), cur = en_playing && s == (int)en_lane_pos[l] && en_pat_now == pat;
            if (s >= proj.par[P_LLEN + l])        /* past the lane's end: dimmed, not played */
                on = on ? -1 : 0;
            if (cur)
                cv_rect(x - 1, y, 12, 18, sel ? K_LINE : K_PANEL);
            if (on > 0)
                cv_round(x + 1, y + 3, 9, 12, 2, sel ? (cur ? K_TEXT : LANE_COL(l)) : mix(K_LINE, LANE_COL(l), 9));
            else if (on < 0)
                cv_round(x + 1, y + 3, 9, 12, 2, K_LINE);
            else
                cv_rect(x + 4, y + 8, 3, 3, (s & 3) == 0 ? K_DIM : K_LINE);
        }
    }
    for (s = 1; s < 4; s++)                     /* the beats */
        cv_rect(44 + s * 48 - 2, 18, 1, 118, K_LINE);
}


static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0;
#define L(t) (l[n++] = (t))
    switch (b) {
    case B_ENV: L("THE PAD; AGAIN: THE CHORDS"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: ITS ENV, LFO"); break;
    case B_EDIT: L("THE LEAD; AGAIN: ITS LINE"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: ITS ENV,"); L("ANSWER, STEPS"); break;
    case B_ARP: L("THE PLUCK"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: PLUCK 2,"); L("DEJA VU, ITS STEPS"); break;
    case B_LFO: L("THE BASS; AGAIN: ITS"); L("FILTER, BASS LINE"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: ITS ENV, LFO"); break;
    case B_GLO: {                                /* and the audio's load, for testing on the device */
        static char cpu[40];
        cpu_line(cpu);
        L("GLOBAL: ROOT, SCALE, TUNE, CHORD LEN");
        L("HOLD: WHITE KEYS MUTE, BLACK SOLO,");
        L("G5 TAP TEMPO");
        L("SEL + SAVE: STORE THE PIECE");
        L(cpu);
        break;
    }
    case B_OCTDN: L("AN OCTAVE DOWN: THIS"); L("PAGE'S VOICE, OR THE SONG"); L("SEQUENCER: THE DRUM ABOVE"); break;
    case B_OCTUP: L("AN OCTAVE UP: THIS"); L("PAGE'S VOICE, OR THE SONG"); L("SEQUENCER: THE DRUM BELOW"); break;
    default: break;
    }
#undef L
    return n;
}

static void draw_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    cv_round(16, 14, 208, 116, 6, K_PANEL);
    cv_rect(16, 14, 208, 26, K_PAD);
    text_c(120, 18, &FONT_B, BTN_LABEL[ui.help - 1], K_BG);
    for (k = 0; k < n; k++)
        text_c(120, 46 + k * 16, &FONT_S, l[k], K_TEXT);
}

/* the FX menu (FX on): the 27 keys, F3 at the top left, down the columns; an effect held, lit */
static void draw_fx(void)
{
    int k;
    {
        const char *hd = fx_bank == 2 ? "FLEX: TAP LATCHES" : fx_bank ? "BEAT: TAP LATCHES" : "FX: TAP LATCHES",
                   *dl = fx_bank == 2 ? "DIAL: BEAT FX" : fx_bank ? "DIAL: FX / FLEX" : "DIAL: BEAT FX";
        cv_text(4, 1, &FONT_XS, hd, K_ACC);
        cv_text(236 - text_w(&FONT_XS, dl), 1, &FONT_XS, dl, K_DIM);
    }
    for (k = 0; k < NKEYS; k++) {
        int32_t x = (k / 9) * 80, y = 16 + (k % 9) * 14;   /* a column of 80: the stripe, the key at 2, the name at 25 (REV SWELL, the widest, ends at 78) */
        int pc = (5 + k) % 12, oct = 3 + (5 + k) / 12, on = key_on(k),
            locked = key_locked(k);
        int black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        char t[24];
        int n = 0;
        const char *nm = EN_NOTE_NAME[pc];
        while (*nm)
            t[n++] = *nm++;
        t[n++] = (char)('0' + oct);
        t[n] = 0;
        if (k == DICE_KEY) {                     /* F#5: FLIP (a tap, not an effect), in the style's colour */
            const int held = (int)(ui.keys >> k & 1u);
            if (held)
                cv_round(x, y - 1, 79, 14, 2, STYLE_COL);
            else
                cv_rect(x, y + 1, 1, 10, STYLE_COL);
            cv_text(x + 2, y, &FONT_XS, t, held ? K_BG : K_DIM);
            cv_text(x + 25, y, &FONT_XS, "FLIP", held ? K_BG : STYLE_COL);
            continue;
        }
        if (KEY_FX[fx_bank][k] == FX_NONE) {
            cv_text(x + 2, y, &FONT_XS, t, K_LINE);
            continue;
        }
        {
            const uint16_t kc = fx_color(KEY_FX[fx_bank][k]);
            if (on) {                              /* held: a tile in its colour; latched: a dark notch where the stripe is at rest */
                cv_round(x, y - 1, 79, 14, 2, kc);
                if (locked)
                    cv_rect(x, y + 1, 1, 10, K_BG);
            } else {
                cv_rect(x, y + 1, 1, 10, kc);   /* at rest: its colour in a stripe and in the name */
            }
            cv_text(x + 2, y, &FONT_XS, t, on ? K_BG : black ? K_DIM : K_TEXT);
            cv_text(x + 25, y, &FONT_XS, key_flex(k) >= 0 ? FLEX_LABEL[key_flex(k)] : FX_LABEL[KEY_FX[fx_bank][k]], on ? K_BG : kc);
        }
    }
}

/* SAVE held: the map, in the FX menu's columns. The white keys' sections in their colours (the one playing marked, the one queued lit), the
 * black keys' fills (and THIN, after the sections) in the drums' colour and the specials in the builds'; the keys with nothing on them faint */
static const uint16_t SECTION_COL[SR_N] = {RGB(120, 140, 170), RGB(232, 232, 232), RGB(110, 220, 255), RGB(190, 150, 255),
                                           RGB(74, 84, 104), RGB(255, 176, 0), RGB(255, 42, 60), RGB(150, 150, 150)};
static void draw_savemap(void)
{
    const int now = ring_now(), q = ring_queued();
    int k;
    cv_text(4, 1, &FONT_XS, "SAVE: SECTIONS, FILLS, SPECIALS", STYLE_COL);
    for (k = 0; k < NKEYS; k++) {
        const int32_t x = (k / 9) * 80, y = 16 + (k % 9) * 14;
        const int pc = (5 + k) % 12, oct = 3 + (5 + k) / 12, held = (int)(ui.keys >> k & 1u);
        const int black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const char *lb = 0;
        uint16_t kc = K_LINE;
        int lit = held, mark = 0, i;
        char t[8];
        int n = 0;
        const char *nm = EN_NOTE_NAME[pc];
        while (*nm)
            t[n++] = *nm++;
        t[n++] = (char)('0' + oct);
        t[n] = 0;
        for (i = 0; i < SR_N; i++)
            if (WHITE_KEY[i] == k)
                lb = SAVE_NAME[i], kc = SECTION_COL[i], lit |= i == q, mark = i == now;
        if (k == THIN_KEY)
            lb = FILL_NAME[FILL_THIN], kc = K_PULSE;
        for (i = 0; i < 11; i++)
            if (BLACK_KEY[i] == k)
                lb = BLACK_KEY[i] == DICE_KEY ? "FLIP" : i < SAVE_NFILL ? FILL_NAME[i] : SPECIAL[i - SAVE_NFILL].name,
                kc = BLACK_KEY[i] == DICE_KEY ? STYLE_COL : i < SAVE_NFILL ? K_PULSE : KC_BUILD;
        if (!lb) {
            cv_text(x + 2, y, &FONT_XS, t, K_LINE);
            continue;
        }
        if (lit && !held && q >= 0 && WHITE_KEY[q] == k) {   /* queued: framed, the frame closing to the bar line */
            cv_frame_closing(x, y - 1, 79, 14, kc);
            lit = 0;
        } else if (lit)
            cv_round(x, y - 1, 79, 14, 2, kc);
        else if (mark)
            cv_frame(x, y - 1, 79, 14, kc);
        else
            cv_rect(x, y + 1, 1, 10, kc);
        cv_text(x + 2, y, &FONT_XS, t, lit ? K_BG : black ? K_DIM : K_TEXT);
        cv_text(x + 25, y, &FONT_XS, lb, lit ? K_BG : kc);
    }
}

/* an FX edit page: the gate's steps (the white keys: lit where it opens, the loop's end marked, the step playing
 * outlined), or the effect's name; the knobs are under it */
static int gx_head(void)                       /* the gate's step playing now */
{
    const uint32_t len = ui.fxs[EN_FXS_GX_LEN] < 2u ? 2u : ui.fxs[EN_FXS_GX_LEN];
    return en_playing ? (int)((en_bars - 1u) % len) : -1;
}
static void draw_fxedit(void)
{
    const int p = ui.fx_page - 1;
    const int32_t cw = 14;
    int s;
    cv_text(4, 1, &FONT_XS, "FX EDIT: DIAL OR SEL + FX", K_ACC);
    if (p == 0) {
        const int len = ui.fxs[EN_FXS_GX_LEN], head = gx_head();
        cv_text(4, 18, &FONT_B, "GATE", K_TEXT);
        cv_text(60, 20, &FONT_XS, "WHITE KEYS: STEPS", K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x = 8 + s * cw, on = ui.gx_pat >> s & 1u, live = s < len;
            if (live) {
                cv_rect(x, 42, cw - 2, 40, on ? K_PAD : K_LINE);
                if (!on)
                    cv_rect(x + 1, 43, cw - 4, 38, K_BG);
            } else {
                cv_rect(x, 62, cw - 2, 2, K_LINE);       /* past the loop's end: a dash */
            }
            if (s == head)
                cv_rect(x, 86, cw - 2, 3, K_ACC);        /* the step playing */
        }
        cv_text(8, 96, &FONT_XS, "LOOP", K_DIM);
        {
            char t[12];
            int32_t x;
            itoa_u((uint32_t)len, t);
            x = cv_text(40, 96, &FONT_XS, t, K_TEXT);
            cv_text(x + 3, 96, &FONT_XS, len == 16 ? "STEPS: A BAR" : 16 % len == 0 ? "STEPS: IN A BAR" : "STEPS: AGAINST THE BAR", K_DIM);
        }
        cv_text(8, 112, &FONT_XS, "CLOSES", K_DIM);
        cv_text(52, 112, &FONT_XS, GX_TGT[ui.gx_tgt].name, K_TEXT);
    } else {
        cv_text(4, 18, &FONT_B, FXP[p].name, p == 18 ? KC_FLEX : FXP[p].bit < 63 ? fx_color(FXP[p].bit) : K_TEXT);
        if (draw_fxscope(p)) {
            if (p == 18) {
                cv_text(4, 112, &FONT_XS, "A LOOK AT THE PAD YOU PLAYED LAST (NOT EDITED):", K_DIM);
                cv_text(4, 126, &FONT_XS, "TALL = OLDER, BOX = LIVE, DASH = MUTE.", K_DIM);
            } else {
            cv_text(4, 112, &FONT_XS, FXP[p].hold ? "HOLD ANY KEY TO HEAR IT." : "THE EFFECT IS ON WHILE YOU EDIT.", K_DIM);
            cv_text(4, 126, &FONT_XS, "THE KNOBS SET IT. DIAL: NEXT PAGE.", K_DIM);
            }
        } else {
            cv_text(4, 50, &FONT_XS, p == 16 ? "THE AUTO-DJ'S SETTINGS: NO EFFECT HERE." : p == 17 ? "THE UNIT'S SETTINGS: NO EFFECT HERE." :
                                     FXP[p].hold ? "HOLD ANY KEY TO HEAR IT." : "THE EFFECT IS ON WHILE YOU EDIT.", K_DIM);
            cv_text(4, 64, &FONT_XS, p == 16 || p == 17 ? "THE KNOBS SET THEM. DIAL: NEXT PAGE." : "THE KNOBS SET IT. DIAL: NEXT PAGE.", K_DIM);
            if (FXP[p].bit == 63) {               /* a settings page says what each of its knobs does, always */
                static const char *const H_SET[4] = {"SAVER: SCREEN DARK WHEN LEFT ALONE", "ADVANCED: ON = EVERY PAGE, DJ", "COMPOSER: OFF = EMPTY UNTIL YOU RECORD", "SYNC: FOLLOW MIDI CLOCK; INT = NEVER"};
                static const char *const H_DJ[4] = {"PIECES: BARS UNTIL A NEW PIECE MIXES IN", "RAMP: THE TEMPO CLIMBS EACH ROUND", "INTRO: A SLOW BUILD FROM PLAY", "KEY: THE DROP'S KEY; WALK: PIECE TO PIECE"};
                static const char *const H_USB[4] = {"LEVEL: USB VOLUME, KNOB OR FIXED", "MIDI OUT: SEND THE NOTES OVER USB", "LIGHTS: KEYS LIGHT TO THE MUSIC", "VOICES: WHICH SET OF 30 DX SOUNDS"};
                static const char *const H_KEYS[4] = {"ARP: HOLD A CHORD AND IT PLAYS", "HOLD: KEYS LET GO RING ON", "RATE: HOW FAST THE ARP STEPS", "RANGE: HOW MANY OCTAVES IT CLIMBS"};
                const char *const *hp = nm_eq(FXP[p].name, "SETTINGS") ? H_SET : nm_eq(FXP[p].name, "AUTO DJ") ? H_DJ : nm_eq(FXP[p].name, "USB & MIDI") ? H_USB :
                                        nm_eq(FXP[p].name, "KEYS") ? H_KEYS : 0;
                if (hp) {
                    int hk;
                    cv_rect(0, 46, 240, 80, K_BG);
                    for (hk = 0; hk < 4; hk++)
                        if (hp[hk][0])
                            cv_text(4, 48 + hk * 14, &FONT_XS, hp[hk], K_TEXT);
                    cv_text(4, 108, &FONT_XS, "DIAL: NEXT PAGE", K_DIM);
                }
            }
            if (nm_eq(FXP[p].name, "CHANGE")) {   /* the CHANGE page: what it does (the generic lines above are for effects) */
                cv_rect(0, 46, 240, 60, K_BG);
                cv_text(4, 50, &FONT_XS, "ON EVERY TURN CHANGE MOVES KNOBS ON", K_DIM);
                cv_text(4, 64, &FONT_XS, "AND MAKES FLIP'S CHANGES, BY PERFORM.", K_DIM);
                cv_text(4, 78, &FONT_XS, "HERE: WHAT IT MAY TOUCH. A LINE IT", K_DIM);
                cv_text(4, 92, &FONT_XS, "ALWAYS MAY, UNLESS IT IS FROZEN.", K_DIM);
            }
        }
    }
}

/* THE SHORTCUT MENU: SEL tapped (or held alone and let go) opens it and it stays open: SELECT turns its pages, SEL, HOME or any button closes it.
 * Held alone, SEL shows the first page while it is down. */
static int shift_show(void) { return ui.scm || ((ui.btn >> B_SEL & 1u) && ui.shift_hint && !(ui.btn_used >> B_SEL & 1u)); }
static void draw_shift(void)
{
    static const char *const T[SCM_N] = {"PLAY AND PIECES", "FIND YOUR WAY", "MUTE AND SOLO", "KEYS AND REC", "SEQUENCER", "MORE"};
    static const char *const L[SCM_N][8] = {
        {"PLAY|START / STOP", "F#5|FLIP: RANDOM CHANGES", "PRESETS|PIECE (PLAYING: CUED)", "STYLE|PLAY'S KNOB 4",
         "ALGO|MOOD", "SEL + ALGO|SOUND OR KIT OF A PART", "SEL + SAVE|STORE THE PIECE", ""},
        {"SELECT|NEXT / LAST PAGE", "HOME|PLAY", "HOME AGAIN|PERFORM: THE AUTO-DJ", "HOLD HOME|SETTINGS",
         "ENV LFO EDIT|PAD, BASS, LEAD", "ARP SEQ|PLUCK, DRUMS", "FX|EFFECT KEYS", "SEL + FX KEY|ITS SETTINGS"},
        {"HOLD GLO|SHOWS THE MIXER", "WHITE KEYS|MUTE A TRACK", "BLACK KEYS|SOLO IT", "G5|TAP TEMPO",
         "", "", "", ""},
        {"PLAY KNOB 3|THE PART THE KEYS PLAY", "REC|RECORD IT, NEXT BAR", "HOLD REC|CLEAR IT", "SAVE + ITS KEY|HOLD THE SECTION",
         "KEYS PAGE|THE ARP: HOLD A CHORD", "REC TWICE|CLEAR EVERY PART", "BLACK KEYS|HOLD AN EFFECT", "LOW TO HIGH|ECHO, CUT, REPEAT, STOP"},
        {"WHITE KEYS|PATTERN 1-6 (SEL)", "BLACK KEYS|COPY HERE TO 1-6 (SEL)", "ALGO|KIT (SEL)", "",
         "", "", "", ""},
        {"SEL + GLO|REMOTE (STOPPED, BROWSER)", "HOLD OCT- + OCT+ FOR 5 S: UPDATE MODE", "", "SETTINGS: HOLD HOME, THEN", "SELECT FOR THE NEXT PAGE", "", "", ""}};
    const int pg = ui.scm ? ui.scm_pg % SCM_N : 0;
    char t[40];
    int k, n = 0;
    const char *p = "SHORTCUTS ";
    while (*p)
        t[n++] = *p++;
    t[n++] = (char)('1' + pg);
    t[n++] = '/';
    t[n++] = (char)('0' + SCM_N);
    t[n++] = ' ';
    p = T[pg];
    while (*p && n < 38)
        t[n++] = *p++;
    t[n] = 0;
    cv_text(4, 1, &FONT_XS, t, K_ACC);
    for (k = 0; k < 8; k++)
        if (L[pg][k][0]) {                       /* "KEY|WHAT IT DOES": two columns (the font is not fixed width) */
            char l[40];
            int j = 0;
            const char *q = L[pg][k], *r = q;
            while (*r && *r != '|')
                r++;
            while (q < r && j < 38)
                l[j++] = *q++;
            l[j] = 0;
            cv_text(4, 17 + k * 13, &FONT_XS, l, *r ? K_ACC : K_TEXT);
            if (*r)
                cv_text(96, 17 + k * 13, &FONT_XS, r + 1, K_TEXT);
        }
    cv_rect(0, 124, 240, 1, K_LINE);
    cv_text(4, 129, &FONT_XS, ui.scm ? "TURN SELECT: NEXT PAGE.  SEL: CLOSE" : "LET GO OF SEL: OPEN THE LIST", K_ACC);
}

/* the load, as text: CPU (the first core), XR (the xruns), C2 and the second core's load (the experimental build), S1/S2 (the engine is
 * easing off to keep up; absent while all is well) */
static void cpu_line(char *c)
{
    int n = 0;
    c[n++] = 'C', c[n++] = 'P', c[n++] = 'U', c[n++] = ' ';
    itoa_u(plat_cpu_pct(), c + n);
    while (c[n])
        n++;
    c[n++] = ' ', c[n++] = 'X', c[n++] = 'R', c[n++] = ' ';
    itoa_u(plat_xruns() > 999u ? 999u : plat_xruns(), c + n);
    while (c[n])
        n++;
    if (plat_core2()) {                          /* C2: the reverb and more on the second core; C1: it fell back to one */
        c[n++] = ' ', c[n++] = 'C', c[n++] = plat_core2() == 1u ? '2' : '1', c[n] = 0;
        if (plat_core2() == 1u) {                /* and how full the other core is */
            c[n++] = ' ';
            itoa_u(plat_cpu1_pct() > 99u ? 99u : plat_cpu1_pct(), c + n);
            while (c[n])
                n++;
        }
    }
    if (en_shed_level)
        c[n++] = ' ', c[n++] = 'S', c[n++] = (char)('0' + en_shed_level);
    c[n] = 0;
}

/* the track mix (GLO held): the keys, as the FX menu's, each its track's mute (M:) or solo (S:), lit while on */
static void draw_mix(void)
{
    int k;
    char c[40];
    cv_text(4, 1, &FONT_XS, "MIX: GLO + KEY", K_ACC);
    cpu_line(c);
    cv_text(118, 1, &FONT_XS, c, K_DIM);
    if (ui.dj_on) {                            /* the auto-DJ: where it is, under the load */
        char d[24];
        const char *pn = ui.dj_phase == 0 ? "DJ GROOVE " : ui.dj_phase == 1 ? "DJ BREAK " : "DJ BUILD ";
        int n = 0;
        while (*pn)
            d[n++] = *pn++;
        itoa_u(ui.dj_n, d + n);
        if (ui.dj_nr > 1) {                    /* the round */
            while (d[n])
                n++;
            d[n++] = ' ';
            d[n++] = 'R';
            d[n++] = (char)('1' + (ui.dj_round < 8 ? ui.dj_round : 7));
            d[n++] = '/';
            d[n++] = (char)('0' + ui.dj_nr);
            d[n] = 0;
        }
        cv_text(118, 8, &FONT_XS, d, K_ACC);
    }
    for (k = 0; k < NKEYS; k++) {
        int code = MIXK[k], on = mix_state(k);
        int32_t x = (k / 9) * 80, y = 16 + (k % 9) * 14;   /* (the FX menu's columns) */
        int pc = (5 + k) % 12, oct = 3 + (5 + k) / 12, black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        char t[24], lb[12];
        int n = 0, j = 0;
        const char *nm = EN_NOTE_NAME[pc];
        if (code < 0)
            continue;
        while (*nm)
            t[n++] = *nm++;
        t[n++] = (char)('0' + oct);
        t[n] = 0;
        if (code < 8 || (code >= 8 && code < 16)) {
            const char *q = MIX_NAME[code < 8 ? code : code - 8];
            lb[j++] = code < 8 ? 'M' : 'S';
            lb[j++] = ':';
            while (*q && j < 11)
                lb[j++] = *q++;
            lb[j] = 0;
        } else if (code == 16 || code == 17) {
            const char *q = code == 16 ? "M:DRUMS" : "S:DRUMS";
            while (*q)
                lb[j++] = *q++;
            lb[j] = 0;
        } else if (code == 29) {
            const char *q = "TAP TEMPO";
            while (*q)
                lb[j++] = *q++;
            lb[j] = 0;
        } else {
            const char *q = "CLEAR";
            while (*q)
                lb[j++] = *q++;
            lb[j] = 0;
        }
        {
            const uint16_t kc = code < 8 || code == 16 ? KC_MUTE : (code >= 8 && code < 16) || code == 17 ? KC_FILTER : code == 18 ? KC_MOVE : KC_BUILD;
            if (on)
                cv_round(x, y - 1, 79, 14, 2, kc);
            else
                cv_rect(x, y + 1, 1, 10, kc);
            cv_text(x + 2, y, &FONT_XS, t, on ? K_BG : black ? K_DIM : K_TEXT);
            cv_text(x + 25, y, &FONT_XS, lb, on ? K_BG : kc);
        }
    }
}


