/* SPDX-License-Identifier: GPL-3.0-only */
/* The project. Part of the unity build, after app.h.
 *
 * Ten pieces a style, each its settings (all but Tune, MIDI out, the theme and the composer off, which are the player's) and its six drum
 * patterns. While the power is on, the style playing keeps each piece's changes as you leave it (proj.slot); another style
 * comes up as saved. What is saved: each style's bank (the pieces saved with Global > SAVE) and its recordings, and the
 * player's three. A flash write silences the audio a moment, so the bank is written while stopped (project_flush, the UI's
 * to call). */
project_t proj;

/* THE STORED FORM. Every style is a bank of ten pieces in its own flash object (OBJ_BANK + style): the pieces saved with
 * Global > SAVE, in a packed form (a byte a setting: its value less its lowest, the pool, the six patterns), each in a fixed-size
 * record of IMG_REC bytes, so settings can be added without moving anything: a record written with fewer settings loads with the
 * piece's recipe for the missing ones. A save writes the style's object (22 ms of silence: the UI fades around it). The player's
 * three (Tune, MIDI out, the theme) are their own small object (OBJ_GLOB). */
#define IMG_MAGIC 0x31425044u                /* "DPB1": a DUBPLATE bank (no other form is read) */
#define IMG_VER 1u
#define IMG_HDR 16u                          /* magic 4, ver 1, style 1, npar 2, saved 2, record size 2, 4 spare */
#define IMG_REC 380u                         /* ten records fill the object: IMG_LEN is 3,816 of PLAT_STORE_MAX's 3,840 bytes */
#define IMG_LEN (IMG_HDR + NPIECES * IMG_REC)
#define REC_PAR (2u + 2u * EN_NPAT * EN_NLANE)   /* the settings follow the pool and the patterns */
#define REC_MOD 280u                             /* the step tricks (EN_NLANE * 16 bytes) */
#define REC_CHL (REC_MOD + EN_NLANE * 16u)       /* the chords stored with the piece end the record (4 bytes) */
#define REC_ACL (REC_MOD - 24u)                  /* the frozen acid line before them (18 bytes; zeros in an older record) */
#define REC_CML1 250u                            /* the frozen pluck line (12 bytes) in the two gaps: six after the settings, six after the acid line */
#define REC_CML2 (REC_ACL + 18u)
typedef char img_fits[IMG_LEN <= PLAT_STORE_MAX ? 1 : -1];
typedef char rec_fits[REC_PAR + P_NPARAMS <= REC_CML1 && REC_CML1 + 6u <= REC_ACL ? 1 : -1];
typedef char rec_ends[REC_CHL + 4u == IMG_REC && REC_CML2 + 6u <= REC_MOD ? 1 : -1];
static uint8_t image[PLAT_STORE_MAX];        /* the playing style's bank, as it is in flash and as the next save writes it (its first IMG_LEN bytes) */
/* THE RECORDINGS. What the piece record has no room for: what the player recorded (RECD_*), the pluck's steps past sixteen and the
 * bass filter's type and the bass's figures, and each piece's pressing. Each style's are a small object of their own (OBJ_RECS +
 * style), written with the bank; a piece not saved has zeros there.
 * THE PRESSINGS (wander.c) follow the ten records, 8 bytes a piece: the streams' root its material came from (0: none). THE BASS LINES
 * follow them, with each piece's drum slots kept (edited in the sequencer), RECS_XLEN bytes a piece. THE SUB MOTION'S FLATTENING
 * follows them, a byte a piece (0: the style's whole motion). What comes before each is as it was, so an object written before
 * pressings (RECS_LEN_OLD bytes), before bass lines (RECS_LEN_PRS) or before the sub motion (RECS_LEN_BLL) loads with none, and an
 * older firmware reads what it knows from a longer one (a load stops at the buffer's end). */
#define RECS_MAGIC 0x31525044u               /* "DPR1" */
#define RECS_VER 2u
#define RECS_HDR 8u                          /* magic 4, ver 1, style 1, record size 1, 1 spare */
#define RECS_FT (1u + EN_CM_TAIL)            /* a record: recd, the pluck's tail, the bass filter's type, the bass's figures (2) */
#define RECS_BF (RECS_FT + 1u)
#define RECS_REC (RECS_BF + 2u)
#define RECS_PRS (RECS_HDR + NPIECES * RECS_REC)
#define RECS_LEN_OLD RECS_PRS
#define RECS_LEN_PRS (RECS_PRS + NPIECES * 8u)
#define RECS_XTRA RECS_LEN_PRS
#define RECS_XLEN (BLL_LEN + 1u)                 /* a piece's: its bass line, then its drum slots kept */
#define RECS_LEN_BLL (RECS_XTRA + NPIECES * RECS_XLEN)
#define RECS_SUB RECS_LEN_BLL
#define RECS_LEN (RECS_SUB + NPIECES)
typedef char styles_fit[EN_NGENRE <= PLAT_NSTYLE ? 1 : -1];   /* a style past PLAT_NSTYLE has nowhere to be saved */
typedef char recs_fit[RECS_LEN <= PLAT_STORE_MAX ? 1 : -1];
static uint8_t recs[RECS_LEN] EN_POOL;      /* the playing style's, as the next save writes it */
static uint64_t press_now;                  /* the playing piece's pressing (wander.c): what a save keeps with it */
static uint16_t saved;                       /* bit i: piece i is in the image */
static uint8_t pending, pending_glob;        /* the pieces; the player's three (theme, Tune, MIDI out) */
static uint8_t bass_home = 255;              /* the bass sound the piece's level is set for: the engine's home (en_bass_home) */
/* THE PLAYER'S OWN (OBJ_GLOB): Tune, MIDI out, the theme, the piece stored last; then (version 2) the power-on count and the
 * neural core. The first twelve bytes are version 1's, as they were, so either reads the other's: version 1's glob loads with
 * its four kept and the core new, and an older firmware reads its four from version 2's. The composer off (blank) takes version 2's
 * spare half-word, which every glob before it holds as 0: an older glob loads with the composer on. */
