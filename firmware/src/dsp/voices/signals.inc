/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by drums/sequencer.inc. */

/* ------------------------------------------------------------- the signals --- */
/* Test-signal voices a style switches on in its signals table (DK_SIG_TABLE), each taking over a track's own hits and notes.
 * KICK: a short sine kick with a click on its attack, or the pulse (a thud near 50 Hz with no sweep). HATS: the closed hat's lane
 * plays clicks (a damped sine under 1 ms, 2.7-7 kHz) with a place, a brightness and a level fixed for each step, and on the
 * style's ratchet steps a second click a 32nd later on the mirrored place; the open hat's lane plays very short high-passed noise,
 * left and right in turn. SNARE (the snare's and the clap's lanes): band-passed noise bursts. PERC: the data kit (fsk, morse, a
 * data burst built like a cracked file, the dial's dyad). ACID: the lead line's notes as bleeps (a short sine with a click above
 * it, some jumping a fifth halfway), and the high line. Each event takes one of five fixed places, the style's width apart. All
 * dry. On the kick's, the snare's, the closed hat's and the perc's lanes the composer's hits come from the sparse plans (below),
 * not the patterns. A style that switches none on draws no numbers and renders nothing here. render/render_signals.inc renders
 * them. */
static const dk_sig_t SIG[] = DK_SIG_TABLE;
STYLE_ROWS(SIG);
#ifdef EN_HOST
const dk_sig_t *en_sig_test;                    /* a test's signals for every style (0: each style's own) */
uint32_t en_sig_hits[EN_SIG_N], en_sig_cuts;
#define SIG_HIT(v) (en_sig_hits[v]++)
#define SIG_OF(g) (en_sig_test ? en_sig_test : &SIG[sty(g)])
#else
#define SIG_HIT(v) ((void)0)
#define SIG_OF(g) (&SIG[sty(g)])
#endif

#define SIG_U (1.25f / 0.8f)                    /* the voices' levels are a kick's 0.8 (1.25: the kit kick's peak against its gain) */
#define SIG_CLK_TAU 0.0003f                     /* s: a click's fall to 1/e, 20 dB in 0.7 ms */
#define SIG_CLK_LEN 132                         /* samples a click lasts (3 ms: 87 dB down) */
#define SIG_NCLK 4                              /* clicks sounding at once (a power of 2) */
#define SIG_FADE (0.0005f * EN_SR)              /* a data block's edge, samples */
#define SIG_LEAN 4                              /* the data kit's voice the perc kit names (its number mod 4: fsk, morse, data, dial), its weight times this */
enum { SG_LEAD = EN_NLANE };                    /* a voice's source: a drum lane (its level and track) or the lead */
enum { SB_DRUMS = 1, SB_LEAD = 2 };             /* sig_live: what sounds */
enum { DV_FSK, DV_MORSE, DV_DATA, DV_DIAL };    /* the data kit's voices */
enum { DB_BUZZ, DB_PAD, DB_LOAD, DB_NULL };     /* a data burst's blocks: repeated bytes, a constant byte, payload, zeros */

static const float SIG_PAN[5] = {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f};   /* the five places, times the style's width */
static const float DIAL_LO[4] = {697.0f, 770.0f, 852.0f, 941.0f}, DIAL_HI[4] = {1209.0f, 1336.0f, 1477.0f, 1633.0f};   /* the keypad's rows, columns */
static const float FSK_PAIR[4][2] = {{1070.0f, 1270.0f}, {2025.0f, 2225.0f}, {980.0f, 1180.0f}, {1200.0f, 2200.0f}};   /* mark, space */
static const char SIG_WORDS[] = "file copy data null byte sync test line scan fax tone loop page dial read write error block ";

static uint8_t sig_live;
static uint8_t sig_step[EN_NLANE];              /* each lane's sixteenth of its last hit (tick sets it) */
#define SIG_SEED 0x51C7u
static uint32_t sig_rng = SIG_SEED, sig_noise = 0x2F6B1u;   /* the voices' own random numbers; their noise */

static float sig_rand(void)
{
    sig_rng = sig_rng * 1664525u + 1013904223u;
    return (float)(sig_rng >> 8) * (1.0f / 16777216.0f);
}
static int sig_pick(int n) { const int k = (int)(sig_rand() * (float)n); return k < n ? k : n - 1; }
static float sig_span(float lo, float hi) { return lo * fm_exp2f(fm_log2f(hi / lo) * sig_rand()); }   /* lo .. hi, even in pitch */
/* the numbers from where a hit is: the same lane, sound and step play the same event every loop, and a new pattern, kit or
 * root draws new ones (loops play out; the detail is the event) */
static void sig_lock(uint32_t what, uint32_t place) { sig_rng = mix32(what * 0x9E3779B1u ^ mix32(place + 0x51C7u)); }
static uint32_t sig_lane_key(int d)             /* the lane's sound: its kit, style and root */
{
    const uint32_t at = (uint32_t)sty(EN_LANE_GROUP(d)) << 8 | (uint32_t)par[P_ROOT] << 12;
    return d == L_KICK ? (uint32_t)par[P_KIT_KICK] | at
         : d == L_SNARE || d == L_CLAP ? (uint32_t)par[P_KIT_SNARE] | at | 1u << 20
         : d == L_HAT || d == L_OHAT ? hat_key() : perc_key();
}

static void sig_place(int k, int group, float *gl, float *gr)   /* place k of the five: a balance, the middle full on both sides */
{
    const float p = SIG_PAN[k] * (float)SIG_OF(group)->width * 0.01f;
    *gl = 1.0f - fm_maxf(p, 0.0f);
    *gr = 1.0f + fm_minf(p, 0.0f);
}

