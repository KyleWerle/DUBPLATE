/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* THE NOTE ROLES: a bass-line note is the phrase's drop note, a riff note, a deep note (a riff note that takes the whole sub where the
 * style plays its sub as accents), a ghost between them; a held note's top is re-struck on the beat while the sub holds. A role sets
 * the note's sub and top levels and where its filter starts (octaves, opening back to the page's over about 100 ms) */
enum { BR_RIFF, BR_DROP, BR_GHOST, BR_DEEP };
static float bl_top_g = 1.0f, bl_sub_g = 1.0f, bl_cut;
#define BL_CUT_OPEN 0.9927f                     /* bl_cut's return to 0 every 32 samples: about 100 ms */
#define BL_STRIKE_CUT (-0.6f)                   /* a struck top starts this far under (octaves) */
#define BL_GHOST_P 0.3f                         /* the chance a gap takes a ghost (while the bar has ghosts left) */
static uint8_t bl_ghosts, bl_strikes;           /* this bar's ghosts and re-strikes still to come */
static uint8_t bl_strike_n;                     /* the strikes a bar this phrase: the piece's own count, or 0 while they are out */
