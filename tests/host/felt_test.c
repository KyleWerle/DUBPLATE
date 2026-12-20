/* SPDX-License-Identifier: GPL-3.0-only */
/* FOG PIANO and the steady tone on the host, the engine included whole so the test reaches its voices:
 *   felt_test           the piano's level and brightness across velocity, its level against E.Piano's, the steady
 *                       tone's pitch and level; prints the curves, fails on a broken one
 *   felt_test OUTDIR    and writes the listen renders: the piano alone across a velocity sweep, a sparse phrase with steady tones
 *   felt_test --cost    the voices' CPU time a sample on this machine: E.Piano's, FOG PIANO's, a steady tone's */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../../firmware/src/dsp/amb.c"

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

void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }

#define FS 44100                                /* EN_SR as a whole number, for the buffers */
#define NV (FS * 2)
static float voice_out[NV];

static void quiet_engine(void)                  /* only the pluck: no pad, bass, lead, drums, vinyl, space */
{
    en_init();
    en_set(P_PAD, 0);
    en_set(P_BASS, 0);
    en_set(P_ACID, 0);
    en_set(P_PULSE, 0);
    en_set(P_NOISE, 0);
    en_set(P_REVERB, 0);
    en_set(P_ECHO, 0);
    en_set(P_CM_LVL, 80);
    en_set(P_CM_DENS, 0);
    trk_g[TR_CM] = trk_g1[TR_CM] = 1.0f;
    tg_inv = 0.0f;
    drain();                                    /* (the settings now, not at the next render) */
}

/* one FOG PIANO note at velocity vel on middle C, the voice alone (no line's jitter, no master): its first n samples */
static void felt_note(float vel, int n)
{
    const float lv = log2f(vel / CM_VEL0);
    const float dec = 0.1f * fm_exp2f((float)par[P_CM_DEC] * 0.045f);
    int j, k;
    memset(fl, 0, sizeof fl);
    fl_note(0, 261.63f, lv, CM_FAM[CF_FELT].bright * lv, dec, 0.0f, ART_PICK);
    for (j = 0; j < n; j += BLK) {
        const int m = n - j < BLK ? n - j : BLK;
        for (k = 0; k < m; k++)
            mixl[k] = mixr[k] = rsend[k] = esend[k] = 0.0f;
        fl_render(0, (uint32_t)m, 1.0f, 0.0f, 0.0f);
        for (k = 0; k < m; k++)
            voice_out[j + k] = mixl[k];
    }
}

static float rms_db(const float *x, int n)
{
    double s = 0.0;
    int j;
    for (j = 0; j < n; j++)
        s += (double)x[j] * x[j];
    return 10.0f * log10f((float)(s / n) + 1e-20f);
}

static float centroid(const float *x, int n)    /* the spectral centroid (Hz) of n samples, Hann-windowed, a plain DFT to 8 kHz */
{
    double num = 0.0, den = 0.0;
    int b, j;
    for (b = 1; b * FS / n < 8000; b++) {
        double re = 0.0, im = 0.0, m;
        for (j = 0; j < n; j++) {
            const double w = 0.5 - 0.5 * cos(2.0 * 3.14159265358979 * j / n), a = 2.0 * 3.14159265358979 * b * j / n;
            re += x[j] * w * cos(a);
            im -= x[j] * w * sin(a);
        }
        m = sqrt(re * re + im * im);
        num += m * b * FS / n;
        den += m;
    }
    return den > 0.0 ? (float)(num / den) : 0.0f;
}

static float engine_rms(int sn)                 /* a sound's RMS through the engine, its own line playing (fmcal's measure) */
{
    static int32_t buf[512];
    double s = 0.0;
    long cnt = 0;
    int b, j;
    quiet_engine();
    en_set(P_CM_SND, sn);
    en_set(P_CM_STYLE, 0);
    en_set(P_CM_RATE, 1);
    en_set(P_CM_DENS, 100);
    en_play(1);
    for (b = 0; b < 1400; b++) {
        en_render(buf, 256, 2048);
        if (b < 200)
            continue;
        for (j = 0; j < 512; j++) {
            const double x = (double)buf[j] / 8388608.0;
            s += x * x;
            cnt++;
        }
    }
    return 10.0f * log10f((float)(s / (double)cnt) + 1e-20f);
}

