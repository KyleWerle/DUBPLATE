/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ---------------------------------------------------------------- pad --- */
/* Breathing voices: each voice swells in, hangs
 * and fades on its own cycle (the pad's envelope: attack, hold, release, rest; each voice's a little
 * longer than the last, so they drift apart), taking its note of the chord as it starts, so the chord
 * forms and dissolves rather than sitting there. The timbre: two saws a few
 * cents apart through two formant band-passes, a vowel that Bright moves from "oo" through "ah" to
 * "eh", with a little of the first formant's low-pass for body. */
typedef struct {
    float ph[4], inc[4], sub;                   /* the two saws Detune apart, a second pair inside them (strings, supersaw), the sub's phase */
    float note, target;                         /* MIDI: the note of this breath, the next one's */
    float t, rate, peak, amp;                   /* t 0..1 through the breath, per 32 samples */
    float fa, fh, fr;                           /* the breath's attack, hold and release, as parts of it */
    float ic[4];                                /* the two filters' states */
    float c1[4], c2[4];                         /* their coefficients: a1, a2, a3, k */
    float vib, pan;
    float hf;                                   /* a handoff's fade: 1 normal */
    uint8_t midi_note, hand;                    /* hand: 1 fading out of the old key, 2 into the new */
    uint8_t voices;                             /* this breath's oscillator (PO_*) */
    uint8_t play;                               /* played from the keys: 1 held, 2 let go (ringing out), 0 not */
    uint8_t pnote;                              /* the key that plays it */
    uint32_t pord;                              /* when it was played (the oldest is taken first) */
    float pamp;                                 /* a played note's envelope, 0..1 */
    float sp, spt, sph, spn;                    /* the timbre's own motion (PFAM): now, its target, its cycle's phase, seconds to the next glint */
    float dr, drt, drn;                         /* the pitch's wander, cents: now, its target, seconds to the next */
    float role;                                 /* how much this note moves: the low notes least, the top most */
} pad_t;
static pad_t pad[EN_NPAD];
static float pad_gate, pad_gain, pad_vol, bright, detune = 0.00144f;
static float pad_cl, pad_clt, pad_focus;        /* the pad's climate (-1 dark, focused .. 1 open), its target, the drop's focus fading */
static float pad_ec = 1.0f, pad_ect = 1.0f;     /* the pad's echo send, times its usual: a phrase's end may throw it */
static uint32_t pad_gest_phrase = ~0u;          /* the phrase its throw was rolled for */
static const float PAD_PAN[EN_NPAD] = {-0.55f, -0.18f, 0.18f, 0.55f};
static const float BREATH[EN_NPAD] = {1.0f, 1.21f, 1.43f, 1.67f};    /* unequal cycles, as 2/1's 12..20 s loops */
static const float START_T[EN_NPAD] = {0.0f, 0.9f, 0.82f, 0.95f};    /* the first breaths overlap */
static const float VOWEL[4][2] = {{320.0f, 800.0f}, {480.0f, 900.0f}, {730.0f, 1090.0f}, {530.0f, 1840.0f}};
static float arcm;                              /* the slow arc, -1 sparse .. +1 full, times Motion */
/* the arc: a slow tide, minutes long, between sparse (-1) and full (+1); Motion sets how far it goes (control) */
static float arc, arc_tgt;
static uint32_t arc_left;
static float pad_filt, pad_lvl = 1.0f, pad_pan, pad_pitch;   /* the pad's LFO, where it goes this chunk */

static float breath(const pad_t *v, float t)    /* rise, hang, fall, rest: the envelope */
{
    if (t < v->fa)
        return 0.5f - 0.5f * fm_cosf(FM_PI * t / v->fa);
    t -= v->fa;
    if (t < v->fh)
        return 1.0f;
    t -= v->fh;
    if (t < v->fr)
        return 0.5f + 0.5f * fm_cosf(FM_PI * t / v->fr);
    return 0.0f;
}

