/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE KICK (KFAM): the piece's kick (kp) is picked inside its kit's family from a seed of the kit, the style and the root, so a piece keeps
 * its kick. Each hit takes a role from its place: an anchor on the beat, a pickup off it, a ghost when soft, a double close after another
 * kick, and now and then a pressure hit (the drop's; a phrase's first beat when the bass leaves room). Its velocity shapes the timbre, not
 * only the level: a hard hit falls from higher, with more impact, FM, membrane and drive; a soft one is short and plain. A bass that
 * holds the sub (held, or on the kicks) makes the kick shorter and higher and takes its weight. */
enum { KR_ANCHOR, KR_PICKUP, KR_GHOST, KR_PRESSURE, KR_DOUBLE };
static const struct { float body, f, weight, imp, gain; } KROLE[5] = {
    [KR_ANCHOR] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    [KR_PICKUP] = {0.7f, 1.06f, 0.4f, 1.25f, 0.9f},
    [KR_GHOST] = {0.5f, 1.08f, 0.0f, 0.6f, 1.0f},
    [KR_PRESSURE] = {1.7f, 0.94f, 2.5f, 0.9f, 1.15f},
    [KR_DOUBLE] = {0.55f, 1.0f, 0.15f, 1.0f, 0.95f}};
static const float KPRESS[KF_N] = {[KF_CONCRETE] = 0.3f, [KF_DUST] = 0.1f, [KF_HIDE] = 0.3f, [KF_PRESSURE] = 0.6f, [KF_SHARD] = 0.1f,
                                   [KF_HOLLOW] = 0.3f};   /* a phrase's first beat: the chance it is a pressure hit */
#define KICK_LEVEL 1.13f                        /* the kicks' level against the mix */
#define KICK_BODY_REF 80.0f                     /* ms: a longer body is louder, by the fourth root of its length */
#define KICK_IMP_GAIN 2.0f                      /* the impact's level back after its low-pass took most of the noise's energy */
#define T26(ms) fm_expf(-2990.0f / ((ms) * EN_SR))   /* a decay's coefficient: 26 dB down in ms milliseconds */
#define T1E(ms) fm_expf(-1000.0f / ((ms) * EN_SR))   /* to 1/e */

static struct { float f0, a, ta, b, tb, body, lvl, imp, ilp, idec, mem, mrat, mdec, fm, frat, fdec, dirt, ddec, weight, gain; } kp;
static uint8_t kp_stale = 1;                    /* the kit or the root changed: kick_shape at the next hit */
static uint8_t kick_st, kick_drop;              /* from the step: the hit's sixteenth; whether it is the drop's */
#define KK_SEED 0x5EEDu
static uint32_t kk_rng = KK_SEED, kick_phrase = ~0u;   /* the kick's own random numbers (off frand); the phrase its articulation is for */
static float kick_since = 1e9f, kick_hard = 1.0f;      /* samples since the last kick; the phrase's articulation */
static struct {
    float ph, inc, ea, eb, ca, cb, amp, adec, att, lvl, ig, ci, ilp, lp, mg, cm, pm, minc, fg, cf, pf, frat, dg, cd, dk, dn, dfl;
    float r1, r2, rl1, rl2, rp, rinc, g;
} kv;                                           /* the sounding hit */

static float kk_rand(void)
{
    kk_rng = kk_rng * 1664525u + 1013904223u;
    return (float)(kk_rng >> 8) * (1.0f / 16777216.0f);
}

static float kr_pick(kr_t r, uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return r.lo + (r.hi - r.lo) * (float)(*s >> 8) * (1.0f / 16777216.0f);
}

