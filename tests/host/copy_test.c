/* SPDX-License-Identifier: GPL-3.0-only */
/* The copy pad (fx/copy.inc) on the host: each level darker than the last and still on the chord's harmonics, the floor's curve and
 * colour, the pump's depth and time, and a piece played with all of it on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "amb.h"
#include "dark_presets.h"

void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }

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

#define SR 44100.0f
#define NFFT 32768
static float re[NFFT], im[NFFT];

static void fft(float *xr, float *xi, int n)    /* in place, radix 2 */
{
    int i, j, len;
    for (i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = xr[i];
            xr[i] = xr[j], xr[j] = t;
            t = xi[i], xi[i] = xi[j], xi[j] = t;
        }
    }
    for (len = 2; len <= n; len <<= 1) {
        const double a = -2.0 * 3.14159265358979 / len;
        for (i = 0; i < n; i += len)
            for (j = 0; j < len / 2; j++) {
                const float wr = (float)cos(a * j), wi = (float)sin(a * j);
                const float ur = xr[i + j], ui = xi[i + j];
                const float vr = xr[i + j + len / 2] * wr - xi[i + j + len / 2] * wi, vi = xr[i + j + len / 2] * wi + xi[i + j + len / 2] * wr;
                xr[i + j] = ur + vr, xi[i + j] = ui + vi;
                xr[i + j + len / 2] = ur - vr, xi[i + j + len / 2] = ui - vi;
            }
    }
}
static void power(const float *x, float *p)     /* the Hann-windowed power spectrum of NFFT samples, bins 0 .. NFFT/2 */
{
    int i;
    for (i = 0; i < NFFT; i++) {
        re[i] = x[i] * (0.5f - 0.5f * cosf(6.2831853f * (float)i / NFFT));
        im[i] = 0.0f;
    }
    fft(re, im, NFFT);
    for (i = 0; i <= NFFT / 2; i++)
        p[i] = re[i] * re[i] + im[i] * im[i];
}

#define N_IN (NFFT * 3)
static float in[N_IN], out[N_IN], spec[NFFT / 2 + 1];

/* each level of a five-level copy pad on a just chord (the 4th, 5th, 6th and 8th harmonics of a root, each with two soft
 * overtones): the centroid falls level by level; every peak off the root's harmonics stays 50 dB under the loudest */
static void levels(void)
{
    const int H = 41;                            /* the root on bin 41: every harmonic on a bin */
    const float root = (float)H * SR / NFFT;
    static const int CH[4] = {4, 5, 6, 8};
    float last = 1e9f;
    int lv, i, k, levels_n;
    for (i = 0; i < N_IN; i++) {
        float x = 0.0f;
        for (k = 0; k < 4; k++) {
            const float f = root * (float)CH[k], a = 1.0f / (1.0f + 0.5f * (float)k);
            x += a * (sinf(6.2831853f * fmodf(f * (float)i / SR, 1.0f)) + 0.5f * sinf(6.2831853f * fmodf(2.0f * f * (float)i / SR, 1.0f)) +
                      0.25f * sinf(6.2831853f * fmodf(3.0f * f * (float)i / SR, 1.0f)));
        }
        in[i] = 0.05f * x;
    }
    for (levels_n = 3; levels_n <= 5; levels_n++) {
        last = 1e9f;
        for (lv = 0; lv <= levels_n; lv++) {
            double num = 0.0, den = 0.0;
            float top = 0.0f, off = 0.0f;
            int off_bin = 0;
            en_copy_run(lv, levels_n, root, 6000.0f, in, out, N_IN);
            power(out + N_IN - NFFT, spec);
            for (i = 1; i <= NFFT / 2; i++) {
                const int d = i % H;
                num += (double)spec[i] * i;
                den += spec[i];
                top = fmaxf(top, spec[i]);
                if (d > 3 && d < H - 3 && spec[i] > off)
                    off = spec[i], off_bin = i;
            }
            {
                const float cen = (float)(num / den) * SR / NFFT, off_db = 10.0f * log10f(off / top + 1e-30f);
                if (levels_n == 4)
                    printf("copy %d/%d: centroid %6.0f Hz, the loudest peak off the harmonics %6.1f dB (%.0f Hz)\n", lv, levels_n, cen, off_db,
                           off_bin * SR / NFFT);
                CHECK(cen < last, "copy %d/%d: centroid %.0f Hz, not under the level before's %.0f", lv, levels_n, cen, last);
                CHECK(off_db < -50.0f, "copy %d/%d: a peak off the harmonics at %.0f Hz, %.1f dB", lv, levels_n, off_bin * SR / NFFT, off_db);
                last = cen;
            }
        }
    }
}