/* the LFOs (the pad's, the drone's): synced to the tempo, 1/4 note .. 32 bars a cycle; sine, triangle,
 * saw, square, sample and hold, or a drift (a smooth wander to a new random place each cycle) */
typedef struct {
    float ph, v, a, b;                          /* the phase (turns); the value -1..1; S&H / drift: from, to */
} lfo_t;
static lfo_t pad_lfo, drone_lfo;
static float frand(void);
#define LFO_SAW_DOWN 6                          /* shapes the bass's motion uses, past the Shape knob's six: a fall */
#define LFO_DIP 7                               /* open, shut, open */
EN_INL float lfo_shape(const lfo_t *l, int shape, float p)   /* the value (-1..1) at phase p (turns) */
{
    switch (shape) {
    case 0: return fm_sinf(FM_TWO_PI * p);
    case 1: return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
    case 2: return 2.0f * p - 1.0f;
    case 3: return p < 0.5f ? 1.0f : -1.0f;
    case 4: return l->b;
    case LFO_SAW_DOWN: return 1.0f - 2.0f * p;
    case LFO_DIP: return p < 0.5f ? 1.0f - 4.0f * p : 4.0f * p - 3.0f;
    default: return l->a + (l->b - l->a) * (0.5f - 0.5f * fm_cosf(FM_PI * p));
    }
}
static void lfo_step(lfo_t *l, float beats, int shape, float n, float step_samples)   /* beats: a cycle's length */
{
    l->ph += n / (step_samples * 4.0f * beats);
    if (l->ph >= 1.0f) {
        l->ph -= (float)(int)l->ph;
        l->a = l->b;
        l->b = mfrand() * 2.0f - 1.0f;
    }
    l->v = lfo_shape(l, shape, l->ph);
}

EN_INL void svf_coefs(float *c, float f, float k)
{
    float g = fm_tanf(FM_PI * fm_clampf(f, 40.0f, 16000.0f) * (1.0f / EN_SR));
    c[0] = 1.0f / (1.0f + g * (g + k));
    c[1] = g * c[0];
    c[2] = g * c[1];
    c[3] = k;
}

EN_INL float svf_lp(float x, const float *c, float *s)   /* TPT SVF (Zavalishin): the low-pass */
{
    float v3 = x - s[1], v1 = c[0] * s[0] + c[1] * v3, v2 = s[1] + c[1] * s[0] + c[2] * v3;
    s[0] = 2.0f * v1 - s[0];
    s[1] = 2.0f * v2 - s[1];
    return v2;
}

static void midi(uint32_t st, uint32_t d1, uint32_t d2);
/* the pad's MIDI notes are queued, and sent by the first core once the pad's render is done (MIDI out is not for the other core to call) */
static uint8_t pq_st[16], pq_d1[16], pq_d2[16], pq_n;
static void pad_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (pq_n < 16u) {
        pq_st[pq_n] = (uint8_t)st;
        pq_d1[pq_n] = (uint8_t)d1;
        pq_d2[pq_n] = (uint8_t)d2;
        pq_n++;
    }
}
static void pad_midi_flush(void)
{
    uint32_t k;
    for (k = 0; k < pq_n; k++)
        midi(pq_st[k], pq_d1[k], pq_d2[k]);
    pq_n = 0;
}
static void pad_breathe(pad_t *v, int i)        /* a new breath: its length, its strength, its note */
{
    float a = pe_atk_s(par[P_PE_ATK]), h = pe_hold_s(par[P_PE_HOLD]), r = pe_rel_s(par[P_PE_REL]),
          secs = a + h + r + pe_rest_s(par[P_PE_REST]);
    secs = fm_maxf(secs, 0.3f);
    v->fa = fm_maxf(a / secs, 0.002f);
    v->fh = h / secs;
    v->fr = fm_maxf(r / secs, 0.002f);
    secs *= BREATH[i] * (0.85f + 0.3f * pfrand());
    v->rate = 32.0f / (secs * EN_SR);
    v->peak = 0.6f + 0.4f * pfrand();
    if (en_playing && v->midi_note)
        pad_midi(0x80, v->midi_note, 0);
    v->note = v->target;
    v->voices = (uint8_t)pad_osc();
    v->midi_note = (uint8_t)v->target;
    {                                           /* its place in the chord: the bottom voice moves least, the top most */
        int k, below = 0;
        for (k = 0; k < EN_NPAD; k++)
            below += k != i && pad[k].target < v->note;
        v->role = 0.6f + 0.233f * (float)below;
    }
    if (en_playing)
        pad_midi(0x90, v->midi_note, (uint32_t)(50.0f + 40.0f * v->peak));
}

