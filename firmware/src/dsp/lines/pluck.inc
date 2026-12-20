/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------------ the counter-melody --- */
/* PLUCK: a counter-melody: two plucked FM voices (taking turns, so a tail rings on under the next note) playing an arpeggio of the chord's
 * tones over RANGE octaves, in a STYLE (up, down, up and down, random, skipping, thirds), at a RATE (1/8, 1/16, 1/4, dotted 1/8), a note
 * for each step with the chance DENSITY gives it (fewer in a breakdown). Its sounds are FM at their own ratios: each decays over DECAY. */
/* A sound: the modulator's ratio, the FM index i0 + i1 x its envelope, rise (the index grows as the note fades), the gain, and kd, how many times
 * faster the index's envelope falls than the amplitude's: the top dies before the body (the pluck's own; the arp's voice ignores it) */
typedef struct { float fr, i0, i1; uint8_t rise; float g, kd; } cm_snd_t;
#define CM_NPLAIN 12                            /* the plain FM sounds; from here the DX voices (fm6.inc) */
#define CM_FELT EN_NCMDRAW                      /* FOG PIANO, after the DX voices and the loaded ones (voices/felt.inc) */
#define CM_DX(sn) ((sn) >= CM_NPLAIN && (sn) < CM_FELT)
/* Velocity is level and brightness, plain sounds and DX voices alike: a note's level follows its velocity, and its FM index rises with
 * the level over CM_VEL0, the velocity the sounds were voiced at (the louder notes brighter, the softer darker), by the sound's family */
#define CM_VEL0 0.85f
/* The pluck's families: how a sound answers the note's level, how its pitch settles and
 * how wide it sits. bright: octaves of FM index for each octave of level (about +900 cents of centroid per 6 dB for 1: the woods keep
 * their colour when struck hard, the keys and strings open up); drop: the cents a full-level note starts sharp, settling over drop_ms
 * (a knock's and a droplet's fall; a bell's is small); width: how far a note may sit from the middle, its side scaled down under about
 * 300 Hz so the low notes stay mono. A note's pan is a gain on each side, never a phase: the mono sum is the note as it was. */
