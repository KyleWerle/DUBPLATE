/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* the signals (voices/signals.inc) into the mix, dry: the drum lanes' inside the drums (render_drums), the lead's after them */
static void mx_begin(int t, uint32_t n);        /* (render_mix.inc) */
static void mx_end(int t, uint32_t n);

#define SIG_E_FSK ((int32_t)(0.003f * EN_SR))   /* the fsk's edges, the dial's, the data's blocks' (samples) */
#define SIG_E_DIAL ((int32_t)(0.005f * EN_SR))
#define SIG_E_BLK ((int32_t)SIG_FADE)
EN_INL float sig_edge(int32_t t, int32_t n, int32_t fade, float ifade)   /* a raised-cosine edge at both ends of n samples (ifade: 1 / fade) */
{
    const int32_t e = t < n - 1 - t ? t : n - 1 - t;
    if (e >= fade)
        return 1.0f;
    return e <= 0 ? 0.0f : 0.5f - 0.5f * sine(0.5f * (float)e * ifade + 0.25f);
}

static float sig_src_g(int src) { return src == SG_LEAD ? acid_vol * 1.1f : pulse_vol * 1.1f * lane_g[src]; }
static int sig_src_tr(int src) { return src == SG_LEAD ? EN_TR_ACID : ar_track(src); }

static void render_sig_clicks(uint32_t n, int lead)
{
    for (int k = 0; k < SIG_NCLK; k++) {
        sig_clk_t *c = &sig_clk[k];
        if (c->left <= 0 || (c->src == SG_LEAD) != lead)
            continue;
        if (c->wait >= (int32_t)n) {
            c->wait -= (int32_t)n;
            continue;
        }
        const float g = sig_src_g(c->src);
        const int tr = sig_src_tr(c->src);
        float s1 = c->s1, s2 = c->s2;
        int32_t left = c->left;
        for (uint32_t j = (uint32_t)c->wait; j < n && left > 0; j++, left--) {
            const float x = s1 * g * TG(tr, j), y = c->c * s1 - c->r2 * s2;
            mixl[j] += x * c->gl;
            mixr[j] += x * c->gr;
            s2 = s1;
            s1 = y;
        }
        c->s1 = s1;
        c->s2 = s2;
        c->left = left;
        c->wait = 0;
    }
}

static void render_sig_noise(sig_nz_t *v, uint32_t n)
{
    const float g = sig_src_g(v->src) * v->g;
    const int tr = sig_src_tr(v->src);
    float amp = v->amp, att = v->att, s0 = v->s[0], s1 = v->s[1];
    uint32_t nz = sig_noise, j;
    for (j = 0; j < n && v->left > 0; j++, v->left--) {
        nz = nz * 1664525u + 1013904223u;
        const float in = (float)(int32_t)nz * (1.0f / 2147483648.0f);
        const float v3 = in - s1, v1 = v->c[0] * s0 + v->c[1] * v3, v2 = s1 + v->c[1] * s0 + v->c[2] * v3;   /* the TPT SVF (svf_lp) */
        s0 = 2.0f * v1 - s0;
        s1 = 2.0f * v2 - s1;
        const float y = v->hp ? in - v->c[3] * v1 - v2 : v->c[3] * v1;   /* high-passed, or band-passed at unity */
        const float x = y * amp * att * g * TG(tr, j);
        mixl[j] += x * v->gl;
        mixr[j] += x * v->gr;
        amp *= v->dec;
        att = fm_minf(att + v->ainc, 1.0f);
    }
    sig_noise = nz;
    v->amp = amp;
    v->att = att;
    v->s[0] = fm_flush(s0);
    v->s[1] = fm_flush(s1);
}

static void render_sig_kick(uint32_t n)
{
    const float g = sig_src_g(L_KICK) * sig_kv.g;
    float ph = sig_kv.ph, ex = sig_kv.ex, amp = sig_kv.amp, att = sig_kv.att;
    for (uint32_t j = 0; j < n; j++) {
        const float x = sine(ph) * amp * att * g * TG(TR_KICK, j);
        mixl[j] += x;
        mixr[j] += x;
        ph += sig_kv.inc * (1.0f + ex);
        if (ph >= 1.0f)
            ph -= 1.0f;
        ex *= sig_kv.cx;
        if (att < 1.0f)
            att = fm_minf(att + sig_kv.ainc, 1.0f);
        else
            amp *= sig_kv.adec;
    }
    sig_kv.ph = ph;
    sig_kv.ex = ex;
    sig_kv.amp = amp;
    sig_kv.att = att;
    sig_kv.on = amp > 0.0005f;
}

