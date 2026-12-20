/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------- slow random motion --- */
#define NMOD 10                                 /* 0..5 the pads', 6..8 the echo's, 9 the drone's */
#define NMOD_PAD 6
static struct {
    float v, tgt, rate;
    uint32_t left;                              /* samples until a new target */
} mod[NMOD];

static void mods_step(uint32_t n)
{
    int i;
    for (i = 0; i < NMOD; i++) {
        if (mod[i].left <= n) {
            float secs = 7.0f + 33.0f * mfrand();
            mod[i].tgt = mfrand() * 2.0f - 1.0f;
            mod[i].left = (uint32_t)(secs * EN_SR);
            mod[i].rate = (float)n / (secs * EN_SR * 0.5f);
        } else {
            mod[i].left -= n;
        }
        mod[i].v += (mod[i].tgt - mod[i].v) * fm_minf(mod[i].rate, 1.0f);
    }
}
static float motion;                            /* 0..1: Motion */

/* -------------------------------------------------- the voice bank --- */
/* What each voice plays. The drums: a kit for each of the kick, the snare (with the clap), the hats (closed
 * and open) and the perc (KITS: the first five are the old styles'). The pad, drone and acid: sixteen
 * sounds each (PAD_SOUND, DRONE_SOUND, ACID_SOUND below). Before 1.0.27 a piece had one style for all of
 * it; en_style_sounds turns a stored style into these. */
/* The kick families (KFAM below): what kind of drum the kit's kick is. */
enum { KF_CONCRETE, KF_DUST, KF_HIDE, KF_PRESSURE, KF_SHARD, KF_HOLLOW, KF_N };
/* The drum materials: what the kit's snare (SMAT below) and hats (HMAT below) are made of, one list for every drum. The player picks kits by
 * name; the material is how the name is built. A table has rows only for the materials its drum uses. */