static void kick_shape(void)
{
    const kfam_t *f = &KFAM[KK->kfam < KF_N ? KK->kfam : 0];
    uint32_t s = (uint32_t)(KK - KITS) * 2654435761u ^ (uint32_t)sty(PS_BEAT) * 40503u ^ (uint32_t)par[P_ROOT] * 9973u;
    kp.f0 = kr_pick(f->f0, &s);
    kp.a = kr_pick(f->a, &s);
    kp.ta = kr_pick(f->ta, &s);
    kp.b = kr_pick(f->b, &s);
    kp.tb = kr_pick(f->tb, &s);
    kp.body = kr_pick(f->body, &s);
    kp.lvl = kr_pick(f->lvl, &s);
    kp.imp = kr_pick(f->imp, &s);
    kp.ilp = kr_pick(f->ilp, &s);
    kp.idec = kr_pick(f->idec, &s);
    kp.mem = kr_pick(f->mem, &s);
    kp.mrat = kr_pick(f->mrat, &s);
    kp.mdec = kr_pick(f->mdec, &s);
    kp.fm = kr_pick(f->fm, &s);
    kp.frat = kr_pick(f->frat, &s);
    kp.fdec = kr_pick(f->fdec, &s);
    kp.dirt = kr_pick(f->dirt, &s);
    kp.ddec = kr_pick(f->ddec, &s);
    kp.weight = kr_pick(f->weight, &s);
    kp.gain = KICK_LEVEL * fm_sqrtf(fm_sqrtf(kp.body * (1.0f / KICK_BODY_REF))) / (kp.lvl + 0.5f * kp.mem);
    kp_stale = 0;
}

static float kick_freq(float target)            /* the piece's root or its fifth, an octave either way, nearest the family's note */
{
    static const float AT[4] = {0.7492f, 1.0f, 1.4983f, 2.0f};
    const float r = mtof((float)kick_note());
    float best = r, bd = 1e9f;
    for (int i = 0; i < 4; i++) {
        const float d = fm_fabsf(fm_log2f(r * AT[i] / target));
        if (d < bd) {
            bd = d;
            best = r * AT[i];
        }
    }
    return best;
}

static int kick_role(float v, float sub)
{
    if (kick_since < 1.3f * step_len)
        return KR_DOUBLE;
    if (v < 0.45f)
        return KR_GHOST;
    const dk_kacc_t *a = &KACC[sty(PS_BEAT)];
    if (kick_drop || (a->arrive && kick_since > (float)EN_NSTEP * step_len))   /* the drop, or an arrival after a bar or more without a kick */
        return KR_PRESSURE;
    if (kick_st & 1u)
        return KR_PICKUP;
    if (kick_st == 0 && ((bars - 1u) & 7u) == 0 && sub < 0.5f &&
        kk_rand() < (a->phrase == DK_KACC_FAMILY ? KPRESS[KK->kfam < KF_N ? KK->kfam : 0] : (float)a->phrase / 100.0f))
        return KR_PRESSURE;
    return KR_ANCHOR;
}

