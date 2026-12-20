/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* --------------------------------------------------------- performance FX --- */
/* Held effects (en_fx). The master is recorded, always, into a ring of 0.95 s (22.05 kHz, stereo:
 * a half note at 126 BPM; the pool holds no more beside the reverb, the tape and the screen's canvas), which three of them play back instead of the live mix while the engine
 * runs on underneath, in time:
 *   beat repeat   from the press, the last whole 1/2 .. 1/32 note of the grid looped, each time round from a grid line (the shortest
 *                 held wins; the ring stops recording while it loops);
 *   reverse       the ring played backwards from now (stopped recording);
 *   tape stop     the live mix slowing to a stop over a beat (still recording, read behind), back on the beat after it is let go.
 * Every effect starts the moment its key goes down; only the way out lands on the grid.
 * The rest shape the live mix: mute and solo for six tracks (5 ms ramps), a low-pass and a high-pass
 * closing in over half a second, a trance gate on the synths (1/16, 1/8), an echo throw (everything
 * into the tape echo, its feedback up), a crusher (5.5 kHz, 5 bits), and a drum fill (the pulse's). */
#define RB_N 21000
static int16_t rb[RB_N * 2] EN_POOL;
static uint32_t rb_w;                            /* frames written (they wrap: an index is taken mod RB_N) */
static uint32_t rb_wi;                           /* rb_w mod RB_N, kept by counting (no division in the audio path) */
static uint32_t bm_sm;                           /* bm_start mod RB_N, set with it (SETSTART) */
static uint8_t rb_odd;
static float rb_hl, rb_hr;                       /* the first sample of each pair, waiting for the second */
static uint32_t rb_idle;                         /* samples since the ring last recorded (it holds still under a repeat, a reverse, a freeze ..) */
static float grid_phase(float unit, float back)  /* samples from the last line of a grid of unit samples (a whole number of them to the bar) to back
                                                  * samples ago; 0 when the engine is stopped */
{
    const float pos = (float)en_drum_pos * step_len + fm_minf((float)step_t, step_len) - back, x = pos / unit;
    int k = (int)x;
    if (!en_playing)
        return 0.0f;
    k -= (float)k > x;                          /* (the floor, for a time before the bar's start) */
    return pos - (float)k * unit;
}
static uint32_t fx_rng = 0x2545F491u;            /* the effects' own random stream: what they pick never moves the music's (frand) */
static float fx_frand(void)
{
    fx_rng ^= fx_rng << 13;
    fx_rng ^= fx_rng >> 17;
    fx_rng ^= fx_rng << 5;
    return (float)(fx_rng >> 8) * (1.0f / 16777216.0f);
}
static uint64_t fx_req;
enum { BM_LIVE, BM_RPT, BM_REV, BM_STOP, BM_SCAT, BM_VAR, BM_SCR, BM_GRN, BM_RVS, BM_FLX };
static int bmode, brate = -1;                    /* the ring's mode; the repeat's rate (FX_RPT2 ..) */
/* the repeat's settings (the Repeat page, 0.14.10): the read's speed (the pitch, climbing to its target over four beats held), the gain (a decay
 * each time round), the gate's share of the slice, the slip refresh (the slice is the newest again each beat or bar, the ring writing on under it) */
static float rp_rate = 1.0f, rp_gain = 1.0f, rp_step = 1.0f, rp_gatef = 1.0f, rp_t, rp_pos, rp_pit;   /* rp_t: beats held; rp_pos: the place in the repeat's interval (output samples); rp_pit: the pitch asked, semitones */
static uint8_t rp_ref, rp_ok;                    /* the refresh asked for; the ring long enough for it with this slice */
static uint32_t bm_start;                        /* the frame the reading counts from */
static float bm_off, bm_len, bm_speed, bm_mix, bm_mix1, bm_tgt;   /* samples from bm_start; the slice; 0 live .. 1 ring (bm_mix1: its first glide) */
static float trk_g[EN_NTRACK] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
             trk_g1[EN_NTRACK] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
static float tg_inv = 1.0f / 256.0f;             /* 1 / the chunk: the tracks' gains ramp across it */
#define TG(t, j) (trk_g[t] + (trk_g1[t] - trk_g[t]) * (float)(j) * tg_inv)
#define TR_KICK EN_TR_KICK
#define TR_HATS EN_TR_HATS
#define TR_SNARE EN_TR_SNARE                     /* snare and clap */
#define TR_PERC EN_TR_PERC
#define TR_DRONE EN_TR_DRONE
#define TR_ACID EN_TR_ACID
#define TR_PAD EN_TR_PAD                         /* pad and vinyl */
#define TR_CM EN_TR_PLUCK                        /* the counter-melody */
static uint8_t trk_mute, trk_solo;               /* latched (en_trk), a bit a track */
static const uint8_t MIX_DRUMS[] = DK_MIX_DRUMS_TABLE;   /* the MIX fader's drums, a bit a track, by style */
STYLE_ROWS(MIX_DRUMS);
static float mix_drums = 1.0f, mix_tonal = 1.0f;  /* the MIX fader's gains (en_mix) */
#ifdef EN_HOST
int en_trk_gain(int t) { return (unsigned)t < EN_NTRACK ? (int)(trk_g1[t] * 100.0f + 0.5f) : 0; }
int en_mix_gain(int t) { return (unsigned)t < EN_NTRACK ? (int)((MIX_DRUMS[sty(PS_MIX)] >> t & 1u ? mix_drums : mix_tonal) * 100.0f + 0.5f) : 0; }
int en_deg(void) { return deg; }
int en_bass_line_playing(void) { return blr_on; }
#endif
static uint16_t gx_pat = 0x5249;                 /* the pattern gate: steps 0 3 6 9 12 14 open (3+3+3+3+2+2) */
const int16_t EN_FXS_DEF[EN_NFXS] = EN_FXS_DEFAULTS;
static volatile int16_t fxs_v[EN_NFXS] = EN_FXS_DEFAULTS;   /* the effects' settings (en_fxs) */
static float gate_f[EN_NTRACK] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};   /* the pattern gate's gain a track */
static float throw_tail, throw_hold;              /* the throw's feedback held after it is let go (0..1), and the seconds before it falls */
static float lp_amt, hp_amt, lp_w, hp_w, lp_s[4], hp_s[4], lp_c[4], hp_c[4], lp_cd[3], hp_cd[3], throw_amt, throw_key, crush_l, crush_r, gate_g = 1.0f;
static uint32_t lp_left, hp_left;               /* the samples left in the filter keys' corner glides */
static int crush_n;
/* tape, flanger and phaser, on the master after the filters: a tape's wow and flutter (a short delay, its
 * time wobbling) with a little saturation and a duller top; a flanger (a short delay, its time swept, with
 * feedback); a phaser (four all-passes, their corner swept, left and right a quarter turn apart). Each
 * fades in and out (~80 ms) and does nothing, and costs nothing, while it is off. */