#define CORE_N 256u                          /* the neural core: four regions of 64 bytes */
#define CORE_REGION 64u
typedef struct {
    uint32_t magic;
    int16_t tune, midi, theme, last;         /* last: the style and piece stored last (LAST_*), where power-up returns; 0 none */
    uint16_t ver, blank;                     /* (version 1 ends before ver); blank: the composer off (P_BLANK) */
    uint32_t boots;                          /* power-ons so far, this one counted */
    uint8_t core[CORE_N];
} glob_t;
#define GLOB_V1_LEN 12u
#define GLOB_VER 2u
_Static_assert(__builtin_offsetof(glob_t, ver) == GLOB_V1_LEN, "version 1's glob is version 2's first twelve bytes");
#define LAST_SET 0x100
#define LAST_OF(g, i) (LAST_SET | (g) << 4 | (i))
#define GLOB_MAGIC 0x4C474D50u               /* "PMGL" */
static glob_t glob;
static uint8_t core_new;                     /* no core in flash (a first power-on, or a version 1 glob): filled whole from the root */

/* THE FORMS KEPT. A bank or recordings object is read in every form a released firmware wrote: a change to the records bumps
 * IMG_VER or RECS_VER, adds the older form's reader to bank_form / recs_form, and freezes a style saved in that form under
 * tests/golden/ (tests/scenarios/golden.amb loads it). An object of ours (its magic, its style) in a later version's form is
 * never written over: the style is locked, its pieces play as recipes, and a save says to back up. One in this version's form
 * that this firmware cannot read is a development build's (its record size differs): not read, not locked, written over by
 * the next save (devform.amb). */
static uint8_t locked;                       /* the playing style's saves are in a form this firmware does not read */
static uint16_t rd16(const uint8_t *b) { return (uint16_t)(b[0] | b[1] << 8); }
static uint32_t rd32(const uint8_t *b) { return (uint32_t)rd16(b) | (uint32_t)rd16(b + 2) << 16; }
static int bank_ours(const uint8_t *b, int n, int g) { return n >= (int)IMG_HDR && rd32(b) == IMG_MAGIC && b[5] == (uint8_t)g; }
static int bank_form(const uint8_t *b, int n)  /* 1: a form this firmware reads (today only its own) */
{
    return b[4] == IMG_VER && rd16(b + 10) == IMG_REC && n >= (int)IMG_LEN;
}
static int recs_ours(const uint8_t *b, int n, int g) { return n >= (int)RECS_HDR && rd32(b) == RECS_MAGIC && b[5] == (uint8_t)g; }
static int recs_form(const uint8_t *b, int n)
{
    return b[4] == RECS_VER && b[6] == RECS_REC && (n == (int)RECS_LEN || n == (int)RECS_LEN_BLL || n == (int)RECS_LEN_PRS || n == (int)RECS_LEN_OLD);
}
int project_locked(void) { return locked; }

static uint8_t slots_g;                      /* the style the slots hold: the style playing, but the incoming one through a style mix */
const char *piece_name(int i) { return en_piece_name_g(slots_g, i); }

static void recipe(int i, slot_t *s)
{
    en_piece_g(slots_g, i, s->par, &s->pool);
    en_piece_pats_g(slots_g, i, s->pats);
    en_piece_mods_g(slots_g, i, s->mod);
    memset(s->acl, 0, sizeof s->acl);
    memset(s->cml, 0, sizeof s->cml);
    memset(s->chl, 0xFF, sizeof s->chl);
    memset(s->cmt, 0, sizeof s->cmt);
    memset(s->bll, 0, sizeof s->bll);
    s->kept = 0;
    s->recd = 0;
    s->bft = EN_BF_SOUND;
    s->blf = 0;
    s->sub_flat = 0;
}

static int16_t clamp_par(int p, int v)
{
    const en_param_t *pi = en_param_info(p);
    return (int16_t)(v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v);
}

static int pool_ok(uint32_t p)               /* the root and at least two more notes */
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return (p & 1u) && !(p >> 12) && n >= 3;
}

/* THE STYLE GROUPS OF A PIECE: each setting belongs to the group of parts it shapes (amb.h PS_*), so a mix can bring a piece in a
 * group at a time. A setting that feeds one voice from another (the links) goes with the voice it moves. The player's own (the
 * globals) belong to none: PG_PLAYER, applied only with a whole piece. */
