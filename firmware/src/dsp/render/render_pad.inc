/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* --------------------------------------------------------------- render --- */
#define BLK 256
#ifndef EN_MIN_CHUNK
#define EN_MIN_CHUNK 128                        /* frames: the shortest chunk a swung or humanized hit may cut (en_render; the clock pulse cuts anywhere) */
#endif
static float mixl[BLK], mixr[BLK], rsend[BLK], esend[BLK];

/* the pad's bus: a 12 dB low-pass, darker than it sounds on paper. No chorus: a modulated delay against pure tones beats (on
 * the FM-1's speaker above all), and that read as pulsing. The width comes from the voices' places,
 * the echo's two heads and the plate. */
static uint32_t pad_ctl[EN_NPAD], dr_ctl, ac_ctl;      /* the control steps' counts (every 32 samples), kept across chunks */
static float padl[BLK] EN_POOL, padr[BLK] EN_POOL;
static float plp[4];
static float pad_ol[BLK] EN_POOL, pad_or[BLK] EN_POOL;   /* the job's working buffers: the pad's contribution to the mix, through the chorus, then into pad_ring (its dry sum goes straight there from pad_bus) */
/* the pad's ensemble: three delays a side, each swept by a slow triangle (the three a third of a turn apart, the right side's the other way), around
 * 7 ms, 3 ms deep; its sum is added to the pad (Chorus is how much). Widens every pad sound without the pulsing a single swept delay makes against a
 * pure tone: the beats are never all in step. On the pad's stage, so on the other core with it. */
#define CH_N 512
static float ch_buf[2][CH_N] EN_POOL;
static float ch_ph[3] = {0.0f, 0.3333f, 0.6667f};
static uint32_t ch_i;
static float pad_lk;                             /* the snare link, as it was when the chunk began (the pad may be rendered on the other core) */

static void pad_bus(uint32_t n)
{
    float mv = 0.0f;                            /* the family's motion, the sounding voices' mean (-1 .. 1): the bus opens and closes with it */
    int i;
    for (i = 0; i < EN_NPAD; i++)
        mv += (2.0f * pad[i].sp - 1.0f) * pad[i].role;
    mv *= PFAM[PAD_FAM[pad_snd()]].depth * (1.0f / EN_NPAD);
    pad_cl += (pad_clt - pad_cl) * fm_minf((float)n * (1.0f / (1.5f * EN_SR)), 1.0f);   /* about 1.5 s to follow the arrangement */
    mv += 0.6f * pad_cl;
    const int levels = copy_levels(), cl = levels ? copy_level(levels) : 0;
    float fc = fm_clampf(700.0f * PAD_SOUND[pad_snd()].fc * fm_exp2f(bright * 0.03f + 0.6f * arcm + 1.5f * pad_filt + 2.0f * mv +
                                                   3.0f * (float)par[P_LK_SNARE] * 0.01f * pad_lk), 200.0f, 12000.0f);
    uint32_t j;
    if (cl) {                                   /* a copy style's level (fx/copy.inc): the drive, the hold and two more poles here, the low-pass below closed further */
        copy_wake();
        copy_setup(&cpy, cl, levels, mtof(24.0f + (float)(chord_pcs[0] % 12)));
        fc = fm_minf(fc * cpy.dark, cpy.cap);
        copy_block(&cpy, padl, padr, n, fc);
    }
    cpy_on = (uint8_t)(cl != 0);
    const float c = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR));
    for (j = 0; j < n; j++) {
        float l, r;
        plp[0] += c * (padl[j] - plp[0]);
        plp[1] += c * (plp[0] - plp[1]);
        plp[2] += c * (padr[j] - plp[2]);
        plp[3] += c * (plp[2] - plp[3]);
        l = plp[1] * TG(TR_PAD, j);
        r = plp[3] * TG(TR_PAD, j);
        pad_ol[j] = l * 0.8f;
        pad_or[j] = r * 0.8f;
        pad_ring[2][(rv_job.pad_w + j) & (PAD_R - 1)] = l + r;   /* the dry sum, the sends' source: 0.6 of it to the reverb, 0.2 to the echo (render_chunk, a chunk on) */
    }
    for (j = 0; j < 4; j++)
        plp[j] = fm_flush(plp[j]);
}

