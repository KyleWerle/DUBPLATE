/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* a hat (hat_fire set it up): the metal and the noise (in grains for a shaker), high-passed (Chamberlin SVF) and low-passed, through the
 * first fall and the tail; little echo */
static void render_hat(drum_t *v, hatv_t *h, uint32_t n, float g, float pl, float pr)
{
    uint32_t j;
    int k;
    float x1 = h->x1, x2 = h->x2, lp = h->lp, a1 = h->a1, a2 = h->a2, att = h->att, ge = h->ge;
    if (!v->on)
        return;
    for (j = 0; j < n; j++) {
        float in = 0.0f, nz, hp, x;
        if (h->mg != 0.0f) {
            for (k = 0; k < 4; k++) {
                v->mph[k] += hat_inc[k];
                if (v->mph[k] >= 1.0f)
                    v->mph[k] -= 1.0f;
                in += v->mph[k] < 0.5f ? 0.25f : -0.25f;
            }
            in *= h->mg;
        }
        noise = noise * 1664525u + 1013904223u;
        nz = (float)(int32_t)noise * (1.0f / 2147483648.0f);
        if (h->gthr) {
            if ((noise >> 20) < h->gthr)
                ge = 1.0f;
            nz *= ge;
            ge *= h->gc;
        }
        in += h->ng * nz;
        hp = in - x2 - h->q * x1;
        x1 += h->f * hp;
        x2 += h->f * x1;
        lp += h->lk * (hp - lp);
        x = lp * (a1 + a2) * att * g * TG(TR_HATS, j);
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        rsend[j] += x * 0.2f;
        esend[j] += x * 0.08f;
        a1 *= h->c1;
        a2 *= h->c2;
        att += (1.0f - att) * h->ac;
    }
    h->x1 = fm_flush(x1);
    h->x2 = fm_flush(x2);
    h->lp = fm_flush(lp);
    h->a1 = fm_flush(a1);
    h->a2 = fm_flush(a2);
    h->att = att;
    h->ge = fm_flush(ge);
    v->on = a1 + a2 > 0.0005f;
}

/* the clap (clap_fire set it up): noise through a band-pass and the wires' low-pass, its bursts where clap_fire put them, the last with the
 * tail, and the thump while it sounds */
static void render_clap(drum_t *v, uint32_t n, float g)
{
    uint32_t j;
    float s1 = cv.s1, s2 = cv.s2, wl = cv.wl, amp = cv.amp, tph = cv.tph, tg = cv.tg;
    int32_t t = cv.t;
    const float gg = g * cv.g, rs = cv.rs + spl_send;   /* (SPLASH: the reverb send pushed) */
    if (!v->on)
        return;
    for (j = 0; j < n; j++) {
        float in, bp, x;
        if (cv.k < cv.nb && t == cv.at[cv.k]) {  /* the next burst */
            amp = 1.0f;
            cv.k++;
        }
        noise = noise * 1664525u + 1013904223u;
        in = (float)(int32_t)noise * (1.0f / 2147483648.0f);
        bp = in - s2 - cv.nq * s1;              /* Chamberlin SVF: the band-pass is s1 */
        s1 += cv.nf * bp;
        s2 += cv.nf * s1;
        wl += SNARE_WIRE_LP * (s1 - wl);
        x = wl * 1.6f * amp;
        if (tg > 0.0005f) {
            x += tg * sine(tph);
            tph += cv.tinc;
            if (tph >= 1.0f)
                tph -= 1.0f;
            tg *= cv.tdc;
        }
        x *= gg * TG(TR_SNARE, j);
        mixl[j] += x * 0.95f;
        mixr[j] += x;
        rsend[j] += x * rs;
        esend[j] += x * cv.es;
        amp *= cv.k < cv.nb ? cv.bc : cv.tc;
        t++;
    }
    cv.s1 = fm_flush(s1);
    cv.s2 = fm_flush(s2);
    cv.wl = fm_flush(wl);
    cv.amp = amp;
    cv.t = t;
    cv.tph = tph;
    cv.tg = tg;
    v->on = cv.k < cv.nb || amp + tg > 0.0005f;
}

/* the snare (snare_fire set it up): the body's two tones falling a little in pitch, the metal on the first, the impact, the wires in two
 * stages. Each part its own envelope; the metal is skipped once it has died. */
