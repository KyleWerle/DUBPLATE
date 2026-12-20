/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ----------------------------------------------------------- the acid line --- */
int en_acid_pack(uint8_t *b)
{
    uint32_t acc = 0, bits = 0, o = 0;
    int s;
    for (s = 0; s < EN_NSTEP; s++) {
        const uint32_t v = (en_acid_off[s] & 15u) | (uint32_t)(en_acid_oct[s] & 3u) << 4 | (uint32_t)(en_acid_gate >> s & 1u) << 6 |
                           (uint32_t)(en_acid_acc >> s & 1u) << 7 | (uint32_t)(en_acid_slide >> s & 1u) << 8;
        acc |= v << bits;
        bits += 9;
        while (bits >= 8) {
            b[o++] = (uint8_t)acc;
            acc >>= 8;
            bits -= 8;
        }
    }
    return (int)o;
}
void en_acid_unpack(const uint8_t *b)
{
    uint32_t acc = 0, bits = 0, i = 0;
    int s;
    for (s = 0; s < EN_NSTEP; s++) {
        uint32_t v;
        while (bits < 9) {
            acc |= (uint32_t)b[i++] << bits;
            bits += 8;
        }
        v = acc & 0x1FFu;
        acc >>= 9;
        bits -= 9;
        post(C_ACSTEP, s, (int)((v & 15u) | (v >> 4 & 3u) << 4 | (v >> 6 & 1u) << 6 | (v >> 7 & 1u) << 7 | (v >> 8 & 1u) << 8));
    }
    post(C_ACKEPT, 0, 0);                        /* (the next regrow keeps this line) */
}
void en_acid_step(int s, int off, int oct, int gate, int accent, int slide)
{
    post(C_ACSTEP, s & 15, (off & 15) | (oct & 3) << 4 | (gate ? 1 : 0) << 6 | (accent ? 1 : 0) << 7 | (slide ? 1 : 0) << 8);
}
void en_acid_capture(int s, int note, int accent, int slide) { post(C_ACCAP, (s & 15) | (accent ? 16 : 0) | (slide ? 32 : 0), note & 127); }
void en_pluck_capture(int s, int note) { post(C_CMCAP, s % EN_CM_SLOTS, note < 0 ? 128 : note & 127); }
/* THE PLUCK'S LINE (the Pluck steps page, 0.14.21): deja vu's loop, Loop 16 and Rate 1/16 and Pluck vu 100, read as sixteen steps of the bar, each a rung of
 * the chord's ladder and a level; frozen (P_CM_LOCK) it survives a new piece and is stored with it, six bits a step. */
