/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------- the black keys' own effects: SUB OUT, SPIRAL, SPLASH --- */
/* Each starts the moment its key goes down (fx_new reads the mask each control step); only the way out keeps time.
 *   SUB OUT   the mid's low end under 120 Hz taken out (a 24 dB an octave high-pass, Butterworth), in and out over a 3 ms click guard.
 *             The side has no low end to take (the master keeps the low end mono), so the cut is on the mid alone. Let go, it waits for
 *             the next beat (tick), so the bass slams back on the beat.
 *   SPIRAL    the tape echo's feedback pushed past unity, so the repeats grow toward self-oscillation, and a light feed of the mix into
 *             the echo (SP_FEED), so a quiet echo has something to spiral. A soft limit in the loop (sp_soft) holds the repeats under
 *             SP_LIM, so the spiral never runs away and never clips the tape. Let go, the feed closes and the feedback falls back over
 *             three echo periods.
 *   SPLASH    the snare and the clap sent hard into the reverb: on top of their own sends, enough that SPL_TANK of them reaches the
 *             tank whatever the Reverb knob, a dub spring splash. Nothing else sends more, so the rest stays dry. Let go, the send
 *             closes over ~50 ms and the tail rings out. */
#define SO_HZ 120.0f
#define SO_STEP (1.0f / (0.003f * EN_SR))      /* the click guard: 3 ms each way */
#define SP_TOP 1.2f                             /* the feedback at the top of the climb: a loop gain over one */
#define SP_START 0.6f                           /* the climb's share at the press: the feedback at once near 0.95, so what is in the echo hangs */
#define SP_CLIMB_BEATS 4.0f                     /* from the press to the top */
#define SP_FALL_PERIODS 3.0f                    /* let go: back to the echo's own feedback over three echo periods */
#define SP_LIM 0.5f                             /* the soft limit: the loop's level (the tape clips at 2.7) */
#define SP_FEED 0.25f                           /* the mix into the echo while held (through the throw's send: THROW is 1), so there is always something to spiral */
#define SPL_TANK 3.5f                           /* the splash: the snare's and the clap's share into the tank (their own: about 0.02); the tank's lines peak near 0.8 of their 2.0 */
#define SPL_FLOOR 0.04f                         /* the Reverb knob's send counted at least this (its 20): the extra send at most 88 */
static float so_c[2][4], so_s[2][2], so_g, so_tgt;   /* SUB OUT: the two sections' coefficients and states, the cut's share now and its target */
static uint8_t so_wait;                         /* SUB OUT let go: back on the next beat */
static float sp_mix, sp_feed;                   /* SPIRAL: the soft limit's share; the feed now (sp_amt: with the heads) */
static float spl_send;                          /* SPLASH: the extra send now */

EN_INL float sp_soft(float x)                   /* the spiral's soft limit: a rational tanh at SP_LIM, faded in with the spiral */
{
    float u;
    if (sp_mix <= 0.0f)                         /* (no spiral: the echo as it is, no division) */
        return x;
    u = x * (1.0f / SP_LIM);
    u = u > 3.0f ? 3.0f : u < -3.0f ? -3.0f : u;
    return x + (SP_LIM * u * (27.0f + u * u) / (27.0f + 9.0f * u * u) - x) * sp_mix;
}

EN_INL float subout(float x)                    /* one sample of the mid: the low end cut by so_g */
{
    float h = x;
    int i;
    if (so_g <= 0.0f && so_tgt <= 0.0f)
        return x;
    so_g = so_tgt > so_g ? fm_minf(so_g + SO_STEP, 1.0f) : fm_maxf(so_g - SO_STEP, 0.0f);
    for (i = 0; i < 2; i++) {                   /* TPT SVF, the high-pass: what the band and the low leave */
        const float *c = so_c[i];
        float *s = so_s[i];
        const float v3 = h - s[1], v1 = c[0] * s[0] + c[1] * v3, v2 = s[1] + c[1] * s[0] + c[2] * v3;
        s[0] = 2.0f * v1 - s[0];
        s[1] = 2.0f * v2 - s[1];
        h = h - c[3] * v1 - v2;
    }
    if (so_g <= 0.0f)                           /* out: the filter starts from rest next time (its first output is its input: no click) */
        so_s[0][0] = so_s[0][1] = so_s[1][0] = so_s[1][1] = 0.0f;
    return x + (h - x) * so_g;
}

static void so_beat(void)                       /* a beat (tick): SUB OUT let go comes back now */
{
    if (so_wait) {
        so_wait = 0;
        so_tgt = 0.0f;
    }
}

/* one sample of both: the input (a mono send) to the tape's heads (el, er) and the Echoplex (xl, xr) */
static inline void echoes(float in, float *el, float *er, float *xl, float *xr)
{
    float y;
    int t = plex_w - PLEX_TAP;
    if (shed3) {                                 /* shed level 3: no Echoplex (the tape alone) */
        *xl = *xr = 0.0f;
        tape_acc += in;
        goto tape_part;
    }
    y = (float)plex[plex_w] * (1.0f / 12000.0f);         /* the Echoplex: 160 ms, fed back, darker */
    plex_lp += 0.35f * (y - plex_lp);
    plex_lp2 += 0.35f * ((float)plex[t < 0 ? t + PLEX_N : t] * (1.0f / 12000.0f) - plex_lp2);
    plex[plex_w] = s16(in + 0.55f * plex_lp);
    if (++plex_w >= PLEX_N)
        plex_w = 0;
    *xl = plex_lp;
    *xr = plex_lp2;
    tape_acc += in + 0.3f * plex_lp;
tape_part:
    if (++tape_ph >= 4) {                        /* the tape, a quarter of the time */
        float d, h1, h2, fb;
        tape_ph = 0;
        echo_len += (echo_len_t - echo_len) * 0.001f;
        head2 += head2_v;
        d = echo_len * (1.0f + 0.003f * motion * mod[5].v);   /* wow */
        if (d > (float)(TAPE_N - 4))
            d = (float)(TAPE_N - 4);
        h1 = tape_read(d);
        h2 = tape_read(d * head2);
        tape_lp += 0.55f * (h1 + fb_lean * (h2 - h1) - tape_lp);   /* each time round: darker, thinner */
        tape_hp += 0.03f * (tape_lp - tape_hp);
        fb = sp_soft(tape_lp - tape_hp);         /* (SPIRAL: held under its limit) */
        if (++tape_w >= TAPE_N)
            tape_w = 0;
        tape[tape_w] = s16(tape_acc * 0.25f + echo_fbx * fb);
        tape_acc = 0.0f;
        tape_p1 = tape_c1;
        tape_p2 = tape_c2;
        tape_c1 = h1;
        tape_c2 = h2;
    }
    {   /* between the tape's samples: a line from the last to the next; then to the field */
        float f = (float)tape_ph * 0.25f;
        float h1 = tape_p1 + (tape_c1 - tape_p1) * f, h2 = tape_p2 + (tape_c2 - tape_p2) * f;
        *el = hg[0] * h1 + hg[2] * h2;
        *er = hg[1] * h1 + hg[3] * h2;
    }
}

