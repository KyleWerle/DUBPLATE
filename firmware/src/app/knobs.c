/* SPDX-License-Identifier: GPL-3.0-only */
/* The knobs' values: which parameter a knob is on a page, its range, its text, a turn. Part of the unity build: ui.c includes it. */
/* ------------------------------------------------------------ values --- */
static int knob_par(int k)                     /* a knob's parameter (the sequencer's: its lane's) */
{
    if (k == K_LVL)
        return P_LANE_LVL(ui.lane);
    if (k == K_TUNE)
        return P_LANE_TUNE(ui.lane);
    if (k == K_DEC)
        return P_LANE_DEC(ui.lane);
    if (k == K_MXL) {                            /* the mixer's layer: its level */
        static const uint8_t LV[5] = {P_PAD, P_BASS, P_ACID, P_CM_LVL, P_PULSE};
        return LV[ui.mix_trk % 5u];
    }
    if (k == K_GRD)
        return P_DENS + (int)(ui.lane % EN_NLANE);
    if (k == K_GRS)
        return P_LSRC + (int)(ui.lane % EN_NLANE);
    if (k == K_PCOND)
        return P_COND + (int)(ui.lane % EN_NLANE);
    if (k == K_MXP)
        return P_PAN + (int)(ui.mix_trk % 5u);
    if (k == K_MXS)
        return P_SEND + (int)(ui.mix_trk % 5u);
    return k < P_NPARAMS ? k : -1;
}
/* the acid steps' working copy: while the player edits, the page works on its own copy (the engine takes an edit a chunk later); otherwise it reads the engine's */
static void as_sync(void)
{
    int s;
    if (plat_ms() - ui.as_t < 400u)
        return;
    for (s = 0; s < 16; s++) {
        ui.as_off[s] = (uint8_t)(en_acid_off[s] & 15);
        ui.as_oct[s] = (uint8_t)(en_acid_oct[s] & 3);
    }
    ui.as_gate = en_acid_gate;
    ui.as_acc = en_acid_acc;
    ui.as_slide = en_acid_slide;
}
static int as_kind(int s)                       /* 0 rest, 1 note, 2 accent, 3 slide, 4 accent and slide */
{
    const int g = ui.as_gate >> s & 1, a = ui.as_acc >> s & 1, sl = ui.as_slide >> s & 1;
    return !g ? 0 : a ? (sl ? 4 : 2) : (sl ? 3 : 1);
}
static void as_put(int s, int note, int oct, int kind)
{
    const uint16_t m = (uint16_t)(1u << s);
    ui.as_off[s] = (uint8_t)note;
    ui.as_oct[s] = (uint8_t)oct;
    ui.as_gate = (uint16_t)(kind ? ui.as_gate | m : ui.as_gate & ~m);
    ui.as_acc = (uint16_t)(kind == 2 || kind == 4 ? ui.as_acc | m : ui.as_acc & ~m);
    ui.as_slide = (uint16_t)(kind == 3 || kind == 4 ? ui.as_slide | m : ui.as_slide & ~m);
    ui.as_t = plat_ms();
    en_acid_step(s, note, oct, kind != 0, kind == 2 || kind == 4, kind == 3 || kind == 4);
    knob_set(P_AC_LOCK, 1);                     /* an edited line is the player's: held, and stored with the piece */
}
static const char *const MXT_NAME[5] = {"PAD", "BASS", "LEAD", "PLUCK", "DRUMS"};
static int knob_get(int k)
{
    int p = knob_par(k);
    if (k == K_MXT)
        return ui.mix_trk;
    if (k == K_GENRE)                            /* the style's place in the knob's order (the style coming, while one waits for the bar) */
        return en_style_pos(ui.genre_q ? ui.genre_q - 1 : style_ahead());
    if (k == K_SCALE)
        return proj.par[P_MODE];
    if (k == K_MIX)
        return ui.mix;
    if (k == K_DJ)
        return ui.dj_on;
    if (k == K_BFT)
        return proj.bft;
    if (k == K_SUBM)
        return 100 - proj.sub_flat;
    if (k == K_KEYS)
        return ui.jam_voice % NJV;
    if (k == K_DJLEN)
        return ui.dj_len % 5u;
    if (k == K_SHAPE)
        return ui.dj_shape;
    if (k == K_ACT)                             /* the answer's kind: 0 the style's phrases, 1 off, then the eight (P_AC_RESP is kind * 5 + direction; 0 Style, 1 .. 4 off) */
        return !proj.par[P_AC_RESP] ? 0 : proj.par[P_AC_RESP] / 5 + 1;
    if (k == K_ACD)
        return proj.par[P_AC_RESP] >= 5 ? proj.par[P_AC_RESP] % 5 : 3;
    if (k == K_GRT)
        return ui.lane;
    if (k == K_GRA)
        return ui.gr_all;
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {
        as_sync();
        if (k == K_ASNO)
            return ui.as_off[ui.astp & 15];
        if (k == K_ASOC)
            return ui.as_oct[ui.astp & 15];
        return as_kind(ui.astp & 15);
    }
    if (k == K_PSNO)
        return en_cm_rung[ui.pstp & 15];
    if (k == K_PSLV)
        return en_cm_lvl[ui.pstp & 15];
    if (k == K_STR)
        return en_mod[ui.lane % EN_NLANE][ui.stp & 15] & 7;
    if (k == K_STP)
        return en_mod[ui.lane % EN_NLANE][ui.stp & 15] >> 3 & 7;
    if (k == K_STV)
        return en_mod[ui.lane % EN_NLANE][ui.stp & 15] >> 6;
    if (k >= K_FXP)
        return fxp_get(k);
    if (k >= K_FXF)
        return ui.fxk[k - K_FXF];
    return p >= 0 ? proj.par[p] : 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    int p = knob_par(k);
    if (k == K_MXT) {
        *lo = 0;
        *hi = 4;
        return;
    }
    if (k == K_ACT || k == K_ACD) {
        *lo = 0;
        *hi = k == K_ACT ? 9 : 4;
        return;
    }
    if (k == K_GENRE || k == K_DJ || k == K_BFT || k == K_KEYS || k == K_DJLEN || k == K_SHAPE || k == K_SUBM) {
        *lo = 0;
        *hi = k == K_DJ ? 1 : k == K_BFT ? EN_BF_N - 1 : k == K_KEYS ? NJV - 1 : k == K_DJLEN ? 4 : k == K_SHAPE || k == K_SUBM ? 100 : EN_NGENRE - 1;
        return;
    }
    if (k == K_SCALE) {
        *lo = 0;
        *hi = EN_NMODES - 1;
        return;
    }
    if (k == K_GRT || k == K_GRA || k == K_MIX) {
        *lo = 0;
        *hi = k == K_GRT ? EN_NLANE - 1 : 100;
        return;
    }
    if (k == K_STR || k == K_STP || k == K_STV) {
        *lo = 0;
        *hi = k == K_STV ? 3 : 7;
        return;
    }
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {
        *lo = 0;
        *hi = k == K_ASTY ? 4 : k == K_ASNO ? 11 : 3;
        return;
    }
    if (k == K_PSNO || k == K_PSLV) {
        *lo = 0;
        *hi = k == K_PSNO ? 15 : 3;
        return;
    }
    if (k >= K_FXP) {
        fxp_range(k, lo, hi);
        return;
    }
    if (k >= K_FXF) {                            /* the filter is bipolar, the rest 0..100 */
        *lo = k == K_FXF ? -50 : 0;
        *hi = k == K_FXF ? 50 : 100;
        return;
    }
    *lo = p >= 0 ? en_param_info(p)->lo : 0;
    *hi = p >= 0 ? en_param_info(p)->hi : 0;
}
static void knob_text(int k, char *b)
{
    int p = knob_par(k);
    if (k == K_MXT) {
        const char *s = MXT_NAME[ui.mix_trk % 5u];
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_GENRE || k == K_SCALE || k == K_DJ || k == K_BFT || k == K_KEYS || k == K_DJLEN) {
        const char *s = k == K_DJ ? ONOFF_NAME[ui.dj_on != 0] : k == K_BFT ? EN_BF_NAME[proj.bft < EN_BF_N ? proj.bft : 0] : k == K_KEYS ? JV_NAME[ui.jam_voice % NJV] : k == K_DJLEN ? DJG_NAME[ui.dj_len % 5u] :
                        k == K_GENRE ? en_genre_name(ui.genre_q ? ui.genre_q - 1 : style_ahead()) : mode_name();   /* the styles: one list of names (dark_presets.h) */
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_ACT || k == K_ACD) {              /* the answer's kind, and its direction (which only the octave and the fifth have) */
        static const char *const AT[10] = {"Style", "Off", "Octave", "Fifth", "Third", "Mirror", "Reverse", "Rotate", "Sparse", "Accents"};
        static const char *const AD[5] = {"Down 2", "Down", "Same", "Up", "Up 2"};
        const char *s = k == K_ACT ? AT[knob_get(K_ACT)] : proj.par[P_AC_RESP] >= 5 ? AD[proj.par[P_AC_RESP] % 5] : "-";
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_GRT) {                            /* the groove's lane */
        const char *s = LANE_SHORT[ui.lane % EN_NLANE];
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_GRA || k == K_MIX || k == K_SHAPE || k == K_SUBM) {
        itoa_u((uint32_t)(k == K_GRA ? ui.gr_all : k == K_SHAPE ? ui.dj_shape : k == K_SUBM ? 100 - proj.sub_flat : ui.mix), b);
        return;
    }
    if (k == K_PSNO || k == K_PSLV) {            /* the pluck's step: its rung (1 ..) or its level */
        static const char *const PL[4] = {"Rest", "Soft", "Note", "Accent"};
        const int v = knob_get(k);
        int n = 0;
        if (k == K_PSNO) {
            itoa_u((uint32_t)v + 1u, b);
            return;
        }
        while (PL[v & 3][n]) {
            b[n] = PL[v & 3][n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {
        static const char *const AK[5] = {"Rest", "Note", "Accent", "Slide", "Acc+Slide"};
        const int v = knob_get(k);
        const char *s = k == K_ASTY ? AK[v] : 0;
        int n = 0;
        if (!s) {
            itoa_u((uint32_t)v, b);
            return;
        }
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_STR || k == K_STP || k == K_STV) {
        static const char *const RN[8] = {"Off", "x2", "x3", "x4", "x6", "Flam", "Swell 3", "Swell 4"};
        static const char *const LN[4] = {"Normal", "Ghost", "Soft", "Accent"};
        const int v = knob_get(k);
        const char *s = k == K_STR ? RN[v] : k == K_STV ? LN[v] : 0;
        int n = 0;
        if (!s) {
            itoa_u((uint32_t)v, b);
            return;
        }
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k >= K_FXP) {
        fxp_text(k, b);
        return;
    }
    if (k >= K_FXF) {
        int v = ui.fxk[k - K_FXF], n = 0;
        if (k == K_FXF) {                        /* "LP 40", "HP 40", or off in the dead zone */
            if (v > -3 && v < 3) {
                b[0] = 'O';
                b[1] = 'F';
                b[2] = 'F';
                b[3] = 0;
                return;
            }
            b[n++] = v < 0 ? 'L' : 'H';
            b[n++] = 'P';
            b[n++] = ' ';
            v = v < 0 ? -v : v;
            v *= 2;
        }
        itoa_u((uint32_t)v, b + n);
        return;
    }
    if (k == K_PCOND) {                          /* the lane chosen's condition: its two letters, then the condition */
        char c[16];
        int n = 0;
        const char *s = LANE_SHORT[ui.lane % EN_NLANE];
        b[n++] = s[0];
        b[n++] = s[1] ? s[1] : ' ';
        b[n++] = ' ';
        en_param_text(p, proj.par[p], c);
        for (k = 0; c[k] && n < 9; k++)
            b[n++] = c[k];
        b[n] = 0;
        return;
    }
    if (p >= 0)
        en_param_text(p, proj.par[p], b);
    else
        b[0] = 0;
}

#define CM_LOOP_16 2                            /* P_CM_LOOP: 4 << loop slots */
static int cm_loop_len(void) { return 4 << proj.par[P_CM_LOOP]; }   /* the pluck loop's steps, 4 to 64 */
static void ps_hold(int loop)                   /* the pluck line held: deja vu's loop as sixteenths (4 << loop of them), every note the same next time, and kept with the piece */
{
    if (proj.par[P_CM_RATE] != 3)
        knob_set(P_CM_RATE, 3);
    if (proj.par[P_CM_LOOP] != loop)
        knob_set(P_CM_LOOP, loop);
    if (proj.par[P_CM_VU] != 100)
        knob_set(P_CM_VU, 100);
    if (!proj.par[P_CM_LOCK]) {                  /* (set here, not through knob_set: its freeze hook calls this) */
        proj.par[P_CM_LOCK] = 1;
        en_set(P_CM_LOCK, 1);
    }
}
static void ps_freeze(void) { ps_hold(CM_LOOP_16); }   /* (the step pages edit sixteen) */
static void knob_set(int k, int v)
{
    int lo, hi, p = knob_par(k);
    if (k == P_CM_LOCK && v && !proj.par[P_CM_LOCK]) {   /* freezing the pluck line: the loop's terms first */
        ps_freeze();
        return;
    }
    if (k == K_PSNO || k == K_PSLV) {            /* the pluck's step chosen: its rung or its level; an edit freezes the line */
        const int s = ui.pstp & 15;
        int rung = en_cm_rung[s], lvl = en_cm_lvl[s];
        if (k == K_PSNO)
            rung = v < 0 ? 0 : v > 15 ? 15 : v;
        else
            lvl = v < 0 ? 0 : v > 3 ? 3 : v;
        ps_freeze();
        en_pluck_step(s, rung, lvl);
        return;
    }
    if (k == K_MXT) {
        ui.mix_trk = (uint8_t)(v < 0 ? 0 : v > 4 ? 4 : v);
        return;
    }
    if (k == K_GENRE) {                          /* the style: the knob walks the styles' order and wraps, dawn back to dusk */
        const int g = en_style_at(v);
        if (g != (ui.genre_q ? ui.genre_q - 1 : style_ahead()))
            genre_goto(g);
        return;
    }
    if (k == K_DJ) {                             /* the auto-DJ: right on, left off (the GLO map's F5 and PERFORM show the same) */
        v = v > 0;
        if (v != ui.dj_on)
            dj_switch(v);
        return;
    }
    if (k == K_BFT) {                            /* the bass filter's type: the piece's, stored with it (the recordings object) */
        v = v < 0 ? 0 : v > EN_BF_N - 1 ? EN_BF_N - 1 : v;
        if (v != proj.bft) {
            proj.bft = (uint8_t)v;
            en_bass_filter(v);
        }
        return;
    }
    if (k == K_SUBM) {                           /* how much the sub moves: the piece's, stored with it (the recordings object) */
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (100 - v != proj.sub_flat) {
            proj.sub_flat = (uint8_t)(100 - v);
            en_sub_depth(v);
        }
        return;
    }
    if (k == K_KEYS) {                           /* the part the keys play: the player's, kept across pieces, not stored (a part's page sets it too) */
        keys_to(v < 0 ? 0 : v > NJV - 1 ? NJV - 1 : v);
        return;
    }
    if (k == K_DJLEN || k == K_SHAPE) {          /* the auto-DJ's settings (its settings page shows the same): kept */
        uint8_t *s = k == K_DJLEN ? &ui.dj_len : &ui.dj_shape;
        const int hi = k == K_DJLEN ? 4 : 100;
        v = v < 0 ? 0 : v > hi ? hi : v;
        if (v != *s) {
            *s = (uint8_t)v;
            ui.set_dirty = 1;
        }
        return;
    }
    if (k == K_MIX) {                            /* the MIX fader: the player's, kept across pieces, never stored */
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (v != ui.mix) {
            ui.mix = (uint8_t)v;
            en_mix(v);
        }
        return;
    }
    if (k == K_SCALE) {                          /* the scale: the notes' pool with it */
        v = v < 0 ? 0 : v > EN_NMODES - 1 ? EN_NMODES - 1 : v;
        if (v != proj.par[P_MODE] || proj.pool != EN_MODE_POOL[v])
            set_mode(v);
        return;
    }
    if (k == K_ACT || k == K_ACD) {              /* one value, kind * 5 + direction: 0 Style, 1 off, 5 .. 44 the eight kinds */
        const int cur = proj.par[P_AC_RESP], ty = k == K_ACT ? (v < 0 ? 0 : v > 9 ? 9 : v) : (cur ? cur / 5 + 1 : 0), dr = k == K_ACD ? (v < 0 ? 0 : v > 4 ? 4 : v) : (cur >= 5 ? cur % 5 : 3);
        if (k == K_ACD && cur < 5)                /* (no answer: the direction has nothing to turn) */
            return;
        knob_set(P_AC_RESP, ty >= 2 ? (ty - 1) * 5 + dr : ty);
        return;
    }
    if (k == K_GRT) {
        ui.lane = (uint8_t)(v < 0 ? 0 : v > EN_NLANE - 1 ? EN_NLANE - 1 : v);
        return;
    }
    if (k == K_GRA) {                            /* every lane's density at once */
        int l;
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        ui.gr_all = (uint8_t)v;
        for (l = 0; l < EN_NLANE; l++)
            knob_set(P_DENS + l, v);
        return;
    }
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {   /* the acid's step chosen: its kind, note or octave; an edit freezes the line */
        const int s = ui.astp & 15;
        int kind, note, oct;
        as_sync();
        kind = as_kind(s);
        note = ui.as_off[s];
        oct = ui.as_oct[s];
        if (k == K_ASTY)
            kind = v < 0 ? 0 : v > 4 ? 4 : v;
        else if (k == K_ASNO)
            note = v < 0 ? 0 : v > 11 ? 11 : v;
        else
            oct = v < 0 ? 0 : v > 3 ? 3 : v;
        as_put(s, note, oct, kind);
        return;
    }
    if (k == K_STR || k == K_STP || k == K_STV) {   /* the chosen step's trick: ratchet (bits 0-2), push (3-5), level (6-7) */
        const int sh = k == K_STR ? 0 : k == K_STP ? 3 : 6, mx = k == K_STV ? 3 : 7;
        volatile uint8_t *m = &en_mod[ui.lane % EN_NLANE][ui.stp & 15];
        v = v < 0 ? 0 : v > mx ? mx : v;
        if ((int)(*m >> sh & (uint8_t)mx) != v) {
            *m = (uint8_t)((*m & ~(mx << sh)) | v << sh);
        }
        return;
    }
    if (k >= K_FXP) {
        fxp_set(k, v);
        return;
    }
    if (k >= K_FXF) {                            /* the FX knobs: the engine's, never stored */
        knob_range(k, &lo, &hi);
        v = v < lo ? lo : v > hi ? hi : v;
        if (v != ui.fxk[k - K_FXF]) {
            ui.fxk[k - K_FXF] = (int8_t)v;
            en_fxk(k - K_FXF, v);
        }
        return;
    }
    if (p < 0)
        return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (W_LIVE)
        wander_release(p);                       /* (a knob the player turns is the player's) */
    if (v == proj.par[p]) {
        if (W_LIVE)
            wander_send(p);                      /* (a FLIP's sound or offset let go: the engine back to the piece's) */
        return;
    }
    proj.par[p] = (int16_t)v;
    en_set(p, mood_val(p, v));
    if (en_par_global(p))
        project_globals();                       /* the player's: stored at once */
    if (p == P_BLANK && v && ui.w_mute) {        /* the composer off: no part sits out but by the arrangement */
        ui.w_mute = 0;
        trk_send();
    }
    if (p == P_BLANK && !v)
        composer_on();
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small
 * corrections stay exact; a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100.
 * Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE)
        return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}


/* the knobs now: the page's, or with the FX menu on, the FX knobs */
static int view_knob(int i)
{
    if (ui.fx_menu) {
        if (ui.fx_page && FXP[ui.fx_page - 1].c[i].kind == KN_NONE)
            return K_NONE;
        return ui.fx_page ? K_FXP + 4 * (ui.fx_page - 1) + i : K_FXF + i;
    }
    return VIEW_KNOB[ui.view][i];
}

static const char *view_label(int i)
{
    if (ui.fx_menu)
        return ui.fx_page ? FXP[ui.fx_page - 1].c[i].label : FXK_LABEL[i];
    return KNOB_LABEL[ui.view][i];
}

static uint8_t *uiv(int i)                     /* the PERFORM page's settings (the UI's own) */
{
    return i == 0 ? &ui.dj_piece : i == 1 ? &ui.dj_len : i == 2 ? &ui.dj_shape : i == 4 ? &ui.key_set :
           i == 5 ? &ui.saver : i == 6 ? &ui.lights : i == 7 ? &ui.jam_voice : i == 8 ? &ui.jam_mode : i == 9 ? &ui.jam_oct :
           i == 12 ? &ui.usb_fixed : i == 13 ? &ui.fm_dy : i == 15 ? &ui.dj_rounds : i == 16 ? &ui.dj_ramp : i == 17 ? &ui.intro :
           i == 18 ? &ui.ch_snd : i == 19 ? &ui.ch_drum : i == 20 ? &ui.ch_parts : i == 21 ? &ui.ch_fx :
           i == 26 ? &ui.jam_hold : i == 28 ? &ui.arp_mode : i == 29 ? &ui.arp_rate : i == 30 ? &ui.arp_range : i == 31 ? &ui.arp_gate :
           i == 32 ? &ui.arp_swing : i == 33 ? &ui.arp_ratch : i == 34 ? &ui.arp_rest : i == 35 ? &ui.arp_jump : i == 44 ? &ui.arp_snd : i == 45 ? &ui.arp_dk : i == 46 ? &ui.arp_lv : i == 47 ? &ui.arp_tn : i == 49 ? &ui.adv : i == 50 ? &ui.sync :
           &proj.genre;                         /* 11: the genre (proj's own); 3 and 10 are spare slots in the stored settings (both hold the genre) */
}

static int fxp_get(int k)
{
    switch (FXP_CTL(k).kind) {
    case KN_PAR: return knob_get(FXP_CTL(k).idx);
    case KN_PRESET: return ui.gx_preset;
    case KN_TGT: return ui.gx_tgt;
    case KN_PTGT: return ui.pm_tgt;
    default: return FXP_UI(k) ? *uiv(FXP_CTL(k).idx) : ui.fxs[FXP_CTL(k).idx];
    }
}

static void fxp_range(int k, int *lo, int *hi)
{
    const int kind = FXP_CTL(k).kind;
    if (kind == KN_PAR) {
        knob_range(FXP_CTL(k).idx, lo, hi);
        return;
    }
    *lo = kind == KN_LEN || kind == KN_RANGE ? 2 : 0;
    *hi = kind == KN_PRESET ? NGXP - 1 : kind == KN_LEN ? 16 : kind == KN_TGT || kind == KN_PTGT ? NTGT - 1 :
          kind == KN_NAME ? FXP_CTL(k).n - 1 : kind == KN_RANGE ? FXP_CTL(k).n : 100;
}

static void fxp_set(int k, int v)
{
    int lo, hi;
    fxp_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v != fxp_get(k) && FXP_CTL(k).kind != KN_PAR && !(FXP_UI(k) && FXP_CTL(k).idx == 18 && v != 2 && fxp_get(k) != 2))
        ui.set_dirty = 1;                        /* a setting changed: written when it has been left alone a moment (settings_save, once the music stops) */
    switch (FXP_CTL(k).kind) {
    case KN_PAR:                                 /* an engine parameter: the project's, the dial pages' way */
        knob_set(FXP_CTL(k).idx, v);
        break;
    case KN_PRESET:
        if (v != ui.gx_preset && v < NGXP - 1)
            gx_load(v);
        else
            ui.gx_preset = (uint8_t)v;           /* (the end: the keys' own, kept as they are) */
        break;
    case KN_TGT:
        if (v != ui.gx_tgt) {
            ui.gx_tgt = (uint8_t)v;
            en_fxs(EN_FXS_GX_TGT, GX_TGT[v].mask);
        }
        break;
    case KN_PTGT:
        if (v != ui.pm_tgt) {
            ui.pm_tgt = (uint8_t)v;
            en_fxs(EN_FXS_PM_TGT, GX_TGT[v].mask);
        }
        break;
    default:
        if (FXP_UI(k) && FXP_CTL(k).idx == 11) {   /* the genre: a switch of bank (the way GLO + PRESETS does it) */
            if (v != proj.genre)
                genre_goto(v);
            break;
        }
        if (FXP_UI(k)) {
            *uiv(FXP_CTL(k).idx) = (uint8_t)v;
            if (FXP_CTL(k).idx == 0 && v) {
                ui.dj_rounds = (uint8_t)(v - 1);
                dj_roll_rounds();
            }
            if (FXP_CTL(k).idx >= 44 && FXP_CTL(k).idx <= 47)
                arp_push();
            if (FXP_CTL(k).idx == 50)
                en_sync(v);
            if (FXP_CTL(k).idx == 12)
                en_usb_fixed = (uint8_t)v;       /* the engine renders the USB audio at unity when a computer is recording */
            else if (FXP_CTL(k).idx == 13)
                en_fm_set_dy(v);                 /* the DX or the DY voices: the names change at once, the patch at the next chunk */
            break;
        }
        if (v != ui.fxs[FXP_CTL(k).idx]) {
            ui.fxs[FXP_CTL(k).idx] = (uint8_t)v;
            en_fxs(FXP_CTL(k).idx, v);
            if (FXP_CTL(k).kind == KN_LEN)
                ui.gx_preset = NGXP - 1;
        }
    }
}

static void fxp_text(int k, char *b)
{
    const char *s = 0;
    const int v = fxp_get(k);
    if (FXP_CTL(k).kind == KN_PAR) {
        knob_text(FXP_CTL(k).idx, b);
        return;
    }
    if (FXP_CTL(k).kind == KN_PRESET)
        s = GX_PRE[v].name;
    else if (FXP_CTL(k).kind == KN_TGT || FXP_CTL(k).kind == KN_PTGT)
        s = GX_TGT[v].name;
    else if (FXP_CTL(k).kind == KN_NAME && FXP_CTL(k).names == PIECES_NAME && v) {
        pieces_bars(v - 1, b);
        return;
    } else if (FXP_CTL(k).kind == KN_NAME)
        s = FXP_CTL(k).names[v];
    if (s) {
        int n = 0;
        while (*s && n < 12)
            b[n++] = *s++;
        b[n] = 0;
    } else if (FXP_CTL(k).kind == KN_SEC) {       /* seconds: 2 ^ (v * 0.036) */
        itoa_u((uint32_t)(fm_exp2f((float)v * 0.036f) + 0.5f), b);
        {
            int n = 0;
            while (b[n])
                n++;
            b[n] = 'S';
            b[n + 1] = 0;
        }
    } else {
        itoa_u((uint32_t)v, b);
    }
}