int project_par_group(int p)
{
    if (en_par_global(p))
        return PG_PLAYER;
    if (p >= P_LANE && p < P_LANE + 3 * EN_NLANE)
        return EN_LANE_GROUP((p - P_LANE) / 3);
    {
        static const uint8_t PER_LANE[] = {P_COND, P_PROB, P_LLEN, P_DENS, P_LSRC};   /* a setting a lane, P_x + lane */
        unsigned k;
        for (k = 0; k < sizeof PER_LANE; k++)
            if (p >= PER_LANE[k] && p < PER_LANE[k] + EN_NLANE)
                return EN_LANE_GROUP(p - PER_LANE[k]);
    }
    switch (p) {
    case P_PAD: case P_BRIGHT: case P_PADTONE: case P_DETUNE: case P_PE_ATK: case P_PE_HOLD: case P_PE_REL: case P_PE_REST:
    case P_PL_RATE: case P_PL_DEPTH: case P_PL_SHAPE: case P_PL_DEST: case P_PAD_OCT: case P_VOICING: case P_PL_CHO: case P_PAD_COMP:
    case P_PAN: case P_SEND: case P_LK_SNARE:
        return PS_PAD;
    case P_DRIFT: case P_CHORD: case P_CH_LOOP: case P_ROOT: case P_MODE: case P_OCT:
        return PS_HARM;
    case P_BASS: case P_BASSOCT: case P_DR_CUT: case P_DR_RES: case P_DE_TRIG: case P_DE_ATK: case P_DE_DEC: case P_DE_AMT:
    case P_DL_RATE: case P_DL_DEPTH: case P_DL_SHAPE: case P_DL_DEST: case P_DR_INST: case P_BL_MODE: case P_BL_LEN: case P_BL_MOVE:
    case P_BL_GLIDE: case P_PAN1: case P_SEND1: case P_LK_KICK:
        return PS_BASS;
    case P_ACID: case P_AC_CUT: case P_AC_RES: case P_AC_ENV: case P_AC_DEC: case P_AC_ACC: case P_AC_SLIDE: case P_AC_WAVE:
    case P_AC_DENS: case P_AC_LEN: case P_AC_RANGE: case P_AC_MUT: case P_AC_OCT: case P_AC_EVERY: case P_AC_RESP: case P_AC_CHG:
    case P_AC_LOCK: case P_AC_CHANCE: case P_PAN2: case P_SEND2: case P_LK_HAT: case P_LK_PERC:
        return PS_LEAD;
    case P_CM_LVL: case P_CM_SND: case P_CM_DENS: case P_CM_OCT: case P_CM_DEC: case P_CM_STYLE: case P_CM_RATE: case P_CM_RANGE:
    case P_CM_VU: case P_CM_LOOP: case P_CM_LEAP: case P_CM_MOTIF: case P_CM_LOCK: case P_PAN3: case P_SEND3:
        return PS_PLUCK;
    case P_PULSE: case P_DRIVE: case P_GHOST: case P_ACCENT: case P_HUMAN: case P_KIT_KICK: case P_KIT_SNARE: case P_PATTERN:
    case P_CHAIN: case P_SLICE: case P_TIME: case P_DD_CHANGE: case P_DD_EVERY: case P_DD_POOL: case P_DD_MUTATE: case P_PAN4: case P_SEND4:
        return PS_BEAT;
    case P_KIT_HAT: case P_KIT_PERC: case P_DR_GEN:
        return PS_TOP;
    default:                                 /* the piece's mix and arrangement: tempo, CHANGE, motion, swing, the vinyl, the echo and the
                                              * reverb, the master bus, the links' switch (and the free slots) */
        return PS_MIX;
    }
}

static void take_groups(int i, unsigned groups)   /* piece i's style groups (a bit each, PS_*) from its slot into play, the player's kept */
{
    const slot_t *s = &proj.slot[i];
    const unsigned recd = (groups >> PS_BEAT & 1u ? RECD_DRUMS : 0u) | (groups >> PS_BASS & 1u ? RECD_BASS : 0u) |
                          (groups >> PS_HARM & 1u ? RECD_CHORDS : 0u);
    int p, l;
    for (p = 0; p < P_NPARAMS; p++)
        if (!en_par_sticky(p) && (groups >> project_par_group(p) & 1u))
            proj.par[p] = s->par[p];
    for (l = 0; l < EN_NLANE; l++)
        if (groups >> EN_LANE_GROUP(l) & 1u) {
            for (p = 0; p < EN_NPAT; p++)
                en_pats[p][l] = s->pats[p][l];
            for (p = 0; p < 16; p++)
                en_mod[l][p] = s->mod[l][p];
        }
    if (groups >> PS_HARM & 1u) {
        proj.pool = s->pool;
        memcpy(proj.chl, s->chl, sizeof proj.chl);
    }
    if (groups >> PS_LEAD & 1u)
        memcpy(proj.acl, s->acl, sizeof proj.acl);
    if (groups >> PS_PLUCK & 1u) {
        memcpy(proj.cml, s->cml, sizeof proj.cml);
        memcpy(proj.cmt, s->cmt, sizeof proj.cmt);
    }
    if (groups >> PS_BASS & 1u) {
        memcpy(proj.bll, s->bll, sizeof proj.bll);
        proj.bft = s->bft;
        proj.blf = s->blf;
        proj.sub_flat = s->sub_flat;
    }
    if (groups >> PS_BEAT & 1u)
        proj.kept = s->kept;
    proj.recd = (uint8_t)((proj.recd & ~recd) | (s->recd & recd));
}
static void take(int i) { take_groups(i, PG_PIECE); }   /* piece i's slot into play (its patterns too), the globals kept */

/* A bass sound other than home, kept with the piece: the level moves by the dB the engine plays it at (bass_vol is the level squared:
 * 40 dB a decade), so the piece sounds as it was heard, and the sound is home. A level the range cannot hold stops at its end. */