enum { DM_BONE, DM_DUST, DM_IRON, DM_SKIN, DM_VOID, DM_CRACK, DM_TICK, DM_HISS, DM_METAL, DM_CLICK, DM_SHAKER, DM_GLASS, DM_STONE, DM_MUTANT, DM_N };
typedef struct {
    uint8_t kfam;                               /* kick: its family (KF_*) */
    uint8_t smat;                               /* snare: its material (DM_*) */
    uint8_t hmat;                               /* hats: their material (DM_*) */
    uint8_t pmat;                               /* perc: its material (DM_*) */
    float sn_f1, sn_f2, sn_noise, sn_body, sn_dec;   /* snare: its two tones (Hz), noise, body, decay */
    float cl_gap, cl_dec;                       /* clap: its bursts apart (samples), its tail */
    float h_metal, h_noise, h_dec, oh_dec;      /* hats: the metal's pitch, the noise in it, the decays */
    float p_freq, p_ratio, p_idx;               /* perc: its note (Hz), the modulator's ratio, its index */
    float duck, chop, crush;                    /* the kick's: its duck; chops and crush (the drums all) */
} kit_t;
static const kit_t KITS[EN_NKIT] = {
    /* DARK-1 kits.  Order of each row: the kick's family, the snare's material, the hats' material, the perc's material; snare (tone 1 Hz, tone 2 Hz,
     * noise, body, decay) and clap (gap in samples, tail); hats (metal pitch, noise, decay, open decay); perc (Hz, ratio, index); then the kick's
     * duck, the chops, the crush. */
    /* 0 Pound: dark techno: a concrete kick, a dull tight clap, dark metal hats, a low tom */
    {KF_CONCRETE, DM_DUST, DM_METAL, DM_SKIN,
     170.0f, 300.0f, 1.2f, 0.55f, 0.9f, 330.0f, 0.8f,
     1.1f, 0.45f, 0.85f, 1.5f, 150.0f, 1.0f, 1.0f, 1.15f, 0.0f, 0.05f},
    /* 1 Rumble: rolling sub: a pressure kick, a loose low snare */
    {KF_PRESSURE, DM_SKIN, DM_METAL, DM_SKIN,
     160.0f, 270.0f, 1.3f, 0.45f, 1.0f, 400.0f, 0.9f,
     1.35f, 0.35f, 0.7f, 1.2f, 120.0f, 1.5f, 0.7f, 1.2f, 0.0f, 0.0f},
    /* 2 Crush: industrial: a shard kick, a noisy metal snare, a gritty hat, a clanking perc; crushed */
    {KF_SHARD, DM_IRON, DM_HISS, DM_IRON,
     210.0f, 360.0f, 2.0f, 0.7f, 0.8f, 230.0f, 0.9f,
     1.9f, 0.9f, 0.7f, 1.1f, 200.0f, 2.76f, 2.6f, 1.2f, 0.5f, 0.45f},
    /* 3 Anvil: struck metal: a shard kick, a snare that rings like a plate, long open hats, an inharmonic clang */
    {KF_SHARD, DM_IRON, DM_METAL, DM_METAL,
     330.0f, 610.0f, 1.2f, 1.2f, 1.3f, 200.0f, 1.2f,
     2.2f, 0.4f, 1.4f, 1.8f, 260.0f, 3.9f, 3.5f, 1.0f, 0.0f, 0.2f},
    /* 4 Ritual: skins: a hide kick, a hand-drum snare, a wood-and-skin perc */
    {KF_HIDE, DM_SKIN, DM_SHAKER, DM_SKIN,
     120.0f, 200.0f, 0.5f, 1.2f, 1.2f, 420.0f, 1.0f,
     0.9f, 0.5f, 1.1f, 1.0f, 95.0f, 1.0f, 0.5f, 1.0f, 0.0f, 0.0f},
    /* 5 Coffin: horror: a pressure kick, a snare like a door far away, low hats, a low gong */
    {KF_PRESSURE, DM_VOID, DM_HISS, DM_VOID,
     140.0f, 210.0f, 0.9f, 0.9f, 1.9f, 500.0f, 1.6f,
     0.8f, 0.9f, 0.6f, 2.0f, 65.0f, 1.5f, 0.9f, 1.0f, 0.0f, 0.15f},
    /* 6 Slam: big-room dark EDM: a concrete kick, a wide clap, crisp hats */
    {KF_CONCRETE, DM_CRACK, DM_TICK, DM_BONE,
     190.0f, 340.0f, 1.5f, 0.7f, 1.0f, 300.0f, 1.2f,
     1.5f, 0.5f, 0.8f, 1.8f, 330.0f, 1.0f, 0.6f, 1.35f, 0.0f, 0.0f},
    /* 7 Hangar: hard rave: a concrete kick, a hard clap, short hats */
    {KF_CONCRETE, DM_CRACK, DM_TICK, DM_SKIN,
     185.0f, 330.0f, 1.6f, 0.8f, 0.9f, 360.0f, 0.9f,
     1.6f, 0.6f, 0.75f, 2.0f, 190.0f, 1.0f, 0.7f, 1.2f, 0.0f, 0.15f},
    /* 8 Machine: EBM: a dust kick, an electronic snare, thin closed hats, an FM zap */
    {KF_DUST, DM_CRACK, DM_CLICK, DM_MUTANT,
     230.0f, 430.0f, 1.8f, 0.5f, 0.55f, 280.0f, 0.5f,
     1.8f, 0.3f, 0.6f, 0.7f, 330.0f, 2.0f, 1.2f, 1.0f, 0.0f, 0.3f},
    /* 9 Nave: cinematic: a pressure kick, a big hit that blooms, soft hats, a taiko-like perc */
    {KF_PRESSURE, DM_VOID, DM_HISS, DM_SKIN,
     130.0f, 220.0f, 1.0f, 1.0f, 2.2f, 600.0f, 1.8f,
     0.7f, 0.7f, 0.5f, 2.2f, 70.0f, 1.0f, 0.6f, 1.1f, 0.0f, 0.0f},
    /* 10 Void: minimal/experimental: a hollow kick, a rim, ticks, a tiny FM blip */
    {KF_HOLLOW, DM_BONE, DM_TICK, DM_CLICK,
     480.0f, 900.0f, 0.4f, 1.2f, 0.4f, 260.0f, 0.4f,
     1.6f, 0.2f, 0.4f, 0.6f, 820.0f, 2.2f, 0.9f, 0.9f, 0.0f, 0.1f},
    /* 11 Bone: horror ticks: a hollow kick, a woodblock snare, high clicks, a bone-like perc */
    {KF_HOLLOW, DM_BONE, DM_CLICK, DM_BONE,
     520.0f, 830.0f, 0.6f, 1.0f, 0.5f, 240.0f, 0.5f,
     1.8f, 0.55f, 0.55f, 0.9f, 900.0f, 4.2f, 0.7f, 0.9f, 0.0f, 0.0f},
    /* 12 Neuro: dark drum and bass: a dust kick, a very loud cracking snare, fast tiny hats, a clicky perc */
    {KF_DUST, DM_CRACK, DM_CLICK, DM_DUST,
     230.0f, 420.0f, 1.4f, 0.7f, 0.55f, 360.0f, 0.5f,
     1.5f, 0.4f, 0.45f, 0.9f, 310.0f, 1.5f, 0.9f, 1.0f, 0.0f, 0.1f},
    /* 13 Dread: half-time weight: a concrete kick, a big heavy snare and a wide clap, tight hats, a metal perc */
    {KF_CONCRETE, DM_CRACK, DM_TICK, DM_IRON,
     180.0f, 310.0f, 1.7f, 0.8f, 1.15f, 330.0f, 1.2f,
     1.3f, 0.6f, 0.7f, 1.1f, 250.0f, 2.2f, 1.4f, 1.25f, 0.0f, 0.05f},
    /* 14 Tomb (1.0.2): a hide kick, a hollow low snare, muffled hats, a slow low tom */
    {KF_HIDE, DM_VOID, DM_HISS, DM_SKIN,
     110.0f, 190.0f, 0.8f, 1.0f, 1.6f, 420.0f, 1.4f,
     0.8f, 0.8f, 0.5f, 1.6f, 55.0f, 1.0f, 0.5f, 1.0f, 0.0f, 0.0f},
    /* 15 Static (1.0.2): glitch: a shard kick, a noise-burst snare, hissing ticks, an FM chirp; crushed */
    {KF_SHARD, DM_DUST, DM_HISS, DM_MUTANT,
     380.0f, 700.0f, 2.4f, 0.4f, 0.5f, 300.0f, 0.5f,
     2.4f, 0.1f, 1.0f, 0.5f, 700.0f, 3.1f, 2.0f, 1.0f, 0.3f, 0.5f},
    /* 16 Piston (1.0.2): factory: a concrete kick, a steam-hiss snare, ringing pipes for hats, a hammered pipe */
    {KF_CONCRETE, DM_DUST, DM_METAL, DM_IRON,
     260.0f, 480.0f, 2.2f, 0.6f, 0.7f, 260.0f, 0.8f,
     1.7f, 0.7f, 0.9f, 1.6f, 240.0f, 2.9f, 2.2f, 1.1f, 0.0f, 0.25f},
    /* 17 Marrow (1.0.2): ritual: a hide kick, a bone-dry rattle snare, shaker-like hats, a hollow log */
    {KF_HIDE, DM_SKIN, DM_SHAKER, DM_BONE,
     150.0f, 240.0f, 1.0f, 0.9f, 1.0f, 380.0f, 0.9f,
     1.0f, 0.8f, 0.7f, 1.1f, 130.0f, 1.4f, 0.8f, 1.0f, 0.0f, 0.0f},
    /* 18 Glacier (1.0.3): cold glass: a hollow kick, a glassy high snare, thin metal hats ringing long, a bell-like perc */
    {KF_HOLLOW, DM_IRON, DM_METAL, DM_GLASS,
     520.0f, 910.0f, 0.9f, 0.6f, 1.2f, 300.0f, 1.1f,
     1.5f, 0.3f, 1.0f, 2.4f, 420.0f, 2.76f, 3.0f, 1.1f, 0.0f, 0.0f},
    /* 19 Cathode (1.0.3): old screens: a concrete kick, a crisp white-noise snare, fizzy short hats, an FM tom */
    {KF_CONCRETE, DM_DUST, DM_HISS, DM_DUST,
     200.0f, 330.0f, 1.6f, 0.3f, 0.7f, 260.0f, 0.6f,
     0.9f, 1.0f, 0.5f, 0.9f, 170.0f, 1.5f, 1.4f, 1.2f, 0.0f, 0.15f},
    /* 20 Cairn (1.0.3): stones: a dust kick, a clack of two stones, gravel for hats, a hollow knock */
    {KF_DUST, DM_BONE, DM_SHAKER, DM_STONE,
     260.0f, 410.0f, 0.8f, 1.4f, 0.5f, 520.0f, 0.4f,
     0.8f, 1.2f, 0.4f, 0.7f, 220.0f, 1.2f, 0.6f, 0.9f, 0.0f, 0.0f},
    /* 21 Scrap (1.0.3): junk metal: a shard kick, a pan-lid snare, a long clang for hats, a struck girder */
    {KF_SHARD, DM_IRON, DM_METAL, DM_METAL,
     280.0f, 540.0f, 1.8f, 1.0f, 1.0f, 240.0f, 1.0f,
     2.0f, 0.7f, 1.3f, 2.2f, 310.0f, 3.2f, 3.0f, 1.2f, 0.4f, 0.3f},
};

/* The kick families: each field a range, low and high, that a piece's kick is picked inside (kick_shape). The kick is one sine falling in
 * two stages to its note (the body), low-passed noise at the hit (the impact), a second sine at an odd ratio that dies fast (the membrane),
 * an FM modulator and a drive that both fall away in the first tens of milliseconds (the dirt), and a low rumble after the hit (the weight).
 *   CONCRETE  dry, hard, dense: the dark dubstep anchor          DUST     short and rough, a sampler's: garage and broken beats
 *   HIDE      a skin: a soft attack, a membrane ringing           PRESSURE deep and round, the sound system's weight: kept for some pieces
 *   SHARD     short, metallic, aggressive FM                      HOLLOW   skeletal and distant: a weak body, a resonance */