static void pad_publish(uint32_t w, uint32_t n)   /* the job's pad (after the chorus) into the ring, for the first core a chunk on (the dry sum went in from pad_bus) */
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        const uint32_t q = (w + j) & (PAD_R - 1);
        pad_ring[0][q] = pad_ol[j];
        pad_ring[1][q] = pad_or[j];
    }
}

static void pad_chorus(uint32_t n)
{
    const float a = en_shed_level >= 2 ? 0.0f : (float)par[P_PL_CHO] * 0.01f * 0.55f;   /* (no chorus when the load is far too high: it runs on the pad's core, and the first level answers the first core's time) */
    const float rate[3] = {0.47f / EN_SR, 0.61f / EN_SR, 0.79f / EN_SR};   /* Hz, the sweeps are slow and unequal */
    uint32_t j;
    int k;
    for (j = 0; j < n; j++) {
        const float dl = pad_ol[j], dr = pad_or[j];
        float wl = 0.0f, wr = 0.0f;
        ch_buf[0][ch_i] = dl;
        ch_buf[1][ch_i] = dr;
        if (a > 0.0f)
            for (k = 0; k < 3; k++) {
                const float tri = ch_ph[k] < 0.5f ? 4.0f * ch_ph[k] - 1.0f : 3.0f - 4.0f * ch_ph[k];
                const float d1 = (0.007f + 0.003f * tri) * EN_SR, d2 = (0.007f - 0.003f * tri) * EN_SR;
                float rp = (float)ch_i - d1, f;
                int i0;
                if (rp < 0.0f)
                    rp += (float)CH_N;
                i0 = (int)rp;
                if (i0 >= (int)CH_N)            /* (a position just under 0 rounds up to the end of the ring) */
                    i0 -= (int)CH_N, rp -= (float)CH_N;
                f = rp - (float)i0;
                wl +=ch_buf[0][i0] + (ch_buf[0][i0 + 1 >= CH_N ? 0 : i0 + 1] - ch_buf[0][i0]) * f;
                rp = (float)ch_i - d2;
                if (rp < 0.0f)
                    rp += (float)CH_N;
                i0 = (int)rp;
                if (i0 >= (int)CH_N)
                    i0 -= (int)CH_N, rp -= (float)CH_N;
                f = rp - (float)i0;
                wr +=ch_buf[1][i0] + (ch_buf[1][i0 + 1 >= CH_N ? 0 : i0 + 1] - ch_buf[1][i0]) * f;
            }
        for (k = 0; k < 3; k++) {
            ch_ph[k] += rate[k];
            if (ch_ph[k] >= 1.0f)
                ch_ph[k] -= 1.0f;
        }
        ch_i = ch_i + 1u >= CH_N ? 0u : ch_i + 1u;
        pad_ol[j] = dl + wl * a * 0.45f;
        pad_or[j] = dr + wr * a * 0.45f;
    }
}

