/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument on the host: the pure parts (Euclid, scales, chords, voice leading, names) and the
 * render (sound, no NaN, bounded, the loops evolve, the chord drifts, freeze holds). */
#define _POSIX_C_SOURCE 200809L                 /* fork and pipe (the FREEZE test) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <unistd.h>
#include <sys/wait.h>
#include "amb.h"
#include "dark_presets.h"

static int fails;
#define CHECK(c, ...)                                                                                              \
    do {                                                                                                           \
        if (!(c)) {                                                                                                \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                            \
            printf(__VA_ARGS__);                                                                                   \
            printf("\n");                                                                                          \
            fails++;                                                                                               \
        }                                                                                                          \
    } while (0)

static uint32_t acid_abs[512], hat_abs[512], acid_n;   /* the acid's note-ons (0x93) and the closed hat's, by block (the swing test) */
static uint32_t midi_count;
static uint32_t snare_n, snare_min = 999, pad_n;   /* snare note-ons (GM 38), the softest, and the pad's (0x90) */
static uint32_t bass_n, bass_full, kick_n, bass_lo = 999, bass_hi;   /* the bass line's note-ons (0x92), those above a ghost's velocity (50), the kicks counted, and the notes' range */
static uint32_t bass_pc[12];                    /* the bass line's note-ons by pitch class */
static uint8_t bass_seq[1024], bass_root[1024]; /* the bass line's note-ons in order, and the chord's root under each */
static uint32_t bass_at[1024];                  /* and the sixteenth each sounded in (en_bars, one on from its step) */
static uint32_t bass_seq_n;
static int cm_on_n, cm_off_n, cm_bal[128];      /* the pluck's note-ons and note-offs (channel 2), and each note's ons less offs */
static uint32_t acid_pitch_sum, acid_pitch_n;  /* the acid's (the lead's) note-ons, channel 4: their pitches summed, their count */
static uint32_t hat_t[512], hat_v[512], hat_n, blk_now, kick_last;   /* the closed hat's note-ons (GM 42): the block, the velocity, the blocks since the kick before (the step tricks' test) */
static uint32_t midi_hash, midi_hashing;       /* the MIDI out, hashed in order while midi_hashing (the FREEZE test: what plays after it) */
static uint32_t tonal_pc[4][12];                /* the pad's (channel 1), the pluck's (2) and the acid's (4) note-ons by pitch class (the shared notes test) */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0x91u) {
        cm_on_n++;
        cm_bal[d1 & 127u]++;
    }
    if (st == 0x81u) {
        cm_off_n++;
        cm_bal[d1 & 127u]--;
    }
    if (st == 0x99u && d1 == 38u) {
        snare_n++;
        if (d2 < snare_min)
            snare_min = d2;
    }
    if (st == 0x90u)
        pad_n++;
    if (st == 0x92u) {
        bass_n++;
        bass_full += d2 > 50u;
        bass_pc[d1 % 12u]++;
        if (bass_seq_n < 1024u) {
            bass_seq[bass_seq_n] = (uint8_t)d1;
            bass_at[bass_seq_n] = en_bars;
            bass_root[bass_seq_n++] = en_chord_root;
        }
        if (d1 < bass_lo)
            bass_lo = d1;
        if (d1 > bass_hi)
            bass_hi = d1;
    }
    if (st == 0x99u && d1 == 36u) {
        kick_last = blk_now;
        kick_n++;
    }
    if (st == 0x93u && acid_n < 512u)
        acid_abs[acid_n++] = blk_now;
    if (st == 0x93u) {
        acid_pitch_sum += d1;
        acid_pitch_n++;
    }
    if (st == 0x99u && d1 == 42u && hat_n < 512u) {
        hat_abs[hat_n] = blk_now;
        hat_t[hat_n] = blk_now - kick_last;
        hat_v[hat_n++] = d2;
    }
    if ((st == 0x90u || st == 0x91u || st == 0x93u) && d2 > 0u)
        tonal_pc[st & 3u][d1 % 12u]++;
    if (midi_hashing)
        midi_hash = (midi_hash ^ (st << 16 | d1 << 8 | d2)) * 16777619u;
    midi_count++;
}

static uint32_t pat(const char *s)
{
    uint32_t m = 0;
    int i;
    for (i = 0; s[i]; i++)
        if (s[i] == 'x')
            m |= 1u << i;
    return m;
}

static int popcount(uint32_t m)
{
    int c = 0;
    while (m) {
        c += (int)(m & 1u);
        m >>= 1;
    }
    return c;
}

static int32_t buf[2 * 256];
static float peak, sum2;
static int bad;
static int cmp_float(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}
static int cmp_int(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}
static void run(float secs)
{
    int blocks = (int)(secs * 44100.0f / 256.0f), b, j;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        for (j = 0; j < 512; j++) {
            float x = (float)buf[j] / 8388608.0f;
            if (x != x)
                bad++;
            if (fabsf(x) > peak)
                peak = fabsf(x);
            sum2 += x * x;
        }
    }
}
/* the ring's effects, from the engine (amb.c, EN_HOST): 0 the mode, 1 its mix, 2 its target, 3 where the slice starts (samples before now), 4 the
 * slice's length, 5 now (samples into the bar), 6 a sixteenth, 7 a brake or spin-back spent, 8 the brakes and spin-backs begun, 9 the place in
 * the repeat's interval */
float en_ring_probe(int what);
enum { RING_LIVE, RING_RPT, RING_REV, RING_STOP, RING_SCAT, RING_VAR, RING_SCR, RING_GRN, RING_RVS };
static float frames_peak;                       /* the loudest sample of the frames rendered by frames() */
static void frames(int n)                       /* n frames, in pieces of 16 (so the effects' control, every 128 frames, runs on time) */
{
    int j;
    while (n > 0) {
        const int k = n < 16 ? n : 16;
        en_render(buf, (uint32_t)k, 2048);
        for (j = 0; j < 2 * k; j++)
            frames_peak = fmaxf(frames_peak, fabsf((float)buf[j] / 8388608.0f));
        n -= k;
    }
}
static void until_step(int step, float frac)    /* on to the bar's sixteenth step, frac of the way into it */
{
    int guard = 0;
    while (guard++ < 40000 && !(en_drum_pos == step && en_ring_probe(5) >= ((float)step + frac) * en_ring_probe(6)))
        frames(16);
}
static void load_piece(int g, int i)            /* a style's piece, as the UI loads it */
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_genre(g);
    en_piece_g(g, i, pp, &pl);
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, pp[p]);
    en_pool(pl);
}
/* A hybrid: piece i of style g with one style group (PS_*) played by style h, then secs rendered after a second to settle. The style
 * group alone changes how the part behaves, not its sound: the sounds stay the piece's (render_wav.mjs --hybrid copies them too).
 * Measured: peak, sum2 and bad as run() keeps them, and the quietest 2 s window's loudest sample. */
static float hybrid_quiet;
static void hybrid(int g, int i, int group, int h, float secs)
{
    uint16_t pats[EN_NPAT][EN_NLANE];
    int p, l, w;
    en_init();
    load_piece(g, i);
    en_piece_pats_g(g, i, pats);
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            en_pats[p][l] = pats[p][l];
    en_part_style(group, h);
    en_play(1);
    run(1.0f);
    peak = sum2 = 0.0f;
    hybrid_quiet = 1.0f;
    for (w = 0; w < (int)(secs / 2.0f); w++) {
        const float loudest = peak;
        peak = 0.0f;
        run(2.0f);
        hybrid_quiet = fminf(hybrid_quiet, peak);
        peak = fmaxf(peak, loudest);
    }
}
static float grid_off(float t, float unit)      /* how far t is from the nearest line of a grid of unit samples */
{
    const float r = fmodf(t + 64.0f * unit, unit);
    return fminf(r, unit - r);
}

/* the output's low band: its mid through four one-poles at 50 Hz (SUB OUT's tests: the sub, the part the cut takes hardest) */
static float lo_a, lo_b, lo_c, lo_d;
static float lo_block(uint32_t n)                /* one block rendered: the low band's energy summed */
{
    float e = 0.0f;
    uint32_t j;
    en_render(buf, n, 2048);
    for (j = 0; j < n; j++) {
        const float mid = 0.5f * ((float)buf[2 * j] + (float)buf[2 * j + 1]) / 8388608.0f;
        lo_a += 0.0071f * (mid - lo_a);         /* (1 - e^(-2 pi 50 / 44100)) */
        lo_b += 0.0071f * (lo_a - lo_b);
        lo_c += 0.0071f * (lo_b - lo_c);
        lo_d += 0.0071f * (lo_c - lo_d);
        e += lo_d * lo_d;
    }
    return e;
}
static float lo_rms(float secs)
{
    const int blocks = (int)(secs * 44100.0f / 64.0f);
    float e = 0.0f;
    int b;
    for (b = 0; b < blocks; b++)
        e += lo_block(64);
    return sqrtf(e / ((float)blocks * 64.0f));
}
/* SUB OUT just let go: the low band from the release to the beat (wait), and over the 0.2 s from just after the beat (back); the blocks of 64
 * to the beat */
static void sub_release(float *wait, float *back, int *beat_blk)
{
    float e = 0.0f;
    int b = 0, k;
    while (en_drum_pos % 4u != 0u && b < 2000) {
        const float x = lo_block(64);
        if (en_drum_pos % 4u != 0u)             /* (the beat's own block is part cut, part back) */
            e += x;
        b++;
    }
    *beat_blk = b;
    *wait = sqrtf(e / ((float)(b > 1 ? b - 1 : 1) * 64.0f));
    lo_block(64);                               /* (the click guard and the limiter's look-ahead) */
    for (e = 0.0f, k = 0; k < 138; k++)
        e += lo_block(64);
    *back = sqrtf(e / (138.0f * 64.0f));
}

/* A part of the test in an engine fresh from power-on: this test again, in a process of its own, running that part alone. en_init and a
 * root leave some of what played before in the engine, so a check on a piece's own notes would otherwise hang on the tests before it.
 * The child's failures are its exit status. */
static void fresh(const char *part, int k)
{
    char arg[12];
    int status = 0;
    pid_t pid;
    snprintf(arg, sizeof arg, "%d", k);
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        execl("/proc/self/exe", "amb_test", part, arg, (char *)NULL);
        _exit(255);
    }
    if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) == 255) {
        printf("FAIL %s:%d: %s %s did not run\n", __FILE__, __LINE__, part, arg);
        fails++;
        return;
    }
    fails += WEXITSTATUS(status);
}

/* GHOST's piece k (the checks are told at the GHOST block in main), in a fresh engine */
static void ghost_piece(int k)
{
    int16_t par[P_NPARAMS];
    uint16_t pool, pats[EN_NPAT][EN_NLANE];
    uint32_t semis = 0, moves = 0, roots = 0, slides = 0, j;
    int streak = 0;
    int step_dir = 0;
    int p, l;
    en_init();
    en_root(1u);
    en_genre(DK_GHOST);
    en_piece_g(DK_GHOST, k, par, &pool);
    en_piece_pats_g(DK_GHOST, k, pats);
    if (!par[P_BL_MODE])
        return;                         /* the drone piece */
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, par[p]);
    en_pool(pool);
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            en_pats[p][l] = pats[p][l];
    en_play(1);
    run(2.0f);
    bass_seq_n = 0;
    run(60.0f);
    for (j = 1; j < bass_seq_n; j++) {
        const int d = (int)bass_seq[j] - (int)bass_seq[j - 1];
        roots += bass_root[j] != bass_root[j - 1];
        if (d)
            moves++;
        semis += d == 1 || d == -1;
        streak = (d == 1 || d == -1) && d == step_dir ? streak + 1 : (d == 1 || d == -1) ? 1 : 0;
        step_dir = d;
        slides += streak == 3;
    }
    printf("GHOST G%02d: %u root changes in 60 s, semitone steps %.0f %%, %u slides\n", k + 1, roots,
           (double)(moves ? 100.0f * (float)semis / (float)moves : 0.0f), slides);
    CHECK(par[P_DRIFT] > 30 || roots >= 6, "GHOST G%02d: the roots change %u times in 60 s (6 at least)", k + 1, roots);
    CHECK(semis * 10u >= moves && moves > 0u, "GHOST G%02d: %u semitone steps in %u moves (a tenth at least)", k + 1, semis, moves);
    CHECK(slides == 0u, "GHOST G%02d: the bass slides four notes a semitone apart %u times", k + 1, slides);
    {   /* the line's density moves: bars of one note and bars of four or more, and four bar figures at least */
        uint16_t bm[64] = {0};
        const uint32_t first = (bass_at[0] - 1u) / 16u;
        uint32_t nbar = 0, sparse = 0, busy = 0, kinds = 0, b;
        for (j = 0; j < bass_seq_n; j++) {
            b = (bass_at[j] - 1u) / 16u - first;
            if (b < 64u) {
                bm[b] |= (uint16_t)(1u << ((bass_at[j] - 1u) % 16u));
                nbar = b + 1u > nbar ? b + 1u : nbar;
            }
        }
        for (b = 1; b + 1u < nbar; b++) {   /* (the first and the last bar may be cut) */
            const int c = popcount(bm[b]);
            uint32_t q, seen = 0;
            sparse += c == 1;
            busy += c >= 4;
            for (q = 1; q < b && !seen; q++)
                seen = bm[q] == bm[b];
            kinds += !seen;
        }
        printf("GHOST G%02d: %u bars, %u of one note, %u of four or more, %u figures\n", k + 1, nbar, sparse, busy, kinds);
        CHECK(sparse > 0u && busy > 0u, "GHOST G%02d: %u bars of one note, %u of four or more (one of each at least)", k + 1,
              sparse, busy);
        CHECK(kinds >= 4u, "GHOST G%02d: %u bar figures (4 at least)", k + 1, kinds);
    }
}

/* the microtonal scales: each note within a cent of its ratio or its cents over the root, in any octave and on any root
 * (a root walk moves the tuning with it); a twelve-tone mode as before. In a fresh engine */
static void scales_tuned(void)
{
    static const struct { int mode; float cents[7]; } SC[] = {
        {MODE_JUST_MAJ, {0, 203.91f, 386.31f, 498.04f, 701.96f, 884.36f, 1088.27f}},    /* 1 9/8 5/4 4/3 3/2 5/3 15/8 */
        {MODE_JUST_MIN, {0, 203.91f, 315.64f, 498.04f, 701.96f, 813.69f, 1017.60f}},    /* 1 9/8 6/5 4/3 3/2 8/5 9/5 */
        {MODE_SEPTIMAL, {0, 231.17f, 266.87f, 498.04f, 701.96f, 764.92f, 968.83f}},     /* 1 8/7 7/6 4/3 3/2 14/9 7/4 */
        {MODE_RAST, {0, 200, 350, 500, 700, 900, 1050}},
        {MODE_BAYATI, {0, 150, 300, 500, 700, 800, 1000}},
        {MODE_SLENDRO, {0, 240, 480, 720, 960, 960, 960}},
        {MODE_PELOG, {0, 120, 270, 540, 670, 785, 950}}};
    int s, root, oct, d, st[12];
    float worst = 0.0f;
    en_init();
    en_set(P_TUNE, 13);                         /* (Tune moves every note alike) */
    CHECK(EN_NMODES - MODE_JUST_MAJ == (int)(sizeof SC / sizeof SC[0]), "a test row for every microtonal scale");
    for (s = 0; s < (int)(sizeof SC / sizeof SC[0]); s++)
        for (root = 0; root < 12; root += 5) {
            const int ns = en_scale(EN_MODE_POOL[SC[s].mode], st);
            en_set(P_MODE, SC[s].mode);
            en_set(P_ROOT, root);
            run(0.01f);
            for (oct = 2; oct <= 6; oct += 2)
                for (d = 0; d < ns; d++) {
                    const float base = (float)(12 * oct + root), n = base + (float)st[d],
                                c = 1200.0f * log2f(en_note_hz(n) / en_note_hz(base)), err = fabsf(c - SC[s].cents[d]);
                    CHECK(err < 1.0f, "%s on %s, octave %d, degree %d: %.2f cents, wants %.2f", EN_MODE_NAME[SC[s].mode],
                          EN_NOTE_NAME[root], oct, d + 1, (double)c, (double)SC[s].cents[d]);
                    worst = err > worst ? err : worst;
                }
        }
    printf("microtonal scales: every note within %.3f cents of its ratio\n", (double)worst);
    en_set(P_MODE, MODE_DORIAN);
    run(0.01f);
    for (d = 0; d < 128; d++)
        CHECK(fabsf(1200.0f * log2f(en_note_hz((float)d) / en_note_hz(69.0f)) - 100.0f * (float)(d - 69)) < 0.05f,
              "Dorian note %d: %f Hz", d, (double)en_note_hz((float)d));
    for (d = 0; d < P_NPARAMS; d++)             /* every setting at its extremes, the last scale with them: still bounded */
        en_set(d, en_param_info(d)->hi);
    en_set(P_MIDI, 1);
    en_play(1);
    peak = 0.0f;
    run(30.0f);
    CHECK(!bad && peak < 1.0f, "all at max, %s: peak %f", EN_MODE_NAME[EN_NMODES - 1], (double)peak);
}

/* THE SIGNALS (voices/signals.inc): each voice's event alone, measured as the voices' targets have it, then every signal on in a
 * piece. A shot's figures: its peak, where the mono sum falls 20 dB under it for good, its brightness (the spectrum's centroid). */
#define SG_N 88200
static float sg_l[SG_N], sg_r[SG_N];
static double sg_mono(int j) { return (double)sg_l[j] + (double)sg_r[j]; }
static double sg_peak(int from, int to, int *at)
{
    double pk = 0.0;
    for (int j = from; j < to; j++)
        if (fabs(sg_mono(j)) > pk) {
            pk = fabs(sg_mono(j));
            if (at)
                *at = j;
        }
    return pk;
}
static int sg_len20(void)                        /* samples to the last one over a tenth of the peak */
{
    const double pk = sg_peak(0, SG_N, 0);
    int last = 0;
    for (int j = 0; j < SG_N; j++)
        if (fabs(sg_mono(j)) > 0.1 * pk)
            last = j;
    return last + 1;
}
static double sg_centroid(int from, int n)        /* Hz, the power spectrum's centroid of the mono sum over n samples (a plain DFT) */
{
    double num = 0.0, den = 0.0;
    for (int k = 1; k < n / 2; k++) {
        double re = 0.0, im = 0.0;
        for (int j = 0; j < n; j++) {
            const double x = sg_mono(from + j), w = 6.283185307 * k * j / n;
            re += x * cos(w);
            im -= x * sin(w);
        }
        num += (re * re + im * im) * k;
        den += re * re + im * im;
    }
    return den > 0.0 ? num / den * 44100.0 / n : 0.0;
}
static double sg_share(int from, int n, double hz)   /* the share of the mono sum's power over hz, n samples (a plain DFT) */
{
    double over = 0.0, all = 0.0;
    for (int k = 1; k < n / 2; k++) {
        double re = 0.0, im = 0.0;
        for (int j = 0; j < n; j++) {
            const double x = sg_mono(from + j), w = 6.283185307 * k * j / n;
            re += x * cos(w);
            im -= x * sin(w);
        }
        all += re * re + im * im;
        over += k * 44100.0 / n > hz ? re * re + im * im : 0.0;
    }
    return all > 0.0 ? over / all : 0.0;
}
static double sg_hz(int from, int to)            /* Hz from the upward zero crossings of the mono sum */
{
    int first = -1, last = -1, n = 0;
    for (int j = from + 1; j < to; j++)
        if (sg_mono(j - 1) < 0.0 && sg_mono(j) >= 0.0) {
            if (first < 0)
                first = j;
            last = j;
            n++;
        }
    return n > 1 ? (n - 1) * 44100.0 / (last - first) : 0.0;
}
static double sg_place(void)                      /* the shot's place: -1 hard left .. 1 hard right, from the two sides' peaks */
{
    double pl = 0.0, pr = 0.0;
    for (int j = 0; j < SG_N; j++) {
        pl = fmax(pl, fabs((double)sg_l[j]));
        pr = fmax(pr, fabs((double)sg_r[j]));
    }
    return pl >= pr ? pl > 0.0 ? pr / pl - 1.0 : 0.0 : 1.0 - pl / pr;
}
/* TRACE's piece i with its patterns, from the top for some bars: the signals' events by kind into d, and the data events cut short */
static uint32_t trace_run(int i, uint32_t nbars, uint32_t *d)
{
    uint16_t pats[EN_NPAT][EN_NLANE];
    uint32_t h0[EN_SIG_N], cuts = en_sig_cuts;
    int p, l, k, guard = 0;
    en_init();
    en_root(0x7EACEu);                          /* (every random stream from the same root each run) */
    load_piece(DK_TRACE, i);
    en_piece_pats_g(DK_TRACE, i, pats);
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            en_pats[p][l] = pats[p][l];
    for (k = 0; k < EN_SIG_N; k++)
        h0[k] = en_sig_hits[k];
    en_play(1);
    run(0.05f);                                 /* (the command, and the grid from the top) */
    while (en_bars < nbars * 16u && guard++ < 20000)
        run(0.05f);
    en_play(0);
    run(1.0f);
    for (k = 0; k < EN_SIG_N; k++)
        d[k] = en_sig_hits[k] - h0[k];
    return en_sig_cuts - cuts;
}