typedef struct { float lo, hi; } kr_t;
typedef struct {
    kr_t f0;                                    /* the note it falls to, Hz (then the nearest root or fifth) */
    kr_t a, ta, b, tb;                          /* the pitch's two excursions over the note: Hz, and ms to fall by 1/e */
    kr_t body, lvl;                             /* the body: ms to 26 dB under; its level */
    kr_t imp, ilp, idec;                        /* the impact: its level, its low-pass (1 open), ms to 26 dB under */
    kr_t mem, mrat, mdec;                       /* the membrane: its level, its ratio to the note, ms */
    kr_t fm, frat, fdec;                        /* the FM: its index (turns), its ratio, ms */
    kr_t dirt, ddec;                            /* the drive at the hit (1 clean), ms */
    kr_t weight;                                /* the rumble's level */
} kfam_t;
static const kfam_t KFAM[KF_N] = {
    [KF_CONCRETE] = {{55, 75}, {100, 200}, {2, 5}, {30, 70}, {10, 22}, {55, 100}, {1, 1}, {0.35f, 0.6f}, {0.25f, 0.45f}, {4, 8},
                     {0, 0}, {2, 2}, {10, 10}, {0.04f, 0.12f}, {1.5f, 2.5f}, {6, 15}, {1.8f, 3.0f}, {15, 30}, {0, 0.15f}},
    [KF_DUST] = {{65, 85}, {60, 130}, {2, 4}, {20, 50}, {8, 16}, {40, 85}, {1, 1}, {0.6f, 0.9f}, {0.3f, 0.6f}, {6, 14},
                 {0, 0.15f}, {2.2f, 3.1f}, {10, 20}, {0.02f, 0.08f}, {3, 5}, {4, 10}, {1.5f, 2.5f}, {8, 20}, {0, 0}},
    [KF_HIDE] = {{50, 75}, {60, 140}, {3, 7}, {25, 60}, {14, 28}, {65, 130}, {0.9f, 1}, {0.2f, 0.4f}, {0.08f, 0.2f}, {6, 12},
                 {0.35f, 0.6f}, {1.45f, 2.3f}, {25, 50}, {0, 0.04f}, {1, 2}, {6, 12}, {1.0f, 1.5f}, {10, 20}, {0, 0.2f}},
    [KF_PRESSURE] = {{42, 58}, {70, 140}, {3, 6}, {30, 60}, {15, 30}, {90, 180}, {1, 1}, {0.15f, 0.3f}, {0.15f, 0.3f}, {3, 6},
                     {0, 0}, {2, 2}, {10, 10}, {0, 0.03f}, {1, 2}, {6, 12}, {1.2f, 1.8f}, {20, 40}, {0.3f, 0.6f}},
    [KF_SHARD] = {{55, 85}, {180, 280}, {1, 3}, {40, 80}, {8, 15}, {35, 80}, {1, 1}, {0.4f, 0.7f}, {0.5f, 0.9f}, {2, 5},
                  {0, 0.2f}, {2.7f, 3.9f}, {10, 20}, {0.25f, 0.6f}, {1.41f, 3.5f}, {5, 14}, {2.5f, 4.0f}, {15, 35}, {0, 0}},
    [KF_HOLLOW] = {{55, 85}, {40, 100}, {3, 7}, {20, 50}, {10, 25}, {45, 110}, {0.5f, 0.75f}, {0.15f, 0.3f}, {0.1f, 0.25f}, {3, 8},
                   {0.45f, 0.7f}, {1.6f, 2.8f}, {20, 45}, {0, 0.06f}, {0.5f, 1.5f}, {6, 12}, {1.0f, 1.3f}, {10, 10}, {0, 0}},
};

/* The snare materials: each field a range that a piece's snare is picked inside (snare_shape). A snare hit has a body (the kit's two
 * tones, falling a little in pitch), an impact (high-passed noise for a few ms), wires (band-passed noise in two stages, fast then slow),
 * metal (an FM modulator on the body that dies fast) and its sends. The kit's own numbers place it inside its material. The ranges come
 * from measured reference snares: noise-led, falling 12 dB in about 60-240 ms and 26 dB in about
 * 270-380 ms with their room, 1.6-3.2 kHz bright, level with the kick.
 *   BONE   a dry hollow knock, wood or stone, a rim click         DUST   a sampled break: textured noise, a soft impact
 *   IRON   industrial: metal at the hit, a bright controlled top  SKIN   a membrane: a rounded body, a clear pitch fall
 *   VOID   far away: soft attack, long low body, the most reverb  CRACK  the sound-system backbeat: a hard impact, long loud wires */
typedef struct {
    kr_t pa, pt;                                /* the body's pitch at the hit: semitones over its note, and ms to fall by 1/e */
    kr_t bdec, r2, rat;                         /* the body: ms to 26 dB under; the second tone's level; its ratio to the first (0: the kit's) */
    kr_t imp, icut, idec;                       /* the impact: its level, its brightness (the low-pass taken away: 1 bright), ms */
    kr_t nz, nbp, nq;                           /* the wires: level, band (times 2.9 kHz), damping (low rings) */
    kr_t n1, n2, n2l;                           /* their fast stage and slow stage, ms to 26 dB under; the slow stage's level */
    kr_t met, mrat, mdec;                       /* the metal: FM index (turns), ratio, ms */
    kr_t rv, ec;                                /* the sends, times the snare's usual */
    kr_t gain;                                  /* the material's level, so materials match at one velocity */
} smat_t;
static const smat_t SMAT[DM_N] = {
    [DM_BONE] = {{1, 3}, {4, 8}, {25, 60}, {0.6f, 0.9f}, {2.3f, 2.8f}, {0.5f, 0.8f}, {0.5f, 0.7f}, {1, 3}, {0.6f, 0.9f}, {0.42f, 0.60f}, {0.7f, 1.0f},
                     {25, 50}, {68, 119}, {0.08f, 0.19f}, {0, 0.1f}, {2.3f, 2.8f}, {3, 8}, {0.48f, 0.72f}, {0.6f, 1.0f}, {1.8f, 1.8f}},
    [DM_DUST] = {{0.5f, 2}, {5, 10}, {40, 90}, {0.5f, 0.7f}, {0, 0}, {0.25f, 0.45f}, {0.3f, 0.5f}, {2, 5}, {1.0f, 1.3f}, {0.39f, 0.54f}, {0.4f, 0.7f},
                     {60, 110}, {187, 289}, {0.22f, 0.34f}, {0, 0}, {2, 2}, {5, 5}, {0.56f, 0.8f}, {0.8f, 1.2f}, {1.2f, 1.2f}},
    [DM_IRON] = {{1, 2}, {3, 6}, {50, 110}, {0.7f, 1.0f}, {0, 0}, {0.5f, 0.8f}, {0.45f, 0.65f}, {1, 3}, {0.8f, 1.1f}, {0.51f, 0.69f}, {0.5f, 0.8f},
                     {50, 90}, {170, 272}, {0.22f, 0.34f}, {0.8f, 2.0f}, {1.41f, 3.9f}, {8, 30}, {0.64f, 0.96f}, {0.8f, 1.2f}, {1.2f, 1.2f}},
    [DM_SKIN] = {{2, 4}, {8, 20}, {60, 120}, {0.4f, 0.6f}, {0, 0}, {0.3f, 0.5f}, {0.3f, 0.5f}, {2, 4}, {0.8f, 1.1f}, {0.36f, 0.51f}, {0.5f, 0.8f},
                     {60, 110}, {170, 272}, {0.22f, 0.34f}, {0, 0.1f}, {1.5f, 1.6f}, {5, 10}, {0.56f, 0.8f}, {0.8f, 1.0f}, {1.5f, 1.5f}},
    [DM_VOID] = {{1, 3}, {10, 25}, {80, 160}, {0.4f, 0.7f}, {0, 0}, {0.1f, 0.2f}, {0.2f, 0.35f}, {3, 6}, {0.9f, 1.2f}, {0.30f, 0.42f}, {0.6f, 1.0f},
                     {90, 150}, {255, 357}, {0.3f, 0.41f}, {0, 0.2f}, {1.41f, 2.0f}, {10, 30}, {1.28f, 1.76f}, {1.0f, 1.6f}, {1.2f, 1.2f}},
    [DM_CRACK] = {{2, 4}, {3, 6}, {20, 45}, {0.5f, 0.8f}, {0, 0}, {0.8f, 1.0f}, {0.35f, 0.55f}, {1.5f, 3}, {1.1f, 1.4f}, {0.48f, 0.60f}, {0.4f, 0.6f},
                      {60, 110}, {221, 323}, {0.26f, 0.38f}, {0, 0.15f}, {2.0f, 3.0f}, {3, 6}, {0.72f, 1.04f}, {0.8f, 1.1f}, {1.2f, 1.2f}},
};