static float rms(const float *x, int n)
{
    double s = 0.0;
    int i;
    for (i = 0; i < n; i++)
        s += (double)x[i] * x[i];
    return (float)sqrt(s / n);
}
static float band(const float *p, float lo, float hi)   /* the mean power a bin from lo to hi Hz */
{
    double s = 0.0;
    int i, c = 0;
    for (i = (int)(lo * NFFT / SR); i <= (int)(hi * NFFT / SR); i++, c++)
        s += p[i];
    return (float)(s / c);
}
/* the floor: off at 0, then rising evenly in dB from -80 dBFS to -61.5 at 7, RMS a channel; nearly mono, and tilted */
static void floor_curve(void)
{
    static float l[NFFT], r[NFFT], m[NFFT], s[NFFT];
    int w, i;
    CHECK(en_floor_db(0) < -199.0f, "the floor at wear 0: %.1f dB, not off", en_floor_db(0));
    CHECK(fabsf(en_floor_db(1) - (-80.0f + 18.5f / 7.0f)) < 0.01f && fabsf(en_floor_db(7) + 61.5f) < 0.01f, "the floor's ends: %.1f, %.1f dB",
          en_floor_db(1), en_floor_db(7));
    for (w = 2; w <= 7; w++)
        CHECK(fabsf(en_floor_db(w) - en_floor_db(w - 1) - 18.5f / 7.0f) < 0.01f, "the floor's step to wear %d: %.2f dB", w,
              en_floor_db(w) - en_floor_db(w - 1));
    en_floor_run(7, l, r, NFFT);
    en_floor_run(7, l, r, NFFT);                 /* (settled) */
    for (i = 0; i < NFFT; i++)
        m[i] = 0.5f * (l[i] + r[i]), s[i] = 0.5f * (l[i] - r[i]);
    printf("floor: RMS a channel %.2f dB at wear 7, the side %.1f dB under the mid\n", 20.0f * log10f(rms(l, NFFT)),
           20.0f * log10f(rms(m, NFFT) / rms(s, NFFT)));
    CHECK(fabsf(20.0f * log10f(rms(l, NFFT)) + 61.5f) < 0.5f && fabsf(20.0f * log10f(rms(r, NFFT)) + 61.5f) < 0.5f, "the floor's RMS at wear 7: %.2f, %.2f dB",
          20.0f * log10f(rms(l, NFFT)), 20.0f * log10f(rms(r, NFFT)));
    CHECK(fabsf(20.0f * log10f(rms(m, NFFT) / rms(s, NFFT)) - 12.0f) < 1.0f, "the floor's side: %.1f dB under the mid",
          20.0f * log10f(rms(m, NFFT) / rms(s, NFFT)));
    power(m, spec);
    {
        const float lo = band(spec, 200.0f, 400.0f), mid = band(spec, 2500.0f, 3500.0f), hi = band(spec, 15000.0f, 17000.0f);
        printf("floor: 300 Hz %.1f dB, 16 kHz %.1f dB against 3 kHz\n", 10.0f * log10f(lo / mid), 10.0f * log10f(hi / mid));
        CHECK(lo < mid * 0.1f, "the floor's low end: %.1f dB against 3 kHz", 10.0f * log10f(lo / mid));
        CHECK(hi < mid * 0.25f, "the floor above 6 kHz is not tilted: 16 kHz %.1f dB against 3 kHz", 10.0f * log10f(hi / mid));
    }
    {   /* its part above 6 kHz (the targets' hi-floor): at most -65 dB at wear 7, -80 to -85 at wear 1 */
        double up = 0.0, all = 0.0;
        float hi7, hi1;
        for (i = 1; i <= NFFT / 2; i++) {
            all += spec[i];
            up += i >= (int)(6000.0f * NFFT / SR) ? spec[i] : 0.0f;
        }
        hi7 = 20.0f * log10f(rms(m, NFFT)) + 10.0f * log10f((float)(up / all));
        hi1 = hi7 + en_floor_db(1) - en_floor_db(7);
        printf("floor above 6 kHz: %.1f dB at wear 7, %.1f at wear 1\n", hi7, hi1);
        CHECK(hi7 <= -64.5f && hi1 <= -80.0f && hi1 >= -85.0f, "the floor above 6 kHz: %.1f dB at wear 7, %.1f at wear 1", hi7, hi1);
    }
}