static float sig_hz(float hz)                   /* the scale's note nearest hz, through mtof */
{
    const int root = par[P_ROOT], mask = EN_MODE_POOL[(unsigned)par[P_MODE] < EN_NMODES ? par[P_MODE] : 0];
    const int n = (int)(69.5f + 12.0f * fm_log2f(hz / (440.0f * tunefac)));
    for (int d = 0; d <= 6; d++) {
        if (mask >> ((n - d - root + 120) % 12) & 1)
            return mtof((float)(n - d));
        if (mask >> ((n + d - root + 120) % 12) & 1)
            return mtof((float)(n + d));
    }
    return mtof((float)n);
}
static float sig_harm(float hz, float f0) { const float k = fm_floorf(hz / f0 + 0.5f); return f0 * fm_maxf(k, 1.0f); }   /* f0's harmonic nearest hz */

/* ---------------------------------------------------------------------------------- the clicks --- */
/* a click: a damped sine (a two-pole resonator rung once), its peak at the level asked */
typedef struct { float s1, s2, c, r2, gl, gr; int32_t wait, left; uint8_t src; } sig_clk_t;
static sig_clk_t sig_clk[SIG_NCLK];
static uint8_t sig_clk_next;
static void sig_click(float hz, float lvl, float gl, float gr, int32_t wait, int src)
{
    sig_clk_t *c = &sig_clk[sig_clk_next++ & (SIG_NCLK - 1)];
    const float w = 6.2831853f * fm_clampf(hz, 1000.0f, 0.45f * EN_SR) * (1.0f / EN_SR), ts = SIG_CLK_TAU * EN_SR, r = fm_expf(-1.0f / ts);
    const float x = w * ts, tp = (1.5707963f - 1.0f / x + 1.0f / (3.0f * x * x * x)) / w;   /* the peak's sample: atan(w ts) / w */
    const float a = lvl / (fm_expf(-tp / ts) * fm_sinf(w * tp));
    c->c = 2.0f * r * fm_cosf(w);
    c->r2 = r * r;
    c->s1 = a * r * fm_sinf(w);
    c->s2 = 0.0f;
    c->gl = gl;
    c->gr = gr;
    c->wait = wait;
    c->left = SIG_CLK_LEN;
    c->src = (uint8_t)src;
    sig_live |= src == SG_LEAD ? SB_LEAD : SB_DRUMS;
}
static float sig_bright(const dk_sig_t *s, float b) { return (float)s->clk_lo * fm_exp2f(fm_log2f((float)s->clk_hi / (float)s->clk_lo) * b); }

/* click pattern 1 on the closed hat's lane: each step's place, brightness and level, drawn when the piece's hats change */
static uint8_t sig_ck_place[16];
static float sig_ck_bright[16], sig_ck_lvl[16];
static uint32_t sig_ck_key = ~0u;
static uint16_t sig_rat_flip;                   /* the steps whose ratchet the clicks' plan turns over this block (the sparse plans) */
static void sig_click_hit(const dk_sig_t *s, int st, float vel)
{
    const uint32_t key = hat_key();
    float gl, gr;
    if (key != sig_ck_key) {
        sig_lock(key, 0xC1u);
        for (int k = 0; k < 16; k++) {
            sig_ck_place[k] = (uint8_t)sig_pick(5);
            sig_ck_bright[k] = sig_rand();
            sig_ck_lvl[k] = 0.35f + 0.5f * sig_rand();
        }
        sig_ck_key = key;
    }
    const float hz = sig_bright(s, sig_ck_bright[st]), lvl = 0.5f * (0.6f + 0.4f * sig_ck_lvl[st]) * vel * SIG_U;
    sig_place(sig_ck_place[st], PS_TOP, &gl, &gr);
    sig_click(hz, lvl, gl, gr, 0, L_HAT);
    SIG_HIT(EN_SIG_CLICK);
    if ((s->ratchet ^ sig_rat_flip) >> st & 1u) {   /* the ratchet: a 32nd later, on the mirrored place */
        sig_place(4 - sig_ck_place[st], PS_TOP, &gl, &gr);
        sig_click(hz, 0.8f * lvl, gl, gr, (int32_t)(0.5f * step_len), L_HAT);
    }
}

/* ----------------------------------------------------------------------------------- the noise --- */
/* the open hat's lane: very short high-passed noise, left and right in turn; the snare's: band-passed bursts. Each a half-ms
 * attack and a fall to 40 dB under at its length */
typedef struct { float c[4], s[2], amp, dec, att, ainc, g, gl, gr; int32_t left; uint8_t src, hp; } sig_nz_t;
static sig_nz_t sig_nz[2];                      /* the hats', the bursts' */
static uint8_t sig_hat_side;
static void sig_noise_hit(sig_nz_t *v, float hz, float q, float dur, float lvl, float gl, float gr, int src, int hp)
{
    svf_coefs(v->c, hz, 1.0f / q);
    v->s[0] = v->s[1] = 0.0f;
    v->amp = 1.0f;
    v->dec = fm_expf(-4.6f / (dur * EN_SR));
    v->att = 0.0f;
    v->ainc = 1.0f / SIG_FADE;
    v->g = lvl;
    v->gl = gl;
    v->gr = gr;
    v->left = (int32_t)((dur + 0.004f) * EN_SR);
    v->src = (uint8_t)src;
    v->hp = (uint8_t)hp;
    sig_live |= SB_DRUMS;
}
static void sig_hat_hit(float vel)
{
    float gl, gr;
    sig_hat_side ^= 1u;
    sig_place(sig_hat_side ? 4 : 0, PS_TOP, &gl, &gr);
    sig_noise_hit(&sig_nz[0], 7500.0f, 0.7f, 0.006f, 0.25f * vel * SIG_U, gl, gr, L_HAT, 1);
    sig_nz[0].left = (int32_t)(0.018f * EN_SR);
    SIG_HIT(EN_SIG_HAT);
}
static void sig_burst_hit(const dk_sig_t *s, int lane, float vel)
{
    const float hz = sig_harm(sig_span((float)s->bst_lo, (float)s->bst_hi), mtof((float)kick_note())), q = 3.0f + 9.0f * sig_rand();
    const float norm = 1.0f / (3.5f * fm_sqrtf((1.0f / 3.0f) * 1.5708f * hz / q * (2.0f / EN_SR)));   /* the band's noise to a peak near 1 */
    float gl, gr;
    sig_place(sig_pick(5), PS_BEAT, &gl, &gr);
    sig_noise_hit(&sig_nz[1], hz, q, 0.02f + 0.1f * sig_rand(), 0.3f * (0.6f + 0.4f * vel) * vel * SIG_U * fm_minf(norm, 8.0f), gl, gr, lane, 0);
    SIG_HIT(EN_SIG_BURST);
}