/* The claps, by the kit's snare material (the clap shares the snare's slot): noise bursts through a band-pass, the last with a tail, and in
 * BONE and VOID a low thump under them. The kit's own gap and tail scale them; a seed of the kit, the style and the root picks the piece's
 * clap (clap_shape).
 *   BONE   one or two short bursts, a slap          DUST   gritty bursts, a little uneven, a sampled clap
 *   IRON   tight bright bursts, a ringing band      SKIN   hand claps: three to five bursts, human spacing
 *   VOID   wide dark bursts, a long wet tail         CRACK  tight bright hard bursts */
typedef struct {
    kr_t nb, gap, jit;                          /* the bursts: how many, ms apart, how unevenly (a share of the gap) */
    kr_t bp, bq, tail;                          /* the band (times 1.25 kHz), its damping, the tail's ms to 26 dB under */
    kr_t thump, rv, ec, gain;                   /* the low thump's level; the sends, times the clap's usual; the material's level */
} cmat_t;
static const cmat_t CMAT[DM_N] = {
    [DM_BONE] = {{1, 2.9f}, {3, 6}, {0.1f, 0.1f}, {1.0f, 1.3f}, {0.8f, 1.0f}, {60, 110}, {0.3f, 0.5f}, {0.4f, 0.7f}, {0.6f, 1.0f}, {1.4f, 1.4f}},
    [DM_DUST] = {{3, 4.9f}, {6, 10}, {0.25f, 0.25f}, {0.9f, 1.2f}, {0.6f, 0.8f}, {150, 240}, {0, 0}, {0.8f, 1.1f}, {0.8f, 1.1f}, {1.0f, 1.0f}},
    [DM_IRON] = {{3, 4.9f}, {4, 7}, {0.1f, 0.1f}, {1.3f, 1.7f}, {0.4f, 0.6f}, {150, 250}, {0, 0}, {0.9f, 1.2f}, {0.8f, 1.2f}, {1.0f, 1.0f}},
    [DM_SKIN] = {{3, 5.9f}, {7, 12}, {0.3f, 0.3f}, {0.8f, 1.1f}, {0.7f, 0.9f}, {120, 200}, {0, 0.1f}, {0.8f, 1.0f}, {0.8f, 1.0f}, {1.1f, 1.1f}},
    [DM_VOID] = {{3, 4.9f}, {8, 14}, {0.2f, 0.2f}, {0.6f, 0.85f}, {0.7f, 1.0f}, {250, 400}, {0.2f, 0.35f}, {1.6f, 2.2f}, {1.0f, 1.5f}, {1.0f, 1.0f}},
    [DM_CRACK] = {{3, 4.9f}, {4, 7}, {0.08f, 0.08f}, {1.2f, 1.5f}, {0.5f, 0.7f}, {120, 200}, {0, 0}, {0.7f, 1.0f}, {0.8f, 1.0f}, {1.2f, 1.2f}},
};

/* The hat materials: each field a range that a piece's hats are picked inside (hat_shape). A hat is metal (four squares at the 808's
 * ratios, spread wider or closer, at the kit's pitch) and noise, high-passed and low-passed, with a fast first fall and a slower tail.
 * Loud hits ring longer; their brightness moves little. The high-pass's damping stays high: no piercing resonance, nothing under 300 Hz.
 * The kit's own numbers place it inside its material: the metal's pitch, the noise, the decays. The ranges come from the reference hats
 * (measured reference hats): mostly one stage, 8-65 ms to 12 dB under, 4-15 dB under the kick.
 *   TICK   short bright noise, sparse high metal, one stage   HISS   long filtered noise, little metal; loud hits much longer
 *   METAL  a close cluster of partials over the noise          CLICK  dark: a click at 2-5 kHz, then a low short tail
 *   SHAKER dark wide grains, a slow attack, a held fall */