static void bass_bake(void)
{
    int db = en_bass_swap_db(proj.genre, bass_home, proj.par[P_DR_INST]);
    if (db) {
        const en_param_t *pi = en_param_info(P_BASS);
        float k = 1.0f, v;
        for (; db > 0; db--)
            k *= 1.0592537f;                 /* 10^(1/40) */
        for (; db < 0; db++)
            k *= 0.94406088f;
        v = (float)proj.par[P_BASS] * k + 0.5f;
        proj.par[P_BASS] = (int16_t)(v < (float)pi->lo ? pi->lo : v > (float)pi->hi ? pi->hi : (int)v);
    }
    bass_home = (uint8_t)proj.par[P_DR_INST];
}

static void keep(void)                       /* the piece playing, into its slot */
{
    slot_t *s = &proj.slot[proj.piece];
    int p, l;
    bass_bake();
    for (p = 0; p < P_NPARAMS; p++)
        s->par[p] = proj.par[p];
    s->pool = proj.pool;
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            s->pats[p][l] = en_pats[p][l];
    for (l = 0; l < EN_NLANE; l++)
        for (p = 0; p < 16; p++)
            s->mod[l][p] = en_mod[l][p];
    en_acid_pack(s->acl);                     /* the acid's and the pluck's lines as they are now: frozen or not, the piece comes back with them */
    en_pluck_pack(s->cml);
    en_pluck_pack_tail(s->cmt);
    memcpy(s->chl, proj.chl, sizeof s->chl);  /* (the store packs them: piece_store) */
    memcpy(s->bll, proj.bll, sizeof s->bll);
    s->kept = proj.kept;
    s->recd = proj.recd;
    s->bft = proj.bft;
    s->blf = en_bass_figs();
    s->sub_flat = proj.sub_flat;
}

static void wr16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *b, uint32_t v) { wr16(b, v); wr16(b + 2, v >> 16); }
static uint32_t bank_obj(int g) { return (uint32_t)OBJ_BANK + (uint32_t)g; }
static uint32_t recs_obj(int g) { return (uint32_t)OBJ_RECS + (uint32_t)g; }

static void glob_sync(void)                  /* the player's own, from play */
{
    glob.tune = proj.par[P_TUNE];
    glob.midi = proj.par[P_MIDI];
    glob.theme = proj.par[P_THEME];
    glob.blank = (uint16_t)proj.par[P_BLANK];
}

/* a piece in the stored form, and back (the slot should hold the recipe first: what the record lacks keeps it). A value out of
 * its range is clamped and a pool that is no scale keeps the recipe's: the piece loads, never dropped for one value */