static void render_sig_data(uint32_t n)
{
    float g = sig_src_g(L_PERC) * sig_dv.lvl, ihead = 1.0f / (float)(sig_dv.head > 0 ? sig_dv.head : 1);   /* (the head's reciprocal once a burst) */
    uint32_t j;
    for (j = 0; j < n; j++) {
        float x = 0.0f;
        if (sig_dv.on && sig_dv.t >= sig_dv.n)
            sig_dv.on = 0;
        if (!sig_dv.on) {                       /* ended, or faded under a new hit: the hit waiting starts on this sample */
            if (!sig_dv_pend)
                break;
            sig_rng = sig_dv_pseed;
            sig_data_start(sig_dv_pend - 1, sig_dv_pvel);
            sig_dv_pend = 0;
            g = sig_src_g(L_PERC) * sig_dv.lvl;
            ihead = 1.0f / (float)(sig_dv.head > 0 ? sig_dv.head : 1);
        }
        const int32_t t = sig_dv.t;
        switch (sig_dv.kind) {
        case DV_FSK: {
            float sq, pb = sig_dv.ph + 0.5f, d = sig_dv.inc;
            if (sig_dv.left <= 0) {             /* the next bit: its tone, its length */
                const uint16_t r = sig_dv.reg, b = (uint16_t)((r ^ r >> 2 ^ r >> 3 ^ r >> 5) & 1u);
                const float u = sig_dv_rand();
                sig_dv.reg = (uint16_t)(r >> 1 | b << 15);
                sig_dv.inc = d = r & 1u ? sig_dv.im : sig_dv.is;
                sig_dv.left = (int32_t)((float)sig_dv.unit * (u < 0.6f ? 1.0f : u < 0.8f ? 1.5f : u < 0.92f ? 2.0f : 0.5f));
            }
            sig_dv.left--;
            if (pb >= 1.0f)
                pb -= 1.0f;
            sq = sig_dv.ph < 0.5f ? 1.0f : -1.0f;   /* a square, its steps smoothed (polyBLEP) */
            if (sig_dv.ph < d) {
                const float q = sig_dv.ph / d;
                sq += q + q - q * q - 1.0f;
            } else if (sig_dv.ph > 1.0f - d) {
                const float q = (sig_dv.ph - 1.0f) / d;
                sq += q * q + q + q + 1.0f;
            }
            if (pb < d) {
                const float q = pb / d;
                sq -= q + q - q * q - 1.0f;
            } else if (pb > 1.0f - d) {
                const float q = (pb - 1.0f) / d;
                sq -= q * q + q + q + 1.0f;
            }
            sig_dv.ph += d;
            if (sig_dv.ph >= 1.0f)
                sig_dv.ph -= 1.0f;
            {
                const float v3 = sq - sig_dv.s[1], v1 = sig_dv.c[0] * sig_dv.s[0] + sig_dv.c[1] * v3,
                            v2 = sig_dv.s[1] + sig_dv.c[1] * sig_dv.s[0] + sig_dv.c[2] * v3;
                sig_dv.s[0] = 2.0f * v1 - sig_dv.s[0];
                sig_dv.s[1] = 2.0f * v2 - sig_dv.s[1];
                x = sig_dv.c[3] * v1 * sig_edge(t, sig_dv.n, SIG_E_FSK, 1.0f / (float)SIG_E_FSK);
            }
            break;
        }
        case DV_MORSE: {
            if (sig_dv.left <= 0) {             /* the next unit */
                sig_dv.bit++;
                sig_dv.left = sig_dv.unit;
            }
            sig_dv.left--;
            const float key = sig_morse >> (sig_dv.bit & 63) & 1u ? 1.0f : 0.0f;
            sig_dv.env += fm_clampf(key - sig_dv.env, -1.0f / (0.004f * EN_SR), 1.0f / (0.004f * EN_SR));   /* 4 ms edges */
            x = sine(sig_dv.ph) * sig_dv.env;
            sig_dv.ph += sig_dv.inc;
            if (sig_dv.ph >= 1.0f)
                sig_dv.ph -= 1.0f;
            break;
        }
        case DV_DIAL: {
            const int32_t on = (int32_t)(0.6f * (float)sig_dv.unit);
            if (sig_dv.left <= 0) {             /* the next digit: its two tones, in phase */
                const int dg = sig_dial[++sig_dv.bit & 7];
                sig_dv.inc = sig_hz(DIAL_LO[dg >> 2]) * (1.0f / EN_SR);
                sig_dv.inc2 = sig_hz(DIAL_HI[dg & 3]) * (1.0f / EN_SR);
                sig_dv.ph = sig_dv.ph2 = 0.0f;
                sig_dv.left = sig_dv.unit;
            }
            const int32_t at = sig_dv.unit - sig_dv.left--;
            if (at < on) {
                x = 0.5f * (sine(sig_dv.ph) + sine(sig_dv.ph2)) * sig_edge(at, on, SIG_E_DIAL, 1.0f / (float)SIG_E_DIAL);
                sig_dv.ph += sig_dv.inc;
                sig_dv.ph2 += sig_dv.inc2;
                if (sig_dv.ph >= 1.0f)
                    sig_dv.ph -= 1.0f;
                if (sig_dv.ph2 >= 1.0f)
                    sig_dv.ph2 -= 1.0f;
            }
            break;
        }
        default: {                              /* the data burst, block by block */
            const sig_blk_t *b = &sig_dv.blk[sig_dv.bk];
            float v = 0.0f;
            if (b->kind == DB_BUZZ) {
                v = (float)(int8_t)b->pat[(int)(sig_dv.ph * (float)b->plen) % b->plen];
                sig_dv.ph += b->f * (1.0f / EN_SR);
                if (sig_dv.ph >= 1.0f)
                    sig_dv.ph -= 1.0f;
            } else if (b->kind == DB_PAD) {
                v = (float)(int8_t)b->val;
            } else if (b->kind == DB_LOAD) {
                const int i = (int)sig_dv.acc;
                int8_t by;
                if (b->val == 0) {              /* text: the word list from its place */
                    by = (int8_t)SIG_WORDS[(b->pat[0] + i) % ((int)sizeof SIG_WORDS - 1)];
                } else if (b->val == 1) {       /* a table's rows of 8: a count, a comma, three digits, a comma, a flag, a newline */
                    const int col = i & 7, r = sig_dv.row + (i >> 3);
                    by = (int8_t)(col == 0 ? '0' + r % 10 : col == 1 || col == 5 ? ',' : col == 6 ? (r & 1 ? 'Y' : 'N') : col == 7 ? '\n'
                                                                                                         : '0' + (r * 7 + col) % 10);
                } else {                        /* noise: a new byte at each tick of the byte clock */
                    if (i != sig_dv.bit) {
                        sig_dv.bit = i;
                        sig_dv.flav = (uint8_t)(sig_dv_rand() * 256.0f);
                    }
                    by = (int8_t)sig_dv.flav;
                }
                v = (float)by;
                sig_dv.acc += b->f * (1.0f / EN_SR);
            }
            x = v * (1.0f / 128.0f) * sig_edge(sig_dv.bt, b->len, SIG_E_BLK, 1.0f / (float)SIG_E_BLK) * sig_edge(t, sig_dv.n, sig_dv.head, ihead);
            if (++sig_dv.bt >= b->len && sig_dv.bk + 1 < sig_dv.nbk) {
                sig_dv.bk++;
                sig_dv.bt = 0;
                sig_dv.ph = sig_dv.acc = 0.0f;
                sig_dv.bit = -1;
            }
            break;
        }
        }
        if (sig_dv.cut > 0) {                   /* a new hit waits for this one to fade */
            x *= (float)sig_dv.cut * (1.0f / SIG_FADE);
            if (--sig_dv.cut == 0)
                sig_dv.on = 0;
        }
        x *= g * TG(TR_PERC, j);
        mixl[j] += x * sig_dv.gl;
        mixr[j] += x * sig_dv.gr;
        sig_dv.t++;
    }
}