typedef struct {
    kr_t met, spr, mp;                          /* the metal: its level, its partials' spread (1: the 808's), its pitch times the kit's */
    kr_t nz;                                    /* the noise's level */
    kr_t hp, hq, lp;                            /* the high-pass (Hz) and its damping, the low-pass (Hz) */
    kr_t atk, f1, tl;                           /* the attack (ms); the first fall, ms to 26 dB under; the tail's level */
    kr_t t2, ot;                                /* the tail, ms to 26 dB under: the closed hat's, the open hat's */
    kr_t grain;                                 /* grains a millisecond (0: plain noise) */
    kr_t vb, vd;                                /* how much a soft hit loses: of its low-pass (below 0: it gains), of its decays */
    kr_t gain;                                  /* the material's level, so materials match at one velocity */
} hmat_t;
static const hmat_t HMAT[DM_N] = {
    [DM_TICK] = {{0.6f, 0.9f}, {1.2f, 1.6f}, {1.6f, 2.2f}, {0.8f, 1.0f}, {4000, 5000}, {0.9f, 1.1f}, {15000, 18000}, {0.1f, 0.1f}, {8, 12},
                 {0.9f, 1.0f}, {22, 35}, {150, 250}, {0, 0}, {0.1f, 0.2f}, {0.1f, 0.2f}, {2.2f, 2.2f}},
    [DM_HISS] = {{0, 0.3f}, {1, 1}, {1, 1}, {1, 1}, {2000, 3500}, {1.0f, 1.3f}, {9000, 14000}, {1, 3}, {20, 20},
                 {0.8f, 0.9f}, {80, 130}, {300, 500}, {0, 0}, {0.2f, 0.3f}, {0.5f, 0.6f}, {1.9f, 1.9f}},
    [DM_METAL] = {{1.0f, 1.4f}, {0.5f, 0.8f}, {1.2f, 1.8f}, {0.3f, 0.5f}, {2500, 5000}, {0.8f, 1.0f}, {15000, 18000}, {0.1f, 0.1f}, {20, 30},
                  {0.7f, 0.85f}, {80, 120}, {400, 700}, {0, 0}, {0.2f, 0.2f}, {0.3f, 0.4f}, {2.5f, 2.5f}},
    [DM_CLICK] = {{0.6f, 1.0f}, {0.6f, 0.9f}, {0.8f, 1.4f}, {0.5f, 0.5f}, {600, 1300}, {1.0f, 1.2f}, {5000, 8000}, {0.05f, 0.05f}, {4, 10},
                  {0.12f, 0.25f}, {22, 26}, {100, 150}, {0, 0}, {-0.15f, 0}, {0.1f, 0.2f}, {4.2f, 4.2f}},
    [DM_SHAKER] = {{0, 0}, {1, 1}, {1, 1}, {1, 1}, {600, 1300}, {1.1f, 1.4f}, {6000, 12000}, {3, 6}, {30, 30},
                   {0.8f, 0.9f}, {75, 85}, {150, 300}, {2, 5}, {0.2f, 0.2f}, {0.4f, 0.5f}, {5.8f, 5.8f}},
};
/* The perc materials: what the kit's perc is made of. A perc is one FM voice (a carrier, a modulator at the kit's ratio) and a short burst
 * of band-passed noise. The index falls from the hit toward a share of itself that stays (a complex strike resolving into a simple body),
 * on its own time, apart from the level's fall. The kit's own numbers place it inside its material: its note, its ratio, its index.
 * Velocity is how hard it is struck, and each material answers in its own way (vi, vp, vn, vd below).
 *   BONE   wood and bone: a short knock, its brightness in the strike     SKIN   a hand drum: a rounded hit, the pitch falling into its note
 *   IRON   struck machinery: an inharmonic clank, held a while            METAL  a ringing plate or girder: a long inharmonic tail, wet
 *   VOID   far away: a low gong, a soft attack, the most reverb           CLICK  a microscopic digital tick, nearly no tail
 *   DUST   a sampled rim: a soft body under a papery noise                GLASS  a struck glass: little pitch fall, a delicate ringing tail
 *   STONE  two stones: a hard, brittle, short clack                       MUTANT a synthetic chirp: a wide pitch fall, an index held long */
typedef struct {
    kr_t pa, pt;                                /* the pitch at the hit: semitones over its note, and ms to fall by 1/e */
    kr_t dec;                                   /* the body: ms to 26 dB under (at the lane's middle decay) */
    kr_t ix, ixs, md;                           /* the index: times the kit's at the hit, the share that stays, ms for the rest to fall 26 dB */
    kr_t nz, nd, nb, nq;                        /* the noise: its level, ms to 26 dB under, its band (Hz), its damping (low rings) */
    kr_t rv, ec;                                /* the sends, times the perc's usual */
    kr_t gain;                                  /* the material's level, so materials match at one velocity */
    float vi, vp, vn, vd;                       /* what velocity moves, 0 none .. 1 all: the index, the pitch fall, the noise, the decay */
    float lo;                                   /* Hz: its lowest note; a kit's note under it goes up by octaves */
} pmat_t;
static const pmat_t PMAT[DM_N] = {
    [DM_BONE] = {{1, 3}, {3, 6}, {50, 110}, {1.0f, 1.3f}, {0.25f, 0.4f}, {15, 40}, {0.3f, 0.45f}, {15, 30}, {2500, 3500}, {0.6f, 0.6f}, {0.3f, 0.6f}, {0.4f, 0.8f}, {0.9f, 0.9f}, 0.7f, 0.3f, 0.6f, 0.2f, 500.0f},
    [DM_SKIN] = {{0.2f, 1.0f}, {8, 20}, {100, 200}, {1.6f, 2.2f}, {0.2f, 0.35f}, {20, 50}, {0.5f, 0.7f}, {20, 40}, {1200, 2200}, {0.7f, 0.7f}, {0.6f, 1.0f}, {0.5f, 0.9f}, {0.9f, 0.9f}, 0.5f, 0.8f, 0.5f, 0.3f, 150.0f},
    [DM_IRON] = {{1, 3}, {3, 8}, {100, 220}, {1.0f, 1.3f}, {0.45f, 0.6f}, {60, 140}, {0.15f, 0.3f}, {10, 20}, {3000, 4000}, {0.5f, 0.5f}, {0.8f, 1.1f}, {0.8f, 1.2f}, {0.7f, 0.7f}, 0.9f, 0.2f, 0.5f, 0.3f, 150.0f},
    [DM_METAL] = {{0.5f, 2}, {3, 6}, {200, 380}, {1.0f, 1.2f}, {0.5f, 0.7f}, {120, 260}, {0.1f, 0.2f}, {10, 20}, {3500, 3500}, {0.5f, 0.5f}, {1.0f, 1.4f}, {1.0f, 1.4f}, {0.6f, 0.6f}, 0.9f, 0.1f, 0.3f, 0.4f, 150.0f},
    [DM_VOID] = {{0.5f, 2}, {10, 25}, {250, 450}, {0.9f, 1.1f}, {0.4f, 0.5f}, {120, 240}, {0.1f, 0.2f}, {12, 25}, {800, 1400}, {0.7f, 0.7f}, {1.4f, 1.8f}, {1.0f, 1.5f}, {0.9f, 0.9f}, 0.5f, 0.3f, 0.3f, 0.3f, 90.0f},
    [DM_CLICK] = {{6, 12}, {0.5f, 1.5f}, {10, 30}, {1.0f, 1.3f}, {0.1f, 0.2f}, {3, 8}, {0.25f, 0.4f}, {1, 3}, {3500, 4500}, {0.5f, 0.5f}, {0.2f, 0.5f}, {0.4f, 0.9f}, {1.1f, 1.1f}, 0.9f, 0.4f, 0.7f, 0.0f, 500.0f},
    [DM_DUST] = {{2, 5}, {3, 8}, {30, 70}, {0.5f, 0.7f}, {0.2f, 0.3f}, {10, 25}, {2.5f, 3.2f}, {30, 60}, {3200, 4800}, {0.7f, 0.7f}, {0.3f, 0.6f}, {0.5f, 0.9f}, {0.75f, 0.75f}, 0.5f, 0.3f, 0.9f, 0.2f, 250.0f},
    [DM_GLASS] = {{0, 0.5f}, {2, 4}, {180, 340}, {1.0f, 1.2f}, {0.5f, 0.65f}, {120, 260}, {0.08f, 0.15f}, {2, 5}, {4500, 4500}, {0.4f, 0.4f}, {1.1f, 1.5f}, {1.2f, 1.6f}, {0.6f, 0.6f}, 0.7f, 0.1f, 0.4f, 0.4f, 300.0f},
    [DM_STONE] = {{1, 2}, {2, 4}, {35, 80}, {1.0f, 1.3f}, {0.3f, 0.45f}, {15, 40}, {0.3f, 0.45f}, {10, 20}, {2500, 3500}, {0.6f, 0.6f}, {0.4f, 0.7f}, {0.4f, 0.8f}, {0.9f, 0.9f}, 0.8f, 0.1f, 0.6f, 0.1f, 400.0f},
    [DM_MUTANT] = {{7, 14}, {10, 30}, {60, 140}, {1.0f, 1.3f}, {0.4f, 0.6f}, {40, 120}, {0.05f, 0.15f}, {3, 6}, {3000, 3000}, {0.5f, 0.5f}, {0.5f, 0.9f}, {0.9f, 1.4f}, {0.7f, 0.7f}, 0.8f, 0.6f, 0.3f, 0.0f, 150.0f},
};
static const kit_t *KK = &KITS[0], *KS = &KITS[0], *KH = &KITS[0], *KP = &KITS[0];   /* kick, snare and
                                                 * clap, hats, perc: each its kit */