#define MOD_N 512
static float tp_buf[2][MOD_N], fl_buf[2][MOD_N];
static uint32_t mod_w;
static float vin_m, roll_t, riser_amt, wash_e;   /* vinyl in; the roll's time held (beats); the build; the wash's total */
static float sw_m, sw_s[2][2], sw_c[4], sw_s2[2][2], sw_c2[4];
static float tk_m, tk_c[2][4], tk_s[2][2][2], wh_m, wh_c[4], wh_s[2][2], wh_env;   /* talk (two formants a channel), wah */
static uint32_t wh_cnt;   /* (the second: the resonant spike, for the band-pass) */
static float rm_m, rm_ph, rm_inc, rm_wet;   /* the ring mod: its fade, phase, step and share */   /* the sweep: its fade, its two filters' states, its coefficients */
static float rl_gain = 1.0f, tp_wd, tp_fd, tp_drive = 1.5f, tp_idrive = 1.0f / 1.5f, fl_inv = 1.0f, tp_k = 0.55f, rs_inv, rs_filt, rs_wash, rs_echo;   /* the roll's swell; the tape's; the riser's */
static float vn_amp = 1.0f;
static float ph_k0, ph_k1;                      /* the phaser's mix, as constants for the chunk: dry and wet shares (0.88 of them) */
static float ph_fbk, ph_wet, fl_inc, fl_rng, fl_fbk, fl_wet, vn_g, vn_pop, vn_pb, vn_pc, vn_hiss;   /* the settings, as the render uses them */
static void vn_rate(float pps)                   /* the vinyl's pops a second: the chances the render reads, and how loud each is (over 10 a second, quieter by the square root) */
{
    vn_pop = pps * (1.0f / EN_SR);
    vn_pb = 4.0f * VN_BURST * vn_pop;           /* (the two moods' odds at each fourth step) */
    vn_pc = 4.0f * VN_CALM * vn_pop;
    vn_amp = pps > 10.0f ? fm_sqrtf(10.0f / pps) : 1.0f;
}
static inline float soft_sat(float x)           /* ~tanh: x (27 + x^2) / (27 + 9 x^2), held at +-3 (where it reaches 1) */
{
    x = x > 3.0f ? 3.0f : x < -3.0f ? -3.0f : x;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static float tp_d = 150.0f, tp_dd, fl_d = 10.0f, fl_dd;   /* the tape's and the flanger's delay now, and its step a sample */
static float tp_m, fl_m, ph_m, tp_ph, tp_ph2, fl_ph, ph_ph, tp_lp[2], ph_z[2][4], ph_fb[2], ph_a[2];
/* the FX knobs (en_fxk): filter -50..50 (a DJ filter: low-pass to the left, high-pass to the right), crush,
 * throw (the whole mix into the echo), wash (the whole mix into the reverb), each 0..100. They are the
 * performer's, not a piece's: they start neutral and are not stored. The smoothed values follow them. */
static volatile int16_t fxk_v[EN_NFXK];
static float lpk_s, hpk_s, crk_s, thk_s, wash_s;
static float lp_amt_e, hp_amt_e;                 /* the filters' amounts: the key's or the knob's, the higher */
static float cr_lv = 2048.0f, cr_wet;
static int cr_hold = 1;
static const float RPT_BEATS[9] = {2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 0.25f, 0.125f, 1.0f / 3.0f, 1.0f / 6.0f, 0.0625f};   /* (the 7th and 8th: triplets; the last, 1/64, only the roll reaches) */
const char *const EN_FX_NAME[EN_NFX] = {
    [FX_RPT2] = "Rpt 1/2", "Rpt 1/4", "Rpt 1/6", "Rpt 1/8", "Rpt 1/16", "Rpt 1/32", "Reverse", "Tape stop",
    "Mute kick", "Mute hats", "Mute snare", "Mute perc", "Low-pass", "High-pass",
    "Gate 1/16", "Gate 1/8", "Gate pattern", "Echo throw", "Fill", "Phaser", "Flanger", "Tape", "Roll", "Pump", "Riser", "Vinyl", "Scatter", "Brake", "Spin back", "Half time", "Sweep", "Scratch", "Freeze", "Rev swell", "Ring mod", "Rpt 1/8T", "Rpt 1/16T",
    "Flex Beat", [FX_SUBOUT] = "Sub out", "Spiral", "Splash", "", "", "", "", "", "", "", "", "", "", "", "Talk", "Wah", "Hat roll", "Hat trip", "Snr roll", "Flam", "Dbl kick"};

/* The ring's fades: 5 ms, a quarter cycle of a 50 Hz sub, so a slice starts and stops on the sub without a click. A short slice fades over a
 * quarter of itself. */
#define RING_EDGE (0.005f * EN_SR)
#define RING_GLIDE (2.0f / RING_EDGE)          /* two of these in a row cross in about RING_EDGE */
static float ring_edge_inv = 1.0f / RING_EDGE;
static void ring_edge_for(float len) { ring_edge_inv = 1.0f / fm_minf(RING_EDGE, fm_maxf(len * 0.25f, 1.0f)); }
static inline float ease(float x) { return x * x * (3.0f - 2.0f * x); }   /* 0..1 as an S: a fade with no corner at either end (a corner ticks) */
/* An SVF's coefficients: from c to to over n samples, then held there (*left counts the samples down). control() runs once per 128 frames or
 * more, and the chunks until the next one may add up to more than n: a glide that went on stepping would overshoot, further each time, until
 * the filter blew up. */
static void corner_glide(float *c, float *step, uint32_t *left, const float *to, int jump, uint32_t n)
{
    int k;
    for (k = 0; k < 3; k++) {
        if (jump)
            c[k] = to[k];
        step[k] = jump ? 0.0f : (to[k] - c[k]) / (float)n;
    }
    c[3] = to[3];
    *left = jump ? 0u : n;
}
EN_INL void corner_step(float *c, const float *step, uint32_t *left)   /* one sample of a glide */
{
    if (*left) {
        c[0] += step[0], c[1] += step[1], c[2] += step[2];
        --*left;
    }
}
static void filter_corners(uint32_t n)         /* once a chunk: the filter keys' corners glide across it to where the amounts ask (a corner
                                                 * that jumps ticks); a filter starting from rest starts there */
{
    float c[4];
    if (lp_amt_e > 0.0f)                        /* 16 kHz down to ~250 Hz */
        svf_coefs(c, 16000.0f * fm_exp2f(-6.0f * lp_amt_e), 0.8f);
    corner_glide(lp_c, lp_cd, &lp_left, lp_amt_e > 0.0f ? c : lp_c, lp_w <= 0.0f, n);
    if (hp_amt_e > 0.0f)                        /* 20 Hz up to ~1.6 kHz */
        svf_coefs(c, 20.0f * fm_exp2f(6.3f * hp_amt_e), 0.8f);
    corner_glide(hp_c, hp_cd, &hp_left, hp_amt_e > 0.0f ? c : hp_c, hp_w <= 0.0f, n);
}

static void rpt_engage(int r)                   /* the last whole step of the repeat's grid (a 1/8: the eighth that ended last), looped on the grid: it
                                                 * plays from where now sits in its step, so each time round starts on a grid line */
{
    const float avail = (float)(RB_N - 8) * 2.0f, idle = (float)rb_idle;   /* (the ring's newest frame is idle samples old: it holds still under a loop) */
    const int asked = r;
    float len = RPT_BEATS[r] * 4.0f * step_len, end = grid_phase(len, idle), ph;   /* end: from the slice's end to the ring's newest frame */
    while (len + end > avail && r < 5) {        /* too long for the ring: the next shorter, in time */
        len = RPT_BEATS[++r] * 4.0f * step_len;
        end = grid_phase(len, idle);
    }
    if (len + end > avail) {                    /* (no grid step fits: the newest stretch the ring holds) */
        len = fm_minf(len, avail);
        end = 0.0f;
    }
    ph = grid_phase(len, 0.0f);
    if (bmode != BM_RPT)
        rp_t = 0.0f;                            /* a fresh repeat: the pitch's climb starts over (a roll's next stage, or a refresh, carries it on) */
    bmode = BM_RPT;
    brate = asked;                              /* (the rate held, even when the ring took a shorter one: fx_control engages again only on a change) */
    bm_len = len;
    ring_edge_for(len);
    bm_start = rb_w - (uint32_t)((len + end) * 0.5f + 0.5f), bm_sm = bm_start % RB_N;
    bm_tgt = 1.0f;
    rp_gain = 1.0f;
    rp_pos = ph;
    rp_rate = rp_pit != 0.0f ? fm_exp2f(rp_pit * fm_minf(rp_t * 0.25f, 1.0f) * (1.0f / 12.0f)) : 1.0f;   /* at the pitch the climb has reached */
    bm_off = ph * rp_rate;
}

static void rpt_refresh(int st)                 /* on a sixteenth: a repeat with Refresh on takes the newest slice again each beat (or bar); the pitch's climb goes on */
{
    if (bmode == BM_RPT && rp_ref && rp_ok && (rp_ref == 2 ? st == 0 : (st & 3) == 0))
        rpt_engage(brate);                      /* (the climb goes on: rpt_engage keeps rp_t while a repeat is running) */
}

static inline void rb_read_from(uint32_t sm, float off, float *l, float *r)   /* off samples (44.1 kHz) after the ring index sm (before it, if negative) */
{
    float f = off * 0.5f, t;
    int32_t k = (int32_t)f, i;
    uint32_t i0, i1;
    if (f < 0.0f && (float)k != f)
        k--;
    t = f - (float)k;
    i = (int32_t)sm + k;                        /* (k is within one ring either way: one step brings it home) */
    i += i < 0 ? (int32_t)RB_N : i >= (int32_t)RB_N ? -(int32_t)RB_N : 0;
    i0 = (uint32_t)i;
    i1 = i0 + 1u == RB_N ? 0u : i0 + 1u;
    *l = ((float)rb[2 * i0] + ((float)rb[2 * i1] - (float)rb[2 * i0]) * t) * (1.0f / 12000.0f);
    *r = ((float)rb[2 * i0 + 1] + ((float)rb[2 * i1 + 1] - (float)rb[2 * i0 + 1]) * t) * (1.0f / 12000.0f);
}
static inline void rb_read(float off, float *l, float *r) { rb_read_from(bm_sm, off, l, r); }   /* off samples (44.1 kHz) after bm_start */

/* the master's spectrum, for the screen (the UI asks, fifteen times a second): the last 512 frames of the ring (22.05 kHz; about 23 ms),
 * windowed, then nb bands from 70 Hz to 10 kHz, spaced like notes, each a Goertzel filter: ~12k multiply-adds a call. out: 0 .. 1 (a dB
 * scale, tilted up towards the top as music falls away there). It reads the ring the repeat and scratch effects hold still, and zero while stopped. */
void en_spectrum(float *out, int nb)
{
    enum { N = 512 };
    static float x[N];
    int i, k;
    if (!en_playing) {
        for (k = 0; k < nb; k++)
            out[k] = 0.0f;
        return;
    }
    {
        uint32_t idx = rb_wi;
        for (i = N - 1; i >= 0; i--) {                      /* oldest first */
            const uint32_t j = idx == 0u ? RB_N - 1u : idx - 1u;
            idx = j;
            x[i] = ((float)rb[2 * j] + (float)rb[2 * j + 1]) * (0.5f / 12000.0f) * (0.5f - 0.5f * fm_cosf(FM_TWO_PI * (float)i * (1.0f / (float)N)));
        }
    }
    for (k = 0; k < nb; k++) {
        const float f = 70.0f * fm_exp2f((float)k * (7.1f / (float)(nb > 1 ? nb - 1 : 1))), cf = 2.0f * fm_cosf(FM_TWO_PI * f * (1.0f / 22050.0f));
        float s1 = 0.0f, s2 = 0.0f, p, db;
        for (i = 0; i < N; i++) {
            const float s0 = x[i] + cf * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        p = s1 * s1 + s2 * s2 - cf * s1 * s2;
        db = 10.0f * 0.30103f * fm_log2f(p * (4.0f / ((float)N * (float)N)) + 1e-9f);   /* amplitude in dB (a full-scale sine ~ 0) */
        out[k] = fm_clampf((db + 56.0f + (float)k * (18.0f / (float)(nb > 1 ? nb - 1 : 1))) * (1.0f / 50.0f), 0.0f, 1.0f);
    }
}

static inline void rb_write(float l, float r)
{
    if (!rb_odd) {
        rb_hl = l;
        rb_hr = r;
        rb_odd = 1;
        return;
    }
    rb_odd = 0;
    {
        uint32_t i = rb_wi;
        rb[2 * i] = s16(0.5f * (rb_hl + l));
        rb[2 * i + 1] = s16(0.5f * (rb_hr + r));
        rb_w++;
        rb_wi = i + 1u == RB_N ? 0u : i + 1u;
    }
}

/* the scatter: the last few slices (a sixteenth each, or a half or a double) of the ring, played again slice by
 * slice: the first as it was, the rest by chance another, some backwards.
 * It starts at the press, the slices the last whole ones of their grid, each played from a grid line. */
static float sc_pos, sc_len, sc_off;
static int sc_n, sc_rev;
static uint32_t sc_k;
static void scat_pick(void)
{
    const float chaos = (float)fxs_v[EN_FXS_SC_CHAOS] * 0.01f, rev = (float)fxs_v[EN_FXS_SC_REV] * 0.01f;
    int src = (int)(sc_k % (uint32_t)sc_n);
    if (src && fx_frand() < chaos)
        src = (int)(fx_frand() * (float)sc_n) % sc_n;
    sc_rev = src && fx_frand() < rev;
    sc_off = (float)src * sc_len;
    sc_pos = 0.0f;
    sc_k++;
}
static void scat_engage(void)
{
    static const float SZ[3] = {0.5f, 1.0f, 2.0f};
    const float sl = fm_maxf(step_len * SZ[(int)fm_clampf((float)fxs_v[EN_FXS_SC_SIZE], 0.0f, 2.0f)], 64.0f), avail = (float)(RB_N - 8) * 2.0f;
    int n = (int)fm_clampf((float)fxs_v[EN_FXS_SC_LEN], 2.0f, 8.0f);
    float end = grid_phase(sl, (float)rb_idle);  /* from the last slice's end to the ring's newest frame */
    while (n > 2 && (float)n * sl + end > avail)
        n--;
    if ((float)n * sl + end > avail)
        end = 0.0f;
    sc_n = n;
    sc_len = sl;
    sc_k = 0;
    bmode = BM_SCAT;
    bm_start = rb_w - (uint32_t)(((float)n * sl + end) * 0.5f + 0.5f), bm_sm = bm_start % RB_N;
    bm_tgt = 1.0f;
    scat_pick();
    sc_pos = grid_phase(sl, 0.0f);              /* the first slice from where now sits in its step */
}

/* FLEX BEAT (after the MPC's): one-bar patterns that rework the last stretch of the music (the ring: up to eight sixteenths) on the grid.
 * Each of the sixteen steps plays a slice (e: 0 the sixteenth just gone, 1 the one before, .. 7), or the live mix (15), muted, backwards,
 * or cut in two / four / eight and repeated (a stutter). Quantize: off (the next sixteenth), beat, bar. One shot: the bar plays out and
 * it is over (en_flx_done counts them, for the UI to let a latched key go); loop: it goes on while it is held or latched. The ring is
 * frozen while it plays (as the scatter), the live mix goes on under the live steps. Mix: how much of the effect against the music. */
#define FL(e, r, m, d) ((uint8_t)((e) | (r) << 4 | (m) << 5 | (d) << 6))
#define FLP(e) FL(e, 0, 0, 0)                   /* slice e */
#define FLR(e) FL(e, 1, 0, 0)                   /* slice e backwards */
#define FLM FL(0, 0, 1, 0)                      /* muted */
#define FLV FL(15, 0, 0, 0)                     /* the live mix */
#define FLD(d) FL(0, 0, 0, d)                   /* the last sixteenth cut in 2 (1), 4 (2), 8 (3) and repeated */
static const uint8_t FLEX[EN_NFLEX][16] = {
    /* 1 BEAT RPT */ {FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0)},
    /* 2 HALF RPT */ {FL(7, 0, 0, 0), FL(6, 0, 0, 0), FL(5, 0, 0, 0), FL(4, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(7, 0, 0, 0), FL(6, 0, 0, 0), FL(5, 0, 0, 0), FL(4, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0)},
    /* 3 BEAT REV */ {FL(0, 1, 0, 0), FL(1, 1, 0, 0), FL(2, 1, 0, 0), FL(3, 1, 0, 0), FL(0, 1, 0, 0), FL(1, 1, 0, 0), FL(2, 1, 0, 0), FL(3, 1, 0, 0), FL(0, 1, 0, 0), FL(1, 1, 0, 0), FL(2, 1, 0, 0), FL(3, 1, 0, 0), FL(0, 1, 0, 0), FL(1, 1, 0, 0), FL(2, 1, 0, 0), FL(3, 1, 0, 0)},
    /* 4 SKIP */ {FL(3, 0, 0, 0), FL(0, 0, 1, 0), FL(1, 0, 0, 0), FL(0, 0, 1, 0), FL(3, 0, 0, 0), FL(0, 0, 1, 0), FL(1, 0, 0, 0), FL(0, 0, 1, 0), FL(3, 0, 0, 0), FL(0, 0, 1, 0), FL(1, 0, 0, 0), FL(0, 0, 1, 0), FL(3, 0, 0, 0), FL(0, 0, 1, 0), FL(1, 0, 0, 0), FL(0, 0, 1, 0)},
    /* 5 TRANCE */ {FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0)},
    /* 6 GATE 8 */ {FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0)},
    /* 7 DOUBLE */ {FL(3, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 0, 0, 0), FL(3, 0, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 0, 0, 0)},
    /* 8 SHUFFLE */ {FL(1, 0, 0, 0), FL(3, 0, 0, 0), FL(0, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(3, 0, 0, 0), FL(0, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(3, 0, 0, 0), FL(0, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(3, 0, 0, 0), FL(0, 0, 0, 0), FL(2, 0, 0, 0)},
    /* 9 BACK-FWD */ {FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 1, 0, 0), FL(1, 1, 0, 0), FL(2, 1, 0, 0), FL(3, 1, 0, 0), FL(3, 0, 0, 0), FL(2, 0, 0, 0), FL(1, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 1, 0, 0), FL(1, 1, 0, 0), FL(2, 1, 0, 0), FL(3, 1, 0, 0)},
    /* 10 ROLL OUT */ {FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(0, 0, 0, 1), FL(0, 0, 0, 1), FL(0, 0, 0, 1), FL(0, 0, 0, 1)},
    /* 11 BUILD */ {FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 0, 0, 0), FL(0, 0, 0, 1), FL(0, 0, 0, 1), FL(0, 0, 0, 2), FL(0, 0, 0, 2)},
    /* 12 SCRATCH */ {FL(1, 0, 0, 0), FL(1, 1, 0, 0), FL(1, 0, 0, 0), FL(1, 1, 0, 0), FL(0, 0, 0, 0), FL(0, 1, 0, 0), FL(0, 0, 0, 0), FL(0, 1, 0, 0), FL(1, 0, 0, 0), FL(1, 1, 0, 0), FL(1, 0, 0, 0), FL(1, 1, 0, 0), FL(0, 0, 0, 0), FL(0, 1, 0, 0), FL(0, 0, 0, 0), FL(0, 1, 0, 0)},
    /* 13 DROPOUT */ {FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(0, 0, 1, 0), FL(0, 0, 1, 0), FL(15, 0, 0, 0), FL(15, 0, 0, 0)},
    /* 14 JUMP BK */ {FLP(3), FLP(2), FLP(1), FLP(0), FLV, FLV, FLV, FLV, FLV, FLV, FLV, FLV, FLV, FLV, FLV, FLV},
    /* 15 HALVES */ {FLP(3), FLP(2), FLP(1), FLP(0), FLP(7), FLP(6), FLP(5), FLP(4), FLP(3), FLP(2), FLP(1), FLP(0), FLP(7), FLP(6), FLP(5), FLP(4)},
    /* 16 SWAP */ {FLP(6), FLP(7), FLP(4), FLP(5), FLP(2), FLP(3), FLP(0), FLP(1), FLP(6), FLP(7), FLP(4), FLP(5), FLP(2), FLP(3), FLP(0), FLP(1)},
    /* 17 MIRROR */ {FLP(7), FLP(6), FLP(5), FLP(4), FLR(0), FLR(1), FLR(2), FLR(3), FLP(7), FLP(6), FLP(5), FLP(4), FLR(0), FLR(1), FLR(2), FLR(3)},
    /* 18 LAG */ {FLP(7), FLP(6), FLP(5), FLP(4), FLM, FLP(3), FLP(2), FLP(1), FLP(0), FLP(7), FLP(6), FLP(5), FLP(4), FLM, FLP(3), FLP(2)},
    /* 19 SLOWMO */ {FLP(7), FLP(7), FLP(6), FLP(6), FLP(5), FLP(5), FLP(4), FLP(4), FLP(3), FLP(3), FLP(2), FLP(2), FLP(1), FLP(1), FLP(0), FLP(0)},
    /* 20 SKIP 3 */ {FLP(2), FLP(1), FLP(0), FLP(2), FLP(1), FLP(0), FLP(2), FLP(1), FLP(0), FLP(2), FLP(1), FLP(0), FLP(2), FLP(1), FLP(0), FLP(2)},
    /* 21 STUT UP */ {FLP(0), FLP(0), FLP(0), FLP(0), FLD(1), FLD(1), FLD(1), FLD(1), FLD(2), FLD(2), FLD(2), FLD(2), FLD(3), FLD(3), FLD(3), FLD(3)},
    /* 22 STUT DN */ {FLD(3), FLD(3), FLD(3), FLD(3), FLD(2), FLD(2), FLD(2), FLD(2), FLD(1), FLD(1), FLD(1), FLD(1), FLP(0), FLP(0), FLP(0), FLP(0)},
    /* 23 TRESILLO */ {FLP(0), FLM, FLM, FLP(0), FLM, FLM, FLP(0), FLM, FLP(0), FLM, FLM, FLP(0), FLM, FLM, FLP(0), FLM},
    /* 24 OFFBEAT */ {FLM, FLV, FLM, FLV, FLM, FLV, FLM, FLV, FLM, FLV, FLM, FLV, FLM, FLV, FLM, FLV},
    /* 25 CUT 4 */ {FLV, FLV, FLV, FLM, FLV, FLV, FLV, FLM, FLV, FLV, FLV, FLM, FLV, FLV, FLV, FLM},
    /* 26 REV 8 */ {FLR(0), FLR(1), FLR(2), FLR(3), FLR(4), FLR(5), FLR(6), FLR(7), FLR(0), FLR(1), FLR(2), FLR(3), FLR(4), FLR(5), FLR(6), FLR(7)},
    /* 27 HALF GAP */ {FLP(7), FLP(6), FLP(5), FLP(4), FLP(3), FLP(2), FLP(1), FLP(0), FLM, FLM, FLM, FLM, FLM, FLM, FLM, FLM},
};
#define FLEXMASK FXB(FX_FLEX)
static volatile uint8_t flx_sel;                /* the pattern the Flex bit plays (en_flex_select) */
void en_flex_select(int pat) { flx_sel = (uint8_t)((unsigned)pat < (unsigned)EN_NFLEX ? pat : 0); }
uint8_t en_flex_step(int pat, int step) { return FLEX[(unsigned)pat < (unsigned)EN_NFLEX ? pat : 0][step & 15]; }
volatile uint8_t en_flx_state;                  /* 0 idle, 1 armed (waiting for its time), 2 playing */
volatile uint32_t en_flx_done;                  /* one shots played out */
static uint8_t flx_arm, flx_active, flx_pat, flx_pos, flx_held, flx_wait_rel, flx_rev, flx_live, flx_mute, flx_phys;
static int flx_n;
static float flx_slice, flx_off, flx_sub, flx_p;
static void flx_load(void)                      /* the step's slice */
{
    const uint8_t b = FLEX[flx_pat][flx_pos & 15];
    const int e = b & 15, div = b >> 6 & 3;
    flx_mute = (b >> 5) & 1u;
    flx_rev = (b >> 4) & 1u;
    flx_live = e == 15;
    if (!flx_live) {
        flx_off = (float)(flx_n - 1 - (e * flx_n >> 3)) * flx_slice;   /* below 126 BPM fewer slices: the pattern's shape kept, coarser */
        flx_sub = fm_maxf(flx_slice / (float)(1 << div), 32.0f);
    }
    flx_p = 0.0f;
}
static void flx_engage(void)
{
    if (flx_active && bmode == BM_FLX) {        /* already playing: the next pattern, from its start */
        flx_pos = 0;
        flx_load();
        return;
    }
    flx_slice = fm_maxf(step_len, 64.0f);
    flx_n = (int)(((float)(RB_N - 8) * 2.0f) / flx_slice);
    flx_n = flx_n < 1 ? 1 : flx_n > 8 ? 8 : flx_n;
    bmode = BM_FLX;
    bm_start = rb_w - (uint32_t)((float)flx_n * flx_slice * 0.5f + 0.5f), bm_sm = bm_start % RB_N;
    bm_tgt = 0.01f * (float)fm_clampf((float)fxs_v[EN_FXS_FX_MIX], 0.0f, 100.0f);
    flx_pos = 0;
    flx_active = 1;
    en_flx_state = 2;
    flx_load();
}
static void flx_tick(int st)                    /* on every sixteenth */
{
    if (flx_active && bmode != BM_FLX) {        /* another effect took over */
        flx_active = 0;
        en_flx_state = flx_arm ? 1 : 0;
    }
    if (flx_active) {
        if (++flx_pos >= 16) {
            if ((fxs_v[EN_FXS_FX_MODE] == 1 && flx_held) || flx_phys) {   /* a loop while held or latched; a one shot too while the pad is held down by hand */
                flx_pos = 0;
            } else {                            /* the bar is over */
                flx_active = 0;
                bm_tgt = 0.0f;
                flx_wait_rel = flx_held;
                en_flx_done++;
                en_flx_state = flx_arm ? 1 : 0;
            }
        }
        if (flx_active)
            flx_load();
    }
    if (flx_arm) {
        const int q = (int)fm_clampf((float)fxs_v[EN_FXS_FX_QUANT], 0.0f, 2.0f);
        if (q == 0 || (q == 1 && (st & 3) == 0) || (q == 2 && st == 0)) {
            flx_pat = (uint8_t)(flx_arm - 1u);
            flx_arm = 0;
            flx_engage();
        }
    }
}

/* a brake, a spin-back, half time: the ring read at a rate that slides to its target (0; backwards; a half or less)
 * while the live mix goes on being written; a low-pass follows the rate down. Let go: the rate slides back to 1 and
 * the live mix returns on the next sixteenth. When the ring is used up, half time lets go by itself and starts again; a
 * brake or a spin-back is spent: it fades out and stays silent until it is let go, one for each press. */
static float vr_rate, vr_tgt, vr_c, vr_lp[2], vr_dull, vr_g = 1.0f;   /* vr_g: the spent fade */
#ifdef EN_HOST
static uint32_t vr_begun;                        /* the brakes, spin-backs and half times begun (en_ring_probe) */
#endif
static uint8_t vr_held, vr_spent;                /* a brake, a spin-back or half time held now (the press's own); the ring used up under it */
static void ring_leave(void)                    /* a brake, a spin-back or a tape stop let go: the live mix back (unless another effect has the ring now) */
{
    if (bmode == BM_VAR || bmode == BM_STOP)
        bm_tgt = 0.0f;
}
static int vr_which;
static float vr_time(float v, float base)       /* base * 2 ^ (v * 0.06) seconds, as a slide's coefficient */
{
    return 1.0f - fm_expf(-3.0f / (base * fm_exp2f(v * 0.06f) * EN_SR));
}
static void var_engage(int wh)
{
    bmode = BM_VAR;
#ifdef EN_HOST
    vr_begun++;
#endif
    bm_start = rb_w - 2u, bm_sm = bm_start % RB_N;
    bm_off = 0.0f;
    bm_tgt = 1.0f;
    vr_rate = 1.0f;
    vr_which = wh;
    vr_lp[0] = vr_lp[1] = 0.0f;
    vr_spent = 0;
    vr_g = 1.0f;
}
static void var_params(int wh)
{
    static const float HS[3] = {0.667f, 0.5f, 0.25f};
    if (wh == FX_HALF) {
        vr_tgt = HS[(int)fm_clampf((float)fxs_v[EN_FXS_HF_SPEED], 0.0f, 2.0f)];
        vr_c = vr_time((float)fxs_v[EN_FXS_HF_SLIDE], 0.02f);
        vr_dull = 0.0f;
    } else {
        vr_tgt = wh == FX_SPIN ? -(float)fxs_v[EN_FXS_BR_BACK] * 0.04f : 0.0f;
        vr_c = vr_time((float)fxs_v[EN_FXS_BR_TIME], 0.03f);
        vr_dull = (float)fxs_v[EN_FXS_BR_DULL] * 0.009f;
    }
}

/* the scratch: the ring's last stretch (a sixteenth up to half a note) read back and forth, the read point following a sine
 * (baby) or running forward and snapping back (pull); the speed it moves gives the pitch. */
static float scr_t, scr_w, scr_per;
static void scr_engage(void)
{
    static const float WIN[4] = {1.0f, 2.0f, 4.0f, 8.0f}, PER[4] = {4.0f, 2.0f, 1.0f, 0.5f};
    const float avail = (float)(RB_N - 8) * 2.0f;
    scr_w = fm_minf(fm_maxf(step_len * WIN[(int)fm_clampf((float)fxs_v[EN_FXS_SR_REACH], 0.0f, 3.0f)], 64.0f), avail);
    scr_per = fm_maxf(step_len * PER[(int)fm_clampf((float)fxs_v[EN_FXS_SR_EVERY], 0.0f, 3.0f)], 32.0f);
    scr_w = fm_minf(scr_w, scr_per * (fxs_v[EN_FXS_SR_STYLE] == 0 ? 0.8f : 0.6f));   /* the record never moves faster than ~2.5x: a shorter stroke, not a squeak */
    scr_t = 0.0f;
    bmode = BM_SCR;
    bm_start = rb_w - (uint32_t)(scr_w * 0.5f + 0.5f), bm_sm = bm_start % RB_N;
    bm_tgt = 1.0f;
}
/* the freeze: a stretch of the past (0.1 .. 0.85 s) held, and grains (20 .. 200 ms, one to four) drawn from it at random
 * places, each in a parabolic window, overlapping: a shimmering texture of the moment you froze. */
#define GN_MAX 4
static float gn_pos[GN_MAX], gn_st[GN_MAX], gn_len, gn_region, gn_scale;
static int gn_n;
static void gn_respawn(int i)
{
    gn_st[i] = fx_frand() * fm_maxf(gn_region - gn_len, 1.0f);   /* (its own stream: the music after a freeze is the same as without it) */
    gn_pos[i] = 0.0f;
}
static void grn_engage(void)
{
    const float frames = fm_minf((0.1f + 0.0075f * (float)fxs_v[EN_FXS_FZ_SPREAD]) * 22050.0f, (float)(RB_N - 8));
    int i;
    gn_region = frames * 2.0f;
    gn_len = fm_minf(20.0f * fm_exp2f((float)fxs_v[EN_FXS_FZ_SIZE] * 0.033f) * 44.1f, gn_region);
    gn_n = 1 + (int)fm_clampf((float)fxs_v[EN_FXS_FZ_GRAINS], 0.0f, 3.0f);
    gn_scale = 1.5f / fm_sqrtf((float)gn_n);
    bmode = BM_GRN;
    bm_start = rb_w - (uint32_t)frames, bm_sm = bm_start % RB_N;
    bm_tgt = 1.0f;
    for (i = 0; i < gn_n; i++) {
        gn_respawn(i);
        gn_pos[i] = gn_len * (float)i / (float)gn_n;    /* staggered */
    }
}
/* the reverse swell: the last stretch (about a half beat, a beat or two) played backwards once, rising in level, ending where it
 * began; under the live mix by its Mix. It starts at the press and ends on a beat: its length is the time to the beat line
 * nearest the length asked. One swell for each press. */
static float rv_pos, rv_len;
static uint8_t rv_held;
static void rvs_engage(void)
{
    static const float LEN[3] = {2.0f, 4.0f, 8.0f};    /* sixteenths */
    const float avail = (float)(RB_N - 8) * 2.0f, beat = 4.0f * step_len, asked = step_len * LEN[(int)fm_clampf((float)fxs_v[EN_FXS_RV_LEN], 0.0f, 2.0f)];
    float len = asked;
    if (en_playing) {
        const float to = beat - grid_phase(beat, 0.0f);   /* to the next beat */
        const int k = (int)((asked - to) / beat + 0.5f);
        len = to + (float)(k > 0 ? k : 0) * beat;
        if (len < asked * 0.5f)                 /* (the beat too near: the one after) */
            len += beat;
        while (len > avail && len > beat)       /* (longer than the ring holds: a beat less) */
            len -= beat;
    }
    rv_len = fm_minf(len, avail);
    rv_pos = rv_len - 1.0f;
    bmode = BM_RVS;
    bm_start = rb_w - (uint32_t)(rv_len * 0.5f + 0.5f), bm_sm = bm_start % RB_N;
    bm_tgt = 0.3f + 0.007f * (float)fxs_v[EN_FXS_RV_MIX];
}

/* the effects that play the ring (one at a time: the chain in fx_control picks), and the gates (one at a time too) */
#define FX_RING_BITS (FXB(FX_RPT2) | FXB(FX_RPT4) | FXB(FX_RPT6) | FXB(FX_RPT8) | FXB(FX_RPT16) | FXB(FX_RPT32) | FXB(FX_RPT8T) | FXB(FX_RPT16T) | \
                      FXB(FX_REV) | FXB(FX_STOP) | FXB(FX_ROLL) | FXB(FX_SCATTER) | FXB(FX_BRAKE) | FXB(FX_SPIN) | FXB(FX_HALF) |         \
                      FXB(FX_SCRATCH) | FXB(FX_FREEZE) | FXB(FX_RVSWELL) | FXB(FX_FLEX))