static void pack_slot(const slot_t *s, uint8_t *rec)
{
    int p, l;
    memset(rec, 0, IMG_REC);
    wr16(rec, s->pool);
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            wr16(rec + 2 + 2 * (p * EN_NLANE + l), s->pats[p][l]);
    for (p = 0; p < P_NPARAMS; p++) {
        const int v = s->par[p] - en_param_info(p)->lo;
        rec[REC_PAR + p] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
    for (l = 0; l < EN_NLANE; l++)
        for (p = 0; p < 16; p++)
            rec[REC_MOD + l * 16 + p] = s->mod[l][p];
    memcpy(rec + REC_ACL, s->acl, 18);
    memcpy(rec + REC_CML1, s->cml, 6);
    memcpy(rec + REC_CML2, s->cml + 6, 6);
    memcpy(rec + REC_CHL, s->chl, 4);
}
static void unpack_slot(const uint8_t *rec, uint32_t npar, slot_t *s)
{
    int p, l;
    memcpy(s->chl, rec + REC_CHL, 4);
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            s->pats[p][l] = rd16(rec + 2 + 2 * (p * EN_NLANE + l));
    if (pool_ok(rd16(rec)))
        s->pool = rd16(rec);
    for (l = 0; l < EN_NLANE; l++)
        for (p = 0; p < 16; p++)
            s->mod[l][p] = rec[REC_MOD + l * 16 + p];
    memcpy(s->acl, rec + REC_ACL, 18);
    memcpy(s->cml, rec + REC_CML1, 6);
    memcpy(s->cml + 6, rec + REC_CML2, 6);
    for (p = 0; (uint32_t)p < npar && p < P_NPARAMS; p++) {
        s->par[p] = clamp_par(p, en_param_info(p)->lo + rec[REC_PAR + p]);
    }
    if (!s->par[P_LINKS]) {                      /* stored with the links switched off: their amounts are the switch now, so none */
        s->par[P_LK_KICK] = s->par[P_LK_SNARE] = s->par[P_LK_HAT] = s->par[P_LK_PERC] = 0;
        s->par[P_LINKS] = 1;
    }
}
static void recs_pack(const slot_t *s, int i)
{
    uint8_t *r = recs + RECS_HDR + (uint32_t)i * RECS_REC;
    r[0] = s->recd;
    memcpy(r + 1, s->cmt, EN_CM_TAIL);
    r[RECS_FT] = s->bft;
    wr16(r + RECS_BF, s->blf);
}
static void recs_header(int g)
{
    memset(recs, 0, RECS_HDR);
    wr32(recs, RECS_MAGIC);
    recs[4] = RECS_VER;
    recs[5] = (uint8_t)g;
    recs[6] = RECS_REC;
}
static void recs_load(int g)                 /* the saved pieces' recordings into their slots (none stored: zeros) */
{
    const int n = plat_store_load(recs_obj(g), recs, sizeof recs);
    int i;
    if (recs_ours(recs, n, g) && !recs_form(recs, n) && recs[4] > RECS_VER)
        locked = 1;                             /* a later firmware's: kept as it is in flash (a development form of this version: written over) */
    if (!recs_ours(recs, n, g) || !recs_form(recs, n))
        memset(recs, 0, sizeof recs);
    else if (n < (int)RECS_LEN)
        memset(recs + n, 0, RECS_LEN - (uint32_t)n);   /* (written before pressings, bass lines or the sub motion: none) */
    for (i = 0; i < NPIECES; i++) {
        uint8_t *r = recs + RECS_HDR + (uint32_t)i * RECS_REC, *bl = recs + RECS_XTRA + (uint32_t)i * RECS_XLEN;
        if (saved >> i & 1u) {
            proj.slot[i].recd = r[0];
            memcpy(proj.slot[i].cmt, r + 1, EN_CM_TAIL);
            proj.slot[i].bft = r[RECS_FT] < EN_BF_N ? r[RECS_FT] : EN_BF_SOUND;
            proj.slot[i].blf = rd16(r + RECS_BF);
            memcpy(proj.slot[i].bll, bl, BLL_LEN);
            proj.slot[i].kept = bl[BLL_LEN];
            proj.slot[i].sub_flat = recs[RECS_SUB + i] > 100 ? 100 : recs[RECS_SUB + i];
        } else {
            memset(r, 0, RECS_REC);
            memset(recs + RECS_PRS + 8u * (uint32_t)i, 0, 8);
            memset(bl, 0, RECS_XLEN);
            recs[RECS_SUB + i] = 0;
        }
    }
    recs_header(g);
}
static void image_header(int g)
{
    memset(image, 0, IMG_HDR);
    wr32(image, IMG_MAGIC);
    image[4] = IMG_VER;
    image[5] = (uint8_t)g;
    wr16(image + 6, P_NPARAMS);
    wr16(image + 8, saved);
    wr16(image + 10, IMG_REC);
}

/* style g's pieces into the slots: each its recipe, or as saved */
static void image_load(int g)
{
    int i, n;
    slots_g = (uint8_t)g;
    saved = 0;
    locked = 0;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    n = plat_store_load(bank_obj(g), image, sizeof image);
    if (bank_ours(image, n, g) && bank_form(image, n)) {
        const uint32_t npar = rd16(image + 6);
        const uint16_t sv = rd16(image + 8);
        for (i = 0; i < NPIECES; i++)
            if (sv >> i & 1u) {
                unpack_slot(image + IMG_HDR + (uint32_t)i * IMG_REC, npar, &proj.slot[i]);
                saved |= (uint16_t)(1u << i);
            }
    } else {
        if (bank_ours(image, n, g) && image[4] > IMG_VER)
            locked = 1;                         /* a later firmware's: kept as it is in flash (a development form of this version: written over) */
        memset(image, 0, sizeof image);
    }
    for (i = 0; i < NPIECES; i++)       /* the image is what the slots saved hold */
        if (saved >> i & 1u)
            pack_slot(&proj.slot[i], image + IMG_HDR + (uint32_t)i * IMG_REC);
    image_header(g);
    recs_load(g);
}

static void glob_load(void)                  /* the player's own: their object (either version), else the defaults and no core */
{
    const int n = plat_store_load(OBJ_GLOB, &glob, sizeof glob);
    core_new = !(n == (int)sizeof glob && glob.magic == GLOB_MAGIC && glob.ver == GLOB_VER);
    if (n < (int)GLOB_V1_LEN || glob.magic != GLOB_MAGIC) {
        memset(&glob, 0, sizeof glob);
        glob.tune = en_param_info(P_TUNE)->def;
        glob.midi = en_param_info(P_MIDI)->def;
        glob.theme = en_param_info(P_THEME)->def;
    }
    if (core_new)
        glob.boots = glob.blank = 0;
    glob.magic = GLOB_MAGIC;
    glob.ver = GLOB_VER;
    if (glob.blank > 1u)
        glob.blank = 0;
}

/* THE NEURAL CORE: 256 bytes that are never rebuilt. Each power-on rewrites one region of 64 bytes from the root, in turn (the
 * first power-on region 0, the next region 1 ...), and four single cells; with no core in flash it fills them all. Its digest
 * goes into the streams' root (en_pressing), so one root on two cores plays two ways, and a unit's core drifts over its life.
 * Power-on: project_start, project_boot, plat_root, project_core, then project_boot_write while stopped. */
uint32_t project_boot(void) { return ++glob.boots; }
uint32_t project_boots(void) { return glob.boots; }
static uint64_t core_digest;
uint64_t project_core_digest(const uint8_t *core)   /* core: CORE_N bytes (0: this unit's) */
{
    uint64_t d = CORE_N;
    uint32_t i, k;
    if (!core)
        core = glob.core;
    for (i = 0; i < CORE_N; i += 8u) {
        uint64_t w = 0;
        for (k = 0; k < 8u; k++)
            w |= (uint64_t)core[i + k] << (8u * k);
        d = en_mix64(d ^ w, EN_SD_CORE);
    }
    return d;
}
uint64_t project_core(uint64_t root)
{
    const uint64_t r = en_mix64(root, glob.boots) ^ EN_SD_CORE;
    const uint32_t from = core_new ? 0u : (glob.boots - 1u) % (CORE_N / CORE_REGION) * CORE_REGION;
    const uint32_t to = core_new ? CORE_N : from + CORE_REGION;
    uint32_t i;
    for (i = from; i < to; i += 8u) {
        const uint64_t w = en_mix64(r, i);
        uint32_t k;
        for (k = 0; k < 8u; k++)
            glob.core[i + k] = (uint8_t)(w >> (8u * k));
    }
    for (i = 0; i < 4u; i++) {                   /* the single cells: anywhere */
        const uint64_t w = en_mix64(r, CORE_N + i);
        glob.core[w % CORE_N] = (uint8_t)(w >> 32);
    }
    core_new = 0;
    core_digest = project_core_digest(0);
    return core_digest;
}
uint64_t project_core_now(void) { return core_digest; }
uint64_t project_pressing(void) { return press_now; }
void project_press(uint64_t p) { press_now = p; }
uint64_t project_saved_pressing(int i)
{
    const uint8_t *b = recs + RECS_PRS + 8u * (uint32_t)i;
    return project_saved(i) ? (uint64_t)rd32(b) | (uint64_t)rd32(b + 4) << 32 : 0u;
}
const uint8_t *project_core_cells(void) { return glob.core; }
int project_boot_write(void)                 /* the count and the core into flash (stopped, before PLAY); what else waits is left waiting */
{
    glob.magic = GLOB_MAGIC;
    return plat_store_save(OBJ_GLOB, &glob, sizeof glob);
}

/* power-on: each piece as saved, or its recipe. The style and piece stored last, if one was; else a piece at
 * random in the first style on the knob (ROOTS). Seed 0 (the tests'): HEAVY's first piece, exact. */
void project_start(uint32_t seed)
{
    static const uint8_t NUDGE[] = {P_PAD, P_ACID, P_BASS, P_PULSE, P_NOISE, P_EVOLVE, P_DRIFT, P_MOTION, P_BRIGHT,
                                    P_DETUNE, P_DR_CUT, P_DR_RES, P_DE_AMT, P_DL_DEPTH, P_AC_CUT, P_AC_RES,
                                    P_AC_ENV, P_AC_DEC, P_AC_DENS, P_AC_MUT, P_ECHO, P_REVERB, P_SIZE, P_DRIVE};
    uint32_t r = seed, i;
    memset(&proj, 0, sizeof proj);
    image_load(0);
    glob_load();
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info((int)i)->def;
    proj.par[P_TUNE] = clamp_par(P_TUNE, glob.tune);
    proj.par[P_MIDI] = clamp_par(P_MIDI, glob.midi);
    proj.par[P_THEME] = clamp_par(P_THEME, glob.theme);
    proj.par[P_BLANK] = clamp_par(P_BLANK, (int)glob.blank);
    proj.leds = 1;
#define NEXT() (r ^= r << 13, r ^= r >> 17, r ^= r << 5, r)
    proj.piece = seed ? (uint8_t)(NEXT() % NPIECES) : 0u;
    if (seed)                                /* nothing stored yet: the first style on the knob (ROOTS, where the night starts) */
        proj.genre = (uint8_t)en_style_at(0);
    if (seed && (glob.last & LAST_SET)) {    /* back where the last store was: that style's bank */
        const int g = glob.last >> 4 & 15, i = glob.last & 15;
        if (g < EN_NGENRE)
            proj.genre = (uint8_t)g;
        if (g < EN_NGENRE && i < NPIECES)
            proj.piece = (uint8_t)i;
    }
    if (proj.genre)
        image_load(proj.genre);
    take(proj.piece);
    /* DARK-1: PERF-1 nudged an unsaved start piece's knobs a little at every power-on. A factory preset must be the same preset each time (and
     * the browser's preset list must load exactly the recipe), so the piece is taken as its recipe has it; the engine's own seed still varies the playing. */
    (void)NUDGE;
#undef NEXT
    if (seed)
        en_seed(seed ^ seed >> 16);
}

void project_apply_groups(unsigned groups) { project_apply_groups_g(groups, proj.genre); }

void project_apply_groups_g(unsigned groups, int g)   /* the style groups' values (a bit each, PS_*; PG_PLAYER the player's own) to the engine, in
                                                       * one order, the groups played in style g */
{
    int i;
    for (i = 0; i < PS_N; i++)
        if (groups >> i & 1u)
            en_part_style(i, g);             /* (the style's ways in the engine: at power-up too, which may return to any style) */
    for (i = 0; i < P_NPARAMS; i++)
        if (groups >> project_par_group(i) & 1u)
            en_set(i, proj.par[i]);
    if (groups >> PS_HARM & 1u)
        en_pool(proj.pool);
    if (groups >> PS_BASS & 1u) {
        en_bass_filter(proj.bft);
        en_sub_depth(100 - proj.sub_flat);
        en_bass_figs_set(proj.blf);
    }
    if (groups >> PS_LEAD & 1u) {   /* the acid line stored with the piece, frozen or not (never an empty one: that is a line never stored); the regrow after keeps it */
        int k, any = 0;
        for (k = 0; k < 18; k++)
            any |= proj.acl[k];
        if (any)
            en_acid_unpack(proj.acl);
    }
    if (groups >> PS_PLUCK & 1u) {           /* the pluck line, likewise (frozen, it stays; free, it goes on from there) */
        int k, any = 0;
        for (k = 0; k < 12; k++)
            any |= proj.cml[k];
        if (any)
            en_pluck_unpack(proj.cml);
        for (k = 0, any = 0; k < EN_CM_TAIL; k++)
            any |= proj.cmt[k];
        if (any)
            en_pluck_unpack_tail(proj.cmt);
    }
    if (groups >> PS_HARM & 1u) {
        en_chords_seed(proj.chl);            /* the chords stored with it (none: the walk starts at home) */
        en_prog(proj.recd & RECD_CHORDS ? proj.chl : 0);   /* or the player's progression, a chord a bar */
    }
    if (groups >> PS_BASS & 1u) {
        const uint32_t ties = rd16(proj.bll + EN_BL_STEPS);
        int s;
        for (s = 0; s < EN_BL_STEPS; s++)
            en_bass_line(s, proj.bll[s], (int)(ties >> s & 1u));
        en_bass_line_on(proj.recd & RECD_BASS);
        bass_home = (uint8_t)proj.par[P_DR_INST];
        en_bass_home();
    }
}
void project_apply(void) { project_apply_groups(PG_PIECE); }

void project_keep(void) { keep(); }
void project_take_groups(int i, unsigned groups) { take_groups(i, groups); }
void project_land(int i) { proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES); }

