/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE EXPANSION: in most styles the acid lane plays from the bass line's notes, not its own loop: LOCK with them (the octave, the
 * fifth; HEAVY and MINIMAL now and then the tritone or the minor sixth), ANSWER in their rests, OVER while a note holds (the
 * chord's third, sixth, minor seventh). Each 4-bar phrase repeats its choices bar to bar; a ghost gets no acid note. A frozen
 * or recorded line (P_AC_LOCK) is the player's and plays as written. The sound and its pages stay the acid's. */
enum { AX_FREE, AX_LOCK, AX_ANSWER, AX_OVER };
static const int8_t AC_EXP[][4] = DK_AC_EXP_TABLE;
STYLE_ROWS(AC_EXP);
static const struct { uint8_t exp_parts, exp_odds, strike_parts, strike_odds; } BASS_ARR[] = DK_BASS_ARR_TABLE;
STYLE_ROWS(BASS_ARR);
static uint8_t ax_mode, ax_left, ax_in;         /* ax_in: the expansion plays this phrase */
static float ax_wob, ax_res = 1.0f;             /* the expansion's share of the bass's wobble and its resonance on the acid's (render_acid) */
#define AX_SEED 0x9E3779B9u
static uint32_t ax_rng = AX_SEED;
#define AX_P_LOCK 0.75f                         /* the chance a step takes a note: with a bass note, */
#define AX_P_ANSWER 0.6f                        /* in a rest, */
#define AX_P_OVER 0.45f                         /* over a held note */
static void ax_bar(int p)                       /* each bar: the notes it may play; each phrase: the mode, in or out (p: the groove's part) */
{
    static int genre = -1;                     /* the style the phrase was decided in */
    const int8_t *x = AC_EXP[chord_genre];
    if (!((bars - 1u) & 3u) || genre != chord_genre) {   /* a phrase's first bar (`bars` counts the bar just begun), or a new style */
        genre = chord_genre;
        ax_rng = ax_rng * 1664525u + 1013904223u;
        ax_mode = (uint8_t)(x[0] == AX_FREE && (int)(ax_rng >> 25) < x[3] * 128 / 100 ? AX_LOCK : x[0]);
        ax_wob = ax_mode == AX_FREE ? 0.0f : (float)x[1] * 0.01f;
        ax_res = ax_mode == AX_FREE ? 1.0f : (float)x[2] * 0.01f;
        {   /* in or out for the phrase */
            ax_rng = ax_rng * 1664525u + 1013904223u;
            ax_in = (uint8_t)((BASS_ARR[chord_genre].exp_parts >> p & 1u) && (int)(ax_rng >> 25) < BASS_ARR[chord_genre].exp_odds * 128 / 100);
        }
    }
    if (!(BASS_ARR[chord_genre].exp_parts >> p & 1u))
        ax_in = 0;                              /* a part without it (the intro): out at once, not at the phrase's end */
    ax_left = (uint8_t)((par[P_AC_DENS] * 8 + 50) / 100);   /* Density: 0 .. 8 notes a bar */
}
static float ax_u(int st, int k)               /* the phrase's choice k at step st, 0 .. 1: the same each bar of the phrase */
{
    const uint32_t h = mix32(((uint32_t)st * 2654435761u) ^ (((bars - 1u - bar_base) >> 2) * 40503u) ^ ((uint32_t)k * 2246822519u) ^ (uint32_t)chord_genre ^ step_salt);
    return (float)(h & 1023u) * (1.0f / 1023.0f);
}
static int bl_in_scale(int n);                  /* (bass.inc) */
static int ax_step(int st, int32_t wait)        /* 1: the expansion played this step (or chose a rest) */
{
    static const int8_t LOCK_IV[4] = {0, 7, 12, 0}, OVER_IV[4] = {3, 9, 10, 7};
    const int held = !bl_lined() || bl_gate > 0.0f || bl_wait > 0, dread = chord_genre == DK_HEAVY || chord_genre == DK_MINIMAL;
    const float u = ax_u(st, 0), v = ax_u(st, 1);
    int play = 0, iv = 0, n;
    if (ax_mode == AX_FREE || par[P_AC_LOCK] || acid.play)
        return 0;
    if (!ax_in)
        play = 0;
    else
    if (ax_mode == AX_LOCK) {
        play = bl_struck && u < AX_P_LOCK;
        iv = dread && v > 0.85f ? (v > 0.93f ? 6 : 8) : LOCK_IV[(int)(v * 4.0f) & 3];
    } else if (ax_mode == AX_ANSWER && bl_lined()) {   /* after the bass's note has spoken (a drone never does: it is moved over) */
        play = bl_age >= 2 && !(st & 1) && u < AX_P_ANSWER;
        iv = v < 0.5f ? 7 : 12;
    } else {
        play = !bl_struck && held && !(st & 1) && u < AX_P_OVER;
        iv = OVER_IV[(int)(v * 4.0f) & 3];
        if (iv == 3 && chord_nt > 1)
            iv = (chord_pcs[1] - chord_pcs[0] + 12) % 12;   /* the chord's own third */
    }
    if (!play || !ax_left || !bl_last_n || sec == SEC_BREAK || (bl_endg == END_DIVE && st >= 12)) {
        if (acid.gate_left < 0) {             /* a slide into a rest: let go */
            acid.gate_left = 0;
            acid.amp_t = 0.0f;
        }
        return 1;
    }
    ax_left--;
    n = bl_in_scale(bl_last_n + 12 + iv);       /* an octave over the bass, then Lead oct, in the acid's register (28 .. 96) */
    while (n > 72)
        n -= 12;
    n += 12 * par[P_AC_OCT];
    while (n > 96)
        n -= 12;
    while (n < 28)
        n += 12;
    if (ac_wait > 0) {
        ac_wait = 0;
        acid_fire();
    }
    ac_pend.n = n;
    ac_pend.slid_ok = (uint8_t)(bl_moved && ax_mode == AX_LOCK);   /* slides only where the bass moves */
    ac_pend.dec = 0.06f * fm_exp2f((float)par[P_AC_DEC] * 0.05f);
    ac_pend.acc = (uint8_t)(ax_mode == AX_LOCK ? !(st & 3) : u < 0.15f);   /* locked: accented where the bass's downbeats are */
    ac_pend.hat = 0;
    ac_pend.slide = 0;
    if (wait > 0)
        ac_wait = wait;
    else
        acid_fire();
    return 1;
}
static uint8_t riser_cut;                         /* the drop: the build's riser is cut at once (its high-pass would thin the first kick) */
static uint8_t fill_q, fill_bar, dj_sync, drop_hit;   /* a fill asked for the next bar; this bar's; the DJ follows the chords; the drop's impact is due */
static uint8_t sn_drop;                         /* bar lines left for the drop's snare (its first backbone after the drop) */
/* SECTIONS by genre (audit M-13): what a breakdown keeps (the kick: house, techno, dub; the hats: drum and bass), how far the pad rises in it (percent),
 * how many bars a build takes (a trap's two, a house's eight), and whether the kick comes back for the build's last bar (the four on the floor) */
static const dk_sect_t SECT[] = DK_SECT_TABLE;   /* per genre, from dk_styles.h */
STYLE_ROWS(SECT);
static int sec_n = 4;                           /* the build's length in bars (from SECT when it starts) */
static float snr_rise;                          /* the snare's pitch, semitones: it climbs through a build */
static uint8_t crash_next, fill_kind;           /* the next open hat is the drop's crash (long); this bar's fill */
static uint8_t fill_q_kind;                     /* the fill asked for the next bar: its kind + 1 (THE FILLS' FG_*: a gesture, the kick out or THIN), or 0 for the style's pick */
#define FILL_KICK_OUT 6                         /* a fill's kind after the gestures: the kick out for the bar (THE FILLS' FG_KICK; THIN follows it) */