/* the pad's sounds: the oscillator, stabs (chords on the off-beats) or breaths, its bus filter and level */
enum { PO_RHODES, PO_VOICES, PO_STRINGS, PO_GLASS, PO_ORGAN, PO_WARM, PO_SUPER, PO_PWM, PO_HOLLOW, PO_SINE };
static const struct { uint8_t osc, stabs; float fc, g; } PAD_SOUND[EN_NSOUND] = {
    {PO_RHODES, 0, 0.75f, 1.0f}, {PO_VOICES, 0, 0.75f, 1.0f}, {PO_STRINGS, 0, 0.94f, 0.75f}, {PO_GLASS, 0, 1.27f, 0.85f},
    {PO_ORGAN, 0, 0.83f, 0.8f}, {PO_WARM, 0, 0.64f, 1.0f}, {PO_RHODES, 1, 0.98f, 0.9f}, {PO_VOICES, 0, 0.45f, 0.8f},
    {PO_STRINGS, 1, 0.45f, 1.4f},               /* Dub: saw chords stabbed, dark, into the echo */
    {PO_SUPER, 0, 0.98f, 0.75f},                 /* Trance: a supersaw */
    {PO_PWM, 0, 0.83f, 0.9f},                   /* Poly: two detuned saws less each other, a pulse's width drifting */
    {PO_HOLLOW, 0, 0.75f, 0.75f},                /* Hollow: odd harmonics, a clarinet's */
    {PO_GLASS, 1, 1.20f, 1.2f},                  /* Pings: the bells, stabbed */
    {PO_ORGAN, 1, 0.98f, 1.05f},                 /* Hits: a house organ, stabbed */
    {PO_SUPER, 1, 1.12f, 1.1f},                  /* Rave: supersaw stabs */
    {PO_SINE, 0, 0.75f, 0.65f},                   /* Sine: pure, for minimal */
    {PO_VOICES, 0, 0.52f, 0.85f},                /* Ooh: the voices, darker and rounder */
    {PO_RHODES, 1, 1.35f, 0.9f},                 /* Wurli: an electric piano, bright, played as stabs */
    {PO_GLASS, 1, 0.75f, 1.1f},                  /* Mallet: FM at 3.5, softer, stabbed: marimba and vibes chords */
    {PO_STRINGS, 1, 1.42f, 0.9f},                /* Brass: saw chords stabbed, the filter wide open */
    {PO_SUPER, 0, 0.60f, 0.85f},                 /* Fat: a supersaw with the top closed down */
    {PO_PWM, 1, 1.12f, 1.0f},                    /* Pluck: the PWM pad as short stabs */
    {PO_ORGAN, 0, 0.52f, 0.8f},                  /* Chapel: drawbars with the top closed: a church organ's */
    {PO_SINE, 0, 1.20f, 0.7f},                   /* Air: a sine, open: breath */
    {PO_VOICES, 0, 0.30f, 0.95f},                /* Gloam (1.0.3): the voices with the top shut right down */
    {PO_ORGAN, 1, 0.70f, 1.25f},                 /* Relic: a church organ, stabbed, dark */
    {PO_GLASS, 0, 1.60f, 0.7f},                  /* Frost: bells held open and bright, icy */
    {PO_PWM, 0, 0.55f, 1.0f},                    /* Moth: a warm, wavering pulse */
    {PO_STRINGS, 0, 0.60f, 0.95f},               /* Hymn: dark strings, held */
    {PO_SUPER, 1, 0.50f, 0.85f},                 /* Rot: a detuned supersaw, stabbed and muffled */
};
/* THE PAD FAMILIES (PFAM): how each pad sound lives while it holds. The breath sets when a voice sounds; the family sets what its timbre
 * does meanwhile, on its own time: the FM index (Rhodes, Glass), the sweep (the saws), the vowel (Voices), the upper partials (Organ,
 * Hollow, Sine). Each voice moves by its note's place: the low notes least (the bass owns the bottom), the top most. Each voice's pitch
 * wanders a few cents toward a new target every few seconds. A sound's name stays its own: the family only moves it.
 *   EMERGE    the timbre opens through the breath: it appears          DISSOLVE  it starts open and resolves to a simple tone
 *   BLOOM     a delayed opening, a peak, a return                       BREATHE   it opens and closes on its own slow cycle
 *   GLINT     brief openings now and then, the top notes most           STABLE    it stays as the breath sets it */
enum { SM_STABLE, SM_EMERGE, SM_DISSOLVE, SM_BLOOM, SM_BREATHE, SM_GLINT };
enum { PF_AETHER, PF_VELVET, PF_VAPOUR, PF_PRISM, PF_TIDAL, PF_CHOIR, PF_ORGAN, PF_ABYSS, PF_HALATION, PF_SPORE, PF_N };
static const struct { uint8_t mode; float depth, per_lo, per_hi, cents; } PFAM[PF_N] = {
    [PF_AETHER] = {SM_EMERGE, 0.8f, 0, 0, 2.0f},          /* weightless: a pure tone the overtones come into */
    [PF_VELVET] = {SM_DISSOLVE, 0.7f, 0, 0, 1.5f},        /* warm: rounded, the strike's colour resolving */
    [PF_VAPOUR] = {SM_BREATHE, 0.6f, 6, 11, 6.0f},        /* blurred: unsteady, breathing, a little out of tune */
    [PF_PRISM] = {SM_GLINT, 0.7f, 2, 5, 1.0f},            /* crystalline: still, with glints in its top notes */
    [PF_TIDAL] = {SM_BREATHE, 0.7f, 12, 30, 2.0f},        /* hypnotic: a long slow tide of colour under a steady chord */
    [PF_CHOIR] = {SM_BLOOM, 0.5f, 0, 0, 4.0f},            /* voices: each swelling into its vowel, a little apart */
    [PF_ORGAN] = {SM_BREATHE, 0.35f, 16, 40, 1.0f},       /* steady: a slow drawbar tide under the breath */
    [PF_ABYSS] = {SM_EMERGE, 1.0f, 0, 0, 5.0f},           /* immense: the dissonance rising slowly out of a dark tone */
    [PF_HALATION] = {SM_BLOOM, 0.7f, 0, 0, 3.0f},         /* radiant: a wide bloom, slowly beating */
    [PF_SPORE] = {SM_GLINT, 0.9f, 1, 3, 3.0f},            /* alien: small sparse events, each note its own */
};
static const uint8_t PAD_FAM[EN_NSOUND] = {      /* EN_PAD_SOUND order */
    PF_ABYSS, PF_CHOIR, PF_TIDAL, PF_PRISM, PF_ORGAN, PF_VELVET, PF_VELVET, PF_ABYSS,       /* Tomb Choir Strings Shards Cathedral Ember Stabs Abyss */
    PF_ORGAN, PF_HALATION, PF_VAPOUR, PF_AETHER, PF_PRISM, PF_ORGAN, PF_HALATION, PF_AETHER, /* Dub Eclipse Poly Hollow Toll Hits Rave Sine */
    PF_VAPOUR, PF_VELVET, PF_PRISM, PF_ORGAN, PF_TIDAL, PF_ORGAN, PF_ABYSS, PF_SPORE,       /* Wraith Mourn Mallet Brass Fat Pluck Crypt Ash */
    PF_VAPOUR, PF_ORGAN, PF_PRISM, PF_VAPOUR, PF_TIDAL, PF_ABYSS};                         /* Gloam Relic Frost Moth Hymn Rot */