/* the pump: a full kick takes the pad to 1 - depth within 20 ms, holds, and lets it back in about 80 ms; a soft kick pumps less */
static void pump(void)
{
    static float g[26460];                       /* 0.6 s */
    const int n = (int)(SR * 0.6f);
    const float least = en_pump_run(60, 1.0f, g, n), soft = en_pump_run(60, 0.4f, g + 0, n);
    en_pump_run(60, 1.0f, g, n);
    printf("pump at 60: least %.3f (a soft kick %.3f); at 20 ms %.3f, 150 ms %.3f, 400 ms %.3f\n", least, soft, g[(int)(0.02f * SR)],
           g[(int)(0.15f * SR)], g[(int)(0.4f * SR)]);
    CHECK(fabsf(least - 0.4f) < 0.01f, "the pump's least at depth 60: %.3f", least);
    CHECK(fabsf(soft - (1.0f - 0.6f * 0.4f)) < 0.01f, "a soft kick's pump: %.3f", soft);
    CHECK(g[(int)(0.02f * SR)] < 0.42f, "the pump at 20 ms: %.3f, not down yet", g[(int)(0.02f * SR)]);
    CHECK(g[(int)(0.15f * SR)] > 0.6f && g[(int)(0.15f * SR)] < 0.9f, "the pump at 150 ms: %.3f, not on its way back", g[(int)(0.15f * SR)]);
    CHECK(g[(int)(0.4f * SR)] > 0.97f, "the pump at 400 ms: %.3f, not back", g[(int)(0.4f * SR)]);
    CHECK(en_pump_run(0, 1.0f, g, 256) == 1.0f, "no pump at depth 0");
}

static int cmp_float(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}
/* the vinyl's pops (render_noise.inc) against the record they were fitted to (tools/sounds/crackle_fit.py): 8.34 a second, the gaps'
 * spread (cv) 1.21, the counts' spread second to second (variance / mean) 1.93, the peaks' median 22.8 dB under the loudest and
 * 17.4 dB from their 10th percentile to their 90th, the lengths' median 2.06 ms. Each pop as the render drew it (en_vinyl_run) */
#define VN_SECS 240
#define VN_MAX 4000
static float vn_list[3 * VN_MAX], vn_pk[VN_MAX], vn_ms[VN_MAX];
static void vinyl(void)
{
    static float x[44100];
    const int crackle = 58;                      /* 2^(58 * 0.07) / 2: 8.4 pops a second a side */
    const float want = 0.5f * powf(2.0f, (float)crackle * 0.07f);
    double gm = 0.0, gv = 0.0, cm = 0.0, cv = 0.0;
    float top = 0.0f, t_last = -1.0f;
    int s, i, np = 0, ng = 0;
    for (s = 0; s < VN_SECS; s++) {
        const int k = en_vinyl_run(crackle, x, 44100, vn_list, VN_MAX);
        cm += k, cv += (double)k * k;
        for (i = 0; i < k && np < VN_MAX; i++, np++) {
            const float t = vn_list[3 * i];
            if (t_last >= 0.0f)
                gm += t - t_last, gv += (double)(t - t_last) * (t - t_last), ng++;
            t_last = t;
            vn_pk[np] = vn_list[3 * i + 1];
            vn_ms[np] = vn_list[3 * i + 2];
        }
        for (i = 0; i < 44100; i++)
            top = fmaxf(top, fabsf(x[i]));
    }
    gm /= ng, gv = gv / ng - gm * gm;
    cm /= VN_SECS, cv = cv / VN_SECS - cm * cm;
    qsort(vn_pk, (size_t)np, sizeof vn_pk[0], cmp_float);
    qsort(vn_ms, (size_t)np, sizeof vn_ms[0], cmp_float);
    {
        const float rate = (float)np / VN_SECS, gcv = (float)(sqrt(gv) / gm), disp = (float)(cv / cm);
        const float p10 = vn_pk[np / 10], p50 = vn_pk[np / 2], p90 = vn_pk[np * 9 / 10], m50 = vn_ms[np / 2];
        printf("vinyl at Crackle %d: %.2f pops a second a side (wanted %.2f), gaps' cv %.2f (the record 1.21), counts' spread %.2f (1.93), "
               "peaks %.1f / %.1f / %.1f dB under the loudest at 10 / 50 / 90 %% (-28.8 / -22.8 / -10.4), lengths' median %.2f ms (2.06); "
               "the loudest sample %.2f\n", crackle, rate, want, gcv, disp, p10, p50, p90, m50, top);
        CHECK(fabsf(rate / want - 1.0f) < 0.1f, "the vinyl's rate: %.2f a second, wanted %.2f", rate, want);
        CHECK(gcv > 1.1f && gcv < 1.35f, "the vinyl's gaps' cv: %.2f, the record's 1.21", gcv);
        CHECK(disp > 1.4f && disp < 2.6f, "the vinyl's counts' spread: %.2f, the record's 1.93", disp);
        CHECK(fabsf(p50 + 22.8f) < 1.5f && fabsf(p90 - p10 - 17.4f) < 2.5f, "the vinyl's peaks: median %.1f, spread %.1f dB", p50, p90 - p10);
        CHECK(fabsf(m50 - 2.06f) < 0.1f, "the vinyl's lengths' median: %.2f ms", m50);
        CHECK(top > 0.1f && top <= 1.5f, "the vinyl's loudest sample: %.2f", top);
    }
}

