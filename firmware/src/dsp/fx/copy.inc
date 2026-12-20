/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ----------------------------------------------------------------- copy --- */
/* A style's copy pad (DK_COPY_TABLE, presets: copy): the pad heard as a copy of a copy, a level of light digital distortion
 * the piece's Wear picks (MOOD moves Wear on a style that names it). Each level, on the pad's own voices as they play:
 *   a soft odd-harmonic drive (a cubic: its harmonics stay inside the band, nothing folds back),
 *   a sample-and-hold at a harmonic of the chord's root (its images land on the root's harmonics; each step band-limited, so
 *   the hold's timing between samples adds no tones of its own),
 *   and the pad's low-pass closed further.
 * Colder levels drive harder, hold coarser and close lower: darker, and still harmonic, never a bright buzz. With it:
 * the kick's pump on the pad, the reverb fed by the pad alone, and the floor (tilted noise into the master).
 * In a style mix each feature follows the group of what it acts on: the level and the pump the pad's (PS_PAD), the level
 * only once the Wear that picks it (a PS_MIX setting) has come over too; the pad-fed reverb and the floor the buses'
 * (PS_MIX, with the Wear); the crackle's scaling the bass's (PS_BASS), which brings the style's vinyl settings. */
static const dk_copy_t COPY[] = DK_COPY_TABLE;
STYLE_ROWS(COPY);
#ifdef EN_HOST
static dk_copy_t copy_test;                      /* en_copy_force: a test's settings over every style's */
static int copy_forced;
#define CPY(g) (copy_forced ? &copy_test : &COPY[g])
#else
#define CPY(g) (&COPY[g])
#endif
int en_style_mood(int g, int *swing)
{
    g = (unsigned)g < EN_NGENRE ? g : 0;
    *swing = COPY[g].swing;
    return COPY[g].mood < P_NPARAMS && COPY[g].swing ? COPY[g].mood : -1;
}
static float copy_wear(void)                    /* the wear, 0 .. 1, where the vinyl playing is a copy style's; -1 elsewhere */
{
    const int w = par[P_NZ_COLOR];
    return CPY(sty(PS_BASS))->levels ? (float)(w < 0 ? 0 : w > 7 ? 7 : w) * (1.0f / 7.0f) : -1.0f;
}

typedef struct {
    float c, ia;                                 /* the drive: its cubic, and 1 / its reference level (1.25 x the pad's recent peak) */
    float ph, inc;                               /* the hold's phase and its step a sample (its rate / EN_SR) */
    float hold[2], prev[2], out[2];              /* the value held, the input a sample ago, the output a sample behind (the band-limited step needs one ahead) */
    float pk;                                    /* the pad's recent peak: up at once, down over about 2 s */
    float dark, cap, top;                        /* the low-pass: its corner scaled by dark, held under cap (Hz); the extra poles held under top */
    float lp[4];                                 /* the two extra poles a channel (copy_block) */
} copy_t;
static copy_t cpy;
static uint8_t cpy_on, cpy_sty;                  /* the level was on last chunk, in this pad style */
static void copy_wake(void)                      /* a level turned on, or the pad's style changed: its state from rest */
{
    if (!cpy_on || cpy_sty != sty(PS_PAD))
        cpy = (copy_t){0};
    cpy_sty = (uint8_t)sty(PS_PAD);
}

