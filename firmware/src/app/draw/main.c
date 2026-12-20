/* SPDX-License-Identifier: GPL-3.0-only */
/* The frame's main area by page, the knobs' cards, the LEDs. Part of the unity build: ui.c includes it. */
static void draw_main(void)
{
    uint32_t h = hash(2166136261u, pool_abs() | (uint32_t)sound_root() << 12 | proj.piece << 24 |
                                        (uint32_t)en_playing << 17 | (uint32_t)proj.par[P_MODE] << 20), i;
    if (ui.frame % 2u)                           /* 30 frames a second is plenty */
        return;
    take_fold = ui.jst_rec;                      /* (the Play screen has room for the take's view; a held button's screen shows none) */
    {
        static uint32_t take_seen;
        const uint32_t s = ui.jst_rec ? take_sig() : 0u;
        if (s != take_seen)
            take_seen = s, ui.sig[1] = 0;
    }
    if (ui.save_map) {                           /* SAVE held: the map */
        take_fold = 0;
        h = hash(hash(0x53415645u, ui.keys | (uint32_t)ui.theme << 27), (uint32_t)ring_now() | (uint32_t)(ring_queued() + 1) << 4 | (uint32_t)proj.genre << 8 |
                                                           (uint32_t)(ring_queued() >= 0 ? en_drum_pos : 0u) << 16);   /* (a queued section's frame closes step by step) */
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_savemap();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (piece_cued() && plat_ms() >= crate_until) {   /* a piece cued: its label over the scene, on every page, until it comes */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u)
            draw_play();
        return;
    }
    if (plat_ms() < crate_until || plat_ms() < flip_until) {   /* the crate after a change of style, the card after a FLIP: the city in them moves at the Play screen's rate */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u) {
            if (plat_ms() < crate_until)
                draw_crate();
            else
                draw_flip_card();
        }
        return;
    }
    h = hash(h, ui.theme);
    if (!mix_show() && shift_show()) {           /* SEL held: what the shift does */
        take_fold = 0;
        h = hash(0x53484654u, (uint32_t)ui.theme | (uint32_t)ui.scm << 8 | (uint32_t)ui.scm_pg << 9);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_shift();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (mix_show()) {                            /* GLO held: the track mix */
        take_fold = 0;
        h = hash(hash(hash(0x4D495821u, (uint32_t)ui.trk_m | (uint32_t)ui.trk_s << 7 | (uint32_t)ui.theme << 14), plat_cpu_pct() | plat_xruns() << 8 | plat_core2() << 24 | plat_cpu1_pct() << 26 | (uint32_t)en_shed_level << 30),
                 (uint32_t)ui.dj_on << 4 | (uint32_t)ui.dj_len << 27 | (uint32_t)ui.dj_piece << 7 |
                     (uint32_t)ui.dj_phase << 8 | (uint32_t)ui.dj_n << 12);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_mix();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (ui.fx_menu) {
        h = hash(hash(0x46584D4Eu, h32(ui.fx_mask) ^ (uint32_t)ui.theme << 28), h32(ui.fx_lock));
        h = hash(h, (uint32_t)fx_bank << 29);
        h = hash(h, ui.fx_page | (uint32_t)ui.gx_pat << 4 | (uint32_t)ui.fxs[EN_FXS_GX_LEN] << 20 | (uint32_t)ui.gx_tgt << 25);
        if (ui.fx_page == 1)
            h = hash(h, (uint32_t)(gx_head() + 1));
        h = hash(h, ui.flex_last | (uint32_t)ui.flex_cur << 8 | (uint32_t)ui.flex_lock << 16);
        if (ui.fx_page > 1) {                     /* a page's drawing follows its settings, and moves */
            int j;
            h = hash(h, scope_tick());
            for (j = 0; j < EN_NFXS; j++)
                h = hash(h, ui.fxs[j]);
        }
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            if (ui.fx_page)
                draw_fxedit();
            else
                draw_fx();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (ui.help) {
        take_fold = 0;
        h = hash(0x48454C50u, ui.help | (uint32_t)ui.theme << 8);
        if (ui.help - 1 == B_GLO)                /* the load, as it changes */
            h = hash(h, plat_cpu_pct() | plat_xruns() << 8 | plat_core2() << 24 | plat_cpu1_pct() << 26);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_help();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (ui.view == V_PERF) {                     /* PERFORM: its scene moves, so fifteen frames a second as the Play screen */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u)
            draw_perf();
        return;
    }
    if (scope_kind(ui.view)) {                   /* a page that shapes a sound: its curve */
        h = hash(hash(0x53434F50u, ui.view | (uint32_t)ui.theme << 8), scope_tick());
        for (i = 0; i < 4; i++)
            h = hash(h, (uint32_t)knob_get(view_knob((int)i)) + 100u);
        h = hash(h, (uint32_t)proj.par[P_CM_DEC] | (uint32_t)proj.par[P_CM_STYLE] << 8 | (uint32_t)proj.par[P_CM_RATE] << 12 | (uint32_t)proj.par[P_CM_RANGE] << 16);
        h = hash(h, (uint32_t)proj.par[P_AC_ENV] | (uint32_t)proj.par[P_ECHO] << 8 | (uint32_t)proj.par[P_SIZE] << 16 |
                        (uint32_t)proj.par[P_PL_RATE] << 24);
        if (ui.view == V_GROOVE) {
            int l;
            for (l = 0; l < EN_NLANE; l++)
                h = hash(h, (uint32_t)proj.par[P_DENS + l] | (uint32_t)proj.par[P_LSRC + l] << 8 | (uint32_t)en_pats[en_pat_now][l] << 16 | (uint32_t)en_lane_pos[l] << 11);
            h = hash(h, (uint32_t)ui.lane | (uint32_t)en_pat_now << 4 | (uint32_t)en_playing << 8);
        }
        if (ui.view == V_ACSTEP) {
            int s;
            as_sync();
            for (s = 0; s < 16; s++)
                h = hash(h, (uint32_t)ui.as_off[s] | (uint32_t)ui.as_oct[s] << 4);
            h = hash(h, (uint32_t)ui.as_gate | (uint32_t)ui.as_acc << 16);
            h = hash(h, (uint32_t)ui.as_slide | (uint32_t)ui.astp << 16 | (uint32_t)proj.par[P_AC_LOCK] << 24 | (uint32_t)en_acid_pos << 25);
        }
        if (ui.view == V_CMSTEP) {
            int s;
            for (s = 0; s < 16; s++)
                h = hash(h, (uint32_t)en_cm_rung[s] | (uint32_t)en_cm_lvl[s] << 4);
            h = hash(h, (uint32_t)ui.pstp | (uint32_t)proj.par[P_CM_LOCK] << 8 | (uint32_t)en_cm_pos << 12 | (uint32_t)en_playing << 16);
        }
        if (ui.view == V_STEPS) {
            int s;
            for (s = 0; s < 16; s++)
                h = hash(h, (uint32_t)en_mod[ui.lane % EN_NLANE][s]);
            h = hash(h, (uint32_t)ui.lane | (uint32_t)ui.stp << 4 | (uint32_t)en_pat_now << 8 | (uint32_t)en_lane_pos[ui.lane % EN_NLANE] << 12 | (uint32_t)proj.par[P_DENS + ui.lane % EN_NLANE] << 20);
        }
        if (ui.view == V_DRONE) {                /* the bass motion: the bar's cells, the step playing, the Sub move */
            uint8_t sc[4], wc[4];
            en_bass_motion_cells(sc, wc);
            h = hash(h, (uint32_t)sc[0] | (uint32_t)sc[1] << 8 | (uint32_t)sc[2] << 16 | (uint32_t)sc[3] << 24);
            h = hash(h, (uint32_t)wc[0] | (uint32_t)wc[1] << 8 | (uint32_t)wc[2] << 16 | (uint32_t)wc[3] << 24);
            h = hash(h, (uint32_t)en_drum_pos | (uint32_t)en_playing << 4 | (uint32_t)proj.sub_flat << 8);
        }
        if (ui.view == V_MASTER)
            h = hash(h, (uint32_t)(en_comp_gr * 2.0f) | (uint32_t)(en_lim_gr * 2.0f) << 8 | (uint32_t)(en_out_peak * 40.0f) << 16);
        if (ui.view == V_MIXER) {
            int d;
            float dg = 0.0f;
            for (d = 0; d < EN_NLANE; d++)
                dg = fm_maxf(dg, en_drum_glow[d]);
            h = hash(h, (uint32_t)(en_pad_level * 20.0f) | (uint32_t)(en_bass_level * 20.0f) << 5 | (uint32_t)(en_acid_level * 20.0f) << 10 |
                            (uint32_t)(en_cm_level * 20.0f) << 15 | (uint32_t)(dg * 20.0f) << 20 | (uint32_t)(en_out_peak * 20.0f) << 25);
            h = hash(h, (uint32_t)ui.trk_m | (uint32_t)ui.trk_s << 8 | (uint32_t)proj.par[P_CM_LVL] << 16);
            h = hash(h, (uint32_t)ui.mix_trk | (uint32_t)proj.par[P_PAN] << 4 | (uint32_t)proj.par[P_PAN1] << 11 | (uint32_t)proj.par[P_PAN2] << 18 | (uint32_t)proj.par[P_PAN3] << 25);
            h = hash(h, (uint32_t)proj.par[P_PAN4]);
        }
        h = hash(h, (uint32_t)(proj.par[P_PL_DEPTH] | proj.par[P_DL_SHAPE] << 8 | proj.par[P_DL_RATE] << 12 | proj.par[P_DL_DEPTH] << 16));
        h = hash(h, (uint32_t)proj.genre);       /* (the scene behind is still: it changes with the style) */
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_backdrop();
            draw_scope(scope_kind(ui.view));
            band_blit(MAIN_Y);
        }
        return;
    }
    for (i = 0; i < EN_NLANE; i++)
        h = hash(h, en_pats[ui.view == V_SEQ ? seq_pat() : en_pat_now][i] | (uint32_t)q16(en_drum_glow[i]) << 16);
    h = hash(h, en_drum_pos | (uint32_t)en_pat_now << 8 | (uint32_t)en_pat_next << 12 | (uint32_t)en_pulse_rest << 16 |
                    (uint32_t)ui.view << 20);
    if (ui.view == V_SEQ) {
        h = hash(h, ui.lane | (uint32_t)proj.par[P_PATTERN] << 16);
        for (i = 0; i < EN_NLANE; i++)
            h = hash(h, (uint32_t)proj.par[P_PROB + i] | (uint32_t)proj.par[P_LLEN + i] << 8 | (uint32_t)proj.par[P_LSRC + i] << 16);
        if (h == ui.sig[1])
            return;
        ui.sig[1] = h;
        cv_begin(240, MAIN_H, K_BG);
        draw_seq();
        band_blit(MAIN_Y);
        return;
    }
    if (ui.view == V_TEMPO) {                    /* the home page (the tempo page): the Play screen, fifteen frames a second */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u)
            draw_play();
        return;
    }
    ui.sig[1] = 0;                               /* the other pages without a picture of their own: the Play screen's city */
    if (ui.frame % 4u == 0u)
        draw_play();
}