#define PD_SEED 0x51EDu
static uint32_t pd_rng = PD_SEED;               /* the families' own random numbers (the breaths keep theirs) */
static float pd_rand(void)
{
    pd_rng = pd_rng * 1664525u + 1013904223u;
    return (float)(pd_rng >> 8) * (1.0f / 16777216.0f);
}
/* the drone's: the oscillator; the saws and sub's levels, drive, cutoff (octaves) and level */
enum { DO_SAWS, DO_REESE, DO_PULSE, DO_FM, DO_ORGAN, DO_SINE, DO_SQUARE, DO_HOOVER, DO_FIFTHS, DO_METAL, DO_SYNC, DO_FMR };
typedef struct { uint8_t osc; float saw, sub, drive, cut, g; } drone_snd_t;
#define BASS_TOP 0.78f                          /* the bass's two layers in the mix: the driven, filtered top, cut under 150 Hz */
#define BASS_BODY 1.1f                          /* a sine sound's top, which is the body (not cut)                       */
#define BASS_SUB 1.4f                           /* and the clean sub */
static const float DRONE_FR[EN_NSOUND] = {[17] = 2.0f, [18] = 3.5f, [19] = 5.19f, [27] = 7.0f};   /* DO_FMR's modulator ratio, by sound */
static const drone_snd_t DRONE_SOUND[EN_NSOUND] = {
    {DO_SAWS, 0.4f, 0.55f, 1.0f, 0.0f, 1.0f},   {DO_SAWS, 0.3f, 0.75f, 0.8f, -0.4f, 1.0f},
    {DO_SAWS, 0.45f, 0.5f, 2.2f, -0.3f, 1.0f},  {DO_SAWS, 0.3f, 0.8f, 3.0f, -0.6f, 0.9f},
    {DO_REESE, 0.5f, 0.4f, 1.4f, 0.0f, 1.0f},   {DO_PULSE, 0.45f, 0.45f, 1.1f, 0.0f, 1.0f},
    {DO_FM, 0.55f, 0.35f, 1.2f, 0.4f, 1.0f},    {DO_ORGAN, 0.45f, 0.5f, 1.0f, 0.6f, 0.9f},
    {DO_SAWS, 0.12f, 1.0f, 2.6f, -1.0f, 0.95f}, /* Rumble: the sub driven, the saws far back: a techno rumble */
    {DO_SINE, 0.6f, 0.5f, 1.3f, 0.0f, 1.05f},   /* Sub: a sine and its sub, a little drive */
    {DO_SQUARE, 0.45f, 0.45f, 1.0f, 0.2f, 0.95f},   /* Square: a hollow deep-house bass */
    {DO_HOOVER, 0.4f, 0.5f, 1.6f, 0.5f, 0.85f}, /* Hoover: detuned pulses, far apart, and an octave down */
    {DO_FIFTHS, 0.4f, 0.5f, 1.2f, 0.2f, 0.9f},  /* Fifths: the root and its fifth, a dub techno chord */
    {DO_METAL, 0.5f, 0.45f, 1.3f, 0.5f, 0.95f}, /* Metal: FM at a ratio off the harmonics: clangy */
    {DO_SYNC, 0.45f, 0.5f, 1.2f, 0.3f, 0.85f},  /* Sync: a saw synced, the envelope sweeping it */
    {DO_SAWS, 0.45f, 0.45f, 1.8f, 0.1f, 0.85f},  /* Bright (dark here): saws, driven, the filter half shut: the saws, the filter open */
    {DO_SAWS, 0.35f, 0.9f, 3.5f, -0.3f, 0.9f},  /* Wub: the sub on top, hard driven, the filter low: a dubstep wobble's body */
    {DO_FMR, 0.5f, 0.45f, 1.3f, 0.4f, 0.95f},   /* Bite: FM at 2, the envelope opening it */
    {DO_FMR, 0.45f, 0.4f, 1.1f, 0.6f, 0.9f},    /* Tine: FM at 3.5: an electric piano's bass */
    {DO_FMR, 0.5f, 0.4f, 1.4f, 0.5f, 0.9f},    /* Clang: FM far off the harmonics */
    {DO_REESE, 0.55f, 0.35f, 2.6f, 0.2f, 0.9f},  /* Gnarl: the reese driven hard */
    {DO_HOOVER, 0.3f, 0.6f, 1.0f, 0.3f, 0.9f},  /* Wide: the hoover, softer, the sub up */
    {DO_FIFTHS, 0.45f, 0.6f, 1.8f, -0.2f, 0.9f},    /* Power: the root and its fifth, driven */
    {DO_SINE, 0.3f, 0.8f, 1.4f, -0.8f, 1.05f},  /* Void: a sub-heavy sine, the filter low */
    {DO_REESE, 0.6f, 0.3f, 3.2f, -0.2f, 0.85f}, /* Boil (1.0.3): the reese hard driven, the sub light */
    {DO_SQUARE, 0.3f, 0.7f, 1.8f, -0.6f, 0.9f}, /* Marsh: a hollow square, murky */
    {DO_SAWS, 0.2f, 0.9f, 3.0f, -0.9f, 0.9f},   /* Tar: slow, thick saws under a heavy sub */
    {DO_FMR, 0.45f, 0.4f, 1.5f, 0.3f, 0.9f},    /* Shiver: FM at 7, thin and cold */
    {DO_FIFTHS, 0.3f, 0.8f, 2.2f, -0.7f, 0.9f}, /* Chasm: a dark fifth over a deep sub */
    {DO_SYNC, 0.5f, 0.4f, 1.6f, 0.6f, 0.8f},    /* Wail: a synced saw, the envelope sweeping it */
};
/* the acid's: the oscillator, its drive and level */
enum { AO_SAW, AO_SQUARE, AO_SYNC, AO_PLUCK, AO_PWM, AO_CHIP, AO_SUB, AO_TRANCE, AO_BLEEP, AO_FIFTH, AO_BELL, AO_ORGAN,
       AO_LASER, AO_FOLD, AO_SOFT, AO_FMR, AO_SUPER, AO_CZ, AO_MINI, AO_HYPER, AO_CZP, AO_CZB, AO_LEAD };