/* a new key (piece, root, scale): the voices still singing the old one fade out in about a second and
 * breathe again on the new chord; a voice at rest just takes its new note. Chord drift doesn't do
 * this: there the old notes are meant to hang over */
#define HAND_STEP (32.0f / (1.0f * EN_SR))
static void pad_handoff(void)
{
    int i;
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        if (v->play)                            /* played from the keys: left alone */
            continue;
        if (v->amp > 0.002f && ((float)v->midi_note != v->target || v->voices != pad_osc()))
            v->hand = 1;
        else if (!v->hand)
            v->note = v->target;
    }
}

/* a chord change: a voice singing a note the new chord doesn't have fades out in about a second and
 * breathes in on its new note; a voice on a shared note holds it to the end of its breath */
static void pad_leave(void)
{
    int i, k;
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        int pc = v->midi_note % 12, shared = 0;
        if (v->play)
            continue;
        for (k = 0; k < chord_nt; k++)
            shared |= chord_pcs[k] == pc;
        shared |= (snap_groups >> PS_PAD & 1u) && (snap_pcs >> pc & 1u);   /* (in a mix the pad keeps to the shared notes) */
        if (v->amp > 0.002f && !shared && !v->hand)
            v->hand = 1;
        else if (v->amp <= 0.002f && !v->hand)
            v->note = v->target;
    }
}