static int32_t buf[512];
static float play(float secs, float *pk)        /* render secs at the knob's middle: the RMS (dBFS a channel), the peak into *pk */
{
    const int blocks = (int)(secs * SR / 256.0f);
    double s = 0.0;
    int b, j;
    *pk = 0.0f;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 1024);
        for (j = 0; j < 512; j++) {
            const float x = (float)buf[j] / 8388608.0f;
            if (!(fabsf(x) <= 1.0f))
                *pk = 99.0f;
            *pk = fmaxf(*pk, fabsf(x));
            s += (double)x * x;
        }
    }
    return 10.0f * log10f((float)(s / (blocks * 512.0)) + 1e-30f);
}
static void load(int g, int i, int wear)
{
    int16_t pp[P_NPARAMS];
    uint16_t pl;
    int p;
    en_genre(g);
    en_piece_g(g, i, pp, &pl);
    pp[P_NZ_COLOR] = (int16_t)wear;
    for (p = 0; p < P_NPARAMS; p++)
        en_set(p, pp[p]);
    en_pool(pl);
}
/* the floor at the output, stopped (nothing else sounding once the tails are gone): its level at wear 1, 4 and 7; and ATMOS's first
 * piece played with every switch on at each wear: sound, bounded, nothing that is not a number */
static void engine(void)
{
    int w, g;
    float pk;
    for (g = 0; g < EN_NGENRE; g++) {
        int sw;
        if (g == DK_TRACE)                       /* TRACE's MOOD wears its copy pad: the Wear, 3 steps either way, PEAK colder */
            CHECK(en_style_mood(g, &sw) == P_NZ_COLOR && sw == 3, "TRACE's MOOD moves parameter %d by %d (the Wear by 3 wanted)",
                  en_style_mood(g, &sw), sw);
        else
            CHECK(en_style_mood(g, &sw) == -1, "style %d moves a parameter of its own with MOOD", g);
    }
    en_init();
    en_copy_force(4, 60, 1, 1);
    for (w = 1; w <= 7; w += 3) {
        float db;
        load(DK_ATMOS, 0, w);
        en_play(0);
        play(8.0f, &pk);
        db = play(2.0f, &pk);
        printf("floor at the output, wear %d: %.1f dBFS (wanted %.1f)\n", w, db, en_floor_db(w));
        CHECK(fabsf(db - en_floor_db(w)) < 1.5f, "the floor at wear %d: %.1f dBFS, wanted %.1f", w, db, en_floor_db(w));
    }
    for (w = 0; w <= 7; w++) {
        float db;
        load(DK_ATMOS, 0, w);
        en_play(1);
        db = play(6.0f, &pk);
        CHECK(pk <= 1.0f && db > -40.0f, "ATMOS A01 with the copy pad at wear %d: RMS %.1f dB, peak %.2f", w, db, pk);
    }
    en_play(0);
    en_copy_force(-1, 0, 0, 0);
}

int main(void)
{
    levels();
    floor_curve();
    pump();
    vinyl();
    engine();
    if (fails)
        printf("copy: %d failed\n", fails);
    else
        printf("copy: all passed\n");
    return fails ? 1 : 0;
}
