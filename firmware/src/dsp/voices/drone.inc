/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ----------------------------------------------------------------- drone --- */
/* (bass in the code) Three saws a few cents apart and a sub-octave sine, through two low-passes in a
 * row (24 dB, the first resonant), a little driven. The note hardly moves (the chord's root, gliding
 * when the chord changes); what moves is the filter: CUTOFF and RESO, its envelope (retriggered on
 * each chord or every 1 .. 8 bars), its LFO (to the cutoff, the pitch, the level or the drive), a slow
 * random drift, the arc, and the sections (it closes in a breakdown, opens through the build). */
static struct {
    float ph[3], sph, mph, note, target, amp;   /* mph: Metal's modulator, Sync's slave */
    float s[8], c1[4], c2[4], c3[4], c4[4];     /* the filter's SVF stages: their states, their coefficients (LP 24 two, LP 48 four) */
    float lad[4], lg, lres;                     /* the ladder's four poles, its coefficient and its feedback */
    float fs[2];                                /* the Reese family's vowel: a band-pass's state */
    uint8_t bf;                                 /* the filter type the states and coefficients are for (EN_BF_*) */
    float env;                                  /* its envelope, 0..1 */
    float gtarget;                              /* the chord's root, while the keys play it */
    uint8_t midi_note, rest, env_up;            /* env_up: attacking */
    uint8_t play;                               /* played from the keys */
} bass;
/* The bass filter. LP 24: two SVF stages, the first resonant, the second a little above. LP 48: four SVF stages at the cutoff,
 * damped as an 8th-order Butterworth, the resonance on the least damped: the old-school wobble's steep cut. LADDER: four one-poles
 * with a saturated feedback (Moog's): the resonance thins the bass as it rises. The type is the player's (en_bass_filter) or, by
 * default, the sound's own. */
const char *const EN_BF_NAME[EN_BF_N] = {"By sound", "LP 24", "LP 48", "Ladder"};
static uint8_t bf_type;                         /* EN_BF_*: EN_BF_SOUND takes the sound's family's (BFAM) */
/* THE BASS FAMILIES: a hidden field on each sound that sets how its notes' roles shape it, and
 * its default filter. CLEAN: the sub flat note to note, the top moving far, LP 48's steep wobble. DRIVEN:
 * short riff notes, each its own level and cutoff. REESE: two saws close together (22 cents), a vowel at
 * 650 Hz, the ladder. DEEP: long holds struck again, the top low but there. CHORD: the fifth in the top. */
enum { BFAM_CLEAN, BFAM_DRIVEN, BFAM_REESE, BFAM_DEEP, BFAM_CHORD, BFAM_N };
static const uint8_t DRONE_FAM[EN_NSOUND] = {
    BFAM_DRIVEN, BFAM_DEEP, BFAM_DRIVEN, BFAM_DRIVEN, BFAM_REESE, BFAM_DRIVEN, BFAM_CLEAN, BFAM_CHORD,   /* Saws .. Organ */
    BFAM_DEEP, BFAM_DEEP, BFAM_DRIVEN, BFAM_REESE, BFAM_CHORD, BFAM_CLEAN, BFAM_CLEAN, BFAM_DRIVEN,      /* Rumble .. Bright */
    BFAM_DRIVEN, BFAM_CLEAN, BFAM_CLEAN, BFAM_CLEAN, BFAM_REESE, BFAM_REESE, BFAM_DRIVEN, BFAM_DEEP,     /* Wub .. Void */
    BFAM_REESE, BFAM_DRIVEN, BFAM_DEEP, BFAM_CLEAN, BFAM_CHORD, BFAM_CLEAN};                            /* Boil .. Wail */
static const struct {
    uint8_t bf;                                 /* the default filter */
    float spread, sub_db, gate;                 /* the riff's top spread (x the style's), the sub's level by place (dB), the gate (x Length) */
    uint8_t strikes;                            /* held notes struck this many more times a bar */
} BFAM[BFAM_N] = {
    {EN_BF_LP48, 1.3f, 0.5f, 1.0f, 0},          /* CLEAN */
    {EN_BF_LP24, 1.0f, 2.5f, 0.7f, 0},          /* DRIVEN */
    {EN_BF_LADDER, 0.8f, 1.5f, 1.0f, 0},        /* REESE */
    {EN_BF_LP24, 0.6f, 1.0f, 1.0f, 1},          /* DEEP */
    {EN_BF_LP24, 0.8f, 2.0f, 1.0f, 0}};         /* CHORD */