volatile uint8_t en_cm_rung[EN_CM_SLOTS], en_cm_lvl[EN_CM_SLOTS], en_cm_pos;
void en_pluck_step(int s, int rung, int level) { post(C_CMSTEP, s % EN_CM_SLOTS, (rung & 15) | (level & 3) << 4); }
static int pluck_pack_steps(uint8_t *b, int first, int n)   /* steps first .. first + n - 1, six bits each (rung, level); 0 when all rests */
{
    uint32_t acc = 0, bits = 0, i = 0;
    int s, any = 0;
    for (s = first; s < first + n; s++) {
        const uint32_t v = ((uint32_t)en_cm_rung[s] & 15u) | ((uint32_t)en_cm_lvl[s] & 3u) << 4;
        any |= v != 0;
        acc |= v << bits;
        bits += 6;
        while (bits >= 8) {
            b[i++] = (uint8_t)acc;
            acc >>= 8;
            bits -= 8;
        }
    }
    return any;
}
static void pluck_unpack_steps(const uint8_t *b, int first, int n)
{
    uint32_t acc = 0, bits = 0, i = 0;
    int s;
    for (s = first; s < first + n; s++) {
        uint32_t v;
        while (bits < 6) {
            acc |= (uint32_t)b[i++] << bits;
            bits += 8;
        }
        v = acc & 63u;
        acc >>= 6;
        bits -= 6;
        post(C_CMSTEP, s, (int)v);
    }
}
int en_pluck_pack(uint8_t *b) { return pluck_pack_steps(b, 0, 16); }
void en_pluck_unpack(const uint8_t *b) { pluck_unpack_steps(b, 0, 16); }
int en_pluck_pack_tail(uint8_t *b) { return pluck_pack_steps(b, 16, EN_CM_SLOTS - 16); }
void en_pluck_unpack_tail(const uint8_t *b) { pluck_unpack_steps(b, 16, EN_CM_SLOTS - 16); }
static void ac_roll_w(int st, int what)         /* a step made anew: what 0 all of it, 1 the note, 2 the rhythm (whether it sounds), 3 the accent and the slide */
{
    float dens = (float)par[P_AC_DENS] * 0.01f;
    uint16_t m = (uint16_t)(1u << st);
    if (what == 0 || what == 2) {
        if (frand() < (st == 0 ? fm_minf(dens + 0.3f, 1.0f) : dens))   /* the first step: more often a note */
            ac_gate |= m;
        else
            ac_gate &= (uint16_t)~m;
    }
    if (what <= 1) {
        ac_off[st] = (int8_t)(frand() < 0.8f ? 2 * irand(chord_nt) : irand(nsteps));   /* a chord tone, or now and then not */
        ac_oct[st] = (int8_t)(frand() < 0.55f ? 0 : irand(par[P_AC_RANGE]));
    }
    if (what == 0 || what == 3) {
        if (frand() < 0.3f)
            ac_accent |= m;
        else
            ac_accent &= (uint16_t)~m;
        if (frand() < (float)par[P_AC_SLIDE] * 0.007f)
            ac_slide |= m;
        else
            ac_slide &= (uint16_t)~m;
    }
}
static void ac_roll(int st) { ac_roll_w(st, 0); }

volatile uint8_t en_acid_off[EN_NSTEP], en_acid_oct[EN_NSTEP];
volatile uint16_t en_acid_slide;
static void ac_publish(void)
{
    int s;
    en_acid_gate = ac_gate;
    en_acid_acc = ac_accent;
    en_acid_slide = ac_slide;
    for (s = 0; s < EN_NSTEP; s++) {
        en_acid_off[s] = (uint8_t)ac_off[s];
        en_acid_oct[s] = (uint8_t)ac_oct[s];
    }
    en_acid_len = (uint8_t)par[P_AC_LEN];
}
static void ac_step_set(int s, int off, int oct, int gate, int accent, int slide)   /* the player's edit of a step */
{
    const uint16_t m = (uint16_t)(1u << s);
    ac_off[s] = (int8_t)off;
    ac_oct[s] = (int8_t)oct;
    ac_gate = (uint16_t)(gate ? ac_gate | m : ac_gate & ~m);
    ac_accent = (uint16_t)(accent ? ac_accent | m : ac_accent & ~m);
    ac_slide = (uint16_t)(slide ? ac_slide | m : ac_slide & ~m);
    ac_publish();
}

static void ac_capture(int s, int note, int accent, int slide)   /* Capture: a note played by hand into step s, as the offset and octave nearest it under the chord and scale of now (the line then follows the chords) */
{
    int off, oct, bo = 0, bc = 0, best = 999;
    for (oct = 0; oct < 4; oct++)
        for (off = 0; off < 12 && off < 2 * nsteps; off++) {
            int d = deg + off, o, n, diff;
            d += nsteps * 8;
            o = d / nsteps - 8;
            n = 36 + par[P_ROOT] + steps[d % nsteps] + 12 * (o + oct + par[P_AC_OCT] + par[P_OCT]);   /* (acid_raw, before its register wrap) */
            diff = n > note ? n - note : note - n;
            if (diff < best) {
                best = diff;
                bo = off;
                bc = oct;
            }
        }
    ac_step_set(s, bo, bc, 1, accent, slide);
}

static uint8_t ac_kept;                         /* a stored line was just loaded: the next regrow keeps it (C_ACKEPT) */
static void ac_regrow(void)
{
    int st;
    for (st = 0; st < EN_NSTEP; st++)
        ac_roll(st);
    ac_publish();
}