void project_piece(int i)
{
    keep();
    proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES);
    take(proj.piece);
}

/* A style mix's start: the piece playing kept in its own style's bank (a piece saved and not yet written goes first), and the incoming
 * style's bank into the slots. The style heard (proj.genre) and the piece playing stay until the mix lands. -1 as project_set_genre. */
int project_load_style(int g)
{
    int r = 0;
    keep();
    if (pending && project_flush() != 0) {
        pending = 0;
        r = -1;
    }
    image_load(((g % EN_NGENRE) + EN_NGENRE) % EN_NGENRE);
    return r;
}

/* the styles: each its own bank in flash (the pieces saved in it, the rest their recipes). A switch brings up the other bank with the
 * same piece number; the changes not saved last while you stay in a style. A piece saved but not yet written goes first: -1 when
 * the flash would not take it (the switch goes ahead; the screen says so). */
int project_set_genre(int g)
{
    int r = 0;
    g = ((g % EN_NGENRE) + EN_NGENRE) % EN_NGENRE;
    if (g == proj.genre)
        return 0;
    keep();
    if (pending && project_flush() != 0) {
        pending = 0;                            /* (the old style's buffers go: nothing is left to write) */
        r = -1;
    }
    proj.genre = (uint8_t)g;
    image_load(g);
    take(proj.piece);
    return r;
}