static void render_sig_drums(uint32_t n)
{
    if (!(sig_live & SB_DRUMS))
        return;
    render_sig_clicks(n, 0);
    if (sig_nz[0].left > 0)
        render_sig_noise(&sig_nz[0], n);
    if (sig_nz[1].left > 0)
        render_sig_noise(&sig_nz[1], n);
    if (sig_kv.on)
        render_sig_kick(n);
    if (sig_dv.on || sig_dv_pend)
        render_sig_data(n);
    int busy = sig_kv.on || sig_dv.on || sig_dv_pend || sig_nz[0].left > 0 || sig_nz[1].left > 0;
    for (int k = 0; k < SIG_NCLK; k++)
        busy |= sig_clk[k].left > 0 && sig_clk[k].src != SG_LEAD;
    if (!busy)
        sig_live &= (uint8_t)~SB_DRUMS;
}

static void render_sig_bleep(sig_bl_t *b, uint32_t n)
{
    const float g = sig_src_g(SG_LEAD) * b->lvl, ifade = 1.0f / (float)(b->fade > 0 ? b->fade : 1);
    for (uint32_t j = 0; j < n && b->t < b->n; j++, b->t++) {
        const float x = sine(b->ph) * sig_edge(b->t, b->n, b->fade, ifade) * g * TG(TR_ACID, j);
        mixl[j] += x * b->gl;
        mixr[j] += x * b->gr;
        b->ph += b->t < b->half ? b->inc : b->inc2;
        if (b->ph >= 1.0f)
            b->ph -= 1.0f;
    }
}