static void times(float *attack_ms, float *decay_ms)   /* the last note's 1 ms RMS: to 90 % of its top, and from there down 40 dB */
{
    const int w = FS / 1000, nw = NV / w;
    float top = 0.0f;
    int k, j, at = 0, end = nw;
    static float r[NV / (FS / 1000)];
    for (k = 0; k < nw; k++) {
        double s = 0.0;
        for (j = 0; j < w; j++)
            s += (double)voice_out[k * w + j] * voice_out[k * w + j];
        r[k] = sqrtf((float)(s / w));
        top = fmaxf(top, r[k]);
    }
    while (at < nw && r[at] < 0.9f * top)
        at++;
    for (k = at; k < nw; k++)
        if (r[k] < 0.01f * top) {
            end = k;
            break;
        }
    *attack_ms = (float)at;
    *decay_ms = (float)(end - at);
}

static void test_piano(void)
{
    static const float VEL[] = {0.03f, 0.045f, 0.065f, 0.09f, 0.13f, 0.18f, 0.25f, 0.35f, 0.5f, 0.7f, 1.0f};
    const int nv = (int)(sizeof VEL / sizeof VEL[0]), win = 4096;   /* the strike: the note's first 93 ms */
    float lo_db = 0.0f, hi_db = 0.0f, lo_c = 0.0f, hi_c = 0.0f, lo_a = 0.0f, hi_a = 0.0f, lo_d = 0.0f, hi_d = 0.0f;
    float prev_db = -999.0f, prev_c = 0.0f, ep, fp;
    int i, rising = 1;
    quiet_engine();
    printf("FOG PIANO across velocity (middle C, the voice alone, the Decay knob at its default; level and centroid over the first "
           "93 ms):\n  velocity  vel dB  level dB  centroid Hz  attack ms  decay to -40 dB ms\n");
    for (i = 0; i < nv; i++) {
        float db, c, a, d;
        felt_note(VEL[i], NV);
        db = rms_db(voice_out, win);
        c = centroid(voice_out, win);
        times(&a, &d);
        printf("  %8.3f  %6.1f  %8.1f  %11.0f  %9.0f  %18.0f\n", VEL[i], 20.0f * log10f(VEL[i]), db, c, a, d);
        rising &= db > prev_db && c > prev_c;
        prev_db = db;
        prev_c = c;
        if (i == 0)
            lo_db = db, lo_c = c, lo_a = a, lo_d = d;
        hi_db = db, hi_c = c, hi_a = a, hi_d = d;
    }
    printf("  softest to hardest: %.1f dB, centroid x%.2f (%.2f octaves), attack %.0f to %.0f ms, decay %.0f to %.0f ms\n",
           hi_db - lo_db, hi_c / lo_c, log2f(hi_c / lo_c), lo_a, hi_a, lo_d, hi_d);
    CHECK(rising, "FOG PIANO: level and centroid do not rise with velocity");
    CHECK(hi_db - lo_db >= 20.0f, "FOG PIANO: %.1f dB between softest and hardest (20 wanted)", hi_db - lo_db);
    CHECK(hi_c / lo_c >= 2.0f, "FOG PIANO: centroid moves x%.2f (an octave wanted)", hi_c / lo_c);
    CHECK(lo_a > hi_a, "FOG PIANO: the soft attack (%.0f ms) is not slower than the hard (%.0f ms)", lo_a, hi_a);
    CHECK(lo_d < hi_d, "FOG PIANO: the soft note (%.0f ms) does not die sooner than the hard (%.0f ms)", lo_d, hi_d);
    ep = engine_rms(2);
    fp = engine_rms(CM_FELT);
    printf("  in its line through the engine: E.Piano %.1f dB, FOG PIANO %.1f dB\n", ep, fp);
    CHECK(fabsf(fp - ep) < 1.5f, "FOG PIANO: %.1f dB from E.Piano in the same line (1.5 at most)", fp - ep);
}


/* the steady tone under any note: within half the note's pitch of 10.63 kHz, its level the same from fade to fade */
static void test_steady(void)
{
    static const float NOTE_HZ[] = {55.0f, 103.8f, 261.63f, 440.0f, 987.8f};
    static float w[2 * FS];
    unsigned i;
    printf("the steady tone (its level over 10 ms windows between the fades):\n  note Hz  tone Hz  level swing dB\n");
    for (i = 0; i < sizeof NOTE_HZ / sizeof NOTE_HZ[0]; i++) {
        const int n = 2 * FS, win = FS / 100;
        float lo = 1e9f, hi = 0.0f, hz, swing;
        int j, k;
        quiet_engine();
        en_playing = 1;
        cm_vol = 1.0f;
        tn_start(NOTE_HZ[i], n, 1.0f);
        hz = tn.inc * EN_SR;
        for (j = 0; j < n; j += BLK) {
            const int m = n - j < BLK ? n - j : BLK;
            for (k = 0; k < m; k++)
                mixl[k] = mixr[k] = 0.0f;
            render_steady((uint32_t)m);
            memcpy(w + j, mixl, (size_t)m * sizeof w[0]);
        }
        for (j = FS / 10; j + win < n - FS / 10; j += win) {
            const float r = rms_db(w + j, win);
            lo = fminf(lo, r);
            hi = j == FS / 10 ? r : fmaxf(hi, r);
        }
        swing = hi - lo;
        printf("  %7.1f  %7.0f  %14.2f\n", NOTE_HZ[i], hz, swing);
        CHECK(fabsf(hz - TN_HZ) <= 0.51f * NOTE_HZ[i], "steady tone: %.0f Hz under a note at %.1f Hz", hz, NOTE_HZ[i]);
        CHECK(swing < 0.3f, "steady tone: its level swings %.2f dB", swing);
        CHECK(tn.left == 0 && fabsf(w[0]) < 1e-6f && fabsf(w[n - 1]) < 1e-3f, "steady tone: it does not start and end silent");
    }
}


