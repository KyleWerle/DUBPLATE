/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------- reverb: Dattorro's plate --- */
/* J. Dattorro, "Effect Design, Part 1", JAES 1997 (as in FoMni): a predelay, four input diffusers,
 * then a figure-eight tank of two halves, each a modulated allpass, a delay, a damping lowpass, an
 * allpass and a delay, feeding the other half. Stereo out from seven taps a side. The paper's lengths
 * are for 29761 Hz; DS() scales them to 44.1 kHz. */
#define DS(n) (((n) * 14818 + 5000) / 10000)          /* 44100 / 29761 */
#define PRE_N 1323                                   /* 30 ms */
#define PRE_D (PRE_N - 1)                            /* the predelay in samples: the tank reads the input this old */
#define PRE_LP (PRE_N + 256)                         /* the line is a chunk longer: a chunk is written while the last one's tank reads */
#define EXC DS(16)
enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
static const int DL_LEN[L_N] = {PRE_LP, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};
#define DL_TOTAL (PRE_LP + DS(142) + DS(107) + DS(379) + DS(277) + DS(672) + DS(4453) + DS(1800) + DS(3720) + DS(908) + \
                  DS(4217) + DS(2656) + DS(3163) + 2 * (EXC + 2))
/* The lines are stored as 16-bit integers (the maths stays float): half the memory, 70 KB for other things. Scale 8192: a range of +-4, steps of
 * -78 dBFS, rounded to nearest (a tail below half a step goes quiet rather than hissing). */
#define RV_Q 16384.0f
static int16_t pl_buf[DL_TOTAL] EN_POOL;
typedef struct {
    int16_t *b;
    int n, i;
} dl_t;
static dl_t dl[L_N];
static float rv_damp = 0.45f, rv_shim, rv_shim_fb, rv_gate_hold, rg_env, rg_g = 1.0f, rg_hold;   /* the type's settings and state (control sets, the tank uses) */
static int rv_type, rv_pre = 1322;
#define SH_N 2048
#define SH_W 1024.0f
static float sh_buf[SH_N] EN_POOL, sh_ph;                        /* the shimmer's pitch shifter: a delay line, two taps, an octave up */
static uint32_t sh_w;
static float sh_dc;                                                   /* the shimmer's feed, its DC and lowest lows taken out (left in, they built up round the loop until it howled, even after a stop) */
static float pl_bw, pl_damp_l, pl_damp_r, pl_decay = 0.5f, pl_decay_t = 0.5f, pl_dd2 = 0.5f, lfo_s, lfo_c = 1.0f;