/* ------------------------------------------------------------------------------------ the kick --- */
/* the sine kick: from 3.2 times its note down to it (22 ms), 2 ms in, falling to 1/e in 26 ms, a click on its attack. The pulse:
 * its note near 50 Hz with no sweep, one cycle in, falling 40 dB in 0.35 s */
static struct { float ph, inc, ex, cx, amp, adec, att, ainc, g; uint8_t on; } sig_kv;
static void sig_kick_hit(const dk_sig_t *s, float vel, int pulse)
{
    const float f = kick_freq(50.0f), v = fm_clampf(vel, 0.05f, 1.0f);
    sig_kv.ph = 0.0f;
    sig_kv.inc = f * (1.0f / EN_SR);
    sig_kv.ex = pulse ? 0.0f : 2.2f;
    sig_kv.cx = fm_expf(-1.0f / (0.022f * EN_SR));
    sig_kv.amp = 1.0f;
    sig_kv.adec = pulse ? fm_expf(-4.6f / (0.35f * EN_SR)) : fm_expf(-1.0f / (0.026f * EN_SR));
    sig_kv.att = 0.0f;
    sig_kv.ainc = pulse ? sig_kv.inc : 1.0f / (0.002f * EN_SR);
    sig_kv.g = (pulse ? 0.4f : 0.8f) * v * SIG_U;
    sig_kv.on = 1;
    sig_live |= SB_DRUMS;
    if (!pulse)
        sig_click(sig_bright(s, 0.6f), 0.4f * v * SIG_U, 1.0f, 1.0f, 0, L_KICK);
    SIG_HIT(pulse ? EN_SIG_PULSE : EN_SIG_KICK);
    kick_since = 0.0f;
    if (lane_g[L_KICK] > 0.0f) {
        duck_env = fm_maxf(duck_env, 0.4f + 0.6f * v * v);
        pump_hit = fm_maxf(pump_hit, 0.4f + 0.6f * v * v);   /* (the pad pumps under it as under the kit's kick: copy.inc) */
    }
}

/* ---------------------------------------------------------------------------------- the bleeps --- */
/* a bleep: a short sine (30-150 ms) from the mid pool (the note's octave in 440-2600 Hz) or the high world (the note's harmonic
 * in 8-12 kHz), raised-cosine edges of a cycle or 1.5 ms; some jump a fifth halfway, keeping their phase. Its click sits half
 * as loud a fifth above the higher of its pitches. */
typedef struct { float ph, inc, inc2, gl, gr, lvl; int32_t t, n, half, fade; } sig_bl_t;
static sig_bl_t sig_bl[2];
static uint8_t sig_bl_next;
static void sig_bleep_play(const dk_sig_t *s, int n, float acc)
{
    sig_bl_t *b = &sig_bl[sig_bl_next++ & 1u];
    const float fn = mtof((float)n), high = sig_rand() * 100.0f < (float)s->bl_high ? 1.0f : 0.0f;
    float f, f2, oct = 1.0f, gl, gr;
    if (high) {
        f = sig_harm(8000.0f * fm_exp2f(0.585f * sig_rand()), fn);
        f2 = 1.5f * f;
    } else {
        while (fn * oct < 440.0f)
            oct *= 2.0f;
        while (fn * oct > 2600.0f)
            oct *= 0.5f;
        f = fn * oct;
        f2 = mtof((float)(n + 7)) * oct;
    }
    if (!(sig_rand() * 100.0f < (float)s->bl_flip))
        f2 = f;
    const float fade = fm_maxf(0.0015f * EN_SR, EN_SR / f), dur = (0.03f + 0.12f * sig_rand()) * EN_SR;
    sig_place(sig_pick(5), PS_LEAD, &gl, &gr);
    b->ph = 0.0f;
    b->inc = f * (1.0f / EN_SR);
    b->inc2 = f2 * (1.0f / EN_SR);
    b->gl = gl;
    b->gr = gr;
    b->lvl = 0.1f * (1.0f + 0.3f * acc) * SIG_U;
    b->t = 0;
    b->n = (int32_t)fm_maxf(dur, 4.0f * fade);
    b->half = b->n / 2;
    b->fade = (int32_t)fade;
    sig_live |= SB_LEAD;
    sig_click(fm_maxf(2700.0f, 1.5f * fm_maxf(f, f2)), 0.5f * b->lvl, gl, gr, 0, SG_LEAD);
    SIG_HIT(EN_SIG_BLEEP);
}
static int sig_bleep(int n, float acc)          /* the lead line's note: a bleep where the style plays them (1) */
{
    const dk_sig_t *s = SIG_OF(PS_LEAD);
    if (!s->lead)
        return 0;
    sig_lock((uint32_t)sty(PS_LEAD) << 8 | (uint32_t)par[P_ROOT] << 12 | 2u << 20, (uint32_t)n << 1 | (acc > 0.0f));
    sig_bleep_play(s, n, acc);
    return 1;
}

