/* SPDX-License-Identifier: GPL-3.0-only */
/* The scopes: envelopes, LFOs and filters drawn from the knobs. Part of the unity build: ui.c includes it. */
/* THE SCOPES: on the pages that shape a sound the main area draws what the knobs make: the envelopes' curves, the
 * LFOs' waves, the filters' response, the echo and the reverb. The shape follows the knobs as they turn; a dot
 * runs along it so the page is alive. (Drawn from the settings, not measured: it shows the idea, not the exact milliseconds.) */
#define SC_X 12
#define SC_W 216
#define SC_Y 24
#define SC_H 90
enum { SCOPE_NONE, SCOPE_PENV, SCOPE_DENV, SCOPE_AENV, SCOPE_PLFO, SCOPE_DLFO, SCOPE_DFILT, SCOPE_AFILT, SCOPE_SPACE, SCOPE_CMEL, SCOPE_MASTER, SCOPE_MIX, SCOPE_REVERB, SCOPE_GROOVE, SCOPE_ACANS, SCOPE_STEPS, SCOPE_ACSTEP, SCOPE_CMSTEP, SCOPE_BMOTION };
static int scope_kind(int v)
{
    switch (v) {
    case V_PADENV: return SCOPE_PENV;
    case V_DRENV: return SCOPE_DENV;
    case V_ACENV: return SCOPE_AENV;
    case V_PADLFO: return SCOPE_PLFO;
    case V_DRLFO: return SCOPE_DLFO;
    case V_DRONE: return SCOPE_BMOTION;
    case V_DRFILT: return SCOPE_DFILT;
    case V_ACID: return SCOPE_AFILT;
    case V_SPACE: return SCOPE_SPACE;
    case V_MASTER: return SCOPE_MASTER;
    case V_REVERB: return SCOPE_REVERB;
    case V_MIXER: return SCOPE_MIX;
    case V_GROOVE: return SCOPE_GROOVE;
    case V_STEPS: return SCOPE_STEPS;
    case V_ACSTEP: return SCOPE_ACSTEP;
    case V_CMSTEP: return SCOPE_CMSTEP;
    case V_ACANS: return SCOPE_ACANS;
    case V_CMEL: case V_CMEL2: return SCOPE_CMEL;
    default: return SCOPE_NONE;
    }
}
static uint32_t scope_tick(void) { return plat_ms() / 90u; }       /* ~11 steps a second for the dot */

static float lfo_wave(int shape, float ph)       /* -1..1; ph in cycles */
{
    float f = ph - fm_floorf(ph);
    switch (shape) {
    case 0: return fm_sinf(ph * FM_TWO_PI);
    case 1: return f < 0.5f ? 4.0f * f - 1.0f : 3.0f - 4.0f * f;
    case 2: return 2.0f * f - 1.0f;
    case 3: return f < 0.5f ? 1.0f : -1.0f;
    case 4: return (float)(noise(2166136261u, (uint32_t)(ph * 4.0f + 100.0f)) >> 8 & 255u) * (1.0f / 127.5f) - 1.0f;
    default: return 0.6f * fm_sinf(ph * FM_TWO_PI) + 0.4f * fm_sinf(ph * 2.7f * FM_TWO_PI + 1.3f);
    }
}

static uint8_t sc_y[SC_W];
static int32_t sc_oy = SC_Y, sc_oh = SC_H;       /* the trace's top and height (the effects' pages draw it smaller) */
static void scope_trace(uint16_t col)            /* sc_y[x] (0 .. SC_H): a filled curve with a bright line, and the baseline */
{
    int32_t x;
    cv_rect(SC_X, sc_oy + sc_oh, SC_W, 1, K_LINE);
    cv_rect(SC_X, sc_oy, 1, sc_oh, K_LINE);
    for (x = 0; x < SC_W; x++) {
        const int32_t y = sc_y[x], py = x ? sc_y[x - 1] : y, hi = y > py ? y : py, lo = y > py ? py : y;
        if (y > 1)
            cv_rect(SC_X + x, sc_oy + sc_oh - y, 1, y, mix(K_BG, col, 4));
        cv_rect(SC_X + x, sc_oy + sc_oh - hi - 1, 1, hi - lo + 2, col);
    }
}
static void scope_dot(float u, uint16_t col)     /* the dot at u (0..1 across) riding the trace */
{
    const int32_t x = (int32_t)(u * (float)(SC_W - 1));
    cv_disc(SC_X + x, sc_oy + sc_oh - (int32_t)sc_y[x], 3, K_TEXT);
    cv_disc(SC_X + x, sc_oy + sc_oh - (int32_t)sc_y[x], 2, col);
}
static float scope_expo(float t, float k) { return fm_exp2f(-t * k); }