typedef struct { uint8_t osc; float drive, g; } acid_snd_t;
static const struct { float fr, i0, i1; uint8_t rise; } ACID_FM[EN_NACID] = {   /* AO_FMR: the modulator's ratio, the index (i0 + i1 * the envelope, or its opposite if rise) */
    [16] = {4.0f, 0.05f, 1.3f, 0},   [17] = {1.0f, 0.25f, 0.9f, 0},  [18] = {5.4f, 0.04f, 0.8f, 0},  [19] = {1.0f, 0.4f, 2.0f, 1},
    [20] = {2.76f, 0.2f, 1.8f, 0},   [21] = {3.0f, 0.5f, 1.2f, 0},   [22] = {4.01f, 0.05f, 0.5f, 0}, [23] = {1.5f, 0.35f, 1.6f, 0},
    [33] = {2.0f, 0.1f, 2.4f, 0}};
static const acid_snd_t ACID_SOUND[EN_NACID] = {
    {AO_SAW, 1.0f, 1.0f}, {AO_SQUARE, 1.0f, 1.0f}, {AO_SAW, 1.5f, 1.45f}, {AO_SYNC, 1.1f, 0.85f},
    {AO_PLUCK, 1.0f, 1.15f}, {AO_PWM, 1.0f, 1.0f}, {AO_CHIP, 1.2f, 0.7f}, {AO_SUB, 1.1f, 0.95f},
    {AO_TRANCE, 1.0f, 0.9f},                   /* Trance: three saws detuned, a trance arp's */
    {AO_BLEEP, 1.2f, 0.8f},                     /* Bleep: a sine, the bleeps of early techno */
    {AO_FIFTH, 1.1f, 0.85f},                    /* Fifth: a saw and its fifth, a rave stab */
    {AO_BELL, 1.0f, 1.0f},                      /* Bell: FM at 3.5, the index falling */
    {AO_ORGAN, 1.0f, 0.95f},                    /* Organ: drawbars, a house organ's riff */
    {AO_LASER, 1.0f, 1.0f},                     /* Laser: a sine, its pitch falling with the envelope */
    {AO_FOLD, 1.1f, 1.0f},                      /* Fold: a sine folded over, more as the envelope opens */
    {AO_SOFT, 1.1f, 0.95f},                      /* Soft: a triangle, round, for quiet arps */
    {AO_FMR, 1.0f, 1.0f},      /* Marimba: FM at 4, the index falling fast */
    {AO_FMR, 1.0f, 1.05f},     /* E.Piano: FM at 1: a Rhodes' bark and bell */
    {AO_FMR, 1.0f, 1.0f},      /* Kalimba: FM at 5.4: a thumb piano */
    {AO_FMR, 1.3f, 0.95f},      /* Brass: FM at 1, the index rising as the note settles */
    {AO_FMR, 1.0f, 0.95f},     /* Gong: FM at 2.76: a bar's partials */
    {AO_FMR, 1.3f, 1.0f},       /* Clav: FM at 3, bitten */
    {AO_FMR, 1.0f, 1.0f},     /* Vibes: FM at 4, soft */
    {AO_FMR, 1.0f, 1.0f},      /* Digital: FM at 1.5: a DX-style bell */
    {AO_SUPER, 1.1f, 0.7f},    /* Super: five saws spread, a trance lead's wall */
    {AO_CZ, 1.0f, 1.0f},       /* CZ: phase distortion, the saw bending open with the envelope, a resonant sweep on top */
    {AO_MINI, 1.2f, 0.85f},    /* Mini: a virtual analog: two saws a few cents apart and a pulse an octave down, a monosynth's bass */
    {AO_HYPER, 1.1f, 0.62f},   /* Hyper: five saws spread twice as wide (to +-60 cents), the wall of a hard trance lead */
    {AO_CZP, 1.0f, 1.0f},      /* CZ Pulse: phase distortion toward a square: the knee squeezes as the envelope falls, a hollow to a buzz */
    {AO_CZB, 0.9f, 0.95f},     /* CZ Bell: the cosine and a resonance at 3.5 times its pitch, ringing out with the envelope */
    {AO_LEAD, 1.2f, 0.8f},     /* Lead: two saws seven cents apart and a pulse whose width wanders: a monosynth lead's thickness */
    {AO_FOLD, 1.6f, 1.15f},    /* Venom (1.0.3): a sine folded hard */
    {AO_CHIP, 1.8f, 0.8f},     /* Static: a chip pulse driven into grit */
    {AO_FMR, 1.4f, 0.95f},     /* Thorn: FM at 2, the index high and falling */
    {AO_SOFT, 1.3f, 0.9f},     /* Dirge: a driven triangle, round and sad */
    {AO_CZP, 1.6f, 0.9f},      /* Hex: phase distortion squeezed and driven */
    {AO_HYPER, 1.5f, 0.85f},   /* Raze: the five-saw wall, pushed */
};

static int pad_snd(void) { return (unsigned)par[P_PADTONE] < EN_NSOUND ? par[P_PADTONE] : 0; }
static int pad_stabs(void)                      /* Comp: Hold never stabs, a rhythm always does, Auto as the sound is */
{
    const int c = par[P_PAD_COMP];
    return c == 1 ? 0 : c >= 2 ? 1 : PAD_SOUND[pad_snd()].stabs;
}
static int pad_osc(void) { return PAD_SOUND[pad_snd()].osc; }
static uint8_t stabs_were;                      /* the pad was stabbing (to start the breaths again after) */

void en_style_sounds(int16_t *p)                /* a stored style (1..4): its kit and sounds, as it sounded */
{
    static const int8_t PADS[EN_NSTYLE] = {-1, 6, 7, -1, -1}, DRONES[EN_NSTYLE] = {0, 1, 2, 0, 3},
                        ACIDS[EN_NSTYLE] = {-1, -1, -1, 2, -1};
    int st = p[P_STYLE];
    if (st <= 0 || st >= EN_NSTYLE)
        return;
    p[P_KIT_KICK] = p[P_KIT_SNARE] = p[P_KIT_HAT] = p[P_KIT_PERC] = (int16_t)st;
    if (PADS[st] >= 0)
        p[P_PADTONE] = PADS[st];
    p[P_DR_INST] = DRONES[st];
    if (ACIDS[st] >= 0)
        p[P_AC_WAVE] = ACIDS[st];
    p[P_STYLE] = 0;
}
static float stab_env, stab_k = 0.99f;          /* the pad's stabs: the envelope, its fall each 32 samples */

/* ---------------------------------------------------------------- links --- */
/* The drums patched into the voices (the Links page, each by its amount, 0 off): each kick opens the drone's filter for a
 * moment (a rolling bass from the kick's pattern), each snare or clap flashes the pad's filter open, a
 * hat on an acid note accents it, and the perc lane can be the acid's clock (it steps only on a perc
 * hit; in a breakdown, with the drums out, it runs free again). Each by its amount (0: none). */
static float lk_kick, lk_snare;                 /* their envelopes, 1 at a hit, falling */
static uint8_t lk_hat;                          /* a hat on this sixteenth */
static int links_on(void);