int project_piece_save(void)
{
    if (locked)
        return -1;
    keep();
    pack_slot(&proj.slot[proj.piece], image + IMG_HDR + (uint32_t)proj.piece * IMG_REC);
    recs_pack(&proj.slot[proj.piece], proj.piece);
    wr32(recs + RECS_PRS + 8u * proj.piece, (uint32_t)press_now);
    wr32(recs + RECS_PRS + 8u * proj.piece + 4u, (uint32_t)(press_now >> 32));
    memcpy(recs + RECS_XTRA + (uint32_t)proj.piece * RECS_XLEN, proj.slot[proj.piece].bll, BLL_LEN);
    recs[RECS_XTRA + (uint32_t)proj.piece * RECS_XLEN + BLL_LEN] = proj.slot[proj.piece].kept;
    recs[RECS_SUB + proj.piece] = proj.slot[proj.piece].sub_flat;
    saved |=(uint16_t)(1u << proj.piece);
    pending = 1;
    glob_sync();
    glob.last = (int16_t)LAST_OF(proj.genre, proj.piece);
    pending_glob = 1;
    return 0;
}

int project_piece_factory(void)
{
    if (locked)
        return -1;
    recipe(proj.piece, &proj.slot[proj.piece]);
    take(proj.piece);
    if (saved >> proj.piece & 1u) {
        saved &= (uint16_t)~(1u << proj.piece);
        memset(image + IMG_HDR + (uint32_t)proj.piece * IMG_REC, 0, IMG_REC);
        memset(recs + RECS_HDR + (uint32_t)proj.piece * RECS_REC, 0, RECS_REC);
        memset(recs + RECS_PRS + 8u * proj.piece, 0, 8);
        memset(recs + RECS_XTRA + (uint32_t)proj.piece * RECS_XLEN, 0, RECS_XLEN);
        recs[RECS_SUB + proj.piece] = 0;
        pending = 1;
    }
    return 0;
}

/* THE DISTANCE (the climb mark): how far the piece as SAVE would store it is from the piece as stored, its record if saved, else its
 * recipe. Each setting counts up to one change (a quarter of its range is a whole one; a sound or a mode is one), a drum lane's steps an
 * eighth each, a step trick likewise, the scale, the recordings, a recorded progression or bass line that differs from the stored one and
 * the bass filter's type one each, and new lines from FLIP or CHANGE (a lead or pluck line, a chord walk, bass figures) one in all.
 * What the piece does by itself does not count: the chord walk, the bass's figures, a free acid or pluck line, the pattern drum drift
 * picks. */