static void ac_mutate(void)                     /* the loop's end: Mutate (a deja-vu knob) re-rolls steps: 0 holds the line, 100 renews it every loop */
{
    if (par[P_AC_LOCK]) {                       /* frozen: the line as it is */
        ac_publish();
        return;
    }
    const float k = (float)par[P_AC_MUT] * 0.01f;
    float m = k * k + (par[P_AC_MUT] ? 0.05f * evolve : 0.0f);     /* (squared: the low settings stay gentle, the top reaches every step) */
    int st;
    for (st = 0; st < par[P_AC_LEN]; st++)
        if (frand() < m)
            ac_roll_w(st, par[P_AC_CHG] > 0 && par[P_AC_CHG] < 4 ? par[P_AC_CHG] : 0);
    ac_publish();
}

/* the acid's note, as the sixteenth chose it, played when its time comes: on the tick, or after the swing and the looseness (ac_wait: samples; the
 * drums' and the pluck's waits are served with it, drums_wait_step) */
static int32_t ac_wait;
static int32_t bl_wait, stab_wait;               /* the bass line's note and the pad's stab, waiting the same way */
static int bl_pn, bl_phold, bl_prole, bl_pst;    /* the bass note waiting for its swing, how long it holds (sixteenths; 0: Length), its role and step */
#include "roles.inc"
/* THE PHRASE END: on the last beat of a 4-bar phrase the bass may go UP (an octave or a fifth), DIVE an octave over 150 ms, or take its
 * sub OUT for the beat (DK_BL_END_TABLE), never the same twice running. The acid follows: an UP
 * moves its notes with the bass's, a DIVE rests it */
