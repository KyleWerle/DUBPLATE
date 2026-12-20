/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* the mixer: a layer's place (pan: a balance, the middle leaves it as it is) and its sends. The layers render straight into the mix, so a layer that is off its
 * defaults is taken as the difference it makes: the mix as it was before it, its change scaled after. The drone 1, the acid 2, the pluck 3 and the drums 4 (the pad 0
 * and the DX voices are in their own buffers: scaled where they are added). */
static float mx_sv[4][BLK] EN_POOL;
static void mx_gains(int t, float *gl, float *gr, float *sg)
{
    const float p = (float)par[P_PAN + t] * 0.01f;
    *gl = fm_minf(1.0f, 2.0f * (1.0f - p));
    *gr = fm_minf(1.0f, 2.0f * p);
    *sg = (float)par[P_SEND + t] * 0.02f;
}
static int mx_off(int t) { return par[P_PAN + t] != 50 || par[P_SEND + t] != 50; }
static void mx_begin(int t, uint32_t n)
{
    uint32_t j;
    if (!mx_off(t))
        return;
    for (j = 0; j < n; j++) {
        mx_sv[0][j] = mixl[j];
        mx_sv[1][j] = mixr[j];
        mx_sv[2][j] = rsend[j];
        mx_sv[3][j] = esend[j];
    }
}
static void mx_end(int t, uint32_t n)
{
    float gl, gr, sg;
    uint32_t j;
    if (!mx_off(t))
        return;
    mx_gains(t, &gl, &gr, &sg);
    for (j = 0; j < n; j++) {
        mixl[j] = mx_sv[0][j] + (mixl[j] - mx_sv[0][j]) * gl;
        mixr[j] = mx_sv[1][j] + (mixr[j] - mx_sv[1][j]) * gr;
        rsend[j] = mx_sv[2][j] + (rsend[j] - mx_sv[2][j]) * sg;
        esend[j] = mx_sv[3][j] + (esend[j] - mx_sv[3][j]) * sg;
    }
}

/* The buses' clip: a soft curve (soft_sat) into a hard one by h (0 .. 1), at threshold t (it = 1 / t). */
static inline float bus_clip(float x, float t, float it, float h)
{
    const float u = x * it, s = soft_sat(u);
    return t * (s + (fm_minf(fm_maxf(u, -1.0f), 1.0f) - s) * h);
}

/* The drum bus (DK_DBUS_TABLE): the drums as the difference they make to the mix, shaped, then clipped. The shaper weighs a fast
 * envelope against a slow one, once every 4 samples (one log and one exp for four): on a hit's front the fast one is over and the
 * gain rises by up to punch_db; in its tail the fast one falls under and the gain moves by up to body_db. The clip's threshold sits
 * clip_db under DBUS_REF, the level a loud kick reaches on the bus. The reverb and echo sends stay off the bus: they are not clipped. */
static const dk_dbus_t DBUS[] = DK_DBUS_TABLE;
STYLE_ROWS(DBUS);
static const dk_bbus_t BBUS[] = DK_BBUS_TABLE;
STYLE_ROWS(BBUS);
#define DBUS_REF 1.0f
#define BBUS_REF 1.0f
#ifndef DBUS_ALWAYS
#define DBUS_ALWAYS 0                           /* 1: the drums and the bass always through their buses (their peaks read with every setting at 0) */
#endif
#define DB_FA (4.0f / (0.001f * EN_SR))         /* the envelopes' steps a 4 samples: fast 1 ms up, 40 ms down; slow 25 ms up, 150 ms down */
#define DB_FR (4.0f / (0.040f * EN_SR))
#define DB_SA (4.0f / (0.025f * EN_SR))
#define DB_SR (4.0f / (0.150f * EN_SR))
static float db_fast, db_slow, db_g = 1.0f;
volatile float en_dbus_pk, en_bbus_pk;          /* the buses' peaks into their clips, held until read (telemetry) */
#ifdef EN_HOST
float en_probe[EN_PROBE_N];
static void en_probe_pk(int k, float l, float r)   /* a NaN wins: it is what the probe is for */
{
    const float a = l != l ? l : r != r ? r : fm_fabsf(l) > fm_fabsf(r) ? l : r;
    if (a != a || fm_fabsf(a) > en_probe[k])
        en_probe[k] = a != a ? a : fm_fabsf(a);
}
#endif
static int dbus_on(const dk_dbus_t *bus) { return DBUS_ALWAYS || bus->punch || bus->body || bus->clip || bus->out; }
static int bbus_on(const dk_bbus_t *bus) { return DBUS_ALWAYS || bus->clip || bus->out; }