static int copy_levels(void)                     /* the pad's copy levels; 0 while the Wear playing is another style's */
{
    return sty(PS_PAD) == sty(PS_MIX) ? CPY(sty(PS_PAD))->levels : 0;
}
static int copy_level(int levels)                /* the level the wear picks: 0 the clean pad .. levels */
{
    const int w = par[P_NZ_COLOR] < 0 ? 0 : par[P_NZ_COLOR] > 7 ? 7 : par[P_NZ_COLOR];
    return (w * levels * 2 + 7) / 14;
}
static void copy_setup(copy_t *s, int level, int levels, float root_hz)   /* a level's settings (1 .. levels), the hold at a harmonic of root_hz */
{
    const float u = (float)level / (float)levels;    /* 0 .. 1, the coldest at 1 */
    const float want = EN_SR / (3.0f + 6.0f * u);   /* the hold's rate: 14.7 kHz down to 4.9 kHz */
    const float k = (float)(int)(want / root_hz + 0.5f);
    s->c = 0.08f + 0.22f * u;
    s->inc = (k < 1.0f ? 1.0f : k) * root_hz * (1.0f / EN_SR);
    s->dark = fm_exp2f(-0.2f - 0.8f * u);       /* the corner 0.2 to 1 octave down */
    s->cap = fm_minf(0.3f * want, 4500.0f * fm_exp2f(-2.32f * u));   /* and under 4.5 kHz falling to 900 Hz, and under the hold's images */
    s->top = 0.25f * want;
}
static inline float copy_drive(const copy_t *s, float x)   /* x (1 - c (x/a)^2), x/a held under 0.8 where the cubic still rises (the reference keeps it there) */
{
    float z = x * s->ia;
    z = z > 0.8f ? 0.8f : z < -0.8f ? -0.8f : z;
    return x * (1.0f - s->c * z * z);
}
/* The pad's stereo bus through the level, in place, a sample late. A hold's step falls between two samples: its value is read
 * there (the input, linear between them) and the step is band-limited with a two-sample polyBLEP (a residual on the sample before
 * and the sample after it), so the hold's images land where its rate puts them and nowhere else. Two more poles half an octave over fc
 * (and under a quarter of the hold's rate) follow: they take the images down and leave the chord's body to the bus's low-pass. */
static void copy_block(copy_t *s, float *l, float *r, uint32_t n, float fc)
{
    const float lc = 1.0f - fm_expf(-FM_TWO_PI * fm_minf(1.41f * fc, s->top) * (1.0f / EN_SR));
    float p = 0.0f, dia;
    uint32_t j;
    for (j = 0; j < n; j++)
        p = fm_maxf(p, fm_maxf(fm_fabsf(l[j]), fm_fabsf(r[j])));
    s->pk = fm_maxf(p, s->pk * fm_expf(-(float)n * (1.0f / (2.0f * EN_SR))));
    dia = (1.0f / (1.25f * s->pk + 1e-9f) - s->ia) / (float)n;   /* (the reference glides across the chunk: a step would ring at the chunks' rate) */
    for (j = 0; j < n; j++) {
        float x[2], y[2];
        int c;
        s->ia += dia;
        x[0] = copy_drive(s, l[j]);
        x[1] = copy_drive(s, r[j]);
        s->ph += s->inc;
        if (s->ph >= 1.0f) {                    /* a hold, tau samples ago (0 .. 1) */
            const float tau = (s->ph -= 1.0f) / s->inc, b0 = 0.5f * tau * tau, b1 = -0.5f * (1.0f - tau) * (1.0f - tau);
            for (c = 0; c < 2; c++) {
                const float v = x[c] - tau * (x[c] - s->prev[c]), d = v - s->hold[c];
                s->hold[c] = v;
                s->out[c] += d * b0;
                y[c] = v + d * b1;
            }
        } else {
            y[0] = s->hold[0];
            y[1] = s->hold[1];
        }
        for (c = 0; c < 2; c++) {
            s->prev[c] = x[c];
        }
        s->lp[0] += lc * (s->out[0] - s->lp[0]);
        s->lp[1] += lc * (s->lp[0] - s->lp[1]);
        s->lp[2] += lc * (s->out[1] - s->lp[2]);
        s->lp[3] += lc * (s->lp[2] - s->lp[3]);
        l[j] = s->lp[1];
        r[j] = s->lp[3];
        s->out[0] = y[0];
        s->out[1] = y[1];
    }
    for (j = 0; j < 4; j++)
        s->lp[j] = fm_flush(s->lp[j]);
    for (j = 0; j < 2; j++) {
        s->hold[j] = fm_flush(s->hold[j]);
        s->prev[j] = fm_flush(s->prev[j]);
        s->out[j] = fm_flush(s->out[j]);
    }
    s->pk = fm_flush(s->pk);
}