/* the knob strip (X0X's): a rule with the page's name and a dot a page at its right end; under it a
 * cell a knob: its name, a ring (or pips, for a switch of a few positions), the value. The knob being
 * turned is drawn on a tint. Only redrawn when what it shows changes. */
static uint16_t view_color(void)                /* the page's voice in its colour: the pad, the drone, the acid, the drums */
{
    const int g = group_of(ui.view == V_SEQ ? V_DRUMS : ui.view);
    switch (g >= 0 ? GROUP[g].btn : -1) {
    case B_LFO: return K_BASS;
    case B_EDIT: return K_ACID;
    case B_ARP: return PLUCK_COL;
    case B_SEQ: return K_PULSE;
    case B_HOME: return KC_REPEAT;
    default: return K_PAD;
    }
}

/* the tabs as stations on a metro line, a station a group of pages: the one you are in is a filled disc
 * with the group's letter, and a pip a page after it; the others are rings in their group's colour */
static void tab_chain(void)
{
    const int v = ui.view == V_SEQ ? V_DRUMS : ui.view >= V_PERF ? V_TEMPO : (int)ui.view;
    int cur = 0, i;
    int32_t x, gap, here_w;
    for (i = 0; i < NTB; i++)
        if (v >= TB[i].first && v < TB[i].first + TB[i].n)
            cur = i;
    here_w = 15 + (TB[cur].n > 1 ? 2 + TB[cur].n * 4 : 0);
    gap = (232 - here_w) / (NTB - 1);               /* the other stations share what the current one leaves */
    cv_rect(4, 17, 232, 1, K_LINE);
    x = 4;
    for (i = 0; i < NTB; i++) {
        if (i == cur) {
            char l[2] = {TB[i].ltr, 0};
            int p;
            cv_round(x, 10, 15, 15, 7, tb_col(i));   /* (odd, so the letter has a middle column and row) */
            text_c(x + 7, 11, &FONT_XS, l, K_BG);
            for (p = 0; TB[i].n > 1 && p < TB[i].n; p++)
                cv_rect(x + 17 + p * 4, 15, 2, 5, p == v - TB[i].first ? tb_col(i) : mix(tb_col(i), K_BG, 11));
            x += gap + here_w - 14;
        } else {
            cv_round(x + 2, 13, 9, 9, 4, mix(tb_col(i), K_BG, 4));
            cv_round(x + 4, 15, 5, 5, 2, K_BG);
            x += gap;
        }
    }
}

