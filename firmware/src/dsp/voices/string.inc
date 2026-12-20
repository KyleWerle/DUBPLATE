/* THE STRING: a pluck slot may sound as a plucked string (Karplus-Strong) in place of its FM. A short delay line holds a burst of noise;
 * each pass through the loop low-passes it a little, so the top dies before the body, and every burst is new, so every hit differs.
 * The loop is the line (n samples), a two-tap damping filter (its phase delay at the note's pitch) and a first-order all-pass that
 * makes up the fraction, all three tuned at note-on so the loop is the note's period exactly. The loop gain is set from the Decay knob
 * so a note rings the same time at every pitch. Two voices take turns, as the plain sounds' do. The lines are int16 in the pool;
 * a stored sample is rounded to the nearest step (truncation would eat a high note's tail: it passes the loop 2,000 times a second); a
 * value left circling under a step is far under the voice's gate, which ends the note at -62 dB.
 *
 * The playing: a louder note is louder and its burst brighter (the slot's family, as the FM index). Muted: the top dies three times
 * faster again and the burst is darker (the Decay is short already); open: the top's extra loss halved, so it rings on. A note struck
 * twice strikes the string that rings: the pick's touch takes 40 % off the line, then a second burst goes in. Some open notes ring
 * as a harmonic (the slot's harm): the string touched at its middle sounds the octave, pure. Where the string is picked moves +-10 %. */

/* A string slot's numbers. top: how many times faster the top (6 kHz) dies than the note's fundamental, whatever the Decay and the
 * pitch (the references' strings: 3-4; 1: the top rings as long as the body). The damping filter is set from it at note-on, up to its
 * darkest (a zero at Nyquist), so the damping holds at any Decay and pitch.
 * pos: where the string is picked, a share of its length, 0 (no comb) .. 0.5 (the middle: no even harmonics); bright: the burst's
 * two-pole low-pass, in harmonics of the note at CM_VEL0 (louder notes brighter, by the slot's family); g: the level; harm: the share
 * of the open notes that ring as a harmonic. */
typedef struct { float top, pos, bright, g, harm; } st_snd_t;
enum { ST_FM, ST_NYLON, ST_DARK_PIZZ };
/* g: each string's RMS matched to its slot's FM, alone in DAYBREAK Y02 (as FM_GAIN levels the DX voices) */
static const st_snd_t ST_SOUND[] = {
    [ST_FM] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    [ST_NYLON] = {4.0f, 0.20f, 2.0f, 1.47f, 0.2f},       /* soft, round, picked away from the bridge */
    [ST_DARK_PIZZ] = {6.0f, 0.20f, 1.8f, 0.88f, 0.0f},   /* pizzicato: short and dark */
};

/* Which slots are strings (an index into ST_SOUND; ST_FM: the slot's FM). The other STRING-family slots keep their FM: it is more
 * varied from slot to slot. */
static const uint8_t CM_STRING[EN_NCMSND] = {
    [CM_NYLON] = ST_NYLON,
    [CM_NPLAIN + DK_DARK_PIZZ] = ST_DARK_PIZZ,
};
static int st_of(int sn) { return CM_STRING[sn]; }

#define ST_LO_HZ 65.40639f                      /* C2: lower notes play an octave up (or more) */
#define ST_LEN 680                              /* the longest line: EN_SR / ST_LO_HZ = 674.3, with room for the filters' delay */
#define ST_SCALE 22000.0f                       /* a burst's peak in the line (int16): the all-pass may overshoot the peak a little */
#define ST_MUTE_TOP 3.0f                        /* muted: the top's extra loss times this */
#define ST_OPEN_TOP 0.5f                        /* open: times this */
#define ST_TOP_W 0.34368f                       /* 1 - cos(the top's 6 kHz, in radians a sample): the damping's loss there, a pass, over s(1 - s) */
#define ST_TOUCH 0.6f                           /* a second strike: the line kept under the pick's touch */
static int16_t st_buf[2][ST_LEN] EN_POOL;
/* lv: the level the line's ST_SCALE stands for (the note's, before the slot's gain), so a second strike's burst can be scaled to it */
static struct { uint16_t n, i; float s, eta, g, x1, ax, ay, lvl, lv, hz, env, dm, pan; uint8_t snd; uint32_t age; } st[2];