/* a DX pluck keys its patch from the note number, so the scale's tuning goes in as det (mt_cents): it must be mtof's retuning
 * for every note, mode and root, and exactly 0 in a twelve-tone mode (those renders stay as they are) */
static void test_dx_tuning(void)
{
    int m, r, n;
    float worst = 0.0f;
    en_init();
    for (m = 0; m < EN_NMODES; m++)
        for (r = 0; r < 12; r += 5) {
            en_set(P_MODE, m);
            en_set(P_ROOT, r);
            drain();
            for (n = 24; n < 108; n++) {
                const float c = 1200.0f * log2f(mtof((float)n) / (440.0f * tunefac * exp2f(((float)n - 69.0f) / 12.0f)));
                if (m < MODE_JUST_MAJ)
                    CHECK(mt_cents(n) == 0.0f, "DX tuning: mode %d root %d note %d: %.3f cents in a twelve-tone mode", m, r, n, mt_cents(n));
                worst = fmaxf(worst, fabsf(mt_cents(n) - c));
            }
        }
    printf("a DX pluck's retuning: within %.4f cents of mtof's in every mode\n", worst);
    CHECK(worst < 0.05f, "DX tuning: %.3f cents off mtof's", worst);
    en_set(P_MODE, 0);
    drain();
}

/* ------------------------------------------------------------------------------------------- the listen renders --- */
static void wav_write(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    const uint32_t sr = FS, bytes = (uint32_t)n * 4u, riff = 36u + bytes, fmt = 16u, rate = sr * 4u;
    const uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    int j;
    if (!f) {
        printf("FAIL cannot write %s\n", path);
        fails++;
        return;
    }
    fwrite("RIFF", 1, 4, f), fwrite(&riff, 4, 1, f), fwrite("WAVEfmt ", 1, 8, f), fwrite(&fmt, 4, 1, f);
    fwrite(&pcm, 2, 1, f), fwrite(&ch, 2, 1, f), fwrite(&sr, 4, 1, f), fwrite(&rate, 4, 1, f), fwrite(&align, 2, 1, f), fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f), fwrite(&bytes, 4, 1, f);
    for (j = 0; j < n; j++) {
        const int16_t s[2] = {(int16_t)fmaxf(-32767.0f, fminf(32767.0f, l[j] * 32767.0f)), (int16_t)fmaxf(-32767.0f, fminf(32767.0f, r[j] * 32767.0f))};
        fwrite(s, 2, 2, f);
    }
    fclose(f);
    printf("wrote %s (%.1f s)\n", path, (float)n / FS);
}

#define NOUT (FS * 75)
static float out_l[NOUT], out_r[NOUT];

/* through the whole engine (sends, master), its transport playing for the steady tone, the line silent: notes and tones as asked */
typedef struct { float at_bar, vel; int note; } ev_t;
static int render_engine(const ev_t *ev, int nev, int bars, int bpm, const int *tone_bar, int ntn)
{
    static int32_t buf[2 * 32];
    int n = 0, e = 0, s = 0, j;
    uint32_t last16 = 0, six0;
    quiet_engine();
    en_set(P_CM_SND, CM_FELT);
    en_set(P_CM_DEC, 70);
    en_set(P_REVERB, 25);
    en_set(P_TEMPO, bpm);
    en_play(1);
    cm_i = 1;                                   /* (the line's own first note: none) */
    en_render(buf, 32, 1024);
    intro_len = 0;                              /* (no intro: the pluck in from the first bar) */
    six0 = last16 = en_bars;                     /* (en_bars counts sixteenths, on from the run before) */
    while (n + 32 <= NOUT && (float)n < (float)bars * 4.0f * 60.0f / (float)bpm * FS) {
        const uint32_t six = en_bars - six0;
        const float bar = (float)six / 16.0f;
        while (e < nev && ev[e].at_bar <= bar)
            cm_trigger(ev[e].note, ev[e].vel, ART_PICK), e++;
        if (en_bars != last16 && six % 16u == 0u) {
            while (s < ntn && tone_bar[s] < (int)(six / 16u))
                s++;
            if (s < ntn && tone_bar[s] == (int)(six / 16u)) {
                const float hz = fm_ctr - fl_at < (uint32_t)(16.0f * step_len) ? fl_hz : mtof(57.0f);
                tn_start(hz, (int32_t)(2.0f * 16.0f * step_len), fm_exp2f(-54.0f / 6.02f));
                s++;
            }
        }
        last16 = en_bars;
        en_render(buf, 32, 1024);              /* (the master knob under its middle: the loud notes clear of the limiter) */
        for (j = 0; j < 32; j++) {
            out_l[n + j] = (float)buf[2 * j] / 8388608.0f;
            out_r[n + j] = (float)buf[2 * j + 1] / 8388608.0f;
        }
        n += 32;
    }
    return n;
}