static void dbus_block(float *dl, float *dr, uint32_t n, const dk_dbus_t *bus)
{
    static const float INV[5] = {0.0f, 1.0f, 0.5f, 0.33333334f, 0.25f};
    const float punch = (float)bus->punch * (1.0f / 12.0f), body = (float)bus->body * (1.0f / 12.0f);
    const float t = bus->clip ? DBUS_REF * fm_db2lin(-(float)bus->clip) : 0.0f, it = bus->clip ? 1.0f / t : 0.0f, h = (float)bus->hard * 0.01f;
    const float out = fm_db2lin((float)bus->out);
    const int shape = bus->punch || bus->body;
    float pk = en_dbus_pk;
    uint32_t j = 0;
    while (j < n) {
        const uint32_t m = n - j > 4u ? 4u : n - j;
        float g0 = db_g, gs = 0.0f, p = 0.0f;
        uint32_t i;
        for (i = 0; i < m; i++)
            p = fm_maxf(p, fm_maxf(fm_fabsf(dl[j + i]), fm_fabsf(dr[j + i])));
        if (shape) {
            float d;
            db_fast = fm_flush(db_fast + (p - db_fast) * (p > db_fast ? DB_FA : DB_FR));
            db_slow = fm_flush(db_slow + (p - db_slow) * (p > db_slow ? DB_SA : DB_SR));
            d = 6.0206f * fm_log2f((db_fast + 1e-5f) / (db_slow + 1e-5f));
            d = fm_minf(fm_maxf(d, -12.0f), 12.0f);
            db_g = fm_db2lin(d > 0.0f ? d * punch : -d * body);
            gs = (db_g - g0) * INV[m];
        }
        for (i = 0; i < m; i++) {
            float l = dl[j + i], r = dr[j + i];
            if (shape) {
                g0 += gs;
                l *= g0;
                r *= g0;
            }
            pk = fm_maxf(pk, fm_maxf(fm_fabsf(l), fm_fabsf(r)));
            if (t > 0.0f) {
                l = bus_clip(l, t, it, h);
                r = bus_clip(r, t, it, h);
            }
            dl[j + i] = l * out;
            dr[j + i] = r * out;
        }
        j += m;
    }
    en_dbus_pk = pk;
}

/* the first core's time by stage, for the telemetry (the firmware sets the clock; the host leaves it off): ticks summed since last read */
uint32_t (*en_prof_clock)(void);
volatile uint8_t en_usb_fixed;                  /* the USB audio at a fixed level (the Settings' USB page) */
int16_t *en_usb_out;                            /* where this render writes it (16-bit, as the USB stream is), or NULL */
static int16_t *usb_cur;                        /* this chunk's part of en_usb_out, or NULL */
volatile uint32_t en_prof[EN_NPROF];
volatile uint32_t en_prof_sm[11];
/* the diagnostic frame (0.14.3): inside the stages, fourteen pieces (ticks, all chunks: 0-13, the chunks shorter than 256 frames again: 14-27),
 * the chunk sizes (28-31: < 64, < 128, < 256, 256 frames) and the work between chunks (32-35: drain, control, the clock pulse, the hits that waited) */
#if EN_DIAG
volatile uint32_t en_diag[36];
#define DT0() do { if (en_prof_clock) dt0_ = en_prof_clock(); } while (0)
#define DT(i) do { if (en_prof_clock) { const uint32_t t1_ = en_prof_clock(); ds_[i] += t1_ - dt0_; dt0_ = t1_; } } while (0)
#define RT(i, stmt) do { if (en_prof_clock) { const uint32_t t0_ = en_prof_clock(); stmt; en_diag[i] += en_prof_clock() - t0_; } else { stmt; } } while (0)
#define DIAG_LOCALS uint32_t dt0_ = pt0_, ds_[14] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
#else
#define DT0() do { } while (0)
#define DT(i) do { } while (0)
#define RT(i, stmt) do { stmt; } while (0)
#define DIAG_LOCALS
#endif
volatile uint32_t en_peak_stage[9], en_peak_total, en_peak_info;   /* the longest chunk since last read: its stages (ticks), its total, and when it was */
#define PT(i) do { if (en_prof_clock) { const uint32_t t1_ = en_prof_clock(); en_prof[i] += t1_ - pt0_; cs_[i] = t1_ - pt0_; pt0_ = t1_; } } while (0)
static float pad_rsend[BLK];                     /* copy.reverb pad: the pad's own send, the reverb's only input */
static float master_v;                          /* the knob's volume under its middle as it is heard, sliding to the knob's */
/* The output, for the Play screen's meter: 1.0 is full scale. The peak holds and falls 20 dB a second; the mean square averages over
 * about 300 ms. */