static inline float tap(const dl_t *d, int k)
{
    int j = d->i - k;
    return (float)d->b[j < 0 ? j + d->n : j] * (1.0f / RV_Q);
}
static inline void push(dl_t *d, float x)
{
    x = fm_clampf(x * RV_Q, -32767.0f, 32767.0f);
    d->b[d->i] = (int16_t)(int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
    if (++d->i >= d->n)
        d->i = 0;
}
static inline float allpass(dl_t *d, int len, float x, float g)
{
    float z = tap(d, len), v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}
static inline float allpass_mod(dl_t *d, float len, float x, float g)
{
    int k = (int)len;
    float f = len - (float)k, z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f, v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}

/* The tank, one sample: x is the input after the predelay. */
static inline float sh_tap(float d)               /* the shimmer line, d samples back, interpolated */
{
    float rp = (float)sh_w - d, f;
    int i0;
    if (rp < 0.0f)
        rp += (float)SH_N;
    i0 = (int)rp;
    f = rp - (float)i0;
    return sh_buf[i0] + (sh_buf[i0 + 1 >= SH_N ? 0 : i0 + 1] - sh_buf[i0]) * f;
}

static inline void reverb_tank(float x, float *ol, float *or_)
{
    float a, b, fb_l = tap(&dl[L_D2R], DS(3163)), fb_r = tap(&dl[L_D2L], DS(3720));
    if (rv_type == 2) {                           /* gated: the input opens it, it stays open for the hold and then closes in ~10 ms */
        rg_env = fm_flush(fm_maxf(fm_fabsf(x), rg_env * 0.9995f));
        if (rg_env > 0.004f)
            rg_hold = rv_gate_hold;
        else if (rg_hold > 0.0f)
            rg_hold -= 1.0f;
        rg_g = fm_flush(rg_g + ((rg_hold > 0.0f ? 1.0f : 0.0f) - rg_g) * 0.002f);
    } else if (rv_type == 1) {
        x += rv_shim_fb;
    }
    pl_bw += 0.6f * (x - pl_bw);
    x = allpass(&dl[L_IN1], DS(142), pl_bw, 0.75f);
    x = allpass(&dl[L_IN2], DS(107), x, 0.75f);
    x = allpass(&dl[L_IN3], DS(379), x, 0.625f);
    x = allpass(&dl[L_IN4], DS(277), x, 0.625f);
    {
        float s = lfo_s + 0.0001f * lfo_c, c = lfo_c - 0.0001f * s;
        lfo_s = s;
        lfo_c = c;
    }
    a = allpass_mod(&dl[L_APL], (float)DS(672) + (float)EXC * lfo_s, x + pl_decay * fb_l, -0.7f);
    push(&dl[L_D1L], a);
    b = tap(&dl[L_D1L], DS(4453));
    pl_damp_l += rv_damp * (b - pl_damp_l);
    b = allpass(&dl[L_AP2L], DS(1800), pl_damp_l * pl_decay, pl_dd2);
    push(&dl[L_D2L], b);
    a = allpass_mod(&dl[L_APR], (float)DS(908) + (float)EXC * lfo_c, x + pl_decay * fb_r, -0.7f);
    push(&dl[L_D1R], a);
    b = tap(&dl[L_D1R], DS(4217));
    pl_damp_r += rv_damp * (b - pl_damp_r);
    b = allpass(&dl[L_AP2R], DS(2656), pl_damp_r * pl_decay, pl_dd2);
    push(&dl[L_D2R], b);
    *ol = 0.6f * (tap(&dl[L_D1R], DS(266)) + tap(&dl[L_D1R], DS(2974)) - tap(&dl[L_AP2R], DS(1913)) +
                  tap(&dl[L_D2R], DS(1996)) - tap(&dl[L_D1L], DS(1990)) - tap(&dl[L_AP2L], DS(187)) -
                  tap(&dl[L_D2L], DS(1066)));
    *or_ = 0.6f * (tap(&dl[L_D1L], DS(353)) + tap(&dl[L_D1L], DS(3627)) - tap(&dl[L_AP2L], DS(1228)) +
                   tap(&dl[L_D2L], DS(2673)) - tap(&dl[L_D1R], DS(2111)) - tap(&dl[L_AP2R], DS(335)) -
                   tap(&dl[L_D2R], DS(121)));
    if (rv_type == 2) {
        *ol *= rg_g;
        *or_ *= rg_g;
    } else if (rv_type == 1) {                    /* shimmer: the tail, an octave up, goes back in (a little) */
        const float m = 0.5f * (*ol + *or_), p2 = sh_ph + 0.5f >= 1.0f ? sh_ph - 0.5f : sh_ph + 0.5f;
        const float w1 = 1.0f - fm_fabsf(2.0f * sh_ph - 1.0f), w2 = 1.0f - fm_fabsf(2.0f * p2 - 1.0f);
        sh_dc += 0.0142f * (m - sh_dc);           /* a one-pole high-pass, ~100 Hz, before the shifter */
        sh_buf[sh_w] = m - sh_dc;
        rv_shim_fb = fm_flush((sh_tap((1.0f - sh_ph) * SH_W + 2.0f) * w1 + sh_tap((1.0f - p2) * SH_W + 2.0f) * w2) * rv_shim);
        sh_ph += 1.0f / SH_W;
        if (sh_ph >= 1.0f)
            sh_ph -= 1.0f;
        if (++sh_w >= SH_N)
            sh_w = 0;
        *ol += rv_shim_fb * 0.7f;                 /* and heard, the octave up, in the tail */
        *or_ += rv_shim_fb * 0.7f;
    }
}

/* The reverb as a job. The input is written to the predelay line a chunk at a time (render_chunk); the tank
 * reads it PRE_D samples old, so a chunk's tank needs none of that chunk's input: it can start with the chunk and run
 * on the other core (en_core2_attach) while this one renders the voices, the drums and the echoes. Same job, same
 * result, whichever core runs it. The line's slots a job reads and the slots being written are apart (PRE_LP). */
#define RV_MAX 256
typedef struct { int n, r0; int fm_on; uint32_t fm_w, pad_w; int bass; } rv_job_t;   /* bass: the job renders the drone and the acid too; pad_w: where the pad's ring is written */
static rv_job_t rv_job;
/* The pad reaches the mix a chunk late (PAD_D frames), as the DX voices do: the job writes this ring and the first core reads it a chunk on, so it
 * never waits for the pad. (Until 0.14.4 it waited at its third stage, 1.2 ms into the chunk, a time the other core could not meet with the chorus
 * to do; the balancer then ran the chorus on the first core, 250-330 us a chunk in most genres, while the other core sat at 30 %.) */
#define PAD_R 512
#define PAD_D 256
static float pad_ring[3][PAD_R] EN_POOL;         /* left, right (after the chorus), the dry sum (the sends' source) */
static uint32_t pad_ctr;                         /* frames the first core has taken from the ring */
static void pad_ring_clear(uint32_t w, uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        const uint32_t q = (w + j) & (PAD_R - 1);
        pad_ring[0][q] = pad_ring[1][q] = pad_ring[2][q] = 0.0f;
    }
}
static float rv_wl[RV_MAX] EN_POOL, rv_wr[RV_MAX] EN_POOL;           /* the tank's output for the chunk */
static int (*c2_submit)(void (*)(void *), void *);
static int (*c2_join)(void);
static void (*c2_fence)(void);
static int (*c2_alive)(void);
uint32_t en_c2_jobs, en_c2_lost;
void en_core2_attach(int (*submit)(void (*)(void *), void *), int (*join)(void), void (*fence)(void), int (*alive)(void))
{
    c2_submit = submit;
    c2_join = join;
    c2_fence = fence;
    c2_alive = alive;
}
volatile uint8_t en_chorus_c0;                   /* the pad's chorus is run by the first core (set when it has time to spare and the other has not) */
static int8_t bal_force = -1;                    /* tests: -1 as it decides, else the level */
static uint8_t bal_lvl = 1;                      /* where the work runs: 1 the usual (the pad, its chorus, the reverb and the DX voices on the other core); 2 the drone and the acid on the other core as well (0, the chorus on the first core, is gone since 0.14.4) */
static uint32_t bal_wait, bal_tot, bal_dwell, bal_block, bal_up_t, bal_back = 40u;               /* the first core's waiting for the other, and its chunks' time, in ticks since the last decision */
volatile uint8_t en_bass_c1;
static void bal_apply(int l)
{
    if (l < 1)                                  /* level 0 (the chorus on the first core) is gone since 0.14.4: the pad's ring means the first core never waits for it */
        l = 1;
    bal_lvl = (uint8_t)l;
    en_chorus_c0 = 0;
    en_bass_c1 = (uint8_t)(l == 2);
}
void en_balance_force(int v) { bal_force = (int8_t)v; }
static float bass_o[RV_MAX] EN_POOL, acid_o[RV_MAX] EN_POOL, gg_v[RV_MAX] EN_POOL;   /* the drone's and the acid's samples for the chunk, and the gate's gain per sample */
static float bass_duck;                          /* the sidechain's envelope as the chunk began (what the drone's filter follows: the kick moves it later in the chunk) */
static volatile uint32_t stage_done, stage2_done, stage3_done;   /* the job's first stage (the pad) is done: its outputs may be read; the second (the drone, the acid); the third (the reverb's tank) */
static void render_pad(uint32_t n);
static void pad_publish(uint32_t w, uint32_t n);
static EN_HOT void render_bass(uint32_t n);
static void render_acid(uint32_t n);
static void reverb_job(void *p)
{
    const rv_job_t *c = (const rv_job_t *)p;
    const int16_t *pre = dl[L_PRE].b;
    const int np = dl[L_PRE].n;
    int r = c->r0, j;
    for (j = 0; j < c->n; j++) {
        reverb_tank((float)pre[r] * (1.0f / RV_Q), &rv_wl[j], &rv_wr[j]);
        if (++r >= np)
            r = 0;
    }
}
static void fm_job(const rv_job_t *c)           /* the DX voices' samples for this chunk, into the ring (they are played a chunk later) */
{
    int j;
    if (!c->fm_on) {                             /* not the pluck's sound: the voices let go, nothing sounds */
        for (j = 0; j < FM_NV; j++)
            fmx[j].used = 0;
        for (j = 0; j < c->n; j++)
            fm_fifo[0][(c->fm_w + (uint32_t)j) & (FM_R - 1)] = fm_fifo[1][(c->fm_w + (uint32_t)j) & (FM_R - 1)] = 0.0f;
        return;
    }
    for (j = 0; j < c->n; j++) {
        const uint32_t q = (c->fm_w + (uint32_t)j) & (FM_R - 1);
        fm_next(&fm_fifo[0][q], &fm_fifo[1][q]);
    }
}
/* what the other core does in a chunk: the pad's voices (the stage the first core waits for, before it mixes), then the reverb's tank (the first core needs its
 * output at the end of the chunk), then the DX voices (needed a chunk on, so nothing waits for them) */
