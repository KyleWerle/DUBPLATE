/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ----------------------------------------------------- the master bus: a compressor and a limiter --- */
/* After the performance effects, before the master gain. The compressor: a peak detector in dB on the mid above 100 Hz (the sub never
 * pumps the mix), a soft knee (6 dB), the ratio, the threshold, a slow attack (CP_ATTACK, the kick's front through) and a release that follows the programme (it is slower the deeper the reduction), the
 * make-up. The limiter: a look-ahead brick wall: the signal is delayed 64 samples (1.5 ms), the gain it needs for the peak that is
 * coming is the minimum over the window, smoothed over the window (so it is in place when the peak arrives and never steps), and
 * released over about 150 ms (LK_RELEASE); the ceiling is its level, 0 dB (the mix's full scale before the master gain) down to -12 dB. */
#define LK 64
#define LKS 8                                   /* the window's sub-blocks of 8 samples */
#define LK_RELEASE 0.15f                        /* s: slow enough that the gain holds across a sub's cycle and between kicks (a quicker one rides the waveform: a gritty low end with the knob up) */
static float lk_l[LK], lk_r[LK], lk_gm[LK], lk_sub[LKS];
static float lk_cur = 1.0f, lk_sum = (float)LK, lk_rs = 1.0f, cp_env;
static uint32_t lk_chk;
static float cp_g = 1.0f, lk_subm = 1.0f;       /* the compressor's gain at the end of the last block; the minimum of lk_sub (it changes every 8 samples) */
static uint32_t lk_i, lk_n, lk_si;
static float cp_thr = 0.0f, cp_slope, cp_make = 1.0f, cp_ka = 0.05f, cp_kr = 0.0005f, lk_ceil = 1.0f;
static float cp_hp;                             /* the compressor's detector hears the mix above the sub: the low part it leaves out */
#define CP_ATTACK 0.02f                         /* s: slow enough that a kick's front gets through before the bus leans on it */
#define CP_HP_K 0.0141f                         /* the detector's low cut, a one-pole at 100 Hz: 1 - e^(-2 pi 100 / 44100) */

/* A sound system's low end is mono and dry: under about 150 Hz the master keeps only the mid, and the echoes and the
 * reverb get nothing from down there (a tail on the sub smears it). Two one-pole cuts in a row, 12 dB an octave. */
#define LOWCUT_K 0.0211f                        /* a one-pole at 150 Hz: 1 - e^(-2 pi 150 / 44100) */
typedef struct { float a, b; } lowcut_t;
static lowcut_t side_cut, echo_cut, verb_cut, throw_cut, sub_cut;
#define SUBSONIC_K 0.001708f                    /* the mid's subsonic cut: two one-poles at 12 Hz (-1.2 dB at 31 Hz, the lowest octave drops; -8 dB at 10 Hz) */
#define THROW_CUT_K 0.0418f                     /* the throw's send, higher: a one-pole at 300 Hz, so the kick and the sub never muddy its tail */
EN_INL float lowcut_at(lowcut_t *c, float x, float k)   /* two one-poles taken away: 12 dB an octave under the corner (k: LOWCUT_K at 150 Hz) */
{
    c->a = fm_flush(c->a + k * (x - c->a));
    x -= c->a;
    c->b = fm_flush(c->b + k * (x - c->b));
    return x - c->b;
}
/* The bass's side (DK_BASS_WIDTH_TABLE): its top above 250 Hz through two first-order all-passes (corners 400 Hz and 1.5 kHz), so the side
 * is the top with its phase turned, the same level: no delay line, and the mono sum is the bass alone */
