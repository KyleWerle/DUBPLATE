/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* the tree of seeds, the engine's part: each stream from the root and its own label, so a stream drawn by one lane never moves another's.
 * The noise generators (the hiss, the vinyl, the hats' and the FM air's noise) stay at their constants: they are texture, with no
 * choice in them, and the FM air's runs on the other core. */
uint64_t en_mix64(uint64_t v, uint64_t label)
{
    uint64_t z = v + (label + 1u) * 0x9E3779B97F4A7C15ull;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ z >> 27) * 0x94D049BB133111EBull;
    return z ^ z >> 31;
}
uint64_t en_pressing(uint64_t root, uint64_t core)
{
    uint64_t p;
    if (!root)
        return 0;
    p = en_mix64(root ^ en_mix64(core, EN_SD_CORE), EN_SD_CORE);
    return p ? p : 1u;
}
static uint32_t root_seed(uint32_t label, uint32_t constant)
{
    const uint32_t s = (uint32_t)en_mix64(seed_root, label);
    return !seed_root ? constant : s ? s : 1u;
}
static void root_take(uint64_t root)
{
    seed_root = root;
    rng = root_seed(EN_SD_RNG, RNG_SEED);
    prng = root_seed(EN_SD_PAD, PRNG_SEED);
    pd_rng = root_seed(EN_SD_FAM, PD_SEED);
    bl_rng = root_seed(EN_SD_ROLES, BL_SEED);
    pc_rng = root_seed(EN_SD_PERC, PC_SEED);
    cm_rng = root_seed(EN_SD_PLUCK, CM_SEED);
    ac_ph_rnd = root_seed(EN_SD_PHRASE, AC_PH_SEED);
    kk_rng = root_seed(EN_SD_KICK, KK_SEED);
    sn_rng = root_seed(EN_SD_SNARE, SN_SEED);
    ax_rng = root_seed(EN_SD_EXP, AX_SEED);
    fq_rng = root_seed(EN_SD_FILLS, FQ_SEED);
    nb_rng = root_seed(EN_SD_NEWBASS, NB_SEED);
    sm_rng = root_seed(EN_SD_SUB, SM_SEED);
    sig_rng = root_seed(EN_SD_SIG, SIG_SEED);
    sig_ck_key = sig_pc_key = ~0u;              /* (the signals' click places and data patterns drawn again from it) */
    step_salt = root ? (uint32_t)en_mix64(root, EN_SD_STEP) : 0u;
    bar_base = root ? bars & ~3u : 0u;           /* (a piece pressed: its bars from the phrase it is loaded in) */
    if (root) {                                  /* a piece pressed: its slow motions from a start of their own (the arc from its
                                                  * middle, a new tide and new motions drawn at once, the LFOs from the top) */
        int i;
        mo_rng = root_seed(EN_SD_MOTION, MO_SEED);
        kick_phrase = ~0u;                       /* (the kick's articulation drawn again at its next phrase) */
        dd_in = -1;                              /* (the drums' drift counts its bars from here) */
        dd_bars = 0;
        arc = arc_tgt = 0.0f;
        arc_left = 0;
        for (i = 0; i < NMOD; i++)
            mod[i].left = 0;
        pad_lfo.ph = drone_lfo.ph = 0.0f;
    }
}