static uint32_t mix32(uint32_t h)               /* an integer hash: the same input, the same well-spread output */
{
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}
EN_INL int bass_fam(void) { return DRONE_FAM[(unsigned)par[P_DR_INST] < EN_NSOUND ? par[P_DR_INST] : 0]; }
static const float FORMANT_C[3] = {0.9454007f, 0.0438078f, 0.0020300f};   /* the vowel: svf_coefs at 650 Hz, damping 1.2 */
#define BF_LP48_K 0.390f                        /* the least damped stage of an 8th-order Butterworth, at no resonance */
#define BF_LADDER_G 0.6f                        /* the ladder's coefficient at most (about 6.4 kHz): its one-poles stay stable */

EN_INL float bf_sat(float v)                    /* the ladder's feedback: a soft clip without a division, flat at +-1.5 */
{
    v = v > 1.5f ? 1.5f : v < -1.5f ? -1.5f : v;
    return v - 0.148148148f * v * v * v;
}
static float bl_env, bl_gate;                   /* the bass line's top's envelope, 0..1, and the samples its note still holds */
static float bl_fall = 0.99994785f;             /* the top's fall a sample while its note holds (the style's: DK_BL_FALL_TABLE) */
static uint8_t bl_up, bl_kick, bl_beat;         /* attacking; the kick hit this step; the notes since the bar (the riff's place) */
/* the sub's own envelope: a soft attack, half the top's fall while the note holds, a slow release, so the sub holds while the top
 * moves (the references' sub and top hardly correlate) */
#define SB_ATTACK_S 0.02f
#define SB_RELEASE 0.99909f                    /* 25 ms a third: about 100 ms to silence */
static float sb_env, sb_fall = 0.99997392f;
static uint8_t sb_up;
static const int8_t BASS_LAYERS[][5] = DK_BASS_LAYERS_TABLE;
STYLE_ROWS(BASS_LAYERS);
/* A bass sound swapped in plays as loud as the piece's own: the bass level was set for home, the sound playing when the piece was
 * taken up (en_bass_home), and each sound's loudness in each style is measured (DK_DRONE_LOUD_TABLE). Home playing: exactly 1. */
static const int8_t DRONE_LOUD[][EN_NGENRE] = DK_DRONE_LOUD_TABLE;
_Static_assert(sizeof DRONE_LOUD / sizeof DRONE_LOUD[0] == EN_NSOUND, "DRONE_LOUD needs a row per bass sound");
#define SWAP_DB_MAX 12
#define SWAP_K (1.0f / (0.005f * EN_SR))      /* the gain's glide: 5 ms */
static uint8_t bass_home = 255;                 /* EN_NSOUND or more: none yet */
static float swap_g = 1.0f;
EN_INL int bass_swap_db(int g, int home, int snd)   /* (inline: render_bass runs from RAM, too far to call flash) */
{
    int d;
    if ((unsigned)g >= EN_NGENRE || (unsigned)home >= EN_NSOUND || (unsigned)snd >= EN_NSOUND)
        return 0;
    d = DRONE_LOUD[home][g] - DRONE_LOUD[snd][g];
    return d < -SWAP_DB_MAX ? -SWAP_DB_MAX : d > SWAP_DB_MAX ? SWAP_DB_MAX : d;
}
int en_bass_swap_db(int g, int home, int snd) { return bass_swap_db(g, home, snd); }
static float bass_vol, reso_k = 1.0f;
static const float GLIDE_K = 1.0f / (0.6f * EN_SR);
static float brk;                               /* the sections, smoothed: +1 breakdown, -0.5 build, 0 groove */
static float duck_env, duck_dec = 0.9997f;      /* the kick's sidechain: 1 just hit, falling */

