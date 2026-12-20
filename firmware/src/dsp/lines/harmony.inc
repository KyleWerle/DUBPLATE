/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* -------------------------------------------------------------- harmony --- */
static void scale_set(void)
{
    nsteps = en_scale(pool, steps);
    dom_on = 0;                                 /* the natural scale (dom_apply raises the seventh again if the chord is V) */
}

/* THE ANSWER. The acid line asks (the call) and now and then answers: a value type * 5 + dir (0 off; types 1 octave, 2 fifth, 3 third in the scale,
 * 4 mirror, 5 reverse, 6 rotate, 7 sparse, 8 accents; dir 0 .. 4 is two steps down, one, the same, one up, two up: a step is an octave, a fifth, two
 * degrees of the scale, and for the others an octave). It is counted in BARS, so the line's length does not matter, and it can follow the drum
 * drift (Every: Drift): the bar before the drums change. Mirror turns the contour upside down round the line's own middle, so it stays in the
 * line's register. Where a move would leave the register (28 .. 96) it goes the other way. */
static uint8_t ac_ans_bar, ac_ans_loop, ac_fill_bar;   /* this bar (Sync: Bar) or this loop (Sync: Loop) is an answer's; the bar before the drums change */
static uint8_t ac_style_v;                      /* Answer: Style: this bar's answer from the style's phrases (ac_phrase) */
static uint32_t ac_loop;                        /* the times round the line */
static uint32_t ac_bar0, ac_loop0;               /* the bar and the loop the answer's counting starts from (the beginning of the next bar, of the next loop, after its settings change) */
static uint8_t ac_resync_bar, ac_resync_loop;
volatile uint8_t en_acid_ans;                   /* the answer sounding now, for the screen */
static int acid_raw(int s, int dd)              /* step s's note, the chord's degree moved dd degrees, in the register (no answer) */
{
    int d = deg + ac_off[s] + dd, o, n;
    d += nsteps * 8;
    o = d / nsteps - 8;
    n = 36 + par[P_ROOT] + steps[d % nsteps] + 12 * (o + ac_oct[s] + par[P_AC_OCT] + par[P_OCT]);   /* the root: C2 .. B2 */
    while (n > 96)
        n -= 12;
    while (n < 28)
        n += 12;
    return n;
}
int en_scale_len(void) { return nsteps < 1 ? 7 : nsteps; }
int en_acid_midi(int s) { return nsteps ? acid_raw(s & 15, 0) : -1; }
static int ac_centre(void)                      /* the middle of the line's notes (for the mirror) */
{
    int s, lo = 127, hi = 0, len = par[P_AC_LEN] < 1 ? 1 : par[P_AC_LEN] > EN_NSTEP ? EN_NSTEP : par[P_AC_LEN];
    for (s = 0; s < len; s++)
        if (ac_gate >> s & 1u) {
            const int n = acid_raw(s, 0);
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    return hi >= lo ? (lo + hi) / 2 : 60;
}
static int acid_note(int s, int v)              /* acid step s's note, as the call (v 0) or as answer v plays it */
{
    const int type = v / 5, ds = v % 5 - 2;
    int n, sh = 0;
    if (!type) {
        return acid_raw(s, 0);
    } else if (type == 3) {
        n = acid_raw(s, 2 * ds);
    } else {
        n = acid_raw(s, 0);
        if (type == 4) {                        /* mirror: round the line's middle, then folded into the register */
            n = 2 * ac_centre() - n;
            while (n > 96)
                n -= 12;
            while (n < 28)
                n += 12;
        }
        sh = type == 1 ? 12 * ds : type == 2 ? 7 * ds : type >= 4 ? 12 * ds : 0;
    }
    if (sh) {
        int to = n + sh;
        if (to < 28 || to > 96)
            to = n - sh;                        /* the other way (folded back, it would sound as the call did) */
        while (to > 96)
            to -= 12;
        while (to < 28)
            to += 12;
        n = to;
    }
    return n;
}
/* the line's step st when answer v plays: which step of the line it reads (reverse and rotate move them) and whether it sounds */
static int acid_src(int st, int len, int type)
{
    return type == 5 ? len - 1 - st : type == 6 ? ((st - 4) % len + len) % len : st;
}
static int acid_gate(int st, int len, int v)
{
    const int type = v / 5, ss = acid_src(st, len, type);
    return (ac_gate >> ss & 1u) && !(type == 7 && (st & 1)) && !(type == 8 && !(ac_accent >> ss & 1u));
}
int en_acid_preview(int st, int v)
{
    const int len = par[P_AC_LEN] < 1 ? 1 : par[P_AC_LEN] > EN_NSTEP ? EN_NSTEP : par[P_AC_LEN], n = (unsigned)st < EN_NSTEP ? st : 0;
    if (n >= len || nsteps < 1 || !acid_gate(n, len, v))
        return -1;
    return acid_note(acid_src(n, len, v / 5), v);
}

static void pad_retarget(void)                  /* the chord's tones to the four voices */
{
    int from[4], to[4], i;
    chord_nt = en_chord_kind(pool, par[P_ROOT], deg, par[P_CHORD], chord_pcs);
    if (dom_on) {                               /* the dominant's third (the scale's seventh): a semitone up, as the scale has it now */
        const int nat = (par[P_ROOT] + steps[6] - 1) % 12;
        for (i = 0; i < chord_nt; i++)
            if (chord_pcs[i] == nat)
                chord_pcs[i] = (nat + 1) % 12;
    }
    for (i = 0; i < EN_NPAD; i++)
        from[i] = (int)(pad[i].target + 0.5f);
    {   /* the pad's register (C3 .. F5), moved by its octaves and the song's, within C1 .. C8 */
        int sh = 12 * (par[P_PAD_OCT] + par[P_OCT]), lo = 48 + sh, hi = 77 + sh;
        while (lo < 24)
            lo += 12, hi += 12;
        while (hi > 108)
            lo -= 12, hi -= 12;
        en_voice_lead(from, chord_pcs, chord_nt, to, lo, hi);
        if (par[P_VOICING]) {                   /* open: drop 2, the second voice from the top an octave down */
            int a = -1, b = -1;
            for (i = 0; i < EN_NPAD; i++)
                if (a < 0 || to[i] > to[a])
                    a = i;
            for (i = 0; i < EN_NPAD; i++)
                if (i != a && (b < 0 || to[i] > to[b]))
                    b = i;
            if (to[b] - 12 >= lo - 7)
                to[b] -= 12;
        }
        if (par[P_CHORD] == EN_CH_SUS2 || par[P_CHORD] == EN_CH_5THS) {   /* the open chords double their tones: an octave apart, never in unison */
            int j, c, best, used;
            for (i = 1; i < EN_NPAD; i++) {
                for (j = 0, used = 0; j < i; j++)
                    used |= to[i] == to[j];
                if (!used)
                    continue;
                best = to[i];                   /* the nearest free octave of its note, in the pad's range */
                for (c = lo + ((to[i] - lo) % 12 + 12) % 12; c <= hi; c += 12) {
                    for (j = 0, used = 0; j < EN_NPAD; j++)
                        used |= j != i && to[j] == c;
                    if (!used && (best == to[i] || (c - to[i]) * (c - to[i]) < (best - to[i]) * (best - to[i])))
                        best = c;
                }
                to[i] = best;
            }
        }
    }
    for (i = 0; i < EN_NPAD; i++) {             /* each voice takes its note at its next breath (in a mix, the nearest shared one) */
        to[i] = snap_note(PS_PAD, to[i]);
        pad[i].target = (float)to[i];
        en_chord[i] = (uint8_t)to[i];
    }
    en_chord_root = (uint8_t)chord_pcs[0];
    en_chord_n = (uint8_t)chord_nt;
}

static void sm_strike(void);                   /* (bass.inc: the sub motion) */
static void bass_to(int pc)
{
    int n = 36 + pc % 12 + 12 * (par[P_BASSOCT] + par[P_OCT]);   /* C2..B2, its octaves and the song's */
    while (n < 24)                              /* kept where it can be heard: C1 .. B5 */
        n += 12;
    while (n > 83)
        n -= 12;
    bass.gtarget = (float)n;
    if (bass.play || bl_lined())               /* the keys have it: the root waits (a bass line plays its own notes) */
        return;
    bass.target = (float)n;
    sm_strike();
    if (en_playing && bass.midi_note != n) {
        midi(0x82, bass.midi_note, 0);
        midi(0x92, (uint32_t)n, 80);
    }
    bass.midi_note = (uint8_t)n;
}

static float drift_left, drift_total, evolve;   /* evolve: Evolve, 0..1 */
static uint8_t change_pending;
static int hr_left;                             /* a harmonic rhythm: the chord's bars left after this one (the bar line counts; 0 otherwise) */
static int hr_bars(void) { return hr_bars_v(par[P_DRIFT]); }

static void drift_reset(void)
{
    hr_left = hr_bars();
    drift_total = hr_left ? (float)hr_left * 16.0f * step_len : drift_secs(par[P_DRIFT]) * (0.7f + 0.6f * frand()) * EN_SR;
    drift_left = drift_total;
}

/* each genre's chord habits on a 7-note scale (degrees 0..6: I, ii, III, IV, V, VI, VII; the chord is a number of the scale, minor or major): every move to
 * another degree weighs 1; the genre's own moves add to that (the edges: from, to, weight: ii-V-I for lofi, i-VII-VI-VII for house, i-VI-III-VII for synthwave),
 * home adds a pull (tonic); the chord before a phrase's end (every cad_every chords) heads for cad_to and the phrase's end for home, so the tonic is
 * heard on the phrase boundary; back: the move straight back to the chord before (A B A) is allowed (a house loop wants it, a lofi turnaround does not).
 * hr: the genre's harmonic rhythm, bars a chord (0: Drift's clock in seconds, hypno); Drift then halves or doubles it (hr_bars_v). dom: a dominant
 * in minor: on V the scale's seventh degree is raised a semitone (the chord's third, the acid's and the bass's note) so the cadence is a real one.
 * A diminished degree (its fifth a tritone: vii in a major mode, ii in a minor one) is rare, and a leading chord that is one is replaced by V (or IV). */
typedef struct { uint8_t from, to, w; } ch_edge_t;
/* the genres' chord habits are in dk_styles.h (DK_CHT_TABLE: the same fields, the edges as {from, to, weight}) */
static const dk_cht_t CHT[] = DK_CHT_TABLE;
STYLE_ROWS(CHT);
static volatile uint8_t ps_style[PS_N];         /* each style group's style (amb.h PS_*): all the same until a mix sets them apart */
EN_INL int sty(int group) { return ps_style[group]; }   /* (inline: the hot code runs from RAM, too far to call flash) */
void en_part_style(int group, int g)
{
    if ((unsigned)group < PS_N)
        ps_style[group] = (uint8_t)((unsigned)g < EN_NGENRE ? g : 0);
}
int en_part_style_of(int group) { return (unsigned)group < PS_N ? ps_style[group] : 0; }
void en_genre(int g)
{
    int k;
    for (k = 0; k < PS_N; k++)
        en_part_style(k, g);
}
/* THE SIDE PARTS' PLACES (space.pan_pct): width from parts that each keep one place, the hats a little to one side and the perc to the
 * other, the pad's voices spread wider, while the bass, the kick and the snare stay in the middle. Nothing moves over time and nothing
 * alternates hit by hit. A place is a gain on each side, (1 - p, 1 + p) times the part's centre gain, never a phase, so the mono sum is
 * the part as it was; 0 leaves the part where it always sits. */
static const dk_pan_t AUX_PAN[] = DK_AUX_PAN_TABLE;
STYLE_ROWS(AUX_PAN);
static int hr_bars_v(int v)                     /* the genre's bars a chord, by Drift: a quarter below 20, half below 45, double above 80, four times above 95 */
{
    int b = CHT[sty(PS_HARM)].hr;
    if (!b)
        return 0;
    b = v < 20 ? b >> 2 : v < 45 ? b >> 1 : v > 95 ? b << 2 : v > 80 ? b << 1 : b;
    return b < 1 ? 1 : b;
}
static int deg_nat(int k) { return steps[k % 7] - (k % 7 == 6 ? dom_on : 0); }   /* the natural scale's step (without the dominant's raise) */
static int deg_dim(int i) { return nsteps == 7 && (deg_nat(i + 4) - deg_nat(i) + 12) % 12 == 6; }   /* the degree's triad is diminished */
static void dom_apply(void)                     /* the dominant in minor: the seventh degree raised while the chord is V, in a genre that cadences (CHT dom) */
{
    if (nsteps != 7)
        return;
    steps[6] -= dom_on;
    dom_on = (uint8_t)(CHT[sty(PS_HARM)].dom && deg == 4 && steps[6] - steps[4] == 3 && steps[6] < 11);
    steps[6] += dom_on;
}
static uint8_t deg_prev, cad_n;                  /* the chord before this one; the chords since the phrase began */
static uint8_t drop_tonic;                       /* the drop takes the next chord home */
static void chord_to(int i)                     /* the chord is degree i now: every part moves to it */
{
    deg_prev = (uint8_t)deg;
    deg = i;
    ch_heard(i);
    dom_apply();
    pad_retarget();
    pad_leave();
    bass_to(chord_pcs[0]);
    if (par[P_DE_TRIG] == 0)
        bass.env_up = 1;                        /* the drone's envelope: on each chord */
    drift_reset();
}
static void chord_change(void)                  /* to another degree: the genre's own moves first */
{
    static const float W7[7] = {4.0f, 2.0f, 1.0f, 3.0f, 3.0f, 3.0f, 0.4f};
    float w[12], sum = 0.0f, r;
    int i, cad_to = 0;
    const int cg = sty(PS_HARM);
    const int rich = nsteps == 7;
    if (rich) {                                 /* the leading chord: the genre's, unless the mode makes it diminished (then V, or IV) */
        cad_to = CHT[cg].cad_to;
        if (deg_dim(cad_to))
            cad_to = deg_dim(4) ? 3 : 4;
    }
    for (i = 0; i < nsteps; i++) {
        if (i == deg) {
            w[i] = 0.0f;
        } else if (rich) {
            int k;
            w[i] = 1.0f + (i == 0 ? (float)CHT[cg].tonic : 0.0f);
            for (k = 0; k < 8; k++)
                if (CHT[cg].e[k].w && CHT[cg].e[k].from == deg && CHT[cg].e[k].to == i)
                    w[i] += (float)CHT[cg].e[k].w;
            if (!CHT[cg].back && i == deg_prev && deg_prev != deg && cad_n)   /* no A B A (a loop's own chord is the pull back) */
                w[i] = 0.0f;
            if (deg_dim(i))
                w[i] *= 0.15f;                  /* a diminished chord: rare */
            if (cad_n + 1 >= CHT[cg].cad_every && i == cad_to && deg != 0)
                w[i] += 10.0f;                  /* the chord before the phrase's end: its leading chord */
            if (cad_n >= CHT[cg].cad_every && i == 0)
                w[i] += 30.0f;                  /* the phrase's end: home */
        } else {
            w[i] = nsteps == 7 ? W7[i] : i == 0 ? 3.0f : 1.5f;
        }
        sum += w[i];
    }
    r = frand() * sum;
    for (i = 0; i < nsteps; i++) {
        r -= w[i];
        if (r <= 0.0f && w[i] > 0.0f)
            break;
    }
    if (i >= nsteps)
        i = deg == 0 ? (nsteps > 1 ? 1 : 0) : 0;
    {   /* the progression loop: the last 2, 4 or 8 chords repeat (4..6: now and then one is drawn anew); it starts from the chord playing, so a loop of two is
         * the home chord and one other, and a new piece empties it */
        const int lp = par[P_CH_LOOP], ln = lp ? 2 << ((lp - 1) % 3) : 0, dv = lp > 3 ? 25 : 0;
        if (ln != dh_ln) {
            dh_ln = (uint8_t)ln;
            dh_n = dh_i = 0;
        }
        if (ln && dh_n == 0)
            dh[dh_n++] = (uint8_t)deg;
        if (ln && dh_n >= ln) {                  /* the loop is full: its next chord (or, now and then, a new one in its place) */
            const int k = dh_i % ln;
            dh_i = (uint8_t)(k + 1);
            if (dv && frand() * 100.0f < (float)dv)
                dh[k] = (uint8_t)i;
            else if (dh[k] < nsteps)
                i = dh[k];
        } else if (ln) {                         /* filling it */
            dh[dh_n++] = (uint8_t)i;
            dh_i = 0;
        }
    }
    if (drop_tonic) {                           /* the drop: home */
        drop_tonic = 0;
        i = 0;
    }
    cad_n = (uint8_t)(i == 0 && rich && cad_n >= CHT[cg].cad_every ? 0 : cad_n + 1);
    chord_to(i);
}
static void prog_bar(void)                      /* a bar line with the player's progression: the bar's chord */
{
    const int k = pr_i % pr_n;
    pr_i = (uint8_t)((k + 1) % pr_n);
    en_prog_pos = (uint8_t)k;
    change_pending = drop_tonic = 0;
    if (pr[k] < nsteps && pr[k] != deg)
        chord_to(pr[k]);
}
static void ar_drop(int t);                     /* (arrange.inc) */
static void prog_take(int a, int b)             /* C_PROG: a progression's halves (0, 1), off (2), a bar's chord (16 + bar) */
{
    int k;
    if (a == 0) {
        pr_half = (uint32_t)b;
    } else if (a == 1) {
        const uint32_t w = pr_half | (uint32_t)b << 16;
        for (pr_n = 0; pr_n < 8 && (w >> (4 * pr_n) & 15u) != 15u; pr_n++)
            pr[pr_n] = (uint8_t)(w >> (4 * pr_n) & 15u);
        pr_i = 0;
    } else if (a == 2) {
        pr_n = 0;
        dh_n = dh_i = 0;                        /* the walk goes on from the chord playing, its loop filling again */
        if (par[P_BLANK])                       /* (the composer off: the pad played the player's chords, and goes with them) */
            ar_drop(EN_TR_PAD);
    } else if (a >= 16 && (k = a - 16) < pr_n) {
        pr[k] = (uint8_t)b;
        if (en_playing && k == en_prog_pos && b < nsteps && b != deg)
            chord_to(b);                        /* the bar playing: its chord now */
    }
    en_prog_n = pr_n;
}

