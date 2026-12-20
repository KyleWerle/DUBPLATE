/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by render/render_tonal.inc. */

/* FOG PIANO: a felt piano, the pluck's last sound. A soft hammer, a muted top and a short warm body, never a grand. Each note is
 * two strings: one FM pair at ratio 1 (the harmonics), its index dying five times faster than the body, and a plain sine two cents
 * sharp beside it. A burst of noise for the hammer's felt goes in with them, and two one-pole low-passes take the top off all three.
 * The body decays in two stages, a quick drop and a longer tail.
 *
 * Velocity moves everything, over a wide range: the level (half again as many dB as the line's velocity gives), the index (one for
 * one with the level, the family's bright), the low-pass (from twice the fundamental on the softest notes to 4 kHz on the hardest),
 * the hammer's attack (a soft note blooms in over up to 25 ms, a hard one strikes in 2.5), the hammer's noise and the decay (a soft
 * note dies sooner). Two voices take turns, as the other plucks' do. */

#define FL_G 2.90f                              /* the level: FOG PIANO's RMS against E.Piano's at CM_VEL0 (felt_test) */
#define FL_LOUD 1.25f                           /* level octaves for each octave of the line's velocity */
#define FL_I 1.6f                               /* the FM index at CM_VEL0 */
#define FL_KD 3.0f                              /* how many times faster the index falls than the body */
#define FL_UNI 0.35f                            /* the second string's level */
#define FL_DET 1.00116f                         /* and its tuning: two cents sharp */
#define FL_LP_TOP 4000.0f                       /* the hardest note's low-pass at most (Hz): the felt's muted top */

static struct { float ph, ph2, inc, e1, e2, d1, d2, ie, di, ib, att, atk, hit, hd, lpk, l1, l2, g, pan; uint32_t nz; } fl[2];
static float fl_hz;                             /* the last note's pitch and the sample it began (fm_ctr), for the steady tone */
static uint32_t fl_at;
static void fl_quiet(int all)                   /* the piano's voices quiet; all: and its filters and memory as at power-on */
{
    for (int v = 0; v < 2; v++) {
        fl[v].e1 = fl[v].e2 = 0.0f;
        if (all)
            fl[v].l1 = fl[v].l2 = 0.0f, fl[v].nz = 0u;
    }
    if (all)
        fl_hz = 0.0f, fl_at = 0u;
}

static void fl_note(int v, float hz, float lv, float li, float dec, float pan, int art)
{
    const float t60 = dec * fm_exp2f(0.35f * fm_maxf(lv, -4.0f)),   /* a soft note's tail is shorter */
                ta = fm_clampf(0.0035f * fm_exp2f(-1.5f * lv), 0.0025f, 0.025f),   /* the hammer: blooming in soft, striking hard */
                fc = fm_clampf(hz * fm_exp2f(2.3f + 1.2f * lv), 2.0f * hz, FL_LP_TOP);
    fl[v].inc = hz * (1.0f / EN_SR);
    fl[v].ph = fl[v].ph2 = 0.0f;
    fl[v].e1 = fl[v].e2 = 1.0f;
    fl[v].d1 = fm_expf(-6.9f / (0.3f * t60 * EN_SR));
    fl[v].d2 = fm_expf(-6.9f / (t60 * EN_SR));
    fl[v].ie = 1.0f;
    fl[v].di = fm_expf(-6.9f * FL_KD / (t60 * EN_SR));
    fl[v].ib = fm_minf(FL_I * fm_exp2f(li), 2.5f);
    fl[v].att = 0.0f;
    fl[v].atk = 1.0f / (ta * EN_SR);
    fl[v].hit = (art == ART_MUTE ? 0.15f : 0.3f) * fm_exp2f(0.5f * lv);
    fl[v].hd = fm_expf(-1.0f / (0.004f * EN_SR));
    fl[v].lpk = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR));
    fl[v].g = CM_VEL0 * fm_exp2f(FL_LOUD * lv);
    fl[v].pan = pan;
    fl_hz = hz;
    fl_at = fm_ctr;
}

static float fl_render(int v, uint32_t n, float g, float rs, float es)   /* one voice into the mix; its level for the screen */
{
    const float pl = 1.0f - fl[v].pan, pr = 1.0f + fl[v].pan, gv = g * fl[v].g;
    float ph = fl[v].ph, ph2 = fl[v].ph2, e1 = fl[v].e1, e2 = fl[v].e2, ie = fl[v].ie, att = fl[v].att, hit = fl[v].hit, l1 = fl[v].l1,
          l2 = fl[v].l2, lvl = 0.0f;
    const float inc = fl[v].inc, inc2 = inc * FL_DET, ib = fl[v].ib, k = fl[v].lpk, d1 = fl[v].d1, d2 = fl[v].d2, di = fl[v].di, hd = fl[v].hd,
                atk = fl[v].atk;
    uint32_t nz = fl[v].nz, j;
    if (e2 < 0.0008f)
        return 0.0f;
    for (j = 0; j < n; j++) {
        const float body = 0.6f * e1 + 0.4f * e2, s = sine(ph + 3.0f + ib * ie * sine(ph)) + FL_UNI * sine(ph2);   /* (3 turns on: the phase stays over 0) */
        float y;
        nz = nz * 1664525u + 1013904223u;
        l1 += ((s * body + hit * (float)(int32_t)nz * (1.0f / 2147483648.0f)) * att - l1) * k;
        l2 += (l1 - l2) * k;
        y = l2 * gv * TG(TR_CM, j);
        mixl[j] += y * pl;
        mixr[j] += y * pr;
        rsend[j] += y * rs;
        esend[j] += y * es;
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        ph2 += inc2;
        if (ph2 >= 1.0f)
            ph2 -= 1.0f;
        e1 *= d1;
        e2 *= d2;
        ie *= di;
        hit *= hd;
        att = fm_minf(att + atk, 1.0f);
        lvl = fm_maxf(lvl, body * att);
    }
    fl[v].ph = ph;
    fl[v].ph2 = ph2;
    fl[v].e1 = fm_flush(e1);
    fl[v].e2 = fm_flush(e2);
    fl[v].ie = fm_flush(ie);
    fl[v].hit = fm_flush(hit);
    fl[v].att = att;
    fl[v].l1 = fm_flush(l1);
    fl[v].l2 = fm_flush(l2);
    fl[v].nz = nz;
    return lvl * fl[v].g;
}