static void renders(const char *dir)
{
    char path[512];
    ev_t ev[40];
    int i, n;
    /* the sweep: middle C from the softest to the hardest, then a falling figure soft, loud, soft */
    for (i = 0; i < 12; i++)
        ev[i] = (ev_t){(float)i * 0.5f, 0.03f * powf(1.0f / 0.03f, (float)i / 11.0f), 60};
    for (i = 0; i < 12; i++)
        ev[12 + i] = (ev_t){7.0f + (float)i * 0.5f, i % 4 == 2 ? 1.0f : 0.08f + 0.04f * (float)(i % 3), 72 - 2 * i};
    n = render_engine(ev, 24, 14, 96, 0, 0);
    snprintf(path, sizeof path, "%s/fog_piano_velocity_sweep.wav", dir);
    wav_write(path, out_l, out_r, n);
    {   /* a sparse phrase, late notes and long silences, the steady tones on the bar lines */
        static const int TB[] = {1, 6, 11, 16, 21};
        static const ev_t PH[] = {{0.0f, 0.12f, 57}, {2.5f, 0.07f, 64}, {5.0f, 0.5f, 60}, {5.75f, 0.06f, 67}, {9.0f, 0.1f, 62},
                                  {10.0f, 0.9f, 69}, {14.5f, 0.05f, 64}, {15.0f, 0.15f, 57}, {19.25f, 0.08f, 72}, {20.0f, 0.3f, 60}};
        n = render_engine(PH, (int)(sizeof PH / sizeof PH[0]), 27, 96, TB, 5);
        snprintf(path, sizeof path, "%s/fog_piano_tone_phrase.wav", dir);
        wav_write(path, out_l, out_r, n);
    }
}

/* the voices' cost on this machine (CPU time, both pluck voices ringing): E.Piano's FM, FOG PIANO, the steady tone */
static void cost(void)
{
    static const int SND[3] = {2, CM_FELT, -1};
    static const char *const NAME[3] = {"E.Piano (2 voices)", "FOG PIANO (2 voices)", "a steady tone"};
    const int blocks = 60 * FS / BLK;
    int s, b;
    for (s = 0; s < 3; s++) {
        clock_t t0;
        float best = 1e9f;
        int round;
        for (round = 0; round < 5; round++) {
            quiet_engine();
            cm_vol = 0.64f;
            par[P_CM_SND] = SND[s] < 0 ? 2 : SND[s];
            t0 = clock();
            for (b = 0; b < blocks; b++) {
                int k;
                if (b % 86 == 0 && SND[s] >= 0) {   /* a note on each voice every half second */
                    cm_trigger(60, 0.85f, ART_PICK);
                    cm_trigger(67, 0.85f, ART_PICK);
                }
                if (SND[s] < 0 && tn.left <= 0) {
                    en_playing = 1;
                    tn_start(440.0f, 10 * FS, 0.1f);
                }
                for (k = 0; k < BLK; k++)
                    mixl[k] = mixr[k] = rsend[k] = esend[k] = 0.0f;
                if (SND[s] < 0)
                    render_steady(BLK);
                else
                    render_cm(BLK);
            }
            best = fminf(best, (float)(clock() - t0) / CLOCKS_PER_SEC);
        }
        printf("  %-22s %6.1f ns a sample (best of 5)\n", NAME[s], 1e9f * best / (float)(blocks * BLK));
    }
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--cost")) {
        cost();
        return 0;
    }
    test_piano();
    test_steady();
    test_dx_tuning();
    if (argc > 1)
        renders(argv[1]);
    if (fails) {
        printf("felt: %d failed\n", fails);
        return 1;
    }
    printf("felt: all passed\n");
    return 0;
}