static void kick_fire(float vel)
{
    const int bm = par[P_BL_MODE];
    const int holds = bm == 0 || bm == 2 || sty(PS_BEAT) == DK_DRILL;   /* (DRILL's 808 carries the sub in any mode) */
    const float sub = holds ? fm_clampf((float)par[P_BASS] * 0.01f, 0.0f, 1.0f) : 0.0f;   /* how much of the sub the bass holds */
    if (kp_stale)
        kick_shape();
    if (((bars - 1u) >> 3) != kick_phrase) {
        kick_phrase = (bars - 1u) >> 3;
        kick_hard = 0.9f + 0.2f * kk_rand();
    }
    const float v = fm_clampf(vel * kick_hard, 0.05f, 1.0f), ex = v * v;
    const int role = kick_role(vel, sub);
    const float rb = KROLE[role].body, rf = KROLE[role].f, rw = KROLE[role].weight, ri = KROLE[role].imp;
    const float f = kick_freq(kp.f0) * rf * (1.0f + 0.08f * sub) * fm_exp2f(lane_tune[L_KICK] * (1.0f / 12.0f));
    const float body = kp.body * rb * (0.75f + 0.25f * v) * (1.0f - 0.35f * sub) * (0.5f + lane_dec[L_KICK]) * (0.94f + 0.12f * kk_rand());
    const float dk = 1.0f + (kp.dirt * (0.8f + 0.2f * drive_k) - 1.0f) * (0.4f + 0.6f * ex);
    float w = kp.weight * rw * (1.0f - 0.8f * sub) * (0.5f + 0.5f * v);
    if (role == KR_PRESSURE)
        w = fm_maxf(w, 0.35f);
    kv.inc = f * (1.0f / EN_SR);
    kv.ph = 0.0f;
    kv.ea = kp.a / f * (0.55f + 0.45f * v) * (0.92f + 0.16f * kk_rand());
    kv.eb = kp.b / f * (0.75f + 0.25f * v);
    kv.ca = T1E(kp.ta);
    kv.cb = T1E(kp.tb);
    kv.amp = 1.0f;
    kv.att = 0.0f;
    kv.adec = T26(body);
    kv.lvl = kp.lvl;
    kv.ig = kp.imp * ri * ex * (0.9f + 0.2f * kk_rand());
    kv.ilp = kp.ilp * (role == KR_GHOST ? 0.5f : 1.0f) * (0.6f + 0.4f * v);
    kv.ci = T26(kp.idec);
    kv.mg = kp.mem * (0.3f + 0.7f * ex) * (0.9f + 0.2f * kk_rand());
    kv.cm = T26(kp.mdec);
    kv.minc = f * kp.mrat * (1.0f / EN_SR);
    kv.pm = 0.0f;
    kv.fg = kp.fm * (0.25f + 0.75f * ex) * (0.9f + 0.2f * kk_rand());
    kv.cf = T26(kp.fdec);
    kv.frat = kp.frat;
    kv.pf = 0.0f;
    kv.dk = dk;
    kv.dn = 1.0f / fm_tanhf(dk);
    kv.dg = 1.0f;
    kv.cd = T26(kp.ddec);
    kv.dfl = fm_clampf((drive_k - 1.0f) * 0.15f, 0.0f, 0.45f);   /* the piece's drive keeps some of the dirt */
    kv.r1 = kv.r2 = w;
    kv.rinc = f * (1.0f / EN_SR);
    kv.g = kp.gain * KROLE[role].gain * v * fm_sqrtf(v);   /* a ghost at 0.4 is 12 dB down, before its shorter body */
    kick_since = 0.0f;
    if (lane_g[L_KICK] > 0.0f) {
        duck_env = fm_maxf(duck_env, 0.4f + 0.6f * ex);   /* a soft kick ducks the mix less */
        pump_hit = fm_maxf(pump_hit, 0.4f + 0.6f * ex);   /* (and pumps the pad less: copy.inc) */
    }
}

/* THE SNARE (SMAT): the piece's snare (sp) is picked inside its kit's material from a seed of the kit, the style and the root, and picked
 * again when any of them changes. Each hit takes a role: a backbone, a ghost (soft), a grace (a flam's), a roll (fills, SN ROLL, rolled
 * hits) or the drop's (the first backbone after a drop). Velocity shapes the timbre: a hard hit falls from higher, with the impact and the
 * metal; a soft one is darker and shorter. Now and then, on a phrase's last bar in the dub styles, one backbone rings longer into the echo. */
enum { SR_BACKBONE, SR_GHOST, SR_GRACE, SR_ROLL, SR_DROP };
static const struct { float body, dec, imp, met, f, gain; } SROLE[5] = {
    [SR_BACKBONE] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    [SR_GHOST] = {0.6f, 0.6f, 0.25f, 0.0f, 0.97f, 1.3f},
    [SR_GRACE] = {0.4f, 0.4f, 0.4f, 0.0f, 1.03f, 1.1f},
    [SR_ROLL] = {0.8f, 0.5f, 0.8f, 0.5f, 1.0f, 1.0f},
    [SR_DROP] = {1.1f, 1.3f, 1.2f, 1.3f, 1.02f, 1.1f}};
#define SNARE_LEVEL 2.7f                        /* the snares' level against the mix */
#define SNARE_BODY 0.4f                         /* the body under the wires: the reference snares are noise-led */
#define SNARE_WIRE_LP 0.5095f                   /* the wires' low-pass, a one-pole at 5000 Hz: the references' wires sit at 1.6-3.2 kHz */
#define SNARE_LOWEST 120.0f                     /* Hz: the body's lowest first tone (the kick and the bass own the low end) */
#define SN_GESTURE_STYLES (1u << DK_HEAVY | 1u << DK_MINIMAL | 1u << DK_GHOST | 1u << DK_DAYBREAK | 1u << DK_ROOTS | 1u << DK_UPDRAFT)   /* the styles whose phrases may end on a snare into the echo */
#define SN_GESTURE_CHANCE 0.125f                /* a phrase's chance of it */