volatile float en_out_pk, en_out_ms;
static float out_pk, out_ms;
#define OUT_MS_K (1.0f / (0.3f * EN_SR))
#define OUT_PK_FALL (2.3026f / EN_SR)           /* ln 10 a second: 20 dB */
static void render_chunk(int32_t *out, uint32_t n, float drive, float vol)
{
    uint32_t j, pt0_ = en_prof_clock ? en_prof_clock() : 0u, bal_t0 = pt0_, bal_a = 0u, bal_w = 0u, cs_[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
    DIAG_LOCALS
    const float rg = rev_send * rev_in_gain * (1.0f - 0.25f * arcm) * (1.0f + 0.7f * fm_maxf(brk, 0.0f)), eg = echo_send;
    static const int16_t DUCK[][2] = DK_DUCK_TABLE;
    STYLE_ROWS(DUCK);
    const int mix = sty(PS_MIX), pad_verb = CPY(mix)->pad_verb;
    const float cpy_pump = (float)CPY(sty(PS_PAD))->pump * 0.01f * trk_g1[TR_KICK], floor_g = floor_gain();
    const float *rs = pad_verb ? pad_rsend : rsend, rev_echo = pad_verb ? 0.0f : rev_send;   /* the reverb's input: every send, or the pad's alone (copy.reverb) */
    float dk[BLK], de = duck_env, gg = gate_g;
    const float depth = fm_minf(0.0055f * (float)DUCK[mix][0] * KK->duck, 0.9f) * fm_minf(pulse_vol * 1.5f, 1.0f) * trk_g1[TR_KICK],   /* a muted kick ducks nothing */
                ddec = DUCK[mix][1] ? fm_expf(-4.0f / ((float)DUCK[mix][1] * (0.001f * EN_SR))) : duck_dec;
    const int gate = fx_on >> FX_GATE16 & 1u ? 1 : fx_on >> FX_GATE8 & 1u ? 2 : 0;
    const int odd = (int)((sixteenth - 1u) & 1u);         /* the sixteenth playing now: the second of an eighth? */
    int rv_c2;
    shed3 = en_shed_level >= 3;
    sm_update(n);                               /* the sub motion's targets, before the bass renders here or on the other core */
    for (j = 0; j < n; j++)
        mixl[j] = mixr[j] = rsend[j] = esend[j] = 0.0f;
    {   /* the tank for this chunk starts now (it reads input older than this chunk's), here or on the other core */
        const dl_t *pd = &dl[L_PRE];
        rv_job.n = (int)n;
        rv_job.r0 = pd->i >= rv_pre ? pd->i - rv_pre : pd->i - rv_pre + pd->n;
        rv_job.fm_on = CM_DX(par[P_CM_SND]) && cm_vol > 0.0f;
        rv_job.fm_w = fm_ctr & (FM_R - 1);
        rv_job.pad_w = pad_ctr & (PAD_R - 1);
        pad_lk = lk_snare;
        rv_job.bass = en_bass_c1;
        bass_duck = duck_env;
        stage_done = 0;
        stage2_done = 0;
        stage3_done = 0;
        rv_c2 = c2_submit && c2_submit(chunk_job, &rv_job);
        if (rv_c2)
            en_c2_jobs++;
        else
            chunk_job(&rv_job);
    }
    PT(0);                                      /* the clear, the job's start */
    DT0();
    if (!rv_job.bass) {                         /* the drone and the acid here (else the other core's: merged after the drums) */
        EN_HOT_CALL(render_bass)(n);
        DT(0);
        render_acid(n);
        DT(1);
    }
    PT(1);                                      /* bass, acid */
    DT0();
    mx_begin(3, n);
    render_cm(n);
    if (tn.left > 0)
        render_steady(n);                       /* the steady tone (voices/steady.inc) */
    render_arp(n);
    DT(2);
    render_fm(n);                               /* the DX voices' samples from a chunk ago (the other core's), into the fm_ buffers added below */
    mx_end(3, n);
    DT(3);
    DT(4);                                      /* (empty: the telemetry's pieces keep their places) */
    render_noise(n);
    DT(5);
    PT(2);                                      /* pluck, the DX voices' samples, noise */
    bal_a = pt0_;
    PT(3);                                      /* (the wait for the pad: none since 0.14.4, the pad comes from its ring a chunk late; the column stays) */
    bal_w = pt0_ - bal_a;
    DT0();
    {   /* the pad from a chunk ago (the ring, written by the job), with the DX voices' samples */
        float pl, pr, ps, fl, fr, fs;
        const uint32_t rp = pad_ctr - PAD_D;
        mx_gains(0, &pl, &pr, &ps);
        mx_gains(3, &fl, &fr, &fs);
        if (cpy_pump > 0.0f)                    /* a copy style: the kick pumps the pad and its sends (fx/copy.inc) */
            pad_pump(pad_ring[0], pad_ring[1], pad_ring[2], PAD_R - 1, rp, n, cpy_pump);
        else
            pump_rest();
        if (pad_verb)                           /* the pad alone feeds the reverb */
            for (j = 0; j < n; j++)
                pad_rsend[j] = pad_ring[2][(rp + j) & (PAD_R - 1)] * ps * 0.6f;
        for (j = 0; j < n; j++) {
            const uint32_t q = (rp + j) & (PAD_R - 1);
            const float ds = pad_ring[2][q] * ps;
            mixl[j] += pad_ring[0][q] * pl + fm_ol[j] * fl;
            mixr[j] += pad_ring[1][q] * pr + fm_or[j] * fr;
            rsend[j] += ds * 0.6f + fm_rs[j] * fs;
            esend[j] += ds * 0.2f * pad_ec + fm_es[j] * fs;
        }
        pad_ec += (pad_ect - pad_ec) * fm_minf((float)n * (1.0f / (0.3f * EN_SR)), 1.0f);
        pad_ctr += n;
    }
    pad_midi_flush();
    DT(6);
    for (j = 0; j < n; j++) {                   /* the sidechain: the kick pushes the rest down, briefly */
        float gt = 1.0f;
        if (gate == 1)                          /* the gate: the first half of each sixteenth */
            gt = (float)(step_t + (int32_t)j) < 0.5f * step_len ? 1.0f : 0.0f;
        else if (gate == 2)                     /* or of each eighth */
            gt = odd ? 0.0f : 1.0f;

        gg += (gt - gg) * 0.04f;
        gg_v[j] = gg;
        dk[j] = 1.0f - depth * de;
        de *= ddec;
        mixl[j] *= dk[j] * gg;
        mixr[j] *= dk[j] * gg;
        rsend[j] *= gg;
        esend[j] *= gg;
        {   /* the noise: its own pump, from none to deep */
            float pk = 1.0f - nz_pump * 0.95f * de * trk_g1[TR_KICK];
            mixl[j] += nzl[j] * pk;
            mixr[j] += nzr[j] * pk;
            rsend[j] += (nzl[j] + nzr[j]) * pk * 0.15f;
        }
    }
    gate_g = gg;
    if (pad_verb)
        for (j = 0; j < n; j++)
            pad_rsend[j] *= gg_v[j];
    DT(7);
    PT(4);                                      /* the merge, the sidechain */
    DT0();
    mx_begin(4, n);
    if (KK->crush > 0.0f || dbus_on(&DBUS[mix])) {   /* the drums as what they add to the mix: the breakcore crush, then the drum bus */
        static float hl, hr;
        static uint32_t hc;
        static float bl[BLK], br[BLK];      /* static: the audio interrupt's stack is small (and this never re-enters) */
        for (j = 0; j < n; j++) {
            bl[j] = mixl[j];
            br[j] = mixr[j];
        }
        render_drums(n);
        for (j = 0; j < n; j++) {               /* bl, br: the drums alone; the mix: the rest */
            const float ml = bl[j], mr = br[j];
            bl[j] = mixl[j] - ml;
            br[j] = mixr[j] - mr;
            mixl[j] = ml;
            mixr[j] = mr;
        }
        if (KK->crush > 0.0f) {                  /* breakcore: held and stepped */
            const uint32_t hold = 2u + (uint32_t)(KK->crush * 4.0f);
            const float c = KK->crush, q = 24.0f;
            for (j = 0; j < n; j++) {
                const float dl = bl[j], dr = br[j];
                if (++hc >= hold) {
                    hc = 0;
                    hl = (float)(int32_t)(dl * q + (dl < 0.0f ? -0.5f : 0.5f)) * (1.0f / q);
                    hr = (float)(int32_t)(dr * q + (dr < 0.0f ? -0.5f : 0.5f)) * (1.0f / q);
                }
                bl[j] = dl + (hl - dl) * c;
                br[j] = dr + (hr - dr) * c;
            }
        }
        if (dbus_on(&DBUS[mix]))
            dbus_block(bl, br, n, &DBUS[mix]);
        for (j = 0; j < n; j++) {
            mixl[j] += bl[j];
            mixr[j] += br[j];
        }
    } else {
        render_drums(n);                        /* (the kick sets duck_env for the next chunk) */
    }
    mx_end(4, n);
    render_sig_lead(n);                         /* the signals' lead: dry, after the duck */
    DT(8);
    PT(5);                                      /* the drums */
    if (rv_c2 && rv_job.bass) {                 /* the drone and the acid are the other core's: wait for them (the reverb goes on behind) */
        while (!stage2_done)
            if (c2_alive && !c2_alive()) {
                if (c2_join())                  /* it finished just as the time ran out: not lost */
                    continue;
                rv_c2 = 0;                      /* (the join retired it: before the drone and the acid it was writing are read) */
                en_c2_lost++;
                pad_ring_clear(rv_job.pad_w, n);   /* (the pad it was writing for the next chunk) */
                for (j = 0; j < n; j++)
                    bass_o[j] = acid_o[j] = rv_wl[j] = rv_wr[j] = 0.0f;
                plate_init();
                fm_reset();
                for (j = 0; j < FM_R; j++)
                    fm_fifo[0][j] = fm_fifo[1][j] = 0.0f;
                break;
            }
        if (c2_fence)
            c2_fence();
    }
    DT0();
    {   /* the drone and the acid into the mix as they were before the sidechain: ducked by the kick and gated, their sends gated, the mixer's pan and sends on each */
        float bl, br, bs, al, ar, as;
        const float bw = (float)BASS_WIDTH[sty(PS_BASS)] * 0.01f;
        mx_gains(1, &bl, &br, &bs);
        mx_gains(2, &al, &ar, &as);
        const dk_bbus_t *bus = &BBUS[mix];
        if (bbus_on(bus)) {                     /* the bass bus (DK_BBUS_TABLE): sub and top clipped together, as the 808's records clip it */
            const float t = bus->clip ? BBUS_REF * fm_db2lin(-(float)bus->clip) : 0.0f, it = bus->clip ? 1.0f / t : 0.0f, h = (float)bus->hard * 0.01f;
            const float g = fm_db2lin((float)bus->out);
            float pk = en_bbus_pk;
            for (j = 0; j < n; j++) {
                const float b = bass_o[j];
                pk = fm_maxf(pk, fm_fabsf(b));
                bass_o[j] = (t > 0.0f ? bus_clip(b, t, it, h) : b) * g;
            }
            en_bbus_pk = pk;
        }
        if (bw > 0.0f) {                        /* the bass's top as the side: high-passed, decorrelated, + left and - right */
            const float sg = bw * 0.5f * (bl + br);
            for (j = 0; j < n; j++) {
                const float b = bass_o[j], a = acid_o[j], dg = dk[j] * gg_v[j], s = bass_side(b) * sg;
                mixl[j] += (b * bl + a * al + s) * dg;
                mixr[j] += (b * br + a * ar - s) * dg;
                rsend[j] += (b * 0.06f * bs + a * 0.15f * as) * gg_v[j];
                esend[j] += (b * 0.04f * bs + a * 0.35f * as) * gg_v[j];
            }
        } else {
            for (j = 0; j < n; j++) {
                const float b = bass_o[j], a = acid_o[j], dg = dk[j] * gg_v[j];
                mixl[j] += (b * bl + a * al) * dg;
                mixr[j] += (b * br + a * ar) * dg;
                rsend[j] += (b * 0.06f * bs + a * 0.15f * as) * gg_v[j];
                esend[j] += (b * 0.04f * bs + a * 0.35f * as) * gg_v[j];
            }
        }
    }
    duck_env = fm_flush(de);
    DT(9);
    for (j = 0; j < n; j++) {                   /* the echoes; the reverb's input into its line; the dry part of the mix */
        float el, er, xl, xr;
#ifdef EN_HOST
        en_probe_pk(EN_PROBE_MIX, mixl[j], mixr[j]);
#endif
        echoes(lowcut(&echo_cut, esend[j] * eg) + lowcut_at(&throw_cut, throw_amt * 0.5f * (mixl[j] + mixr[j]), THROW_CUT_K), &el, &er, &xl, &xr);
#ifdef EN_HOST
        en_probe_pk(EN_PROBE_ECHO, el + xl, er + xr);
#endif
        rv_top += RV_TOP_K * ((rs[j] * rg + (el + er + xl + xr) * 0.35f * rev_echo + wash_e * 0.2f * (mixl[j] + mixr[j])) * 0.8f - rv_top);
        push(&dl[L_PRE], lowcut(&verb_cut, rv_top));
        mixl[j] = (mixl[j] + (0.75f * el + 0.15f * xl) * dk[j] * EC_RET) * 0.36f;
        mixr[j] = (mixr[j] + (0.75f * er + 0.15f * xr) * dk[j] * EC_RET) * 0.36f;
        dk[j] *= 1.3f * 0.36f * RV_RET;         /* what the tank's output is scaled by */
    }
    DT(10);
    PT(6);                                      /* the echoes, the reverb's input */
    bal_a = pt0_;
    if (rv_c2) {                                /* the tank's output is the other core's: wait for that only (its DX voices go on behind, joined after the master) */
        while (!stage3_done)
            if (c2_alive && !c2_alive()) {
                if (c2_join())                  /* it finished just as the time ran out: not lost */
                    continue;
                rv_c2 = 0;                      /* (the join retired it: this chunk has no reverb, and the tank starts over) */
                en_c2_lost++;
                pad_ring_clear(rv_job.pad_w, n);
                for (j = 0; j < n; j++)
                    rv_wl[j] = rv_wr[j] = 0.0f;
                plate_init();
                fm_reset();
                for (j = 0; j < FM_R; j++)
                    fm_fifo[0][j] = fm_fifo[1][j] = 0.0f;
                break;
            }
        if (c2_fence)
            c2_fence();
    }
    PT(7);                                      /* the wait for the reverb */
    bal_w += pt0_ - bal_a;
    DT0();
    for (j = 0; j < n; j++) {                   /* the tank's output in, the performance effects, the low end mono */
        float l = mixl[j] + dk[j] * rv_wl[j], r = mixr[j] + dk[j] * rv_wr[j], mid, side;
#ifdef EN_HOST
        en_probe_pk(EN_PROBE_VERB, dk[j] * rv_wl[j], dk[j] * rv_wr[j]);
#endif
        fx_master(&l, &r);
#ifdef EN_HOST
        en_probe_pk(EN_PROBE_FX, l, r);
#endif
        mid = lowcut_at(&sub_cut, subout(0.5f * (l + r)), SUBSONIC_K);   /* (SUB OUT: the low end taken out of the mid; then the subsonic cut) */
        side = lowcut(&side_cut, 0.5f * (l - r));
#ifdef EN_HOST
        en_probe_pk(EN_PROBE_CUT, mid, side);
#endif
        mixl[j] = mid + side;
        mixr[j] = mid - side;
    }
    DT(11);
    if (floor_g > 0.0f)                         /* a copy style's floor, before the compressor: its level at the output, the master's gain taken out */
        floor_block(mixl, mixr, n, floor_g / fm_maxf(cp_make * drive, 1e-3f));
    EN_HOT_CALL(master_dyn_block)(mixl, mixr, n, drive);   /* the compressor, the drive and the limiter (from RAM) */
    {   /* a bad sample reached the master: the filters it may have come through start again from rest (a NaN in a filter's state stays there) */
        static uint32_t bad_seen;
        if (en_master_bad != bad_seen) {
            bad_seen = en_master_bad;
            sub_cut = side_cut = (lowcut_t){0.0f, 0.0f};
            lp_w = hp_w = 0.0f;                 /* (the filter keys restart from rest, open, their states cleared) */
            lp_left = hp_left = 0u;
            svf_coefs(lp_c, 16000.0f, 0.8f);
            svf_coefs(hp_c, 20.0f, 0.8f);
            cp_hp = cp_env = 0.0f;
            cp_g = 1.0f;
        }
    }
    DT(12);
    {
        float pk = 0.0f;
        for (j = 0; j < n; j++) {               /* the knob's volume, sliding over about 5 ms (a step under a loud bass clicks), the meter, and the output (the
                                                 * limiter keeps it under its ceiling: the clamp only guards the integer) */
            float xl, xr;
            master_v += (vol - master_v) * MASTER_SLIDE;
            xl = fm_minf(fm_maxf(mixl[j] * master_v, -1.0f), 1.0f);
            xr = fm_minf(fm_maxf(mixr[j] * master_v, -1.0f), 1.0f);
            pk = fm_maxf(pk, fm_maxf(fm_fabsf(xl), fm_fabsf(xr)));
            out_ms = fm_flush(out_ms + OUT_MS_K * (0.5f * (xl * xl + xr * xr) - out_ms));
            out[2 * j] = (int32_t)(xl * 8388000.0f);
            out[2 * j + 1] = (int32_t)(xr * 8388000.0f);
        }
        out_pk = fm_maxf(fm_flush(out_pk * (1.0f - OUT_PK_FALL * (float)n)), pk);
        en_out_pk = out_pk;
        en_out_ms = out_ms;
    }
    if (usb_cur)                                /* the USB audio at its fixed level (the Settings' USB page), only while a computer records: the limiter's output,
                                                 * the knob's volume left out (its drive above the middle stays) */
        for (j = 0; j < n; j++) {
            usb_cur[2 * j] = (int16_t)(fm_minf(fm_maxf(mixl[j], -1.0f), 1.0f) * 32766.0f);
            usb_cur[2 * j + 1] = (int16_t)(fm_minf(fm_maxf(mixr[j], -1.0f), 1.0f) * 32766.0f);
        }
    DT(13);
    PT(8);                                      /* the master: effects, dynamics, the soft clip */
    if (rv_c2) {                                /* the other core's DX voices (they run behind the master): done before anything touches their state */
        bal_a = pt0_;
        if (!c2_join()) {                       /* lost: its voices were its own */
            en_c2_lost++;
            pad_ring_clear(rv_job.pad_w, n);
            fm_reset();
            for (j = 0; j < FM_R; j++)
                fm_fifo[0][j] = fm_fifo[1][j] = 0.0f;
            plate_init();
        }
        if (en_prof_clock) {
            const uint32_t t1_ = en_prof_clock();
            en_prof[7] += t1_ - pt0_;
            cs_[7] += t1_ - pt0_;
            pt0_ = t1_;
        }
        bal_w += pt0_ - bal_a;
    }
    en_prof[9]++;
    if (en_prof_clock && n < (uint32_t)BLK) {   /* the short chunks' stages apart: against the full chunks' they give each stage's fixed cost a chunk (tools/fm1sum.py) */
        uint32_t k;
        for (k = 0; k < 9u; k++)
            en_prof_sm[k] += cs_[k];
        en_prof_sm[9]++;
        en_prof_sm[10] += n;
    }
#if EN_DIAG
    if (en_prof_clock) {                        /* the diagnostic frame's pieces */
        uint32_t k;
        for (k = 0; k < 14u; k++) {
            en_diag[k] += ds_[k];
            if (n < (uint32_t)BLK)
                en_diag[14 + k] += ds_[k];
        }
        en_diag[28 + (n < 64u ? 0u : n < 128u ? 1u : n < (uint32_t)BLK ? 2u : 3u)]++;
    }
#endif
    if (en_prof_clock && pt0_ - bal_t0 > en_peak_total) {   /* the slowest chunk: which stage, which step, how long it was, what was moved */
        uint32_t k;
        for (k = 0; k < 9u; k++)
            en_peak_stage[k] = cs_[k];
        en_peak_total = pt0_ - bal_t0;
        en_peak_info = (uint32_t)((sixteenth - 1u) & 15u) | (n & 0xFFu) << 4 | (step_t < 64 ? 1u << 12 : 0u) | (uint32_t)(rv_job.bass != 0) << 13 |
                       (uint32_t)(en_chorus_c0 != 0) << 14 | (uint32_t)(en_shed_level & 3) << 15 | (uint32_t)(sec & 3) << 17;
    }
    if (bal_force >= 0) {
        bal_apply(bal_force);
    } else if (en_prof_clock && rv_c2) {        /* where the work runs, from how long the first core waited for the other (a quarter second's, summed) */
        bal_tot += pt0_ - bal_t0;
        bal_wait += bal_w;
        if (bal_tot >= 6000000u) {
            const uint32_t frac = bal_wait / (bal_tot / 100u);
            if (bal_dwell)
                bal_dwell--;
            if (bal_block)
                bal_block--;
            if (en_shed_level) {                /* the engine is shedding (the chorus is off): the first core is the one short of time, so the drone and the acid go to the other
                                                 * (its log shows 25-30 % busy in the pieces that crack); back to the default places if the first core ends up waiting for it */
                if (bal_lvl == 2 && frac > 8u) {
                    bal_apply(1);
                    bal_block = bal_back;
                } else if (bal_lvl != 2 && !bal_block) {
                    bal_apply(2);
                    bal_dwell = 8;
                    bal_up_t = 1;
                } else if (bal_lvl == 0) {
                    bal_apply(1);
                }
            } else if (!bal_dwell) {
                if (frac > 8u && bal_lvl > 0) {          /* the first core waits: the other has too much: its chorus, or the drone and acid, come back */
                    bal_apply(bal_lvl - 1);
                    bal_dwell = 8;                      /* (two seconds before it may move again) */
                    if (bal_up_t && bal_up_t < 40u) {   /* it came back soon after going: do not try again for a while (10 s, then 20, up to a minute) */
                        bal_block = bal_back;
                        bal_back = bal_back < 120u ? bal_back * 2u : 240u;
                    }
                } else if (frac < 1u && bal_lvl < 2 && !bal_block) {   /* the first core never waits: the other has room, it takes more */
                    bal_apply(bal_lvl + 1);
                    bal_dwell = 8;
                    bal_up_t = 1;
                }
            }
            if (bal_up_t)
                bal_up_t++;
            bal_tot = bal_wait = 0;
        }
    }
    step_t += (int32_t)n;
}

static void fx_new(uint32_t n)                  /* once a control step, after fx_control: what the new effects' keys ask for */
{
    const float dt = (float)n * (1.0f / EN_SR), beat_s = step_len * 4.0f * (1.0f / EN_SR);
    const int timed = en_playing;               /* a grid to land on */
    if (fx_on >> FX_SUBOUT & 1u) {             /* SUB OUT: in at once; let go, it waits for the beat (so_beat) where there is a grid */
        if (so_tgt <= 0.0f) {
            svf_coefs(so_c[0], SO_HZ, 1.8478f);   /* the Butterworth pair: 1/Q of 0.5412 and 1.3066 */
            svf_coefs(so_c[1], SO_HZ, 0.7654f);
        }
        so_tgt = 1.0f;
        so_wait = 0;
    } else if (so_tgt > 0.0f && !so_wait) {
        so_wait = (uint8_t)timed;
        so_tgt = timed ? 1.0f : 0.0f;
    } else if (so_wait && !timed) {
        so_wait = 0;
        so_tgt = 0.0f;
    }
    so_s[0][0] = fm_flush(so_s[0][0]);
    so_s[0][1] = fm_flush(so_s[0][1]);
    so_s[1][0] = fm_flush(so_s[1][0]);
    so_s[1][1] = fm_flush(so_s[1][1]);

    {   /* SPIRAL: the climb at once from SP_START, the fall over the echo's periods; a light feed of the mix through the throw's send while held */
        const int on = (int)(fx_on >> FX_SPIRAL & 1u);
        if (on)
            sp_amt = fm_minf(fm_maxf(sp_amt, SP_START) + dt / (SP_CLIMB_BEATS * beat_s), 1.0f);
        else if (sp_amt > 0.0f)
            sp_amt = fm_maxf(sp_amt - dt * TAPE_SR / (SP_FALL_PERIODS * fm_maxf(echo_len, 100.0f)), 0.0f);
        sp_mix = fm_minf(sp_amt * 4.0f, 1.0f);
        if (sp_amt > 0.0f)
            echo_fbx = fm_maxf(echo_fbx, echo_fb + (SP_TOP - echo_fb) * sp_amt);
        sp_feed += ((on ? SP_FEED : 0.0f) - sp_feed) * fm_minf(dt * 60.0f, 1.0f);   /* (as quick as THROW's key) */
        sp_feed = sp_feed < 0.002f && !on ? 0.0f : sp_feed;
        throw_amt = fm_maxf(throw_amt, sp_feed);
    }

    {   /* SPLASH: the snare's and the clap's send up at once (~7 ms), down over ~50 ms */
        const int on = (int)(fx_on >> FX_SPLASH & 1u);
        const float tgt = on ? SPL_TANK / fm_maxf(rev_send, SPL_FLOOR) : 0.0f;   /* (rsend is scaled by the knob's send in the render) */
        spl_send += (tgt - spl_send) * fm_minf(dt * (on ? 150.0f : 20.0f), 1.0f);
        spl_send = spl_send < 0.002f && !on ? 0.0f : spl_send;
    }
}

static void control(uint32_t n)                 /* once a chunk: the slow things */
{
    int i;
    mods_step(n);
    heads_step(n);
    fx_control(n);
    fx_new(n);
    if (CM_DX(par[P_CM_SND]))                   /* the DX voices: the patch, the tune, the keys' time */
        fm_set_patch(par[P_CM_SND] - CM_NPLAIN);
    fm_tune = par[P_TUNE] * 13981;
    {   /* how long a DX note may ring on after its key is up: 0.35 s .. 2.5 s by the pluck's Decay (a bell's tail would go on for many) */
        const float d = (float)par[P_CM_DEC] * 0.01f;
        fm_gates(n, (int32_t)((0.35f + 2.2f * d * d) * EN_SR));
    }
    master_dyn_set();
    reverb_set();
    en_lim_gr = 8.6859f * gr_hold;               /* 20 log10 of 1/(1 - x), near enough for the small ones: the limiter's reduction in dB */
    en_out_peak = pk_hold;
    if (arc_left <= n) {
        float r = mfrand() * 2.0f - 1.0f;
        arc_tgt = r * (0.6f + 0.4f * mfrand()) + (r > 0.0f ? 0.25f : -0.25f);   /* away from the middle */
        arc_left = (uint32_t)((50.0f + 100.0f * mfrand()) * EN_SR);
    } else {
        arc_left -= n;
    }
    if (en_playing)
        arc += (fm_clampf(arc_tgt, -1.0f, 1.0f) - arc) * (float)n * (1.0f / (35.0f * EN_SR));
    arcm = arc * motion;
    en_arc = arcm;
    {   /* the sections, smoothed: a breakdown falls in over ~2 s, a build rises through its four bars */
        float bt = sec == SEC_BREAK ? 1.0f : build_rises() ? -0.6f : 0.0f;
        brk += (bt - brk) * fm_minf((float)n / ((sec == SEC_BUILD ? 4.0f : 2.0f) * EN_SR), 1.0f);
    }
    pl_decay += ((en_frozen ? 0.9995f : pl_decay_t) - pl_decay) * 0.002f;
    pl_dd2 = fm_clampf(pl_decay + 0.15f, 0.25f, 0.5f);
    rev_in_gain += ((en_frozen ? 0.0f : 1.0f) - rev_in_gain) * 0.01f;
    if (en_playing && !en_frozen) {
        const int hr = hr_bars();
        if (!change_pending || hr) {
            drift_left -= (float)n;
            if (drift_left <= 0.0f) {
                if (hr)
                    drift_left = 0.0f;          /* a harmonic rhythm: the bar line changes the chord */
                else
                    change_pending = 1;
            }
        }
    }
    en_drift_bars = drift_total > 0.0f && step_len > 1.0f ? fm_minf(drift_left / (step_len * 16.0f), 99.0f) : 99.0f;
    en_drift = drift_total > 0.0f ? 1.0f - fm_clampf(drift_left / drift_total, 0.0f, 1.0f) : 0.0f;
    en_acid_glow *= 0.93f;
    {   /* the links' envelopes: the amount sets how far and how long (kick 40 .. 160 ms, snare 80 .. 280 ms) */
        float ak = (float)par[P_LK_KICK] * 0.01f, as = (float)par[P_LK_SNARE] * 0.01f;
        lk_kick *= fm_expf(-(float)n / ((0.04f + 0.12f * ak) * EN_SR));
        lk_snare *= fm_expf(-(float)n / ((0.08f + 0.2f * as) * EN_SR));
    }
    if (!links_on())
        lk_kick = lk_snare = 0.0f;
    for (i = 0; i < EN_NDRUM; i++)
        en_drum_glow[i] *= 0.95f;
    {   /* the LFOs, and where the pad's goes */
        float d = (float)par[P_PL_DEPTH] * 0.01f;
        lfo_step(&pad_lfo, LFO_RATE_BEATS[par[P_PL_RATE] & 7], par[P_PL_SHAPE], (float)n, step_len);
        lfo_step(&drone_lfo, bm_code ? BM_BEATS[bm_code] : LFO_RATE_BEATS[par[P_DL_RATE] & 7], bm_shape ? BM_SHAPE[bm_shape] : par[P_DL_SHAPE], (float)n, lane_len(SL_WOBBLE));
        bm_lift += (bm_lift_tgt - bm_lift) * fm_minf((float)n / (0.03f * EN_SR), 1.0f);
        pad_filt = par[P_PL_DEST] == 0 ? d * pad_lfo.v : 0.0f;
        pad_lvl = par[P_PL_DEST] == 1 ? 1.0f - 0.85f * d * (0.5f - 0.5f * pad_lfo.v) : 1.0f;
        pad_pan = par[P_PL_DEST] == 2 ? 0.9f * d * pad_lfo.v : 0.0f;
        pad_pitch = par[P_PL_DEST] == 3 ? 0.5f * d * pad_lfo.v : 0.0f;
    }
    {   /* the drone's envelope: attack (a line), then decay */
        if (bass.env_up) {
            bass.env += (float)n / (de_atk_s(par[P_DE_ATK]) * EN_SR);
            if (bass.env >= 1.0f) {
                bass.env = 1.0f;
                bass.env_up = 0;
            }
        } else {
            bass.env *= fm_expf(-6.9f * (float)n / (de_dec_s(par[P_DE_DEC]) * EN_SR));
        }
    }
}

static uint32_t ctl_acc;                        /* frames since control() last ran */
/* Each style's loudness into the limiter with the knob at its middle (MID_GAIN and the trim). Under the middle the knob is a clean
 * volume after the limiter; over it, it drives the limiter harder (louder, more limiting, never a clip). */
static const float STYLE_TRIM_DB[] = {17.0f, 17.0f, 20.1f, 19.0f, 17.3f, 22.8f, 21.6f, 16.8f, 21.0f, 11.7f, 20.1f, 21.6f};
STYLE_ROWS(STYLE_TRIM_DB);
#define MID_GAIN 0.5f
#define KNOB_MID 1024.0f                        /* the pot's physical middle (q12 = k10^2 / 256) */

void en_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    int32_t *const out0 = out;
    const uint32_t n0 = n;
    const int mix = sty(PS_MIX);
    const float trim = fm_db2lin(STYLE_TRIM_DB[(unsigned)mix < EN_NGENRE ? mix : 0]);
    const float lvl = (float)gain_q12 * (1.0f / KNOB_MID);
    const float drive = muted ? 0.0f : MID_GAIN * trim * fm_maxf(lvl, 1.0f), vol = muted ? 0.0f : fm_minf(lvl, 1.0f);
    RT(32, drain());
    ck_block();
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        const uint32_t at = en_frames + (n0 - n);
        const int timed = grid_on();
        if (timed) {
            grid_sync(at);
            while (pulse_left <= 0.0f) {
                grid_go();
                RT(34, clock_pulse());
                grid_next(at);
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
        }
        if (k > n)
            k = n;
        {
            int32_t w = drums_wait();            /* a swung hit lands on its sample, unless that would cut the chunk shorter than EN_MIN_CHUNK: then it
                                                 * sounds at that mark, up to 2.9 ms late. Every chunk costs the device a fixed share whatever its length
                                                 * (0.14.1's log: a swung step whose humanized hats, perc, pluck, acid and bass each cut their own chunk
                                                 * made halves of 7-9 chunks and 12-13.7 ms, their stages 10-11 ms against 7 for the usual two or three),
                                                 * so a 256-frame render is now at most three chunks for the hits. The clock pulse still cuts where it
                                                 * falls: the grid and the MIDI clock out keep their timing; only hits that swing or humanize (6-60 ms
                                                 * off the grid by design) may come the little later. */
            if (w > 0 && (uint32_t)w < k)
                k = (uint32_t)w >= EN_MIN_CHUNK ? (uint32_t)w : k < EN_MIN_CHUNK ? k : EN_MIN_CHUNK;
        }
        if (timed)
            pulse_left -= (float)k;
        ctl_acc += k;
        if (ctl_acc >= 128u) {                  /* the slow things once per 128 frames at most (0.14.4): a short chunk, cut for a swung hit, skips them. On the
                                                 * device control() cost 210-260 us a call whatever the chunk's length (a dozen functions fetched cold); the
                                                 * things it steps take the frames since it last ran, so nothing drifts */
            RT(33, control(ctl_acc));
            ctl_acc = 0;
        } else {
            int t;
            tg_inv = 1.0f / (float)k;           /* the tracks' gains hold at their targets through the skipped chunk; the ramp goes on at the next control */
            for (t = 0; t < EN_NTRACK; t++)
                trk_g[t] = trk_g1[t];
        }
        usb_cur = en_usb_out ? en_usb_out + (out - out0) : 0;
        render_chunk(out, k, drive, vol);
        RT(35, drums_wait_step((int32_t)k));
        out += 2 * k;
        n -= k;
    }
    en_frames += n0;
    if (hush || hush_g < 1.0f) {                /* the hush: ~6 ms each way */
        const float step = 1.0f / (0.006f * EN_SR), tgt = hush ? 0.0f : 1.0f;
        uint32_t j;
        for (j = 0; j < n0; j++) {
            hush_g = tgt > hush_g ? fm_minf(hush_g + step, 1.0f) : fm_maxf(hush_g - step, 0.0f);
            out0[2 * j] = (int32_t)((float)out0[2 * j] * hush_g);
            out0[2 * j + 1] = (int32_t)((float)out0[2 * j + 1] * hush_g);
            if (en_usb_out) {
                en_usb_out[2 * j] = (int16_t)((float)en_usb_out[2 * j] * hush_g);
                en_usb_out[2 * j + 1] = (int16_t)((float)en_usb_out[2 * j + 1] * hush_g);
            }
        }
    }
    en_hushed = (uint8_t)(hush && hush_g <= 0.0f);
}