/* the same, for the effects' edit pages: the effect drawn from its settings, moving where it moves */
static int draw_fxscope(int p)
{
    const float tk = (float)(scope_tick() % 64u) * (1.0f / 64.0f);
    const uint16_t col = fx_color(FXP[p].bit);
    const int32_t H = 58;
    int32_t x;
#define FS(i) ((float)ui.fxs[i] * 0.01f)
    sc_oy = 46, sc_oh = H;
    switch (p) {
    case 1: case 2: {                            /* the phaser's notches, the flanger's comb, moving with the LFO */
        const int fl = p == 2;
        const float rate = FS(fl ? EN_FXS_FL_RATE : EN_FXS_PH_RATE), depth = FS(fl ? EN_FXS_FL_DEPTH : EN_FXS_PH_DEPTH),
                    fb = FS(fl ? EN_FXS_FL_FB : EN_FXS_PH_FB), mixv = FS(fl ? EN_FXS_FL_MIX : EN_FXS_PH_MIX),
                    sw = 0.5f + 0.5f * fm_sinf(FM_TWO_PI * tk * (float)(1 + (int)(rate * 3.0f)));
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            float y = 1.0f;
            if (fl) {
                float c = 0.5f + 0.5f * fm_cosf(FM_TWO_PI * u * (5.0f + depth * 9.0f * sw));
                c = c * (1.0f - fb * 0.6f) + c * c * fb * 0.6f;
                y = 1.0f - mixv * (1.0f - c) * 0.9f;
            } else {
                int k;
                for (k = 0; k < 3; k++) {
                    const float c = 0.18f + 0.27f * (float)k + depth * 0.14f * (sw * 2.0f - 1.0f), w = 0.055f - 0.035f * fb, d = (u - c) / w;
                    y -= mixv * 0.9f * fm_expf(-d * d);
                }
            }
            sc_y[x] = (uint8_t)(fm_clampf(y, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 4:                                      /* the tape's wobble: slow wow, fast flutter */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            const float y = 0.5f + FS(EN_FXS_TP_WOW) * 0.32f * fm_sinf(FM_TWO_PI * (u * 1.5f + tk)) +
                            FS(EN_FXS_TP_FLUT) * 0.12f * fm_sinf(FM_TWO_PI * (u * 9.0f + tk * 8.0f));
            sc_y[x] = (uint8_t)(fm_clampf(y, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 3: {                                    /* the vinyl: hiss, and pops now and then, scrolling */
        const float hiss = FS(EN_FXS_VN_HISS), lv = 0.15f + 0.85f * FS(EN_FXS_VN_LEVEL), ck = FS(EN_FXS_VN_CRACK);
        const uint32_t t0 = scope_tick() * 3u;
        for (x = 0; x < SC_W; x++) {
            const uint32_t n = noise(2166136261u, (uint32_t)x + t0), pop = noise(n >> 7, ((uint32_t)x + t0) / 4u);
            float y = 0.5f + hiss * 0.18f * ((float)(n & 255u) * (1.0f / 127.5f) - 1.0f);
            if ((pop & 127u) < (uint32_t)(ck * 14.0f))
                y += (pop & 256u ? 1.0f : -1.0f) * lv * 0.42f;
            sc_y[x] = (uint8_t)(fm_clampf(y, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 6: {                                    /* the pump: the level ducking at each hit, coming back with the release */
        const int dips = ui.fxs[EN_FXS_PM_RATE] >= 4 ? 4 : 2 << (ui.fxs[EN_FXS_PM_RATE] & 3);   /* (Kick: shown as four to the bar) */
        const float depth = FS(EN_FXS_PM_DEPTH), k = 1.0f + (1.0f - FS(EN_FXS_PM_REL)) * 14.0f;
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1) * (float)dips, f = u - fm_floorf(u);
            sc_y[x] = (uint8_t)((1.0f - depth * scope_expo(f, k)) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 9: {                                    /* the brake: the speed to a stop, then spinning back up */
        const float dn = 0.1f + 0.5f * FS(EN_FXS_BR_TIME), up = 0.05f + 0.3f * FS(EN_FXS_BR_RET), a = 0.12f;
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            float y;
            if (u < a)
                y = 1.0f;
            else if (u < a + dn)
                y = (1.0f - (u - a) / dn) * (1.0f - (u - a) / dn);
            else if (u > 1.0f - up)
                y = (u - (1.0f - up)) / up;
            else
                y = 0.0f;
            sc_y[x] = (uint8_t)(y * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 7:                                      /* the riser: the filter and the wash climbing to the top */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)((0.12f + 0.88f * u * u) * (0.35f + 0.65f * FS(EN_FXS_RS_FILT)) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 5: {                                    /* the roll: its hits, closer and louder as it speeds up */
        const float s0 = 0.30f * fm_exp2f(-(float)ui.fxs[EN_FXS_RL_START]), s1 = 0.30f * fm_exp2f(-(float)ui.fxs[EN_FXS_RL_END]),
                    sw = FS(EN_FXS_RL_SWELL);
        float u = 0.02f;
        cv_rect(SC_X, sc_oy + sc_oh, SC_W, 1, K_LINE);
        while (u < 1.0f) {
            const int32_t bh = (int32_t)((float)(H - 6) * (0.35f + 0.65f * sw * u + 0.0f * tk));
            cv_rect(SC_X + (int32_t)(u * (float)(SC_W - 6)), sc_oy + sc_oh - bh, 4, bh, col);
            u += fm_maxf(s0 + (s1 - s0) * u, 0.024f);
        }
        return 1;
    }
    case 11: {                                   /* the sweep: the filter's cutoff going up and down */
        const int cyc = 1 << (ui.fxs[EN_FXS_SW_RATE] > 2 ? ui.fxs[EN_FXS_SW_RATE] - 2 : 0);
        const float depth = 0.1f + 0.9f * FS(EN_FXS_SW_DEPTH);
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1) * (float)cyc, f = u - fm_floorf(u), tri = f < 0.5f ? f * 2.0f : 2.0f - f * 2.0f;
            sc_y[x] = (uint8_t)((0.1f + 0.9f * tri * depth) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 10:                                     /* half time: the speed falling to a half, a quarter */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1), sp = 1.0f / (ui.fxs[EN_FXS_HF_SPEED] == 0 ? 1.5f : ui.fxs[EN_FXS_HF_SPEED] == 1 ? 2.0f : 4.0f),
                        sl = 0.03f + 0.4f * FS(EN_FXS_HF_SLIDE), f = fm_clampf((u - 0.2f) / sl, 0.0f, 1.0f);
            sc_y[x] = (uint8_t)((1.0f - (1.0f - sp) * f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 19: {                                   /* talk: the two formants (F1 above, F2) through the cycle */
        static const float VF1[5] = {700.0f, 530.0f, 270.0f, 570.0f, 300.0f}, VF2[5] = {1220.0f, 1840.0f, 2290.0f, 840.0f, 870.0f};
        const float depth = 0.15f + 0.85f * FS(EN_FXS_TK_DEPTH);
        uint8_t f2[SC_W];
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1) * 2.0f, ph = u - fm_floorf(u), tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f,
                        pos = fm_clampf(tri * 4.0f * depth, 0.0f, 4.0f);
            const int i = pos >= 4.0f ? 3 : (int)pos;
            const float fr = pos - (float)i, a = VF1[i] + (VF1[i + 1] - VF1[i]) * fr, b = VF2[i] + (VF2[i + 1] - VF2[i]) * fr;
            sc_y[x] = (uint8_t)(a * (float)(H - 6) / 2400.0f);
            f2[x] = (uint8_t)(b * (float)(H - 6) / 2400.0f);
        }
        scope_trace(mix(K_BG, col, 7));
        for (x = 0; x < SC_W; x++)
            cv_rect(SC_X + x, sc_oy + sc_oh - f2[x] - 1, 1, 2, col);
        return 1;
    }
    case 20:                                     /* wah: the band-pass at its lowest, and where the loudness will push it */
        for (x = 0; x < SC_W; x++) {
            const float k = 0.7f - 0.0058f * (float)ui.fxs[EN_FXS_WH_RESO], f = 20.0f * fm_exp2f((float)x / (float)(SC_W - 1) * 10.0f),
                        fc = 280.0f * fm_exp2f(4.0f * FS(EN_FXS_WH_RANGE) * (0.25f + 0.5f * tk)), r = f / fc, a = 1.0f - r * r,
                        m = (r * k) / fm_sqrtf(a * a + r * r * k * k + 1e-6f);
            sc_y[x] = (uint8_t)(fm_clampf(m, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 18: {                                   /* Flex Beat: the last pad's bar, a column a sixteenth */
        int s;
        cv_rect(SC_X, sc_oy + sc_oh, SC_W, 1, K_LINE);
        for (s = 0; s < 16; s++) {
            const uint8_t b = en_flex_step(ui.flex_last, s);
            const int e = b & 15, rev = b >> 4 & 1, mute = b >> 5 & 1, div = b >> 6 & 3;
            const int32_t x = SC_X + 4 + s * 13, full = H - 4, hh = e == 15 ? full : 12 + (7 - e) * 5;
            if (mute) {
                cv_rect(x, sc_oy + sc_oh - 4, 11, 2, K_LINE);
            } else if (e == 15) {                /* live: a box */
                cv_frame(x, sc_oy + sc_oh - full, 11, full, KC_FLEX);
            } else {
                int k;
                cv_rect(x, sc_oy + sc_oh - hh, 11, hh, rev ? K_ACC : KC_FLEX);
                for (k = 1; k < (1 << div); k++)   /* a stutter: cut in two, four, eight */
                    cv_rect(x + k * 11 / (1 << div), sc_oy + sc_oh - hh, 1, hh, K_BG);
            }
            if (en_playing && en_flx_state == 2 && (int)(en_bars & 15u) == s)   /* (the step playing in the bar: marked) */
                cv_rect(x, sc_oy + sc_oh + 3, 11, 2, K_TEXT);
        }
        return 1;
    }
    case 14:                                     /* the reverse swell: a tail running backwards into the beat */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)(u * u * u * (0.4f + 0.6f * FS(EN_FXS_RV_MIX)) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    default:
        return 0;
    }
#undef FS
}

static void draw_scope(int kind)
{
    const float tk = (float)(scope_tick() % 64u) * (1.0f / 64.0f);
    const char *title = "", *sub = "";
    uint16_t col = K_PAD;
    int32_t x;
    sc_oy = SC_Y, sc_oh = SC_H;
    if (kind == SCOPE_REVERB) {                  /* the reverb: the gap of the predelay, then the tail by its type */
        static const char *const TY[3] = {"PLATE", "SHIMMER", "GATED"};
        const int ty = proj.par[P_RV_TYPE] < 0 ? 0 : proj.par[P_RV_TYPE] > 2 ? 2 : proj.par[P_RV_TYPE];
        const float len = 0.25f + 0.75f * (float)proj.par[P_SIZE] * 0.01f, amt = (float)proj.par[P_RV_X] * 0.01f,
                    gap = (6.0f + 24.0f * (float)proj.par[P_RV_PRE] * 0.01f) * (1.0f / 30.0f) * 0.2f, hold = 0.12f + 0.45f * amt;
        col = PLUCK_COL;
        cv_text(6, 2, &FONT_B, "REVERB", col);
        cv_text(6 + text_w(&FONT_B, "REVERB") + 8, 6, &FONT_XS, TY[ty], K_TEXT);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, ty == 1 ? "AN OCTAVE UP, BLOOMING IN THE TAIL" : ty == 2 ? "CUT OFF AFTER THE HOLD" : "THE PLATE'S TAIL, AFTER THE PREDELAY", K_DIM);
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            float y = 0.0f;
            if (u >= gap) {
                const float tt = (u - gap) / (1.0f - gap);
                y = 0.8f * scope_expo(tt / len, 4.0f);
                if (ty == 1) {                   /* the bloom: humps late in the tail, as high as the amount */
                    const float b1 = tt - 0.3f, b2 = tt - 0.55f;
                    y += amt * 0.35f * (fm_expf(-b1 * b1 * 90.0f) + 0.7f * fm_expf(-b2 * b2 * 90.0f));
                } else if (ty == 2) {
                    y = tt < hold ? 0.8f * scope_expo(tt / (len * 3.0f), 2.0f) : 0.0f;
                }
                y = fm_minf(y, 1.0f);
            }
            sc_y[x] = (uint8_t)(y * (float)(SC_H - 8));
        }
        scope_trace(col);
        cv_rect(SC_X, SC_Y + SC_H - 6, (int32_t)(gap * (float)SC_W), 2, K_ACC);   /* the predelay */
        return;
    }
    if (kind == SCOPE_ACANS) {                   /* the acid's answer: the line as it is played (the call), and as it is answered, a dot a step at its note's height */
        static const char *const RN[9] = {"AS IT IS", "OCTAVE", "FIFTH", "THIRD", "MIRROR", "REVERSE", "ROTATE", "SPARSE", "ACCENTS"};
        static const char *const RD[5] = {"DOWN 2", "DOWN", "SAME REGISTER", "UP", "UP 2"};
        const int resp = proj.par[P_AC_RESP], rk = resp / 5, len = en_acid_len ? en_acid_len : 16;
        int row, s;
        static const char *const ORD[16] = {"EVERY 2ND BAR", "EVERY 3RD BAR", "EVERY 4TH BAR", "EVERY 5TH BAR", "EVERY 6TH BAR", "EVERY 7TH BAR", "EVERY 8TH BAR", "BAR BEFORE A DRUM CHANGE",
                                            "EVERY 2ND LOOP", "EVERY 3RD LOOP", "EVERY 4TH LOOP", "EVERY 5TH LOOP", "EVERY 6TH LOOP", "EVERY 7TH LOOP", "EVERY 8TH LOOP", "LOOP AFTER A DRUM FILL"};
        const char *tx = ORD[(proj.par[P_AC_EVERY] < 0 ? 0 : proj.par[P_AC_EVERY] > 7 ? 7 : proj.par[P_AC_EVERY]) + (proj.par[P_AC_CHANCE] ? 8 : 0)];
        cv_text(6, 2, &FONT_B, "ANSWER", K_ACID);
        cv_text(6 + text_w(&FONT_B, "ANSWER") + 8, 6, &FONT_XS, resp ? "THE LINE ASKS, THEN ANSWERS" : "OFF: TURN ANSWER", K_DIM);
        for (row = 0; row < 2; row++) {
            const int32_t top = row ? 78 : 30, h = 36;
            const int r = row ? resp : 0;
            if (row && resp) {
                char lb[28];
                const char *q = RN[rk], *d = RD[resp % 5];
                int j = 0;
                while (*q)
                    lb[j++] = *q++;
                lb[j++] = ' ';
                while (*d && j < 26)
                    lb[j++] = *d++;
                lb[j] = 0;
                cv_text(4, top - 8, &FONT_XS, lb, en_acid_ans ? K_TEXT : K_ACC);
            } else {
                cv_text(4, top - 8, &FONT_XS, row ? RN[0] : "CALL", en_acid_ans && !row ? K_DIM : row ? K_ACC : K_ACID);
            }
            if (row)
                cv_text(236 - text_w(&FONT_XS, tx), top - 8, &FONT_XS, tx, K_DIM);
            cv_rect(10, top + h, 220, 1, K_LINE);
            for (s = 0; s < 16; s++) {
                const int n = en_acid_preview(s, r);
                const int32_t x = 12 + s * 13;
                if (s >= len) {
                    cv_rect(x + 4, top + h - 1, 3, 1, K_LINE);
                    continue;
                }
                if (n < 0) {
                    cv_rect(x + 4, top + h - 1, 3, 1, K_LINE);
                } else {
                    const int32_t y = top + h - 3 - (int32_t)(n - 28) * (h - 5) / 68;
                    cv_rect(x, y, 10, 3, row ? K_ACC : K_ACID);
                }
                if (en_playing && s == (int)en_acid_pos)
                    cv_rect(x, top + h + 2, 10, 1, K_TEXT);
            }
        }
        return;
    }
    if (kind == SCOPE_GROOVE) {                  /* the groove: each lane as it plays (a hit added: bright; one taken out: a dash), the lane chosen framed, its source and density */
        int l, s;
        cv_text(6, 2, &FONT_B, "GROOVE", K_ACC);
        cv_text(6 + text_w(&FONT_B, "GROOVE") + 8, 6, &FONT_XS, "DENSITY, SOURCE: PER LANE", K_DIM);
        for (l = 0; l < EN_NLANE; l++) {
            const int src = proj.par[P_LSRC + l] ? proj.par[P_LSRC + l] - 1 : en_pat_now, dens = proj.par[P_DENS + l];
            const uint16_t wr = en_pats[src][l], pl = en_lane_mask(l, src, dens);
            const int32_t y = 22 + l * 17, sel = l == (int)ui.lane;
            char tx[6];
            if (sel)
                cv_rect(0, y - 1, 240, 16, K_PANEL);
            cv_text(4, y + 2, &FONT_XS, LANE_SHORT[l], sel ? K_TEXT : K_DIM);
            for (s = 0; s < 16; s++) {
                const int32_t x = 44 + s * 9;
                const int on = pl >> s & 1, was = wr >> s & 1;
                if (on)
                    cv_rect(x, y + 1, 7, 11, was ? LANE_COL(l) : K_TEXT);
                else if (was)
                    cv_rect(x, y + 5, 7, 3, K_LINE);
                else
                    cv_rect(x + 3, y + 6, 1, 1, K_LINE);
                if (en_playing && s == (int)en_lane_pos[l])
                    cv_rect(x, y + 13, 7, 1, K_TEXT);
            }
            tx[0] = proj.par[P_LSRC + l] ? 'P' : '=';
            tx[1] = proj.par[P_LSRC + l] ? (char)('0' + proj.par[P_LSRC + l]) : 0;
            tx[2] = 0;
            cv_text(192, y + 2, &FONT_XS, tx, proj.par[P_LSRC + l] ? K_ACC : K_DIM);
            itoa_u((uint32_t)dens, tx);
            cv_text(212, y + 2, &FONT_XS, tx, dens == 50 ? K_DIM : K_ACC);
        }
        return;
    }
    if (kind == SCOPE_STEPS) {                   /* the steps: the lane's sixteen steps as they play, each with its level (height), push (shift) and ratchet (the bars under it); the step chosen framed */
        static const uint8_t NH[8] = {1, 2, 3, 4, 6, 2, 3, 4};                            /* a ratchet's hits */
        static const uint8_t RV[8][6] = {{9, 0, 0, 0, 0, 0}, {9, 7, 0, 0, 0, 0}, {9, 7, 5, 0, 0, 0}, {9, 7, 5, 4, 0, 0},
                                         {9, 8, 7, 6, 5, 4}, {3, 9, 0, 0, 0, 0}, {4, 6, 9, 0, 0, 0}, {3, 5, 7, 9, 0, 0}};   /* and their heights */
        static const uint8_t LH[4] = {36, 12, 22, 46};                                    /* a level's height */
        const int l = ui.lane % EN_NLANE, src = proj.par[P_LSRC + l] ? proj.par[P_LSRC + l] - 1 : en_pat_now;
        const uint16_t pl = en_lane_mask(l, src, proj.par[P_DENS + l]);
        int s;
        char tx[24];
        cv_text(6, 2, &FONT_B, "STEPS", LANE_COL(l));
        cv_text(6 + text_w(&FONT_B, "STEPS") + 8, 6, &FONT_XS, "RATCHET, PUSH, LEVEL: PER STEP", K_DIM);
        cv_text(4, 22, &FONT_XS, LANE_SHORT[l], K_TEXT);
        cv_text(34, 22, &FONT_XS, "KEYS CHOOSE THE STEP", K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x0 = 16 + s * 13;
            const uint32_t md = en_mod[l][s];
            const int on = pl >> s & 1, rt = (int)(md & 7u), pu = (int)(md >> 3 & 7u), lv = (int)(md >> 6), cur = s == (int)(ui.stp & 15u);
            if (cur)
                cv_rect(x0 - 1, 34, 13, 70, K_PANEL);
            if (s % 4 == 0)
                cv_rect(x0 - 1, 33, 1, 72, K_LINE);
            if (on)
                cv_rect(x0 + pu, 80 - LH[lv], 6, LH[lv], lv == 1 ? mix(K_BG, LANE_COL(l), 10) : LANE_COL(l));
            else
                cv_rect(x0 + 4, 79, 2, 1, K_LINE);
            if (md && !on)
                cv_rect(x0 + 2, 84, 7, 1, K_DIM);      /* (a trick on a step with no hit: it waits for one) */
            if (pu)
                cv_rect(x0, 81, 1 + pu, 1, K_TEXT);     /* the push, from the grid line to where it lands */
            if (rt) {
                int h;
                for (h = 0; h < NH[rt]; h++) {
                    const int32_t hh = (int32_t)RV[rt][h], hx = x0 + (NH[rt] > 1 ? h * 10 / (NH[rt] - 1) : 0);
                    cv_rect(hx, 96 - hh, 2, hh, on ? K_ACC : K_DIM);
                }
            }
            if (en_playing && s == (int)en_lane_pos[l])
                cv_rect(x0, 100, 11, 2, K_TEXT);
            if (cur)
                cv_rect(x0 - 1, 103, 13, 1, K_ACC);
        }
        {
            static const char *const RN[8] = {"NO RATCHET", "X2", "X3", "X4", "X6", "FLAM", "SWELL 3", "SWELL 4"};
            static const char *const LN[4] = {"NORMAL", "GHOST", "SOFT", "ACCENT"};
            const uint32_t md = en_mod[l][ui.stp & 15];
            int n = 0;
            const char *p = "STEP ";
            while (*p)
                tx[n++] = *p++;
            itoa_u((uint32_t)(ui.stp & 15u) + 1u, tx + n);
            cv_text(4, 112, &FONT_XS, tx, K_TEXT);
            cv_text(48, 112, &FONT_XS, RN[md & 7u], md & 7u ? K_ACC : K_DIM);
            n = 0;
            tx[n++] = 'P';
            tx[n++] = 'U';
            tx[n++] = 'S';
            tx[n++] = 'H';
            tx[n++] = ' ';
            itoa_u(md >> 3 & 7u, tx + n);
            cv_text(112, 112, &FONT_XS, tx, md >> 3 & 7u ? K_ACC : K_DIM);
            cv_text(160, 112, &FONT_XS, LN[md >> 6], md >> 6 ? K_ACC : K_DIM);
        }
        return;
    }
    if (kind == SCOPE_ACSTEP) {                  /* the acid steps: the line as it plays, a bar a step (its height the note), the accent bright, a slide joined to the next; the step chosen framed */
        const int len = proj.par[P_AC_LEN] < 1 ? 1 : proj.par[P_AC_LEN] > 16 ? 16 : proj.par[P_AC_LEN];
        int s;
        char tx[24];
        as_sync();
        cv_text(6, 2, &FONT_B, "LEAD STEPS", K_ACID);
        cv_text(6 + text_w(&FONT_B, "LEAD STEPS") + 8, 6, &FONT_XS, proj.par[P_AC_LOCK] ? "FROZEN" : "FREE: IT EVOLVES", proj.par[P_AC_LOCK] ? K_ACC : K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x0 = 16 + s * 13;
            const int kind_s = as_kind(s), cur = s == (int)(ui.astp & 15u), beyond = s >= len;
            const int p = ui.as_off[s] + 7 * ui.as_oct[s];
            const int32_t h = 6 + p * 2;
            if (cur)
                cv_rect(x0 - 1, 24, 13, 84, K_PANEL);
            if (s % 4 == 0)
                cv_rect(x0 - 1, 23, 1, 86, K_LINE);
            if (kind_s) {
                const uint16_t c = beyond ? K_DIM : kind_s == 2 || kind_s == 4 ? K_ACC : K_ACID;
                cv_rect(x0, 100 - h, 9, h, c);
                if (kind_s >= 3)
                    cv_rect(x0 + 9, 100 - h, 4, 3, beyond ? K_DIM : K_ACID);     /* the slide: into the next */
            } else {
                cv_rect(x0 + 3, 99, 4, 1, K_LINE);
            }
            if (en_playing && s == (int)en_acid_pos)
                cv_rect(x0, 104, 9, 2, K_TEXT);
            if (cur)
                cv_rect(x0 - 1, 107, 13, 1, K_ACC);
        }
        {
            static const char *const KN[5] = {"REST", "NOTE", "ACCENT", "SLIDE", "ACCENT + SLIDE"};
            int n = 0;
            const char *q = "STEP ";
            while (*q)
                tx[n++] = *q++;
            itoa_u((uint32_t)(ui.astp & 15u) + 1u, tx + n);
            cv_text(4, 112, &FONT_XS, tx, K_TEXT);
            cv_text(48, 112, &FONT_XS, KN[as_kind(ui.astp & 15)], as_kind(ui.astp & 15) ? K_ACC : K_DIM);
            n = 0;
            tx[n++] = '+';
            itoa_u((uint32_t)ui.as_off[ui.astp & 15], tx + n);
            cv_text(136, 112, &FONT_XS, tx, K_DIM);
        }
        return;
    }
    if (kind == SCOPE_CMSTEP) {                  /* the pluck steps: the line, a bar a step (its height the rung), the accent bright, a soft one dim; the step chosen framed */
        int s;
        char tx[24];
        cv_text(6, 2, &FONT_B, "PLUCK STEPS", KC_COLOR);
        cv_text(6 + text_w(&FONT_B, "PLUCK STEPS") + 8, 6, &FONT_XS, proj.par[P_CM_LOCK] ? "FROZEN" : "FREE: DEJA VU'S LOOP", proj.par[P_CM_LOCK] ? K_ACC : K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x0 = 16 + s * 13;
            const int lv = en_cm_lvl[s], cur = s == (int)(ui.pstp & 15u);
            const int32_t h = 8 + (int32_t)en_cm_rung[s] * 6;
            if (cur)
                cv_rect(x0 - 1, 24, 13, 84, K_PANEL);
            if (s % 4 == 0)
                cv_rect(x0 - 1, 23, 1, 86, K_LINE);
            if (lv)
                cv_rect(x0, 100 - h, 9, h, lv == 3 ? K_ACC : lv == 1 ? mix(K_BG, KC_COLOR, 8) : KC_COLOR);
            else
                cv_rect(x0 + 3, 99, 4, 1, K_LINE);
            if (en_playing && s == (int)en_cm_pos)
                cv_rect(x0, 104, 9, 2, K_TEXT);
            if (cur)
                cv_rect(x0 - 1, 107, 13, 1, K_ACC);
        }
        {
            static const char *const LN[4] = {"REST", "SOFT", "NOTE", "ACCENT"};
            int n = 0;
            const char *q = "STEP ";
            while (*q)
                tx[n++] = *q++;
            itoa_u((uint32_t)(ui.pstp & 15u) + 1u, tx + n);
            cv_text(4, 112, &FONT_XS, tx, K_TEXT);
            cv_text(48, 112, &FONT_XS, LN[en_cm_lvl[ui.pstp & 15] & 3], en_cm_lvl[ui.pstp & 15] ? K_ACC : K_DIM);
            n = 0;
            q = "NOTE ";
            while (*q)
                tx[n++] = *q++;
            itoa_u((uint32_t)en_cm_rung[ui.pstp & 15] + 1u, tx + n);
            cv_text(120, 112, &FONT_XS, tx, K_DIM);
        }
        return;
    }
    if (kind == SCOPE_MIX) {                     /* the mixer: a strip a layer, its level set and its level now, the output last */
        static const char *const NAME[6] = {"PAD", "BAS", "LEAD", "PLK", "DRUM", "OUT"};
        static const uint8_t TRK[6] = {0x40, 0x10, 0x20, 0x80, 0x0F, 0};
        const uint8_t lv[5] = {(uint8_t)proj.par[P_PAD], (uint8_t)proj.par[P_BASS], (uint8_t)proj.par[P_ACID], (uint8_t)proj.par[P_CM_LVL], (uint8_t)proj.par[P_PULSE]};
        float live[6], dg = 0.0f;
        const uint16_t C[6] = {K_PAD, K_BASS, K_ACID, KC_COLOR, RGB(255, 160, 60), K_ACC};
        int k, d;
        for (d = 0; d < EN_NLANE; d++)
            dg = fm_maxf(dg, en_drum_glow[d]);
        live[0] = en_pad_level, live[1] = en_bass_level, live[2] = en_acid_level, live[3] = en_cm_level, live[4] = dg, live[5] = en_out_peak;
        cv_text(6, 2, &FONT_B, "MIXER", K_PAD);
        cv_text(6 + text_w(&FONT_B, "MIXER") + 8, 6, &FONT_XS, "SET LEVEL, AND WHAT SOUNDS", K_DIM);
        for (k = 0; k < 6; k++) {
            const int32_t sx = 10 + k * 36, sh = SC_H - 18, top = SC_Y + 12;
            const int muted = k < 5 && (ui.trk_m & TRK[k]) == TRK[k], solo = k < 5 && ui.trk_s & TRK[k];
            const int32_t set = k < 5 ? (int32_t)lv[k] * sh / 100 : 0, now = (int32_t)(fm_minf(live[k], 1.0f) * (float)sh);
            char tx[8];
            cv_rect(sx, top, 30, sh, k == ui.mix_trk ? K_TEXT : K_LINE);   /* (the chosen layer framed) */
            cv_rect(sx + 1, top + 1, 28, sh - 2, K_BG);
            if (k < 5) {
                cv_rect(sx + 1, top + sh - 1 - set, 18, set, muted ? K_DIM : mix(K_BG, C[k], 5));   /* the fader: what it is set to */
                cv_rect(sx, top + sh - 1 - set, 20, 2, muted ? K_DIM : C[k]);
                itoa_u((uint32_t)lv[k], tx);
                cv_text(sx + 2, SC_Y - 2, &FONT_XS, tx, muted ? K_DIM : K_TEXT);
            }
            if (now > 0)
                cv_rect(sx + 21, top + sh - 1 - now, 8, now, muted ? K_DIM : C[k]);                  /* the meter: what sounds */
            cv_text(sx + (30 - text_w(&FONT_XS, NAME[k])) / 2, top + sh + 3, &FONT_XS, NAME[k], muted ? K_DIM : solo ? K_ACC : K_TEXT);
            if (muted)
                cv_text(sx + 11, top + sh / 2 - 4, &FONT_XS, "M", K_TEXT);
            if (k < 5) {                         /* its place: a tick under the strip, across its width */
                const int32_t pxm = sx + 2 + (int32_t)proj.par[P_PAN + k] * 26 / 100;
                cv_rect(pxm, top + sh + 13, 2, 3, proj.par[P_PAN + k] == 50 ? K_DIM : K_ACC);
            }
        }
        return;
    }
    if (kind == SCOPE_MASTER) {                  /* the master bus: the compressor's curve (in, out, in dB), where the limiter stops it, and the meters */
        const int PW = 108, PH = SC_H;
        const float thr = -30.0f + 0.3f * (float)proj.par[P_MC_THR], make = 0.12f * (float)proj.par[P_MC_MAKE],
                    ceil = -12.0f + 0.12f * (float)proj.par[P_ML_CEIL];
        static const float RATIO[7] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f};
        const float slope = 1.0f - 1.0f / RATIO[proj.par[P_MC_RATIO] < 0 ? 0 : proj.par[P_MC_RATIO] > 6 ? 6 : proj.par[P_MC_RATIO]];
        const int32_t px = SC_X, py = SC_Y;
        int32_t bx = px + PW + 14, bw = SC_W - PW - 14, y;
        char t[24];
        col = KC_FILTER;
        cv_text(6, 2, &FONT_B, "MASTER", col);
        cv_text(6 + text_w(&FONT_B, "MASTER") + 8, 6, &FONT_XS, "COMPRESSOR, LIMITER", K_DIM);
        cv_rect(px, py, 1, PH, K_LINE);
        cv_rect(px, py + PH, PW, 1, K_LINE);
        cv_rect(px + (int32_t)((thr + 36.0f) * (float)PW / 36.0f), py, 1, PH, mix(K_BG, col, 5));         /* the threshold */
        for (x = 0; x < PW; x++) {
            const float in = -36.0f + 36.0f * (float)x / (float)(PW - 1), lv = in - thr;
            float gr = 0.0f, out;
            int32_t yy;
            if (lv > 3.0f)
                gr = slope * lv;
            else if (lv > -3.0f)
                gr = slope * (lv + 3.0f) * (lv + 3.0f) * (1.0f / 12.0f);
            out = in - gr + make;
            if (out > ceil)
                out = ceil;
            yy = (int32_t)((out + 36.0f) * (float)PH / 48.0f);
            yy = yy < 0 ? 0 : yy > PH - 2 ? PH - 2 : yy;
            if (x % 3 == 0)                      /* unity, dotted */
                cv_rect(px + x, py + PH - (int32_t)((in + 36.0f) * (float)PH / 48.0f), 1, 1, K_DIM);
            cv_rect(px + x, py + PH - yy - 1, 1, 3, col);
        }
        y = py + PH - (int32_t)((ceil + 36.0f) * (float)PH / 48.0f);                                           /* the ceiling */
        cv_rect(px, y, PW, 1, mix(K_BG, K_ACC, 6));
        /* the meters, as they are now: the compressor's reduction, the limiter's, the output's peak */
        {
            const float gr = en_comp_gr, lg = en_lim_gr, pk = en_out_peak;
            int32_t w;
            cv_text(bx, py, &FONT_XS, "COMP", K_DIM);
            w = (int32_t)(fm_minf(gr / 18.0f, 1.0f) * (float)bw);
            cv_rect(bx, py + 14, bw, 8, K_LINE);
            if (w > 0)
                cv_rect(bx + bw - w, py + 14, w, 8, KC_FILTER);
            {   /* the reduction as "-3.2 dB" ("0 dB" when none) */
                const uint32_t g10 = (uint32_t)(gr * 10.0f + 0.5f);
                int j = 0;
                if (g10) {
                    t[j++] = '-';
                    itoa_u(g10 / 10u, t + j);
                    while (t[j])
                        j++;
                    t[j++] = '.';
                    t[j++] = (char)('0' + g10 % 10u);
                } else {
                    t[j++] = '0';
                }
                t[j++] = ' ', t[j++] = 'd', t[j++] = 'B', t[j] = 0;
                cv_text(bx, py + 26, &FONT_XS, t, K_TEXT);
            }
            cv_text(bx, py + 42, &FONT_XS, "LIMIT", K_DIM);
            w = (int32_t)(fm_minf(lg / 12.0f, 1.0f) * (float)bw);
            cv_rect(bx, py + 56, bw, 8, K_LINE);
            if (w > 0)
                cv_rect(bx + bw - w, py + 56, w, 8, K_ACC);
            cv_text(bx, py + 68, &FONT_XS, "OUT", K_DIM);
            w = (int32_t)(fm_minf(pk, 1.0f) * (float)bw);
            cv_rect(bx, py + 80, bw, 6, K_LINE);
            if (w > 0)
                cv_rect(bx, py + 80, w, 6, pk > 0.9f ? K_ACC : K_PAD);
        }
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, "IN ACROSS, OUT UP: KNEE, CEILING", K_DIM);
        return;
    }
    if (kind == SCOPE_CMEL) {                    /* the counter-melody: its decay, and the line it plays over a bar (the chord's tones, low to high) */
        static const uint8_t RATE[5] = {4, 3, 2, 1, 8};
        const int st = proj.par[P_CM_STYLE], ri = proj.par[P_CM_RATE] < 0 ? 0 : proj.par[P_CM_RATE] > 4 ? 4 : proj.par[P_CM_RATE], n = 6;
        const float T = 0.1f * fm_exp2f((float)proj.par[P_CM_DEC] * 0.045f);
        int s, k;
        col = PLUCK_COL;
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)(scope_expo(u * 1.2f / T, 10.0f) * (float)(SC_H - 8) * 0.45f);
        }
        cv_text(6, 2, &FONT_B, "PLUCK", col);
        cv_text(6 + text_w(&FONT_B, "PLUCK") + 8, 6, &FONT_XS, EN_CM_STYLE[(unsigned)st < EN_NCMSTYLE ? st : 0], K_DIM);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, "A BAR: THE CHORD'S TONES, AND THE RING", K_DIM);
        scope_trace(mix(K_BG, col, 8));
        for (s = 0, k = 0; s < 16; s += RATE[ri], k++) {
            int idx;
            const int per = 2 * n - 2, q = k % per;
            switch (st) {
            case 1: idx = n - 1 - k % n; break;
            case 2: idx = q < n ? q : per - q; break;
            case 3: idx = (int)(noise(31u, (uint32_t)k) >> 9) % n; break;
            case 4: idx = (2 * k) % n; break;
            case 5: idx = (3 * k) % n; break;
            default: idx = k % n; break;
            }
            cv_disc(SC_X + 6 + s * 13, SC_Y + SC_H - 8 - idx * (SC_H - 22) / (n - 1), 4, col);
        }
        return;
    }
    if (kind == SCOPE_PENV || kind == SCOPE_DENV || kind == SCOPE_AENV) {
        float seg[5];                            /* the curve's pieces as widths; their ends */
        if (kind == SCOPE_PENV) {                /* attack, hold, release, rest */
            const float a = (float)proj.par[P_PE_ATK] * 0.01f, h = (float)proj.par[P_PE_HOLD] * 0.01f,
                        r = (float)proj.par[P_PE_REL] * 0.01f, s = (float)proj.par[P_PE_REST] * 0.01f;
            float tot;
            seg[0] = 0.06f + 0.35f * a, seg[1] = 0.04f + 0.30f * h, seg[2] = 0.08f + 0.50f * r, seg[3] = 0.04f + 0.30f * s;
            tot = seg[0] + seg[1] + seg[2] + seg[3];
            seg[0] /= tot, seg[1] /= tot, seg[2] /= tot, seg[3] /= tot;
            title = "PAD ENVELOPE", sub = "ATTACK  HOLD  RELEASE  REST";
            for (x = 0; x < SC_W; x++) {
                float u = (float)x / (float)(SC_W - 1), y;
                if (u < seg[0]) {
                    const float t = u / seg[0];
                    y = 1.0f - (1.0f - t) * (1.0f - t);
                } else if (u < seg[0] + seg[1]) {
                    y = 1.0f;
                } else if (u < seg[0] + seg[1] + seg[2]) {
                    const float t = (u - seg[0] - seg[1]) / seg[2];
                    y = (1.0f - t) * (1.0f - t);
                } else {
                    y = 0.0f;
                }
                sc_y[x] = (uint8_t)(y * (float)(SC_H - 8));
            }
        } else if (kind == SCOPE_DENV) {         /* the drone's: attack then decay, as high as the amount */
            const float a = (float)proj.par[P_DE_ATK] * 0.01f, d = (float)proj.par[P_DE_DEC] * 0.01f,
                        m = 0.15f + 0.85f * (float)proj.par[P_DE_AMT] * 0.01f, wa = 0.05f + 0.30f * a, wd = 0.65f;
            col = K_BASS;
            title = "BASS ENVELOPE", sub = "ATTACK  DECAY  AMOUNT";
            for (x = 0; x < SC_W; x++) {
                const float u = (float)x / (float)(SC_W - 1);
                float y;
                if (u < wa)
                    y = u / wa;
                else
                    y = scope_expo((u - wa) / wd, 1.0f + (1.0f - d) * 9.0f);
                sc_y[x] = (uint8_t)(y * m * (float)(SC_H - 8));
            }
        } else {                                 /* the acid's: a note, then an accented one (taller), each decaying */
            const float d = (float)proj.par[P_AC_DEC] * 0.01f, ac = (float)proj.par[P_AC_ACC] * 0.01f;
            col = K_ACID;
            title = "LEAD ENVELOPE", sub = "DECAY  ACCENT  SLIDE";
            for (x = 0; x < SC_W; x++) {
                const float u = (float)x / (float)(SC_W - 1), lu = u < 0.5f ? u * 2.0f : u * 2.0f - 1.0f;
                const float amp = u < 0.5f ? 0.55f : 0.55f + 0.45f * ac;
                sc_y[x] = (uint8_t)(scope_expo(lu, 1.5f + (1.0f - d) * 9.0f) * amp * (float)(SC_H - 8));
            }
        }
        cv_text(6, 2, &FONT_B, title, col);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, sub, K_DIM);
        scope_trace(col);
        scope_dot(tk, col);
        return;
    }
    if (kind == SCOPE_PLFO || kind == SCOPE_DLFO) {
        const int pl = kind == SCOPE_PLFO, shape = proj.par[pl ? P_PL_SHAPE : P_DL_SHAPE],
                  rate = proj.par[pl ? P_PL_RATE : P_DL_RATE] & 7, dep = proj.par[pl ? P_PL_DEPTH : P_DL_DEPTH];
        const float cyc = 8.0f * fm_exp2f(-(float)rate * 0.5f), amp = 0.06f + 0.94f * (float)dep * 0.01f;
        col = pl ? K_PAD : K_BASS;
        title = pl ? "PAD LFO" : "BASS LFO";
        sub = LFO_SHAPE_NAME_UI[(unsigned)shape < 6u ? shape : 0];
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1), w = lfo_wave(shape, u * cyc + tk);
            sc_y[x] = (uint8_t)((0.5f + 0.5f * w * amp) * (float)(SC_H - 8));
        }
        cv_text(6, 2, &FONT_B, title, col);
        cv_text(6 + text_w(&FONT_B, title) + 8, 6, &FONT_XS, sub, K_DIM);
        scope_trace(col);
        cv_rect(SC_X, SC_Y + SC_H / 2, SC_W, 1, K_LINE);
        return;
    }
    if (kind == SCOPE_BMOTION) {                 /* the Bass page: this bar's motion as planned, the top's wobble over the sub, the bar played so far lit */
        enum { X0 = 8, W = 224, WT = 16, WB = 58, ST = 82, SB = 122, NOTE = 76 };
        static const char *const SUB_MOVE[9] = {"HOLD", "DIVE", "BEND", "DROP", "SWELL", "FADE", "DIP", "GATE", "PULSE"};
        static const char *const SUB_LEN[5] = {"1/16", "1/8", "1/4", "1/2", "BAR"};
        static const char *const WOB_SHAPE[7] = {"", "SINE", "TRI", "RISE", "FALL", "GATE", "DIP"};
        static const char *const WOB_CYCLE[8] = {"", "1/4", "1/8", "1/8T", "1/16", "1/2", "", ""};
        const char *style = en_genre_name(proj.genre);
        const float wd = (float)proj.par[P_DL_DEPTH] * 0.01f;
        const uint16_t wcol = mix(K_BASS, K_TEXT, 8);
        uint8_t sc[4], wc[4];
        const int has = en_bass_motion_cells(sc, wc), pos = en_playing ? (int)en_drum_pos : -1;
        int b;
        cv_text(6, 2, &FONT_B, "BASS MOTION", K_BASS);
        cv_text(234 - text_w(&FONT_XS, style), 6, &FONT_XS, style, K_DIM);
        for (x = 0; x < W; x++) {
            const float s = 16.0f * (float)x / (float)W;
            const int lit = s < (float)(pos + 1);
            float db, st, wob;
            int32_t h;
            en_bass_motion_at(sc, wc, s, &db, &st, &wob);
            h = (int32_t)((float)(WB - WT) * wob * wd);
            cv_rect(X0 + x, WB - h, 1, h, lit ? wcol : mix(K_BG, wcol, 4));
            h = has ? (int32_t)((float)(SB - ST) * fm_maxf(0.0f, 1.0f + db * (1.0f / 18.0f))) : SB - ST;
            cv_rect(X0 + x, SB - h, 1, h, lit ? K_BASS : mix(K_BG, K_BASS, 5));
            if (has)
                cv_rect(X0 + x, NOTE - (int32_t)(st * 1.2f), 1, 2, lit ? K_TEXT : K_LINE);
        }
        cv_rect(X0, WB, W, 1, K_LINE);
        if (pos >= 0)
            cv_rect(X0 + pos * W / 16, WT - 2, 1, SB - WT + 2, K_ACC);
        for (b = 0; b < 4; b++) {               /* each beat's moves named under its lane; the length dropped where the name would run into the next */
            const uint16_t c = pos >= 0 && pos >> 2 == b ? K_TEXT : K_DIM;
            const int sh = wc[b] >> 4 < 7 ? wc[b] >> 4 : 0, mv = sc[b] >> 4 < 9 ? sc[b] >> 4 : 0;
            const char *wn = !wc[b] ? "STEADY" : sh ? WOB_SHAPE[sh] : WOB_CYCLE[wc[b] & 7], *wl = wc[b] && sh ? WOB_CYCLE[wc[b] & 7] : "";
            const char *sn = !has ? (b ? "" : "SOLID") : SUB_MOVE[mv], *sl = has && mv ? SUB_LEN[(sc[b] & 15) % 5] : "";
            const int32_t bx = X0 + b * 56;
            int32_t tx;
            cv_rect(bx, WB + 1, 1, 4, K_LINE);
            cv_rect(bx, SB + 1, 1, 4, K_LINE);
            tx = cv_text(bx + 3, WB + 3, &FONT_XS, wn, c);
            if (*wl && tx + 4 + text_w(&FONT_XS, wl) < bx + 55)
                cv_text(tx + 4, WB + 3, &FONT_XS, wl, c);
            tx = cv_text(bx + 3, SB + 3, &FONT_XS, sn, c);
            if (*sl && tx + 4 + text_w(&FONT_XS, sl) < bx + 55)
                cv_text(tx + 4, SB + 3, &FONT_XS, sl, c);
        }
        return;
    }
    if (kind == SCOPE_DFILT || kind == SCOPE_AFILT) {
        const int ac = kind == SCOPE_AFILT, cut = proj.par[ac ? P_AC_CUT : P_DR_CUT], res = proj.par[ac ? P_AC_RES : P_DR_RES],
                  env = ac ? proj.par[P_AC_ENV] : 0;
        int pass;
        col = ac ? K_ACID : K_BASS;
        title = ac ? "LEAD FILTER" : "BASS FILTER";
        sub = ac ? "CUTOFF  RESO  ENV MOD (DIM: PEAK)" : "CUTOFF  RESO";
        cv_text(6, 2, &FONT_B, title, col);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, sub, K_DIM);
        for (pass = 0; pass < (ac && env > 4 ? 2 : 1); pass++) {
            const float oct = 8.4f * (float)cut * 0.01f + (pass ? 4.0f * (float)env * 0.01f : 0.0f), fc = 60.0f * fm_exp2f(oct),
                        q = 0.6f + (float)res * 0.09f, top = (q > 1.0f ? q : 1.0f) * 1.12f;
            for (x = 0; x < SC_W; x++) {
                const float f = 20.0f * fm_exp2f((float)x / (float)(SC_W - 1) * 10.0f), r = f / fc, a = 1.0f - r * r,
                            m = 1.0f / fm_sqrtf(a * a + r * r / (q * q) + 1e-6f);
                sc_y[x] = (uint8_t)(fm_clampf(m / top, 0.0f, 1.0f) * (float)(SC_H - 6));
            }
            scope_trace(pass == 0 && ac && env > 4 ? mix(K_BG, col, 7) : col);
        }
        return;
    }
    {   /* Space: the echo's taps and the reverb's tail */
        const float eb = ETIME_BEATS_UI[(unsigned)proj.par[P_ETIME] < 6u ? proj.par[P_ETIME] : 0], fb = 0.15f + 0.7f * (float)proj.par[P_ECHO] * 0.01f,
                    rv = (float)proj.par[P_REVERB] * 0.01f, len = 0.25f + 0.75f * (float)proj.par[P_SIZE] * 0.01f;
        const int32_t px = (int32_t)(eb * 34.0f);
        int k;
        col = KC_REPEAT;
        cv_text(6, 2, &FONT_B, "SPACE", col);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, "THE HIT, ITS ECHOES, THE REVERB'S TAIL", K_DIM);
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)(rv * 0.55f * scope_expo(u / len, 4.0f) * (float)(SC_H - 8));
        }
        scope_trace(KC_COLOR);
        for (k = 0; k < 7; k++) {
            const int32_t bx = SC_X + 4 + k * px, bh = (int32_t)((float)(SC_H - 8) * (k ? fm_powf(fb, (float)k) * 0.85f : 1.0f));
            if (bx > SC_X + SC_W - 3 || bh < 2)
                break;
            cv_rect(bx, SC_Y + SC_H - bh, 3, bh, k ? col : K_TEXT);
        }
    }
}