static struct { float pa, pt, bdec, r2, rat, imp, icut, idec, nz, nbp, nq, n1, n2, n2l, met, mrat, mdec, rv, ec, gain; } sp;
static uint32_t sp_key = ~0u;                   /* the kit, style and root sp was picked for */
#define SN_SEED 0x5A4Eu
static uint32_t sn_rng = SN_SEED, sn_gest_phrase = ~0u;   /* the snare's own random numbers (off frand); the phrase its gesture was rolled for */
static uint8_t sn_roll, sn_grace;               /* from the step: the hit is a roll's; the next hit is a flam's grace */
static struct {
    float ph, ph2, inc, inc2, pe, pc, bg, bc, r2, mph, minc, mg, mc, ig, ic, icut, il, n1g, n1c, n2g, n2c, nf, nq, s1, s2, wl, att, g, rs, es;
} sv;                                           /* the sounding hit */

static float sn_rand(void)
{
    sn_rng = sn_rng * 1664525u + 1013904223u;
    return (float)(sn_rng >> 8) * (1.0f / 16777216.0f);
}

static uint32_t snare_key(void)                 /* what the piece's snare and clap are picked from: the kit, the style, the root */
{
    return (uint32_t)(KS - KITS) | (uint32_t)sty(PS_BEAT) << 8 | (uint32_t)par[P_ROOT] << 12;
}

static void snare_shape(uint32_t key)
{
    const smat_t *m = &SMAT[KS->smat < DM_N ? KS->smat : 0];
    uint32_t s = key * 2654435761u;
    sp.pa = kr_pick(m->pa, &s);
    sp.pt = kr_pick(m->pt, &s);
    sp.bdec = kr_pick(m->bdec, &s);
    sp.r2 = kr_pick(m->r2, &s);
    sp.rat = kr_pick(m->rat, &s);
    sp.imp = kr_pick(m->imp, &s);
    sp.icut = kr_pick(m->icut, &s);
    sp.idec = kr_pick(m->idec, &s);
    sp.nz = kr_pick(m->nz, &s);
    sp.nbp = kr_pick(m->nbp, &s);
    sp.nq = kr_pick(m->nq, &s);
    sp.n1 = kr_pick(m->n1, &s);
    sp.n2 = kr_pick(m->n2, &s);
    sp.n2l = kr_pick(m->n2l, &s);
    sp.met = kr_pick(m->met, &s);
    sp.mrat = kr_pick(m->mrat, &s);
    sp.mdec = kr_pick(m->mdec, &s);
    sp.rv = kr_pick(m->rv, &s);
    sp.ec = kr_pick(m->ec, &s);
    sp.gain = kr_pick(m->gain, &s);
    sp_key = key;
}

static int snare_role(float vel)
{
    if (sn_grace)
        return SR_GRACE;
    if (sn_roll)
        return SR_ROLL;
    if (vel < 0.45f)
        return SR_GHOST;
    if (sn_drop) {
        sn_drop = 0;
        return SR_DROP;
    }
    return SR_BACKBONE;
}

