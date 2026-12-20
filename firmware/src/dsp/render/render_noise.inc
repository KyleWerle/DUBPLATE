/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* the vinyl (the VINYL key; its settings en_fxs VN_*): pops as a record's surface has them (noise.inc VN_*), each a burst of noise
 * with its top rolled off that falls away over its 2 to 7 ms, most quiet and now and then a loud one with a duller thump; between them
 * the finest dust, under the quietest pop, and the faintest surface hiss (pink). Left and right pop apart. */
static inline uint32_t nz_mix(uint32_t h) { return (h ^ h >> 13) * 3266489917u; }
#define NZ_U(h) ((float)((h) >> 8) * (1.0f / 16777216.0f))   /* 0 .. 1 */
#define VN_DUST (VN_REF * 0.0158f)              /* the dust: 36 dB under the loudest pop, under the quietest */
static inline float vn_q(const float *t, float u)   /* a table of 17 quantiles read at u (0 .. 1) */
{
    const float x = u * 16.0f;
    const int i = x >= 15.0f ? 15 : (int)x;
    return t[i] + (t[i + 1] - t[i]) * (x - (float)i);
}
#ifdef EN_HOST
static float *vn_log;                           /* en_vinyl_run's list of pops: time (s), peak (dB under the loudest), length (ms) */
static int vn_logn, vn_logmax;
#endif
static void vn_pop_new(nz_t *z, uint32_t h)     /* a pop: its peak, its length, its thud, and the mood after it */
{
    float u, ud, a;
    h = nz_mix(h);
    u = NZ_U(h);                                /* the peak's draw */
    h = nz_mix(h + 0x9E3779B9u);
    ud = u;
    if (NZ_U(h) >= VN_CORR) {                   /* the length's: the peak's, or now and then its own */
        h = nz_mix(h + 0x9E3779B9u);
        ud = NZ_U(h);
    }
    h = nz_mix(h + 0x9E3779B9u);
    z->burst = z->burst ? NZ_U(h) < VN_STAY_B : NZ_U(h) >= VN_STAY_C;
    a = VN_REF * vn_amp * fm_db2lin(vn_q(VN_PK_DB, u));
    z->crack = a;
    z->r1 = fm_expf(-VN_FALL * 2000.0f / (vn_q(VN_MS, ud) * EN_SR));   /* (a step every two samples) */
    if (u > 0.85f)
        z->y2 += 0.72f * vn_amp * (u - 0.85f);   /* the loudest bring a soft dull thud */
#ifdef EN_HOST
    if (vn_logn < vn_logmax) {                  /* (en_vinyl_run: the pop's time, peak and length) */
        vn_log[3 * vn_logn] = (float)z->cnt * (2.0f / EN_SR);
        vn_log[3 * vn_logn + 1] = vn_q(VN_PK_DB, u);
        vn_log[3 * vn_logn++ + 2] = vn_q(VN_MS, ud);
    }
#endif
}
static inline float nz_sample(nz_t *z, int unused)
{
    float w, pk = 0.0f, o, d;
    uint32_t h;
    (void)unused;
    z->rng = z->rng * 1664525u + 1013904223u;    /* one step a sample: the noise from it, the chances from a scramble of it */
    w = (float)(int32_t)z->rng * (1.0f / 2147483648.0f);
    if (vn_hiss > 0.0f) {                       /* the hiss: pink (Paul Kellet's economy filter), only if it is wanted */
        z->b0 = 0.99765f * z->b0 + w * 0.0990460f;
        z->b1 = 0.96300f * z->b1 + w * 0.2965164f;
        z->b2 = 0.57000f * z->b2 + w * 1.0526913f;
        pk = (z->b0 + z->b1 + z->b2 + w * 0.1848f) * 0.22f * vn_hiss;
    }
    if (!(++z->cnt & 3u)) {                     /* the chances, every fourth step at four times the odds (the same pops and dust a second; a pop lasts
                                                 * 88 to 300 samples, so nothing is lost at that grain): two scrambles and their conversions a step less */
        h = (z->rng ^ z->rng >> 15) * 2246822519u;
        if (NZ_U(h) < (z->burst ? vn_pb : vn_pc)) {   /* a pop, at its mood's rate */
            vn_pop_new(z, h);
        } else {
            h = nz_mix(h);
            if (NZ_U(h) < 20.0f * vn_pop)       /* and the fine dust between: five times as many */
                z->r2 = VN_DUST * vn_amp;
        }
    }
    z->pp += 0.55f * (w - z->pp);               /* a pop's body: noise with its top rolled off (about 5 kHz): full-band white clicks are piercing */
    d = z->pp * 0.9f;
    o = d * (z->crack + z->r2) + z->y2 + pk;
    z->crack *= z->r1;
    z->r2 *= 0.80f;
    z->y2 *= 0.9965f;
    z->pw = w;
    return o;
}

#ifdef EN_HOST
int en_vinyl_run(int crackle, float *out, int n, float *list, int listmax)   /* one side's pops at a Crackle (0..100), level 1, no hiss, as render_noise
                                                * holds them (n even); each pop's time, peak and length into list, three floats a pop: how many */
{
    const float pop = vn_pop, pb = vn_pb, pc = vn_pc, amp = vn_amp, hiss = vn_hiss;
    static nz_t z = {.rng = 0x1234567u};      /* (on from the last call: a long run in pieces) */
    int j;
    vn_rate(fm_exp2f((float)crackle * 0.07f));
    vn_hiss = 0.0f;
    vn_log = list, vn_logn = 0, vn_logmax = listmax;
    for (j = 0; j < n; j++)
        out[j] = j & 1 ? out[j - 1] : nz_sample(&z, 0);
    vn_pop = pop, vn_pb = pb, vn_pc = pc, vn_amp = amp, vn_hiss = hiss, vn_logmax = 0;
    return vn_logn;
}
#endif
static float nzl[BLK], nzr[BLK];
static float nz_hl, nz_hr;                       /* the pair held across two samples */
static uint32_t nz_ph;
static void render_noise(uint32_t n)            /* into its own buffer: the pump ducks it on its own */
{
    uint32_t j;
    const float g = vin_m * vn_g, k = nz_lp_k;   /* the vinyl key fades it in; its settings are en_fxs's */
    if (g <= 0.0f || !en_playing || shed3) {     /* (shed level 3: the vinyl's noise is off) */
        for (j = 0; j < n; j++)
            nzl[j] = nzr[j] = 0.0f;
        return;
    }
    for (j = 0; j < n; j++) {
        const float tg = TG(TR_PAD, j) * g;
        if (!(nz_ph++ & 1u)) {                  /* a new pair every other sample, held for the next (0.14.4: the noise was 10 % of the first core in every
                                                 * genre with the vinyl latched): the hiss is pink and the ticks' bodies roll off at 5 kHz, and the hold's
                                                 * own roll-off (-4 dB at 11 kHz) sits under the Tone low-pass */
            nz_hl = nz_sample(&nz[0], nz_color);
            nz_hr = nz_sample(&nz[1], nz_color);
        }
        nz[0].lp += k * (nz_hl - nz[0].lp);     /* Tone: a low-pass, 300 Hz .. 19 kHz */
        nz[1].lp += k * (nz_hr - nz[1].lp);
        nzl[j] = nz[0].lp * tg;
        nzr[j] = nz[1].lp * tg;
    }
    nz[0].lp = fm_flush(nz[0].lp);
    nz[1].lp = fm_flush(nz[1].lp);
    nz[0].br = fm_flush(nz[0].br);
    nz[1].br = fm_flush(nz[1].br);
}

