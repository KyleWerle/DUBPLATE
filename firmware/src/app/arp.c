/* SPDX-License-Identifier: GPL-3.0-only */
/* The arp: the keys held played one after another on the sixteenths. Part of the unity build: ui.c includes it. */
/* THE ARP: the keys held (or kept by Hold) are played one after another, on the sixteenths of the music, or of the tempo when it is stopped */
static const uint8_t JVC[NJV] = {EN_V_PLUCK, EN_V_PAD, EN_V_ACID, EN_V_DRONE, EN_V_DRUM};
static const uint8_t AP_PER[8] = {12, 16, 24, 32, 48, 72, 64, 96};   /* a step, in 96ths of a beat: 1/32, 1/16 triplet, 1/16, 1/8 triplet, 1/8, dotted 1/8, 1/4 triplet, 1/4 */
static const uint8_t AP_GATE[6] = {10, 25, 50, 75, 90, 100};
static const uint8_t AP_SW[5] = {50, 55, 60, 67, 72};
static const uint8_t AP_REST[4] = {0, 12, 25, 45};
static const uint8_t AP_JUMP[3] = {0, 15, 35};
static void jam_trail(int note)
{
    ui.jv_tr[ui.jv_w & 31] = (uint8_t)(note < 0 ? 0 : note > 127 ? 127 : note);
    ui.jv_w++;
}
static uint32_t ap_rand(void)
{
    ui.ap_rng ^= ui.ap_rng << 13;
    ui.ap_rng ^= ui.ap_rng >> 17;
    ui.ap_rng ^= ui.ap_rng << 5;
    return ui.ap_rng;
}
static void arp_release(void)
{
    int k;
    for (k = 0; k < ui.ap_on_n; k++)
        en_note(ui.ap_vc, ui.ap_on[k], 0);
    ui.ap_on_n = 0;
}
static void arp_clear(void)
{
    arp_release();
    ui.ap_n = 0;
    ui.ap_pend = 0;
}
static void arp_add(int note)
{
    int k;
    if (!ui.ap_n) {
        ui.ap_pend = 1;                          /* the first note of a pattern: it starts on the next step */
        ui.ap_t0 = plat_ms();
        ui.ap_pos = 0;
        if (!ui.ap_rng)
            ui.ap_rng = root_seed(EN_SD_ARP, plat_ms() | 1u);
    }
    for (k = 0; k < ui.ap_n; k++)
        if (ui.ap_note[k] == note)
            return;
    if (ui.ap_n == 8) {
        for (k = 0; k < 7; k++)
            ui.ap_note[k] = ui.ap_note[k + 1];
        ui.ap_n = 7;
    }
    ui.ap_note[ui.ap_n++] = (uint8_t)note;
}
static void arp_del(int note)
{
    int k;
    for (k = 0; k < ui.ap_n; k++)
        if (ui.ap_note[k] == note) {
            for (; k + 1 < ui.ap_n; k++)
                ui.ap_note[k] = ui.ap_note[k + 1];
            ui.ap_n--;
            return;
        }
}
static int arp_pick(int s, uint8_t *out)         /* the notes of step s (1, or the whole chord) */
{
    uint8_t E[32], b[8];
    const int n = ui.ap_n, rg = (ui.arp_range & 3) + 1, mode = ui.arp_mode;
    int M = 0, i, j, o, idx = 0, p;
    if (!n)
        return 0;
    for (i = 0; i < n; i++)
        b[i] = ui.ap_note[i];
    if (mode != 6)
        for (i = 1; i < n; i++) {                /* low to high */
            const uint8_t v = b[i];
            for (j = i - 1; j >= 0 && b[j] > v; j--)
                b[j + 1] = b[j];
            b[j + 1] = v;
        }
    if (mode == 6) {                             /* the order they were played in */
        o = (s / n) % rg;
        p = b[s % n] + 12 * o;
        out[0] = (uint8_t)(p > 127 ? 127 : p);
        return 1;
    }
    if (mode == 16) {                            /* the notes together, every step */
        for (i = 0; i < n && i < 4; i++)
            out[i] = b[i];
        return n < 4 ? n : 4;
    }
    for (o = 0; o < rg; o++)
        for (i = 0; i < n && M < 32; i++) {
            p = b[i] + 12 * o;
            E[M++] = (uint8_t)(p > 127 ? 127 : p);
        }
    switch (mode) {
    case 2: idx = M - 1 - s % M; break;
    case 3: p = M < 2 ? 0 : s % (2 * M - 2); idx = p < M ? p : 2 * M - 2 - p; break;
    case 4: p = M < 2 ? 0 : s % (2 * M - 2); idx = M - 1 - (p < M ? p : 2 * M - 2 - p); break;
    case 5: p = s % (2 * M); idx = p < M ? p : 2 * M - 1 - p; break;
    case 7: idx = (int)(ap_rand() % (uint32_t)M); break;
    case 8:                                      /* a walk: a step up or down */
        p = ui.ap_pos + ((ap_rand() & 1u) ? 1 : -1);
        ui.ap_pos = (uint8_t)(p < 0 ? 1 : p >= M ? M - 2 : p);
        if (M < 2)
            ui.ap_pos = 0;
        idx = ui.ap_pos;
        break;
    case 9: j = s % M; idx = (j & 1) ? M - 1 - j / 2 : j / 2; break;   /* lowest, highest, next lowest, .. */
    case 10: j = s % M; idx = (M / 2 + ((j & 1) ? (j + 1) / 2 : -(j / 2)) + 4 * M) % M; break;   /* from the middle outward */
    case 11: idx = (s & 1) ? (M > 1 ? 1 + (s / 2) % (M - 1) : 0) : 0; break;   /* the lowest between each */
    case 12: idx = (s & 1) ? (M > 1 ? (s / 2) % (M - 1) : 0) : M - 1; break;   /* the highest between each */
    case 13: idx = (2 * s + 2 * s / M) % M; break;
    case 14: idx = (s / 2 + ((s & 1) ? 2 : 0)) % M; break;   /* two up, one back */
    case 15: idx = (s / 2) % M; break;                       /* each twice */
    case 17:                                     /* the lowest note up and down the octaves */
        p = s % (2 * rg);
        o = p < rg ? p : 2 * rg - 1 - p;
        idx = 0;
        p = b[0] + 12 * o;
        out[0] = (uint8_t)(p > 127 ? 127 : p);
        return 1;
    default: idx = s % M; break;
    }
    out[0] = E[idx < 0 ? 0 : idx >= M ? M - 1 : idx];
    return 1;
}
static void arp_tick(void)                       /* each frame */
{
    const uint32_t now = plat_ms();
    float pulse, x, f, b, xs, sub, fr, ppm;
    int per, R, tick, step, k, n;
    if (ui.jst_arm) {                            /* the count-in ends on a bar line */
        static uint32_t arm_seen;
        if (!ui.jst_rec || !en_playing) {
            ui.jst_arm = 0;
        } else if (en_bars != arm_seen) {
            arm_seen = en_bars;
            if ((en_bars & 15u) == 0u) {
                ui.jst_arm = 0;
                if (ui.rec_keys)
                    rec_begin();
            }
        }
    }
    if (!ui.arp_mode) {                          /* (the arp plays on while you change page, as long as the keys are held or Hold is on) */
        if (ui.ap_n || ui.ap_on_n)
            arp_clear();
        return;
    }
    if (!ui.ap_n) {
        arp_release();
        return;
    }
    ppm = (float)en_par_now(P_TEMPO) * 96.0f / 60000.0f;
    per = AP_PER[ui.arp_rate & 7];
    R = 1 + (ui.arp_ratch & 3);
    if (en_playing) {                            /* locked to the music's sixteenths (24 pulses each), the tempo between them */
        if (en_bars != ui.ap_bar_seen) {
            ui.ap_bar_seen = en_bars;
            ui.ap_bar_ms = now;
        }
        fr = (float)(now - ui.ap_bar_ms) * ppm;
        pulse = (float)en_bars * 24.0f + (fr > 23.0f ? 23.0f : fr);
    } else {
        pulse = (float)(now - ui.ap_t0) * ppm;
    }
    x = pulse / (float)per;
    f = x / 2.0f - (float)(int)(x / 2.0f);       /* swing: the second step of each pair comes later */
    b = (float)AP_SW[ui.arp_swing % 5] / 100.0f;
    xs = 2.0f * (float)(int)(x / 2.0f) + (f < b ? f / b : 1.0f + (f - b) / (1.0f - b));
    sub = xs * (float)R;
    tick = (int)sub;
    fr = sub - (float)tick;
    if (ui.ap_pend) {
        ui.ap_pend = 0;
        if (en_playing) {
            ui.ap_tick = tick;                   /* waits for the next step */
            ui.ap_base = tick + 1;
        } else {
            ui.ap_tick = -1000000;               /* stopped: the first note now */
            ui.ap_base = tick;
        }
    }
    if (ui.ap_on_n && AP_GATE[ui.arp_gate % 6] < 100 && fr >= (float)AP_GATE[ui.arp_gate % 6] / 100.0f)
        arp_release();                           /* the gate closes */
    if (tick == ui.ap_tick)
        return;
    ui.ap_tick = tick;
    step = tick - ui.ap_base;
    if (step < 0) {
        ui.ap_base = tick;
        step = 0;
    }
    arp_release();
    if (step % R == 0) {                         /* a new note (the ratchet repeats it) */
        ui.ap_cur_n = 0;
        if ((int)(ap_rand() % 100u) >= AP_REST[ui.arp_rest & 3]) {
            uint8_t o[4];
            n = arp_pick(step / R, o);
            for (k = 0; k < n; k++) {
                int v = o[k];
                if ((int)(ap_rand() % 100u) < AP_JUMP[ui.arp_jump % 3])
                    v += (ap_rand() & 1u) ? 12 : -12;
                ui.ap_cur[k] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            }
            ui.ap_cur_n = (uint8_t)n;
        }
    }
    if (ui.ap_cur_n) {
        ui.ap_vc = ui.arp_snd ? EN_V_ARP : JVC[JV_TONE()];   /* (the arp's own voice, if it has been given one) */
        for (k = 0; k < ui.ap_cur_n; k++) {
            ui.ap_on[k] = ui.ap_cur[k];
            en_note(ui.ap_vc, ui.ap_cur[k], 1);
            jam_trail(ui.ap_cur[k]);
        }
        ui.ap_on_n = ui.ap_cur_n;
    }
}


static void arp_push(void)
{
    en_arp_cfg(0, ui.arp_snd);
    en_arp_cfg(1, ARDEC_V[ui.arp_dk % 5]);
    en_arp_cfg(2, ARLV_V[ui.arp_lv % 4]);
    en_arp_cfg(3, ui.arp_tn % 4);
}