/* ------------------------------------------------------------------ pump --- */
/* the kick's pump on the pad (copy.pump_pct): down in 3 ms, held 50 ms, back in about 80 ms. Keyed by the kick itself (drums.inc
 * sets pump_hit, as soft as the kick), not by the compressor; it shapes the pad and its sends together. */
static float pump_hit, pump_e, pump_to;
static uint32_t pump_hold;
static void pump_rest(void)                      /* no pump: no kick waits for one, none is under way */
{
    pump_hit = pump_e = 0.0f;
    pump_hold = 0;
}
static void pad_pump(float *l, float *r, float *s, uint32_t mask, uint32_t at, uint32_t n, float depth)   /* the ring's next n frames from at */
{
    const float ka = 1.0f - fm_expf(-1.0f / (0.003f * EN_SR)), kr = fm_expf(-1.0f / (0.08f * EN_SR));
    uint32_t j;
    if (pump_hit > 0.0f) {
        pump_to = pump_hit;
        pump_hold = (uint32_t)(0.05f * EN_SR);
        pump_hit = 0.0f;
    }
    for (j = 0; j < n; j++) {
        const uint32_t q = (at + j) & mask;
        float g;
        if (pump_hold) {
            pump_hold--;
            pump_e += (pump_to - pump_e) * ka;
        } else {
            pump_e *= kr;
        }
        g = 1.0f - depth * pump_e;
        l[q] *= g;
        r[q] *= g;
        s[q] *= g;
    }
    pump_e = fm_flush(pump_e);
}

/* ----------------------------------------------------------------- floor --- */
/* the floor (copy.floor): softly tilted noise, 1.5 kHz to 7.5 kHz at 12 dB an octave each side (two high-passes, two low-passes), nearly
 * mono (the side 12 dB under the mid), into the master before the compressor so it breathes with the music. Its level follows the
 * wear: off at 0, then rising evenly in dB from -80 dBFS to -61.5 at 7, RMS a channel at the output (its part above 6 kHz at -65 at most). */
#define FLOOR_LO_DB (-80.0f)                    /* the curve's foot (Wear 0, where it is off) */
#define FLOOR_HI_DB (-61.5f)                    /* Wear 7 */
#define FLOOR_NORM 4.84f                         /* the noise's RMS a channel to 1 (tests/host/copy_test.c measures it) */
static uint32_t flr_rng = 0x2545F491u;
static float flr_z[2][4];
static float floor_db(int wear)                  /* the level the wear gives: 0 off (-200) */
{
    return wear <= 0 ? -200.0f : FLOOR_LO_DB + (FLOOR_HI_DB - FLOOR_LO_DB) * (float)(wear > 7 ? 7 : wear) * (1.0f / 7.0f);
}
static float floor_gain(void)                    /* this chunk's: 0 off */
{
    return CPY(sty(PS_MIX))->floor && par[P_NZ_COLOR] > 0 ? fm_db2lin(floor_db(par[P_NZ_COLOR])) * FLOOR_NORM : 0.0f;
}
static void copy_reset(void)                    /* the level, the pump and the floor as at power-on */
{
    cpy_on = 0;
    pump_rest();
    flr_rng = 0x2545F491u;
    for (int c = 0; c < 2; c++)
        flr_z[c][0] = flr_z[c][1] = flr_z[c][2] = flr_z[c][3] = 0.0f;
}
static void floor_block(float *l, float *r, uint32_t n, float g)   /* g: its gain into the master (floor_gain over the master's own gain) */
{
    const float kh = 1.0f - fm_expf(-FM_TWO_PI * 1500.0f / EN_SR), kl = 1.0f - fm_expf(-FM_TWO_PI * 7500.0f / EN_SR);
    uint32_t j;
    int c;
    for (j = 0; j < n; j++) {
        float v[2];
        for (c = 0; c < 2; c++) {
            float x;
            flr_rng = flr_rng * 1664525u + 1013904223u;
            x = (float)(int32_t)flr_rng * (1.0f / 2147483648.0f);
            flr_z[c][0] += kh * (x - flr_z[c][0]);
            x -= flr_z[c][0];
            flr_z[c][1] += kh * (x - flr_z[c][1]);
            x -= flr_z[c][1];
            flr_z[c][2] += kl * (x - flr_z[c][2]);
            flr_z[c][3] += kl * (flr_z[c][2] - flr_z[c][3]);
            v[c] = flr_z[c][3];
        }
        l[j] += (v[0] + 0.25f * v[1]) * g;
        r[j] += (v[0] - 0.25f * v[1]) * g;
    }
    for (c = 0; c < 2; c++) {
        flr_z[c][0] = fm_flush(flr_z[c][0]);
        flr_z[c][1] = fm_flush(flr_z[c][1]);
        flr_z[c][2] = fm_flush(flr_z[c][2]);
        flr_z[c][3] = fm_flush(flr_z[c][3]);
    }
}