static void snare_fire(float vel, float tf, float dec)
{
    const uint32_t key = snare_key();
    const int role = snare_role(vel);
    const float v = fm_clampf(vel, 0.05f, 1.0f), ex = v * v;
    float dk = (0.5f + dec) * KS->sn_dec * SROLE[role].dec * (0.95f + 0.1f * sn_rand()), echo = 1.0f;
    if (key != sp_key)
        snare_shape(key);
    sn_grace = 0;
    if (sec == SEC_BREAK && SECT[sty(PS_MIX)].dub) {   /* a dub breakdown's snare: every one rings into the echo */
        dk *= 1.5f;
        echo = 4.0f;
    } else if (role == SR_BACKBONE && (SN_GESTURE_STYLES >> sty(PS_BEAT) & 1u) && ((bars - 1u) & 7u) == 7u && ((bars - 1u) >> 3) != sn_gest_phrase) {
        sn_gest_phrase = (bars - 1u) >> 3;      /* the phrase's last bar: its first backbone may ring into the echo */
        if (sn_rand() < SN_GESTURE_CHANCE) {
            dk *= 1.5f;
            echo = 4.0f;
        }
    }
    const float f = tf * SROLE[role].f * (0.97f + 0.06f * v), f1 = fm_maxf(KS->sn_f1 * f, SNARE_LOWEST);
    sv.inc = f1 * (1.0f / EN_SR);
    sv.inc2 = (sp.rat > 0.0f ? f1 * sp.rat : KS->sn_f2 * f) * (1.0f / EN_SR);
    sv.ph = sv.ph2 = sv.mph = 0.0f;
    sv.pe = (fm_exp2f(sp.pa * (1.0f / 12.0f)) - 1.0f) * (0.4f + 0.6f * v);
    sv.pc = T1E(sp.pt);
    sv.bg = SNARE_BODY * KS->sn_body * SROLE[role].body;
    sv.bc = T26(sp.bdec * (0.7f + 0.3f * v) * fm_sqrtf(dk));
    sv.r2 = sp.r2;
    sv.minc = f1 * sp.mrat * (1.0f / EN_SR);
    sv.mg = sp.met * SROLE[role].met * ex;
    sv.mc = T26(sp.mdec);
    sv.ig = sp.imp * SROLE[role].imp * ex * (0.9f + 0.2f * sn_rand());
    sv.ic = T26(sp.idec);
    sv.icut = sp.icut * (0.6f + 0.4f * v);
    sv.n1g = KS->sn_noise * sp.nz * (1.0f - sp.n2l);
    sv.n2g = KS->sn_noise * sp.nz * sp.n2l;
    sv.n1c = T26(sp.n1 * dk);
    sv.n2c = T26(sp.n2 * dk);
    sv.nf = fm_clampf(0.42f * sp.nbp * tf * (0.8f + 0.4f * v), 0.1f, 0.95f);   /* the wires' band: brighter when hit harder */
    sv.nq = sp.nq;
    sv.att = 0.0f;
    sv.g = SNARE_LEVEL * sp.gain * SROLE[role].gain * v * fm_sqrtf(v);
    sv.rs = RV_SNARE * sp.rv;
    sv.es = 0.1f * sp.ec * echo;
}

/* THE CLAP (CMAT): the piece's clap (cp) by the kit's snare material, picked from the same seed as the snare. Each hit spaces its bursts a
 * little differently (the snare's own random numbers), so no two claps match. Velocity shapes it: a soft clap has fewer, tighter, darker
 * bursts and a shorter tail; the drop's clap rings longer into the sends. */
#define CLAP_LEVEL 2.2f                         /* the claps' level against the mix */
#define CLAP_MAXB 6
#define CLAP_BURST_MS 10.0f                     /* a burst's fall to 26 dB under, before the next */
#define CLAP_THUMP_MS 50.0f                     /* the low thump's fall */
#define CLAP_GAP_REF 300.0f                     /* the kit's burst gap (samples) that CMAT's gaps are written for */
static struct { float nb, gap, jit, bp, bq, tail, thump, rv, ec, gain; } cp;
static uint32_t cp_key = ~0u;                   /* the kit, style and root cp was picked for */
static struct {
    int32_t at[CLAP_MAXB];                      /* the samples from the hit to each burst */
    uint8_t nb, k;                              /* the bursts, and the next one */
    int32_t t;
    float amp, bc, tc, nf, nq, s1, s2, wl, tph, tinc, tg, tdc, g, rs, es;
} cv;                                           /* the sounding clap */

static void clap_shape(uint32_t key)
{
    const cmat_t *m = &CMAT[KS->smat < DM_N ? KS->smat : 0];
    uint32_t s = key * 2246822519u;
    cp.nb = kr_pick(m->nb, &s);
    cp.gap = kr_pick(m->gap, &s);
    cp.jit = kr_pick(m->jit, &s);
    cp.bp = kr_pick(m->bp, &s);
    cp.bq = kr_pick(m->bq, &s);
    cp.tail = kr_pick(m->tail, &s);
    cp.thump = kr_pick(m->thump, &s);
    cp.rv = kr_pick(m->rv, &s);
    cp.ec = kr_pick(m->ec, &s);
    cp.gain = kr_pick(m->gain, &s);
    cp_key = key;
}