#define FX_GATE_BITS (FXB(FX_GATE16) | FXB(FX_GATE8) | FXB(FX_GATEX))
/* the drop systems' effects now: the build's, and the drop's in the bar before it. They give way to the effects the player holds (held,
 * en_fx's mask): a move on the ring (the stutter's repeat, the tape stop, the dropout's silent beat) to the player's effect on the ring,
 * the stutter's gate to the player's gate. The build's high-pass and riser are the player's own bits: both on is one effect. */
static uint64_t move_fx(uint64_t held, uint32_t *mute)
{
    const int st = (int)(en_drum_pos & 15u);
    const int drop_next = (sec == SEC_BUILD && sec_bars == 1) || (sec != SEC_GROOVE && sec_req >= EN_CMD_DROP + 1);
    uint64_t mv = 0;
    if (!en_playing)
        return 0;
    if (sec == SEC_BUILD) {
        if (build_move == EN_BM_SWEEP)
            mv |= FXB(FX_HP);                   /* the high-pass closing in over the build, the drop opening it */
        else if (build_move == EN_BM_RISER)
            mv |= FXB(FX_RISER);
        else if (build_move == EN_BM_STUTTER && sec_bars <= 2)
            mv |= sec_bars == 1 && st >= 8 ? FXB(FX_RPT16) : FXB(FX_GATE16);   /* the gate for two bars, the last half bar repeating */
    }                                           /* (SUBOUT, STRIP, CALL and CLOSE thin their tracks: ar_bar) */
    if (drop_next) {
        if (drop_move == EN_DM_DROPOUT && st >= 12)
            *mute = 0xFFu;                      /* the last beat silent, the tails ringing */
        else if (drop_move == EN_DM_TAPESTOP && st >= 8)
            mv |= FXB(FX_STOP);                 /* the last half bar winding down */
    }
    if (held & FX_RING_BITS) {
        mv &= ~FX_RING_BITS;
        *mute = 0;
    }
    if (held & FX_GATE_BITS)
        mv &= ~FX_GATE_BITS;
    return mv;
}

