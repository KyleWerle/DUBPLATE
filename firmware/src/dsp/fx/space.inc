/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------------------------ space --- */
static float echo_send, rev_send, echo_len, echo_len_t, echo_fb = 0.55f, echo_fbx = 0.55f;   /* echo_fbx: with a throw */
static float rev_in_gain = 1.0f;                /* falls to 0 while frozen */
/* the reverb sits low under the mix: space, not splash, so the mix keeps its dynamics. Its return, the clap's and the snare's
 * sends (the hits stay dry and punchy), and a low-pass on its input (Hz) that keeps the noise's top out of the tank */
#ifndef RV_RET
#define RV_RET 0.5f
#endif
#ifndef RV_CLAP
#define RV_CLAP 0.3f
#endif
#ifndef RV_SNARE
#define RV_SNARE 0.22f
#endif
#ifndef RV_TOP_K
#define RV_TOP_K 0.51f                          /* a one-pole at 5 kHz: 1 - exp(-2 pi 5000 / 44100) */
#endif
static float rv_top;                            /* the low-pass's state */
#ifndef EC_RET
#define EC_RET 1.0f                             /* the echo's return into the mix */
#endif