/* the high line: its note's harmonic nearest 10.63 kHz, held over bars_long bars in 8 segments, each present (-52 dBFS), half (-66) or nearly
 * gone (-80), never all alike; each step and its ends a 5 ms glide */
#define SIG_LINE_CAL 1.4f                       /* the line in the mix to its dBFS at the output, with the lead at 70 (measured alone) */
static struct { float ph, inc, amp, tgt, seg_len; int32_t t; uint8_t gate[8], k, on; } sig_hl;
static void sig_line_start(int bars_long)
{
    int k, same = 1;
    sig_lock((uint32_t)sty(PS_LEAD) << 8 | (uint32_t)par[P_ROOT] << 12 | 3u << 20, (uint32_t)kick_note());
    for (k = 0; k < 8; k++) {
        const float u = sig_rand();
        sig_hl.gate[k] = (uint8_t)(u < 0.45f ? 2 : u < 0.6f ? 1 : 0);
        same &= sig_hl.gate[k] == sig_hl.gate[0];
    }
    if (same)
        sig_hl.gate[sig_pick(8)] = sig_hl.gate[0] ? 0 : 2;
    sig_hl.ph = 0.0f;
    sig_hl.inc = sig_harm(10630.0f, mtof((float)kick_note())) * (1.0f / EN_SR);
    sig_hl.amp = 0.0f;
    sig_hl.seg_len = 2.0f * step_len * (float)bars_long;
    sig_hl.t = 0;
    sig_hl.k = 0;
    sig_hl.on = 1;
    sig_live |= SB_LEAD;
    SIG_HIT(EN_SIG_LINE);
}
static void sig_bar(void)                       /* a bar line: the high line sounds for s->line bars and rests as long, where the lead plays */
{
    const dk_sig_t *s = SIG_OF(PS_LEAD);
    if (s->line && bars % (2u * s->line) == 0u && ar_ok(EN_TR_ACID, 0))
        sig_line_start(s->line);
}

/* ------------------------------------------------------------------------------- the data kit --- */
/* one voice: a hit from the keys or a recording fades the sounding one out over SIG_FADE samples, then starts; one from the plan
 * waits for a quiet voice (the sparse plans, below). fsk: a square keyed between a mark and a space tone by a 16-bit shift register,
 * each bit 0.5-2 units long at 150, 300 or 600 baud, through a band-pass between the two. morse: a sine keyed by the piece's bit
 * pattern, a unit a 32nd. dial: the piece's eight dyads, one a step, sounding 60 % of it. data: a burst built like a cracked file, its blocks made as it plays: a few bytes repeated at a pitch (buzz), a constant
 * byte (padding), a payload (text, a table's rows or noise) and zeros (silence). Pitches are the scale's nearest notes. */
#define SIG_NBLK 9
typedef struct { uint8_t kind, plen, val, pat[8]; int32_t len; float f; } sig_blk_t;
static struct {
    uint8_t kind, on, next, nbk, bk, flav;
    int32_t t, n, cut, unit, left, bt, head;    /* samples: into the event, its length, the fade under a new hit; a unit, left in it */
    float gl, gr, lvl, env, ph, ph2, inc, inc2, im, is, c[4], s[2], acc;
    uint16_t reg;                               /* fsk: the shift register */
    uint32_t rs;                                /* its own numbers through the event, so other hits leave it as it was */
    int32_t bit, row;                           /* morse: the unit; dial: the digit; data: the payload's byte, a table's first row */
    sig_blk_t blk[SIG_NBLK];
} sig_dv;
static uint64_t sig_morse;                      /* the piece's morse (bit u: key down in unit u) and its units */
static uint8_t sig_morse_n, sig_dial[8];        /* the piece's dial: row << 2 | column each */
static uint32_t sig_pc_key = ~0u;
static uint8_t sig_dv_pend;                     /* the kind waiting for the fade */
static float sig_dv_pvel;
static uint32_t sig_dv_pseed;                   /* its numbers, from its hit */
static float sig_dv_rand(void)
{
    sig_dv.rs = sig_dv.rs * 1664525u + 1013904223u;
    return (float)(sig_dv.rs >> 8) * (1.0f / 16777216.0f);
}

/* the sparse plans' state (below): each lane's plan for its bar, the data kit's events in it */
typedef struct { uint32_t at; uint16_t on, on2, flip, swap; uint8_t k, rot; } sp_lane_t;
typedef struct { uint8_t step, kind, slot; } sp_ev_t;
#define SP_NEV 8                                /* data events in a bar, at most (four kinds, a base and three added each: rarely two) */
static sp_lane_t sp_ln[EN_NLANE];
static sp_ev_t sp_ev[SP_NEV];
static uint8_t sp_nev;
static uint8_t sig_pl[EN_NLANE];                /* the plan's kind for a lane's hit to come (0: a written hit, or one from the keys) */
static uint32_t sig_pl_id;                      /* the data event's own numbers */
static void sig_plan_reset(void)
{
    for (int l = 0; l < EN_NLANE; l++) {
        sp_ln[l].at = 0u;
        sig_pl[l] = 0;
    }
    sp_nev = 0;
    sig_rat_flip = 0;
}

static void sig_silence(void)                   /* every signal voice quiet at once */
{
    for (int k = 0; k < SIG_NCLK; k++)
        sig_clk[k].left = 0;
    sig_nz[0].left = sig_nz[1].left = 0;
    sig_bl[0].t = sig_bl[0].n = sig_bl[1].t = sig_bl[1].n = 0;
    sig_kv.on = sig_hl.on = sig_dv.on = sig_dv_pend = 0;
    sig_live = 0;
}
static void sig_reset(void)                     /* quiet, and the numbers, turns and patterns as at power-on */
{
    sig_silence();
    for (int l = 0; l < EN_NLANE; l++)
        sig_step[l] = 0;
    sig_clk_next = sig_bl_next = sig_hat_side = 0;
    sig_rng = SIG_SEED;
    sig_noise = 0x2F6B1u;
    sig_ck_key = sig_pc_key = ~0u;
    sig_plan_reset();
}