typedef struct { float bright; uint8_t drop, drop_ms; float width; } cm_fam_t;
enum { CF_WOOD, CF_DROP, CF_BELL, CF_KEY, CF_STRING, CF_NEON, CF_SOFT, CF_FELT, CF_NFAM };
static const cm_fam_t CM_FAM[CF_NFAM] = {
    {0.10f, 30, 8, 0.35f},     /* WOOD: blocks, mallets, knocks (TIMBER: +90 cents a 6 dB) */
    {0.15f, 45, 18, 0.50f},    /* DROP: near-sines (DROPLET: +135 cents; 45 % of the references move 20 cents or more) */
    {0.15f, 12, 6, 0.50f},     /* BELL: bells, glass, metal (CRYSTAL: +135 cents; the widest in the references) */
    {0.50f, 0, 0, 0.35f},      /* KEY: electric pianos, keys (AMBER: +476 cents) */
    {0.45f, 0, 0, 0.35f},      /* STRING: plucked strings (FILAMENT: +385 cents) */
    {0.40f, 0, 0, 0.25f},      /* NEON: bright synth plucks and stabs (+343 cents) */
    {0.35f, 0, 0, 0.15f},      /* SOFT: pads, ghosts, felt, low voices (PHANTOM, MOSS: +390 cents; near mono) */
    {1.0f, 0, 0, 0.30f},       /* FELT: FOG PIANO, its index following the level one for one (voices/felt.inc takes the rest) */
};
static const uint8_t CM_FAMILY[EN_NCMSND] = {
    CF_NEON, CF_WOOD, CF_KEY, CF_DROP, CF_BELL, CF_BELL, CF_BELL, CF_NEON, CF_NEON, CF_STRING, CF_DROP, CF_BELL,   /* Pluck .. Glass */
    CF_KEY, CF_BELL, CF_SOFT, CF_STRING, CF_DROP, CF_WOOD, CF_NEON, CF_WOOD, CF_SOFT, CF_SOFT, CF_BELL, CF_WOOD,   /* TINE EP .. HOLLOW WD */
    CF_NEON, CF_SOFT, CF_BELL, CF_SOFT, CF_STRING, CF_WOOD, CF_SOFT, CF_BELL, CF_STRING, CF_BELL, CF_SOFT, CF_STRING,   /* CLAV BITE .. WIRE GTR */
    CF_WOOD, CF_STRING, CF_WOOD, CF_NEON, CF_NEON, CF_KEY, CF_KEY, CF_BELL, CF_SOFT, CF_KEY, CF_WOOD, CF_SOFT,   /* DEAD MUTE .. MOLD WIND */
    CF_STRING, CF_NEON, CF_BELL, CF_STRING, CF_STRING, CF_DROP, CF_WOOD, CF_SOFT, CF_KEY, CF_BELL, CF_NEON, CF_STRING,   /* CRYPT HRP .. DUSK KOTO */
    CF_SOFT, CF_SOFT,                                                                                                  /* the loaded voices */
    CF_FELT,                                                                                                           /* FOG PIANO */
};
static const cm_snd_t CM_SOUND[CM_NPLAIN] = {
    {2.0f, 0.2f, 2.2f, 0, 1.0f, 3.0f},     /* Pluck */
    {4.0f, 0.05f, 1.3f, 0, 1.0f, 3.0f},    /* Marimba */
    {1.0f, 0.25f, 0.9f, 0, 1.05f, 3.0f},   /* E.Piano */
    {5.4f, 0.04f, 0.8f, 0, 1.0f, 2.0f},    /* Kalimba */
    {3.5f, 0.15f, 1.8f, 0, 1.0f, 2.0f},    /* Bell */
    {4.01f, 0.05f, 0.5f, 0, 1.0f, 2.0f},   /* Vibes */
    {2.76f, 0.2f, 1.8f, 0, 0.95f, 2.0f},   /* Gong */
    {3.0f, 0.5f, 1.2f, 0, 1.0f, 3.0f},     /* Clav */
    {1.5f, 0.35f, 1.6f, 0, 1.0f, 3.0f},    /* Digital */
    {1.0f, 0.12f, 1.3f, 0, 1.0f, 3.0f},    /* Nylon: a soft string, its top falling three times faster than the body */
    {1.0f, 0.0f, 0.0f, 0, 1.15f, 1.0f},    /* Bleep: a plain sine */
    {7.01f, 0.1f, 1.0f, 0, 0.9f, 2.0f},    /* Glass */
};
/* 1.0.5: more sounds for the arp alone (arp_snd 13 on), dark techno: sharp saw-like plucks, stabs, a sub and metal; the pluck's own list is unchanged */
#define ARP_NX 6
static const cm_snd_t ARP_X[ARP_NX] = {
    {1.0f, 0.9f, 2.8f, 0, 1.0f, 0.0f},     /* Saw pluck */
    {1.5f, 0.5f, 2.4f, 0, 1.0f, 0.0f},     /* Dark stab */
    {2.0f, 0.8f, 3.0f, 0, 0.9f, 0.0f},     /* Rave stab */
    {0.5f, 0.3f, 2.0f, 0, 1.1f, 0.0f},     /* Sub zap */
    {5.19f, 0.2f, 1.6f, 0, 0.9f, 0.0f},    /* Metal tick */
    {1.41f, 0.3f, 2.2f, 0, 0.95f, 0.0f},   /* Iron bell */
};
const char *EN_CM_SOUND[EN_NCMSND] = {"Pluck", "Marimba", "E.Piano", "Kalimba", "Bell", "Vibes", "Gong", "Clav", "Digital", "Nylon", "Bleep", "Glass",
    "TINE EP", "GLS TOLL", "SUB PULSE", "DREAD GUT", "DEWDROP", "LOG SKIN", "MELODICA", "BONE PICK", "FELT KEY", "IRON BASS", "DUB VIBES", "HOLLOW WD", "CLAV BITE", "FUNRL STR", "SHARD BAR", "WRAITH", "DIRGE HRP", "DEAD KAL", "AIR FLUTE", "RUST PANS", "DUB GTR", "DOOM TUB", "SLD MOAN", "WIRE GTR", "DEAD MUTE", "DRIVE GTR", "ROT SLAP", "DUB SIREN", "SQR PLUCK", "MUTE KEYS",
    "ASH PIANO", "VOID BELL", "GRAVE HUM", "SKANK", "MARIMBULA", "MOLD WIND", "CRYPT HRP", "NEON KNL",
    "TOMB GONG", "CLD HARPS", "DARK PIZZ", "ACID RAIN", "COAL DRUM", "WIDOW FLT", "DUST KEYS", "HOLLOW BL", "SLAG PICK", "DUSK KOTO",
    "(empty)", "(empty)", "FOG PIANO"};
const char *const EN_CM_STYLE[EN_NCMSTYLE] = {"Up", "Down", "Up-down", "Random", "Skip", "Thirds"};
const char *const EN_CM_RATE[5] = {"1/4", "3/16", "1/8", "1/16", "1/2"};   /* slowest to fastest, then the half bar (saves store the value, so it comes last) */
#include "../voices/fm6.inc"
#define BLK_FM 256                              /* = BLK (checked below) */
#define FM_OUT 0.22f                            /* the DX voices' level against the plain sounds; FM_GAIN: each patch's, to level them */
/* fmcal levels each voice's peak to the plain sounds'; the ear hears loudness, and a voice that sustains sits 30-40 dB above a plain pluck 0.3 s into
 * a note (audit M-65), so the sustaining ones are taken down 8 dB (x0.40; x0.42 nylon and harp, x0.55 steel drum) and the percussive ones stay */