static const uint8_t BASS_WIDTH[] = DK_BASS_WIDTH_TABLE;
STYLE_ROWS(BASS_WIDTH);
#define BW_CUT_K 0.0350f                        /* 1 - e^(-2 pi 250 / 44100) */
#define BW_AP1 (-0.94456f)                      /* (tan(pi f / fs) - 1) / (tan(pi f / fs) + 1) at 400 Hz */
#define BW_AP2 (-0.80625f)                      /* and at 1.5 kHz */
static lowcut_t bw_cut;
static float bw_s1, bw_s2;
EN_INL float bass_side(float x)
{
    float y;
    x = lowcut_at(&bw_cut, x, BW_CUT_K);
    y = BW_AP1 * x + bw_s1;
    bw_s1 = fm_flush(x - BW_AP1 * y);
    x = y;
    y = BW_AP2 * x + bw_s2;
    bw_s2 = fm_flush(x - BW_AP2 * y);
    return y;
}
EN_INL float lowcut(lowcut_t *c, float x)
{
    return lowcut_at(c, x, LOWCUT_K);
}
volatile float en_comp_gr, en_lim_gr, en_out_peak;
volatile uint32_t en_master_bad;
volatile uint8_t en_scope[EN_SCOPE_N], en_scope_pos;
static float scope_peak;                        /* the loudest sample of the stretch going into en_scope, and the stretch's frames so far */
static uint32_t scope_n;
static float gr_hold, pk_hold;

static void reverb_set(void)                    /* once a chunk, before the tank's job: the type, damping, predelay */
{
    rv_type = par[P_RV_TYPE] < 0 ? 0 : par[P_RV_TYPE] > 2 ? 2 : par[P_RV_TYPE];
    rv_damp = 0.85f - 0.0085f * (float)par[P_RV_DAMP];
    rv_pre = 256 + (PRE_D - 256) * par[P_RV_PRE] / 100;                    /* 6 .. 30 ms (never under a chunk: the line is written as it is read) */
    rv_shim = 0.05f + 0.30f * (float)par[P_RV_X] * 0.01f;                  /* the shimmer's feedback */
    rv_gate_hold = (0.08f + 0.32f * (float)par[P_RV_X] * 0.01f) * EN_SR;   /* the gate's hold: 80 .. 400 ms */
}

static void master_dyn_set(void)                /* once a chunk: the settings, from the parameters */
{
    static const float RATIO[7] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f};
    const int r = par[P_MC_RATIO] < 0 ? 0 : par[P_MC_RATIO] > 6 ? 6 : par[P_MC_RATIO];
    cp_slope = r ? 1.0f - 1.0f / RATIO[r] : 0.0f;
    cp_thr = -30.0f + 0.3f * (float)par[P_MC_THR];                 /* -30 .. 0 dB */
    cp_make = fm_db2lin(0.12f * (float)par[P_MC_MAKE]);            /* 0 .. +12 dB */
    cp_ka = 1.0f - fm_expf(-1.0f / (CP_ATTACK * EN_SR));
    cp_kr = 1.0f - fm_expf(-1.0f / ((0.06f + 0.04f * cp_env) * EN_SR));     /* the release: ~60 ms, up to 400 ms at 9 dB of reduction (set once a chunk) */
    lk_ceil = fm_db2lin(fm_minf(-12.0f + 0.12f * (float)par[P_ML_CEIL], -1.0f));   /* -12 .. -1 dB: the output's ceiling (the player's, at most -1 dBFS) */
}

static void master_dyn_reset(void)              /* a new engine: nothing delayed, no reduction */
{
    uint32_t k;
    for (k = 0; k < LK; k++)
        lk_l[k] = lk_r[k] = 0.0f, lk_gm[k] = 1.0f;
    for (k = 0; k < LKS; k++)
        lk_sub[k] = 1.0f;
    lk_cur = lk_rs = lk_subm = cp_g = 1.0f;
    lk_sum = (float)LK;
    lk_i = lk_n = lk_si = 0;
    cp_env = gr_hold = pk_hold = cp_hp = 0.0f;
    side_cut = echo_cut = verb_cut = throw_cut = sub_cut = bw_cut = (lowcut_t){0.0f, 0.0f};
    bw_s1 = bw_s2 = 0.0f;
}


/* a block of the master bus. The compressor decides once a 4 samples (the loudest of them, one log and one exp for four) and its gain is
 * ramped across them; then the drive (the style's trim and the knob above its middle, sliding to `drive` over about 5 ms); the limiter's
 * window minimum is kept, not rescanned. */