static void sig_patterns(void)                  /* the piece's morse and dial, drawn when its perc changes */
{
    int u = 0, k;
    sig_lock(perc_key(), 0xD1u);
    sig_morse = 0u;
    for (k = 0; k < 12 && u < 64; k++) {
        const int len = sig_rand() < 0.4f ? 3 : 1, gap = sig_rand() < 0.3f ? 3 : 1;
        for (int i = 0; i < len && u < 64; i++, u++)
            sig_morse |= 1ull << u;
        u += gap;
    }
    sig_morse_n = (uint8_t)(u < 64 ? u : 64);
    for (k = 0; k < 8; k++)
        sig_dial[k] = (uint8_t)(sig_pick(4) << 2 | sig_pick(4));
}

static void sig_data_plan(void)                 /* a burst's blocks: buzz, padding, payload, silence, then 2-5 more */
{
    int k, n = 4 + 2 + sig_pick(4);
    float fmin = 1e9f;
    int32_t total = 0;
    for (k = 0; k < n && k < SIG_NBLK; k++) {
        sig_blk_t *b = &sig_dv.blk[k];
        const float u = sig_rand();
        b->kind = (uint8_t)(k < 4 ? k : u < 0.3f ? DB_BUZZ : u < 0.5f ? DB_PAD : u < 0.8f ? DB_LOAD : DB_NULL);
        switch (b->kind) {
        case DB_BUZZ:
            b->plen = (uint8_t)(3 + sig_pick(6));
            for (int i = 0; i < b->plen; i++)
                b->pat[i] = (uint8_t)sig_pick(256);
            b->f = sig_hz(sig_span(220.0f, 2400.0f));
            b->len = (int32_t)((float)(10 + sig_pick(31)) / b->f * EN_SR);
            fmin = fm_minf(fmin, b->f);
            break;
        case DB_PAD:
            b->val = (uint8_t)(8 + sig_pick(17));
            b->len = (int32_t)((0.008f + 0.032f * sig_rand()) * EN_SR);
            break;
        case DB_LOAD:
            b->val = (uint8_t)sig_pick(3);      /* text, rows, noise */
            b->f = 4000.0f + 8000.0f * sig_rand();   /* bytes a second */
            b->pat[0] = (uint8_t)sig_pick((int)sizeof SIG_WORDS - 1);
            b->len = (int32_t)((0.025f + 0.085f * sig_rand()) * EN_SR);
            break;
        default:
            b->len = (int32_t)((0.012f + 0.058f * sig_rand()) * EN_SR);
            break;
        }
        total += b->len;
    }
    sig_dv.nbk = (uint8_t)k;
    sig_dv.bk = 0;
    sig_dv.bt = 0;
    sig_dv.n = total;
    sig_dv.head = (int32_t)fm_minf(0.5f * (float)total, fm_maxf(0.003f, 1.5f / fmin) * EN_SR);   /* the burst's own fade: 3 ms and 1.5 cycles of its lowest buzz */
    sig_dv.row = sig_pick(200);
}

static void sig_data_start(int kind, float vel)
{
    float gl, gr;
    sig_place(sig_pick(5), PS_TOP, &gl, &gr);
    sig_dv.kind = (uint8_t)kind;
    sig_dv.on = 1;
    sig_dv.t = 0;
    sig_dv.cut = 0;
    sig_dv.gl = gl;
    sig_dv.gr = gr;
    sig_dv.env = 0.0f;
    sig_dv.ph = sig_dv.ph2 = sig_dv.acc = 0.0f;
    sig_dv.bit = -1;
    sig_dv.left = 0;
    switch (kind) {
    case DV_FSK: {
        static const uint16_t BAUD[3] = {150, 300, 600};
        const float *pr = FSK_PAIR[sig_pick(4)];
        const float m = sig_hz(pr[0]);
        float sp = sig_hz(pr[1]);
        if (sp < m * 1.05f)                     /* (two tones, whatever the scale) */
            sp = m * 1.19f;
        sig_dv.im = m * (1.0f / EN_SR);
        sig_dv.is = sp * (1.0f / EN_SR);
        svf_coefs(sig_dv.c, fm_sqrtf(m * sp), 1.0f / 1.2f);
        sig_dv.s[0] = sig_dv.s[1] = 0.0f;
        sig_dv.reg = (uint16_t)(1 + sig_pick(0xFFFE));
        sig_dv.unit = (int32_t)(EN_SR / (float)BAUD[sig_pick(3)]);
        sig_dv.n = (int32_t)(1.1f * 48.0f * (float)sig_dv.unit);
        sig_dv.lvl = 0.1f;
        break;
    }
    case DV_MORSE:
        sig_dv.inc = sig_hz(700.0f) * (1.0f / EN_SR);
        sig_dv.unit = (int32_t)(0.5f * step_len);
        sig_dv.n = sig_dv.unit * sig_morse_n;
        sig_dv.lvl = 0.14f;
        break;
    case DV_DIAL:
        sig_dv.unit = (int32_t)step_len;
        sig_dv.n = sig_dv.unit * 8;
        sig_dv.lvl = 0.07f;
        break;
    default:
        sig_data_plan();
        sig_dv.lvl = 0.25f;
        break;
    }
    sig_dv.lvl *= vel * SIG_U;
    sig_dv.rs = sig_rng;
    sig_live |= SB_DRUMS;
    SIG_HIT(EN_SIG_FSK + kind);
}

static void sig_data_pat(void)                  /* the piece's morse and dial, drawn again when its perc changes */
{
    if (perc_key() != sig_pc_key) {
        sig_patterns();
        sig_pc_key = perc_key();
    }
}

