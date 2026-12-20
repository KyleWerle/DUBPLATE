/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by render/render_tonal.inc. */

/* THE STEADY TONE (pluck.sparse): a style may lay one quiet, high, held sine on the pluck's track now and then. On a bar line with
 * none sounding, tone_pct is the chance one starts. Its pitch is the harmonic nearest 10.63 kHz of one of the pad's notes, or of FOG
 * PIANO's last note where it played in the bar before. One sine at one level, dry and in the middle, 50 ms in and out. */

#define TN_HZ 10630.0f
#define TN_FADE ((int32_t)(0.05f * EN_SR))
static struct { float ph, inc, lvl; int32_t left, age; } tn;
static void tn_quiet(void) { tn.left = 0; }

static void tn_start(float note_hz, int32_t len, float lvl)   /* a tone from now for len samples, on the harmonic of note_hz */
{
    tn.inc = sig_harm(TN_HZ, note_hz) * (1.0f / EN_SR);
    tn.ph = 0.0f;
    tn.lvl = lvl;
    tn.left = len;
    tn.age = 0;
}

static void tn_bar(void)                        /* a bar line: perhaps a tone */
{
    const dk_psparse_t *T = &CM_SPARSE[sty(PS_PLUCK)];
    float hz;
    if (tn.left > 0 || !en_playing || par[P_CM_LVL] == 0 || !ar_in(EN_TR_PLUCK) || cm_rand() * 100.0f >= (float)T->tone_pct)
        return;
    if (par[P_CM_SND] == CM_FELT && fl_hz > 0.0f && fm_ctr - fl_at < (uint32_t)(16.0f * step_len)) {   /* the piano played in the bar before */
        hz = fl_hz;
    } else {
        const pad_t *v = &pad[(int)(cm_rand() * (float)EN_NPAD) % EN_NPAD];
        hz = mtof(v->note > 20.0f ? v->note : 48.0f + (float)(chord_nt > 0 ? chord_pcs[0] : 0));
    }
    tn_start(hz, (int32_t)((float)(T->tone_bars ? T->tone_bars : 4) * 16.0f * step_len), fm_exp2f(-(float)T->tone_db * (1.0f / 6.02f)));
}

static void render_steady(uint32_t n)           /* the tone into the pluck's track, dry */
{
    const float g = cm_vol * 0.5f * tn.lvl, ifade = 1.0f / (float)TN_FADE;
    uint32_t j;
    if (!en_playing && tn.left > TN_FADE)       /* stopped: it fades out */
        tn.left = TN_FADE;
    for (j = 0; j < n && tn.left > 0; j++) {
        const float e = fm_minf(1.0f, (float)(tn.age < tn.left ? tn.age : tn.left) * ifade);
        const float y = sine(tn.ph) * e * e * (3.0f - 2.0f * e) * g * TG(TR_CM, j);
        mixl[j] += y;
        mixr[j] += y;
        tn.ph += tn.inc;
        if (tn.ph >= 1.0f)
            tn.ph -= 1.0f;
        tn.age++;
        tn.left--;
    }
}