static float master_drv;
#define MASTER_SLIDE (1.0f / (0.005f * EN_SR))
static EN_HOT void master_dyn_block(float *pl, float *pr, uint32_t n, float drive)
{
    static const float INV[5] = {0.0f, 1.0f, 0.5f, 0.33333334f, 0.25f};
    uint32_t j = 0;
    while (j < n) {
        const uint32_t m = n - j > 4u ? 4u : n - j;
        float g1 = 1.0f, gs, g0 = cp_g;
        uint32_t i;
        for (i = 0; i < m; i++) {               /* a sample that is not a number (or absurd) goes no further: the compressor's detector and envelope would keep it for good, and the output would stay silent */
            if (!(fm_fabsf(pl[j + i]) < 64.0f))
                pl[j + i] = 0.0f, en_master_bad++;
            if (!(fm_fabsf(pr[j + i]) < 64.0f))
                pr[j + i] = 0.0f, en_master_bad++;
        }
        if (cp_slope > 0.0f) {                  /* the compressor */
            float d = 0.0f, gr = 0.0f, lv;
            for (i = 0; i < m; i++) {
                const float mid = 0.5f * (pl[j + i] + pr[j + i]);
                cp_hp = fm_flush(cp_hp + CP_HP_K * (mid - cp_hp));
                d = fm_maxf(d, fm_fabsf(mid - cp_hp));
            }
            lv = 6.0206f * fm_log2f(d + 1e-9f) - cp_thr;
            if (lv > 3.0f)
                gr = cp_slope * lv;
            else if (lv > -3.0f)
                gr = cp_slope * (lv + 3.0f) * (lv + 3.0f) * (1.0f / 12.0f);
            cp_env = fm_flush(cp_env + (gr - cp_env) * ((gr > cp_env ? cp_ka : cp_kr) * (float)m));
            g1 = fm_db2lin(-cp_env);
            en_comp_gr = cp_env;
        } else {
            cp_env = 0.0f;
            en_comp_gr = 0.0f;
        }
        gs = (g1 - g0) * INV[m];
        for (i = 0; i < m; i++) {
            float l, r, p, gq, avg;
            g0 += gs;
            master_drv += (drive - master_drv) * MASTER_SLIDE;
            l = pl[j + i] * g0 * cp_make * master_drv;
            r = pr[j + i] * g0 * cp_make * master_drv;
            if (!(fm_fabsf(l) < 64.0f))         /* a sample that is not a number (or absurd) never reaches the limiter: its sums would keep it for good, and the output would stay silent */
                l = 0.0f;
            if (!(fm_fabsf(r) < 64.0f))
                r = 0.0f;
            /* the limiter: the audio goes into the delay, the gain is figured for what is coming */
            p = fm_maxf(fm_fabsf(l), fm_fabsf(r));
            gq = p > lk_ceil ? lk_ceil / p : 1.0f;
            lk_l[lk_i] = l;
            lk_r[lk_i] = r;
            lk_cur = fm_minf(lk_cur, gq);       /* the window's minimum: the sub-block under way, and the eight before */
            avg = fm_minf(lk_cur, lk_subm);
            lk_sum += avg - lk_gm[lk_i];        /* smoothed over the window */
            lk_gm[lk_i] = avg;
            if (++lk_n >= 8u) {
                uint32_t k;
                float mn;
                lk_n = 0;
                lk_sub[lk_si] = lk_cur;
                lk_si = (lk_si + 1u) & (LKS - 1u);
                lk_cur = 1.0f;
                mn = lk_sub[0];
                for (k = 1; k < LKS; k++)
                    mn = fm_minf(mn, lk_sub[k]);
                lk_subm = mn;
            }
            lk_i = (lk_i + 1u) & (LK - 1u);
            if (!(++lk_chk & 1023u)) {          /* the running sum is made exact now and then (it drifts), and a sum or a smoothed gain gone wrong is put right */
                float sm = 0.0f;
                uint32_t k;
                for (k = 0; k < LK; k++)
                    sm += lk_gm[k];
                lk_sum = sm;
            }
            if (!(lk_sum > 0.0f && lk_sum < (float)LK * 1.001f) || !(lk_rs > 0.0f && lk_rs < 1.001f)) {
                uint32_t k;
                for (k = 0; k < LK; k++)
                    lk_gm[k] = 1.0f;
                lk_sum = (float)LK;
                lk_rs = lk_cur = lk_subm = 1.0f;
            }
            avg = lk_sum * (1.0f / (float)LK);
            if (avg < lk_rs)                    /* quick down, slowly back up */
                lk_rs = avg;
            else
                lk_rs += (avg - lk_rs) * (1.0f / (LK_RELEASE * EN_SR));
            l = lk_l[lk_i] * lk_rs;             /* (lk_i is now the oldest: 64 samples ago) */
            r = lk_r[lk_i] * lk_rs;
            pl[j + i] = l;
            pr[j + i] = r;
            gr_hold = fm_flush(fm_maxf(gr_hold * 0.9998f, 1.0f - lk_rs));
            pk_hold = fm_flush(fm_maxf(pk_hold * 0.9997f, fm_maxf(fm_fabsf(l), fm_fabsf(r))));
            scope_peak = fm_maxf(scope_peak, fm_maxf(fm_fabsf(l), fm_fabsf(r)));
            if (++scope_n >= EN_SCOPE_DIV) {    /* a stretch done: its peak into the street's ring */
                en_scope[en_scope_pos & (EN_SCOPE_N - 1u)] = (uint8_t)(fm_minf(scope_peak, 1.0f) * 255.0f);
                en_scope_pos = (uint8_t)(en_scope_pos + 1u);
                scope_peak = 0.0f;
                scope_n = 0;
            }
        }
        cp_g = g1;
        j += m;
    }
}