static void chunk_job(void *p)
{
    /* in the order the first core needs them (0.14.5): the drone and the acid first if they are this core's (wanted after the drums, about 1.5 ms into
     * the chunk), then the tank (wanted before the master, about 3 ms in), then the pad and the DX voices, which are both for the next chunk. With the
     * pad first, the first core waited 80-390 us a chunk for the tank (0.14.4's log). */
    if (((const rv_job_t *)p)->bass) {
        EN_HOT_CALL(render_bass)((uint32_t)((const rv_job_t *)p)->n);
        render_acid((uint32_t)((const rv_job_t *)p)->n);
        if (c2_fence)
            c2_fence();
        stage2_done = 1;
    }
    reverb_job(p);
    if (c2_fence)
        c2_fence();
    stage3_done = 1;                            /* the tank's output may be read: the first core goes on to its master while the pad and the DX voices render */
    render_pad((uint32_t)((const rv_job_t *)p)->n);
    pad_publish(((const rv_job_t *)p)->pad_w, (uint32_t)((const rv_job_t *)p)->n);   /* into the ring: the first core takes it a chunk on */
    if (c2_fence)
        c2_fence();
    stage_done = 1;
    fm_job((const rv_job_t *)p);
}

static void plate_init(void)
{
    int16_t *p = pl_buf;
    int k, i;
    for (k = 0; k < L_N; k++) {
        dl[k].b = p;
        dl[k].n = DL_LEN[k];
        dl[k].i = 0;
        p += DL_LEN[k];
    }
    for (i = 0; i < DL_TOTAL; i++)
        pl_buf[i] = 0;
    pl_bw = pl_damp_l = pl_damp_r = sh_dc = 0.0f;
    lfo_s = 0.0f;
    lfo_c = 1.0f;
}