/* the ringing plucks (bells, tolls, gongs, glass, harps, vibes) throw more into the echo and the reverb: a bell rings into space, not out
 * dry, whatever the piece's Echo is set for (a flipped bell in MINIMAL is too dry without it); the DUB SIREN too, a siren being thrown to the echo */
enum { CM_BELL = 4, CM_VIBES = 5, CM_GONG = 6, CM_NYLON = 9, CM_GLASS = 11 };
enum { DK_GLS_TOLL = 1, DK_DUB_VIBES = 10, DK_DIRGE_HRP = 16, DK_DUB_SIREN = 27,
       DK_VOID_BELL = 31, DK_CRYPT_HRP = 36, DK_TOMB_GONG = 38, DK_CLD_HARPS = 39, DK_DARK_PIZZ = 40, DK_HOLLOW_BL = 45 };
#define CM_RING_ES 2.0f
#define CM_RING_RS 1.6f
static int cm_rings(int snd)
{
    switch (snd) {
    case CM_BELL: case CM_VIBES: case CM_GONG: case CM_GLASS:
    case CM_NPLAIN + DK_GLS_TOLL: case CM_NPLAIN + DK_DUB_VIBES: case CM_NPLAIN + DK_DUB_SIREN: case CM_NPLAIN + DK_DIRGE_HRP: case CM_NPLAIN + DK_VOID_BELL: case CM_NPLAIN + DK_CRYPT_HRP:
    case CM_NPLAIN + DK_TOMB_GONG: case CM_NPLAIN + DK_CLD_HARPS: case CM_NPLAIN + DK_HOLLOW_BL:
        return 1;
    default:
        return 0;
    }
}
static const float FM_GAIN[EN_NCMFM] = {0.98f, 1.51f, 0.91f, 1.81f, 2.0f, 3.75f, 3.6f, 9.0f, 1.92f, 0.91f, 4.9f, 5.5f, 6.00f, 6.00f, 3.0f, 1.6f, 2.52f, 10.0f, 2.45f, 1.59f, 5.7f, 1.16f, 2.69f, 3.02f, 6.00f, 1.4f, 9.0f, 2.2f, 2.9f, 3.16f, 1.0f, 1.70f, 1.86f, 2.25f, 3.6f, 1.02f, 2.78f, 1.46f, 2.90f, 6.00f, 2.7f, 6.00f, 6.00f, 2.2f, 2.4f, 3.64f, 3.04f, 1.3f, 0.5f, 0.5f};   /* DARK-1: tests/host/fmcal on the dark voices (capped at 6); the click plucks (DEAD KAL, BONE PICK, ROT SLAP, HOLLOW WD) 3.5-4.5 dB over it, their energy being a few ms; the melodic voices in slots 3, 4, 6, 8, 10, 14, 15, 18, 20, 25, 27, 28, 29, 32, 33, 34, 40, 43, 44, 46 and 47 levelled by their RMS against the pool sounds (alone in a piece, about -40 dB); loaded voices 0.5 */   /* (the loaded voices: not measured, a sustaining voice's -6 dB) */
/* the DX voices are rendered by the other core, a chunk ahead: its job renders this chunk's samples into a ring, and the first core plays the ones from
 * FM_D samples before (a chunk), so it never waits for them; the cost is that they sound 5.8 ms late */
#define FM_R 512
#define FM_D 256
static float fm_fifo[2][FM_R] EN_POOL;      /* left, right */
static uint32_t fm_ctr;                         /* samples gone by (the first core's) */
static float fm_ol[BLK_FM] EN_POOL, fm_or[BLK_FM] EN_POOL, fm_rs[BLK_FM] EN_POOL, fm_es[BLK_FM] EN_POOL;   /* the DX voices' part of the mix and the sends */
/* ie, di: the index's envelope and its decay; ib: the hit's index scale; pd, pk: the pitch's offset (a ratio over 1) and its settling;
 * pan: -1 left .. 1 right */
