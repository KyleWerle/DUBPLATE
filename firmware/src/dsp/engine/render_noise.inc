/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* the vinyl (the VINYL key; its settings en_fxs VN_*): a few pops a second to forty, each a click that rings
 * a moment (a 2.8 kHz resonator, about a millisecond), most small and now and then a loud one, the loud ones
 * with a duller thump (a 700 Hz one); under them the faintest surface hiss (pink). Left and right pop apart. */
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
    if (!(++z->cnt & 3u)) {                     /* the chances, every fourth sample at four times the odds (the same ticks and dust a second; a tick lasts
                                                 * 11 to 66 samples, so nothing is lost at that grain): two scrambles and their conversions a sample less */
        h = (z->rng ^ z->rng >> 15) * 2246822519u;
        if ((float)(h >> 8) * (1.0f / 16777216.0f) < 4.0f * vn_pop) {   /* a tick: a burst of noise that dies in a fraction of a millisecond or two */
            float a;
            h = (h ^ h >> 13) * 3266489917u;    /* another scramble: its size, not the number that chose it */
            a = (float)(h >> 8) * (1.0f / 16777216.0f);          /* 0 .. 1 */
            z->crack = (0.1f + 0.5f * a * a) * vn_amp;           /* most small, now and then a bigger one, never far over the rest */
            z->r1 = 0.90f + 0.075f * a;         /* its decay: 0.25 ms (small) to 1.5 ms (big) */
            if (a > 0.85f)
                z->y2 += 0.12f * vn_amp * (a - 0.85f) * 6.0f;    /* a big one brings a soft dull thud with it */
        } else {
            h = (h ^ h >> 13) * 3266489917u;
            if ((float)(h >> 8) * (1.0f / 16777216.0f) < 20.0f * vn_pop)   /* and the fine dust between: five times as many, very small */
                z->r2 = 0.09f * vn_amp;
        }
    }
    z->pp += 0.55f * (w - z->pp);               /* a tick's body: noise with its top rolled off (about 5 kHz): full-band white clicks are piercing */
    d = z->pp * 0.9f;
    o = d * (z->crack + z->r2) + z->y2 + pk;
    z->crack *= z->r1;
    z->r2 *= 0.80f;
    z->y2 *= 0.9965f;
    z->pw = w;
    return o;
}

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