enum { END_NONE, END_UP, END_DIVE, END_SUBOUT, END_N };
static uint8_t bl_endg, bl_end_last, bl_subout;
static int bl_end_iv;                           /* UP's interval */
static float bl_dive_k, bl_so_g = 1.0f;         /* DIVE's glide (0: the page's); SUB OUT's gain, smoothed */
static uint8_t bl_struck, bl_moved;             /* this step the bass struck a note (not a ghost); it moved from the last one */
static uint8_t bl_age;                          /* steps since the bass last struck */
static int bl_last_n;                           /* the bass's last note */
#define BL_SEED 0x2545F491u
static uint32_t bl_rng = BL_SEED;               /* the roles' own numbers, off frand */
static float stab_pe;
static void bl_note(int n, int hold, int role, int st);
static void stab_fire(float envv);
EN_INL int ar_ok(int t, int st);                /* (arrange.inc) */
static struct { int n; uint8_t slid_ok, acc, hat, slide; float dec; } ac_pend;
static int sig_bleep(int n, float acc);        /* (voices/signals.inc) */
static void ac_accent_env(float acc, float dec)   /* a new note's accent (0 .. 1) and its envelope's fall (dec: seconds; an accent falls faster) */
{
    acid.acc = acc;
    acid.edec = fm_expf(-6.9f * 32.0f / (dec * (acc > 0.0f ? 0.6f : 1.0f) * EN_SR));
}
/* the accent of line step s for a note from the keys and a take: the line's own on a step that plays, else the quarters' */
EN_INL int ac_key_acc(uint32_t gate, uint32_t acc, int s) { return gate >> s & 1u ? (int)(acc >> s & 1u) : (s & 3) == 0; }
int en_acid_key_accent(int s) { return ac_key_acc(en_acid_gate, en_acid_acc, s & 15); }
#ifdef EN_HOST
uint32_t en_acid_fired;
#endif
static void acid_fire(void)
{
#ifdef EN_HOST
    en_acid_fired++;
#endif
    const int n = snap_note(PS_LEAD, ac_pend.n), slid = ac_pend.slid_ok && acid.amp_t > 0.0f;
    if (sig_bleep(n, (float)ac_pend.acc)) {     /* the style's bleeps play the line (voices/signals.inc) */
        if (acid.note)
            midi(0x83, acid.note, 0);
        midi(0x93, (uint32_t)n, ac_pend.acc ? 120u : 90u);
        acid.note = (uint8_t)n;
        acid.amp_t = 0.0f;                      /* (a 303 note held from before the bleeps lets go: none drones under them) */
        acid.gate_left = 0;
        acid.sliding = 0;
        en_acid_glow = 1.0f;
        return;
    }
    acid.inc_t = mtof((float)n) * (1.0f / EN_SR);
    if (!slid) {                                /* a new note: the envelope again */
        acid.inc = acid.inc_t;
        acid.env = 1.0f;
        ac_accent_env(ac_pend.hat ? fm_maxf(ac_pend.acc, (float)par[P_LK_HAT] * 0.012f) : (float)ac_pend.acc, ac_pend.dec);   /* (the links: a hat here accents it) */
        acid.amp_t = 1.0f;
        if (acid.note)
            midi(0x83, acid.note, 0);
        midi(0x93, (uint32_t)n, acid.acc > 0.0f ? 120u : 90u);
        acid.note = (uint8_t)n;
    }
    acid.sliding = (uint8_t)slid;
    acid.gate_left = ac_pend.slide ? -1 : (int32_t)(0.55f * step_len);
    en_acid_glow = 1.0f;
}
static int ax_step(int st, int32_t wait);
static void acid_step(int32_t wait)             /* a sixteenth of the acid line (wait: the swing and the looseness, samples) */
{
    const int len = par[P_AC_LEN], st = ac_pos;
    int v, type;
    if (st == 0 && ac_resync_loop) {            /* the answer's settings changed: its count starts at this loop */
        ac_loop0 = ac_loop;
        ac_resync_loop = 0;
    }
    if (st == 0 && par[P_AC_CHANCE]) {          /* Sync: Loop: the whole loop is the answer, every 2nd .. 8th time round, or the loop that starts in the bar before the drums change */
        const uint32_t ev = (uint32_t)par[P_AC_EVERY];
        int due = 0;
        if (par[P_AC_RESP] >= 5)
            due = ev >= 7 ? (ac_fill_bar ? 1 : (!par[P_DD_CHANGE] && (ac_loop - ac_loop0) % 8u == 7u)) : (ac_loop - ac_loop0) % (ev + 2u) == ev + 1u;
        ac_ans_loop = en_acid_ans = (uint8_t)(due && !par[P_BLANK]);
    }
    v = (par[P_AC_CHANCE] ? ac_ans_loop : ac_ans_bar) ? (par[P_AC_RESP] ? par[P_AC_RESP] : ac_style_v) : 0;
    type = v / 5;
    const int ss = acid_src(st, len, type), prev = type == 5 ? (ss + 1) % len : (ss + len - 1) % len;   /* (the step it reads, and the one played before it) */
    const uint16_t m = (uint16_t)(1u << ss);
    en_acid_pos = (uint8_t)st;
    if (acid.play) {                            /* the keys have it: the line steps on, unheard (and the arrangement never lets go of a held key) */
    } else if (!ar_ok(EN_TR_ACID, en_drum_pos)) {   /* the arrangement thins it: the loop steps on, unheard */
        if (acid.gate_left < 0) {
            acid.gate_left = 0;
            acid.amp_t = 0.0f;
        }
    } else if (ax_step(en_drum_pos, wait)) {   /* the bass's expansion has it: the loop steps on, unheard */
    } else if (acid_gate(st, len, v)) {
        if (ac_wait > 0) {                      /* the last note is still waiting (a long push): it sounds now */
            ac_wait = 0;
            acid_fire();
        }
        ac_pend.n = acid_note(ss, v);
        ac_pend.slid_ok = (uint8_t)((ac_slide >> prev & 1u) && (ac_gate >> prev & 1u));
        ac_pend.dec = 0.06f * fm_exp2f((float)par[P_AC_DEC] * 0.05f);   /* 0.06 .. 1.9 s */
        ac_pend.acc = (uint8_t)((ac_accent & m) != 0u);
        ac_pend.hat = (uint8_t)(lk_hat && links_on());
        ac_pend.slide = (uint8_t)((ac_slide & m) != 0u);
        if (wait > 0)
            ac_wait = wait;
        else
            acid_fire();
    } else if (acid.gate_left < 0) {            /* a slide into a rest: let go */
        acid.gate_left = 0;
        acid.amp_t = 0.0f;
    }
    if (++ac_pos >= len) {
        ac_pos = 0;
        ac_loop++;
        ac_mutate();
    }
}