static void clap_fire(float vel, float tf, float dec)
{
    const uint32_t key = snare_key();
    const float v = fm_clampf(vel, 0.05f, 1.0f), drop = drop_hit ? 1.3f : 1.0f;
    const float gap = cp.gap * (KS->cl_gap / CLAP_GAP_REF) * (0.7f + 0.3f * v) * (0.001f * EN_SR);
    int32_t t = 0;
    int k, nb;
    if (key != cp_key)
        clap_shape(key);
    nb = (int)cp.nb - (v < 0.45f ? 1 : 0);
    nb = nb < 1 ? 1 : nb > CLAP_MAXB ? CLAP_MAXB : nb;
    for (k = 0; k < nb; k++) {                  /* each burst a little early or late */
        cv.at[k] = t;
        t += (int32_t)(gap * (1.0f + cp.jit * (2.0f * sn_rand() - 1.0f)));
    }
    cv.nb = (uint8_t)nb;
    cv.k = 0;
    cv.t = 0;
    cv.amp = 0.0f;
    cv.bc = T26(CLAP_BURST_MS);
    cv.tc = T26(cp.tail * (0.5f + dec) * KS->cl_dec * (0.6f + 0.4f * v) * drop);
    cv.nf = fm_clampf(0.18f * cp.bp * tf * (0.75f + 0.5f * v), 0.05f, 0.9f);   /* brighter when hit harder */
    cv.nq = cp.bq;
    cv.tph = 0.0f;
    cv.tinc = 185.0f * tf * (1.0f / EN_SR);
    cv.tg = cp.thump * v;
    cv.tdc = T26(CLAP_THUMP_MS);
    cv.g = CLAP_LEVEL * cp.gain * v * fm_sqrtf(v);
    cv.rs = RV_CLAP * cp.rv * drop;
    cv.es = 0.12f * cp.ec * drop;
}

/* THE HATS (HMAT): the piece's hats (hs) by the kit's hat material, picked from a seed of the kit, the style and the root. The lane's
 * decay stretches the tails, its tune moves both filters; the closed hat chokes the open one. */
#define HAT_LEVEL 2.0f                          /* the hats against the mix: 4-15 dB under the kick, as the references; 2 dB under that by ear */
#define HAT_CHOKE_MS 9.0f                       /* the open hat's fall when the closed one cuts it */
#define HAT_GRAIN_MS 0.4f                       /* a grain's fall */
static struct { float met, spr, mp, nz, hp, hq, lp, atk, f1, tl, t2, ot, grain, vb, vd, gain; } hs;
static uint32_t hs_key = ~0u;                   /* the kit, style and root hs was picked for */
typedef struct {
    float a1, a2, c1, c2, att, ac;              /* the first fall and the tail: their levels and coefficients; the attack */
    float mg, ng, f, q, lk;                     /* the metal's and the noise's gains; the high-pass's coefficient and damping; the low-pass's */
    float x1, x2, lp, ge, gc;                   /* the filters' state; the grain's level and fall */
    uint32_t gthr;                              /* a grain starts when the noise's top 12 bits fall under this (0: plain noise) */
} hatv_t;
static hatv_t hv[2];                            /* the closed hat, the open hat */
/* The ride (drums.ride): a style may play the open-hat lane as a ride, the kit's own open hat unchoked and its tail stretched. */
static const dk_ride_t RIDE[] = DK_RIDE_TABLE;
STYLE_ROWS(RIDE);
static float ride_tail(void) { const dk_ride_t *r = &RIDE[sty(PS_TOP)]; return r->tail ? (float)r->tail * 0.01f : 1.0f; }
static float ride_noise(void) { const dk_ride_t *r = &RIDE[sty(PS_TOP)]; return r->tail ? (float)r->noise * 0.01f : 1.0f; }
#ifdef EN_HOST
uint32_t en_ohat_chokes;
#endif