static void render_pad(uint32_t n)
{
    int i;
    float lvl = 0.0f;
    uint32_t j0;
    for (j0 = 0; j0 < n; j0++)
        padl[j0] = padr[j0] = 0.0f;
    const float g = pad_vol * 0.5f * pad_lvl * (1.0f + 0.01f * (float)SECT[sty(PS_MIX)].pad * fm_maxf(brk, 0.0f)) * PAD_SOUND[pad_snd()].g *   /* the pad rises in a breakdown */
                    (1.0f + 0.35f * (float)par[P_LK_SNARE] * 0.01f * pad_lk);                    /* and swells with the links */
    const int pan_style = sty(PS_PAD);
    uint32_t nb = (n + 31u) >> 5;
    /* the pad's fade: 2 s while it is gated, 5 s when the music stops */
    pad_gain += ((ar_in(EN_TR_PAD) ? pad_gate : 0.0f) - pad_gain) * fm_minf((float)n / ((pad_gate > 0.0f ? 2.0f : 5.0f) * EN_SR), 1.0f);   /* (the arrangement taking the pad out: its chord lets go) */
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        float p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph[3], ps = v->sub, amp = v->amp,
              s0 = v->ic[0], s1 = v->ic[1], s2 = v->ic[2], s3 = v->ic[3], gl, gr, pn, tgt = 0.0f, idx = 0.0f, ub = 1.0f, se = stab_env, ar = 0.01f;
        const int saw = v->voices == PO_STRINGS || v->voices == PO_SUPER || v->voices == PO_PWM;   /* the saw sounds: a sub and the sweep filter */
        uint32_t j;
        if (amp < 1e-5f && pad_gain < 1e-4f && !v->play) {
            v->amp = 0.0f;
            continue;
        }
        pn = fm_clampf(v->pan * (1.0f + 0.01f * (float)AUX_PAN[pan_style].pad) + (AUX_PAN[pan_style].pad ? 0.0f : 0.35f * motion * mod[(i + 3) % NMOD_PAD].v) + pad_pan * (i & 1 ? 1.0f : -1.0f), -1.0f, 1.0f);
        gl = fm_cosf((pn + 1.0f) * (FM_PI / 4.0f)) * g;
        gr = fm_sinf((pn + 1.0f) * (FM_PI / 4.0f)) * g;
        for (j = 0; j < n; j++) {
            float x, v1, v2, v3, b1, l1, b2;
            if (!(pad_ctl[i]++ & 31u)) {         /* (counted across chunks: a chunk is cut at every swung hit and clock pulse, and a count from each chunk's start ran the envelopes fast) */
                float br;
                pad_coefs(v, i);
                ar = 0.01f;
                if (v->play) {                   /* played from the keys */
                    br = v->pamp;
                    tgt = br * 0.8f;
                } else if (pad_stabs()) {        /* a stab: the shared envelope */
                    br = se;
                    se *= stab_k;
                    tgt = br * 0.85f * pad_gain;
                } else {
                    br = breath(v, v->t);
                    tgt = br * v->peak * pad_gain * v->hf;
                }
                /* the timbre: the breath, and the family's own motion (STABLE: the breath alone); the Rhodes blooms with it (index in turns) */
                const float mv = fm_clampf(1.0f + 1.4f * PFAM[PAD_FAM[pad_snd()]].depth * v->role * (2.0f * v->sp - 1.0f) + pad_cl, 0.0f, 2.0f),
                            ts = br * (0.15f + 0.85f * mv);
                ub = 0.15f + 0.85f * mv;
                idx = (0.04f + 0.1f * bright * 0.01f + 0.1f * ts) * (1.0f + 0.4f * arcm);
                if (saw) {                       /* the saw sounds' filter: a resonant low-pass that opens with the breath or the stab and closes after it, a Prophet's
                                                  * sweep (two poles resonant, two flat: 24 dB); its states are the formants' (a saw sound has none) */
                    const float fcv = 300.0f * PAD_SOUND[pad_snd()].fc * fm_exp2f(3.3f * ts + 0.02f * bright + 1.5f * pad_filt + 0.5f * arcm);
                    svf_coefs(v->c1, fcv, 0.5f);
                    svf_coefs(v->c2, fcv * 1.3f, 1.0f);
                }
            }
            amp += (tgt - amp) * ar;
            switch (v->voices) {
            case PO_RHODES: {                    /* FM, the modulator at the carrier's pitch: a Rhodes */
                float m = sine(p0) * idx;
                x = (sine(p0 + m + 1.0f) + 0.12f * sine(2.0f * p0)) * 1.2f;   /* one carrier: no beating */
                break;
            }
            case PO_STRINGS:                     /* four saws, detuned (Detune, and a pair inside it) */
                x = 0.36f * (blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[1]) + blep_saw(p2, v->inc[2]) + blep_saw(p3, v->inc[3]));
                break;
            case PO_GLASS: {                     /* FM at 3.5: a bell, glassy, brighter as it swells */
                float m = sine(p1) * (0.25f + 4.0f * idx);
                x = (sine_any(p0 + m) + 0.25f * sine(2.0f * p0)) * 1.1f;
                break;
            }
            case PO_ORGAN:                       /* drawbars: 8', 4', 2 2/3', 2' */
                x = (0.62f * sine(p0) + 0.38f * sine(2.0f * p0) + ub * (0.26f * sine(3.0f * p0) + 0.16f * sine(4.0f * p0)) +
                     0.2f * sine(p1)) * 1.05f;
                break;
            case PO_WARM:                        /* two triangles, detuned, and a sine: soft and round */
                x = ((p0 < 0.5f ? 4.0f * p0 - 1.0f : 3.0f - 4.0f * p0) + (p1 < 0.5f ? 4.0f * p1 - 1.0f : 3.0f - 4.0f * p1)) *
                    0.7f + 0.5f * sine(p0);
                break;
            case PO_SUPER: {                     /* four saws detuned and one an octave up: a supersaw */
                float po = 2.0f * p0;
                po -= (float)(int)po;
                x = 0.3f * (blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[1]) + blep_saw(p2, v->inc[2]) + blep_saw(p3, v->inc[3])) +
                    0.3f * blep_saw(po, 2.0f * v->inc[0]);
                break;
            }
            case PO_PWM: {                       /* a saw less another, detuned: a pulse whose width drifts */
                float q = p1 + 0.5f;
                if (q >= 1.0f)
                    q -= 1.0f;
                x = 0.55f * (blep_saw(p0, v->inc[0]) - blep_saw(q, v->inc[1])) + 0.3f * sine(p0);
                break;
            }
            case PO_HOLLOW:                      /* odd harmonics: hollow, as a clarinet */
                x = (sine(p0) + 0.33f * sine(3.0f * p0) + ub * (0.2f * sine(5.0f * p0) + 0.14f * sine(7.0f * p0))) * 1.15f;
                break;
            case PO_SINE:                        /* a sine and a little of its octave */
                x = (sine(p0) + 0.18f * ub * sine(2.0f * p0)) * 1.3f;
                break;
            default:                             /* Voices: through two formants */
                x = (p0 < 0.5f ? 4.0f * p0 - 1.0f : 3.0f - 4.0f * p0) * 1.4f + 0.45f * blep_saw(p0, v->inc[0]) + 0.6f * sine(p0);
                v3 = x - s1;                     /* the first formant: TPT SVF (Zavalishin), bp and lp */
                v1 = v->c1[0] * s0 + v->c1[1] * v3;
                v2 = s1 + v->c1[1] * s0 + v->c1[2] * v3;
                s0 = 2.0f * v1 - s0;
                s1 = 2.0f * v2 - s1;
                b1 = v1 * v->c1[3];
                l1 = v2;
                v3 = x - s3;                     /* the second */
                v1 = v->c2[0] * s2 + v->c2[1] * v3;
                v2 = s3 + v->c2[1] * s2 + v->c2[2] * v3;
                s2 = 2.0f * v1 - s2;
                s3 = 2.0f * v2 - s3;
                b2 = v1 * v->c2[3];
                x = b1 + 0.5f * b2 + 0.45f * l1;
                break;
            }
            if (saw) {                           /* the sub, an octave down; then the sweep: resonant pair, flat pair */
                x += 0.15f * sine(ps);
                v3 = x - s1;
                v1 = v->c1[0] * s0 + v->c1[1] * v3;
                v2 = s1 + v->c1[1] * s0 + v->c1[2] * v3;
                s0 = 2.0f * v1 - s0;
                s1 = 2.0f * v2 - s1;
                v3 = v2 - s3;
                v1 = v->c2[0] * s2 + v->c2[1] * v3;
                v2 = s3 + v->c2[1] * s2 + v->c2[2] * v3;
                s2 = 2.0f * v1 - s2;
                s3 = 2.0f * v2 - s3;
                x = v2 * 1.1f;
                p2 += v->inc[2];
                if (p2 >= 1.0f)
                    p2 -= 1.0f;
                p3 += v->inc[3];
                if (p3 >= 1.0f)
                    p3 -= 1.0f;
                ps += 0.5f * v->inc[0];
                if (ps >= 1.0f)
                    ps -= 1.0f;
            }
            p0 += v->inc[0];
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            p1 += v->voices == PO_GLASS ? v->inc[0] * 3.5f : v->inc[1];
            if (p1 >= 1.0f)
                p1 -= (float)(int)p1;
            x *= amp;
            padl[j] += x * gl;                   /* to the pad's bus: smoothed below */
            padr[j] += x * gr;
        }
        v->ic[0] = fm_flush(s0);
        v->ic[1] = fm_flush(s1);
        v->ic[2] = fm_flush(s2);
        v->ic[3] = fm_flush(s3);
        v->amp = amp;
        v->ph[0] = p0;
        v->ph[1] = p1;
        v->ph[2] = p2;
        v->ph[3] = p3;
        v->sub = ps;
        en_pad_note[i] = (uint8_t)v->note;
        en_pad_amp[i] = amp;
        lvl = fm_maxf(lvl, amp);
    }
    en_pad_level = lvl;
    while (nb--)
        stab_env *= stab_k;
    stab_env = fm_flush(stab_env);
    pad_bus(n);
    pad_chorus(n);
}