static void test_signals(void)
{
    int at = 0, k, len;
    double c, f, f2;
    en_init();
    load_piece(DK_GHOST, 0);
    en_play(1);                                  /* (the high line plays while the transport does) */
    run(0.1f);

    CHECK(en_sig_shot(EN_SIG_CLICK, sg_l, sg_r, SG_N), "signals: no click");
    len = sg_len20();
    c = sg_centroid(0, 512);
    printf("signals: click %.2f ms to -20 dB, centroid %.0f Hz, peak %.3f\n", len / 44.1, c, sg_peak(0, SG_N, 0));
    CHECK(len < 44 && c > 2500.0 && c < 7600.0, "signals: a click %.2f ms to -20 dB (under 1 wanted), centroid %.0f Hz (2.7-7 kHz)",
          len / 44.1, c);

    en_sig_shot(EN_SIG_HAT, sg_l, sg_r, SG_N);
    len = sg_len20();
    c = sg_centroid(0, 512);
    printf("signals: hat %.1f ms to -20 dB, centroid %.0f Hz\n", len / 44.1, c);
    CHECK(len < 0.012 * 44100.0 && c > 7000.0, "signals: a hat %.1f ms to -20 dB (under 12), centroid %.0f Hz (over 7 kHz)", len / 44.1, c);
    f = sg_place();
    en_sig_shot(EN_SIG_HAT, sg_l, sg_r, SG_N);
    f2 = sg_place();
    CHECK(fabs(f + f2) < 0.01 && fabs(fabs(f) - 1.0) < 0.01, "signals: the hats at %.2f then %.2f (hard left and right in turn)", f, f2);

    {   /* the bursts' places: only the five */
        int seen[5] = {0, 0, 0, 0, 0}, off = 0, kinds = 0;
        double cmin = 1e9, cmax = 0.0;
        for (k = 0; k < 60; k++) {
            int q;
            en_sig_shot(EN_SIG_BURST, sg_l, sg_r, SG_N);
            f = sg_place();
            q = (int)lrint((f + 1.0) * 2.0);
            if (q < 0 || q > 4 || fabs(f - (q * 0.5 - 1.0)) > 0.02)
                off++;
            else
                seen[q]++;
            c = sg_centroid(0, 1024);
            cmin = fmin(cmin, c);
            cmax = fmax(cmax, c);
        }
        for (k = 0; k < 5; k++)
            kinds += seen[k] > 0;
        printf("signals: bursts at the five places %d %d %d %d %d, %d off them; centroids %.0f-%.0f Hz\n", seen[0], seen[1], seen[2], seen[3],
               seen[4], off, cmin, cmax);
        CHECK(off == 0 && kinds == 5, "signals: bursts off the five places %d times, %d places of five seen", off, kinds);
        CHECK(cmin > 450.0 && cmax < 5000.0, "signals: bursts' centroids %.0f-%.0f Hz (0.6-4 kHz wanted)", cmin, cmax);
    }

    en_sig_shot(EN_SIG_KICK, sg_l, sg_r, SG_N);
    sg_peak(0, SG_N, &at);
    len = sg_len20();
    f = sg_hz((int)(0.08f * 44100.0f), (int)(0.2f * 44100.0f));
    printf("signals: kick peak at %.1f ms, %.0f ms to -20 dB, at %.1f Hz\n", at / 44.1, len / 44.1, f);
    CHECK(at < 0.02 * 44100.0 && len < 0.15 * 44100.0 && f > 35.0 && f < 75.0, "signals: a kick peaking at %d, %d samples long, %.1f Hz", at, len, f);
    c = sg_share(0, 128, 2000.0);
    printf("signals: kick's first 3 ms: %.1f %% of the power over 2 kHz\n", 100.0 * c);
    CHECK(c > 0.02, "signals: the kick's attack %.1f %% over 2 kHz (its click wanted)", 100.0 * c);

    en_sig_shot(EN_SIG_PULSE, sg_l, sg_r, SG_N);
    f = sg_hz((int)(0.02f * 44100.0f), (int)(0.1f * 44100.0f));
    f2 = sg_hz((int)(0.2f * 44100.0f), (int)(0.3f * 44100.0f));
    printf("signals: pulse at %.2f Hz then %.2f Hz\n", f, f2);
    CHECK(f > 35.0 && f < 75.0 && fabs(f / f2 - 1.0) < 0.02, "signals: the pulse at %.2f Hz then %.2f Hz (steady near 50 wanted)", f, f2);

    {   /* bleeps: a click above every one, never a sine alone */
        int clicked = 0, flips = 0;
        for (k = 0; k < 30; k++) {
            en_sig_shot(EN_SIG_BLEEP, sg_l, sg_r, SG_N);
            len = sg_len20();
            c = sg_centroid(0, 64);
            f = sg_hz(len / 8, len * 3 / 8);
            f2 = sg_hz(len * 5 / 8, len * 7 / 8);
            clicked += c > 2600.0;
            flips += f2 > f * 1.3;
            CHECK(len > 0.025f * 44100.0f && len < 0.16f * 44100.0f, "signals: a bleep %.0f ms long (30-150 wanted)", len / 44.1);
        }
        printf("signals: bleeps: %d of 30 with their click, %d jumping a fifth\n", clicked, flips);
        CHECK(clicked == 30 && flips > 0 && flips < 20, "signals: %d of 30 bleeps with a click, %d jumped", clicked, flips);
    }

    en_sig_shot(EN_SIG_LINE, sg_l, sg_r, SG_N);
    {
        int16_t pp[P_NPARAMS];
        uint16_t pl;
        en_piece_g(DK_GHOST, 0, pp, &pl);
        const int seg = (int)(0.25 * 60.0 / pp[P_TEMPO] * 2.0 * 44100.0);   /* two sixteenths */
        double lo = 1e9, hi = -1e9;
        f = sg_hz(0, SG_N);
        for (k = 0; k < 8 && (k + 1) * seg <= SG_N; k++) {
            double s2 = 0.0;
            for (int j = k * seg + seg / 2; j < (k + 1) * seg; j++)
                s2 += (double)sg_l[j] * (double)sg_l[j];
            const double db = 10.0 * log10(s2 / (seg / 2) + 1e-20);
            lo = fmin(lo, db);
            hi = fmax(hi, db);
        }
        printf("signals: high line at %.0f Hz, its segments %.1f to %.1f dB\n", f, lo, hi);
        CHECK(f > 10300.0 && f < 10950.0 && hi - lo > 12.0 && hi - lo < 29.0, "signals: the high line at %.0f Hz, segments %.1f dB apart", f, hi - lo);
    }

    {   /* the data kit: each sounds, inside the band of its tones */
        static const char *const NAME[4] = {"fsk", "morse", "data", "dial"};
        for (k = 0; k < 4; k++) {
            int zeros = 0;
            en_sig_shot(EN_SIG_FSK + k, sg_l, sg_r, SG_N);
            len = sg_len20();
            c = sg_centroid(len / 4, 2048);
            for (int j = len / 8; j < len * 7 / 8; j++)
                zeros += sg_l[j] == 0.0f && sg_r[j] == 0.0f;
            printf("signals: %s %.0f ms, centroid %.0f Hz, peak %.3f, %d silent samples inside\n", NAME[k], len / 44.1, c,
                   sg_peak(0, SG_N, 0), zeros);
            CHECK(len > 0.02 * 44100.0 && sg_peak(0, SG_N, 0) < 2.0, "signals: %s %d samples, peak %.3f", NAME[k], len, sg_peak(0, SG_N, 0));
            if (k == 0)
                CHECK(c > 700.0 && c < 3500.0, "signals: fsk's centroid %.0f Hz", c);
            if (k == 3)
                CHECK(c > 600.0 && c < 2000.0, "signals: the dial's centroid %.0f Hz", c);
        }
    }

    {   /* every signal on in a piece: the clicks, the kick and the line play, the kit's lanes stay silent, nothing runs away */
        static const dk_sig_t ON = {.width = 60, .kick = 1, .pulse = 30, .hats = 1, .clk_lo = 2700, .clk_hi = 7000, .ratchet = 0x4444, .snare = 1,
                                    .bst_lo = 600, .bst_hi = 4000, .perc = 1, .w_fsk = 1, .w_morse = 1, .w_data = 1, .w_dial = 1, .lead = 1,
                                    .bl_high = 30, .bl_flip = 20, .line = 1};
        uint32_t h0[EN_SIG_N], chokes = en_ohat_chokes;
        for (k = 0; k < EN_SIG_N; k++)
            h0[k] = en_sig_hits[k];
        en_sig_test = &ON;
        en_init();
        load_piece(DK_MINIMAL, 0);
        en_set(P_PULSE, 100);
        en_play(1);
        peak = sum2 = 0.0f;
        bad = 0;
        run(30.0f);
        en_play(0);
        run(1.0f);
        en_sig_test = 0;
        printf("signals in MINIMAL M01: clicks %u, hats %u, bursts %u, kicks %u, pulses %u, bleeps %u, lines %u, fsk %u, morse %u, data %u, "
               "dial %u; peak %.3f\n", en_sig_hits[0] - h0[0], en_sig_hits[1] - h0[1], en_sig_hits[2] - h0[2], en_sig_hits[3] - h0[3],
               en_sig_hits[4] - h0[4], en_sig_hits[5] - h0[5], en_sig_hits[6] - h0[6], en_sig_hits[7] - h0[7], en_sig_hits[8] - h0[8],
               en_sig_hits[9] - h0[9], en_sig_hits[10] - h0[10], (double)peak);
        CHECK(en_sig_hits[EN_SIG_CLICK] > h0[EN_SIG_CLICK] && en_sig_hits[EN_SIG_KICK] > h0[EN_SIG_KICK] && en_sig_hits[EN_SIG_LINE] > h0[EN_SIG_LINE],
              "signals: no clicks, kicks or high line in 30 s");
        CHECK(!bad && peak < 1.0f && en_ohat_chokes == chokes, "signals: %d NaN, peak %.3f, the kit's hats choked %u times", bad, (double)peak,
              en_ohat_chokes - chokes);
    }

    {   /* TRACE's pieces by the sparse plans: a few data events in 16 bars, the piece's own kind (its perc kit) leading, one at a time;
         * each plan the same whichever way it is asked for, and the same in each bar of a 4-bar block */
        static const char *const KIND[4] = {"fsk", "morse", "data", "dial"};
        static uint8_t fw[64][16];              /* each step's plans: the data kit's kind, the click, the burst, the kick's kind */
        const uint32_t NB = 64;
        for (int i = 0; i < 10; i++) {
            int16_t pp[P_NPARAMS];
            uint16_t pl;
            uint32_t d[EN_SIG_N], n = 0, cuts, per[4] = {0, 0, 0, 0}, back = 1, alike = 1, moved = 0;
            int own, b, s, kmin = 16, kmax = 0;
            en_piece_g(DK_TRACE, i, pp, &pl);
            own = pp[P_KIT_PERC] & 3;
            cuts = trace_run(i, NB, d);
            for (k = 0; k < 4; k++)
                n += d[EN_SIG_FSK + k];
            for (b = 0; b < 64; b++) {
                for (s = 0; s < 16; s++)
                    fw[b][s] = (uint8_t)(en_sig_plan(5, (uint32_t)b, s, 0) | en_sig_plan(3, (uint32_t)b, s, 0) << 3 |
                                         en_sig_plan(1, (uint32_t)b, s, 0) << 4 | en_sig_plan(0, (uint32_t)b, s, 0) << 5);
                en_sig_plan(3, (uint32_t)b, 0, 0);
                kmin = en_sig_click_k() < kmin ? en_sig_click_k() : kmin;
                kmax = en_sig_click_k() > kmax ? en_sig_click_k() : kmax;
            }
            for (b = 63; b >= 0; b--)
                for (s = 15; s >= 0; s--) {
                    back &= fw[b][s] == (uint8_t)(en_sig_plan(5, (uint32_t)b, s, 0) | en_sig_plan(3, (uint32_t)b, s, 0) << 3 |
                                                  en_sig_plan(1, (uint32_t)b, s, 0) << 4 | en_sig_plan(0, (uint32_t)b, s, 0) << 5);
                    per[b >> 4] += (fw[b][s] & 7u) != 0u;
                    alike &= (fw[b][s] & 0xF8u) == (fw[b & ~3][s] & 0xF8u);
                    moved += (b & 3) == 0 && b && (fw[b][s] & 0xF8u) != (fw[b - 1][s] & 0xF8u);
                }
            printf("signals in TRACE T%02d, %u bars: data %.1f a 16 bars (fsk %u, morse %u, data %u, dial %u; its own %s), a bar: clicks %.1f, "
                   "bursts %.1f, kicks %.1f, pulses %.1f; %u cut short; planned data by epoch %u %u %u %u, %.1f steps change at a block line, "
                   "the clicks' k %d-%d of 16\n", i + 1, NB, 16.0 * n / NB, d[EN_SIG_FSK], d[EN_SIG_MORSE], d[EN_SIG_DATA], d[EN_SIG_DIAL], KIND[own],
                   (double)d[EN_SIG_CLICK] / NB, (double)d[EN_SIG_BURST] / NB, (double)d[EN_SIG_KICK] / NB, (double)d[EN_SIG_PULSE] / NB, cuts,
                   per[0], per[1], per[2], per[3], moved / 15.0, kmin, kmax);
            CHECK(n >= 2 && n * 16u <= 8u * NB, "signals: TRACE T%02d plays %.1f data events a 16 bars", i + 1, 16.0 * n / NB);
            CHECK(d[EN_SIG_FSK + own] * 2u >= n, "signals: TRACE T%02d's own kind (%s) plays %u of %u data events", i + 1, KIND[own], d[EN_SIG_FSK + own], n);
            CHECK(cuts == 0, "signals: TRACE T%02d cut %u data events short", i + 1, cuts);
            CHECK(per[0] <= 8u && per[1] <= 8u && per[2] <= 8u && per[3] <= 8u, "signals: TRACE T%02d plans %u %u %u %u data events by epoch",
                  i + 1, per[0], per[1], per[2], per[3]);
            CHECK(back, "signals: TRACE T%02d's plans differ asked for backwards", i + 1);
            CHECK(alike && moved > 0u, "signals: TRACE T%02d's slot plans alike within a block %u, steps changed at block lines %u", i + 1, alike, moved);
        }
    }
}