static void draw_knobs(void)
{
    uint32_t h = hash(2166136261u, ui.view | (uint32_t)ui.touched << 8 | (uint32_t)ui.lane << 16 | (uint32_t)ui.theme << 24), i;
    h = hash(h, (uint32_t)proj.par[P_PADTONE] | (uint32_t)proj.par[P_DR_INST] << 3 | (uint32_t)proj.par[P_AC_WAVE] << 6 |
                (uint32_t)(proj.par[P_KIT_KICK] | proj.par[P_KIT_SNARE] << 3 | proj.par[P_KIT_HAT] << 6) << 9 |
                (uint32_t)proj.par[P_KIT_PERC] << 18);
    h = hash(h, (uint32_t)proj.par[P_LINKS] << 8 |
                    (uint32_t)(proj.par[oct_par(ui.view)] + 8) << 12);
    if (ui.view == V_GLOBAL)
        h = hash(h, (uint32_t)proj.piece | (uint32_t)ui.far << 8 |
                        (uint32_t)project_saved(proj.piece) << 12);
    int now_touch = plat_ms() < ui.touch_until;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(view_knob((int)i)) + 100u);
    h = hash(h, (uint32_t)now_touch | (uint32_t)ui.fx_menu << 1 | (uint32_t)ui.fx_page << 2 | (uint32_t)fx_bank << 10 | (uint32_t)(ui.btn >> B_SEL & 1u) << 20);
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    {   /* the rule; at its right end, where you are: the page, then the dots */
        char t[24];
        int k;
        const int ndots = ui.fx_menu ? (ui.fx_page ? NFXP : 3) : NDIAL;   /* the dots: the pages; in the FX menu the banks, in an effect's settings the edit pages */
        int32_t xd = 237 - ndots * 5, xt;
        if (ui.view == V_SEQ) {
            char u[24] = "SEQ: ";
            caps(u + 5, EN_LANE_NAME[ui.lane], (int)sizeof u - 5);
            caps(t, u, sizeof t);
        } else if (ui.fx_menu) {
            caps(t, ui.fx_page ? FXP[ui.fx_page - 1].name : "FX", sizeof t);
        } else {
            t[0] = 0;                            /* (the header names the page) */
        }
        int32_t xl = 0;                          /* where the left text ends: the page's name only if it clears it */
        xt = xd - 5 - text_w(&FONT_XS, t);
        if (ui.view == V_GLOBAL) {               /* Global: the piece's state, and what SAVE does */
            char u[24];
            int32_t xs;
            caps(u, now_name(), 4);
            if (ui.far) {
                const char *q = " SAVE: STORE";
                int j = 0;
                while (u[j])                     /* (after the tag, "01" or "L03") */
                    j++;
                while (*q && j < 23)
                    u[j++] = *q++;
                u[j] = 0;
            } else {
                const char *q = project_saved(proj.piece) ? " STORED" : " FACTORY";
                int j = 0;
                while (u[j])
                    j++;
                while (*q && j < 23)
                    u[j++] = *q++;
                u[j] = 0;
            }
            xs = cv_text(4, -1, &FONT_XS, u, ui.far ? K_TEXT : K_DIM);
            if (xt - 9 > xs + 4)
                cv_rect(xs + 4, 5, xt - 9 - xs - 4, 1, K_LINE);
            xl = xs;
        } else {                                 /* the voice's sound (the drums: the kit), then the rule */
            char u[16], t[16];
            int32_t xs;
            int vc = voice_of(ui.view);
            if (vc >= 0) {
                en_param_text(SOUND_PAR[vc], proj.par[SOUND_PAR[vc]], t);
                caps(u, t, sizeof u);
            } else if (ui.view == V_CMEL || ui.view == V_CMEL2 || ui.view == V_CMVU || ui.view == V_CMSTEP) {
                caps(u, EN_CM_SOUND[(unsigned)proj.par[P_CM_SND] < EN_NCMSND ? proj.par[P_CM_SND] : 0], sizeof u);
            } else if (kit_view(ui.view)) {
                int k = proj.par[P_KIT_KICK];
                int same = proj.par[P_KIT_SNARE] == k && proj.par[P_KIT_HAT] == k && proj.par[P_KIT_PERC] == k;
                caps(u, same ? EN_KIT_NAME[(unsigned)k < EN_NKIT ? k : 0] : "Mixed kit", sizeof u);
            } else {
                caps(u, "DUBPLATE", sizeof u);
            }
            if (now_touch && ui.touched >= 0 && view_knob(ui.touched) == K_MIX)   /* the MIX fader in your hand: which way fades what */
                xs = cv_text(4, -1, &FONT_XS, "TONAL < MIX > DRUMS", K_ACC);
            else
                xs = cv_text(4, -1, &FONT_XS, u, K_DIM);
            if (proj.par[P_LK_KICK] || proj.par[P_LK_SNARE] || proj.par[P_LK_HAT] || proj.par[P_LK_PERC])   /* a link up: said beside it */
                xs = cv_text(xs + 5, -1, &FONT_XS, "+LINK", K_ACC);
            else if (ui.view == V_LINKS)
                xs = cv_text(xs + 5, -1, &FONT_XS, "LINKS OFF", K_DIM);
            {   /* the octave OCT moves here, if it isn't home: "OCT+1" (the song's, off a voice: "SONG-2") */
                int op = oct_par(ui.view), ov = proj.par[op];
                if (ov) {
                    char o[10];
                    const char *pre = op == P_OCT ? "SONG" : "OCT";
                    int j = 0;
                    while (*pre)
                        o[j++] = *pre++;
                    o[j++] = ov > 0 ? '+' : '-';
                    o[j++] = (char)('0' + (ov > 0 ? ov : -ov));
                    o[j] = 0;
                    if (xs + 5 + text_w(&FONT_XS, o) < xt - 8)
                        xs = cv_text(xs + 5, -1, &FONT_XS, o, K_TEXT);
                }
            }
            if (xt - 9 > xs + 4)
                cv_rect(xs + 4, 5, xt - 9 - xs - 4, 1, K_LINE);
            xl = xs;
        }
        if (xt >= xl + 6)                        /* (a long sound name, a link tag or the store's state would run into it) */
            cv_text(xt, -1, &FONT_XS, t, K_ACC);
        if (!ui.fx_menu && (ui.btn >> B_SEL & 1u))
            cv_text(4, 14, &FONT_XS, ui.view == V_SEQ ? "SEL: KEYS=PATTERNS KNOBS=TRICKS" : "SEL: SAVE=STORE ALGO=SOUND", K_ACC);   /* the footer hint: what shift does here */
        else if (!ui.fx_menu)
            tab_chain();                          /* tabs, a chip a group */
        else for (k = 0; k < ndots; k++) {
            int cur, same;
            if (ui.fx_menu) {
                cur = k == (ui.fx_page ? fx_pos(ui.fx_page) : (int)fx_bank);
                same = 0;
            } else {
                cur = k == ui.view || (ui.view == V_SEQ && k == V_DRUMS);
                same = group_of(k) >= 0 && group_of(k) == group_of(ui.view == V_SEQ ? V_DRUMS : ui.view);
            }
            cv_rect(xd + k * 5, 17, 3, 4, cur ? K_ACC : same ? K_DIM : K_LINE);
        }
    }
    for (i = 0; i < 4; i++) {
        int k = view_knob((int)i), lo, hi, v, hot = now_touch && ui.touched == (int)i;
        int32_t x = (int32_t)i * 60, cx = x + 30;
        char t[16];
        const uint16_t fill = hot ? K_ACC : ui.view == V_TEMPO || ui.view == V_PERF ? STYLE_COL : view_color();   /* the home screens in the style's colour */
        if (k == K_NONE)
            continue;
        {                                        /* the label, the value large, a bar under it */
            char vt[16];
            knob_range(k, &lo, &hi);
            v = knob_get(k);
            if (i)
                cv_rect(x, 27, 1, 40, K_LINE);
            if (hot) {                           /* the knob in your hand: a square card, a tab on its left edge */
                cv_rect(x + 3, 25, 54, 43, K_PANEL);
                cv_rect(x + 3, 25, 2, 43, K_ACC);
            }
            caps(t, view_label((int)i), sizeof t);
            text_c(cx, 26, &FONT_XS, t, hot ? K_TEXT : K_DIM);
            knob_text(k, t);
            caps(vt, t, sizeof vt);
            {                                    /* the value in the largest type that fits the card right of its tab (a long name steps down: M, B, S, then XS), its capitals centred between the label and the bar (rows 36 .. 62) */
                const felucca_font_t *vf = &FONT_M;
                int32_t vy = 38;
                if (text_w(vf, vt) > 52)
                    vf = &FONT_B, vy = 41;
                if (text_w(vf, vt) > 52)
                    vf = &FONT_S, vy = 41;
                if (text_w(vf, vt) > 52)
                    vf = &FONT_XS, vy = 43;
                text_c(cx + hot, vy, vf, vt, hot ? K_ACC : K_TEXT);   /* (held: centred right of the tab) */
            }
            {                                    /* the value as twelve segments; bipolar ones and the MIX fader lit from the middle, the fader's middle marked */
                const uint16_t off = mix(K_BG, K_LINE, hot ? 6 : 10);
                int lit = 0, end = 0;
                if (hi > lo) {
                    const int m = (int)((int32_t)(v - lo) * 12 / (hi - lo));
                    if (lo < 0 || k == K_MIX)
                        lit = m < 6 ? m : 6, end = m < 6 ? 6 : m;
                    else
                        end = m;
                }
                cv_segs(cx - 24, 63, 12, 3, lit, end, fill, off);
                if (k == K_MIX)
                    cv_rect(cx - 1, 61, 1, 7, K_TEXT);
            }
        }
    }
    band_blit(KNB_Y);
}