#ifdef EN_HOST
void en_copy_force(int levels, int pump_pct, int pad_verb, int floor)
{
    copy_test = (dk_copy_t){(uint8_t)levels, (uint8_t)pump_pct, (uint8_t)pad_verb, (uint8_t)floor, 255, 0};
    copy_forced = levels >= 0;
}
void en_copy_run(int level, int levels, float root_hz, float fc, const float *in, float *out, int n)
{
    copy_t s = {0};
    float z0 = 0.0f, z1 = 0.0f, c;
    int j;
    for (j = 0; j < n; j++)
        out[j] = in[j];
    if (level > 0) {
        copy_setup(&s, level, levels, root_hz);
        fc = fm_minf(fc * s.dark, s.cap);
        for (j = 0; j + 256 <= n; j += 256) {   /* (the bus's chunks; the right channel a copy) */
            float r[256];
            int k;
            for (k = 0; k < 256; k++)
                r[k] = out[j + k];
            copy_block(&s, out + j, r, 256, fc);
        }
    }
    c = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR));   /* the pad bus's 12 dB low-pass */
    for (j = 0; j < n; j++) {
        z0 += c * (out[j] - z0);
        z1 += c * (z0 - z1);
        out[j] = z1;
    }
}
float en_floor_db(int wear) { return floor_db(wear); }
void en_floor_run(int wear, float *l, float *r, int n)
{
    int j;
    for (j = 0; j < n; j++)
        l[j] = r[j] = 0.0f;
    for (j = 0; j + 256 <= n; j += 256)
        floor_block(l + j, r + j, 256, wear > 0 ? fm_db2lin(floor_db(wear)) * FLOOR_NORM : 0.0f);
}
float en_pump_run(int depth_pct, float hit, float *g, int n)   /* the pump's gain after a hit, sample by sample; returns its least */
{
    float l[256], r[256], s[256], least = 1.0f;
    int j, k;
    pump_hit = hit;
    pump_e = 0.0f;
    pump_hold = 0;
    for (j = 0; j < n; j += 256) {
        for (k = 0; k < 256; k++)
            l[k] = r[k] = s[k] = 1.0f;
        pad_pump(l, r, s, 255u, 0u, 256u, (float)depth_pct * 0.01f);
        for (k = 0; k < 256 && j + k < n; k++) {
            g[j + k] = l[k];
            least = fm_minf(least, l[k]);
        }
    }
    return least;
}
#endif