int main(int argc, char **argv)
{
    int pcs[4], n, i;
    char name[16];

    if (argc == 3 && !strcmp(argv[1], "ghost")) {   /* a part alone (fresh) */
        ghost_piece(atoi(argv[2]));
        return fails < 254 ? fails : 254;
    }
    if (argc == 3 && !strcmp(argv[1], "tuning")) {
        scales_tuned();
        return fails < 254 ? fails : 254;
    }
    if (argc == 2 && !strcmp(argv[1], "signals")) {   /* the signals alone */
        test_signals();
        return fails < 254 ? fails : 254;
    }

    /* Euclid: the classic patterns */
    {   /* the stored form keeps a setting in a byte, its value less its lowest: every setting's range must fit (project.c pack_slot) */
        int k;
        for (k = 0; k < P_NPARAMS; k++)
            CHECK(en_param_info(k)->hi - en_param_info(k)->lo <= 255, "param %d range %d..%d does not fit a byte", k, en_param_info(k)->lo, en_param_info(k)->hi);
    }
    {   /* the STYLE knob's order: every style once, ROOTS first, and it wraps */
        int seen[EN_NGENRE] = {0}, p;
        for (p = 0; p < EN_NGENRE; p++) {
            const int g = en_style_at(p);
            CHECK(g >= 0 && g < EN_NGENRE && en_style_pos(g) == p, "style order: place %d holds %d", p, g);
            if (g >= 0 && g < EN_NGENRE)
                seen[g]++;
        }
        for (p = 0; p < EN_NGENRE; p++)
            CHECK(seen[p] == 1, "style order: style %d (%s) appears %d times", p, en_genre_name(p), seen[p]);
        CHECK(en_style_at(EN_NGENRE) == en_style_at(0) && en_style_at(-1) == en_style_at(EN_NGENRE - 1), "style order wraps");
        CHECK(!strcmp(en_genre_name(en_style_at(0)), "ROOTS"), "style order starts at ROOTS");
    }
    CHECK(en_euclid(3, 8, 0) == pat("x..x..x."), "E(3,8) %x", en_euclid(3, 8, 0));
    CHECK(en_euclid(5, 8, 0) == pat("x.xx.xx."), "E(5,8) %x", en_euclid(5, 8, 0));
    CHECK(en_euclid(4, 16, 0) == pat("x...x...x...x..."), "E(4,16)");
    CHECK(en_euclid(0, 16, 0) == 0, "E(0,16)");
    CHECK(en_euclid(7, 7, 0) == 0x7Fu, "E(7,7)");
    for (i = 0; i <= 12; i++)
        CHECK(popcount(en_euclid(i, 12, 5)) == i, "E(%d,12) has %d hits", i, popcount(en_euclid(i, 12, 5)));
    CHECK(en_euclid(1, 7, 3) == 1u << 3, "rotation");

    /* scales and chords */
    {
        int st[12];
        CHECK(en_scale(EN_MODE_POOL[MODE_DORIAN], st) == 7 && st[2] == 3 && st[6] == 10, "Dorian steps");
        CHECK(en_scale(EN_MODE_POOL[MODE_PENT_MIN], st) == 5, "pentatonic minor has 5");
        CHECK(en_scale(0, st) == 1, "the root is always in");
    }
    n = en_chord_tones(EN_MODE_POOL[MODE_IONIAN], 0, 0, pcs);
    CHECK(n == 4 && pcs[0] == 0 && pcs[1] == 4 && pcs[2] == 7 && pcs[3] == 11, "C Ionian I = Cmaj7");
    CHECK(!strcmp(en_chord_name(pcs, n, name), "CM7"), "name %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_DORIAN], 2, 0, pcs);
    CHECK(!strcmp(en_chord_name(pcs, n, name), "Dm7"), "D Dorian i: %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_DORIAN], 2, 3, pcs);
    CHECK(!strcmp(en_chord_name(pcs, n, name), "G7"), "D Dorian IV: %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_PENT_MAJ], 0, 0, pcs);
    CHECK(n == 3, "pentatonic chords have three tones (%d)", n);
    n = en_chord_tones(1u | 1u << 4 | 1u << 7 | 1u << 9, 0, 0, pcs);   /* four notes: no doubled tones */
    CHECK(n == 3 && pcs[0] != pcs[1] && pcs[1] != pcs[2] && pcs[0] != pcs[2], "4-note pool: distinct");
    n = en_chord_tones(1u | 1u << 4 | 1u << 7, 0, 1, pcs);
    CHECK(n == 3, "3-note pool: all three (%d)", n);
    {   /* the kinds of chord (P_CHORD), in A Aeolian on i and iv, and on the pentatonic */
        static const struct { int kind, deg; const char *name; } K[] = {
            {EN_CH_AUTO, 0, "Am7"}, {EN_CH_TRIAD, 0, "Am"}, {EN_CH_7TH, 3, "Dm7"}, {EN_CH_9TH, 0, "Am9"},
            {EN_CH_9TH, 3, "Dm9"}, {EN_CH_9TH, 2, "CM9"}, {EN_CH_SUS, 0, "A7sus4"}, {EN_CH_DUB, 0, "Am9"},
            {EN_CH_DUB, 2, "Cm9"}, {EN_CH_4THS, 0, "Am11"}, {EN_CH_SUS2, 0, "Asus2"}, {EN_CH_SUS2, 3, "Dsus2"}, {EN_CH_5THS, 0, "A5"}};
        int k;
        for (k = 0; k < (int)(sizeof K / sizeof K[0]); k++) {
            n = en_chord_kind(EN_MODE_POOL[MODE_AEOLIAN], 9, K[k].deg, K[k].kind, pcs);
            CHECK(n == (K[k].kind == EN_CH_5THS ? 2 : K[k].kind == EN_CH_TRIAD || K[k].kind == EN_CH_SUS2 ? 3 : 4) && !strcmp(en_chord_name(pcs, n, name), K[k].name),
                  "chord kind %d on %d: %s, not %s", K[k].kind, K[k].deg, name, K[k].name);
        }
        for (k = 0; k < EN_NCHORD; k++) {       /* on a pentatonic: still distinct tones */
            int a, b, ok = 1;
            n = en_chord_kind(EN_MODE_POOL[MODE_PENT_MIN], 9, 1, k, pcs);
            for (a = 0; a < n; a++)
                for (b = a + 1; b < n; b++)
                    ok &= pcs[a] != pcs[b];
            CHECK(ok && n >= (k == EN_CH_5THS ? 2 : 3), "pentatonic, kind %d: %d tones, distinct %d", k, n, ok);
        }
    }

    /* voice leading: small moves, in range, no unisons */
    {
        int from[4] = {50, 57, 62, 66}, to[4], cm7[4] = {0, 4, 7, 11}, f7[4] = {5, 9, 0, 4}, tot = 0;
        en_voice_lead(from, cm7, 4, to, 48, 77);
        for (i = 0; i < 4; i++) {
            CHECK(to[i] >= 48 && to[i] <= 77, "range %d", to[i]);
            tot += abs(to[i] - from[i]);
        }
        CHECK(tot <= 8, "Cmaj7 from D-ish: moved %d", tot);
        memcpy(from, to, sizeof from);
        en_voice_lead(from, f7, 4, to, 48, 77);
        tot = 0;
        for (i = 0; i < 4; i++)
            tot += abs(to[i] - from[i]);
        CHECK(tot <= 6, "CM7 -> FM7 moved %d", tot);
        CHECK(to[0] != to[1] && to[1] != to[2] && to[2] != to[3] && to[0] != to[3], "no unisons");
    }
    {   /* the open chords: Fifths sings the root and the fifth twice each, Sus2 the root twice, four notes apart in the pad's range */
        int from[4] = {50, 57, 62, 66}, to[4], a5[2] = {9, 4}, s2[3] = {9, 4, 11}, cnt[12], a, b, ok = 1;
        en_voice_lead(from, a5, 2, to, 48, 77);
        memset(cnt, 0, sizeof cnt);
        for (a = 0; a < 4; a++) {
            cnt[to[a] % 12]++;
            for (b = a + 1; b < 4; b++)
                ok &= to[a] != to[b];
        }
        CHECK(ok && cnt[9] == 2 && cnt[4] == 2, "A5 voiced %d %d %d %d", to[0], to[1], to[2], to[3]);
        en_voice_lead(from, s2, 3, to, 48, 77);
        memset(cnt, 0, sizeof cnt);
        for (a = 0; a < 4; a++)
            cnt[to[a] % 12]++;
        CHECK(cnt[9] == 2 && cnt[4] == 1 && cnt[11] == 1, "Asus2 voiced %d %d %d %d", to[0], to[1], to[2], to[3]);
    }

    /* texts */
    {
        char t[16];
        en_genre(DK_MINIMAL);                    /* sixteen bars a chord: Drift 0 a quarter of that, Drift 100 four times */
        en_param_text(P_DRIFT, 0, t);
        CHECK(!strcmp(t, "4 bars"), "drift 0 in MINIMAL: %s", t);
        en_param_text(P_DRIFT, 100, t);
        CHECK(!strcmp(t, "64 bars"), "drift 100 in MINIMAL: %s", t);
        en_genre(DK_FOOTWORK);                   /* two bars a chord: Drift 0 never goes under one */
        en_param_text(P_DRIFT, 0, t);
        CHECK(!strcmp(t, "1 bar"), "drift 0 in FOOTWORK: %s", t);
        en_genre(0);
        en_param_text(P_ETIME, 3, t);
        CHECK(!strcmp(t, "1/4."), "etime: %s", t);
        en_param_text(P_AC_OCT, 1, t);
        CHECK(!strcmp(t, "+1"), "acid oct: %s", t);
        en_param_text(P_PATTERN, 0, t);
        CHECK(!strcmp(t, "1"), "pattern: %s", t);
        en_param_text(P_NZ_COLOR, 1, t);
        CHECK(!strcmp(t, "Clean"), "vinyl wear: %s", t);
        en_param_text(P_DL_RATE, 6, t);
        CHECK(!strcmp(t, "16 bars"), "lfo rate: %s", t);
        en_param_text(P_PE_ATK, 0, t);
        CHECK(!strcmp(t, "0.05s"), "pad attack: %s", t);
    }

    /* the render: silent at rest, sound when growing, never NaN, bounded */
    en_init();
    run(1.0f);
    CHECK(peak == 0.0f, "silent before play (%f)", (double)peak);
    en_play(1);
    peak = sum2 = 0.0f;
    run(20.0f);
    CHECK(!bad, "NaN in the output");
    CHECK(peak > 0.05f && peak < 0.99f, "peak %f", (double)peak);
    printf("  20 s playing: peak %.3f, rms %.4f, bars %u\n", (double)peak,
           (double)sqrtf(sum2 / (20.0f * 44100.0f * 2.0f)), en_bars / 16u);
    CHECK(en_bars / 16u >= 5u, "the grid ran (%u sixteenths)", en_bars);
    CHECK(en_pad_level > 0.5f, "the pad swelled (%f)", (double)en_pad_level);

    /* the chord drifts: with Drift at its shortest, a few changes in two minutes */
    {
        int changes = 0, last = en_chord_root * 16 + en_chord[0] % 16, k;
        en_set(P_DRIFT, 0);
        for (k = 0; k < 120; k++) {
            int now;
            run(1.0f);
            now = en_chord_root * 16 + en_chord[0] % 16;
            changes += now != last;
            last = now;
        }
        CHECK(changes >= 3, "chord changes in 2 min at Drift 0: %d", changes);
        printf("  chord changes in 2 min: %d\n", changes);
    }

    /* a chord change is heard: within 2 s no sounding voice sings a note outside the new chord */
    {
        int k, i, bad_s = 0, changes = 0, last = -1;
        en_set(P_DRIFT, 0);
        for (k = 0; k < 90 * 4; k++) {
            int sig = en_chord[0] | en_chord[1] << 7 | en_chord[2] << 14 | en_chord[3] << 21;
            static int since = -1;
            run(0.25f);
            if (sig != last) {
                if (last >= 0) {
                    changes++;
                    since = 0;
                }
                last = sig;
            } else if (since >= 0 && ++since == 8) {   /* 2 s after a change */
                uint32_t pcs = 0;
                for (i = 0; i < EN_NPAD; i++)
                    pcs |= 1u << (en_chord[i] % 12);
                for (i = 0; i < EN_NPAD; i++)
                    if (en_pad_amp[i] > 0.05f && !(pcs >> (en_pad_note[i] % 12) & 1u))
                        bad_s++;
                since = -1;
            }
        }
        CHECK(changes >= 3, "chord changes in 90 s at Drift 0: %d", changes);
        CHECK(!bad_s, "%d voices still off the new chord 2 s after a change", bad_s);
    }

    /* the acid line mutates: with Mutate at 100, its steps change; and a new drum pattern waits for the
     * bar, turning through several on the way playing none of them */
    {
        uint16_t before;
        int k, seen_mid = 0;
        en_set(P_AC_MUT, 100);
        en_set(P_AC_DENS, 60);
        run(0.5f);
        before = en_acid_gate;
        run(30.0f);
        CHECK(en_acid_gate != before, "the acid line mutated");
        while (en_drum_pos != 5)                 /* mid-bar */
            run(0.006f);
        for (k = 1; k <= 4; k++)                 /* through 2, 3, 4 to 5 */
            en_set(P_PATTERN, k);
        run(0.01f);
        CHECK(en_pat_now != 4 && en_pat_next == 4, "the new pattern waits (now %d, next %d)", en_pat_now, en_pat_next);
        for (k = 0; k < 400 && en_pat_now != 4; k++) {
            run(0.006f);
            if (en_pat_now != 0 && en_pat_now != 4)
                seen_mid = 1;
        }
        CHECK(en_pat_now == 4 && en_drum_pos <= 1, "the new pattern on the bar (now %d, step %d)", en_pat_now, en_drum_pos);
        CHECK(!seen_mid, "a pattern turned through was played");
        en_set(P_PATTERN, 0);
    }

    /* freeze: the chord holds */
    {
        int held = en_chord[0] + 128 * en_chord[1], k;
        en_freeze(1);
        for (k = 0; k < 60; k++) {
            run(1.0f);
            CHECK(en_chord[0] + 128 * en_chord[1] == held, "the chord moved while frozen");
        }
        en_freeze(0);
    }

    /* a new key while playing (a piece, the root, the scale): within 3 s no voice still sings the old
     * chord (a voice only takes its note at its next breath otherwise, up to a minute later) */
    {
        int k, stale = 0;
        en_freeze(0);
        en_set(P_ROOT, 6);                       /* a tritone away: nothing in common to hide behind */
        en_pool(EN_MODE_POOL[MODE_LYDIAN]);
        en_regrow();
        run(3.0f);
        for (k = 0; k < EN_NPAD; k++)
            if (en_pad_amp[k] > 0.02f && en_pad_note[k] != en_chord[k]) {
                printf("  voice %d sings %d, the chord has %d (amp %.2f)\n", k, en_pad_note[k], en_chord[k],
                       (double)en_pad_amp[k]);
                stale++;
            }
        CHECK(!stale, "%d voices still in the old key after 3 s", stale);
        en_set(P_ROOT, 2);
    }

    /* a pool change: the chord's tones are in it */
    {
        uint32_t pent = EN_MODE_POOL[MODE_PENT_MIN];
        en_pool(pent);
        run(0.1f);
        for (i = 0; i < 4; i++)
            CHECK(pent >> ((en_chord[i] - 2 + 120) % 12) & 1u, "chord note %d not in the pool", en_chord[i]);
    }

    fresh("tuning", 0);                         /* the microtonal scales, in an engine of their own (scales_tuned) */

    /* the voice bank: each sound of the pad, drone and acid, and each kit, bounded and heard; a stored
     * style turned into its sounds */
    {
        int k, v;
        static const int SP[3] = {P_PADTONE, P_DR_INST, P_AC_WAVE};
        for (v = 0; v < 3; v++) {
            for (k = 0; k < (v == 2 ? EN_NACID : EN_NSOUND); k++) {
                en_set(SP[v], k);
                peak = 0.0f;
                run(3.0f);
                CHECK(!bad && peak < 0.9f && peak > 0.05f, "voice %d sound %d: peak %f", v, k, (double)peak);
                if (v == 0)
                    CHECK(en_pad_level > 0.0f || k == 6, "pad sound %d silent", k);
                if (v == 1)
                    CHECK(en_bass_level > 0.0f, "drone sound %d silent", k);
            }
            en_set(SP[v], en_param_info(SP[v])->def);
        }
        for (k = 0; k < 14; k++) {              /* (the first fourteen kits here; the four of 1.0.2 are heard at the end, so the engine's random state reaches the checks below as it always did) */
            en_set(P_KIT_KICK, k);
            en_set(P_KIT_SNARE, k);
            en_set(P_KIT_HAT, k);
            en_set(P_KIT_PERC, k);
            en_set(P_TEMPO, 175);
            peak = 0.0f;
            run(4.0f);
            CHECK(!bad && peak < 0.9f && peak > 0.05f, "kit %d: peak %f", k, (double)peak);
        }
        for (k = 0; k < 4; k++)
            en_set(P_KIT_KICK + k, 0);
        en_set(P_TEMPO, 128);
        {
            int16_t pp[P_NPARAMS];
            for (k = 0; k < P_NPARAMS; k++)
                pp[k] = en_param_info(k)->def;
            pp[P_STYLE] = 1;                    /* house: the stabbing pad, the house kit, the warm drone */
            en_style_sounds(pp);
            CHECK(pp[P_STYLE] == 0 && pp[P_KIT_KICK] == 1 && pp[P_KIT_PERC] == 1 && pp[P_PADTONE] == 6 && pp[P_DR_INST] == 1,
                  "style to sounds: %d %d %d %d", pp[P_STYLE], pp[P_KIT_KICK], pp[P_PADTONE], pp[P_DR_INST]);
        }
    }

    /* keys played: the drone and the acid answer, and let go */
    {
        int k;
        en_note(EN_V_DRONE, 60, 1);
        run(0.3f);
        CHECK(en_bass_level > 0.1f, "drone played: level %f", (double)en_bass_level);
        en_note(EN_V_DRONE, 60, 0);
        en_note(EN_V_ACID, 64, 1);
        run(0.2f);
        CHECK(en_acid_level > 0.05f, "acid played: level %f", (double)en_acid_level);
        en_note(EN_V_ACID, 64, 0);
        for (k = 0; k < 6; k++)                 /* more keys than voices: no harm */
            en_note(EN_V_PAD, 60 + k, 1);
        peak = 0.0f;
        run(0.5f);
        CHECK(!bad && peak < 1.0f && en_pad_level > 0.1f, "pad played: level %f peak %f", (double)en_pad_level, (double)peak);
        for (k = 0; k < 6; k++)
            en_note(EN_V_PAD, 60 + k, 0);
        run(2.0f);
        CHECK(!bad, "pad let go");
    }

    /* sounds changed and keys played at random while it plays, for a minute: bounded, never stuck */
    {
        uint32_t r = 12345u;
        int k, v;
        static const int SP[7] = {P_PADTONE, P_DR_INST, P_AC_WAVE, P_KIT_KICK, P_KIT_SNARE, P_KIT_HAT, P_KIT_PERC};
        peak = 0.0f;
        for (k = 0; k < 600; k++) {
            r ^= r << 13, r ^= r >> 17, r ^= r << 5;
            v = (int)(r % 7u);
            if (r & 0x100u)
                en_set(SP[v], (int)((r >> 9) % (v == 2 ? EN_NACID : v < 3 ? EN_NSOUND : EN_NKIT)));
            else
                en_note((int)((r >> 9) % 3u), 53 + (int)((r >> 12) % 27u), (int)(r >> 20 & 1u));
            run(0.1f);
        }
        for (v = 0; v < 3; v++)
            for (k = 53; k < 80; k++)
                en_note(v, k, 0);
        run(3.0f);
        CHECK(!bad && peak < 0.95f, "random sounds and keys: peak %f", (double)peak);
        CHECK(en_held == 0, "random sounds and keys: %d keys still held", en_held);
    }

    /* every setting at its extremes: still bounded */
    {
        int p;
        for (p = 0; p < P_NPARAMS; p++)
            en_set(p, en_param_info(p)->hi);
        en_set(P_MODE, MODE_JUST_MAJ - 1);      /* the twelve-tone top: the tests after this one hang on what it leaves (the last scale: scales_tuned) */
        en_set(P_MIDI, 1);
        peak = 0.0f;
        run(30.0f);
        CHECK(!bad && peak < 1.0f, "all at max: peak %f", (double)peak);
        for (p = 0; p < P_NPARAMS; p++)
            en_set(p, en_param_info(p)->lo);
        en_set(P_TEMPO, 30);
        run(10.0f);
        CHECK(!bad, "all at min: NaN");
    }

    /* the effects together, set and played at random (settings anywhere in their ranges, any effects held, the mutes,
     * the FX knobs, the tempo from the slowest to the fastest): nothing breaks: no NaN (it would come out as the
     * most negative integer), nothing over full scale */
    {
        uint32_t r = 0x9E3779B9u;
        int trial, s, blk, j, broken = 0;
        for (trial = 0; trial < 16; trial++) {
            en_init();
            en_play(1);
            for (s = 0; s < EN_NFXS; s++) {
                int lo = 0, hi = 100;
                switch (s) {
                case EN_FXS_GX_LEN: lo = 2; hi = 16; break;
                case EN_FXS_GX_TGT: case EN_FXS_PM_TGT: hi = 127; break;
                case EN_FXS_RL_START: case EN_FXS_RL_END: hi = 6; break;
                case EN_FXS_RL_TIME: case EN_FXS_PM_RATE: hi = 3; break;
                case EN_FXS_SC_SIZE: case EN_FXS_HF_SPEED: case EN_FXS_RV_LEN: hi = 2; break;
                case EN_FXS_SR_EVERY: case EN_FXS_SR_REACH: case EN_FXS_FZ_GRAINS: hi = 3; break;
                case EN_FXS_SR_STYLE: hi = 1; break;
                case EN_FXS_SW_RATE: hi = 6; break;
                case EN_FXS_SW_TYPE: hi = 2; break;
                case EN_FXS_SC_LEN: lo = 2; hi = 8; break;
                default: break;
                }
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                en_fxs(s, lo + (int)(r % (uint32_t)(hi - lo + 1)));
            }
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            en_set(P_TEMPO, 30 + (int)(r % 271u));
            for (s = 0; s < EN_NFXK; s++) {
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                en_fxk(s, s == EN_FXK_FILTER ? (int)(r % 101u) - 50 : (int)(r % 101u));
            }
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            en_trk(r & 0x7Fu, r >> 8 & 0x7Fu);
            for (s = 0; s < 30; s++) {                /* a fresh set of keys held every 0.4 s */
                uint64_t m;
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                m = r & (r >> 3) & 0x7FFFFFFFu;       /* about a quarter of the bits (0..30) */
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                m |= (uint64_t)(r & (r >> 5) & 0x0FFFFFFFu) << 31;   /* and the bits 31..58 (the flex pads, talk, wah, the drum rolls too) */
                en_fx(m);
                for (blk = 0; blk < 69; blk++) {
                    en_render(buf, 256, 2048);
                    for (j = 0; j < 512; j++)
                        if (buf[j] == INT32_MIN || buf[j] > 8400000 || buf[j] < -8400000)
                            broken++;
                }
            }
        }
        CHECK(!broken, "effects at random: %d samples broken (NaN or over full scale)", broken);
        en_fx(0);                                 /* (en_init leaves the effects' state as it was: put it all back) */
        en_trk(0, 0);
        for (s = 0; s < EN_NFXK; s++)
            en_fxk(s, 0);
        for (s = 0; s < EN_NFXS; s++)
            en_fxs(s, EN_FXS_DEF[s]);
        run(1.0f);                                /* (rendered, so the commands are taken before en_init drops what is queued) */
        en_init();
        en_play(1);
        run(1.0f);
    }

    /* the varispeed effects held long (half time at x1.5 ran the read point more than a ring from its start: garbage after ~3 s): the level
     * stays sane for ten seconds, whatever the speed */
    {
        const int fxs[3] = {FX_HALF, FX_BRAKE, FX_SPIN};
        int k, sp, blk, j, broken = 0;
        float peak = 0.0f;
        for (k = 0; k < 3; k++)
            for (sp = 0; sp < 3; sp++) {
                en_init();
                en_play(1);
                en_fxs(EN_FXS_HF_SPEED, sp);
                en_fxs(EN_FXS_BR_BACK, sp * 50);
                run(1.0f);
                en_fx(1ull << fxs[k]);
                for (blk = 0; blk < 1700; blk++) {            /* ~10 s */
                    en_render(buf, 256, 2048);
                    for (j = 0; j < 512; j++) {
                        const float a = (float)(buf[j] < 0 ? -buf[j] : buf[j]);
                        if (buf[j] == INT32_MIN || a > 8400000.0f)
                            broken++;
                        if (a > peak)
                            peak = a;
                    }
                }
                en_fx(0);
                run(0.5f);
            }
        CHECK(!broken, "varispeed effects held ten seconds: %d samples broken (peak %.0f)", broken, (double)peak);
        for (k = 0; k < EN_NFXS; k++)
            en_fxs(k, EN_FXS_DEF[k]);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the counter-melody: every sound, in every style and at every rate, plays (not silent), nothing is NaN or over full scale; level 0 is silent */
    {
        int sn, st, blk, j, broken = 0, silent = 0, loud = 0;
        for (sn = 0; sn < EN_NCMSND; sn++)
            for (st = 0; st < EN_NCMSTYLE + 1; st++) {
                float peak = 0.0f;
                en_init();
                en_set(P_PAD, 0);
                en_set(P_BASS, 0);
                en_set(P_ACID, 0);
                en_set(P_PULSE, 0);
                en_set(P_NOISE, 0);
                en_set(P_CM_LVL, st == EN_NCMSTYLE ? 0 : 80);     /* (the last round: level 0) */
                en_set(P_CM_SND, sn);
                en_set(P_CM_STYLE, st % EN_NCMSTYLE);
                en_set(P_CM_RATE, (sn + st) % 4);
                en_set(P_CM_DENS, 100);
                en_play(1);
                for (blk = 0; blk < (st == EN_NCMSTYLE ? 2100 : 700); blk++) {   /* ~4 s (the silent round: 12 s, the last 4 measured: the last run's tails die away) */
                    en_render(buf, 256, 2048);
                    if (st == EN_NCMSTYLE && blk < 1400)
                        continue;
                    for (j = 0; j < 512; j++) {
                        const float a = (float)(buf[j] < 0 ? -buf[j] : buf[j]);
                        if (buf[j] == INT32_MIN || a > 8400000.0f)
                            broken++;
                        if (a > peak)
                            peak = a;
                    }
                }
                if (st < EN_NCMSTYLE && peak < 0.02f * 8388608.0f)
                    silent++;
                if (st == EN_NCMSTYLE && peak > 0.003f * 8388608.0f)
                    loud++;
            }
        CHECK(!broken, "counter-melody: %d samples broken (NaN or over full scale)", broken);
        CHECK(!silent, "counter-melody: %d sound/style combinations silent", silent);
        CHECK(!loud, "counter-melody: %d level-0 runs not silent", loud);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the pluck played by hand (the JAM page): a note is heard; nothing breaks */
    {
        int k, blk, j, broken = 0, quiet = 0;
        float peak = 0.0f;
        en_init();
        en_set(P_PAD, 0);
        en_set(P_BASS, 0);
        en_set(P_ACID, 0);
        en_set(P_PULSE, 0);
        en_set(P_CM_LVL, 70);
        en_set(P_CM_DENS, 0);                    /* (no notes of its own) */
        en_play(1);
        run(1.0f);
        for (k = 0; k < 6; k++) {
            en_note(EN_V_PLUCK, 60 + 3 * k, 1);
            for (blk = 0; blk < 100; blk++) {
                en_render(buf, 256, 2048);
                for (j = 0; j < 512; j++) {
                    const float a = (float)(buf[j] < 0 ? -buf[j] : buf[j]);
                    if (buf[j] == INT32_MIN || a > 8400000.0f)
                        broken++;
                    if (a > peak)
                        peak = a;
                }
            }
        }
        if (peak < 0.02f * 8388608.0f)
            quiet++;
        CHECK(!broken, "pluck by hand: %d samples broken", broken);
        CHECK(!quiet, "pluck by hand: not heard");
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* polymeter: a lane of 5 steps wraps at 5 and keeps its own count across bars (it sees 0..4, all of them, never more); a 16-step lane follows the bar */
    {
        int seen5 = 0, over5 = 0, follow = 0, k;
        en_init();
        en_set(P_LLEN + 3, 5);
        en_play(1);
        run(0.3f);                      /* (the first steps: the lane's position is its own from the first tick) */
        for (k = 0; k < 400; k++) {
            run(0.05f);
            if (en_lane_pos[3] < 5)
                seen5 |= 1 << en_lane_pos[3];
            else
                over5++;
            if (en_lane_pos[0] != en_drum_pos)
                follow++;
        }
        CHECK(seen5 == 31 && !over5, "polymeter: the 5-step lane saw %x and %d steps beyond", seen5, over5);
        CHECK(!follow, "polymeter: the 16-step lane left the bar %d times", follow);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the player's DX7 voices (en_user_voice): a simple organ-ish voice, packed as a bulk dump holds it; it is taken, named, heard when chosen, survives the
     * single-voice format's round trip, and goes with en_user_clear */
    {
        uint8_t b[128], v[156], b2[128], v2[156];   /* (155 bytes and the name's ending 0) */
        int k, ok = 1;
        float pk;
        for (k = 0; k < 128; k++)
            b[k] = 0;
        for (k = 0; k < 6; k++)                             /* six operators: only OP1 (the last record) sounds */
            b[k * 17 + 14] = k == 5 ? 99 : 0;               /* output level */
        b[5 * 17 + 0] = b[5 * 17 + 1] = b[5 * 17 + 2] = b[5 * 17 + 3] = 99;   /* rates */
        b[5 * 17 + 4] = b[5 * 17 + 5] = b[5 * 17 + 6] = 99;                   /* levels: held */
        b[5 * 17 + 8] = 39;
        b[5 * 17 + 12] = 7 << 3;                            /* detune 7: none */
        b[5 * 17 + 15] = 1 << 1;                            /* ratio 1 */
        for (k = 0; k < 4; k++) {
            b[102 + k] = 99;
            b[106 + k] = 50;
        }
        b[110] = 31;                                        /* algorithm 32: all carriers */
        b[117] = 24;
        memcpy(b + 118, "TESTVOICE ", 10);
        en_voice_unpack(b, v);
        en_voice_pack(v, b2);
        en_voice_unpack(b2, v2);
        for (k = 0; k < 155; k++)
            ok &= v[k] == v2[k];
        CHECK(ok, "voice formats: the packed record did not survive unpack, pack, unpack");
        for (k = 0; k < 128; k++)
            ok &= b[k] == b2[k];
        CHECK(ok, "voice formats: pack(unpack(b)) differs from b");
        en_init();
        CHECK(en_user_count() == 0 && en_ncm_snd() == 12 + EN_NFMFACT, "user voices: %d loaded and %d sounds after en_init", en_user_count(), en_ncm_snd());
        CHECK(!en_user_voice(1, b), "user voices: a slot past the end was taken");
        CHECK(en_user_voice(0, b), "user voices: slot 0 was not taken");
        en_play(1);
        run(0.2f);
        CHECK(en_user_count() == 1 && en_ncm_snd() == 12 + EN_NFMFACT + 1, "user voices: %d loaded, %d sounds", en_user_count(), en_ncm_snd());
        CHECK(!strcmp(EN_CM_SOUND[12 + EN_NFMFACT], "DX TESTVOICE"), "user voices: named '%s'", EN_CM_SOUND[12 + EN_NFMFACT]);
        en_set(P_CM_LVL, 80);
        en_set(P_CM_DENS, 90);
        en_set(P_CM_SND, 12 + EN_NFMFACT);
        peak = 0.0f;
        run(3.0f);
        pk = peak;
        CHECK(!bad && pk > 0.02f, "user voices: chosen, peak %f (bad %d)", (double)pk, bad);
        CHECK(en_user_voice(0, b), "user voices: slot 0 could not be replaced");
        CHECK(en_user_voice(1, b), "user voices: slot 1 could not be appended");
        run(0.2f);
        CHECK(en_user_count() == 2, "user voices: %d loaded after the second", en_user_count());
        en_user_clear();
        run(0.2f);
        CHECK(en_user_count() == 0 && !strcmp(EN_CM_SOUND[12 + EN_NFMFACT], "(empty)"), "user voices: %d left after clear", en_user_count());
        run(1.0f);
        CHECK(!bad, "user voices: the engine broke when the chosen voice was cleared");
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* a lane's probability: the hats at 100 sound every time, at 50 about half as often, at 0 never (counted by the glow, 4 s at 128 bpm) */
    {
        int pr, blk, n[3];
        for (pr = 0; pr < 3; pr++) {
            float prev = 0.0f;
            n[pr] = 0;
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_PROB + 3, pr == 0 ? 100 : pr == 1 ? 50 : 0);
            en_play(1);
            run(1.0f);
            for (blk = 0; blk < 2756; blk++) {
                float g;
                en_render(buf, 64, 2048);
                g = en_drum_glow[3];
                if (g > prev + 0.3f)
                    n[pr]++;
                prev = g;
            }
        }
        CHECK(n[0] > 6 && n[1] > 0 && n[1] < n[0] && n[2] == 0, "lane probability: %d hits at 100, %d at 50, %d at 0", n[0], n[1], n[2]);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the hat roll and the hat triplets really are more hits: counted by the hat lane's glow jumping, over 4 s at 128 bpm */
    {
        int fx, blk, n[3];
        for (fx = 0; fx < 3; fx++) {
            float prev = 0.0f;
            n[fx] = 0;
            en_init();
            en_set(P_TEMPO, 128);
            en_play(1);
            run(1.0f);
            if (fx)
                en_fx(1ull << (fx == 1 ? FX_HATROLL : FX_HATTRIP));
            for (blk = 0; blk < 2756; blk++) {          /* 4 s in blocks of 64 frames */
                float g;
                en_render(buf, 64, 2048);
                g = en_drum_glow[3];
                if (g > prev + 0.3f)
                    n[fx]++;
                prev = g;
            }
            en_fx(0);
            run(0.5f);
        }
        CHECK(n[1] > n[0] * 3 / 2 && n[2] > n[1], "hat rolls: %d hits (none held), %d (roll), %d (triplets): expected more with each", n[0], n[1], n[2]);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the step tricks (en_mod) on the hat lane, 4 s at 128 bpm, read from the MIDI out: a ratchet is more hits (x4: more than twice as many), a push
     * delays them (6 twelfths of a step, 58 ms, about 40 blocks of 64 frames, measured from the kick on the same beat), a ghost level is much quieter.
     * HEAVY, straight and tight: its groove has no variation and its kick no looseness, so only the push moves the hats off the kick */
    {
        int v, s, blk, q;
        uint32_t cnt[5], i;
        float mean_v[5], delay = 0.0f;
        float since[5];
        for (v = 0; v < 5; v++) {
            float sv = 0.0f;
            en_init();
            en_genre(DK_HEAVY);
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            en_set(P_SWING, 0);
            en_set(P_HUMAN, 0);
            en_set(P_GHOST, 0);
            for (q = 0; q < EN_NPAT; q++)
                en_pats[q][0] = en_pats[q][3] = 0x1111u;   /* the kick and the hat together on every beat */
            memset((void *)en_mod, 0, sizeof en_mod);
            for (s = 0; s < 16; s++)
                en_mod[3][s] = (uint8_t)(v == 1 ? 3 : v == 2 ? 6 << 3 : v == 3 ? 1 << 6 : v == 4 ? 4 : 0);   /* none, x4, push 6, ghost, x6 */
            en_play(1);
            run(4.0f);                       /* (the first bar's hits are the start's own: no tricks there) */
            hat_n = 0;
            kick_last = 0;
            for (blk = 0; blk < 2756; blk++) {
                blk_now = (uint32_t)blk;
                en_render(buf, 64, 2048);
            }
            cnt[v] = hat_n;
            for (i = 0; i < hat_n; i++)
                sv += (float)hat_v[i];
            mean_v[v] = hat_n ? sv / (float)hat_n : 0.0f;
            since[v] = 0.0f;
            for (i = 0; i < hat_n; i++)
                since[v] += (float)hat_t[i];
            since[v] = hat_n ? since[v] / (float)hat_n : 0.0f;
        }
        delay = since[2] - since[0];
        CHECK(cnt[0] >= 6u && cnt[1] > cnt[0] * 2u, "ratchet x4: %u hat hits against %u without", cnt[1], cnt[0]);
        CHECK(cnt[4] > cnt[1], "ratchet x6: %u hat hits (x4: %u)", cnt[4], cnt[1]);
        CHECK(delay > 30.0f && delay < 50.0f, "push 6: the hats are %.1f blocks late (expected about 40)", (double)delay);
        CHECK(mean_v[3] < mean_v[0] * 0.6f, "ghost level: mean velocity %.1f against %.1f", (double)mean_v[3], (double)mean_v[0]);
        memset((void *)en_mod, 0, sizeof en_mod);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* full swing and the latest push on every hat step (together past a step: a pushed hit must not be overwritten by the next one's wait):
     * no hit may be lost against the same pattern without the push */
    {
        int v, s, blk;
        uint32_t cnt[2];
        for (v = 0; v < 2; v++) {
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            en_set(P_SWING, 100);
            en_set(P_HUMAN, 0);
            memset((void *)en_mod, 0, sizeof en_mod);
            for (s = 0; s < EN_NPAT; s++)
                en_pats[s][3] = 0xFFFFu;         /* a hat on every sixteenth, so a pushed hit meets the next one's wait */
            for (s = 0; s < 16; s++)
                en_mod[3][s] = (uint8_t)(v ? 7 << 3 : 0);
            en_play(1);
            run(4.0f);
            hat_n = 0;
            for (blk = 0; blk < 2756; blk++) {
                blk_now = (uint32_t)blk;
                en_render(buf, 64, 2048);
            }
            cnt[v] = hat_n;
        }
        CHECK(cnt[0] >= 6u && cnt[1] + 1u >= cnt[0], "swing 100 + push 7: %u hat hits against %u without (pushed hits lost)", cnt[1], cnt[0]);
        memset((void *)en_mod, 0, sizeof en_mod);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the acid is swung with the drums (never straight against swung hats): at swing 100, Humanize 0, a hat on every sixteenth, every acid
     * note-on lands on a hat's block, odd sixteenths included. HEAVY drops no hats; the line frozen (P_AC_LOCK) at its densest is the acid's own,
     * not the bass's expansion, so it plays on the odd sixteenths too */
    {
        int s, blk, matched = 0;
        uint32_t i, j;
        en_init();
        en_genre(DK_HEAVY);
        en_set(P_TEMPO, 128);
        en_set(P_MIDI, 1);
        en_set(P_SWING, 100);
        en_set(P_HUMAN, 0);
        en_set(P_AC_DENS, 100);
        en_set(P_AC_LOCK, 1);
        for (s = 0; s < EN_NPAT; s++)
            en_pats[s][3] = 0xFFFFu;
        en_play(1);
        run(4.0f);
        hat_n = acid_n = 0;
        for (blk = 0; blk < 5500; blk++) {
            blk_now = (uint32_t)blk;
            en_render(buf, 64, 2048);
        }
        for (i = 0; i < acid_n; i++)
            for (j = 0; j < hat_n; j++)
                if (acid_abs[i] + 3u >= hat_abs[j] && acid_abs[i] <= hat_abs[j] + 3u) {
                    matched++;
                    break;
                }
        CHECK(acid_n >= 6u && (uint32_t)matched == acid_n, "swing 100: %d of %u acid notes land with a hat (the acid plays straight)", matched, acid_n);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the chord habits (per style: CHT): 120 chord changes by en_next at 240 bpm, read from the chord's root. MINIMAL and ROOTS go home often
     * (the strongest tonic pulls). The styles whose back flag is on (MINIMAL, ROOTS, HEAVY) go back to the chord before (A B A) far more
     * often than those whose flag is off (GRIME, DRILL), which do so only at a phrase's cadence: one style alone varies run to run
     * (HEAVY 0.32-0.53, GRIME 0.10-0.20), so the groups' means are compared */
    {
        static const int G[5] = {DK_MINIMAL, DK_ROOTS, DK_HEAVY, DK_GRIME, DK_DRILL};
        float tonic[5], back[5], back_on, back_off;
        int gi;
        for (gi = 0; gi < 5; gi++) {
            int i, n = 0, tn = 0, bk = 0, r0, a = -1, b = -1, cnt[12] = {0};
            en_init();
            en_genre(G[gi]);
            en_set(P_CH_LOOP, 0);
            en_set(P_TEMPO, 240);
            en_play(1);
            run(0.3f);
            r0 = en_chord_root;
            for (i = 0; i < 120; i++) {
                int r;
                en_next();
                run(1.05f);
                r = en_chord_root;
                if (r == a)
                    continue;                    /* (no change yet) */
                n++;
                cnt[r % 12]++;
                bk += r == b && b >= 0;
                b = a;
                a = r;
            }
            for (i = 0; i < 12; i++)
                tn = cnt[i] > tn ? cnt[i] : tn;           /* (home: the root heard most) */
            (void)r0;
            tonic[gi] = n ? (float)tn / (float)n : 0.0f;
            back[gi] = n ? (float)bk / (float)n : 0.0f;
            printf("  chords genre %d: %d changes, home %.2f, A-B-A %.2f\n", G[gi], n, (double)tonic[gi], (double)back[gi]);
        }
        CHECK(tonic[0] > 0.3f && tonic[1] > 0.3f, "MINIMAL / ROOTS go home: %.2f / %.2f of the chords", (double)tonic[0], (double)tonic[1]);
        back_on = (back[0] + back[1] + back[2]) / 3.0f;
        back_off = (back[3] + back[4]) / 2.0f;
        CHECK(back_on > back_off + 0.15f, "A-B-A: %.2f with the back flag on, %.2f with it off", (double)back_on, (double)back_off);
        en_genre(0);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* shed level 3 (no Echoplex, no vinyl noise, the rational output clip): it renders, nothing is broken, the level is as loud as level 0 within 3 dB */
    {
        int lv, blk, j, broken = 0;
        double rms[2] = {0.0, 0.0};
        for (lv = 0; lv < 2; lv++) {
            en_init();
            en_set(P_TEMPO, 128);
            en_play(1);
            en_shed(lv ? 3 : 0);
            run(3.0f);
            for (blk = 0; blk < 800; blk++) {
                en_render(buf, 256, 2048);
                for (j = 0; j < 512; j++) {
                    if (buf[j] == INT32_MIN || buf[j] > 8400000 || buf[j] < -8400000)
                        broken++;
                    rms[lv] += (double)buf[j] / 8300000.0 * (double)buf[j] / 8300000.0;
                }
            }
        }
        CHECK(!broken, "shed 3: %d samples broken", broken);
        CHECK(rms[1] > rms[0] * 0.5 && rms[1] < rms[0] * 2.0, "shed 3: level %.4f against %.4f unshed", rms[1], rms[0]);
        en_shed(0);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the pluck's deja vu: a random pluck (Style Random, every note chosen from nine tones) at Deja vu 0 repeats its note 8 slots on only by chance, locked
     * (100) it comes round every time; a loop of 4 repeats at a distance of 4. Counted over 12 s of eighths at 120 bpm, the chord held (Drift at the top). */
    {
        int vu, lp, blk, same[3], tot[3];
        for (vu = 0; vu < 3; vu++) {
            uint8_t seq[160], last = 0, cnt = 0;
            int ns = 0, i, dist;
            lp = vu == 2 ? 0 : 1;
            en_init();
            en_set(P_TEMPO, 120);
            en_set(P_DRIFT, 100);
            en_set(P_CM_LVL, 60);
            en_set(P_CM_DENS, 100);
            en_set(P_CM_STYLE, 3);
            en_set(P_CM_RATE, 2);
            en_set(P_CM_RANGE, 3);
            en_set(P_CM_LOOP, lp);
            en_set(P_CM_VU, vu == 0 ? 0 : 100);
            en_play(1);
            for (blk = 0; blk < 30000 && ns < 150; blk++) {
                en_render(buf, 64, 2048);
                if (blk > 100 && en_cm_count != cnt) {
                    seq[ns++] = en_cm_note;
                }
                cnt = en_cm_count;
                (void)last;
            }
            dist = lp == 0 ? 4 : 8;
            same[vu] = tot[vu] = 0;
            for (i = 16; i + dist < ns; i++) {
                tot[vu]++;
                same[vu] += seq[i] == seq[i + dist];
            }
        }
        CHECK(tot[0] > 40 && same[0] * 10 < tot[0] * 5, "deja vu 0: %d of %d notes repeated a loop on", same[0], tot[0]);
        CHECK(tot[1] > 40 && same[1] * 10 > tot[1] * 9, "deja vu 100, loop 8: only %d of %d notes repeated", same[1], tot[1]);
        CHECK(tot[2] > 40 && same[2] * 10 > tot[2] * 9, "deja vu 100, loop 4: only %d of %d notes repeated", same[2], tot[2]);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* a captured pluck note plays back at the pitch its key sounded, with the pluck an octave up (the key moves by the octaves as the ladder does) */
    {
        int blk, s, played = 0, wrong = 0, want = -1;
        uint8_t cnt;
        en_init();
        en_set(P_CM_LVL, 60);
        en_set(P_CM_OCT, 1);
        en_set(P_CM_RATE, 3);
        en_set(P_CM_LOOP, 2);
        en_set(P_CM_VU, 100);
        en_set(P_CM_LOCK, 1);
        en_play(1);
        run(0.5f);
        for (s = 0; s < 16; s++)                 /* the chord's lowest rung on every step, played on the key an octave under it */
            en_pluck_capture(s, en_pluck_midi(0) - 12);
        cnt = en_cm_count;
        for (blk = 0; blk < 3000; blk++) {
            en_render(buf, 64, 2048);
            if (en_cm_count != cnt) {
                if (blk > 1400) {                /* (past the bar line the loop starts on) */
                    played++;
                    wrong += en_cm_note != (uint8_t)want;
                }
                cnt = en_cm_count;
            }
            want = en_pluck_midi(0);
        }
        CHECK(played > 8 && !wrong, "pluck capture with Pluck oct 1: %d of %d notes off the key's pitch", wrong, played);
    }
    /* the feel: in HEAVY, Ghosts at 100 add soft snares the pattern does not have (more snare hits, the softest under velocity 50), at 0 none; the pad's Comp on
     * a stab sound: Eighths stabs far more often than Sparse, and Hold does not stab at all (counted by the pad's notes, 4 s at 128 bpm) */
    {
        int gh, blk;
        uint32_t sn[2], smin[2], pd[3];
        for (gh = 0; gh < 2; gh++) {
            en_init();
            en_genre(DK_HEAVY);                  /* HEAVY has ghost snares (DK_GHOST_SN_TABLE) */
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            en_set(P_GHOST, gh ? 100 : 0);
            en_play(1);
            run(4.0f);
            snare_n = 0;
            snare_min = 999;
            for (blk = 0; blk < 5512; blk++)
                en_render(buf, 64, 2048);
            sn[gh] = snare_n;
            smin[gh] = snare_min;
        }
        CHECK(sn[1] > sn[0] + 1u && smin[1] < 50u && smin[0] > 50u, "ghosts: %u snare hits at 100 (softest %u), %u at 0 (softest %u)", sn[1], smin[1], sn[0], smin[0]);
        for (gh = 0; gh < 3; gh++) {
            en_init();
            en_genre(0);
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            en_set(P_PADTONE, 6);
            en_set(P_PAD_COMP, gh == 0 ? 8 : gh == 1 ? 7 : 1);
            en_play(1);
            run(4.0f);
            pad_n = 0;
            for (blk = 0; blk < 5512; blk++)
                en_render(buf, 64, 2048);
            pd[gh] = pad_n;
        }
        CHECK(pd[0] > pd[1] * 2u && pd[1] > 3u && pd[2] < pd[1], "comping: %u pad notes on eighths, %u sparse, %u on hold", pd[0], pd[1], pd[2]);
        en_genre(0);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the phrase: Chain 1 1 3 4 (preset 4) plays patterns 0 0 2 3 bar after bar (sampled mid-bar, 12 bars at 128 bpm); Time half plays the kick pattern 1 1 1 1 over two
     * bars (half the kicks), double twice in the bar (twice); a lane's condition 1:2 sounds it every other bar; a Slice (reverse) moves the kick from step 0 to step 15 */
    {
        int c, blk, seq[16], ns = 0, ok = 1, m, i;
        uint32_t kc[5];
        for (c = 0; c < 1; c++) {
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_CHAIN, 4);
            en_set(P_DD_CHANGE, 0);
            en_set(P_DD_MUTATE, 0);
            en_set(P_DD_EVERY, 0);
            en_play(1);
            for (blk = 0; blk < 17000 && ns < 12; blk++) {
                en_render(buf, 64, 2048);
                if (en_drum_pos == 8 && (ns == 0 || seq[ns - 1] >= 0)) {
                    seq[ns++] = en_pat_now;
                    while (en_drum_pos == 8 && blk < 17000) {
                        en_render(buf, 64, 2048);
                        blk++;
                    }
                }
            }
            for (i = 0; i + 1 < ns; i++)                /* (the first bar may be before the chain's first step: left out) */
                seq[i] = seq[i + 1];
            ns--;
            for (i = 0; i + 4 < ns; i++)
                ok &= seq[i] == seq[i + 4];
            for (i = 0; i < 3 && seq[i] != 2; i++)      /* the cycle, read from its third step */
                ;
            ok &= seq[i] == 2 && seq[i + 1] == 3 && seq[i + 2] == 0 && seq[i + 3] == 0;
            CHECK(ns >= 10 && ok, "chain 1 1 3 4: patterns %d %d %d %d %d %d %d %d", seq[0], seq[1], seq[2], seq[3], seq[4], seq[5], seq[6], seq[7]);
        }
        for (m = 0; m < 5; m++) {
            int q;
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            for (q = 0; q < EN_NPAT; q++)
                en_pats[q][0] = 0x1111;
            en_set(P_TIME, m == 1 ? 1 : m == 2 ? 2 : 0);
            en_set(P_COND, m == 3 ? 1 : 0);
            en_play(1);
            run(4.0f);
            kick_n = 0;
            for (blk = 0; blk < 5512 * 3; blk++)
                en_render(buf, 64, 2048);
            kc[m] = kick_n;
            if (m == 4) {
                uint32_t last = 0, gap = 0, first_after = 0;
                int j;
                en_init();
                en_set(P_TEMPO, 128);
                en_set(P_MIDI, 1);
                for (q = 0; q < EN_NPAT; q++)
                    en_pats[q][0] = 0x0001;
                en_play(1);
                run(5.0f);
                kick_last = 0;
                for (blk = 0; blk < 3000; blk++) {
                    blk_now = (uint32_t)blk;
                    if (blk == 1500)
                        en_set(P_SLICE, 3);
                    en_render(buf, 64, 2048);
                    if (kick_last && kick_last != last) {
                        if (last && !gap && first_after) {
                        }
                        if (last && kick_last > 1500 && !first_after)
                            first_after = kick_last, gap = first_after - last;
                        last = kick_last;
                    }
                }
                j = (int)gap - 1292;
                kc[4] = (uint32_t)(j < 0 ? -j : j);
            }
        }
        CHECK(kc[0] > 20u && kc[1] * 10u < kc[0] * 6u && kc[1] * 10u > kc[0] * 4u, "time half: %u kicks, %u at normal", kc[1], kc[0]);
        CHECK(kc[2] * 10u > kc[0] * 17u, "time double: %u kicks, %u at normal", kc[2], kc[0]);
        CHECK(kc[3] * 10u < kc[0] * 6u && kc[3] * 10u > kc[0] * 4u, "condition 1:2: %u kicks, %u always", kc[3], kc[0]);
        CHECK(kc[4] > 40u, "slice reverse: the first kick after was %u blocks off a bar", kc[4]);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the acid line frozen: it is packed into 18 bytes and comes back as it was (steps set one at a time), and with Frozen on Mutate at its top leaves it alone for
     * 20 s at 128 bpm, while free it is rewritten */
    {
        int fr, s, ok = 1, blk;
        uint8_t pk[18], pk2[18], before[18], after[18];
        for (fr = 0; fr < 2; fr++) {
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_AC_MUT, 100);
            en_set(P_AC_LEN, 16);
            en_set(P_AC_LOCK, fr);
            for (s = 0; s < 16; s++)
                en_acid_step(s, (s * 5) % 12, s & 3, s % 3 != 0, s % 4 == 1, s % 5 == 2);
            run(0.2f);
            en_acid_pack(before);
            en_play(1);
            for (blk = 0; blk < 7000; blk++)
                en_render(buf, 256, 2048);
            en_acid_pack(after);
            if (fr == 0)
                ok = ok && memcmp(before, after, 18) != 0;
            else
                ok = ok && !memcmp(before, after, 18);
        }
        CHECK(ok, "acid frozen: the line %s with Mutate at 100", ok ? "behaved" : "changed when frozen or held when free");
        en_init();
        for (s = 0; s < 16; s++)
            en_acid_step(s, (s * 7) % 12, (s >> 1) & 3, (s & 1) ^ 1, s == 3 || s == 9, s == 5);
        run(0.2f);
        en_acid_pack(pk);
        en_init();
        en_acid_unpack(pk);
        run(0.2f);
        en_acid_pack(pk2);
        CHECK(!memcmp(pk, pk2, 18), "acid frozen: the packed line did not survive unpack and pack");
        for (s = 0; s < 16; s++)
            ok = ok && en_acid_off[s] == (uint8_t)((s * 7) % 12) && en_acid_oct[s] == (uint8_t)((s >> 1) & 3);
        CHECK(ok, "acid frozen: the steps' notes and octaves come back");
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the bass line (the drone's modes), 4 s at 128 bpm from the MIDI out: Drone plays no notes of its own, Kick plays one on each kick (and the
     * style's ghosts, velocity 50, in the gaps: counted apart), Eighths about 17, Off-beat about 8, Walk about 8 (full notes, the ghosts apart),
     * and every note stays in the bass range (C1 .. B5) */
    {
        int m, blk;
        uint32_t nn[16], nf[16], kk[16], kick_full = 0, lo = 999, hi = 0;
        for (m = 0; m < 16; m++) {
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            en_set(P_BL_MODE, m);
            en_set(P_BL_MOVE, 60);
            en_play(1);
            run(4.0f);
            bass_n = bass_full = kick_n = 0;
            bass_lo = 999;
            bass_hi = 0;
            for (blk = 0; blk < 2756; blk++) {
                blk_now = (uint32_t)blk;
                en_render(buf, 64, 2048);
            }
            nn[m] = bass_n;
            nf[m] = bass_full;                   /* (without the ghosts, which ride the bass's random numbers) */
            kk[m] = kick_n;
            if (m == 2)
                kick_full = bass_full;
            if (m && bass_lo < lo)
                lo = bass_lo;
            if (m && bass_hi > hi)
                hi = bass_hi;
        }
        CHECK(nn[0] <= 2u, "bass line: Drone played %u notes of its own", nn[0]);
        CHECK(kk[2] >= 4u && kick_full + 1u >= kk[2] && kick_full <= kk[2] + 1u, "bass line, Kick: %u notes (%u with ghosts) for %u kicks", kick_full, nn[2], kk[2]);
        CHECK(nf[3] >= 14u && nf[3] <= 20u, "bass line, Eighths: %u notes (expected about 17)", nf[3]);
        CHECK(nf[4] >= 6u && nf[4] <= 10u, "bass line, Off-beat: %u notes (expected about 8)", nf[4]);
        CHECK(nf[5] >= 6u && nf[5] <= 10u, "bass line, Walk: %u notes (expected about 8)", nf[5]);
        CHECK(nn[1] > 2u && nn[6] > 2u, "bass line, Root %u and Riff %u notes", nn[1], nn[6]);
        CHECK(lo >= 24u && hi <= 83u, "bass line: notes %u .. %u outside C1 .. B5", lo, hi);
        for (m = 7; m < 16; m++)                 /* the figures by name (0.14.15): each plays */
            CHECK(nn[m] >= 5u && nn[m] <= 26u, "bass line, figure %d: %u notes in 4 s", m, nn[m]);
        CHECK(nn[7] >= 14u && nn[15] >= 20u, "bass line: Octaves %u, Gallop %u notes in 4 s", nn[7], nn[15]);
        /* the fifth (0.14.15): under a 9th chord (1 3 7 9) the Walk's fifth is the fifth above the root, not the chord's third tone (the seventh):
         * A minor 9, held: the walk plays E (and never only G) */
        {
            int k;
            en_init();
            en_set(P_TEMPO, 128);
            en_set(P_MIDI, 1);
            en_pool(EN_MODE_POOL[MODE_AEOLIAN]);
            en_set(P_ROOT, 9);
            en_set(P_CHORD, EN_CH_9TH);
            en_set(P_BL_MODE, 5);
            en_set(P_BL_MOVE, 0);
            en_set(P_DRIFT, 100);
            en_regrow();
            en_play(1);
            run(2.0f);
            for (k = 0; k < 12; k++)
                bass_pc[k] = 0;
            run(15.0f);                          /* 8 bars: 8 fifths on beat 3, 4 or so on beat 2 */
            CHECK(bass_pc[4] >= 8u && bass_pc[4] > 2u * bass_pc[7], "the walk's fifth under Am9: E %u, G %u", bass_pc[4], bass_pc[7]);
            printf("  the walk under Am9, 8 bars: A %u C %u E %u G %u\n", bass_pc[9], bass_pc[0], bass_pc[4], bass_pc[7]);
        }
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the drum rolls (hat roll, hat triplets, snare roll, flams, double kick), each held for four seconds at three tempos: nothing breaks */
    {
        int fx, tm, blk, j, broken = 0;
        for (fx = FX_HATROLL; fx <= FX_DBLKICK; fx++)
            for (tm = 0; tm < 3; tm++) {
                en_init();
                en_set(P_TEMPO, tm == 0 ? 70 : tm == 1 ? 128 : 190);
                en_play(1);
                run(1.0f);
                en_fx(1ull << fx);
                for (blk = 0; blk < 700; blk++) {
                    en_render(buf, 256, 2048);
                    for (j = 0; j < 512; j++)
                        if (buf[j] == INT32_MIN || buf[j] > 8400000 || buf[j] < -8400000)
                            broken++;
                }
                en_fx(0);
                run(0.5f);
            }
        CHECK(!broken, "drum rolls: %d samples broken (NaN or over full scale)", broken);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* Flex Beat: every pattern, started each way (off, on the beat, on the bar), held as a one shot: it arms, plays its bar, and is over
     * exactly once; the level stays sane; and a loop keeps going while it is held */
    {
        int pat, q, blk, j, broken = 0, bad = 0, badloop = 0;
        for (pat = 0; pat < EN_NFLEX; pat++)
            for (q = 0; q < 3; q++) {
                uint32_t done0;
                en_init();
                en_play(1);
                run(2.0f);
                en_fxs(EN_FXS_FX_QUANT, q);
                en_fxs(EN_FXS_FX_MODE, 0);
                en_fxs(EN_FXS_FX_MIX, 100);
                run(0.1f);
                done0 = en_flx_done;
                en_flex_select(pat);
                en_fx(FXB(FX_FLEX));
                for (blk = 0; blk < 1700; blk++) {            /* ~10 s: a bar to wait, a bar to play */
                    en_render(buf, 256, 2048);
                    for (j = 0; j < 512; j++)
                        if (buf[j] == INT32_MIN || buf[j] > 8400000 || buf[j] < -8400000)
                            broken++;
                }
                if (en_flx_done != done0 + 1u || en_flx_state != 0)
                    bad++;
                en_fx(0);
                run(0.5f);
            }
        for (pat = 0; pat < EN_NFLEX; pat += 7) {                   /* a loop: not over while it is held, over when let go */
            uint32_t done0;
            en_init();
            en_play(1);
            run(2.0f);
            en_fxs(EN_FXS_FX_QUANT, 0);
            en_fxs(EN_FXS_FX_MODE, 1);
            run(0.1f);
            done0 = en_flx_done;
            en_flex_select(pat);
                en_fx(FXB(FX_FLEX));
            run(7.0f);
            if (en_flx_done != done0 || en_flx_state != 2)
                badloop++;
            en_fx(0);
            run(0.5f);
        }
        CHECK(!broken, "flex beat: %d samples broken (NaN or over full scale)", broken);
        CHECK(!bad, "flex beat: %d of %d one shots did not play out exactly once", bad, EN_NFLEX * 3);
        CHECK(!badloop, "flex beat: %d loops stopped by themselves", badloop);
        en_fxs(EN_FXS_FX_QUANT, EN_FXS_DEF[EN_FXS_FX_QUANT]);
        en_fxs(EN_FXS_FX_MODE, EN_FXS_DEF[EN_FXS_FX_MODE]);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* every piece of every genre plays: not silent, not over full scale, no NaN */
    {
        int g, i, p, l, wrong = 0;
        for (g = 0; g < EN_NGENRE; g++)
            for (i = 0; i < EN_NPIECES; i++) {
                int16_t par[P_NPARAMS];
                uint16_t pool, pats[EN_NPAT][EN_NLANE];
                float rms;
                en_init();
                en_piece_g(g, i, par, &pool);
                en_piece_pats_g(g, i, pats);
                for (p = 0; p < P_NPARAMS; p++)
                    en_set(p, par[p]);
                en_pool(pool);
                for (p = 0; p < EN_NPAT; p++)
                    for (l = 0; l < EN_NLANE; l++)
                        en_pats[p][l] = pats[p][l];
                en_play(1);
                run(2.0f);
                peak = 0.0f;
                sum2 = 0.0f;
                run(12.0f);
                rms = sqrtf(sum2 / (12.0f * 44100.0f * 2.0f));
                if (bad || rms < 0.015f || peak > 0.99f) {
                    wrong++;
                    printf("   genre %d piece %d: rms %.4f peak %.3f%s\n", g, i, (double)rms, (double)peak, bad ? " NaN" : "");
                }
            }
        CHECK(!wrong, "genre pieces: %d silent or over full scale", wrong);
        en_init();
        en_play(1);
        run(1.0f);
    }

    /* the acid's cutoff and octave, and the vinyl's crackle, are heard (zero crossings: brightness, pitch) */
    {
        float zc[5], hf[5], ee[5];
        int k;
        for (k = 0; k < 5; k++) {
            int b2, j;
            long z = 0;
            float prev = 0.0f;
            double e = 1e-9, d = 0.0;
            en_init();
            en_set(P_PAD, 0);
            en_set(P_BASS, 0);
            en_set(P_PULSE, 0);
            en_set(P_CM_LVL, 0);                 /* (and the counter-melody) */
            en_set(P_ECHO, 0);
            en_set(P_REVERB, 0);
            if (k < 3) {                         /* the acid alone: cutoff low, high; high and two octaves up. A line written on every step and
                                                  * frozen, the same in each run: unfrozen, the acid lane plays the bass's expansion, from the
                                                  * bass's notes and in phrases it sits out at random */
                int s;
                en_set(P_NOISE, 0);
                en_set(P_AC_LOCK, 1);
                for (s = 0; s < 16; s++)
                    en_acid_step(s, (s * 3) % 7, 0, 1, 0, 0);
                en_set(P_AC_ENV, 0);
                en_set(P_AC_CUT, k ? 100 : 20);
                en_set(P_AC_OCT, k == 2 ? 2 : 0);
            } else {                             /* the vinyl alone: its default crackle, its densest */
                en_set(P_ACID, 0);
                en_fx(1u << FX_VINYL);               /* (the key; its settings: the crackle at its default, then at its densest, the hiss off) */
                en_fxs(EN_FXS_VN_CRACK, k == 3 ? 45 : 100);
                en_fxs(EN_FXS_VN_HISS, 0);
                en_fxs(EN_FXS_VN_LEVEL, 100);
            }
            en_play(1);
            for (b2 = 0; b2 < 10 * 44100 / 256; b2++) {
                en_render(buf, 256, 2048);
                for (j = 0; j < 256; j++) {
                    float x = (float)buf[2 * j] * (1.0f / 8388608.0f);
                    z += (x > 0.0f) != (prev > 0.0f);
                    e += (double)(x * x);
                    d += (double)((x - prev) * (x - prev));   /* the difference: the highs' share */
                    prev = x;
                }
            }
            zc[k] = (float)z;
            hf[k] = (float)(d / e);
            ee[k] = (float)e;
        }
        CHECK(hf[1] > 3.0f * hf[0], "acid cutoff 100 not brighter: %.4f vs %.4f", (double)hf[1], (double)hf[0]);
        CHECK(zc[2] > 2.0f * zc[1], "acid oct +2 not higher: %.0f vs %.0f zero crossings", (double)zc[2], (double)zc[1]);
        CHECK(ee[4] < 4.0f * ee[3] && ee[4] > ee[3] / 4.0f, "denser crackle is louder (or silent): %.4f vs %.4f", (double)ee[4], (double)ee[3]);
        en_init();
        en_play(1);
    }

    /* Lead oct moves the lead where it plays off the bass (HEAVY's expansion, not frozen): its notes an octave up. The acid's own line
     * moves with the octave too, so a pair of runs from one root is 12-16 semitones apart, not exactly 12 (and the tests before it leave
     * some state that en_init and en_root do not reset): six roots are averaged, and the
     * check tells an octave from none (0) or two (24) */
    {
        float mean[2] = {0.0f, 0.0f};
        int k, b2, pair;
        for (pair = 0; pair < 6; pair++)
            for (k = 0; k < 2; k++) {
                en_play(0);
                en_render(buf, 256, 2048);
                en_init();
                en_root((uint64_t)pair + 1u);          /* the same root for both octaves, whatever the tests before them heard */
                en_genre(DK_HEAVY);
                en_set(P_AC_DENS, 100);
                en_set(P_AC_OCT, k);
                acid_pitch_sum = acid_pitch_n = 0;
                en_play(1);
                for (b2 = 0; b2 < 60 * 44100 / 256; b2++)
                    en_render(buf, 256, 2048);
                mean[k] += acid_pitch_n ? (float)acid_pitch_sum / (float)acid_pitch_n / 6.0f : 0.0f;
            }
        CHECK(mean[0] > 0.0f && mean[1] - mean[0] > 9.0f && mean[1] - mean[0] < 18.0f,
              "Lead oct +1 on the expansion: mean note %.1f against %.1f (an octave: 12)", (double)mean[1], (double)mean[0]);
        en_init();
        en_play(1);
    }

    /* DRILL's 808 leaves space: the references' 808 is silent 57-67 % of the time with 2-4 notes a bar. Silent as the references are
     * measured: 15 dB under the level's 95th percentile. The ten pieces measure 29-43 % (median 37). The
     * check catches an 808 that never rests (7-8 % silent): a median of 25-80 %, and 1.5-6 notes a bar each */
    {
        static float lvl[30 * 44100 / 256], sorted[30 * 44100 / 256];
        const int nblk = (int)(sizeof lvl / sizeof lvl[0]);
        int silent[EN_NPIECES], k, b2, p;
        for (k = 0; k < EN_NPIECES; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            float top = 0.0f, bars;
            int quiet = 0, l;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_piece_g(DK_DRILL, k, par, &pool);
            en_piece_pats_g(DK_DRILL, k, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_play(1);
            run(2.0f);
            bass_n = 0;
            for (b2 = 0; b2 < nblk; b2++) {
                en_render(buf, 256, 2048);
                lvl[b2] = en_bass_level;
                top = fmaxf(top, lvl[b2]);
            }
            memcpy(sorted, lvl, sizeof lvl);
            qsort(sorted, (size_t)nblk, sizeof sorted[0], cmp_float);
            for (b2 = 0; b2 < nblk; b2++)       /* 15 dB of power under the 95th percentile: 0.178 of its amplitude */
                quiet += lvl[b2] < 0.178f * sorted[nblk * 95 / 100];
            bars = (float)nblk * 256.0f / 44100.0f * (float)par[P_TEMPO] / 240.0f;
            silent[k] = quiet * 100 / nblk;
            printf("DRILL D%02d: the 808 silent %d %% of the time, %.1f notes a bar\n", k + 1, silent[k], (double)((float)bass_n / bars));
            CHECK(top > 0.0f && (float)bass_n > 1.5f * bars && (float)bass_n < 6.0f * bars,
                  "DRILL D%02d: the 808 strikes %.1f notes a bar (1.5-6)", k + 1, (double)((float)bass_n / bars));
        }
        qsort(silent, EN_NPIECES, sizeof silent[0], cmp_int);
        CHECK(silent[EN_NPIECES / 2] > 25 && silent[EN_NPIECES / 2] < 80, "DRILL: the 808's median silence %d %% (25-80)",
              silent[EN_NPIECES / 2]);
        en_init();
        en_play(1);
    }

    /* GRIME's and BATTLE's bass banks hold no run: no figure plays three rising notes in a row (the grime references hold the root, touch
     * the note beside it and flick an octave, never climb 0, 3, 5, 7). Rests are skipped, so a climb broken by one still counts */
    {
        static const struct { uint16_t mask; int8_t iv[8]; } BANK[][DK_BL_NBANK] = DK_BL_BANK_TABLE;
        static const int STYLES[2] = {DK_GRIME, DK_BATTLE};
        int s2, f, i, prev, rise, worst = 0;
        for (s2 = 0; s2 < 2; s2++)
            for (f = 0; f < DK_BL_NBANK; f++) {
                const int hits = __builtin_popcount(BANK[STYLES[s2]][f].mask);
                prev = DK_BL_OFF;
                rise = 0;
                for (i = 0; i < hits && i < 8; i++) {
                    const int v = BANK[STYLES[s2]][f].iv[i];
                    if (v == DK_BL_OFF)
                        continue;
                    rise = prev != DK_BL_OFF && v > prev ? rise + 1 : 0;
                    if (rise >= 2)
                        worst = s2 * 100 + f + 1;
                    prev = v;
                }
            }
        CHECK(!worst, "%s's bank figure %d climbs three notes in a row", worst / 100 ? "BATTLE" : "GRIME", worst % 100);
    }

    /* GRIME's bass holds with room: the references strike 2.1-5.5 notes a bar. Each piece on a bass line strikes 1-6 notes a bar (eighth-note
     * pairs and ghosts would strike up to 11) */
    {
        int k, p, l;
        for (k = 0; k < EN_NPIECES; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            float bars;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_piece_g(DK_GRIME, k, par, &pool);
            en_piece_pats_g(DK_GRIME, k, pats);
            if (!par[P_BL_MODE])
                continue;                       /* the held pieces: the drone, no line */
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_play(1);
            run(2.0f);
            bass_n = 0;
            run(30.0f);
            bars = 30.0f * (float)par[P_TEMPO] / 240.0f;
            printf("GRIME E%02d: the bass strikes %.1f notes a bar\n", k + 1, (double)((float)bass_n / bars));
            CHECK((float)bass_n > 1.0f * bars && (float)bass_n < 6.0f * bars, "GRIME E%02d: the bass strikes %.1f notes a bar (1-6)", k + 1,
                  (double)((float)bass_n / bars));
        }
        en_init();
        en_play(1);
    }

    /* GHOST's bass moves as its references do: the roots move every bar or two by fourths, semitones, thirds and the tritone, the line
     * steps by semitones off them, and it never slides: no four notes a semitone apart one way (the references play none). The bank holds no
     * such slide either. A piece whose chords hold two bars or less (Drift 30) changes root six times in a minute at least; every piece on a
     * line steps by a semitone in a tenth of its moves at least (the references 17-78 %). The density moves with the bank: in a
     * minute, bars of one held note and bars of four notes or more, and four bar figures at least. Each piece plays in a fresh engine
     * (fresh): a piece on its root plays the same whatever the tests before it played */
    {
        static const struct { uint16_t mask; int8_t iv[8]; } BANK[][DK_BL_NBANK] = DK_BL_BANK_TABLE;
        int k, f, i, slide_fig = 0;
        for (f = 0; f < DK_BL_NBANK; f++) {
            const int hits = __builtin_popcount(BANK[DK_GHOST][f].mask);
            int prev = DK_BL_OFF, step_dir = 0, streak = 0;
            for (i = 0; i < hits && i < 8; i++) {
                const int v = BANK[DK_GHOST][f].iv[i], d = prev == DK_BL_OFF || v == DK_BL_OFF ? 0 : v - prev;
                if (v == DK_BL_OFF)
                    continue;
                streak = (d == 1 || d == -1) && d == step_dir ? streak + 1 : (d == 1 || d == -1) ? 1 : 0;
                step_dir = d;
                if (streak >= 3)
                    slide_fig = f + 1;
                prev = v;
            }
        }
        CHECK(!slide_fig, "GHOST's bank figure %d slides four notes a semitone apart", slide_fig);
        for (k = 0; k < EN_NPIECES; k++)
            fresh("ghost", k);
        en_init();
        en_genre(DK_HEAVY);                     /* (the style the tests before left) */
        en_play(1);
    }

    /* the bass reads the new chord on the bar line: on Roots (the root; some phrase starts its fifth or the note under) with Drift at its shortest,
     * the notes in a bar's first beat are in the chord the bar has at its middle, in every style, also in the bars where the chord has just
     * changed */
    {
        int g, p, l, i;
        for (g = 0; g < EN_NGENRE; g++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE], mid_pcs[64];
            uint8_t mid_root[64];
            uint32_t j, b0, notes = 0, stale = 0, changed = 0;
            float t;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(g);
            en_piece_g(g, 0, par, &pool);
            en_piece_pats_g(g, 0, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_set(P_BL_MODE, 1);
            en_set(P_DRIFT, 0);
            en_play(1);
            en_section(EN_CMD_A);               /* (GRIME's intro leaves the bass out) */
            run(2.0f);
            bass_seq_n = 0;
            b0 = en_bars / 16u + 1u;
            memset(mid_root, 0xFF, sizeof mid_root);
            for (t = 0.0f; t < 40.0f; t += 0.02f) {   /* (a step is 100 ms or more) */
                uint32_t bar;
                run(0.02f);
                bar = (en_bars - 1u) / 16u - b0;
                if ((en_bars - 1u) % 16u == 8u && (en_bars - 1u) / 16u >= b0 && bar < 64u) {
                    mid_root[bar] = en_chord_root;
                    mid_pcs[bar] = (uint16_t)(1u << en_chord_root);
                    for (i = 0; i < EN_NPAD; i++)
                        mid_pcs[bar] |= (uint16_t)(1u << (en_chord[i] % 12u));
                }
            }
            for (j = 1; j < 64u; j++)
                changed += mid_root[j] != 0xFF && mid_root[j - 1] != 0xFF && mid_root[j] != mid_root[j - 1];
            for (j = 0; j < bass_seq_n; j++) {   /* (a note on time sounds in its step's tick, so bass_at is its step; a late one is a step on or more) */
                const uint32_t bar = bass_at[j] / 16u - b0, pc = bass_seq[j] % 12u;
                uint32_t fifth;
                if (bass_at[j] / 16u < b0 || bar >= 64u || bass_at[j] % 16u > 3u || mid_root[bar] == 0xFF)
                    continue;
                /* the fifth the line moves to (bl_fifth): the perfect one, or the flat one where the scale has no perfect fifth */
                fifth = pool >> ((mid_root[bar] + 7u - (uint32_t)par[P_ROOT] % 12u + 12u) % 12u) & 1u ? 7u : 6u;
                notes++;
                stale += !(mid_pcs[bar] >> pc & 1u) && pc != (mid_root[bar] + fifth) % 12u &&   /* (a ninth chord's voicing leaves its fifth out) */
                         pc != (mid_root[bar] + 11u) % 12u && pc != (mid_root[bar] + 10u) % 12u;   /* (and the note under the root) */
            }
            printf("%s: %u chord changes, %u notes in a bar's first beat, %u outside its chord\n", DK_GENRE_NAME[g], changed, notes, stale);
            CHECK(changed >= 3u && notes >= 6u && stale == 0u, "%s: %u of %u notes in a bar's first beat outside its chord (%u chord changes)",
                  DK_GENRE_NAME[g], stale, notes, changed);
        }
        en_init();
        en_genre(DK_HEAVY);                     /* (the style the tests before left) */
        en_play(1);
    }

    /* the arrangement by density: HEAVY's part C leaves the hats out. They thin over two bars (the quarters, then none), never muted
     * (the mixer's mute is the player's), and come back the same way in part A; the drop puts them back at once */
    {
        uint32_t out_bars[5], in_bars[5], full;
        int k, blk;
        en_init();
        en_genre(DK_HEAVY);
        en_play(1);
        run(4.0f);
        hat_n = 0;
        for (blk = 0, k = (int)(en_bars / 16u); blk < 4000 && (int)(en_bars / 16u) < k + 2; blk++)
            en_render(buf, 256, 2048);
        full = hat_n;
        en_section(EN_CMD_C);
        for (blk = 0; blk < 4000 && en_part != EN_PART_C; blk++)
            en_render(buf, 256, 2048);
        for (k = 0; k < 5; k++) {
            const uint32_t b = en_bars / 16u;
            hat_n = 0;
            for (blk = 0; blk < 2000 && en_bars / 16u == b; blk++)
                en_render(buf, 256, 2048);
            out_bars[k] = hat_n;
        }
        en_section(EN_CMD_A);
        for (blk = 0; blk < 4000 && en_part != EN_PART_A; blk++)
            en_render(buf, 256, 2048);
        for (k = 0; k < 5; k++) {
            const uint32_t b = en_bars / 16u;
            hat_n = 0;
            for (blk = 0; blk < 2000 && en_bars / 16u == b; blk++)
                en_render(buf, 256, 2048);
            in_bars[k] = hat_n;
        }
        printf("  HEAVY hats a bar: A two bars %u; into C %u %u %u %u %u; back into A %u %u %u %u %u\n", full, out_bars[0], out_bars[1],
               out_bars[2], out_bars[3], out_bars[4], in_bars[0], in_bars[1], in_bars[2], in_bars[3], in_bars[4]);
        CHECK(out_bars[0] > 0u && out_bars[0] <= 4u && out_bars[1] == 0u && out_bars[4] == 0u, "part C thins the hats out over two bars: %u %u",
              out_bars[0], out_bars[1]);
        CHECK(in_bars[0] > 0u && in_bars[0] <= 4u && in_bars[1] > in_bars[0] && in_bars[2] == in_bars[1],
              "part A brings the hats back over two bars: %u %u %u", in_bars[0], in_bars[1], in_bars[2]);
        en_section(EN_CMD_C);
        run(10.0f);
        CHECK(en_trk_quiet >> EN_TR_HATS & 1u, "part C: the hats out (quiet %02x)", en_trk_quiet);
        en_section(EN_CMD_BREAK);
        for (blk = 0; blk < 4000 && en_sec != EN_SEC_BREAK; blk++)
            en_render(buf, 256, 2048);
        en_section(EN_CMD_DROP);
        for (blk = 0; blk < 4000 && en_sec != EN_SEC_GROOVE; blk++)
            en_render(buf, 256, 2048);
        run(0.05f);
        CHECK(en_sec == EN_SEC_GROOVE && !(en_trk_quiet >> EN_TR_HATS & 1u), "the drop brings the hats back at once (part %d, quiet %02x)", en_part,
              en_trk_quiet);
        en_init();
        en_genre(DK_HEAVY);
        en_play(1);
    }

    /* in hand: a snare fingered on the keys, and the composer's snare rests from the next bar while the kick plays on; a bass note played,
     * and the composer's bass line rests; a phrase after the last note both come back */
    {
        uint32_t sn[3], kk[3], bs[3], b;
        int blk, k;
#define TO_BAR() for (b = en_bars / 16u, blk = 0; blk < 4000 && en_bars / 16u == b; blk++) en_render(buf, 256, 2048)
        en_init();
        en_genre(DK_HEAVY);
        en_set(P_BL_MODE, 1);                   /* (a bass line, not the drone: notes to count) */
        en_play(1);
        run(4.0f);
        TO_BAR();
        snare_n = kick_n = bass_n = 0;
        TO_BAR();
        sn[0] = snare_n, kk[0] = kick_n, bs[0] = bass_n;
        en_note(EN_V_DRUM, 1, 1);               /* (lane 1: the snare) */
        en_note(EN_V_DRONE, 45, 1);
        run(0.1f);
        en_note(EN_V_DRONE, 45, 0);
        TO_BAR();
        CHECK(en_hand >> EN_TR_SNARE & 1u && en_hand >> EN_TR_DRONE & 1u && en_hand_lanes == 2u, "in hand: parts %02x, drum lanes %02x", en_hand,
              en_hand_lanes);
        snare_n = kick_n = bass_n = 0;
        TO_BAR();
        sn[1] = snare_n, kk[1] = kick_n, bs[1] = bass_n;
        for (k = 0; k < 6; k++)
            TO_BAR();
        snare_n = kick_n = bass_n = 0;
        TO_BAR();
        TO_BAR();
        sn[2] = snare_n, kk[2] = kick_n, bs[2] = bass_n;
        printf("  in hand: a bar before snares %u kicks %u bass %u; in hand %u %u %u; let go (two bars) %u %u %u\n", sn[0], kk[0], bs[0], sn[1],
               kk[1], bs[1], sn[2], kk[2], bs[2]);
        CHECK(sn[0] > 0u && bs[0] > 0u && sn[1] == 0u && bs[1] == 0u && kk[1] > 0u, "in hand: the composer's snare %u and bass %u rest, the kick %u plays",
              sn[1], bs[1], kk[1]);
        CHECK(en_hand == 0u && sn[2] > 0u && bs[2] > 0u, "a phrase after the last note: back (in hand %02x, snares %u, bass %u)", en_hand, sn[2],
              bs[2]);
        /* recorded drums: the snare fingered is in hand, but the recorded line plays on (its lane never yields) */
        en_take(0u, 1u << EN_TR_KICK | 1u << EN_TR_SNARE | 1u << EN_TR_HATS | 1u << EN_TR_PERC);
        en_note(EN_V_DRUM, 1, 1);
        TO_BAR();
        snare_n = 0;
        TO_BAR();
        CHECK(en_hand >> EN_TR_SNARE & 1u && en_hand_lanes == 0u && snare_n > 0u, "recorded drums: in hand %02x, lanes yielding %02x, snares %u",
              en_hand, en_hand_lanes, snare_n);
#undef TO_BAR
        en_init();
        en_genre(DK_HEAVY);
        en_play(1);
    }

    /* the master bus: the compressor reduces (its meter says so, and the level falls), the limiter holds its ceiling (at -12 dB nothing it puts out
     * passes 0.2512 of the mix's full scale: en_out_peak, before the style's loudness trim and the soft clip), and with both off the sound is
     * unchanged but for the limiter's delay */
    {
        double rms[3] = {0, 0, 0};
        float pk[3] = {0, 0, 0}, grmax = 0.0f, lgmax = 0.0f, lim_out = 0.0f;
        int k, blk, j;
        for (k = 0; k < 3; k++) {          /* 0: off; 1: compressor 10:1 at -30 dB; 2: limiter at -12 dB */
            en_init();
            en_genre(DK_UPDRAFT);          /* (en_init keeps the style: one style for all three, not the last a loop above left) */
            en_set(P_PULSE, 100);
            en_set(P_PAD, 80);
            en_set(P_ACID, 80);
            en_set(P_BASS, 90);
            en_set(P_MC_RATIO, k == 1 ? 6 : 0);
            en_set(P_MC_THR, 0);
            en_set(P_ML_CEIL, k == 2 ? 0 : 100);
            en_play(1);
            for (blk = 0; blk < 1800; blk++) {
                en_render(buf, 256, 2048);
                if (blk < 600)
                    continue;
                if (en_comp_gr > grmax)
                    grmax = en_comp_gr;
                if (en_lim_gr > lgmax)
                    lgmax = en_lim_gr;
                if (k == 2 && en_out_peak > lim_out)
                    lim_out = en_out_peak;
                for (j = 0; j < 512; j++) {
                    const float a2 = (float)(buf[j] < 0 ? -buf[j] : buf[j]);
                    rms[k] += (double)a2 * (double)a2;
                    if (a2 > pk[k])
                        pk[k] = a2;
                }
            }
        }
        CHECK(grmax > 3.0f, "the compressor's meter: %.1f dB", (double)grmax);
        CHECK(rms[1] < 0.6 * rms[0], "10:1 at -30 dB lowers the level (%.3g vs %.3g)", rms[1], rms[0]);
        CHECK(pk[0] > 2.3e6f, "the unlimited mix is loud enough to test with (%.3g)", (double)pk[0]);
        CHECK(lim_out > 0.2f && lim_out < 0.2512f * 1.005f, "the limiter at -12 dB holds: its peak out %.4f (ceiling 0.2512)", (double)lim_out);
        CHECK(lgmax > 1.0f, "the limiter's meter: %.1f dB", (double)lgmax);
        en_init();
        en_play(1);
    }

    /* the mixer: a layer panned hard left is heard on the left; its send at 0 takes it out of the reverb; the middle and 50 leave it as it was.
     * The master folds the low end (under about 150 Hz) to mono, so the pan is measured on the highs: the energy of the first difference. The
     * send is measured on the reverb's tail after Stop (the drums' send to it is small beside the dry drums while they play) */
    {
        double ch[2][4] = {{0}}, tail[4] = {0, 0, 0, 0};
        int32_t pl = 0, pr = 0;
        int k, blk, j;
        for (k = 0; k < 4; k++) {          /* 0: as it is; 1: the drums hard left; 2, 3: the drums centred, the reverb up, the send at 0 and at 50 */
            en_init();
            en_genre(DK_HEAVY);
            en_set(P_PAD, 0);
            en_set(P_BASS, 0);
            en_set(P_ACID, 0);
            en_set(P_CM_LVL, 0);
            en_set(P_NOISE, 0);
            en_set(P_PULSE, 90);
            en_set(P_ECHO, 0);
            en_set(P_REVERB, k >= 2 ? 100 : 0);
            en_set(P_PAN4, k == 1 ? 0 : 50);
            en_set(P_SEND4, k == 2 ? 0 : 50);
            en_play(1);
            for (blk = 0; blk < 1000; blk++) {
                en_render(buf, 256, 2048);
                if (blk < 300)
                    continue;
                for (j = 0; j < 256; j++) {
                    const double l = (double)(buf[2 * j] - pl), r = (double)(buf[2 * j + 1] - pr);
                    ch[0][k] += l * l;
                    ch[1][k] += r * r;
                    pl = buf[2 * j];
                    pr = buf[2 * j + 1];
                }
            }
            en_play(0);
            for (blk = 0; blk < 260; blk++) {    /* the tail: from about 0.1 s after Stop to 1.5 s */
                en_render(buf, 256, 2048);
                for (j = 0; blk >= 20 && j < 512; j++)
                    tail[k] += (double)buf[j] * (double)buf[j];
            }
        }
        CHECK(ch[1][1] < 0.05 * ch[0][1], "drums hard left: the right side's highs %.3g against the left's %.3g", ch[1][1], ch[0][1]);
        CHECK(ch[0][0] > 0.5 * ch[1][0] && ch[1][0] > 0.5 * ch[0][0], "the drums centred are on both sides (highs %.3g, %.3g)", ch[0][0], ch[1][0]);
        CHECK(tail[3] > 0.0 && tail[2] < 0.01 * tail[3],"the drums' send: the reverb's tail after Stop %.3g at send 0, %.3g at send 50", tail[2], tail[3]);
        en_init();
        en_play(1);
    }

    /* sections by style (DK_SECT_TABLE): a GRIME breakdown keeps the kick, a DRILL one the hats, a GHOST one stops the drums; a MINIMAL build
     * takes eight bars, a DRILL one two */
    {
        static const int G[4] = {DK_GRIME, DK_DRILL, DK_GHOST, DK_MINIMAL};
        uint32_t kk[4], hh[4], bt[4];
        int k;
        for (k = 0; k < 4; k++) {
            int blk;
            en_init();
            en_genre(G[k]);
            en_play(1);
            run(3.0f);
            en_section(EN_CMD_BREAK);
            for (blk = 0; blk < 3000 && en_sec != EN_SEC_BREAK; blk++)
                en_render(buf, 256, 2048);
            run(1.0f);
            kick_n = 0;
            hat_n = 0;
            run(5.0f);
            kk[k] = kick_n;
            hh[k] = hat_n;
            en_section(EN_CMD_BUILD);
            for (blk = 0; blk < 3000 && en_sec != EN_SEC_BUILD; blk++)
                en_render(buf, 256, 2048);
            bt[k] = 0;
            for (blk = 0; blk < 12000 && en_sec == EN_SEC_BUILD; blk++, bt[k]++)
                en_render(buf, 256, 2048);
        }
        CHECK(kk[0] > 0u && hh[0] == 0u, "a GRIME breakdown keeps the kick only (kicks %u, hats %u)", kk[0], hh[0]);
        CHECK(kk[1] == 0u && hh[1] > 0u, "a DRILL breakdown keeps the hats only (kicks %u, hats %u)", kk[1], hh[1]);
        CHECK(kk[2] == 0u && hh[2] == 0u, "a GHOST breakdown stops the drums (kicks %u, hats %u)", kk[2], hh[2]);
        CHECK(bt[1] > 0u && bt[3] > 3u * bt[1] && bt[3] < 5u * bt[1], "MINIMAL's 8-bar build is four times DRILL's 2-bar one (%u and %u blocks)", bt[3], bt[1]);
        en_init();
        en_play(1);
    }

    /* the harmony (0.14.14): a dominant in minor, no diminished chords, the genre's harmonic rhythm in bars */
    {
        int k, n, found, mask;
        char t[12];
        en_init();
        en_seed(2);                              /* (1.0.2: a fixed seed, so this check does not depend on how many sounds the tests before it heard) */
        en_play(0);                              /* resting: en_next changes the chord at once */
        en_genre(DK_DRILL);                      /* a dominant in minor (major V), cadences with it */
        en_pool(EN_MODE_POOL[MODE_AEOLIAN]);
        en_set(P_ROOT, 9);                       /* A minor: V is E, its third G (7) or, as a dominant, G# (8) */
        en_set(P_CHORD, EN_CH_TRIAD);
        en_set(P_DRIFT, 60);
        en_regrow();
        run(0.05f);
        for (k = 0, found = 0; k < 300 && !found; k++) {
            en_next();
            run(0.02f);
            found = en_chord_root % 12 == 4;
        }
        for (k = 0, mask = 0; k < en_chord_n; k++)
            mask |= 1 << (en_chord[k] % 12);
        CHECK(found, "DRILL reaches V within 300 chords");
        CHECK(found && (mask & 1 << 8) && !(mask & 1 << 7), "DRILL's V in A minor is E major (pcs %03x)", mask);
        en_genre(DK_MINIMAL);                    /* no raised dominant */
        en_regrow();
        run(0.05f);
        for (k = 0, found = 0; k < 300 && !found; k++) {
            en_next();
            run(0.02f);
            found = en_chord_root % 12 == 4;
        }
        for (k = 0, mask = 0; k < en_chord_n; k++)
            mask |= 1 << (en_chord[k] % 12);
        CHECK(found && (mask & 1 << 7) && !(mask & 1 << 8), "MINIMAL's v in A minor is E minor (pcs %03x)", mask);
        /* no diminished chords: DAYBREAK in C major walked 400 chords lands on B (vii) rarely, and its leading chord is G, not B */
        en_genre(DK_DAYBREAK);
        en_pool(EN_MODE_POOL[MODE_IONIAN]);
        en_set(P_ROOT, 0);
        en_regrow();
        run(0.05f);
        {
            int cnt[12] = {0};
            for (k = 0, n = 0; k < 400; k++) {
                en_next();
                run(0.02f);
                n += en_chord_root % 12 == 11;
                cnt[en_chord_root % 12]++;
            }
            CHECK(n < 40, "vii in C major: %d of 400 chords", n);
            printf("  DAYBREAK in C major, 400 chords by root:");
            for (k = 0; k < 12; k++)
                printf(" %d", cnt[k]);
            printf("\n");
        }
        /* the harmonic rhythm: DAYBREAK changes chord every 2 bars, on the bar; Drift halves and doubles it; the text says so */
        en_genre(DK_DAYBREAK);
        en_pool(EN_MODE_POOL[MODE_AEOLIAN]);
        en_set(P_TEMPO, 120);
        en_set(P_CH_LOOP, 0);
        en_regrow();
        run(0.05f);
        en_play(1);
        {
            int last = -1, nch = 0, odd = 0, prev_bar = -1, gaps_bad = 0;
            for (k = 0; k < 40 * 16; k++) {      /* 40 bars, a sixteenth at a time */
                int sig, bar;
                run(0.125f);
                sig = en_chord[0] | en_chord[1] << 7 | en_chord[2] << 14 | en_chord[3] << 21;
                bar = (int)(en_bars / 16u);
                if (sig != last && last >= 0) {
                    nch++;
                    odd += bar & 1;
                    if (prev_bar >= 0 && bar - prev_bar != 2)
                        gaps_bad++;
                    prev_bar = bar;
                }
                last = sig;
            }
            CHECK(nch >= 17 && nch <= 20, "DAYBREAK: %d chord changes in 40 bars (2 bars a chord)", nch);
            CHECK(odd == 0 && gaps_bad == 0, "DAYBREAK: changes on even bars, two apart (%d odd, %d bad gaps)", odd, gaps_bad);
            printf("  DAYBREAK: %d chord changes in 40 bars\n", nch);
        }
        en_param_text(P_DRIFT, 60, t);
        CHECK(!strcmp(t, "2 bars"), "drift 60 in DAYBREAK: %s", t);
        en_param_text(P_DRIFT, 0, t);
        CHECK(!strcmp(t, "1 bar"), "drift 0 in DAYBREAK: %s", t);
        en_param_text(P_DRIFT, 100, t);
        CHECK(!strcmp(t, "8 bars"), "drift 100 in DAYBREAK: %s", t);
        en_genre(DK_MINIMAL);
        en_param_text(P_DRIFT, 60, t);
        CHECK(!strcmp(t, "16 bars"), "drift 60 in MINIMAL: %s", t);
        /* the progression loop starts from the chord playing: GHOST with Loop 4 plays home, a, b, c, home, a, b, c */
        en_play(0);
        en_genre(DK_GHOST);
        en_pool(EN_MODE_POOL[MODE_AEOLIAN]);
        en_set(P_ROOT, 9);
        en_set(P_CH_LOOP, 2);
        en_regrow();
        run(0.05f);
        {
            int rt[12], bad = 0;
            rt[0] = en_chord_root % 12;
            for (k = 1; k < 12; k++) {
                en_next();
                run(0.02f);
                rt[k] = en_chord_root % 12;
            }
            for (k = 0; k < 8; k++)
                bad += rt[k + 4] != rt[k];
            CHECK(rt[0] == 9 && rt[4] == 9 && rt[8] == 9 && bad == 0, "loop 4: %d %d %d %d | %d %d %d %d | %d %d %d %d", rt[0], rt[1], rt[2], rt[3], rt[4], rt[5], rt[6], rt[7], rt[8], rt[9], rt[10], rt[11]);
            printf("  GHOST loop 4:%d %d %d %d | %d %d %d %d\n", rt[0], rt[1], rt[2], rt[3], rt[4], rt[5], rt[6], rt[7]);
        }
        /* the pieces: BATTLE's pads stab (its pool is Stabs and Hits), and each style's chord loop (its base list's P_CH_LOOP: FOOTWORK and
         * BATTLE loop four chords, the rest two) */
        {
            static int16_t pp[P_NPARAMS];
            uint16_t pl;
            int nstab = 0;
            for (k = 0; k < 10; k++) {
                en_piece_g(DK_BATTLE, k, pp, &pl);
                nstab += (0x2E7140u >> pp[P_PADTONE]) & 1u;   /* Stabs 6, Dub 8, Pings 12, Hits 13, Rave 14, Wurli 17, Mallet 18, Brass 19, Pluck 21 */
            }
            CHECK(nstab >= 6, "BATTLE pieces with a stabbing pad: %d of 10", nstab);
            en_piece_g(DK_FOOTWORK, 0, pp, &pl);
            CHECK(pp[P_CH_LOOP] == 2, "FOOTWORK piece 1 loop: %d", pp[P_CH_LOOP]);
            en_piece_g(DK_BATTLE, 0, pp, &pl);
            CHECK(pp[P_CH_LOOP] == 2, "BATTLE piece 1 loop: %d", pp[P_CH_LOOP]);
            en_piece_g(DK_HEAVY, 0, pp, &pl);
            CHECK(pp[P_CH_LOOP] == 1, "HEAVY piece 1 loop: %d", pp[P_CH_LOOP]);
            en_piece_g(DK_ROOTS, 0, pp, &pl);
            CHECK(pp[P_CH_LOOP] == 1, "ROOTS piece 1 loop: %d", pp[P_CH_LOOP]);
        }
        en_init();
        en_play(1);
    }

    /* the intro: from Play, en_intro_k climbs to 1 over its length and the engine is quiet but for the pad at first */
    {
        float k0, k1, k2;
        double s0, e_early, e_late;
        en_init();
        en_play(0);
        en_intro(4);
        en_regrow();
        en_set(P_PULSE, 90);
        en_set(P_PAD, 20);
        en_play(1);
        run(0.1f);
        s0 = (double)sum2;
        run(0.4f);
        e_early = (double)sum2 - s0;                 /* the first half second: the pad alone */
        k0 = en_intro_k;
        run(1.5f);
        k1 = en_intro_k;
        run(2.5f);
        k2 = en_intro_k;
        s0 = (double)sum2;
        run(0.4f);
        e_late = (double)sum2 - s0;                  /* everything in */
        CHECK(k0 > 0.05f && k0 < 0.25f && k1 > 0.4f && k1 < 0.6f && k2 >= 1.0f, "intro clock: %.2f %.2f %.2f", (double)k0, (double)k1, (double)k2);
        CHECK(e_late > 4.0 * e_early, "intro: the first half second's energy %.4f, after it %.4f", e_early, e_late);
        printf("  intro: energy %.4f early, %.4f in\n", e_early, e_late);
        en_intro(0);
        run(0.1f);
        CHECK(en_intro_k >= 1.0f, "intro off: %.2f", (double)en_intro_k);
        en_init();
        en_play(1);
    }

    /* the pluck's line (the Pluck steps page): steps set, read back, packed into 12 bytes and unpacked; frozen, it survives a new piece and plays as written */
    {
        uint8_t b[12], c[12];
        int i, ok = 1;
        en_init();
        en_play(0);
        en_genre(DK_GHOST);
        en_set(P_TEMPO, 120);
        en_set(P_CM_LVL, 60);
        en_set(P_CM_RATE, 3);
        en_set(P_CM_LOOP, 2);
        en_set(P_CM_VU, 100);
        en_set(P_CM_LOCK, 1);
        for (i = 0; i < 16; i++)   /* a level by step: 3 . 2 . 3 1 2 . 3 . 2 . 3 1 2 . : ten notes a bar */
            en_pluck_step(i, (i * 5) % 12, i % 4 == 0 ? 3 : i % 4 == 2 ? 2 : i % 8 == 5 ? 1 : 0);
        run(0.05f);
        for (i = 0; i < 16; i++)
            ok &= en_cm_rung[i] == (i * 5) % 12 && en_cm_lvl[i] == (i % 4 == 0 ? 3 : i % 4 == 2 ? 2 : i % 8 == 5 ? 1 : 0);
        CHECK(ok, "pluck steps read back");
        CHECK(en_pluck_pack(b) == 1, "pluck line packs");
        en_regrow();                             /* a new piece: frozen, the line stays */
        run(0.05f);
        en_pluck_pack(c);
        CHECK(!memcmp(b, c, 12), "pluck line kept through regrow");
        for (i = 0; i < 16; i++)
            en_pluck_step(i, 0, 0);
        run(0.05f);
        CHECK(en_pluck_pack(c) == 0, "pluck line cleared");
        en_pluck_unpack(b);
        run(0.05f);
        en_pluck_pack(c);
        CHECK(!memcmp(b, c, 12), "pluck line unpacked");
        cm_on_n = 0;
        en_section(EN_CMD_B);                   /* (GHOST's part A leaves the pluck out) */
        en_play(1);
        run(0.3f);
        cm_on_n = 0;
        run(60.0f / 120.0f * 4.0f * 4.0f);     /* four bars at 120 */
        CHECK(cm_on_n >= 36 && cm_on_n <= 44, "frozen line: %d notes in four bars (ten a bar written)", cm_on_n);
        printf("  pluck steps: %d notes in four bars\n", cm_on_n);
        en_set(P_CM_LOCK, 0);
        en_init();
        en_play(1);
    }

    /* a breakdown in a style whose pads all stab (BATTLE: Stabs and Hits): the stabs go on through it */
    {
        float lv = 0.0f;
        uint32_t pad0;
        int i;
        en_init();
        en_play(0);
        en_genre(DK_BATTLE);
        en_set(P_MIDI, 1);
        en_regrow();
        en_play(1);
        run(3.0f);
        en_section(EN_CMD_BREAK);
        run(2.5f);                               /* (the break arrives on the bar) */
        pad0 = pad_n;                            /* the stabs' MIDI notes, from here (0x90) */
        for (i = 0; i < 80; i++) {              /* (eight seconds: the stabs' count rides the random numbers the tests before leave) */
            run(0.1f);
            if (en_sec == EN_SEC_BREAK && en_pad_level > lv)
                lv = en_pad_level;
        }
        CHECK(en_sec == EN_SEC_BREAK && lv > 0.05f && pad_n > pad0 + 2, "BATTLE breakdown: the pad's level %.3f, %u stabs (section %d)", (double)lv, pad_n - pad0, en_sec);
        printf("  BATTLE breakdown: pad level %.2f\n", (double)lv);
        en_init();
        en_play(1);
    }

    /* the pluck on MIDI channel 2: every note-on gets one note-off, with a plain sound and with a DX voice, and Stop lets go of all */
    {
        int snd, i, worst = 0, ons[2];
        for (snd = 0; snd < 2; snd++) {
            en_init();
            en_play(0);
            en_genre(DK_HEAVY);
            en_set(P_CM_LVL, 60);
            en_set(P_CM_DENS, 90);
            en_set(P_CM_DEC, snd ? 80 : 40);
            en_set(P_CM_SND, snd ? 12 : 1);          /* 12: the first DX voice */
            en_regrow();
            cm_on_n = cm_off_n = 0;
            memset(cm_bal, 0, sizeof cm_bal);
            en_play(1);
            run(8.0f);
            CHECK(cm_on_n >= 12, "pluck notes out (%s): %d", snd ? "DX" : "plain", cm_on_n);
            CHECK(cm_off_n <= cm_on_n && cm_on_n - cm_off_n <= 8, "pluck notes sounding at once (%s): %d", snd ? "DX" : "plain", cm_on_n - cm_off_n);
            en_play(0);
            run(0.1f);
            for (i = 0; i < 128; i++)
                if (cm_bal[i] != 0)
                    worst = cm_bal[i];
            CHECK(cm_on_n == cm_off_n && worst == 0, "pluck note-offs (%s): %d on, %d off, a note left at %d", snd ? "DX" : "plain", cm_on_n, cm_off_n, worst);
            ons[snd] = cm_on_n;
        }
        printf("  pluck on MIDI: %d plain notes, %d DX notes, all let go\n", ons[0], ons[1]);
        en_init();
        en_play(1);
    }

    /* the drum spine: a refill's kick, snare and clap are one written pairing (the same slot 0, 1, 2 or 4 of one of the style's pieces), the
     * breath has no clap, hats or open hat, en_pat_top keeps lanes 0-2 and is en_pat_roll's top, a share of 0 gives only written figures, and
     * a drumless style stays drumless at any share */
    {
        static const dk_pat_t FIG[] = DK_PAT_TABLE;
        static const uint8_t PAIR_SLOT[4] = {0, 1, 2, 4}, LEN[EN_NLANE] = {8, 4, 4, 8, 4, 8};
        int g, slot, i, q, l, k, unpaired = 0, breath = 0, top_moved = 0, top_differs = 0, unwritten = 0, drums = 0;
        uint32_t seed;
        for (g = 0; g < EN_NGENRE; g++) {
            uint16_t pats[EN_NPIECES][EN_NPAT][EN_NLANE];
            const uint16_t *list[EN_NLANE];
            list[0] = FIG[g].k, list[1] = FIG[g].s, list[2] = FIG[g].c, list[3] = FIG[g].h, list[4] = FIG[g].o, list[5] = FIG[g].p;
            for (i = 0; i < EN_NPIECES; i++)
                en_piece_pats_g(g, i, pats[i]);
            for (seed = 0; seed < 500u; seed++) {
                uint16_t out[EN_NLANE], top[EN_NLANE] = {0xA5A5, 0x5A5A, 0x1234, 0, 0, 0};
                for (slot = 0; slot < EN_NPAT; slot++) {
                    int found = 0;
                    en_pat_roll(g, slot, 60, seed * 7u + (uint32_t)slot, out);
                    for (i = 0; i < EN_NPIECES && !found; i++)
                        for (q = 0; q < 4 && !found; q++) {
                            const uint16_t *w = pats[i][PAIR_SLOT[q]];
                            found = out[0] == w[0] && (slot == 5 || out[1] == w[1]) && (slot == 3 || out[2] == w[2]);
                        }
                    unpaired += !found;
                    if (slot == 3)
                        breath += out[2] || out[3] || out[4];
                    if (DK_DRUMLESS >> g & 1u)
                        drums += out[0] || out[1] || out[2] || out[3] || out[4] || out[5];
                }
                en_pat_top(g, 60, seed, top);
                top_moved += top[0] != 0xA5A5 || top[1] != 0x5A5A || top[2] != 0x1234;
                en_pat_roll(g, 0, 60, seed, out);
                top_differs += out[3] != top[3] || out[4] != top[4] || out[5] != top[5];
                en_pat_roll(g, 1, 0, seed, out);
                for (l = 3; l < EN_NLANE; l++) {
                    int written = 0;
                    for (k = 0; k < LEN[l]; k++)
                        written |= out[l] == list[l][k];
                    unwritten += !written;
                }
            }
        }
        CHECK(!unpaired, "drum spine: %d refills whose kick, snare and clap are no written pairing", unpaired);
        CHECK(!breath, "drum spine: %d breath refills with a clap, hats or open hat", breath);
        CHECK(!top_moved, "drum spine: en_pat_top changed lanes 0-2 %d times", top_moved);
        CHECK(!top_differs, "drum spine: en_pat_roll's top differs from en_pat_top's %d times", top_differs);
        CHECK(!unwritten, "drum spine: %d top lanes at a share of 0 not one of the style's figures", unwritten);
        CHECK(!drums, "drum spine: %d refills of a drumless style with drums", drums);
    }

    /* the black keys' own effects, in HEAVY and in ROOTS. SUB OUT: the low band (the output's mid under ~70 Hz) gone while held, still gone
     * from the release to the next beat, back on that beat. SPIRAL: held long while playing, the output stays bounded (no NaN, the limiter
     * not slammed); held with the music stopped, the echo sustains itself where it would die, under its soft limit; let go, it dies. SPLASH:
     * a hand-played snare or clap leaves a far louder reverb tail; a kick, a hat or a perc the same tail as without it. */
    {
        static const int G[2] = {DK_HEAVY, DK_ROOTS};
        static const float SPIRAL_GR[2] = {7.3f, 6.7f};   /* dB: each first piece's limiter under SPIRAL (6.8, 6.2) and half a dB */
        int gi;
        for (gi = 0; gi < 2; gi++) {
            const int g = G[gi];
            float lo0, lo1, lo_wait, lo_back;
            int beat_blk;
            en_init();
            en_genre(g);
            en_play(1);
            run(8.0f);
            lo0 = lo_rms(2.0f);
            en_fx(1ull << FX_SUBOUT);
            lo_rms(0.05f);
            lo1 = lo_rms(2.0f);
            while (en_drum_pos % 4u != 1u)      /* let go early in a beat: most of a beat to wait */
                en_render(buf, 64, 2048);
            en_fx(0);
            sub_release(&lo_wait, &lo_back, &beat_blk);
            printf("  %s SUB OUT: low band %.4f, held %.4f, let go before the beat %.4f, the beat after %.4f (beat %d blocks after)\n", en_genre_name(g),
                   (double)lo0, (double)lo1, (double)lo_wait, (double)lo_back, beat_blk);
            CHECK(lo0 > 0.003f && lo1 < 0.2f * lo0, "%s SUB OUT held: low band %.4f of %.4f", en_genre_name(g), (double)lo1, (double)lo0);
            CHECK(lo_wait < 0.3f * lo0, "%s SUB OUT let go: the low band waits for the beat (%.4f of %.4f)", en_genre_name(g), (double)lo_wait, (double)lo0);
            CHECK(lo_back > 0.4f * lo0, "%s SUB OUT let go: the low band back on the beat (%.4f of %.4f)", en_genre_name(g), (double)lo_back, (double)lo0);
            CHECK(beat_blk > 2, "%s SUB OUT let go: released %d blocks before the beat", en_genre_name(g), beat_blk);
        }
        for (gi = 0; gi < 2; gi++) {
            const int g = G[gi];
            float r0, r1, gr = 0.0f, tail[2], fall, tgr = 0.0f;
            int sp, blk, k;
            en_init();
            load_piece(g, 0);                    /* (the style's first piece, not the settings the tests above left) */
            en_play(1);
            run(6.0f);
            sum2 = 0.0f;
            run(4.0f);
            r0 = sqrtf(sum2 / (4.0f * 44100.0f * 2.0f));
            en_fx(1ull << FX_SPIRAL);
            bad = 0;
            peak = 0.0f;
            for (blk = 0; blk < 30 * 172; blk++) {   /* 30 s held */
                en_render(buf, 256, 2048);
                if (en_lim_gr > gr)
                    gr = en_lim_gr;
            }
            sum2 = 0.0f;
            run(4.0f);
            r1 = sqrtf(sum2 / (4.0f * 44100.0f * 2.0f));
            en_fx(0);
            printf("  %s SPIRAL held 30 s playing: rms %.3f before, %.3f at the end, peak %.3f, the limiter at most %.1f dB\n", en_genre_name(g), (double)r0,
                   (double)r1, (double)peak, (double)gr);
            CHECK(!bad && r1 < 2.0f * r0 && gr < SPIRAL_GR[gi], "%s SPIRAL held 30 s: rms %.3f (before %.3f), limiter %.1f dB, %d bad", en_genre_name(g), (double)r1,
                  (double)r0, (double)gr, bad);
            for (sp = 0; sp < 2; sp++) {        /* the music stopped under it: the echo alone */
                en_init();
                en_genre(g);
                en_play(1);
                run(6.0f);
                en_fx(sp ? 1ull << FX_SPIRAL : 0ull);
                run(4.0f);
                en_play(0);
                run(16.0f);
                sum2 = 0.0f;
                peak = 0.0f;
                for (k = 0; k < 40; k++) {     /* the limiter's most on the echo alone, read every 0.1 s */
                    run(0.1f);
                    if (sp && en_lim_gr > tgr)
                        tgr = en_lim_gr;
                }
                tail[sp] = sqrtf(sum2 / (4.0f * 44100.0f * 2.0f));
                en_fx(0);
            }
            run(6.0f);
            sum2 = 0.0f;
            run(2.0f);
            fall = sqrtf(sum2 / (2.0f * 44100.0f * 2.0f));
            printf("  %s SPIRAL, the music stopped: echo after 16 s %.4f without, %.4f held (the limiter at most %.1f dB); 6 s after letting go %.4f\n",
                   en_genre_name(g), (double)tail[0], (double)tail[1], (double)tgr, (double)fall);
            CHECK(tail[1] > 0.01f && tail[1] > 8.0f * tail[0] && tgr < 6.0f, "%s SPIRAL sustains under its limit: %.4f held, %.4f without, the limiter %.1f dB",
                  en_genre_name(g), (double)tail[1], (double)tail[0], (double)tgr);
            CHECK(fall < 0.25f * tail[1], "%s SPIRAL let go: the echo falls back (%.4f, held %.4f)", en_genre_name(g), (double)fall, (double)tail[1]);
        }
        for (gi = 0; gi < 2; gi++) {
            static const int LANE[5] = {1, 2, 0, 3, 5};   /* snare, clap; kick, hat, perc */
            const int g = G[gi];
            float t[5][2];
            int li, sp;
            en_init();
            en_genre(g);
            en_play(0);
            en_set(P_ECHO, 0);                  /* (the reverb's tail alone: no echoes of the hit) */
            run(30.0f);
            for (li = 0; li < 5; li++)
                for (sp = 0; sp < 2; sp++) {
                    run(8.0f);
                    en_fx(sp ? 1ull << FX_SPLASH : 0ull);
                    run(0.02f);
                    en_note(EN_V_DRUM, LANE[li], 1);
                    run(0.4f);                  /* the hit itself */
                    sum2 = 0.0f;
                    run(1.6f);                  /* its tail */
                    t[li][sp] = sqrtf(sum2 / (1.6f * 44100.0f * 2.0f));
                    en_fx(0);
                }
            printf("  %s SPLASH tails (without, held): snare %.4f %.4f, clap %.4f %.4f, kick %.4f %.4f, hat %.4f %.4f, perc %.4f %.4f\n", en_genre_name(g),
                   (double)t[0][0], (double)t[0][1], (double)t[1][0], (double)t[1][1], (double)t[2][0], (double)t[2][1], (double)t[3][0],
                   (double)t[3][1], (double)t[4][0], (double)t[4][1]);
            for (li = 0; li < 2; li++)
                CHECK(sqrtf(t[li][1] * t[li][1] - t[li][0] * t[li][0]) > fmaxf(t[li][0], 0.0005f), "%s SPLASH: lane %d's tail %.4f held, %.4f without",
                      en_genre_name(g), LANE[li], (double)t[li][1], (double)t[li][0]);
            for (li = 2; li < 5; li++)
                CHECK(t[li][1] < 1.25f * t[li][0] + 0.0001f, "%s SPLASH: lane %d stays dry: tail %.4f held, %.4f without", en_genre_name(g), LANE[li],
                      (double)t[li][1], (double)t[li][0]);
        }
        en_fx(0);
        en_init();
        en_play(1);
        run(1.0f);
    }
    /* the four kits of DARK-1 1.0.2: bounded and heard */
    en_init();
    en_play(1);
    for (i = 14; i < EN_NKIT; i++) {
        en_set(P_KIT_KICK, i);
        en_set(P_KIT_SNARE, i);
        en_set(P_KIT_HAT, i);
        en_set(P_KIT_PERC, i);
        en_set(P_TEMPO, 175);
        peak = 0.0f;
        run(4.0f);
        CHECK(!bad && peak < 0.9f && peak > 0.05f, "kit %d: peak %f", i, (double)peak);
    }
    /* the black keys' ring effects (black-keys plan, lane 1). Each sounds at its own mix in a breakdown and in ROOTS' first piece (a shared
     * variable once broke them in every breakdown) */
    {
        static const int FX[13] = {FX_RPT4, FX_RPT8, FX_RPT16, FX_RPT16T, FX_REV, FX_STOP, FX_SPIN, FX_BRAKE, FX_HALF, FX_FREEZE, FX_RVSWELL, FX_SCATTER, FX_SCRATCH};
        int ctx, k, quiet = 0, off = 0, moved = 0;
        for (ctx = 0; ctx < 2; ctx++) {
            en_init();
            en_root(0x5EEDF00DCAFEull);
            if (ctx == 1)
                load_piece(DK_ROOTS, 0);
            en_play(1);
            run(3.0f);
            if (ctx == 0) {
                int blk;
                en_section(EN_CMD_BREAK);
                for (blk = 0; blk < 3000 && en_sec != EN_SEC_BREAK; blk++)
                    en_render(buf, 256, 2048);
                run(2.0f);
            }
            for (k = 0; k < 13; k++) {
                const float beat = 4.0f * en_ring_probe(6);
                float tgt;
                int mode;
                frames_peak = 0.0f;
                en_fx(FXB(FX[k]));
                frames((int)(0.5f * beat));
                mode = (int)en_ring_probe(0);
                tgt = FX[k] == FX_RVSWELL ? 0.3f + 0.007f * (float)EN_FXS_DEF[EN_FXS_RV_MIX] : 1.0f;
                if (mode == RING_LIVE || fabsf(en_ring_probe(2) - tgt) > 0.001f || fabsf(en_ring_probe(1) - tgt) > 0.05f) {
                    printf("  %s %s: mode %d, target %.2f, mix %.2f\n", ctx ? "ROOTS" : "break", EN_FX_NAME[FX[k]], mode, (double)en_ring_probe(2), (double)en_ring_probe(1));
                    off++;
                }
                if (frames_peak < 0.001f) {
                    printf("  %s %s: silent (peak %.4f)\n", ctx ? "ROOTS" : "break", EN_FX_NAME[FX[k]], (double)frames_peak);
                    quiet++;
                }
                en_fx(0);
                frames((int)(2.0f * beat));
                moved += ctx == 0 && en_sec != EN_SEC_BREAK;
            }
        }
        CHECK(!off, "ring effects at their own mix in a breakdown and in ROOTS: %d off", off);
        CHECK(!quiet, "ring effects in a breakdown and in ROOTS: %d silent", quiet);
        CHECK(!moved, "the breakdown held through the ring effects' test (%d left it)", moved);
    }
    /* a repeat starts at the press, its slice the last whole step of its grid (1/4: the quarter that ended before the press), and each time
     * round starts on a grid line */
    {
        static const int RP[4] = {FX_RPT4, FX_RPT8, FX_RPT16, FX_RPT16T};
        static const float STEPS[4] = {4.0f, 2.0f, 1.0f, 2.0f / 3.0f};
        int k, late = 0, slice = 0, loop = 0;
        en_init();
        en_root(0x5EEDF00DCAFEull);
        en_play(1);
        run(2.0f);
        for (k = 0; k < 4; k++) {
            const float six = en_ring_probe(6), unit = STEPS[k] * six;
            float now, start, len;
            int waited = 0;
            until_step(5 + 4 * (k & 1), 0.4f);
            en_fx(FXB(RP[k]));
            while (waited < 1024 && (int)en_ring_probe(0) != RING_RPT) {
                frames(16);
                waited += 16;
            }
            now = en_ring_probe(5);
            start = now - en_ring_probe(3);
            len = en_ring_probe(4);
            late += waited > 256;
            if (fabsf(len - unit) > 1.0f || grid_off(start, unit) > 3.0f || start + len > now - (float)waited + 3.0f || start + len < now - (float)waited - unit) {
                printf("  %s: press at %.0f, slice %.0f .. %.0f (a step %.0f)\n", EN_FX_NAME[RP[k]], (double)(now - (float)waited), (double)start, (double)(start + len), (double)unit);
                slice++;
            }
            frames((int)(1.5f * unit));
            loop += grid_off(en_ring_probe(5) - en_ring_probe(9), unit) > 3.0f;
            en_fx(0);
            frames((int)(8.0f * six));
        }
        CHECK(!late, "repeats start at the press: %d waited", late);
        CHECK(!slice, "repeats loop the last whole step of their grid: %d off", slice);
        CHECK(!loop, "repeats start each time round on a grid line: %d off", loop);
    }
    /* SPIN BK and BRAKE: one for each press, however long it is held (2 bars here), silent once spent, back on the grid when let go */
    {
        static const int VF[2] = {FX_SPIN, FX_BRAKE};
        int k;
        for (k = 0; k < 2; k++) {
            float six, begun, back;
            en_init();
            en_root(0x5EEDF00DCAFEull);
            en_play(1);
            run(2.0f);
            six = en_ring_probe(6);
            begun = en_ring_probe(8);
            en_fx(FXB(VF[k]));
            frames((int)(24.0f * six));
            frames_peak = 0.0f;
            frames((int)(8.0f * six));
            CHECK(en_ring_probe(8) - begun == 1.0f, "%s held 2 bars: begun %.0f times", EN_FX_NAME[VF[k]], (double)(en_ring_probe(8) - begun));
            CHECK(en_ring_probe(7) == 1.0f && frames_peak < 0.001f, "%s held 2 bars: spent and silent at the end (peak %.4f)", EN_FX_NAME[VF[k]], (double)frames_peak);
            en_fx(0);
            frames((int)(1.2f * six));
            back = en_ring_probe(2);
            frames_peak = 0.0f;
            frames((int)(4.0f * six));
            CHECK(back == 0.0f && frames_peak > 0.01f, "%s let go: the music back within a sixteenth (target %.1f, peak %.3f)", EN_FX_NAME[VF[k]], (double)back, (double)frames_peak);
        }
    }
    /* TAPESTP: winds down at once; let go mid-beat, the music comes back on the next beat; let go on the beat, at once */
    {
        int guard = 0, pos = -1;
        float st = -1.0f;
        en_init();
        en_root(0x5EEDF00DCAFEull);
        en_play(1);
        run(2.0f);
        until_step(1, 0.5f);
        en_fx(FXB(FX_STOP));
        frames(256);
        CHECK((int)en_ring_probe(0) == RING_STOP, "tape stop at the press (mode %d)", (int)en_ring_probe(0));
        until_step(6, 0.5f);
        en_fx(0);
        while (guard++ < 2000 && en_ring_probe(2) > 0.0f) {
            pos = en_drum_pos;
            st = en_ring_probe(5) - (float)en_drum_pos * en_ring_probe(6);
            frames(16);
        }
        pos = en_drum_pos;
        st = en_ring_probe(5) - (float)en_drum_pos * en_ring_probe(6);
        CHECK(pos == 8 && st <= 16.0f, "tape stop let go mid-beat: back on the next beat (step %d, %.0f samples in)", pos, (double)st);
        until_step(13, 0.5f);
        en_fx(FXB(FX_STOP));
        until_step(0, 0.0f);
        en_fx(0);
        frames(256);
        CHECK(en_ring_probe(2) == 0.0f && en_drum_pos == 0, "tape stop let go on the beat: back at once (target %.1f, step %d)", (double)en_ring_probe(2), en_drum_pos);
        frames(4096);
    }
    /* FREEZE: its grains pick from a stream of their own, so the notes after it are the same as without it. The engine forks: the child
     * holds FREEZE, the parent does not, both from the same state */
    {
        uint32_t h[2] = {0, 1};
        int fd[2];
        pid_t pid;
        en_init();
        en_root(0x5EEDF00DCAFEull);
        en_play(1);
        run(3.0f);
        fflush(stdout);
        if (pipe(fd) == 0 && (pid = fork()) >= 0) {
            const int k = pid == 0;
            if (k)
                en_fx(FXB(FX_FREEZE));
            run(2.0f);
            en_fx(0);
            run(0.5f);
            midi_hash = 2166136261u;
            midi_hashing = 1;
            run(8.0f);
            midi_hashing = 0;
            if (k) {
                if (write(fd[1], &midi_hash, sizeof midi_hash) != (ssize_t)sizeof midi_hash)
                    _exit(1);
                _exit(0);
            }
            h[0] = midi_hash;
            if (read(fd[0], &h[1], sizeof h[1]) != (ssize_t)sizeof h[1])
                h[1] = ~h[0];
            waitpid(pid, NULL, 0);
            close(fd[0]);
            close(fd[1]);
        }
        CHECK(h[0] == h[1], "FREEZE leaves the notes after it as they were (%08x, %08x)", h[0], h[1]);
    }
    /* the auto-DJ's moves give way to the player's ring effect: a TAPESTOP drop's stop never takes a repeat held over it */
    {
        int g, k, found = 0, blk, mode = -1;
        for (g = 0; g < EN_NGENRE && !found; g++) {
            en_init();
            en_root(0x5EEDF00DCAFEull);
            en_genre(g);
            en_play(1);
            run(1.0f);
            en_section(EN_CMD_BREAK);
            for (blk = 0; blk < 3000 && en_sec != EN_SEC_BREAK; blk++)
                en_render(buf, 256, 2048);
            for (k = 0; k < 40 && en_drop_move != EN_DM_TAPESTOP; k++) {
                en_moves_reroll();
                run(0.02f);
            }
            found = en_drop_move == EN_DM_TAPESTOP;
        }
        CHECK(found, "a style with a TAPESTOP drop");
        if (found) {
            en_section(EN_CMD_BUILD);
            for (blk = 0; blk < 20000 && !(en_sec == EN_SEC_BUILD && en_sec_bars == 1); blk++)
                frames(16);
            until_step(4, 0.2f);
            en_fx(FXB(FX_RPT8));
            until_step(12, 0.2f);
            mode = (int)en_ring_probe(0);
            en_fx(0);
            run(0.1f);                           /* (rendered, so the release is taken before en_init drops what is queued) */
            CHECK(en_sec == EN_SEC_BUILD && mode == RING_RPT, "a repeat held over a TAPESTOP drop's last half bar keeps the ring (section %d, mode %d)", en_sec, mode);
        }
    }
    en_init();
    en_play(1);
    run(1.0f);

    /* the amen's feel (UPDRAFT): its ghost snares, written and random, about 2-5 a bar and late by 10-25 ms; the four-bar figure moves the
     * snare's pattern on the 2nd and 4th bars, so a bar is nearer the bar four on than the next. GHOST's ghosts stay with the snare, and
     * its snare keeps one pattern. */
    {
        static const int G[2] = {DK_UPDRAFT, DK_GHOST};
        int k, p, l, nb;
        for (k = 0; k < 2; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            uint8_t src[96];
            uint32_t h0, bar_last = 0, next_diff = 0, four_diff = 0, n = 0;
            float t, late_ms, per_bar;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(G[k]);
            en_piece_g(G[k], 0, par, &pool);
            en_piece_pats_g(G[k], 0, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_set(P_DD_CHANGE, 0);
            en_set(P_DD_MUTATE, 0);
            en_set(P_DD_EVERY, 0);
            en_play(1);
            en_section(EN_CMD_A);
            run(2.0f);
            h0 = en_ghost_hits;
            en_ghost_late = 0;
            for (nb = 0, t = 0.0f; t < 150.0f && nb < 96; t += 0.02f) {   /* the snare's pattern mid-bar, bar after bar */
                const uint32_t bar = (en_bars - 1u) / 16u;
                run(0.02f);
                if ((en_bars - 1u) % 16u == 8u && bar != bar_last) {
                    bar_last = bar;
                    src[nb++] = en_lane_src[1];   /* (the snare: drums/sequencer.inc L_SNARE) */
                }
            }
            for (p = 4; p < nb; p++, n++) {
                next_diff += src[p] != src[p - 1];
                four_diff += src[p] != src[p - 4];
            }
            per_bar = (float)(en_ghost_hits - h0) / (float)(nb ? nb : 1);
            late_ms = en_ghost_hits > h0 ? (float)en_ghost_late / (float)(en_ghost_hits - h0) * (1000.0f / EN_SR) : 0.0f;
            if (G[k] == DK_UPDRAFT)
                CHECK(nb >= 24 && per_bar >= 2.0f && per_bar <= 5.0f && late_ms >= 10.0f && late_ms <= 25.0f && next_diff * 10u > n * 4u &&
                      four_diff < next_diff,
                      "UPDRAFT: %.1f ghost snares a bar, late %.1f ms; the snare's pattern changes on %u of %u bars, against the bar four on %u",
                      (double)per_bar, (double)late_ms, next_diff, n, four_diff);
            else
                CHECK(nb >= 24 && late_ms == 0.0f && next_diff == 0u, "GHOST: ghosts with the snare (%.1f ms), the snare on one pattern (%u changes)",
                      (double)late_ms, next_diff);
        }
    }

    /* the slow clock (UPDRAFT): at the same tempo as GHOST, the bass's phrase is eight fast bars, not four (a phrase's first note is its
     * drop note), and its notes fall on the even sixteenths of the fast bar */
    {
        static const int G[2] = {DK_UPDRAFT, DK_GHOST};
        int k, p, l;
        for (k = 0; k < 2; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            uint32_t d0, b0, fast_bars, odd = 0, n;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(G[k]);
            en_piece_g(G[k], 0, par, &pool);
            en_piece_pats_g(G[k], 0, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_set(P_TEMPO, 160);
            en_set(P_HUMAN, 0);                  /* (each note on its step: bass_at its sixteenth) */
            en_set(P_MIDI, 1);
            en_play(1);
            en_section(EN_CMD_A);
            run(2.0f);
            d0 = en_bl_drops;
            b0 = en_bars;
            bass_seq_n = 0;
            run(96.0f);                          /* (64 bars at 160) */
            fast_bars = (en_bars - b0) / 16u;
            for (n = 0; n < bass_seq_n; n++)
                odd += bass_at[n] & 1u;
            if (G[k] == DK_UPDRAFT)
                CHECK(fast_bars >= 60u && (en_bl_drops - d0) * 8u >= fast_bars - 16u && (en_bl_drops - d0) * 8u <= fast_bars + 16u && odd == 0u && bass_seq_n > fast_bars / 2u,
                      "UPDRAFT's slow bass: %u phrases in %u fast bars (one in 8 wanted), %u of %u notes on odd sixteenths",
                      en_bl_drops - d0, fast_bars, odd, bass_seq_n);
            else
                CHECK(fast_bars >= 60u && (en_bl_drops - d0) * 4u >= fast_bars - 8u && (en_bl_drops - d0) * 4u <= fast_bars + 8u,
                      "GHOST's bass: %u phrases in %u fast bars (one in 4 wanted)", en_bl_drops - d0, fast_bars);
        }
    }

    /* UPDRAFT's ride and phrase-end edits: the closed hat leaves its open hat ringing, and its fills pick STUTTER, ROLL and the kick out.
     * GHOST's closed hat chokes its open hat, and its fills never pick them. A fill every bar, by the style's weights. */
    {
        static const int G[2] = {DK_UPDRAFT, DK_GHOST};
        int k, p, l;
        for (k = 0; k < 2; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            uint32_t k0[10], chokes0, nb = 0, bar_last = 0, kd[10];
            float t;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(G[k]);
            en_piece_g(G[k], 0, par, &pool);
            en_piece_pats_g(G[k], 0, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_set(P_DD_CHANGE, 0);
            en_set(P_DD_MUTATE, 0);
            en_set(P_DD_EVERY, 0);
            en_play(1);
            en_section(EN_CMD_A);
            run(2.0f);
            for (p = 0; p < 10; p++)
                k0[p] = en_fill_kinds[p];
            chokes0 = en_ohat_chokes;
            for (t = 0.0f; t < 150.0f && nb < 72; t += 0.02f) {   /* a fill asked for mid-bar: the next bar is one */
                const uint32_t bar = (en_bars - 1u) / 16u;
                run(0.02f);
                if ((en_bars - 1u) % 16u == 8u && bar != bar_last) {
                    bar_last = bar;
                    nb++;
                    en_fill_next();
                }
            }
            for (p = 0; p < 10; p++)
                kd[p] = en_fill_kinds[p] - k0[p];
            if (G[k] == DK_UPDRAFT)
                CHECK(nb >= 64 && kd[8] > 0u && kd[9] > 0u && kd[6] > 0u && en_ohat_chokes == chokes0,
                      "UPDRAFT: in %u fill bars %u stutters, %u rolls, %u kicks out; the ride choked %u times", nb, kd[8], kd[9], kd[6],
                      en_ohat_chokes - chokes0);
            else
                CHECK(nb >= 64 && kd[8] == 0u && kd[9] == 0u && en_ohat_chokes > chokes0,
                      "GHOST: in %u fill bars %u stutters, %u rolls; the open hat choked %u times", nb, kd[8], kd[9], en_ohat_chokes - chokes0);
        }
    }

    /* UPDRAFT's opening: from Play its INTRO part for 16 bars without a drum hit (but a roll's through the 16th's last beat, when it rolls in),
     * then A on the drop's hit; in a breakdown its bass plays no note and is let go. GHOST starts in A with its drums at once, and its breakdown's bass
     * holds as it always has. With the Intro setting on, UPDRAFT starts in A too (the setting's fade takes the opening's place). */
    {
        static const int G[3] = {DK_UPDRAFT, DK_GHOST, DK_UPDRAFT};
        int k, p, l;
        for (k = 0; k < 3; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            uint32_t hits[20] = {0}, early_roll = 0, h, bn0, bar = 0;
            int open0 = -1, part0 = -1, part16 = -1;
            float lvl_brk, lvl_peak = 0.0f, t;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(G[k]);
            en_piece_g(G[k], 0, par, &pool);
            en_piece_pats_g(G[k], 0, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_set(P_MIDI, 1);
            en_intro(k == 2 ? 4 : 0);
            en_play(1);
            for (t = 0.0f; t < 60.0f && bar < 18u; t += 0.006f) {   /* each block's drum hits, by the bar and the step they sound in */
                uint32_t st;
                h = en_drum_hits;
                run(0.006f);
                if (!en_bars)
                    continue;
                bar = (en_bars - 1u) / 16u;
                st = (en_bars - 1u) % 16u;
                if (open0 < 0)
                    open0 = en_open_left, part0 = en_part;
                if (bar == 16u && part16 < 0)
                    part16 = en_part;
                if (bar < 20u)
                    hits[bar] += en_drum_hits - h;
                early_roll += bar == 15u && st < 12u && en_drum_hits != h;
            }
            en_intro(0);
            if (k == 2) {
                CHECK(open0 == 0 && part0 == EN_PART_A, "UPDRAFT with the Intro setting on: the opening %d bars, the part %d (A wanted)", open0,
                      part0);
                continue;
            }
            en_section(EN_CMD_BREAK);
            run(6.0f);
            bn0 = bass_n;
            for (t = 0.0f; t < 8.0f; t += 0.05f) {
                run(0.05f);
                lvl_peak = fmaxf(lvl_peak, en_bass_level);
            }
            lvl_brk = lvl_peak;
            if (G[k] == DK_UPDRAFT) {
                uint32_t loud = 0;                 /* the opening's bars with a drum hit, a bit each */
                for (p = 0; p < 15; p++)
                    loud |= (uint32_t)(hits[p] != 0u) << p;
                CHECK(open0 == 16 && part0 == EN_PART_INTRO && !loud && !early_roll && hits[16] > 0u &&
                      part16 == EN_PART_A && bass_n == bn0 && lvl_brk < 0.01f,
                      "UPDRAFT: opens %d bars in part %d; bars with drums %#x, the 16th's %u hits (%u before its last beat), the 17th's %u "
                      "in part %d; in a breakdown %u bass notes, its level up to %.3f",
                      open0, part0, loud, hits[15], early_roll, hits[16], part16, bass_n - bn0, (double)lvl_brk);
            } else {
                CHECK(open0 == 0 && part0 == EN_PART_A && hits[0] > 0u && bass_n == bn0,
                      "GHOST: opens %d bars in part %d, %u drum hits in its first bar; in a breakdown %u bass notes, its level up to %.3f", open0,
                      part0, hits[0], bass_n - bn0, (double)lvl_brk);
            }
        }
    }

    /* UPDRAFT's opening as a piece comes in while playing (en_open): from the next bar its INTRO part for 16 bars, drumless, then A. Its entry
     * is either: over eight openings both the roll (drum hits in the last bar) and the slam (none) come. GHOST has no opening: en_open leaves
     * it in A; with the Intro setting on, UPDRAFT has none either. */
    {
        static const int G[3] = {DK_GHOST, DK_UPDRAFT, DK_UPDRAFT};
        int k, p, l, n;
        for (k = 0; k < 3; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            uint32_t rolls = 0, slams = 0, loud = 0, bad_part = 0, h;
            float t;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(G[k]);
            en_piece_g(G[k], 0, par, &pool);
            en_piece_pats_g(G[k], 0, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_intro(0);
            en_play(1);
            t = 0.0f;
            do {                                   /* (Play's own opening, played out) */
                run(0.05f);
                t += 0.05f;
            } while (t < 60.0f && en_open_left);
            run(3.0f);
            if (k == 2)
                en_intro(4);
            for (n = 0; n < (k == 1 ? 8 : 1); n++) {
                uint32_t last = 0;
                en_regrow();
                en_open();
                run(0.006f);
                for (t = 0.0f; t < 4.0f && !en_open_left; t += 0.006f)
                    run(0.006f);
                if (k != 1)
                    break;
                bad_part += en_part != EN_PART_INTRO || en_open_left != 16u;
                while (en_open_left && t < 60.0f) {
                    const uint32_t ol = en_open_left;
                    h = en_drum_hits;
                    run(0.006f);
                    t += 0.006f;
                    if (en_open_left == 1u)
                        last += en_drum_hits - h;
                    else if (en_open_left && ol < 16u)
                        loud += en_drum_hits - h;
                }
                bad_part += en_part != EN_PART_A;
                rolls += last > 0u, slams += last == 0u;
                run(2.0f);
            }
            if (k == 1)
                CHECK(!bad_part && !loud && rolls && slams,
                      "UPDRAFT's opening as a piece comes in: %u openings out of place, %u drum hits before the last bar; %u rolled in, %u slammed",
                      bad_part, loud, rolls, slams);
            else
                CHECK(!en_open_left && en_part == EN_PART_A, "%s: en_open leaves the opening at %u bars, the part %u (A wanted)",
                      k ? "UPDRAFT with the Intro setting on" : "GHOST", en_open_left, en_part);
            en_intro(0);
        }
    }

    /* A piece's own settings (piece.set) land over its row: TRACE's T04 beatless (faint clicks only), T06 in half time, T08's lanes on 13, 7 and 15 steps;
     * a piece without settings keeps the defaults */
    {
        int16_t par[P_NPARAMS];
        uint16_t pool;
        int l, drums = 0;
        en_piece_g(DK_TRACE, 3, par, &pool);
        for (l = 0; l < EN_NLANE; l++)
            drums += l == 3 ? 0 : par[P_LANE_LVL(l)];   /* (lane 3, the closed hat: the clicks) */
        CHECK(drums == 0, "TRACE T04: the lanes' levels but the clicks' add to %d (0 wanted)", drums);
        en_piece_g(DK_TRACE, 5, par, &pool);
        CHECK(par[P_TIME] == 1, "TRACE T06: time %d (1, half, wanted)", par[P_TIME]);
        en_piece_g(DK_TRACE, 7, par, &pool);
        CHECK(par[P_LLEN] == 13 && par[P_LLEN3] == 7 && par[P_LLEN5] == 15 && par[P_LLEN1] == 16,
              "TRACE T08: lane lengths %d %d %d %d (13 16 7 15 wanted)", par[P_LLEN], par[P_LLEN1], par[P_LLEN3], par[P_LLEN5]);
        en_piece_g(DK_TRACE, 0, par, &pool);
        CHECK(par[P_TIME] == 0 && par[P_LLEN] == 16 && par[P_LANE_LVL(0)] > 0, "TRACE T01: time %d, kick lane %d steps, level %d",
              par[P_TIME], par[P_LLEN], par[P_LANE_LVL(0)]);
    }

    /* UPDRAFT's open pads: piece 2 sings open fifths (the root and the fifth, each twice), piece 4 sus2 (1 5 9, the root twice); four
     * notes apart, through the chord changes, in the pad's warm register */
    {
        static const struct { int piece, kind; } O[2] = {{1, EN_CH_5THS}, {3, EN_CH_SUS2}};
        int k, p, l, v;
        for (k = 0; k < 2; k++) {
            int16_t par[P_NPARAMS];
            uint16_t pool, pats[EN_NPAT][EN_NLANE];
            uint32_t looks = 0, bad = 0, roots = 0, sum = 0;
            int lo = 127, hi = 0, last_root = -1;
            float t;
            en_play(0);
            en_render(buf, 256, 2048);
            en_init();
            en_root(1u);
            en_genre(DK_UPDRAFT);
            en_piece_g(DK_UPDRAFT, O[k].piece, par, &pool);
            en_piece_pats_g(DK_UPDRAFT, O[k].piece, pats);
            for (p = 0; p < P_NPARAMS; p++)
                en_set(p, par[p]);
            en_pool(pool);
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    en_pats[p][l] = pats[p][l];
            en_set(P_DRIFT, 0);
            en_play(1);
            run(2.0f);
            for (t = 0.0f; t < 30.0f; t += 0.1f) {
                int cnt[12] = {0}, r, ok;
                run(0.1f);
                r = en_chord_root % 12;
                for (v = 0; v < EN_NPAD; v++) {
                    cnt[en_chord[v] % 12]++;
                    sum += en_chord[v];
                    lo = en_chord[v] < lo ? en_chord[v] : lo;
                    hi = en_chord[v] > hi ? en_chord[v] : hi;
                    for (p = v + 1; p < EN_NPAD; p++)
                        bad += en_chord[v] == en_chord[p];
                }
                ok = O[k].kind == EN_CH_5THS ? en_chord_n == 2 && cnt[r] == 2 && cnt[(r + 7) % 12] == 2
                                             : en_chord_n == 3 && cnt[r] == 2 && cnt[(r + 7) % 12] == 1 && cnt[(r + 2) % 12] == 1;
                bad += !ok;
                roots += r != last_root;
                last_root = r;
                looks++;
            }
            printf("UPDRAFT piece %d (%s): %u chords, pad notes %d..%d, mean %.1f\n", O[k].piece + 1, EN_CHORD_NAME[O[k].kind], roots, lo, hi,
                   (double)sum / (double)(looks * EN_NPAD));
            CHECK(bad == 0u && roots >= 3u && lo >= 36 && hi <= 79, "UPDRAFT piece %d, %s: %u of %u looks wrong, %u chords, notes %d..%d",
                  O[k].piece + 1, EN_CHORD_NAME[O[k].kind], bad, looks, roots, lo, hi);
        }
    }

    /* stop: the tails die away */
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, en_param_info(i)->def);
    en_play(0);
    run(40.0f);
    peak = 0.0f;
    run(1.0f);
    CHECK(peak < 0.01f, "quiet after stopping (%f)", (double)peak);
    CHECK(midi_count > 50u, "MIDI out (%u)", midi_count);

    /* (last: what it plays would shift the random streams the tests above measure) */
    /* a lead key held while the arrangement has the lead out sounds on: the line's thinned steps never let go of it */
    {
        int blk, j;
        double e = 0.0;
        en_init();
        en_set(P_PAD, 0);
        en_set(P_BASS, 0);
        en_set(P_PULSE, 0);
        en_set(P_NOISE, 0);
        en_set(P_CM_LVL, 0);
        en_set(P_ACID, 80);
        en_play(1);
        for (blk = 0; blk < 3000 && !(en_drum_pos == 1); blk++)   /* (just after a bar line: the bar's stage holds to its end) */
            en_render(buf, 64, 2048);
        en_ar_out(EN_TR_ACID);
        en_note(EN_V_ACID, 60, 1);
        for (blk = 0; blk < 300; blk++) {       /* ~0.43 s, the last ~0.15 s measured */
            en_render(buf, 64, 2048);
            if (blk >= 200)
                for (j = 0; j < 128; j++)
                    e += (double)buf[j] * (double)buf[j];
        }
        en_note(EN_V_ACID, 60, 0);
        run(0.5f);
        CHECK(e / (100.0 * 128.0) > 1e12, "a held lead key with the lead out: silent (mean square %.3g)", e / (100.0 * 128.0));
    }

    /* HYBRIDS: a style group played by another style (en_part_style) after a piece loads, the mixing plan's half-and-half. Four pairs
     * for 60 s each, then every group in every style for a few seconds (the piece under it another style each time): no NaN, never a
     * 2 s window gone silent, nothing past the limiter's ceiling */
    {
        static const struct { int g, group, h; const char *what; } PAIR[] = {
            {0, PS_PAD, 2, "GHOST's pad under HEAVY"},
            {3, PS_BASS, 0, "HEAVY's bass under FOOTWORK's drums"},
            {9, PS_PLUCK, 8, "a DAYBREAK pluck over ROOTS"},
            {5, PS_MIX, 6, "ATMOS (drumless) as the mix under DRILL's drums"},
        };
        int k, h, wrong = 0;
        for (k = 0; k < (int)(sizeof PAIR / sizeof PAIR[0]); k++) {
            const int bad0 = bad;
            float rms;
            hybrid(PAIR[k].g, 0, PAIR[k].group, PAIR[k].h, 60.0f);
            rms = sqrtf(sum2 / (60.0f * 44100.0f * 2.0f));
            printf("hybrid, %s: rms %.4f, peak %.3f, the quietest 2 s peaks %.4f\n", PAIR[k].what, (double)rms, (double)peak, (double)hybrid_quiet);
            CHECK(bad == bad0 && rms > 0.015f && hybrid_quiet > 0.005f && peak < 0.99f, "hybrid, %s: rms %.4f, peak %.3f, quietest 2 s %.4f%s",
                  PAIR[k].what, (double)rms, (double)peak, (double)hybrid_quiet, bad != bad0 ? ", NaN" : "");
        }
        for (k = 0; k < PS_N; k++)
            for (h = 0; h < EN_NGENRE; h++) {
                const int g = (h + 1 + k) % EN_NGENRE, bad0 = bad;   /* (1 + k <= 8: never h itself) */
                hybrid(g, (h + k) % EN_NPIECES, k, h, 2.0f);
                if (bad != bad0 || hybrid_quiet < 0.005f || peak > 0.99f) {
                    wrong++;
                    printf("   hybrid: group %d in %s under %s %d: peak %.3f, quietest 2 s %.4f%s\n", k, en_genre_name(h), en_genre_name(g),
                           (h + k) % EN_NPIECES + 1, (double)peak, (double)hybrid_quiet, bad != bad0 ? ", NaN" : "");
                }
            }
        CHECK(!wrong, "hybrids: %d of %d group and style combinations silent, clipped or NaN", wrong, PS_N * EN_NGENRE);
    }

    /* THE SHARED NOTES: with en_snap_pool(LEAD, PLUCK and PAD, C and G) every note the acid, the pluck and the pad start is a C or a G,
     * in every style; with the snap cleared the other notes come back */
    {
        static const int PART[3] = {0, 1, 3};   /* the MIDI channels: the pad, the pluck, the acid */
        const unsigned cg = 1u << 0 | 1u << 7;
        uint32_t heard[3] = {0}, off_snap = 0, off_free = 0;
        int g, k, pc;
        for (g = 0; g < EN_NGENRE; g++) {
            en_play(0);                         /* (stopped first: en_init while playing breathes the pad on its first notes) */
            run(0.1f);
            en_init();
            en_snap_pool(1u << PS_LEAD | 1u << PS_PLUCK | 1u << PS_PAD, cg);
            load_piece(g, 0);
            en_set(P_MIDI, 1);
            en_play(1);
            memset(tonal_pc, 0, sizeof tonal_pc);
            run(8.0f);
            for (k = 0; k < 3; k++)
                for (pc = 0; pc < 12; pc++) {
                    heard[k] += tonal_pc[PART[k]][pc];
                    off_snap += cg >> pc & 1u ? 0u : tonal_pc[PART[k]][pc];
                }
            en_snap_pool(0, 0);
            run(2.0f);                          /* (the pad's voices take their notes at their next breaths) */
            memset(tonal_pc, 0, sizeof tonal_pc);
            run(8.0f);
            for (k = 0; k < 3; k++)
                for (pc = 0; pc < 12; pc++)
                    off_free += cg >> pc & 1u ? 0u : tonal_pc[PART[k]][pc];
        }
        printf("shared notes: snapped pad %u, pluck %u, acid %u notes, %u off C and G; cleared %u off C and G\n", heard[0], heard[1], heard[2],
               off_snap, off_free);
        CHECK(heard[0] && heard[1] && heard[2], "shared notes: a part never played (pad %u, pluck %u, acid %u)", heard[0], heard[1], heard[2]);
        CHECK(!off_snap, "shared notes: %u notes off C and G with the snap on", off_snap);
        CHECK(off_free > 0u, "shared notes: no note off C and G with the snap cleared");
    }
    test_signals();
    printf(fails ? "amb: %d FAILED\n" : "amb: ok\n", fails);
    return fails != 0;
}