static void pad_coefs(pad_t *v, int i)          /* every 32 samples: the breath, pitch, the vowel */
{
    float f, vw, f1, f2;
    int a;
    if (v->hand == 1) {                         /* out of the old key */
        v->hf -= HAND_STEP;
        if (v->hf <= 0.0f) {
            v->hf = 0.0f;
            v->hand = 2;
            v->t = 0.15f;                       /* a breath already rising, on the new chord */
            pad_breathe(v, i);
        }
    } else if (v->hand == 2) {                  /* into the new */
        v->hf += HAND_STEP * 0.6f;
        if (v->hf >= 1.0f) {
            v->hf = 1.0f;
            v->hand = 0;
        }
    }
    if (v->play) {                              /* played: its own envelope (Pad env's attack and release, quicker) */
        float rel = fm_clampf(pe_rel_s(par[P_PE_REL]) * 0.35f, 0.08f, 3.0f),
              atk = fm_clampf(pe_atk_s(par[P_PE_ATK]) * 0.12f, 0.006f, 2.0f);
        if (v->play == 1)
            v->pamp = fm_minf(v->pamp + 32.0f / (atk * EN_SR), 1.0f);
        else if ((v->pamp -= 32.0f / (rel * EN_SR)) <= 0.0f) {
            v->pamp = 0.0f;
            v->play = 0;
            v->note = v->target;
            v->hand = 0;
            v->hf = 1.0f;
            v->t = 0.0f;                        /* a breath from the start: rising again (when it's back) */
            pad_breathe(v, i);
        }
    } else if (!pad_stabs()) {                  /* stabs: the tick plays them */
        v->t += v->rate;
        if (v->t >= 1.0f) {
            v->t -= 1.0f;
            pad_breathe(v, i);
        }
    }
    v->vib += (4.6f + 0.4f * (float)i) * 32.0f / EN_SR;
    if (v->vib >= 1.0f)
        v->vib -= 1.0f;
    {                                           /* the family's motion (PFAM): the timbre's target, then the pitch's wander */
        const int fam = PAD_FAM[pad_snd()];
        const float dt = 32.0f / EN_SR, u = fm_minf(v->t / fm_maxf(v->fa + v->fh + v->fr, 0.01f), 1.0f);   /* u: through the sounding breath */
        switch (PFAM[fam].mode) {
        case SM_EMERGE:
            v->spt = u;
            break;
        case SM_DISSOLVE:
            v->spt = 1.0f - u;
            break;
        case SM_BLOOM:
            v->spt = u < 0.2f ? 0.0f : fm_sinf(FM_PI * (u - 0.2f) * 1.25f);
            break;
        case SM_BREATHE:                        /* its own cycle, each voice's a little longer than the last */
            if (v->sph <= 0.0f)
                v->sph = pd_rand();
            v->sph += dt / ((PFAM[fam].per_lo + (PFAM[fam].per_hi - PFAM[fam].per_lo) * 0.25f * (float)i));
            if (v->sph >= 1.0f)
                v->sph -= 1.0f;
            v->spt = 0.5f - 0.5f * fm_cosf(2.0f * FM_PI * v->sph);
            break;
        case SM_GLINT:                          /* mostly low; now and then a glint, likelier in the top notes */
            if ((v->spn -= dt) <= 0.0f) {
                const float r = pd_rand();
                v->spn = PFAM[fam].per_lo + (PFAM[fam].per_hi - PFAM[fam].per_lo) * pd_rand();
                v->spt = r < 0.25f * v->role ? 0.7f + 0.3f * pd_rand() : 0.25f * pd_rand();
            }
            break;
        default:
            v->spt = 0.5f;
            break;
        }
        v->sp += (v->spt - v->sp) * (PFAM[fam].mode == SM_GLINT ? 0.012f : 0.004f);   /* about 60 ms (a glint) or 180 ms smoothing */
        if ((v->drn -= dt) <= 0.0f) {           /* the pitch wanders toward a new target every 2-6 s; the low notes less */
            v->drn = 2.0f + 4.0f * pd_rand();
            v->drt = PFAM[fam].cents * fm_minf(v->role, 1.0f) * (2.0f * pd_rand() - 1.0f);
        }
        v->dr += (v->drt - v->dr) * 0.0015f;
    }
    f = mtof(v->note + 0.08f * motion * mod[i].v + pad_pitch + 0.01f * v->dr);   /* a slow drift, as tape; the LFO; the family's wander */
    v->inc[0] = f * (1.0f - detune) * (1.0f / EN_SR);   /* Detune: 2.5 .. 25 cents either way */
    v->inc[1] = f * (1.0f + detune) * (1.0f / EN_SR);
    v->inc[2] = f * (1.0f - 0.45f * detune) * (1.0f / EN_SR);   /* the inner pair, a little less apart: four saws, no two beating alike */
    v->inc[3] = f * (1.0f + 0.45f * detune) * (1.0f / EN_SR);
    vw = fm_clampf((float)bright * 0.01f + 0.25f * arcm + 0.2f * motion * mod[(i + 2) % NMOD_PAD].v + 0.4f * pad_filt +
                       0.5f * PFAM[PAD_FAM[pad_snd()]].depth * v->role * (2.0f * v->sp - 1.0f),
                   0.0f, 1.0f) * 2.999f;
    a = (int)vw;
    vw -= (float)a;
    f1 = VOWEL[a][0] + (VOWEL[a + 1][0] - VOWEL[a][0]) * vw;
    f2 = VOWEL[a][1] + (VOWEL[a + 1][1] - VOWEL[a][1]) * vw;
    svf_coefs(v->c1, f1 * (1.0f + 0.03f * (float)i), 0.45f);
    svf_coefs(v->c2, f2 * (1.0f - 0.02f * (float)i), 0.3f);
}

EN_INL float blep_saw(float t, float dt)
{
    float y = 2.0f * t - 1.0f;
    if (t < dt) {
        float x = t / dt;
        y -= x + x - x * x - 1.0f;
    } else if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        y -= x * x + x + x + 1.0f;
    }
    return y;
}