static void render_snare(drum_t *v, uint32_t n, float g)
{
    uint32_t j;
    float s1 = sv.s1, s2 = sv.s2, ph = sv.ph, ph2 = sv.ph2, pe = sv.pe, bg = sv.bg, mph = sv.mph, mg = sv.mg, ig = sv.ig, il = sv.il;
    float n1g = sv.n1g, n2g = sv.n2g, att = sv.att, wl = sv.wl;
    const float gg = g * sv.g, rs = sv.rs + spl_send;   /* (SPLASH: the reverb send pushed) */
    if (!v->on)
        return;
    for (j = 0; j < n; j++) {
        float in, bp, b, x;
        const float pf = 1.0f + pe;
        noise = noise * 1664525u + 1013904223u;
        in = (float)(int32_t)noise * (1.0f / 2147483648.0f);
        bp = in - s2 - sv.nq * s1;
        s1 += sv.nf * bp;
        s2 += sv.nf * s1;
        il += sv.icut * (in - il);
        wl += SNARE_WIRE_LP * (s1 - wl);
        if (mg > 0.0005f) {
            b = sine_any(ph + mg * sine(mph));
            mph += sv.minc;
            if (mph >= 1.0f)
                mph -= 1.0f;
            mg *= sv.mc;
        } else {
            b = sine(ph);
        }
        b = (b + sv.r2 * sine(ph2)) * bg;
        x = (b + (in - il) * ig + wl * (n1g + n2g)) * att * gg * TG(TR_SNARE, j);
        ph += sv.inc * pf;
        ph2 += sv.inc2 * pf;
        if (ph >= 1.0f)
            ph -= 1.0f;
        if (ph2 >= 1.0f)
            ph2 -= 1.0f;
        mixl[j] += x;
        mixr[j] += x * 0.95f;
        rsend[j] += x * rs;
        esend[j] += x * sv.es;
        pe *= sv.pc;
        bg *= sv.bc;
        ig *= sv.ic;
        n1g *= sv.n1c;
        n2g *= sv.n2c;
        att += (1.0f - att) * 0.5f;
    }
    sv.s1 = fm_flush(s1);
    sv.s2 = fm_flush(s2);
    sv.il = fm_flush(il);
    sv.wl = fm_flush(wl);
    sv.ph = ph;
    sv.ph2 = ph2;
    sv.pe = pe;
    sv.bg = bg;
    sv.mph = mph;
    sv.mg = mg;
    sv.ig = ig;
    sv.n1g = n1g;
    sv.n2g = n2g;
    sv.att = att;
    v->on = bg + ig + n1g + n2g > 0.0005f;
}

/* the perc: its FM voice falling into its note, the index toward its share that stays, and the noise burst while it lasts */
static void render_perc(drum_t *v, uint32_t n, float g)
{
    uint32_t j;
    float ph = v->ph, ph2 = v->ph2, amp = v->amp, att = v->att, pe = pv.pe, ie = pv.ie, ng = pv.ng, s1 = pv.s1, s2 = pv.s2;
    const float inc = v->inc, rat = v->inc2, gg = g * pv.g, pp = 0.01f * (float)AUX_PAN[sty(PS_TOP)].perc;
    const float pl = pp != 0.0f ? 0.9f * (1.0f - pp) : 0.8f, pr = pp != 0.0f ? 0.9f * (1.0f + pp) : 1.0f;   /* (0.8 and 1.0: a little right) */
    if (!v->on)
        return;
    for (j = 0; j < n; j++) {
        const float fi = inc * (1.0f + pe);
        float x = sine(ph + sine(ph2) * (pv.is + ie) + 4.0f);
        if (ng > 0.0005f) {                     /* the noise burst: band-passed white noise */
            float in, bp;
            noise = noise * 1664525u + 1013904223u;
            in = (float)(int32_t)noise * (1.0f / 2147483648.0f);
            bp = in - s2 - pv.nq * s1;
            s1 += pv.nf * bp;
            s2 += pv.nf * s1;
            x += s1 * ng;
            ng *= pv.nc;
        }
        x *= amp * att * gg * TG(TR_PERC, j);
        ph += fi;
        ph2 += fi * rat;
        if (ph >= 1.0f)
            ph -= 1.0f;
        if (ph2 >= 1.0f)
            ph2 -= 1.0f;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        rsend[j] += x * pv.rs;
        esend[j] += x * pv.es;
        amp *= v->adec;
        pe *= pv.pc;
        ie *= pv.ic;
        att += (1.0f - att) * 0.3f;
    }
    v->ph = ph;
    v->ph2 = ph2;
    v->amp = amp;
    v->att = att;
    pv.pe = pe;
    pv.ie = ie;
    pv.ng = ng;
    pv.s1 = fm_flush(s1);
    pv.s2 = fm_flush(s2);
    v->on = amp > 0.0005f;
    pv.ring = v->on ? amp : 0.0f;
}