static struct { float ph, ps, inc, env, dm, vel, ie, di, ib, pd, pk, pan; uint32_t age; } cm[2];
#define CM_SEED 0x6A09E667u
static uint32_t cm_rng = CM_SEED;               /* the pluck's own random numbers (off frand): its ghosts and each hit's variation */
static float cm_rand(void)
{
    cm_rng = cm_rng * 1664525u + 1013904223u;
    return (float)(cm_rng >> 8) * (1.0f / 16777216.0f);
}
static float cm_vol;
static int cm_i, cm_alt;
static uint8_t cm_f[EN_CM_SLOTS], cm_g[EN_CM_SLOTS], cm_ix[EN_CM_SLOTS], cm_vl[EN_CM_SLOTS];   /* the pluck's loop (deja vu): a slot heard (f), its gate, its place in the chord's tones (octave leap in bit 7 and 6: up, down), its velocity */
static uint32_t cm_k;                           /* the slot the next note is in */
static uint8_t cm_sync;                         /* a captured loop: its slot 0 is the next bar's first step */
/* THE MOTIF: the first bar of an 8-bar phrase is kept as an idea, which sixteenths sounded and each note's step
 * up or down the chord's ladder from the one before; the bars after develop it as a composer would: the same figure from where the line is
 * (a sequence), upside down (an inversion), with its last interval drawn afresh (a new ending), and, after the half, at its own pitch again (the
 * restatement). Deja vu lies on top of it. P_CM_MOTIF is how often a bar develops rather than invents; a kept idea opens the next phrase too. */
static uint16_t mo_play;                        /* the idea's rhythm: bit s, sixteenth s sounded */
static int8_t mo_k[16];                         /* its intervals: ladder steps from the note before (the first: 0) */
static int8_t mo_last;                          /* its last sounding step, -1: none */
static uint8_t mo_valid, mo_rec, mo_on, mo_inv, mo_alt, mo_restate, mo_first, mo_idx0, mo_prev;   /* kept; being recorded; this bar develops it: inverted, re-ended, restated; the bar's first note is to come; the idea's first rung; the last rung played */
volatile float en_cm_level;

static const uint8_t CM_WIDTH[] = DK_PLUCK_WIDTH_TABLE;
STYLE_ROWS(CM_WIDTH);
#define CM_PAN_MAX 0.9f                         /* the widest a note sits: a tenth of it stays on the far side */
static int st_of(int sn);                       /* the string a slot sounds as, 0: its FM (voices/string.inc) */
static void st_note(int v, int sn_string, float hz, float lvl, float bright_oct, float t60, float pan, int art);
static int st_again(int v, float lvl, float bright_oct);
static void fl_note(int v, float hz, float lv, float li, float dec, float pan, int art);   /* (voices/felt.inc) */
static void tn_bar(void);                       /* (voices/steady.inc) */
/* Each hit differs a little, from the pluck's own random numbers: the level +-0.75 dB, the index +-10 %, the pitch +-3 cents, the pitch's
 * fall 60-100 % of its family's, the pan 50-100 % of its width (the style's share of the family's), to the side away from the last note */
