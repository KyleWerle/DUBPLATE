/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* the DX voices (the pluck's sounds from CM_NPLAIN): a stage of the chunk's job, with the pad's, into their own buffers */
static void render_fm(uint32_t n)
{
    const int on = CM_DX(par[P_CM_SND]) && cm_vol > 0.0f;
    const int cur = on && fm_cur >= 0 ? fm_cur : 0;   /* (the voice that is loaded: an empty user slot plays the first built-in one, at its own gain) */
    const float g = cm_vol * 0.5f * FM_OUT * FM_GAIN[cur], ring = cm_rings(par[P_CM_SND]);
    const float rs = 0.35f * (ring ? CM_RING_RS : 1.0f), es = 0.5f * (ring ? CM_RING_ES : 1.0f);
    uint32_t j;
    float lvl = 0.0f;
    if (!on) {
        for (j = 0; j < n; j++)
            fm_ol[j] = fm_or[j] = fm_rs[j] = fm_es[j] = 0.0f;
        fm_ctr += n;
        return;
    }
    for (j = 0; j < n; j++) {
        const uint32_t q = (fm_ctr - FM_D + j) & (FM_R - 1);   /* (rendered a chunk ago, by the other core) */
        const float gt = g * TG(TR_CM, j), yl = fm_fifo[0][q] * gt, yr = fm_fifo[1][q] * gt, y = 0.5f * (yl + yr);
        fm_ol[j] = yl;
        fm_or[j] = yr;
        fm_rs[j] = y * rs;
        fm_es[j] = y * es;
        lvl = fm_maxf(lvl, y < 0.0f ? -y : y);
    }
    en_cm_level = fm_minf(lvl * 4.0f, 1.0f);
    fm_ctr += n;
}

#include "../voices/string.inc"
#include "../voices/felt.inc"
#include "../voices/steady.inc"

static void render_cm(uint32_t n)
{
    const int sn = par[P_CM_SND] < 0 ? 0 : par[P_CM_SND] >= CM_NPLAIN ? CM_NPLAIN - 1 : par[P_CM_SND];
    const cm_snd_t *S = &CM_SOUND[sn];
    const float g = cm_vol * 0.5f * S->g, ring = cm_rings(sn);
    const float rs = 0.35f * (ring ? CM_RING_RS : 1.0f), es = 0.5f * (ring ? CM_RING_ES : 1.0f);
    float lvl = 0.0f;
    int v;
    uint32_t j;
    cm_midi_step((int32_t)n);                   /* the notes out on MIDI: their note-offs when due */
    const int snd = par[P_CM_SND] < 0 ? 0 : par[P_CM_SND] >= EN_NCMSND ? EN_NCMSND - 1 : par[P_CM_SND];
    if (snd == CM_FELT) {                       /* FOG PIANO (voices/felt.inc) */
        cm[0].env = cm[1].env = st[0].env = st[1].env = 0.0f;
        if (cm_vol <= 0.0f)
            fl[0].e2 = fl[1].e2 = 0.0f;
        en_cm_level = fm_maxf(fl_render(0, n, cm_vol * 0.5f * FL_G, 0.35f, 0.5f), fl_render(1, n, cm_vol * 0.5f * FL_G, 0.35f, 0.5f));
        return;
    }
    fl[0].e2 = fl[1].e2 = 0.0f;
    if (st_of(snd)) {                           /* a string (voices/string.inc) */
        const int sring = cm_rings(snd);
        const float srs = 0.35f * (sring ? CM_RING_RS : 1.0f), ses = 0.5f * (sring ? CM_RING_ES : 1.0f);
        cm[0].env = cm[1].env = 0.0f;
        if (cm_vol <= 0.0f)
            st[0].env = st[1].env = 0.0f;
        en_cm_level = fm_maxf(st_render(0, n, cm_vol * 0.5f, srs, ses), st_render(1, n, cm_vol * 0.5f, srs, ses));
        return;
    }
    st[0].env = st[1].env = 0.0f;
    if (par[P_CM_SND] >= CM_NPLAIN) {              /* a DX voice: render_fm */
        cm[0].env = cm[1].env = 0.0f;
        return;
    }
    if (g <= 0.0f) {
        cm[0].env = cm[1].env = 0.0f;
        en_cm_level = 0.0f;
        return;
    }
    for (v = 0; v < 2; v++) {
        const float pl = 1.0f - cm[v].pan, pr = 1.0f + cm[v].pan;
        if (cm[v].env < 0.0008f)
            continue;
        for (j = 0; j < n; j++) {   /* the base index fades with the note (a struck sound's tail is not left bright); a rising one's holds */
            const float e = cm[v].env, idx = (S->i0 * (S->rise ? 1.0f : e) + S->i1 * (S->rise ? 1.0f - e : cm[v].ie)) * cm[v].ib,
                        y = sine_any(cm[v].ph + idx * sine(cm[v].ps)) * e * fm_minf((float)cm[v].age * (1.0f / 96.0f), 1.0f) * cm[v].vel * g *
                            TG(TR_CM, j),
                        inc = cm[v].inc * (1.0f + cm[v].pd);
            mixl[j] += y * pl;
            mixr[j] += y * pr;
            rsend[j] += y * rs;
            esend[j] += y * es;
            cm[v].ph += inc;
            if (cm[v].ph >= 1.0f)
                cm[v].ph -= 1.0f;
            cm[v].pd *= cm[v].pk;
            cm[v].ps += inc * S->fr;
            if (cm[v].ps >= 1.0f)
                cm[v].ps -= (float)(int)cm[v].ps;
            cm[v].env *= cm[v].dm;
            cm[v].ie *= cm[v].di;
            cm[v].age++;
            lvl = fm_maxf(lvl, e * cm[v].vel);
        }
        cm[v].env = fm_flush(cm[v].env);
        cm[v].ie = fm_flush(cm[v].ie);
        cm[v].pd = fm_flush(cm[v].pd);
    }
    en_cm_level = lvl;
}

static void render_arp(uint32_t n)
{
    const cm_snd_t *S = arp_snd > CM_NPLAIN ? &ARP_X[arp_snd - CM_NPLAIN - 1] : &CM_SOUND[arp_snd > 0 ? arp_snd - 1 : 0];
    const float lv = (float)arp_lvl * 0.01f, g = lv * lv * 2.0f * S->g;   /* (1.0.5: x4, the arp's own voice sat about 12 dB under the line voice it replaces) */
    int v;
    uint32_t j;
    if (!arp_snd || g <= 0.0f) {
        arpv[0].env = arpv[1].env = arpv[2].env = 0.0f;
        return;
    }
    for (v = 0; v < 3; v++) {
        const float pl = v == 0 ? 0.25f : v == 1 ? 0.5f : 0.75f, pr = 1.0f - pl;
        if (arpv[v].env < 0.0008f)
            continue;
        for (j = 0; j < n; j++) {
            const float e = arpv[v].env, idx = S->i0 + S->i1 * (S->rise ? 1.0f - e : e),
                        y0 = sine_any(arpv[v].ph + idx * sine(arpv[v].ps)) * e * fm_minf((float)arpv[v].age * (1.0f / 96.0f), 1.0f) * arpv[v].vel * g *
                             TG(TR_CM, j);
            float y;
            arpv[v].lp += (y0 - arpv[v].lp) * arp_lpk;
            y = arpv[v].lp;
            mixl[j] += y * pl * 2.0f;
            mixr[j] += y * pr * 2.0f;
            rsend[j] += y * 0.35f;
            esend[j] += y * 0.5f;
            arpv[v].ph += arpv[v].inc;
            if (arpv[v].ph >= 1.0f)
                arpv[v].ph -= 1.0f;
            arpv[v].ps += arpv[v].inc * S->fr;
            if (arpv[v].ps >= 1.0f)
                arpv[v].ps -= (float)(int)arpv[v].ps;
            arpv[v].env *= arpv[v].dm;
            arpv[v].age++;
        }
        arpv[v].env = fm_flush(arpv[v].env);
    }
}

static void render_acid(uint32_t n)
{
    uint32_t j;
    const acid_snd_t *AS = &ACID_SOUND[(unsigned)par[P_AC_WAVE] < EN_NACID ? par[P_AC_WAVE] : 0];
    const int osc = AS->osc;
    const float g = acid_vol * 0.75f * AS->g, adrv = AS->drive, res = (float)par[P_AC_RES] * 0.01f * ax_res, envmod = (float)par[P_AC_ENV] * 0.06f,
                accamt = (float)par[P_AC_ACC] * 0.01f,
                base = (float)par[P_AC_CUT] * 0.066f, k1 = 1.45f - 1.38f * res,
                vel = 0.75f + 0.5f * accamt * acid.acc, glide = acid.sliding ? 0.0012f : 1.0f;
    float ph = acid.ph, inc = acid.inc, amp = acid.amp, lvl = 0.0f, ps = acid.ps, p3 = acid.p3, p4 = acid.p4, p5 = acid.p5, sratio = 1.0f, pw = 0.5f, lz = 1.0f;
    if (amp < 1e-5f && acid.amp_t <= 0.0f) {
        acid.amp = 0.0f;
        en_acid_level = 0.0f;
        for (j = 0; j < n; j++)
            acid_o[j] = 0.0f;
        return;
    }
    for (j = 0; j < n; j++) {
        float x, y;
        if (!(ac_ctl++ & 31u)) {                /* the cutoff: its knob, the envelope, an accent's push (every 32 samples, counted across chunks) */
            float oct = base + envmod * acid.env * (1.0f + accamt * acid.acc) + 1.2f * accamt * acid.acc * acid.env +
                        (par[P_DL_DEST] == 0 ? ax_wob * 2.5f * (float)par[P_DL_DEPTH] * 0.01f * drone_lfo.v : 0.0f);   /* the bass's wobble, as its cutoff takes it */
            float fc = fm_clampf(60.0f * fm_exp2f(oct), 50.0f, 14000.0f);
            svf_coefs(acid.c1, fc, k1);
            svf_coefs(acid.c2, fc * 1.15f, 1.2f);
            sratio = 1.6f + 2.6f * acid.env;    /* Sync: the slave's pitch, swept by the envelope */
            acid.lph += 32.0f * 0.35f / EN_SR;  /* PWM: its width, 0.35 Hz */
            if (acid.lph >= 1.0f)
                acid.lph -= 1.0f;
            pw = 0.5f + 0.38f * sine(acid.lph);
            lz = 1.0f + 7.0f * acid.env * acid.env;   /* Laser: its pitch, falling as the envelope does */
            acid.env *= acid.edec;
        }
        if (acid.gate_left > 0 && --acid.gate_left == 0)
            acid.amp_t = 0.0f;                  /* the gate closes */
        inc += (acid.inc_t - inc) * glide;      /* a slide: ~50 ms */
        switch (osc) {
        case AO_SQUARE: case AO_PWM: {          /* a square (or a pulse): a saw less itself, part a turn on */
            float p2 = ph + (osc == AO_PWM ? pw : 0.5f);
            if (p2 >= 1.0f)
                p2 -= 1.0f;
            x = 0.7f * (blep_saw(ph, inc) - blep_saw(p2, inc));
            break;
        }
        case AO_SYNC:                           /* a saw hard-synced to the note, swept up by the envelope */
            x = blep_saw(ps, inc * sratio);
            ps += inc * sratio;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            break;
        case AO_PLUCK:                          /* FM, the index falling with the envelope */
            x = sine_any(ph + (0.2f + 2.2f * acid.env) * sine(2.0f * ph)) * 1.2f;
            break;
        case AO_CHIP:                           /* a raw square, as an 8-bit game's */
            x = ph < 0.5f ? 0.75f : -0.75f;
            break;
        case AO_SUB:                            /* the saw and a square an octave down */
            x = blep_saw(ph, inc) + 0.7f * (ps < 0.5f ? 1.0f : -1.0f);
            ps += inc * 0.5f;
            if (ps >= 1.0f)
                ps -= 1.0f;
            break;
        case AO_TRANCE:                         /* three saws, -15, 0, +15 cents */
            x = 0.5f * (blep_saw(ph, inc) + blep_saw(ps, inc * 1.0087f) + blep_saw(p3, inc * 0.9913f));
            ps += inc * 1.0087f;
            p3 += inc * 0.9913f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            if (p3 >= 1.0f)
                p3 -= (float)(int)p3;
            break;
        case AO_BLEEP:
            x = sine(ph) * 1.3f;
            break;
        case AO_FIFTH:                          /* the saw and its fifth */
            x = 0.75f * (blep_saw(ph, inc) + 0.75f * blep_saw(ps, inc * 1.49831f));
            ps += inc * 1.49831f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            break;
        case AO_BELL:                           /* FM, the modulator at 3.5 */
            x = sine_any(ph + (0.15f + 1.8f * acid.env) * sine(ps)) * 1.2f;
            ps += inc * 3.5f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            break;
        case AO_ORGAN:
            x = (sine(ph) + 0.5f * sine(2.0f * ph) + 0.3f * sine(3.0f * ph) + 0.2f * sine(4.0f * ph)) * 0.95f;
            break;
        case AO_LASER:                          /* a sine, up to three octaves above the note as it starts, falling */
            x = sine(ps) * 1.25f;
            ps += inc * lz;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            break;
        case AO_FOLD:                           /* a sine through a sine: it folds over as the envelope opens */
            x = sine_any((0.3f + 1.2f * acid.env) * sine(ph)) * 1.1f;
            break;
        case AO_FMR: {                          /* FM at the sound's ratio: marimba, piano, kalimba, brass, gong, clav, vibes */
            const int sn = (unsigned)par[P_AC_WAVE] < EN_NACID ? par[P_AC_WAVE] : 0;
            const float idx = ACID_FM[sn].i0 + ACID_FM[sn].i1 * (ACID_FM[sn].rise ? 1.0f - acid.env : acid.env);
            x = sine_any(ph + idx * sine(ps)) * 1.2f;
            ps += inc * ACID_FM[sn].fr;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            break;
        }
        case AO_SUPER: {                        /* five saws, -24 .. +24 cents: the middle one the note */
            x = 0.38f * (blep_saw(ph, inc) + blep_saw(ps, inc * 1.0139f) + blep_saw(p3, inc * 0.9863f) +
                         blep_saw(p4, inc * 1.0278f) + blep_saw(p5, inc * 0.9728f));
            ps += inc * 1.0139f;
            p3 += inc * 0.9863f;
            p4 += inc * 1.0278f;
            p5 += inc * 0.9728f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            if (p3 >= 1.0f)
                p3 -= (float)(int)p3;
            if (p4 >= 1.0f)
                p4 -= (float)(int)p4;
            if (p5 >= 1.0f)
                p5 -= (float)(int)p5;
            break;
        }
        case AO_CZ: {                           /* phase distortion: a cosine's phase bent into a saw's shape (the knee falls as the
                                                 * envelope rises: a sine to a saw), a resonant peak above it, as the CZ's */
            const float d = 0.5f - 0.46f * acid.env;
            const float pp = ph < d ? ph * (0.5f / d) : 0.5f + (ph - d) * (0.5f / (1.0f - d));
            const float rs = sine_any(ph * (1.0f + 5.0f * acid.env)) * (1.0f - ph);
            x = (sine_any(pp + 0.25f) * 0.9f + 0.5f * rs) * 0.95f;
            break;
        }
        case AO_MINI:                           /* two saws 7 cents apart and a pulse an octave down */
            x = 0.55f * (blep_saw(ph, inc) + blep_saw(ps, inc * 1.0041f)) + 0.6f * (p3 < 0.4f ? 1.0f : -1.0f);
            ps += inc * 1.0041f;
            p3 += inc * 0.5f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            if (p3 >= 1.0f)
                p3 -= 1.0f;
            break;
        case AO_HYPER: {                        /* five saws, twice as wide as Super's */
            x = 0.38f * (blep_saw(ph, inc) + blep_saw(ps, inc * 1.0285f) + blep_saw(p3, inc * 0.9720f) + blep_saw(p4, inc * 1.0581f) + blep_saw(p5, inc * 0.9460f));
            ps += inc * 1.0285f;
            p3 += inc * 0.9720f;
            p4 += inc * 1.0581f;
            p5 += inc * 0.9460f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            if (p3 >= 1.0f)
                p3 -= (float)(int)p3;
            if (p4 >= 1.0f)
                p4 -= (float)(int)p4;
            if (p5 >= 1.0f)
                p5 -= (float)(int)p5;
            break;
        }
        case AO_CZP: {                          /* the phase held at half a turn for part of each half: a cosine that flattens into a square as the knee tightens */
            const float f = 1.0f + 5.0f * (1.0f - acid.env);
            const float pp = ph < 0.5f ? fm_minf(ph * f, 0.5f) : 1.0f - fm_minf((1.0f - ph) * f, 0.5f);
            x = sine_any(pp - 0.25f) * 1.05f;
            break;
        }
        case AO_CZB:                            /* the fundamental and a partial at 3.5, windowed by the cycle, its level following the envelope */
            x = (0.8f * sine_any(ph) + 0.55f * acid.env * sine_any(ph * 3.5f + 0.1f) * (1.0f - ph)) * 1.05f;
            break;
        case AO_LEAD: {                         /* two saws 7 cents apart and a pulse of wandering width */
            float q = ph + pw;
            if (q >= 1.0f)
                q -= 1.0f;
            x = 0.42f * (blep_saw(ph, inc) + blep_saw(ps, inc * 1.0041f)) + 0.45f * (blep_saw(ph, inc) - blep_saw(q, inc));
            ps += inc * 1.0041f;
            if (ps >= 1.0f)
                ps -= (float)(int)ps;
            break;
        }
        case AO_SOFT:                           /* a triangle */
            x = (ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph) * 1.2f;
            break;
        default:
            x = blep_saw(ph, inc);
            break;
        }
        ph += inc;
        if (ph >= 1.0f) {
            ph -= 1.0f;
            if (osc == AO_SYNC)
                ps = ph * sratio;               /* the sync: the slave starts again with the note */
        }
        y = svf_lp(x, acid.c1, &acid.s[0]);
        y = fm_tanhf(y * (1.6f + 1.5f * res) * adrv) / fm_minf(adrv, 1.3f);   /* the squelch: driven between the two */
        y = svf_lp(y, acid.c2, &acid.s[2]);
        amp += (acid.amp_t - amp) * 0.006f;     /* ~4 ms edges */
        acid_o[j] = y * amp * vel * g * TG(TR_ACID, j);   /* (the sends: 0.15 and 0.35 of it) */
        lvl = fm_maxf(lvl, amp);
    }
    for (j = 0; j < 4; j++)
        acid.s[j] = fm_flush(acid.s[j]);
    acid.ph = ph;
    acid.ps = ps;
    acid.p3 = p3;
    acid.p4 = p4;
    acid.p5 = p5;
    acid.inc = inc;
    acid.amp = amp;
    en_acid_level = lvl * (0.6f + 0.4f * acid.env);
}