static void leds(void)
{
    uint32_t b = 0, k = 0, i, ap = pool_abs();
    int g = group_of(ui.view == V_SEQ ? V_DRUMS : ui.view);
    if (g >= 0)
        b |= 1u << GROUP[g].btn;
    if (en_playing || (en_cued && (ui.frame / 8u) & 1u))   /* blinking: waiting for the outside clock's bar */
        b |= 1u << B_PLAY;
    if (ui.jst_rec && (!ui.jst_arm || (ui.frame / 8u) & 1u))
        b |= 1u << B_REC;                     /* recording; blinking: the count-in */
    if (ui.fx_lock && !ui.fx_menu && (ui.frame / 16u) & 1u)
        b |= 1u << B_FX;                         /* effects locked on, the menu closed: FX blinks */
    if (en_sec != EN_SEC_GROOVE || (en_sec_req && (ui.frame / 8u) & 1u))   /* a section; blinking: on its way */
        b |= 1u << B_SAVE;
    if (ui.btn >> B_SEL & 1u) {                  /* shift: the pattern chosen; the one playing blinks if not */
        b |= 1u << B_SEL;
        if (ui.fx_menu)
            b |= 1u << B_FX;
        k |= 1u << WHITE_KEY[proj.par[P_PATTERN] % EN_NPAT];
        if (en_pat_now != proj.par[P_PATTERN] && (ui.frame / 8u) & 1u)
            k |= 1u << WHITE_KEY[en_pat_now % EN_NPAT];
        if (ui.view == V_SEQ)                    /* and the copy's targets */
            for (i = 0; i < EN_NPAT; i++)
                if ((int)i != seq_pat())
                    k |= 1u << BLACK_KEY[i];
    } else if (ui.saver_on && ui.lights) {      /* the light show over the dark screensaver (STAGE: Lights) */
        const int st = en_playing ? (int)en_drum_pos : (int)((ui.frame / 6u) & 15u);
        if (en_sec == EN_SEC_BREAK) {            /* a breakdown breathes: the white keys and the black ones in turn */
            const uint32_t ph = (ui.frame / 24u) & 1u;
            for (i = 0; i < 16; i++)
                if ((i & 1u) == ph)
                    k |= 1u << WHITE_KEY[i];
            for (i = 0; i < 11; i++)
                if ((i & 1u) != ph)
                    k |= 1u << BLACK_KEY[i];
        } else if (en_sec == EN_SEC_BUILD) {     /* a build fills the white keys from the left, over its bars */
            const uint32_t n = 1u + (en_bars % 64u) / 4u;
            for (i = 0; i < 16 && i < n; i++)
                k |= 1u << WHITE_KEY[i];
        } else {                                 /* a groove: two chasers; the black keys flash with the kick and the snare */
            k |= 1u << WHITE_KEY[st] | 1u << WHITE_KEY[(st + 8) & 15];
            if (en_drum_glow[0] > 0.5f)
                for (i = 0; i < 11; i += 2)
                    k |= 1u << BLACK_KEY[i];
            if (en_drum_glow[1] > 0.5f)
                for (i = 1; i < 11; i += 2)
                    k |= 1u << BLACK_KEY[i];
        }
    } else if (mix_show()) {                     /* GLO held: the keys muted and soloed */
        for (i = 0; i < NKEYS; i++)
            if (mix_state((int)i))
                k |= 1u << i;
    } else if (ui.fx_menu && ui.fx_page == 1) {  /* the gate's page: the steps open, the one playing blinking */
        const int len = ui.fxs[EN_FXS_GX_LEN], head = gx_head();
        b |= 1u << B_FX;
        for (i = 0; i < 16; i++)
            if (((int)i < len && (ui.gx_pat >> i & 1u)) ^ (int)((int)i == head))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.fx_menu && ui.fx_page) {       /* another effect's page: FX lit */
        b |= 1u << B_FX;
    } else if (ui.fx_menu) {                     /* FX: lit; the keys held */
        b |= 1u << B_FX;
        for (i = 0; i < NKEYS; i++)
            if (key_on((int)i))
                k |= 1u << i;
    } else if (ui.view == V_ACSTEP) {            /* the acid steps: the notes of the line lit among them, the step chosen too */
        as_sync();
        for (i = 0; i < 16; i++)
            if ((uint32_t)i == (uint32_t)(ui.astp & 15u) || (uint32_t)(ui.as_gate >> i & 1u) ^ (uint32_t)(en_playing && i == en_acid_pos))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.view == V_CMSTEP) {            /* the pluck steps: likewise */
        for (i = 0; i < 16; i++)
            if ((uint32_t)i == (uint32_t)(ui.pstp & 15u) || (uint32_t)(en_cm_lvl[i] != 0) ^ (uint32_t)(en_playing && i == en_cm_pos))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.view == V_STEPS) {             /* the steps: the step chosen lit, the lane's hits dim among them (the playhead too) */
        const int l = ui.lane % EN_NLANE;
        const uint16_t pl = en_lane_mask(l, proj.par[P_LSRC + l] ? proj.par[P_LSRC + l] - 1 : en_pat_now, proj.par[P_DENS + l]);
        for (i = 0; i < 16; i++)
            if ((i == (uint32_t)(ui.stp & 15u)) || ((pl >> i & 1u) ^ (uint32_t)(en_playing && i == en_lane_pos[l])))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.view == V_SEQ) {               /* the sequencer: the lane's hits on the white keys, the playhead */
        uint16_t bits = en_pats[seq_pat()][ui.lane];
        for (i = 0; i < 16; i++)
            if ((bits >> i & 1u) ^ (uint32_t)(en_playing && i == en_drum_pos))
                k |= 1u << WHITE_KEY[i];
    } else {
        for (i = 0; i < NKEYS; i++)
            if (ap >> ((5u + i) % 12u) & 1u)
                k |= 1u << i;
    }
    plat_glow(1);
    plat_leds(b, k);
}


