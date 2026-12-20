/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ----------------------------------------------------------------- noise --- */
/* A bed of noise, in eight colours: white; pink (-3 dB an octave, Paul Kellet's filter); brown (-6 dB,
 * a leaky sum); blue (+3 dB: pink, differenced); violet (+6 dB: white, differenced); grey (loud at both
 * ends, as the ear hears flat); black (mostly silence: crackle, as dust on vinyl); yellow (pink through
 * a band-pass at ~1.8 kHz: a radio's hiss). TONE closes a low-pass on it; PUMP ducks it with the kick,
 * harder than the rest. Two generators, left and right. */
typedef struct {
    float b0, b1, b2, br, pw, pp, y1, y2, crack, lp, r1, r2;
    uint32_t rng, cnt, burst;                   /* (burst: the pops' mood, 1 a burst, 0 a calm) */
} nz_t;
/* The vinyl's pops, fitted to a record's measured surface (tools/sounds/crackle_fit.py: 805 pops in 96.5 s, the loudest -1 dB,
 * the bed -57.5 dB). They come in two moods, each a steady chance at its own rate: after each pop the mood stays or turns.
 * A pop's peak is read between 17 quantiles (dB under the loudest) by one draw; its length between 17 quantiles (ms) by the
 * same draw VN_CORR of the time, else by its own, so a loud pop tends to ring longer. */
#define VN_BURST 1.833f                         /* the burst's rate against the mean */
#define VN_CALM 0.688f                          /* the calm's */
#define VN_STAY_B 0.85f                         /* the chance a burst goes on after a pop */
#define VN_STAY_C 0.85f                         /* the chance a calm does */
#define VN_CORR 0.84f                           /* the chance a pop's length takes its peak's draw */
#define VN_REF 1.5f                             /* the loudest pop's peak: it sets the crackle's energy a second under the Level and Crackle knobs */
#define VN_FALL 3.45f                           /* ln 31.6: a pop falls 30 dB over its length */
static const float VN_PK_DB[17] = {-29.3f, -28.4f, -27.4f, -26.3f, -25.8f, -25.4f, -24.8f, -24.1f, -22.8f, -21.7f, -19.7f, -18.3f, -17.0f, -15.3f, -12.9f, -8.8f, 0.0f};
static const float VN_MS[17] = {2.00f, 2.00f, 2.00f, 2.00f, 2.02f, 2.02f, 2.04f, 2.04f, 2.06f, 2.09f, 2.09f, 2.11f, 2.15f, 2.27f, 2.94f, 3.95f, 6.87f};
static nz_t nz[2] = {{.rng = 0x1234567u}, {.rng = 0x89ABCDEu}};
static float noise_vol, nz_lp_k = 0.5f, nz_pump;
static int nz_color;