static void cm_trigger(int note, float vel, int art)   /* a note: the next voice, its decay as the Decay knob has it and the articulation */
{
    const int voice = cm_alt ^= 1, sn = par[P_CM_SND] < 0 ? 0 : par[P_CM_SND] >= EN_NCMSND ? EN_NCMSND - 1 : par[P_CM_SND];
    const cm_fam_t *F = &CM_FAM[CM_FAMILY[sn]];
    static float side = 1.0f;
    const int again = art == ART_AGAIN;
    if (again)
        art = ART_MUTE;
    en_cm_note = (uint8_t)note;                 /* (for the screen: the sigil's rune at this note) */
    en_cm_count++;
    const float dec = 0.1f * fm_exp2f((float)par[P_CM_DEC] * 0.045f) * (art == ART_MUTE ? 0.35f : art == ART_OPEN ? 2.0f : 1.0f);   /* the time to silence: 0.1 .. 2.2 s */
    const float dk = (float)par[P_CM_DEC] * 0.01f, key_s = (0.12f + 1.6f * dk * dk) * (art == ART_MUTE ? 0.5f : art == ART_OPEN ? 1.5f : 1.0f);   /* a DX voice's key time */
    const float lv = fm_log2f(fm_maxf(vel, 0.01f) * (1.0f / CM_VEL0)) + (cm_rand() - 0.5f) * 0.25f;   /* octaves of level over CM_VEL0 */
    const float li = F->bright * lv + (cm_rand() - 0.5f) * 0.28f - (art == ART_MUTE ? CM_MUTE_IX : 0.0f), cents = (cm_rand() - 0.5f) * 6.0f;   /* octaves of index; the pitch's offset */
    const float drop = (float)F->drop * fm_minf(fm_exp2f(lv), 1.2f) * (0.6f + 0.4f * cm_rand());   /* cents the note starts sharp */
    const float hz = mtof((float)note + (CM_DX(sn) ? (float)(fm_ed[FP_TRNSP] - 24) : 0.0f));
    const float width = fm_minf(F->width * (float)CM_WIDTH[sty(PS_PLUCK)] * 0.01f, CM_PAN_MAX);
    const float pan = (side = -side) * width * (0.5f + 0.5f * cm_rand()) * fm_clampf((hz - 150.0f) * (1.0f / 250.0f), 0.0f, 1.0f);
    cm_midi_on(note, (uint32_t)fm_clampf(40.0f + 87.0f * vel, 1.0f, 127.0f), (int32_t)((CM_DX(sn) ? key_s : dec) * EN_SR));
    if (art == ART_TWICE) {                      /* the second strike: a thirty-second on, softer and damped */
        cm_wait2 = (int32_t)(0.5f * step_len) > 1 ? (int32_t)(0.5f * step_len) : 1;
        cm_note2 = note;
        cm_vel2 = vel * 0.55f;
    }
    if (st_of(sn)) {                             /* a string: its burst as bright as the note's index would be, ringing for the Decay knob's time */
        if (again && st_again(voice ^ 1, fm_exp2f(lv), li)) {   /* struck again where the first strike rings */
            cm_alt = voice ^ 1;
            return;
        }
        st_note(voice, st_of(sn), hz * fm_exp2f(cents * (1.0f / 1200.0f)), fm_exp2f(lv), li + (art == ART_MUTE ? CM_MUTE_IX : 0.0f), dec, pan, art);
        return;
    }
    if (sn == CM_FELT) {
        fl_note(voice, hz * fm_exp2f(cents * (1.0f / 1200.0f)), lv, li, dec, pan, art);
        return;
    }
    if (sn >= CM_NPLAIN) {                       /* a DX voice: the key is down for as long as the Decay knob says (the patch's own envelopes do the rest) */
        const float det = cents + mt_cents(note + fm_ed[FP_TRNSP] - 24);   /* (the patch keys from the note number: the scale's tuning rides on det) */
        fm_note_on(note, (int32_t)(256.0f * lv), (int32_t)(256.0f * li), (int32_t)(det * (16777216.0f / 1200.0f)), (int32_t)(key_s * EN_SR),
                   (int32_t)(drop * (16777216.0f / 1200.0f)), (int32_t)F->drop_ms, art == ART_MUTE ? CM_MUTE_RS : art == ART_OPEN ? CM_OPEN_RS : 0, pan);
        return;
    }
    cm[voice].inc = mtof((float)note) * fm_exp2f(cents * (1.0f / 1200.0f)) * (1.0f / EN_SR);
    cm[voice].ps = 0.0f;
    cm[voice].env = 1.0f;
    cm[voice].age = 0;
    cm[voice].vel = CM_VEL0 * fm_exp2f(lv);
    cm[voice].dm = fm_expf(-6.9f / (dec * EN_SR));
    cm[voice].ie = 1.0f;
    cm[voice].di = fm_expf(-6.9f * CM_SOUND[sn < CM_NPLAIN ? sn : 0].kd / (dec * EN_SR));
    cm[voice].ib = fm_exp2f(li);
    cm[voice].pd = fm_exp2f(drop * (1.0f / 1200.0f)) - 1.0f;
    cm[voice].pk = F->drop_ms ? fm_expf(-1.0f / ((float)F->drop_ms * 0.001f * EN_SR)) : 0.0f;
    cm[voice].pan = pan;
}
static int cm_key_note(int key)                 /* a key's pitch on the pluck: the key moved by the song's and the pluck's octaves */
{
    int note = key + 12 * (par[P_OCT] + par[P_CM_OCT]);
    while (note > 100)
        note -= 12;
    while (note < 36)
        note += 12;
    return note;
}
static void cm_play(int key, float vel)         /* a note played by hand (the JAM page) */
{
    cm_trigger(cm_key_note(key), vel, ART_PICK);
}

/* THE ARP'S OWN VOICE (1.0.4): the held-key arp can sound on three voices of its own (the plain FM sounds), so it is heard apart from the pluck and
 * acid lines. arp_snd: 0 the line's own voice (as before), 1..CM_NPLAIN the sound; arp_dec and arp_lvl 0..100. */