static float st_atanf(float x)                  /* atan for |x| <= 1, within 1e-5 rad */
{
    const float x2 = x * x;
    return x * (0.99997726f + x2 * (-0.33262347f + x2 * (0.19354346f + x2 * (-0.11643287f + x2 * (0.05265332f + x2 * -0.01172120f)))));
}

static float st_lowpass(float hz, float bright, float bright_oct)   /* the burst's one-pole coefficient */
{
    return fm_expf(-FM_TWO_PI * fm_minf(hz * bright * fm_exp2f(bright_oct), 0.45f * EN_SR) / EN_SR);
}

/* A note on voice v at hz: rings to -60 dB in t60 seconds, its burst at level lvl (1 at CM_VEL0), its low-pass bright_oct octaves over the
 * slot's; art: ART_PICK, ART_MUTE or ART_OPEN */
static void st_note(int v, int sn_string, float hz, float lvl, float bright_oct, float t60, float pan, int art)
{
    const st_snd_t *S = &ST_SOUND[sn_string];
    int16_t *b = st_buf[v];
    float lp = 0.0f, lp2 = 0.0f, peak = 0.0f, mean = 0.0f, pos = S->pos * (0.9f + 0.2f * cm_rand()), q;
    int j, n, p;
    if (art == ART_OPEN && cm_rand() < S->harm) {   /* a harmonic: the octave, pure and softer */
        hz *= 2.0f;
        bright_oct -= 1.0f;
        pos = 0.0f;
        lvl *= 0.6f;
    }
    while (hz < ST_LO_HZ)
        hz *= 2.0f;
    q = (S->top - 1.0f) * (art == ART_MUTE ? ST_MUTE_TOP : art == ART_OPEN ? ST_OPEN_TOP : 1.0f) * 6.9f / (t60 * hz * ST_TOP_W);   /* the top's extra loss a pass */
    if (art == ART_MUTE)
        bright_oct -= 1.0f;
    const float D = EN_SR / hz, w = FM_TWO_PI * hz / EN_SR, s = 0.5f * (1.0f - fm_sqrtf(1.0f - 4.0f * fm_minf(q, 0.25f)));
    const float re = 1.0f - s + s * fm_cosf(w), im = s * fm_sinf(w);
    const float fir_pd = st_atanf(im / re) / w;   /* the damping filter's delay at the note */
    n = (int)(D - fir_pd - 0.5f);
    const float d = D - fir_pd - (float)n;        /* the all-pass's share, 0.5 .. 1.5: tuned exactly at w */
    st[v].eta = fm_sinf(0.5f * w * (1.0f - d)) / fm_sinf(0.5f * w * (1.0f + d));
    st[v].g = fm_minf(fm_exp2f(-9.965784f / (hz * t60)) / fm_sqrtf(re * re + im * im), 0.99995f);   /* 10^(-3 T / t60), the filter's loss made up */
    st[v].n = (uint16_t)n;
    st[v].i = 0;
    st[v].s = s;
    st[v].x1 = st[v].ax = st[v].ay = 0.0f;
    /* the burst: noise from the pluck's own numbers, low-passed at bright harmonics, comb-shaped where the string is picked; built in
     * the line itself at a quarter of full scale (so the comb cannot overflow), then levelled to ST_SCALE */
    const float c = st_lowpass(hz, S->bright, bright_oct);
    for (j = -16; j < n; j++) {
        lp = (1.0f - c) * (2.0f * cm_rand() - 1.0f) + c * lp;
        lp2 = (1.0f - c) * lp + c * lp2;
        if (j >= 0)
            b[j] = (int16_t)(lp2 * 8000.0f);
    }
    p = (int)(pos * (float)n + 0.5f);
    if (p > 0)
        for (j = n - 1; j >= p; j--)
            b[j] = (int16_t)(b[j] - b[j - p]);
    for (j = 0; j < n; j++)
        mean += (float)b[j];
    mean /= (float)n;
    for (j = 0; j < n; j++)
        peak = fm_maxf(peak, fm_fabsf((float)b[j] - mean));
    const float k = peak > 0.5f ? ST_SCALE / peak : 0.0f;
    for (j = 0; j < n; j++)
        b[j] = (int16_t)(((float)b[j] - mean) * k);
    st[v].lv = lvl;
    st[v].lvl = lvl * S->g * (1.0f / ST_SCALE);
    st[v].hz = hz;
    st[v].snd = (uint8_t)sn_string;
    st[v].env = 1.0f;
    st[v].dm = fm_expf(-6.9f / (t60 * EN_SR));
    st[v].pan = pan;
    st[v].age = 0;
}