static void render_kick(uint32_t n, float g)   /* the hit kick_fire set up (kv): each part skipped once it has died away */
{
    drum_t *v = &drum[L_KICK];
    uint32_t j;
    kick_since += (float)n;
    if (!v->on)
        return;
    float ph = kv.ph, ea = kv.ea, eb = kv.eb, amp = kv.amp, att = kv.att, ig = kv.ig, lp = kv.lp, mg = kv.mg, pm = kv.pm, fg = kv.fg, pf = kv.pf, dg = kv.dg;
    float r1 = kv.r1, r2 = kv.r2, rl1 = kv.rl1, rl2 = kv.rl2, rp = kv.rp;
    const float inc = kv.inc, gk = g * lane_g[L_KICK] * kv.g;
    for (j = 0; j < n; j++) {
        float x, s, fmo = 0.0f, nz;
        noise = noise * 1664525u + 1013904223u;
        nz = (float)(int32_t)noise * (1.0f / 2147483648.0f);
        if (fg > 0.0005f) {                      /* the FM: its depth falls away in the first milliseconds */
            fmo = fg * sine(pf);
            pf += inc * kv.frat;
            if (pf >= 1.0f)
                pf -= 1.0f;
            fg *= kv.cf;
        }
        s = sine_any(ph + fmo);
        const float d = kv.dfl + (1.0f - kv.dfl) * dg;   /* the dirt: driven at the hit, clean after */
        if (d > 0.01f)
            s += d * (fm_tanhf(s * kv.dk) * kv.dn - s);
        x = s * kv.lvl * amp * att;
        lp += kv.ilp * (nz - lp);                /* the impact: low-passed noise, woody when dark, papery when open */
        x += ig * KICK_IMP_GAIN * lp;
        ig *= kv.ci;
        if (mg > 0.0005f) {                      /* the membrane */
            x += mg * sine(pm);
            pm += kv.minc;
            if (pm >= 1.0f)
                pm -= 1.0f;
            mg *= kv.cm;
        }
        if (r1 > 0.0f) {                         /* the weight: low noise and the note, swelling after the hit and dying */
            rl1 += 0.012f * (nz - rl1);          /* soon, as a small room's low end */
            rl2 += 0.012f * (rl1 - rl2);
            x += (r1 - r2) * (1.5f * rl2 + 0.25f * sine(rp));
            rp += kv.rinc;
            if (rp >= 1.0f)
                rp -= 1.0f;
            r1 *= 0.99965f;                      /* ~0.15 s */
            r2 *= 0.9985f;                       /* ~35 ms */
        }
        x = fm_tanhf(x) * gk * TG(TR_KICK, j);
        mixl[j] += x;
        mixr[j] += x;
        ph += inc * (1.0f + ea + eb);            /* the pitch: two falls to the note */
        if (ph >= 1.0f)
            ph -= 1.0f;
        ea *= kv.ca;
        eb *= kv.cb;
        amp *= kv.adec;
        att += (1.0f - att) * 0.25f;
        dg *= kv.cd;
    }
    kv.ph = ph;
    kv.ea = ea;
    kv.eb = eb;
    kv.amp = amp;
    kv.att = att;
    kv.ig = fm_flush(ig);
    kv.lp = fm_flush(lp);
    kv.mg = fm_flush(mg);
    kv.pm = pm;
    kv.fg = fm_flush(fg);
    kv.pf = pf;
    kv.dg = fm_flush(dg);
    kv.r1 = r1 > 0.0005f ? r1 : 0.0f;
    kv.r2 = r2;
    kv.rl1 = fm_flush(rl1);
    kv.rl2 = fm_flush(rl2);
    kv.rp = rp;
    v->on = amp > 0.0005f || r1 - r2 > 0.002f;
}

static void render_drums(uint32_t n)
{
    const float g = pulse_vol * 1.1f;
    const dk_pan_t *pan = &AUX_PAN[sty(PS_TOP)];
    render_kick(n, g);
    render_snare(&drum[L_SNARE], n, g * 0.38f * lane_g[L_SNARE]);
    render_clap(&drum[L_CLAP], n, g * 0.42f * lane_g[L_CLAP]);
    if (pan->hat) {                             /* the hats' place, the closed and the open hat together */
        const float hp = 0.01f * (float)pan->hat;
        render_hat(&drum[L_HAT], &hv[0], n, g * 0.22f * lane_g[L_HAT], 0.875f * (1.0f - hp), 0.875f * (1.0f + hp));
        render_hat(&drum[L_OHAT], &hv[1], n, g * 0.18f * lane_g[L_OHAT], 0.875f * (1.0f - hp), 0.875f * (1.0f + hp));
    } else {
        render_hat(&drum[L_HAT], &hv[0], n, g * 0.22f * lane_g[L_HAT], 0.75f, 1.0f);    /* a little right */
        render_hat(&drum[L_OHAT], &hv[1], n, g * 0.18f * lane_g[L_OHAT], 1.0f, 0.75f);  /* a little left */
    }
    render_perc(&drum[L_PERC], n, g * PERC_LEVEL * lane_g[L_PERC]);
    render_sig_drums(n);
}

_Static_assert(BLK == BLK_FM, "the DX voices' buffers are a chunk long");
_Static_assert(BLK <= RV_MAX && RV_MAX <= 256, "a chunk is at most the predelay line's extra length");