static struct { float ph, ps, inc, env, dm, vel, lp; uint32_t age; } arpv[3];
static uint8_t arp_snd, arp_dec = 40, arp_lvl = 60, arp_alt;
static float arp_lpk = 0.12f;                    /* the arp's tone: a one-pole low-pass (the coefficient: 1 is open) that takes the FM's bright edge off */
static void arp_trigger(int key)
{
    int note = key + 12 * par[P_OCT];
    const int v = arp_alt = (uint8_t)((arp_alt + 1) % 3);
    const float dec = 0.1f * fm_exp2f((float)arp_dec * 0.045f);
    while (note > 100)
        note -= 12;
    while (note < 36)
        note += 12;
    arpv[v].inc = mtof((float)note) * (1.0f / EN_SR);
    arpv[v].ps = 0.0f;
    arpv[v].env = 1.0f;
    arpv[v].age = 0;
    arpv[v].vel = 0.95f;
    arpv[v].lp = 0.0f;
    arpv[v].dm = fm_expf(-6.9f / (dec * EN_SR));
}
static int cm_ladder(int *arp)                  /* the chord's tones over the pluck's octaves, low to high: the ladder a slot's index points into */
{
    const int range = par[P_CM_RANGE] < 1 ? 1 : par[P_CM_RANGE] > 4 ? 4 : par[P_CM_RANGE], base = 60 + 12 * (par[P_OCT] + par[P_CM_OCT]);
    int n = 0, k, o, t;
    for (o = 0; o < range; o++)
        for (k = 0; k < chord_nt && n < 16; k++)
            arp[n++] = base + chord_pcs[k] + 12 * o;
    for (k = 1; k < n; k++) {
        t = arp[k];
        for (o = k - 1; o >= 0 && arp[o] > t; o--)
            arp[o + 1] = arp[o];
        arp[o + 1] = t;
    }
    return n;
}

int en_pluck_len(void)
{
    int arp[16], n;
    if (chord_nt < 1)
        return 16;
    n = cm_ladder(arp);
    return n < 1 ? 16 : n;
}
int en_pluck_midi(int rung)
{
    int arp[16], n;
    if (chord_nt < 1)
        return -1;
    n = cm_ladder(arp);
    return n < 1 ? -1 : arp[(rung < 0 ? 0 : rung) % n];
}
static float cm_key_vel(int slot);
static void cm_capture(int slot, int note)      /* Capture: a note played by hand (or a rest, note < 0) into a slot of the loop, as the nearest rung of the ladder of now, an octave's leap allowed; its level as the key played it */
{
    int arp[16], n, k, best = 0, leap = 0, bd = 999;
    const float vel = cm_key_vel(slot);
    cm_f[slot] = 1;
    cm_g[slot] = (uint8_t)(note >= 0);
    cm_sync = 1;
    if (note < 0 || chord_nt < 1)
        return;
    note = cm_key_note(note);                   /* (the pitch the key sounded, as the ladder's rungs are) */
    n = cm_ladder(arp);
    for (k = 0; k < n; k++) {
        int l;
        for (l = -1; l <= 1; l++) {
            const int c = arp[k] + 12 * l, d = c > note ? c - note : note - c;
            if (d < bd) {
                bd = d;
                best = k;
                leap = l;
            }
        }
    }
    cm_ix[slot] = (uint8_t)(best | (leap > 0 ? 32 : leap < 0 ? 64 : 0) | 128);
    cm_vl[slot] = (uint8_t)(vel * 255.0f);
}

static void cm_publish(void)                    /* the loop's slots, for the screen and the record */
{
    int s;
    for (s = 0; s < EN_CM_SLOTS; s++) {
        const int on = cm_f[s] && cm_g[s];
        en_cm_rung[s] = (uint8_t)(cm_ix[s] & 15);
        en_cm_lvl[s] = (uint8_t)(!on ? 0 : cm_vl[s] < 140 ? 1 : cm_vl[s] < 220 ? 2 : 3);
    }
}
static void cm_step_set(int s, int rung, int level)   /* the player's edit of a step */
{
    cm_f[s] = 1;
    cm_g[s] = (uint8_t)(level > 0);
    cm_ix[s] = (uint8_t)((rung > 15 ? 15 : rung) | 128);
    cm_vl[s] = (uint8_t)(level <= 1 ? 110 : level == 2 ? 190 : 255);
    cm_publish();
}
/* DYNAMICS: a note's velocity by its role in the bar (the style's row of CM_DYN): the bar's first note is the accent, the phrase's first the
 * strongest, the notes between the beats softer, and now and then one a ghost */