static void sig_data_hit(const dk_sig_t *s, float vel)   /* a hit from the keys or a recording: a kind by the style's weights */
{
    int w[4] = {s->w_fsk, s->w_morse, s->w_data, s->w_dial}, k = 0, pick;
    if (!(w[0] | w[1] | w[2] | w[3]))
        w[0] = w[1] = w[2] = w[3] = 1;
    w[par[P_KIT_PERC] & 3] *= SIG_LEAN;         /* the piece's perc kit leans the kit toward one of its voices */
    sig_data_pat();
    sig_lock(sig_lane_key(L_PERC), (uint32_t)L_PERC << 4 | sig_step[L_PERC]);
    pick = sig_pick(w[0] + w[1] + w[2] + w[3]);
    while (k < 3 && pick >= w[k])
        pick -= w[k++];
    if (sig_dv.on) {                            /* the sounding one fades first */
        sig_dv.cut = (int32_t)SIG_FADE;
        sig_dv_pend = (uint8_t)(k + 1);
        sig_dv_pvel = vel;
        sig_dv_pseed = sig_rng;
#ifdef EN_HOST
        en_sig_cuts++;
#endif
    } else {
        sig_data_start(k, vel);
    }
}

static void sig_data_place(int kind, float vel) /* a hit from the plan: its kind and its own numbers; a sounding one plays out */
{
    sig_data_pat();
    if (sig_dv.on || sig_dv_pend)
        return;
    sig_lock(sig_pl_id, 0xDAu);
    sig_data_start(kind, vel);
}

/* ---------------------------------------------------------------------------- the sparse plans --- */
/* Where the style's signals play a lane, the composer's hits on it come from a plan by the sparse rules, not from the pattern: the
 * clicks a euclidean k of 16 (3 to 9) rotated; the bursts on 18 % of the steps; the kick its written hits and a few more off the beats
 * (22 % of those steps), the pulse on 60 % of the beats and 12 % of the rest; the data kit 2 to 4 events of a kind in 16 bars, each
 * at a step of its own bar, of the piece's own kind (its perc kit) and of the others at their style weights' small share, one at a
 * time. A plan is rolled for each 16 bars (its epoch), and each 4-bar block changes one thing in it: a step turned over or a hit
 * moved; k or the turn nudged, a ratchet turned over or a step's presence swapped; an event moved, added or dropped. Every number
 * comes from the lane's sound (its kit, the style, the root), the epoch, the block and the step, so the same piece plays the same
 * events and a block's bars repeat. An event plays when its own presence is under the lane's density (Density 50: 0.6), and late
 * by its own share of the style's looseness, the same each time it plays. The part, the break, fills, THIN, the arrangement, the
 * lane's probability and its level gate the plan's hits as they gate written ones. */
#define SP_DENS 0.012f                          /* a lane's Density to the plans' density */
#define SP_SIDE 0.05f                           /* a data kind not the piece's own: its weight times this */
#define SP_DRIFT 0.35f                          /* steps: the latest an event drifts, at loose_pct 100 */
enum { SPK_KICK = 1, SPK_PULSE };               /* the kick lane's plan: what a hit plays */
static uint32_t sp_s;
static void sp_at(uint32_t key, uint32_t a, uint32_t b, uint32_t c)   /* the numbers of one thing in a plan */
{
    sp_s = mix32(key * 0x9E3779B1u ^ mix32(a * 0x85EBCA6Bu ^ mix32(b * 0xC2B2AE35u ^ mix32(c + 0x51C7u))));
}
static float sp_u(void)
{
    sp_s = sp_s * 1664525u + 1013904223u;
    return (float)(sp_s >> 8) * (1.0f / 16777216.0f);
}
static int sp_n(int n) { const int k = (int)(sp_u() * (float)n); return k < n ? k : n - 1; }
static int sp_bit(uint32_t m, int k)            /* m's k-th set bit */
{
    for (int i = 0; i < 16; i++)
        if (m >> i & 1u && k-- == 0)
            return i;
    return 0;
}
static uint16_t sp_mutate(uint16_t on, uint16_t keep, int n)   /* a block's change: a step turned over, or a hit moved a step or two to an empty one (keep: left alone) */
{
    const float t = sp_u(), a = sp_u(), b = sp_u(), c = sp_u();
    const uint16_t fr = (uint16_t)(((1u << n) - 1u) & ~(uint32_t)keep), live = on & fr;
    if (!fr)
        return on;
    if (t >= 0.5f && live) {
        const int src = sp_bit(live, (int)(a * (float)bits16(live))), d = 1 + (int)(c * 2.0f), dst = (src + (b < 0.5f ? 2 * n - d : d)) % n;
        if (!((on | keep) >> dst & 1u))
            return (uint16_t)((on & ~(1u << src)) | 1u << dst);
    }
    return (uint16_t)(on ^ 1u << sp_bit(fr, (int)(a * (float)bits16(fr))));
}
static float sp_weight(const dk_sig_t *s, int kind)   /* a data kind's weight: the piece's own 1, the others a share of the style's */
{
    const int w[4] = {s->w_fsk, s->w_morse, s->w_data, s->w_dial};
    if (kind == (par[P_KIT_PERC] & 3))
        return 1.0f;
    return SP_SIDE * (float)(w[0] | w[1] | w[2] | w[3] ? w[kind] : 1);
}