static void render_sig_line(uint32_t n)
{
    static const float GATE[3] = {1.0e-4f, 5.0e-4f, 2.5e-3f};   /* -80, -66, -52 dB */
    const float g = sig_src_g(SG_LEAD) * SIG_LINE_CAL * 1.4142f, k = 1.0f - fm_expf(-1.0f / (0.005f * EN_SR));
    float ph = sig_hl.ph, amp = sig_hl.amp;
    for (uint32_t j = 0; j < n; j++) {
        if (sig_hl.k < 8 && (float)sig_hl.t >= (float)(sig_hl.k + 1) * sig_hl.seg_len)
            sig_hl.k++;
        const float tgt = sig_hl.k < 8 && en_playing ? GATE[sig_hl.gate[sig_hl.k]] : 0.0f;
        amp += k * (tgt - amp);
        const float x = sine(ph) * amp * g * TG(TR_ACID, j);
        mixl[j] += x;
        mixr[j] += x;
        ph += sig_hl.inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        sig_hl.t++;
    }
    sig_hl.ph = ph;
    sig_hl.amp = amp;
    sig_hl.on = sig_hl.k < 8 || amp > 1.0e-6f;
}

static void render_sig_lead(uint32_t n)
{
    if (!(sig_live & SB_LEAD))
        return;
    mx_begin(2, n);                             /* the mixer's lead place and sends */
    render_sig_clicks(n, 1);
    for (int k = 0; k < 2; k++)
        if (sig_bl[k].t < sig_bl[k].n)
            render_sig_bleep(&sig_bl[k], n);
    if (sig_hl.on)
        render_sig_line(n);
    mx_end(2, n);
    int busy = sig_hl.on || sig_bl[0].t < sig_bl[0].n || sig_bl[1].t < sig_bl[1].n;
    for (int k = 0; k < SIG_NCLK; k++)
        busy |= sig_clk[k].left > 0 && sig_clk[k].src == SG_LEAD;
    if (!busy)
        sig_live &= (uint8_t)~SB_LEAD;
}

#ifdef EN_HOST
/* one voice's event alone, rendered into l and r (n frames), every signal switched on at full width; 0 when voice is unknown */
int en_sig_shot(int voice, float *l, float *r, int n)
{
    static const dk_sig_t ALL = {.width = 100, .kick = 1, .hats = 1, .clk_lo = 2700, .clk_hi = 7000, .ratchet = 0, .snare = 1,
                                 .bst_lo = 600, .bst_hi = 4000, .perc = 1, .lead = 1, .bl_high = 30, .bl_flip = 20, .line = 1};
    const dk_sig_t *keep = en_sig_test;
    const dk_sig_t *s = en_sig_test ? en_sig_test : &ALL;
    en_sig_test = s;
    sig_silence();
    switch (voice) {
    case EN_SIG_CLICK: sig_click_hit(s, sig_step[L_HAT] & 15, 1.0f); break;
    case EN_SIG_HAT: sig_hat_hit(1.0f); break;
    case EN_SIG_BURST: sig_burst_hit(s, L_SNARE, 1.0f); break;
    case EN_SIG_KICK: sig_kick_hit(s, 1.0f, 0); break;
    case EN_SIG_PULSE: sig_kick_hit(s, 1.0f, 1); break;
    case EN_SIG_BLEEP: sig_bleep_play(s, 69, 0.0f); break;
    case EN_SIG_LINE: sig_line_start(1); break;
    case EN_SIG_FSK: case EN_SIG_MORSE: case EN_SIG_DATA: case EN_SIG_DIAL:
        if (perc_key() != sig_pc_key) {
            sig_patterns();
            sig_pc_key = perc_key();
        }
        sig_data_start(voice - EN_SIG_FSK, 1.0f);
        break;
    default: en_sig_test = keep; return 0;
    }
    for (int k = 0; k < n; k += BLK) {
        const uint32_t m = (uint32_t)(n - k < BLK ? n - k : BLK);
        for (uint32_t j = 0; j < m; j++)
            mixl[j] = mixr[j] = 0.0f;
        render_sig_drums(m);
        render_sig_lead(m);
        for (uint32_t j = 0; j < m; j++) {
            l[k + (int)j] = mixl[j];
            r[k + (int)j] = mixr[j];
        }
    }
    en_sig_test = keep;
    return 1;
}
#endif