static const dk_pdyn_t CM_DYN[] = DK_PLUCK_DYN_TABLE;
STYLE_ROWS(CM_DYN);
static uint8_t cm_head;                         /* the bar's first note is still to come: 2 in the phrase's first bar, else 1; 0 once it has sounded */
enum { ROLE_HEAD, ROLE_BEAT, ROLE_OFF, ROLE_GHOST };
static uint8_t cm_role;                         /* the last note's role, for its articulation */
static int cm_place_db(const dk_pdyn_t *D, int st)   /* a note's level by its place in the bar alone (dB) */
{
    return st == 8 ? D->half : !(st & 3) ? D->beat : !(st & 1) ? D->eighth : D->sixteenth;
}
/* A sparse style's touch (CM_SPARSE): most notes soft, soft_db under their role's level at most, and now and then one loud */
static const dk_psparse_t CM_SPARSE[] = DK_PLUCK_SPARSE_TABLE;
STYLE_ROWS(CM_SPARSE);
static float cm_role_vel(int st, float r)       /* r (0..1) places it within +-1 dB of its role's level */
{
    const dk_pdyn_t *D = &CM_DYN[sty(PS_PLUCK)];
    const dk_psparse_t *T = &CM_SPARSE[sty(PS_PLUCK)];
    int db = cm_head == 2 ? D->phrase : cm_head ? D->head : cm_place_db(D, st);
    float fdb;
    cm_role = cm_head ? ROLE_HEAD : !(st & 3) ? ROLE_BEAT : ROLE_OFF;
    if (!cm_head && st != 8 && cm_rand() * 100.0f < (float)D->ghost_pct) {
        db = D->ghost;
        cm_role = ROLE_GHOST;
    }
    cm_head = 0;
    fdb = (float)db;
    if (T->soft_db && cm_rand() * 100.0f >= (float)T->loud_pct)
        fdb -= (float)T->soft_db * (0.5f + 0.5f * cm_rand());
    return fm_minf(fm_exp2f((fdb + 2.0f * r - 1.0f) * (1.0f / 6.02f)), 1.0f);
}
/* a note's articulation by its role and the style's chances (CM_ART): the heads may ring open, the notes between the beats may be damped
 * (the ghosts always are), the beats may be struck twice */