static void sp_roll_data(const dk_sig_t *s, uint32_t key, uint32_t cyc, int n)   /* the data events in this bar of the epoch */
{
    const uint32_t ep = cyc >> 4, bar = cyc & 15u;
    const int j = (int)(cyc >> 2 & 3u), own = par[P_KIT_PERC] & 3;
    sp_nev = 0;
    for (int i = 0; i < 4; i++) {               /* the piece's own kind first: it wins a step two kinds share */
        const int kind = (own + i) & 3;
        uint8_t eb[8], es[8], sl[8];
        uint32_t used = 0;
        int ne = 0, k, m, want;
        if (sp_weight(s, kind) <= 0.0f)
            continue;
        sp_at(key, 0xD0u + (uint32_t)kind, ep, 0u);
        want = 2 + sp_n(3);
        while (bits16(used) < want)
            used |= 1u << sp_n(16);
        for (k = 0; k < 16; k++)
            if (used >> k & 1u) {
                eb[ne] = (uint8_t)k;
                es[ne] = (uint8_t)sp_n(n);
                sl[ne] = (uint8_t)ne;
                ne++;
            }
        for (m = 1; m <= j; m++) {              /* the blocks' changes: add one, drop one (never the last) or move one a few steps */
            sp_at(key, 0xE0u + (uint32_t)kind, ep, (uint32_t)m);
            const float t = sp_u(), pick = sp_u(), r1 = sp_u(), r2 = sp_u(), r3 = sp_u();
            k = (int)(pick * (float)ne);
            if (!ne || t < 0.34f || (t < 0.67f && ne == 1)) {
                eb[ne] = (uint8_t)(r1 * 16.0f);
                es[ne] = (uint8_t)(r2 * (float)n);
                sl[ne] = (uint8_t)(8 + m);
                ne++;
            } else if (t < 0.67f) {
                for (ne--; k < ne; k++) {
                    eb[k] = eb[k + 1];
                    es[k] = es[k + 1];
                    sl[k] = sl[k + 1];
                }
            } else {
                const int st = (int)es[k] + (r3 < 0.5f ? -1 : 1) * (1 + (int)(r1 * 3.0f));
                es[k] = (uint8_t)(st < 0 ? 0 : st > n - 1 ? n - 1 : st);
            }
        }
        for (k = 0; k < ne; k++)
            if (eb[k] == bar && sp_nev < SP_NEV) {
                sp_ev[sp_nev].step = es[k];
                sp_ev[sp_nev].kind = (uint8_t)kind;
                sp_ev[sp_nev].slot = sl[k];
                sp_nev++;
            }
    }
}

static void sp_roll(int l, const dk_sig_t *s, uint32_t key, uint32_t cyc, int n)   /* lane l's plan for this bar of its epoch */
{
    sp_lane_t *p = &sp_ln[l];
    const uint32_t ep = cyc >> 4;
    const int j = (int)(cyc >> 2 & 3u);
    int k, m;
    p->on = p->on2 = p->flip = p->swap = 0;
    switch (l) {
    case L_KICK:
        for (k = 0; k < n; k++) {
            sp_at(key, 0xA0u, ep, (uint32_t)k);
            p->on |= (uint16_t)((sp_u() < 0.22f && (k & 3)) << k);
            sp_at(key, 0xA1u, ep, (uint32_t)k);
            p->on2 |= (uint16_t)((sp_u() < ((k & 3) ? 0.12f : 0.6f)) << k);
        }
        for (m = 1; m <= j; m++) {
            sp_at(key, 0xA2u, ep, (uint32_t)m);
            p->on = sp_mutate(p->on, 0x1111u, n);   /* (the beats are the written kick's) */
            sp_at(key, 0xA3u, ep, (uint32_t)m);
            p->on2 = sp_mutate(p->on2, 0u, n);
        }
        break;
    case L_SNARE:
        for (k = 0; k < n; k++) {
            sp_at(key, 0xB0u, ep, (uint32_t)k);
            p->on |= (uint16_t)((sp_u() < 0.18f) << k);
        }
        for (m = 1; m <= j; m++) {
            sp_at(key, 0xB2u, ep, (uint32_t)m);
            p->on = sp_mutate(p->on, 0u, n);
        }
        break;
    case L_HAT:
        sp_at(key, 0xC0u, ep, 0u);
        p->k = (uint8_t)(3 + sp_n(7));
        p->rot = (uint8_t)sp_n(16);
        for (m = 1; m <= j; m++) {
            sp_at(key, 0xC1u, ep, (uint32_t)m);
            const float t = sp_u(), a = sp_u();
            if (t < 0.25f)
                p->k = (uint8_t)(a < 0.5f ? (p->k > 3 ? p->k - 1 : 3) : (p->k < 9 ? p->k + 1 : 9));
            else if (t < 0.5f)
                p->rot = (uint8_t)((p->rot + 1 + (int)(a * 3.0f)) & 15);
            else if (t < 0.75f)
                p->flip ^= (uint16_t)(1u << (int)(a * 16.0f));
            else
                p->swap ^= (uint16_t)(1u << (int)(a * 16.0f));
        }
        break;
    default:
        sp_roll_data(s, key, cyc, n);
        break;
    }
}

static int sig_planned(int l)                   /* the style's signals play lane l from their plan */
{
    const dk_sig_t *s = SIG_OF(EN_LANE_GROUP(l));
    return l == L_KICK ? s->kick || s->pulse : l == L_SNARE ? s->snare : l == L_HAT ? s->hats : l == L_PERC ? s->perc : 0;
}
/* step ls of lane l (n steps long) in its cycle cyc (its bar, or its own length's turn): the plan's hit here, its kind (0: none),
 * its level and how late it plays. written: the kick's or the snare's own hit on the step, which the plan keeps */