static void fx_control(uint32_t n)              /* once a chunk: what the held effects ask for */
{
    uint32_t move_mute = 0;
    const uint64_t m = fx_req | move_fx(fx_req, &move_mute);
    uint32_t solo = trk_solo,
             mute = trk_mute | (uint32_t)(m >> FX_MUTE_KICK & 1u) << EN_TR_KICK | (uint32_t)(m >> FX_MUTE_HATS & 1u) << EN_TR_HATS |
                    (uint32_t)(m >> FX_MUTE_SNARE & 1u) << EN_TR_SNARE | (uint32_t)(m >> FX_MUTE_PERC & 1u) << EN_TR_PERC |
                    move_mute;                  /* (DROPOUT's last beat) */
    float dt = (float)n * (1.0f / EN_SR);
    int t, want = -1;
    fx_on = m;
    en_trk_quiet = (uint8_t)(mute | ar_quiet() | (solo ? ~solo : 0u));
    {   /* the pattern gate: its loop's step now, open or closed, for each track it is on (gx_pat, the settings) */
        const uint32_t len = (uint32_t)fm_clampf((float)fxs_v[EN_FXS_GX_LEN], 2.0f, 16.0f), tg = (uint32_t)fxs_v[EN_FXS_GX_TGT];
        const int open = (int)(gx_pat >> ((sixteenth - 1u) % len) & 1u);
        const float closed = 1.0f - fm_clampf((float)fxs_v[EN_FXS_GX_DEPTH] * 0.01f, 0.0f, 1.0f);
        for (t = 0; t < EN_NTRACK; t++)
            gate_f[t] = (m >> FX_GATEX & 1u) && (tg >> t & 1u) && !open ? closed : 1.0f;
        kick_age += (float)n;
        if (m >> FX_PUMP & 1u) {                /* the pump: down on each period (or on each kick), back up over its release, on its tracks */
            static const uint8_t PER[4] = {8, 4, 2, 1};   /* sixteenths: 1/2 note, 1/4, 1/8, 1/16 */
            const int kk = fxs_v[EN_FXS_PM_RATE] >= 4;   /* Kick: it follows the kick, wherever the kicks are */
            const uint32_t per = PER[(int)fm_clampf((float)fxs_v[EN_FXS_PM_RATE], 0.0f, 3.0f)], pt = (uint32_t)fxs_v[EN_FXS_PM_TGT];
            const float ph = kk ? kick_age / (4.0f * step_len) : ((float)((sixteenth - 1u) % per) * step_len + (float)step_t) / ((float)per * step_len),
                        rel = 0.15f + 0.0085f * (float)fxs_v[EN_FXS_PM_REL], dp = (float)fxs_v[EN_FXS_PM_DEPTH] * 0.01f,
                        f = (1.0f - dp) + dp * fm_minf(ph / rel, 1.0f);
            for (t = 0; t < EN_NTRACK; t++)
                if (pt >> t & 1u)
                    gate_f[t] *= f;
        }
    }
    {   /* the intro: from Play the tracks come in one at a time over its length in the style's order (most: the pad from the first bar, then the hats,
         * perc, kick, snare, bass, pluck, acid), each over a seventh of it, so a set can be mixed in under a pad and a hat rather than everything at once */
        const int mix = sty(PS_MIX);
        const uint8_t *in_at = IN_AT[mix];
        float k = 1.0f;
        if (intro_len > 0 && en_playing) {
            if (intro_t < intro_len)
                intro_t += (int32_t)n;
            k = intro_t >= intro_len ? 1.0f : (float)intro_t / (float)intro_len;
        }
        en_intro_k = k;
        if (bloom_len > 0) {                    /* the bloom: the intro's order again, over its four bars, after the drop that never slams */
            if (sec != SEC_GROOVE || !en_playing)
                bloom_len = 0;
            else if ((bloom_t += (int32_t)n) >= bloom_len)
                bloom_len = 0;
            else
                k = fm_minf(k, (float)bloom_t / (float)bloom_len);
        }
        for (t = 0; t < EN_NTRACK; t++) {       /* mute and solo, and the MIX fader: 5 ms ramps */
            float tgt = (!(mute >> t & 1u) && (!solo || (solo >> t & 1u))) ? gate_f[t] : 0.0f, d = (float)n * (1.0f / 220.0f);
            tgt *= MIX_DRUMS[mix] >> t & 1u ? mix_drums : mix_tonal;
            if (k < 1.0f && in_at[t])
                tgt *= fm_clampf((k * 100.0f - (float)in_at[t]) * (1.0f / 14.0f), 0.0f, 1.0f);
            trk_g[t] = trk_g1[t];
            trk_g1[t] = trk_g[t] + fm_clampf(tgt - trk_g[t], -d, d);
        }
    }
    tg_inv = 1.0f / (float)n;
    lp_amt = fm_clampf(lp_amt + (m >> FX_LP & 1u ? dt * 2.0f : -dt * 6.0f), 0.0f, 1.0f);   /* in 0.5 s, out in 0.17 */
    if (sec == SEC_BUILD && build_move == EN_BM_CLOSE && sec_n > 0) {   /* CLOSE: the top closing over the whole build, the drop opening it */
        const float done = ((float)(sec_n - sec_bars) * 16.0f + (float)(en_drum_pos & 15u)) / ((float)sec_n * 16.0f);
        lp_amt = fm_maxf(lp_amt, 0.85f * done);
    }
    if (bloom_len > 0)                          /* the bloom: the top opening as the tracks come in */
        lp_amt = fm_maxf(lp_amt, 0.85f * (1.0f - (float)bloom_t / (float)bloom_len));
    hp_amt = fm_clampf(hp_amt + (m >> FX_HP & 1u ? dt * 2.0f : -dt * 40.0f), 0.0f, 1.0f);   /* in 0.5 s, out in 25 ms: the bass lands on the beat it is let go on */
    throw_key = fm_clampf(throw_key + (m >> FX_THROW & 1u ? dt * 60.0f : -dt * 60.0f), 0.0f, 1.0f);   /* the throw's send: open and shut in 17 ms */
    {   /* the throw's tail: let go, the send shuts but the feedback stays up for two echo periods, then falls back over four more, as a dub throw rings out */
        const float per = fm_maxf(echo_len * (1.0f / TAPE_SR), 0.05f);
        if (m >> FX_THROW & 1u) {
            throw_tail = 1.0f;
            throw_hold = 2.0f * per;
        } else if (throw_hold > 0.0f) {
            throw_hold -= dt;
        } else {
            throw_tail = fm_maxf(throw_tail - dt / (4.0f * per), 0.0f);
        }
    }
    vin_m += ((float)(uint32_t)(m >> FX_VINYL & 1u) - vin_m) * fm_minf(dt * 8.0f, 1.0f);   /* the vinyl: ~0.15 s */
    rs_inv = 1.0f / (fm_exp2f((float)fxs_v[EN_FXS_RS_TIME] * 0.036f));          /* 1 .. 12 s to the top (rises a second at a time) */
    if (riser_cut) {                            /* the drop: gone before the first hit */
        riser_amt = 0.0f;
        riser_cut = 0;
    }
    riser_amt = fm_clampf(riser_amt + (m >> FX_RISER & 1u ? dt * rs_inv : -dt * 2.0f), 0.0f, 1.0f);   /* (and 0.5 s down) */
    rs_filt = (float)fxs_v[EN_FXS_RS_FILT] * 0.009f;                             /* the high-pass: up to 0.9 */
    rs_wash = (float)fxs_v[EN_FXS_RS_WASH] * 0.005f;                             /* the reverb: up to 0.5 */
    rs_echo = (float)fxs_v[EN_FXS_RS_ECHO] * 0.007f;                             /* the echo: up to 0.7 */
    roll_t = m >> FX_ROLL & 1u ? roll_t + dt * EN_SR / (4.0f * step_len) : 0.0f;   /* beats held */
    {   /* the repeat's settings: the pitch climbs to its target over four beats held, a decay each time round, the gate's share, the slip refresh (only where the
         * ring outlasts a beat or a bar with this slice: 21000 frames at 22.05 kHz less the slice, against the time to the next refresh) */
        rp_pit = fm_clampf((float)fxs_v[EN_FXS_RP_PITCH], 0.0f, 24.0f) - 12.0f;   /* (the rate itself is set as each repeat begins: fx_master) */
        if (bmode == BM_RPT)
            rp_t += dt * EN_SR / (4.0f * step_len);
        rp_step = fm_exp2f(-(float)fm_clampf((float)fxs_v[EN_FXS_RP_DECAY], 0.0f, 100.0f) * 0.06f * (1.0f / 6.0206f));
        rp_gatef = 1.0f - 0.25f * fm_clampf((float)fxs_v[EN_FXS_RP_GATE], 0.0f, 3.0f);
        rp_ref = (uint8_t)fm_clampf((float)fxs_v[EN_FXS_RP_REFRESH], 0.0f, 2.0f);
        rp_ok = (uint8_t)(((float)RB_N - bm_len * 0.5f) * (1.0f / 22050.0f) > (rp_ref == 2 ? 16.0f : 4.0f) * step_len * (1.0f / EN_SR));
    }
    {   /* tape, flanger, phaser: in and out over ~80 ms; the phaser's all-pass corners (left, right), swept */
        const float sm = fm_minf(dt * 12.0f, 1.0f);
        int c;
        rm_m += ((float)(uint32_t)(m >> FX_RING & 1u) - rm_m) * sm;
        rm_m = rm_m < 0.002f && !(m >> FX_RING & 1u) ? 0.0f : rm_m;
        rm_inc = 40.0f * fm_exp2f((float)fxs_v[EN_FXS_RM_FREQ] * 0.0433f) * (1.0f / EN_SR);
        rm_wet = (float)fxs_v[EN_FXS_RM_MIX] * 0.01f;
        sw_m += ((float)(uint32_t)(m >> FX_SWEEP & 1u) - sw_m) * sm;
        sw_m = sw_m < 0.002f && !(m >> FX_SWEEP & 1u) ? 0.0f : sw_m;
        if (sw_m > 0.0f) {                      /* the cutoff: a triangle over its period (2 bars .. 1/8 note), 120 Hz up by its depth */
            static const uint8_t SWP[7] = {128, 64, 32, 16, 8, 4, 2};   /* sixteenths: 8, 4, 2, 1 bars, 1/2, 1/4, 1/8 */
            const uint32_t per = SWP[(int)fm_clampf((float)fxs_v[EN_FXS_SW_RATE], 0.0f, 6.0f)];
            const float ph = ((float)((sixteenth - 1u) % per) * step_len + (float)step_t) / ((float)per * step_len),
                        tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f;
            const float fc = 120.0f * fm_exp2f((float)fxs_v[EN_FXS_SW_DEPTH] * 0.07f * tri);
            if (fxs_v[EN_FXS_SW_TYPE] == 2) {            /* band-pass: a wide base (always), and the resonance a narrow spike on top of it */
                svf_coefs(sw_c, fc, 1.0f);
                svf_coefs(sw_c2, fc, 1.4f - 0.0128f * (float)fxs_v[EN_FXS_SW_RESO]);
            } else {
                svf_coefs(sw_c, fc, 1.4f - 0.0128f * (float)fxs_v[EN_FXS_SW_RESO]);
            }
        }
        tk_m += ((float)(uint32_t)(m >> FX_TALK & 1u) - tk_m) * sm;           /* TALK: a vowel filter across everything, sweeping A E I O U with the tempo */
        tk_m = tk_m < 0.002f && !(m >> FX_TALK & 1u) ? 0.0f : tk_m;
        if (tk_m > 0.0f) {
            static const uint8_t TKP[5] = {32, 16, 8, 4, 2};   /* sixteenths: 2 bars, 1 bar, 1/2, 1/4, 1/8 */
            static const float VF1[5] = {700.0f, 530.0f, 270.0f, 570.0f, 300.0f}, VF2[5] = {1220.0f, 1840.0f, 2290.0f, 840.0f, 870.0f};   /* A E I O U */
            const uint32_t per = TKP[(int)fm_clampf((float)fxs_v[EN_FXS_TK_RATE], 0.0f, 4.0f)];
            const float ph = ((float)((sixteenth - 1u) % per) * step_len + (float)step_t) / ((float)per * step_len), tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f,
                        pos = fm_clampf(tri * 4.0f * (0.15f + 0.85f * (float)fxs_v[EN_FXS_TK_DEPTH] * 0.01f), 0.0f, 4.0f), k = 0.5f - 0.0042f * (float)fxs_v[EN_FXS_TK_RESO];
            const int i = pos >= 4.0f ? 3 : (int)pos;
            const float fr = pos - (float)i;
            svf_coefs(tk_c[0], VF1[i] + (VF1[i + 1] - VF1[i]) * fr, k);
            svf_coefs(tk_c[1], VF2[i] + (VF2[i + 1] - VF2[i]) * fr, k);
        }
        wh_m += ((float)(uint32_t)(m >> FX_WAH & 1u) - wh_m) * sm;            /* WAH: a band-pass that follows how loud it is */
        wh_m = wh_m < 0.002f && !(m >> FX_WAH & 1u) ? 0.0f : wh_m;
        tp_m += ((float)(uint32_t)(m >> FX_TAPE & 1u) - tp_m) * sm;
        fl_m += ((float)(uint32_t)(m >> FX_FLANGER & 1u) - fl_m) * sm;
        ph_m += ((float)(uint32_t)(m >> FX_PHASER & 1u) - ph_m) * sm;
        tp_m = tp_m < 0.002f && !(m >> FX_TAPE & 1u) ? 0.0f : tp_m;
        fl_m = fl_m < 0.002f && !(m >> FX_FLANGER & 1u) ? 0.0f : fl_m;
        ph_m = ph_m < 0.002f && !(m >> FX_PHASER & 1u) ? 0.0f : ph_m;
        ph_fbk = (float)fxs_v[EN_FXS_PH_FB] * 0.009f;     /* 0 .. 0.9 */
        ph_wet = (float)fxs_v[EN_FXS_PH_MIX] * 0.005f;    /* the wet's share: 0 .. 0.5 (half and half: the deepest notches) */
        ph_k0 = (1.0f - ph_wet) * 0.88f;
        ph_k1 = ph_wet * 0.88f / (1.0f + 0.6f * ph_fbk);    /* (the feedback adds level) */
        for (c = 0; c < 2; c++) {                         /* the denormal flush, once a chunk */
            ph_fb[c] = fm_flush(ph_fb[c]);
            ph_z[c][0] = fm_flush(ph_z[c][0]);
            ph_z[c][1] = fm_flush(ph_z[c][1]);
            ph_z[c][2] = fm_flush(ph_z[c][2]);
            ph_z[c][3] = fm_flush(ph_z[c][3]);
        }
        if (ph_m > 0.0f) {                      /* rate 0.08 .. 2.6 Hz; the sweep 0 .. 4.5 octaves up from 250 Hz */
            const float oct = (float)fxs_v[EN_FXS_PH_DEPTH] * 0.045f;
            ph_ph += dt * 0.08f * fm_exp2f((float)fxs_v[EN_FXS_PH_RATE] * 0.05f);
            ph_ph -= (float)(int)ph_ph;
            for (c = 0; c < 2; c++) {
                float x = fm_sin_turns(ph_ph + 0.25f * (float)c) * 0.5f + 0.5f;        /* 0..1 */
                float w = 3.14159265f * 250.0f * fm_exp2f(oct * x) * (1.0f / EN_SR);
                w = fm_minf(w, 0.9f);
                ph_a[c] = (1.0f - w) / (1.0f + w);
            }
        }
        fl_inc = 0.05f * fm_exp2f((float)fxs_v[EN_FXS_FL_RATE] * 0.06f) * (1.0f / EN_SR);   /* 0.05 .. 3.2 Hz */
        fl_rng = (float)fxs_v[EN_FXS_FL_DEPTH] * 1.1f;                                  /* the sweep: 0 .. 110 samples */
        fl_fbk = (float)fxs_v[EN_FXS_FL_FB] * 0.0095f;                                  /* 0 .. 0.95 */
        fl_wet = (float)fxs_v[EN_FXS_FL_MIX] * 0.009f;                                  /* 0 .. 0.9 */
        tp_wd = (float)fxs_v[EN_FXS_TP_WOW] * 0.4f;                                    /* wow: 0 .. 40 samples either way (0.7 Hz; 7 cents at 100) */
        tp_fd = (float)fxs_v[EN_FXS_TP_FLUT] * 0.06f;                                   /* flutter: 0 .. 6 (8 Hz; 10 cents at 100) */
        tp_drive = 1.0f + (float)fxs_v[EN_FXS_TP_DRIVE] * 0.025f;                       /* saturation: 1 .. 3.5 */
        tp_idrive = 1.0f / tp_drive;                                                    /* (a division once a chunk, not per sample) */
        fl_inv = 1.0f / (1.0f + 0.85f * fl_wet * fl_m);
        tp_k = 1.0f - (float)fxs_v[EN_FXS_TP_DULL] * 0.009f;                            /* the top: 1 (open) .. 0.1 (dull) */
        vn_g = (float)fxs_v[EN_FXS_VN_LEVEL] * 0.0036f;   /* (the loudest pops at 40 near -19 dBFS, the whole near -52; at 100, 8 dB more) */
        {   /* 1 .. 128 pops a second; above 10 a second each pop is quieter, by the square root, so the level stays: Crackle is how many */
            float pps = fm_exp2f((float)fxs_v[EN_FXS_VN_CRACK] * 0.07f);
            const float wear = copy_wear();
            if (wear >= 0.0f) {                 /* a copy style: the crackle comes in with the wear, 1/48 of its rate and 0.4 of its level just over 0, all at 7 */
                pps *= fm_exp2f(5.585f * (wear - 1.0f));
                vn_g *= wear > 0.0f ? 0.4f + 0.6f * wear : 0.0f;
            }
            vn_rate(pps);
        }
        vn_hiss = (float)fxs_v[EN_FXS_VN_HISS] * 0.0012f;
        nz_lp_k = 1.0f - fm_expf(-FM_TWO_PI * 300.0f * fm_exp2f((float)fxs_v[EN_FXS_VN_TONE] * 0.06f) * (1.0f / EN_SR));
    }
    {   /* the FX knobs, smoothed (~50 ms); each takes over from its key when it is the higher */
        const float sm = fm_minf(dt * 20.0f, 1.0f);
        float f = (float)fxk_v[EN_FXK_FILTER] * 0.02f, ca;   /* -1 .. 1 */
        f = f > -0.06f && f < 0.06f ? 0.0f : f;              /* a dead zone at the centre: off */
        lpk_s += ((f < 0.0f ? -f : 0.0f) - lpk_s) * sm;
        hpk_s += ((f > 0.0f ? f : 0.0f) - hpk_s) * sm;
        crk_s += ((float)fxk_v[EN_FXK_CRUSH] * 0.01f - crk_s) * sm;
        thk_s += ((float)fxk_v[EN_FXK_THROW] * 0.009f - thk_s) * sm;
        wash_s += ((float)fxk_v[EN_FXK_WASH] * 0.01f - wash_s) * sm;
        lpk_s = fm_flush(lpk_s);
        hpk_s = fm_flush(hpk_s);
        crk_s = fm_flush(crk_s);
        thk_s = fm_flush(thk_s);
        wash_s = fm_flush(wash_s);
        throw_amt = fm_maxf(fm_maxf(throw_key, thk_s), rs_echo * riser_amt);
        wash_e = fm_maxf(wash_s, rs_wash * riser_amt);
        /* the crusher: its key is a gentle 0.6; the knob goes on to 1 (5.5 kHz, 5 bits) */
        ca = crk_s;
        cr_hold = 1 + (int)(7.0f * ca);
        cr_lv = fm_exp2f(11.0f - 7.0f * ca);
        cr_wet = fm_minf(ca * 3.0f, 1.0f);
        lp_amt_e = fm_maxf(fm_maxf(lp_amt, lpk_s), 0.35f * fm_maxf(brk, 0.0f));   /* (a breakdown darkens the whole mix) */
        hp_amt_e = fm_maxf(fm_maxf(hp_amt, hpk_s), rs_filt * riser_amt);   /* the build: a high-pass rising */
    }
    echo_fbx = echo_fb + (0.86f - echo_fb) * fm_maxf(throw_amt, throw_tail);   /* (the throw's tail holds the feedback up after the send shuts) */
    if (fill_hold != (uint8_t)(m >> FX_FILL & 1u)) {
        fill_hold = (uint8_t)(m >> FX_FILL & 1u);
        drum_publish();
    }
    filter_corners(n);
    for (t = 0; t < 4; t++) {
        lp_s[t] = fm_flush(lp_s[t]);
        hp_s[t] = fm_flush(hp_s[t]);
    }
    {   /* the ring: the shortest repeat held (its index into RPT_BEATS) */
        static const uint8_t RB[8] = {FX_RPT2, FX_RPT4, FX_RPT6, FX_RPT8, FX_RPT16, FX_RPT32, FX_RPT8T, FX_RPT16T};
        for (t = 0; t < 8; t++)
            if ((m >> RB[t] & 1u) && (want < 0 || RPT_BEATS[t] < RPT_BEATS[want]))
                want = t;
    }
    if (!(m >> FX_RVSWELL & 1u))
        rv_held = 0;
    if (!(m & (FXB(FX_BRAKE) | FXB(FX_SPIN) | FXB(FX_HALF))))
        vr_held = 0;
    if (roll_t > 0.0f) {                        /* a roll: from its first rate toward its last, a stage of its time at each (a repeat held beats it) */
        static const float RL_BEATS[4] = {0.5f, 1.0f, 2.0f, 4.0f};
        const int s = (int)fm_clampf((float)fxs_v[EN_FXS_RL_START], 0.0f, 6.0f), e = (int)fm_clampf((float)fxs_v[EN_FXS_RL_END], 0.0f, 6.0f),
                  tm = (int)fm_clampf((float)fxs_v[EN_FXS_RL_TIME], 0.0f, 3.0f), stage = (int)(roll_t / RL_BEATS[tm]);
        const int rr = s < e ? (s + stage < e ? s + stage : e) : (s - stage > e ? s - stage : e);   /* the rate: 0..5 are 1/2 .. 1/32, 6 is 1/64 */
        const int r = FX_RPT2 + (rr == 6 ? 8 : rr);
        if (want < 0 || RPT_BEATS[r] < RPT_BEATS[want])
            want = r;
        rl_gain = 1.0f + (float)fxs_v[EN_FXS_RL_SWELL] * 0.008f * fm_minf(roll_t * 0.25f, 1.0f);   /* a swell, to +80% over four beats */
    } else {
        rl_gain = 1.0f;
    }
    if (!(m & FLEXMASK)) {                      /* no Flex Beat pad down: let go (a one shot plays out its bar) */
        flx_held = 0;
        flx_wait_rel = 0;
        if (flx_arm) {
            flx_arm = 0;
            en_flx_state = flx_active ? 2 : 0;
        }
    }
    /* the ring's effects, one at a time, the first in this order held. Each starts now; a brake, a spin-back or a tape stop let go
     * waits for the grid (var_exit, stop_exit), and an effect held meanwhile takes the ring at once */
    if ((m & FX_RING_BITS) || roll_t > 0.0f)
        var_exit = stop_exit = 0;
    if (m >> FX_STOP & 1u) {
        if (bmode != BM_STOP || bm_tgt < 1.0f) {
            bmode = BM_STOP;
            bm_start = rb_w - 2u, bm_sm = bm_start % RB_N;
            bm_off = 0.0f;
            bm_speed = 1.0f;
            bm_tgt = 1.0f;
        }
    } else if (m >> FX_REV & 1u) {
        if (bmode != BM_REV || bm_tgt < 1.0f) {
            bmode = BM_REV;
            bm_len = (float)(RB_N - 8) * 2.0f;
            ring_edge_for(bm_len);
            bm_start = rb_w - (RB_N - 8), bm_sm = bm_start % RB_N;
            bm_off = bm_len - 1.0f;
            bm_tgt = 1.0f;
        }
    } else if (m & FLEXMASK) {                  /* Flex Beat: the pattern en_flex_select chose (its Quantize setting is the player's own wait) */
        const int p = flx_sel;
        flx_held = 1;
        if (flx_active)
            bm_tgt = 0.01f * (float)fm_clampf((float)fxs_v[EN_FXS_FX_MIX], 0.0f, 100.0f);   /* (Mix turned while it plays) */
        if (!flx_wait_rel && (flx_active ? (flx_pat != p && flx_arm != p + 1) : flx_arm != p + 1)) {
            flx_arm = (uint8_t)(p + 1);
            en_flx_state = 1;
            if (!en_playing) {                  /* no grid to wait for */
                flx_pat = (uint8_t)p;
                flx_arm = 0;
                flx_engage();
            }
        }
    } else if (m >> FX_SCATTER & 1u) {
        if (bmode != BM_SCAT || bm_tgt < 1.0f)
            scat_engage();
    } else if (m & (FXB(FX_BRAKE) | FXB(FX_SPIN) | FXB(FX_HALF))) {
        const int wh = m >> FX_BRAKE & 1u ? FX_BRAKE : m >> FX_SPIN & 1u ? FX_SPIN : FX_HALF;
        if (!vr_held || bmode != BM_VAR || vr_which != wh || bm_tgt < 1.0f)   /* one for each press (half time used up starts again: it let go) */
            var_engage(wh);
        vr_held = 1;
        var_params(wh);
    } else if (m >> FX_SCRATCH & 1u) {
        if (bmode != BM_SCR || bm_tgt < 1.0f)
            scr_engage();
    } else if (m >> FX_FREEZE & 1u) {
        if (bmode != BM_GRN || bm_tgt < 1.0f)
            grn_engage();
    } else if (m >> FX_RVSWELL & 1u) {
        if (!rv_held) {                         /* one swell for each press */
            rv_held = 1;
            rvs_engage();
        }
    } else if (want >= 0) {
        if (bmode != BM_RPT || brate != want || bm_tgt < 1.0f)
            rpt_engage(want);
    } else if (bmode == BM_VAR && bm_tgt >= 1.0f) {   /* let go: spin back up, and out on the grid */
        vr_tgt = 1.0f;
        vr_c = vr_time((float)fxs_v[EN_FXS_BR_RET], 0.02f);
        if (!en_playing)
            bm_tgt = 0.0f;
        else
            var_exit = 1;
    } else if (bmode == BM_STOP && bm_tgt >= 1.0f) {   /* let go: stopped until the beat, then the live mix (a release on the beat, as a drop's, comes back now) */
        if (!en_playing || ((en_drum_pos & 3u) == 0 && (float)step_t < 0.25f * step_len))
            bm_tgt = 0.0f;
        else
            stop_exit = 1;
    } else if (flx_active) {
        /* a Flex Beat pattern plays out its bar (a loop let go ends at the bar line too) */
    } else {
        bm_tgt = 0.0f;                          /* back to the live mix (the ring fades out) */
    }
}

#ifdef EN_HOST
/* the host's view of the ring's effects (tests/host/amb_test.c): 0 the mode (BM_*), 1 its mix, 2 its target, 3 where the slice starts (samples
 * before now), 4 the slice's length, 5 now (samples into the bar), 6 a sixteenth (samples), 7 a brake or spin-back spent, 8 the brakes, spin-backs
 * and half times begun, 9 the place in the repeat's interval (samples) */
float en_ring_probe(int what)
{
    switch (what) {
    case 0: return (float)bmode;
    case 1: return bm_mix;
    case 2: return bm_tgt;
    case 3: return (float)rb_idle + 2.0f * (float)(rb_w - bm_start);
    case 4: return bm_len;
    case 5: return (float)en_drum_pos * step_len + (float)step_t;
    case 6: return step_len;
    case 7: return (float)vr_spent;
    case 8: return (float)vr_begun;
    case 9: return rp_pos;
    default: return 0.0f;
    }
}
#endif