#define FAR_ONE 16
static uint8_t home_rec[IMG_REC];
static int16_t home_of = -1;                 /* the style and piece home_rec holds as its recipe (-1: none) */
static const uint8_t *home(void)
{
    const int16_t key = (int16_t)(proj.genre * NPIECES + proj.piece);
    if (saved >> proj.piece & 1u)
        return image + IMG_HDR + (uint32_t)proj.piece * IMG_REC;
    if (home_of != key) {
        slot_t s;
        recipe(proj.piece, &s);
        pack_slot(&s, home_rec);
        home_of = key;
    }
    return home_rec;
}
static int far_bits(uint32_t x)              /* changed steps: an eighth of a change each, a lane at most one */
{
    int n = 0;
    for (; x; x &= x - 1u)
        n++;
    return n >= 8 ? FAR_ONE : n * FAR_ONE / 8;
}
static int far_line(const uint8_t *a, const uint8_t *b, int n)   /* a stored line: the same, or one change (none stored: nothing to keep) */
{
    int k, any = 0;
    for (k = 0; k < n; k++)
        any |= b[k];
    return any && memcmp(a, b, (unsigned)n) ? FAR_ONE : 0;
}
int project_far(const slot_t *now, int moved)
{
    uint8_t rec[IMG_REC];
    const uint8_t *h = home(), *hr = recs + RECS_HDR + (uint32_t)proj.piece * RECS_REC;
    const int keep_recs = saved >> proj.piece & 1u;
    static const uint8_t no_tail[EN_CM_TAIL];
    int far = moved ? FAR_ONE : 0, p, l, mods;
    pack_slot(now, rec);
    far += rd16(rec) != rd16(h) ? FAR_ONE : 0;
    for (p = 0; p < EN_NPAT * EN_NLANE; p++)
        far += far_bits(rd16(rec + 2 + 2 * p) ^ rd16(h + 2 + 2 * p));
    for (p = 0; p < P_NPARAMS; p++) {
        const en_param_t *pi = en_param_info(p);
        const int d = rec[REC_PAR + p] > h[REC_PAR + p] ? rec[REC_PAR + p] - h[REC_PAR + p] : h[REC_PAR + p] - rec[REC_PAR + p];
        const int span = pi->hi > pi->lo ? pi->hi - pi->lo : 1, part = 4 * FAR_ONE * d / span;
        if (!d || en_par_sticky(p) || (p == P_PATTERN && now->par[P_DD_CHANGE]))
            continue;
        far += part > FAR_ONE ? FAR_ONE : part < 1 ? 1 : part;
    }
    for (l = 0; l < EN_NLANE; l++) {
        for (p = 0, mods = 0; p < 16; p++)
            mods |= (rec[REC_MOD + l * 16 + p] != h[REC_MOD + l * 16 + p]) << p;
        far += far_bits((uint32_t)mods);
    }
    if (now->par[P_AC_LOCK])
        far += far_line(rec + REC_ACL, h + REC_ACL, 18);
    if (now->par[P_CM_LOCK]) {
        uint8_t a[12], b[12];
        memcpy(a, rec + REC_CML1, 6), memcpy(a + 6, rec + REC_CML2, 6);
        memcpy(b, h + REC_CML1, 6), memcpy(b + 6, h + REC_CML2, 6);
        far += far_line(a, b, 12);
        far += far_line(now->cmt, keep_recs ? hr + 1 : no_tail, EN_CM_TAIL);
    }
    if (now->recd & RECD_CHORDS)
        far += far_line(rec + REC_CHL, h + REC_CHL, 4);
    if (now->recd & RECD_BASS) {
        static const uint8_t no_line[BLL_LEN];
        far += far_line(now->bll, keep_recs ? recs + RECS_XTRA + (uint32_t)proj.piece * RECS_XLEN : no_line, BLL_LEN);
    }
    far += now->recd != (keep_recs ? hr[0] : 0) ? FAR_ONE : 0;
    far += now->bft != (keep_recs ? hr[RECS_FT] : EN_BF_SOUND) ? FAR_ONE : 0;
    {   /* the sub motion's flattening, counted as a setting is: a quarter of its range is a whole change */
        const int was = keep_recs ? recs[RECS_SUB + proj.piece] : 0, d = now->sub_flat > was ? now->sub_flat - was : was - now->sub_flat;
        const int part = 4 * FAR_ONE * d / 100;
        far += !d ? 0 : part > FAR_ONE ? FAR_ONE : part < 1 ? 1 : part;
    }
    return !far ? 0 : 1 + (far >= FAR_ONE) + (far >= 3 * FAR_ONE) + (far >= 6 * FAR_ONE) + (far >= 10 * FAR_ONE);
}

void project_globals(void)
{
    glob_sync();
    pending_glob = 1;
}

int project_saved(int i) { return (unsigned)i < NPIECES && (saved >> i & 1u); }
int project_pending(void) { return pending || pending_glob; }
int project_pending_globals(void) { return pending_glob; }

int project_flush(void)
{
    if (!pending && !pending_glob)
        return 0;
    if (pending && locked)
        pending = 0;                            /* (never over a later firmware's saves) */
    if (pending) {
        image_header(proj.genre);
        if (plat_store_save(bank_obj(proj.genre), image, IMG_LEN) != 0)
            return -1;
        recs_header(proj.genre);
        if (plat_store_save(recs_obj(proj.genre), recs, RECS_LEN) != 0)
            return -1;
        pending = 0;
    }
    return project_flush_globals();
}

/* the player's three alone, into flash as they are (a piece saved but not yet written stays waiting):
 * the music plays from power-on, so these are written without waiting for it to stop */
int project_flush_globals(void)
{
    if (!pending_glob)
        return 0;
    glob.magic = GLOB_MAGIC;
    if (plat_store_save(OBJ_GLOB, &glob, sizeof glob) != 0)
        return -1;
    pending_glob = 0;
    return 0;
}