static inline void fx_master(float *pl, float *pr)   /* one sample of the master, before the gain */
{
    float l = *pl, r = *pr;
    if (bmode == BM_LIVE || bmode == BM_STOP || bmode == BM_VAR || (bmode == BM_RPT && rp_ref && rp_ok)) {   /* (a refreshing repeat: the ring goes on recording under the loop) */
        rb_write(l, r);
        rb_idle = 0;
    } else {
        rb_idle++;
    }
    if (bmode != BM_LIVE) {
        float bl = 0.0f, br = 0.0f, w = 1.0f;
        if (bmode == BM_RPT) {
            /* the repeat keeps its interval whatever the pitch does to the slice: each time round starts on the grid (rp_pos counts the output), the slice is
             * read at the repeat's speed (bm_off), cut at the interval when it is slower, over early (then a rest) when it is faster; the pitch steps
             * at each start, climbing to what the page asks over four beats held; the decay too */
            if (bm_off < bm_len) {
                rb_read(bm_off, &bl, &br);
                w = ease(fm_minf(fm_minf(fm_minf(bm_off, bm_len - bm_off), bm_len - rp_pos) * ring_edge_inv, 1.0f)) * rp_gain;   /* the fades at the slice's ends and the interval's */
                if (rp_gatef < 1.0f)            /* the gate: the rest of the interval silent (a fade) */
                    w = fm_minf(w, ease(fm_clampf((bm_len * rp_gatef - rp_pos) * ring_edge_inv, 0.0f, 1.0f)));
                bm_off += rp_rate;
            } else {
                w = 0.0f;
            }
            if ((rp_pos += 1.0f) >= bm_len) {
                rp_pos -= bm_len;
                bm_off = 0.0f;
                rp_gain *= rp_step;
                rp_rate = rp_pit != 0.0f ? fm_exp2f(rp_pit * fm_minf(rp_t * 0.25f, 1.0f) * (1.0f / 12.0f)) : 1.0f;
            }
        } else if (bmode == BM_REV) {
            rb_read(bm_off, &bl, &br);
            w = ease(fm_minf(fm_maxf(fm_minf(bm_off, bm_len - bm_off) * ring_edge_inv, 0.0f), 1.0f));
            if ((bm_off -= 1.0f) < 0.0f)
                bm_off += bm_len;
        } else if (bmode == BM_SCAT) {
            rb_read(sc_off + (sc_rev ? sc_len - 1.0f - sc_pos : sc_pos), &bl, &br);
            w = fm_minf(fm_minf(sc_pos, sc_len - 1.0f - sc_pos) * (1.0f / 48.0f), 1.0f);
            if ((sc_pos += 1.0f) >= sc_len)
                scat_pick();
        } else if (bmode == BM_SCR) {
            const float ph = scr_t / scr_per;
            float off;
            if (fxs_v[EN_FXS_SR_STYLE] == 0) {
                off = scr_w * (0.5f - 0.5f * fm_sin_turns(ph + 0.25f));    /* baby: out and back */
                w = 1.0f;
            } else {                                                       /* pull: forward at ease, back quickly with the fader cut */
                const float u = ph < 0.6f ? ph * (1.0f / 0.6f) : 1.0f - (ph - 0.6f) * 2.5f, e = u * u * (3.0f - 2.0f * u);
                off = scr_w * e;
                w = ph < 0.6f ? 1.0f : 0.2f;
            }
            rb_read(off, &bl, &br);
            if ((scr_t += 1.0f) >= scr_per)
                scr_t -= scr_per;
        } else if (bmode == BM_FLX) {
            if (flx_live) {                     /* the live mix goes through */
                bl = l;
                br = r;
            } else if (flx_mute) {
                w = 0.0f;
            } else {
                rb_read(flx_off + (flx_rev ? flx_sub - 1.0f - flx_p : flx_p), &bl, &br);
                w = fm_maxf(fm_minf(fm_minf(flx_p, flx_sub - 1.0f - flx_p) * (1.0f / 48.0f), 1.0f), 0.0f);
                if ((flx_p += 1.0f) >= flx_sub)
                    flx_p = 0.0f;               /* a stutter: the same piece again */
            }
        } else if (bmode == BM_GRN) {
            int i;
            for (i = 0; i < gn_n; i++) {
                float gl, gr, p = gn_pos[i] / gn_len, win = 4.0f * p * (1.0f - p);
                rb_read(gn_st[i] + gn_pos[i], &gl, &gr);
                bl += gl * win;
                br += gr * win;
                if ((gn_pos[i] += 1.0f) >= gn_len)
                    gn_respawn(i);
            }
            w = gn_scale;
        } else if (bmode == BM_RVS) {
            if (rv_pos >= 0.0f) {
                const float g = 1.0f - rv_pos / rv_len;
                rb_read(rv_pos, &bl, &br);
                w = g * g * fm_minf(rv_pos * (1.0f / 48.0f) + 0.0f, 1.0f);
                rv_pos -= 1.0f;
            } else {
                w = 0.0f;
                bm_tgt = 0.0f;                  /* the swell is over: the live mix alone */
            }
        } else if (bmode == BM_VAR) {
            float k, ar, lag;
            vr_rate += (vr_tgt - vr_rate) * vr_c;
            rb_read(bm_off, &bl, &br);
            bm_off += vr_rate;
            if (bm_off >= 16384.0f) {           /* (rb_read wraps once: keep the offset within a ring of its start) */
                bm_off -= 8192.0f;
                bm_start += 4096u;
                bm_sm += 4096u;
                if (bm_sm >= RB_N)
                    bm_sm -= RB_N;
            } else if (bm_off <= -16384.0f) {
                bm_off += 8192.0f;
                bm_start -= 4096u;
                bm_sm = bm_sm >= 4096u ? bm_sm - 4096u : bm_sm + RB_N - 4096u;
            }
            ar = vr_rate < 0.0f ? -vr_rate : vr_rate;
            k = fm_clampf(1.0f - vr_dull * (1.0f - fm_minf(ar, 1.0f)), 0.04f, 1.0f);
            vr_lp[0] += k * (bl - vr_lp[0]);
            vr_lp[1] += k * (br - vr_lp[1]);
            bl = vr_lp[0];
            br = vr_lp[1];
            w = fm_minf(ar * 8.0f, 1.0f);
            lag = 2.0f * (float)(rb_w - bm_start) - bm_off;      /* how far behind the live mix it is */
            if (lag > (float)(RB_N - 16) * 2.0f) {   /* the ring is used up: half time back to the live mix (it starts again while held); a brake or a spin-back spent */
                if (vr_which == FX_HALF)
                    bm_tgt = 0.0f;
                else
                    vr_spent = 1;
            }
            if (vr_spent)                       /* (out over 6 ms, silent until it is let go) */
                vr_g = fm_maxf(vr_g - (1.0f / 256.0f), 0.0f);
            w *= vr_g;
        } else if (bm_speed > 0.0f) {          /* the tape slowing: a beat to a stop */
            rb_read(bm_off, &bl, &br);
            w = bm_speed;
            bm_off += bm_speed;
            bm_speed -= 1.0f / (4.0f * step_len);
        }
        bm_mix1 += (bm_tgt - bm_mix1) * RING_GLIDE;   /* the crossfade, live to the ring and back: two glides in a row, an S with no corner */
        bm_mix += (bm_mix1 - bm_mix) * RING_GLIDE;
        l += (bl * w * rl_gain - l) * bm_mix;
        r += (br * w * rl_gain - r) * bm_mix;
        if (bm_tgt <= 0.0f && bm_mix < 0.0005f) {
            bm_mix1 = 0.0f;
            bm_mix = 0.0f;
            bmode = BM_LIVE;
            brate = -1;
        }
    }
    if (lp_amt_e > 0.0f || lp_w > 0.0f) {      /* (the filters fade in and out, each from rest: switched, they click) */
        if (lp_w <= 0.0f)
            lp_s[0] = lp_s[1] = lp_s[2] = lp_s[3] = 0.0f;
        lp_w = lp_amt_e > 0.0f ? fm_minf(lp_w + 1.0f / RING_EDGE, 1.0f) : fm_maxf(lp_w - 1.0f / RING_EDGE, 0.0f);
        l += (svf_lp(l, lp_c, &lp_s[0]) - l) * ease(lp_w);
        r += (svf_lp(r, lp_c, &lp_s[2]) - r) * ease(lp_w);
        corner_step(lp_c, lp_cd, &lp_left);
    }
    if (hp_amt_e > 0.0f || hp_w > 0.0f) {      /* the high-pass: what the low-pass leaves out */
        if (hp_w <= 0.0f)
            hp_s[0] = hp_s[1] = hp_s[2] = hp_s[3] = 0.0f;
        hp_w = hp_amt_e > 0.0f ? fm_minf(hp_w + 1.0f / RING_EDGE, 1.0f) : fm_maxf(hp_w - 1.0f / RING_EDGE, 0.0f);
        l -= svf_lp(l, hp_c, &hp_s[0]) * ease(hp_w);
        r -= svf_lp(r, hp_c, &hp_s[2]) * ease(hp_w);
        corner_step(hp_c, hp_cd, &hp_left);
    }
    if (sw_m > 0.0f) {                          /* the sweep: low-, high- or band-pass, its corner moving with the tempo */
        const int type = (int)fm_clampf((float)fxs_v[EN_FXS_SW_TYPE], 0.0f, 2.0f);
        const float k = sw_c[3];
        float in[2] = {l, r}, o[2];
        int c;
        for (c = 0; c < 2; c++) {
            float *s = sw_s[c], x = in[c];
            const float v3 = x - s[1], v1 = sw_c[0] * s[0] + sw_c[1] * v3, v2 = s[1] + sw_c[1] * s[0] + sw_c[2] * v3;
            s[0] = fm_flush(2.0f * v1 - s[0]);
            s[1] = fm_flush(2.0f * v2 - s[1]);
            if (type == 2) {                    /* band: the wide one, and the resonant one's spike (as much as Reso) */
                float *s2 = sw_s2[c];
                const float u3 = x - s2[1], u1 = sw_c2[0] * s2[0] + sw_c2[1] * u3, u2 = s2[1] + sw_c2[1] * s2[0] + sw_c2[2] * u3;
                s2[0] = fm_flush(2.0f * u1 - s2[0]);
                s2[1] = fm_flush(2.0f * u2 - s2[1]);
                o[c] = k * v1 * 1.3f + sw_c2[3] * u1 * (float)fxs_v[EN_FXS_SW_RESO] * 0.012f;
            } else {
                o[c] = type == 0 ? v2 : x - k * v1 - v2;   /* low, high */
            }
        }
        l += (o[0] - l) * sw_m;
        r += (o[1] - r) * sw_m;
    }
    if (tk_m > 0.0f) {                          /* TALK: two formants (band-passes), summed */
        const float w = tk_m * 0.01f * (float)fm_clampf((float)fxs_v[EN_FXS_TK_MIX], 0.0f, 100.0f);
        float in[2] = {l, r}, o[2];
        int c, f;
        for (c = 0; c < 2; c++) {
            float y = 0.0f;
            for (f = 0; f < 2; f++) {
                float *s = tk_s[c][f];
                const float *cc = tk_c[f], v3 = in[c] - s[1], v1 = cc[0] * s[0] + cc[1] * v3, v2 = s[1] + cc[1] * s[0] + cc[2] * v3;
                s[0] = fm_flush(2.0f * v1 - s[0]);
                s[1] = fm_flush(2.0f * v2 - s[1]);
                y += cc[3] * v1 * (f ? 0.7f : 1.0f);
            }
            o[c] = y * 1.8f;
        }
        l += (o[0] - l) * w;
        r += (o[1] - r) * w;
    }
    if (wh_m > 0.0f) {                          /* WAH: the cutoff rides the envelope (every 32 samples) */
        const float w = wh_m * 0.01f * (float)fm_clampf((float)fxs_v[EN_FXS_WH_MIX], 0.0f, 100.0f), x = 0.5f * (fm_fabsf(l) + fm_fabsf(r));
        float in[2] = {l, r}, o[2];
        int c;
        wh_env += (x - wh_env) * (x > wh_env ? 0.02f : 0.0015f);
        if (!(wh_cnt++ & 31u)) {
            const float e = fm_clampf(wh_env * (2.0f + 14.0f * (float)fxs_v[EN_FXS_WH_SENS] * 0.01f), 0.0f, 1.0f);
            svf_coefs(wh_c, 280.0f * fm_exp2f(4.0f * (float)fxs_v[EN_FXS_WH_RANGE] * 0.01f * e), 0.7f - 0.0058f * (float)fxs_v[EN_FXS_WH_RESO]);
        }
        for (c = 0; c < 2; c++) {
            float *s = wh_s[c];
            const float v3 = in[c] - s[1], v1 = wh_c[0] * s[0] + wh_c[1] * v3, v2 = s[1] + wh_c[1] * s[0] + wh_c[2] * v3;
            s[0] = fm_flush(2.0f * v1 - s[0]);
            s[1] = fm_flush(2.0f * v2 - s[1]);
            o[c] = wh_c[3] * v1 * 2.0f;
        }
        l += (o[0] - l) * w;
        r += (o[1] - r) * w;
    }
    if (tp_m > 0.0f || fl_m > 0.0f || ph_m > 0.0f) {
        const uint32_t w = mod_w & (MOD_N - 1u);
        float in[2] = {l, r}, out[2];
        int c;
        if (tp_m > 0.0f) {                      /* tape: wow 0.7 Hz (at its default +-28 samples, about 5 cents), flutter 8 Hz */
            float d;
            if (!(mod_w & 15u)) {               /* the delay time is worked out every 16 samples (two sines) and slid between */
                float dn;
                tp_ph += 16.0f * 0.7f * (1.0f / EN_SR);
                tp_ph2 += 16.0f * 8.0f * (1.0f / EN_SR);
                tp_ph -= (float)(int)tp_ph;
                tp_ph2 -= (float)(int)tp_ph2;
                dn = 150.0f + tp_wd * fm_sin_turns(tp_ph) + tp_fd * fm_sin_turns(tp_ph2);
                tp_dd = (dn - tp_d) * (1.0f / 16.0f);
            }
            tp_d += tp_dd;
            d = tp_d;
            for (c = 0; c < 2; c++) {
                float rd = (float)w - d, y;
                uint32_t i0, i1;
                float fr;
                rd += rd < 0.0f ? (float)MOD_N : 0.0f;
                i0 = (uint32_t)rd & (MOD_N - 1u);
                i1 = (i0 + 1u) & (MOD_N - 1u);
                fr = rd - (float)(int)rd;
                tp_buf[c][w] = in[c];
                y = tp_buf[c][i0] + (tp_buf[c][i1] - tp_buf[c][i0]) * fr;
                tp_lp[c] += tp_k * (y - tp_lp[c]);      /* a duller top */
                y = soft_sat(tp_lp[c] * tp_drive) * tp_idrive;   /* and saturation (a rational tanh: one division) */
                in[c] += (y - in[c]) * tp_m;
            }
        }
        if (fl_m > 0.0f) {                      /* flanger: a short delay (0.2 ms and up), swept, with feedback */
            float d;
            if (!(mod_w & 15u)) {               /* the delay time: a sine every 16 samples, slid between */
                float dn;
                fl_ph += 16.0f * fl_inc;
                fl_ph -= (float)(int)fl_ph;
                dn = 10.0f + fl_rng * (0.5f + 0.5f * fm_sin_turns(fl_ph));
                fl_dd = (dn - fl_d) * (1.0f / 16.0f);
            }
            fl_d += fl_dd;
            d = fl_d;
            for (c = 0; c < 2; c++) {
                float rd = (float)w - d, y;
                uint32_t i0, i1;
                float fr;
                rd += rd < 0.0f ? (float)MOD_N : 0.0f;
                i0 = (uint32_t)rd & (MOD_N - 1u);
                i1 = (i0 + 1u) & (MOD_N - 1u);
                fr = rd - (float)(int)rd;
                y = fl_buf[c][i0] + (fl_buf[c][i1] - fl_buf[c][i0]) * fr;
                fl_buf[c][w] = fm_flush(in[c] + fl_fbk * (c ? -y : y));   /* the right side's feedback inverted: wider */
                in[c] = (in[c] + fl_wet * y * fl_m) * fl_inv;
            }
        }
        out[0] = in[0];
        out[1] = in[1];
        if (ph_m > 0.0f) {                      /* phaser: four all-passes, with feedback, mixed with the dry */
            for (c = 0; c < 2; c++) {
                float x = in[c] + ph_fbk * ph_fb[c], y = x;
                const float a = ph_a[c];
                float v;
                v = a * y + ph_z[c][0];  ph_z[c][0] = y - a * v;  y = v;
                v = a * y + ph_z[c][1];  ph_z[c][1] = y - a * v;  y = v;
                v = a * y + ph_z[c][2];  ph_z[c][2] = y - a * v;  y = v;
                v = a * y + ph_z[c][3];  ph_z[c][3] = y - a * v;  y = v;
                ph_fb[c] = y;
                out[c] = in[c] + (in[c] * ph_k0 + y * ph_k1 - in[c]) * ph_m;
            }
        }
        mod_w++;
        l = out[0];
        r = out[1];
    }
    if (rm_m > 0.0f) {                          /* the ring mod: the mix times a sine, 40 .. 800 Hz */
        float s;
        rm_ph += rm_inc;
        rm_ph -= (float)(int)rm_ph;
        s = fm_sin_turns(rm_ph);
        l += (l * s - l) * rm_m * rm_wet;
        r += (r * s - r) * rm_m * rm_wet;
    }
    if (cr_wet > 0.0f) {                        /* sample-rate and bit-depth, together, to 5.5 kHz and 5 bits */
        if (++crush_n >= cr_hold) {
            const float iv = 1.0f / cr_lv;
            crush_n = 0;
            crush_l = (float)(int32_t)(l * cr_lv + (l < 0.0f ? -0.5f : 0.5f)) * iv;
            crush_r = (float)(int32_t)(r * cr_lv + (r < 0.0f ? -0.5f : 0.5f)) * iv;
        }
        l += (crush_l - l) * cr_wet;
        r += (crush_r - r) * cr_wet;
    }
    *pl = l;
    *pr = r;
}