static int sig_plan(int l, int ls, int n, uint32_t cyc, int written, float *vel, int32_t *late)
{
    const dk_sig_t *s = SIG_OF(EN_LANE_GROUP(l));
    const uint32_t key = sig_lane_key(l), ep = cyc >> 4, at = (mix32(key ^ mix32(cyc * 17u + (uint32_t)n)) ^ (uint32_t)l) | 1u;
    const float rd = (float)par[P_DENS + l] * SP_DENS;
    sp_lane_t *p = &sp_ln[l];
    float pres = 2.0f, lv, off = 0.0f;
    int kind = 0, i;
    if (p->at != at) {
        sp_roll(l, s, key, cyc, n);
        p->at = at;
    }
    switch (l) {
    case L_KICK:
        if (written)
            return SPK_KICK;
        if (par[P_TIME] == 1 && (ls & 1))       /* half time: none on the odd steps */
            return 0;
        if (s->kick && p->on >> ls & 1u) {
            sp_at(key, 0xA0u, ep, (uint32_t)ls);
            (void)sp_u();
            pres = 0.35f + 0.65f * sp_u();
            lv = 0.45f + 0.3f * sp_u();
            off = sp_u();
            kind = SPK_KICK;
            *vel = 0.7f + 0.3f * lv;
        }
        if ((!kind || pres > rd) && s->pulse && p->on2 >> ls & 1u) {
            sp_at(key, 0xA1u, ep, (uint32_t)ls);
            (void)sp_u();
            pres = (ls & 3) ? 0.5f + 0.5f * sp_u() : 0.03f + 0.3f * sp_u();
            off = sp_u();
            kind = SPK_PULSE;
            *vel = 0.9f;
        }
        break;
    case L_SNARE:
        if (written)                            /* the written snare is the backbone; the plan's bursts fall between */
            return 1;
        if (p->on >> ls & 1u) {
            sp_at(key, 0xB0u, ep, (uint32_t)ls);
            (void)sp_u();
            pres = 0.3f + 0.7f * sp_u();
            lv = 0.2f + 0.3f * sp_u();
            off = sp_u();
            kind = 1;
            *vel = 0.6f + 0.4f * lv;
        }
        break;
    case L_HAT: {
        const int kk = n == 16 ? p->k : n < 3 ? 1 : (int)fm_clampf((float)((p->k * n + 8) / 16), 2.0f, (float)(n - 1));   /* (a shorter lane: as many to its length) */
        sig_rat_flip = p->flip;
        if ((ls + p->rot) * kk % n < kk) {
            sp_at(key, 0xC2u, ep, (uint32_t)ls);
            pres = 0.1f + 0.9f * sp_u();
            lv = 0.1f + 0.9f * sp_u();          /* (its presence's other value, which a block may swap in) */
            off = sp_u();
            if (p->swap >> ls & 1u)
                pres = lv;
            kind = 1;
            *vel = 0.9f;
        }
        break;
    }
    default:
        if (sig_dv.on || sig_dv_pend)           /* one data event at a time */
            return 0;
        for (i = 0; i < sp_nev && !kind; i++)
            if (sp_ev[i].step == ls) {
                const int k = sp_ev[i].kind;
                sp_at(key, 0xF0u + (uint32_t)k, ep, (cyc & 15u) << 4 | sp_ev[i].slot);
                pres = sp_u();
                off = sp_u();
                if (pres <= rd * sp_weight(s, k)) {
                    kind = k + 1;
                    sig_pl_id = sp_s;
                    *vel = 0.9f;
                    pres = 0.0f;
                }
            }
        break;
    }
    if (!kind || pres > rd)
        return 0;
    *late = (int32_t)(off * (float)s->loose * (0.01f * SP_DRIFT) * step_len);
    return kind;
}

#ifdef EN_HOST
int en_sig_plan(int l, uint32_t cyc, int ls, int written)   /* the host: lane l's plan at step ls of cycle cyc, the voices quiet: its kind (0 none) */
{
    const uint8_t on = sig_dv.on, pend = sig_dv_pend;
    const int n = par[P_LLEN + l] >= 1 && par[P_LLEN + l] < 16 ? par[P_LLEN + l] : 16;
    float vel = 0.9f;
    int32_t late = 0;
    int kind;
    sig_dv.on = sig_dv_pend = 0;
    kind = ls < n ? sig_plan(l, ls, n, cyc, written, &vel, &late) : 0;
    sig_dv.on = on;
    sig_dv_pend = pend;
    return kind;
}
int en_sig_click_k(void) { return sp_ln[L_HAT].k; }   /* the host: the clicks' k in the plan last asked for */
#endif

/* ----------------------------------------------------------------------------------- the hits --- */
static int sig_fire(int d, float vel)           /* a drum hit: the style's signals play it (1), or the kit (0) */
{
    const dk_sig_t *s = SIG_OF(EN_LANE_GROUP(d));
    switch (d) {
    case L_KICK:
        if (sig_pl[d]) {                        /* the plan's: a kick or the pulse, as it says */
            const int pulse = sig_pl[d] == SPK_PULSE;
            if (pulse ? !s->pulse : !s->kick)
                return 0;
            sig_kick_hit(s, vel, pulse);
            return 1;
        }
        if (s->pulse || s->kick)
            sig_lock(sig_lane_key(d), (uint32_t)d << 4 | sig_step[d]);
        if (s->pulse && sig_rand() * 100.0f < (float)s->pulse)
            sig_kick_hit(s, vel, 1);
        else if (s->kick)
            sig_kick_hit(s, vel, 0);
        else
            return 0;
        return 1;
    case L_SNARE:
    case L_CLAP:
        if (!s->snare)
            return 0;
        sig_lock(sig_lane_key(d), (uint32_t)d << 4 | sig_step[d]);
        sig_burst_hit(s, d, vel);
        return 1;
    case L_HAT:
        if (!s->hats)
            return 0;
        sig_click_hit(s, sig_step[L_HAT] & 15, vel);
        return 1;
    case L_OHAT:
        if (!s->hats)
            return 0;
        sig_hat_hit(vel);
        return 1;
    default:
        if (!s->perc)
            return 0;
        if (sig_pl[d])
            sig_data_place(sig_pl[d] - 1, vel);
        else
            sig_data_hit(s, vel);
        return 1;
    }
}