/* A second strike on voice v while it rings, at level lvl: the pick's touch damps the line, then a darker burst (no comb) goes in on
 * top, where the line is now. Returns 0 when v has gone quiet (the caller plays a new note instead). */
static int st_again(int v, float lvl, float bright_oct)
{
    int16_t *b = st_buf[v];
    const int n = st[v].n;
    const uint32_t rng0 = cm_rng;
    float lp = 0.0f, lp2 = 0.0f, peak = 0.0f;
    int j, r;
    if (st[v].env < 0.01f)
        return 0;
    const float c = st_lowpass(st[v].hz, ST_SOUND[st[v].snd].bright, bright_oct - 1.0f);
    for (r = 0; r < 2; r++) {                    /* twice over the same numbers: its peak first, then the burst levelled by it */
        const float k = r ? (peak > 1e-6f ? ST_SCALE * lvl / (st[v].lv * peak) : 0.0f) : 0.0f;
        cm_rng = rng0;
        lp = lp2 = 0.0f;
        for (j = -16; j < n; j++) {
            lp = (1.0f - c) * (2.0f * cm_rand() - 1.0f) + c * lp;
        lp2 = (1.0f - c) * lp + c * lp2;
            if (j < 0)
                continue;
            if (!r)
                peak = fm_maxf(peak, fm_fabsf(lp2));
            else {
                const int at = (st[v].i + j) % n;
                b[at] = (int16_t)fm_clampf((float)b[at] * ST_TOUCH + lp2 * k, -32767.0f, 32767.0f);
            }
        }
    }
    st[v].env = 1.0f;
    return 1;
}

/* Voice v's next n samples into the mix and the sends; returns its level now */
static float st_render(int v, uint32_t n, float g, float rs, float es)
{
    int16_t *b = st_buf[v];
    const float pl = 1.0f - st[v].pan, pr = 1.0f + st[v].pan, s = st[v].s, eta = st[v].eta, lg = st[v].g;
    float x1 = st[v].x1, ax = st[v].ax, ay = st[v].ay;
    const float lvl = st[v].lvl * g;
    uint32_t i = st[v].i, len = st[v].n, j;
    if (st[v].env < 0.0008f)
        return 0.0f;
    for (j = 0; j < n; j++) {
        const float x = (float)b[i], f = x + s * (x1 - x), a = eta * (f - ay) + ax, y = x * lvl * TG(TR_CM, j);
        x1 = x;
        ax = f;
        ay = a;
        b[i] = (int16_t)((int32_t)(a * lg + 32768.5f) - 32768);   /* round to nearest: the sum is positive, so the cast is a floor */
        if (++i == len)
            i = 0;
        mixl[j] += y * pl;
        mixr[j] += y * pr;
        rsend[j] += y * rs;
        esend[j] += y * es;
    }
    st[v].i = (uint16_t)i;
    st[v].x1 = fm_flush(x1);
    st[v].ax = fm_flush(ax);
    st[v].ay = fm_flush(ay);
    st[v].env = fm_flush(st[v].env * fm_exp2f(fm_log2f(st[v].dm) * (float)n));
    st[v].age += n;
    return st[v].env * st[v].lvl * ST_SCALE;
}