static const dk_pluck_art_t CM_ART[] = DK_PLUCK_ART_TABLE;
STYLE_ROWS(CM_ART);
static int cm_artic(void)
{
    const dk_pluck_art_t *A = &CM_ART[sty(PS_PLUCK)];
    const float r = cm_rand() * 100.0f;
    return cm_role == ROLE_GHOST ? ART_MUTE
         : cm_role == ROLE_HEAD ? (r < (float)A->open ? ART_OPEN : ART_PICK)
         : cm_role == ROLE_OFF ? (r < (float)A->mute ? ART_MUTE : ART_PICK)
         : (r < (float)A->twice ? ART_TWICE : ART_PICK);
}
static const uint8_t CM_RATE_ST[5] = {4, 3, 2, 1, 8};   /* sixteenths between the pluck's notes, by the Rate knob */
static void cm_step(int st, int32_t sw)         /* a sixteenth of the counter-melody: st its place in the bar, sw the swing's delay (samples) */
{
    const int ri = par[P_CM_RATE] < 0 ? 0 : par[P_CM_RATE] > 4 ? 4 : par[P_CM_RATE];
    int arp[16], n = 0, note, idx, slot, replay, leap = 0, art;
    float dens = (float)par[P_CM_DENS] * 0.01f, vel;
    uint32_t bar;
    if (!lane_at(SL_PLUCK, &st, &bar))
        return;
    if (st == 0 && cm_sync) {                   /* a captured loop starts with the bar */
        cm_k = 0;
        cm_i = 0;
        cm_sync = 0;
    }
    if (st == 0)
        cm_publish();
    if (st == 0) {                              /* the motif, bar by bar through the phrase of eight */
        const uint32_t ph = bar & 7u;
        const int use = par[P_CM_MOTIF];
        if (mo_rec) {
            mo_valid = (uint8_t)(mo_play != 0);
            mo_rec = 0;
        }
        if (!use) {
            mo_on = 0;
        } else if (ph == 0) {                   /* the phrase's first bar: a new idea (most times), or the kept one opens it again */
            if (!mo_valid || frand() * 100.0f < 70.0f) {
                mo_play = 0;
                mo_last = -1;
                mo_rec = 1;
                mo_on = 0;
            } else {
                mo_on = 1;
                mo_inv = mo_alt = 0;
                mo_restate = 1;
            }
        } else {
            mo_restate = (uint8_t)(ph == 4);     /* after the half: the answer restates it at its pitch */
            mo_on = (uint8_t)(mo_valid && (mo_restate || frand() * 100.0f < (float)use));
            mo_inv = (uint8_t)(mo_on && !mo_restate && frand() < 0.2f);
            mo_alt = (uint8_t)(mo_on && !mo_restate && frand() < 0.3f);
        }
        mo_first = 1;
    }
    if (st == 0)
        cm_head = (bar & 7u) == 0u ? 2 : 1;
    /* on the bar's grid, whatever has gone before (a stop, a new piece): every 2nd, 1st, 4th sixteenth; the dotted eighth 0 3 6 9 12 each bar */
    if (CM_RATE_ST[ri] == 3 ? (st % 3 != 0 || st > 12) : st % CM_RATE_ST[ri])
        return;
    if (par[P_CM_LVL] == 0 || chord_nt < 1 || !ar_ok(EN_TR_PLUCK, st))
        return;
    /* DEJA VU: the notes of the last 4, 8, 16 or 32 are kept, and each comes round again with the chance Deja vu gives (the chord
     * it is played over is the chord of now, so the phrase follows the harmony); 0 makes every note new */
    slot = (int)(cm_k++ % (4u << (par[P_CM_LOOP] < 0 ? 0 : par[P_CM_LOOP] > 4 ? 4 : par[P_CM_LOOP])));
    en_cm_pos = (uint8_t)slot;
    replay = par[P_CM_VU] > 0 && cm_f[slot] && frand() * 100.0f < (float)par[P_CM_VU];
    if (replay) {
        if (!cm_g[slot] || (sec == SEC_BREAK && frand() >= 0.4f))
            return;
    } else {
        int sound;
        if (sec == SEC_BREAK)
            dens *= 0.4f;
        if (mo_on && !mo_rec)                   /* the motif's rhythm */
            sound = mo_play >> st & 1u;
        else
            sound = frand() < (cm_i == 0 ? fm_minf(dens + 0.3f, 1.0f) : dens);
        cm_f[slot] = 1;
        cm_g[slot] = (uint8_t)sound;
        if (!sound)
            return;
    }
    n = cm_ladder(arp);                         /* the chord's tones over the octaves, low to high */
    if (replay) {
        idx = (cm_ix[slot] & 15) % n;
        leap = cm_ix[slot] & 32 ? 1 : cm_ix[slot] & 64 ? -1 : 0;
        vel = (float)cm_vl[slot] * (1.0f / 255.0f);
        cm_head = 0;
        cm_role = !(st & 3) ? ROLE_BEAT : ROLE_OFF;
    } else if (mo_on && !mo_rec) {              /* the motif's intervals, from where the line is (restated: from the idea's own first rung); inverted, they go the other way; re-ended, the last is drawn afresh */
        int k = mo_k[st];
        if (mo_inv)
            k = -k;
        if (mo_alt && st == mo_last)
            k = irand(5) - 2;
        idx = mo_first ? (mo_restate ? mo_idx0 : mo_prev) : mo_prev + k;
        idx = ((idx % n) + n) % n;
        mo_first = 0;
        vel = cm_role_vel(st, frand());
        cm_ix[slot] = (uint8_t)(idx | 128);
        cm_vl[slot] = (uint8_t)(vel * 255.0f);
    } else {
        switch (par[P_CM_STYLE]) {
        case 1: idx = n - 1 - cm_i % n; cm_i++; break;
        case 2: {                                /* up and down, not repeating the ends */
            const int per = n > 1 ? 2 * n - 2 : 1, q = cm_i % per;
            idx = q < n ? q : per - q;
            cm_i++;
            break;
        }
        case 3: idx = irand(n); cm_i++; break;
        case 4: idx = cm_i % n; cm_i += 2; break;
        case 5: idx = cm_i % n; cm_i += 3; break;
        default: idx = cm_i % n; cm_i++; break;
        }
        if (par[P_CM_VU] > 0 && (cm_ix[slot] & 128) && frand() < 0.5f) {   /* a morph: not the note heard here, nor a new one, but its neighbour in the chord's tones */
            idx = ((cm_ix[slot] & 15) % n + (frand() < 0.5f ? 1 : n - 1)) % n;
        }
        if (par[P_CM_LEAP] && frand() * 100.0f < (float)par[P_CM_LEAP])   /* a leap: this note an octave away */
            leap = frand() < 0.7f ? 1 : -1;
        vel = cm_role_vel(st, frand());
        cm_ix[slot] = (uint8_t)(idx | (leap > 0 ? 32 : leap < 0 ? 64 : 0) | 128);
        cm_vl[slot] = (uint8_t)(vel * 255.0f);
    }
    if (mo_rec) {                               /* the idea, as it sounds (deja vu's notes too) */
        mo_k[st] = (int8_t)(mo_play ? idx - (int)mo_prev : 0);
        if (!mo_play)
            mo_idx0 = (uint8_t)idx;
        mo_play |= (uint16_t)(1u << st);
        mo_last = (int8_t)st;
    }
    mo_prev = (uint8_t)idx;
    note = arp[idx] + 12 * leap;
    while (note > 100)
        note -= 12;
    while (note < 36)
        note += 12;
    note = snap_note(PS_PLUCK, note);
    art = cm_artic();
    if (sw > 0) {                               /* the off sixteenths are late, as the drums' are */
        cm_wait = sw;
        cm_pnote = note;
        cm_pvel = vel;
        cm_part = art;
    } else {
        cm_trigger(note, vel, art);
    }
}


