/* SPDX-License-Identifier: GPL-3.0-only */
/* What is stored: the store written (store_now, store_tick), the effects' and performing settings, the player's voices,
 * autosave, a piece stored or set back to its factory settings, a restore from a backup. Part of the unity build: ui.c includes it. */
/* THE SETTINGS' MEMORY: the effects' settings (the FX edit pages), the performing settings (scenes, the DJ, the key change, the saver, the lights,
 * JAM) and the visualizer chosen are kept in flash (OBJ_SET) a moment after you stop changing them, and come back at power-on. A genre sets its own
 * tape, vinyl and pump settings when you switch to it (genre_fx): those are kept as they were saved while you are in another genre, so what you
 * set in DARKTECH is what comes back. AUTO-DJ on or off, the KEYS page and the arp are kept too. Not stored: what is latched on, the FX knobs,
 * the mood, the MIX fader. */
#define SET_MAGIC 0x31544553u                    /* "SET1" */
#define SET_NKEYS 13
static const uint8_t SET_KEYS[SET_NKEYS][2] = {  /* the KEYS page and the arp, as set_t.keys keeps them: the uiv slot, and how many values it takes (0: any) */
    {26, 2}, {28, 18}, {29, 8}, {30, 4}, {31, 6}, {32, 5}, {33, 4}, {34, 4}, {35, 3}, {44, 0}, {45, 5}, {46, 4}, {47, 4}};
typedef struct {
    uint32_t magic;
    uint16_t nfxs, nui;
    uint8_t fxs[EN_NFXS];
    uint8_t uiv[12];                             /* uiv(0 .. 10), and the CHANGE page; 3 and 10 are unused */
    uint8_t gx_preset, gx_tgt, pm_tgt, flags;    /* flags: bit 4 the CHANGE page in uiv[11], bit 5 Advanced (bit 6 unused) */
    uint16_t gx_pat, usb;                        /* usb: bit 0 the USB audio's level (0 the knob's, 1 fixed), bit 1 the DX set, bits 3 .. 11 the SET page, 12 and 13 Sync (bit 2 unused) */
    uint8_t dj_on;                               /* AUTO-DJ on: restored quietly, it starts with PLAY */
    uint8_t keys[SET_NKEYS];                     /* the KEYS page and the arp (SET_KEYS) */
} set_t;
static void set_keys_read(uint8_t *keys)        /* the KEYS page and the arp as they are now */
{
    int i;
    for (i = 0; i < SET_NKEYS; i++)
        keys[i] = *uiv(SET_KEYS[i][0]);
}
#define SET_TAIL (1 + SET_NKEYS)                 /* the bytes after usb: a record without them is older, and keeps the defaults for them */
static uint32_t set_tail_at(uint32_t nfxs)       /* where dj_on is in a record with nfxs effect settings */
{
    const uint32_t q = 8u + nfxs + 12u + 4u;
    return (q + (q & 1u)) + 4u;
}
static int set_head_ok(const uint8_t *b, uint32_t len)   /* a SET1 record, this one or an older one settings_load reads */
{
    uint32_t nfxs;
    if (len < 8u || len > sizeof(set_t) || rd32(b) != SET_MAGIC || (b[6] | b[7] << 8) != 12)
        return 0;
    nfxs = (uint32_t)(b[4] | b[5] << 8);
    return nfxs <= EN_NFXS && len >= set_tail_at(nfxs);
}
_Static_assert(__builtin_offsetof(set_t, dj_on) == 8 + EN_NFXS + 12 + 4 + ((8 + EN_NFXS + 12 + 4) & 1) + 4, "set_tail_at finds dj_on where set_t keeps it");
typedef char set_fits[sizeof(set_t) <= PLAT_STORE_MAX ? 1 : -1];
static set_t set_disk;                           /* as it was last read or written */
static int set_have;
/* the player's DX7 voices: the engine's slots, 128 bytes each (en_user_get), in flash (OBJ_VOICES) */
#define VOX_MAGIC 0x31584F56u                    /* "VOX1" */
typedef struct { uint32_t magic, n; uint8_t v[EN_NUSER][128]; } vox_t;
typedef char vox_fits[sizeof(vox_t) <= PLAT_STORE_MAX ? 1 : -1];
static void voices_save(void)
{
    vox_t x;
    int i, n = en_user_count();
    memset(&x, 0, sizeof x);
    x.magic = VOX_MAGIC;
    x.n = (uint32_t)n;
    for (i = 0; i < n; i++)
        memcpy(x.v[i], en_user_get(i), 128);
    plat_store_save(OBJ_VOICES, &x, sizeof x);
}
static void voices_load(void)
{
    static vox_t x;
    uint32_t i;
    if (plat_store_load(OBJ_VOICES, &x, sizeof x) != (int)sizeof x || x.magic != VOX_MAGIC || x.n > EN_NUSER)
        return;
    for (i = 0; i < x.n; i++)
        en_user_voice((int)i, x.v[i]);
}
int ui_restore_valid(uint32_t obj, const uint8_t *b, uint32_t len)
{
    if (obj >= OBJ_RECS && obj < OBJ_RECS + EN_NGENRE)   /* a style's recordings */
        return recs_ours(b, (int)len, (int)(obj - OBJ_RECS)) && recs_form(b, (int)len);
    if (obj >= OBJ_BANK && obj < OBJ_BANK + EN_NGENRE)   /* a style's bank */
        return bank_ours(b, (int)len, (int)(obj - OBJ_BANK)) && bank_form(b, (int)len);
    if (obj == OBJ_GLOB)                         /* (either version: glob_load reads both) */
        return (len == GLOB_V1_LEN || (len == sizeof(glob_t) && rd16(b + GLOB_V1_LEN) == GLOB_VER)) && rd32(b) == GLOB_MAGIC;
    if (obj == OBJ_VOICES)
        return len == sizeof(vox_t) && rd32(b) == VOX_MAGIC && rd32(b + 4) <= EN_NUSER;
    if (obj == OBJ_SET)
        return set_head_ok(b, len);
    return 0;                                    /* (not the panel's calibration: it is this unit's own) */
}
void ui_trk_set(int mute, int solo)              /* the tracks' mutes and solos (EN_TR_* bits) as the player's own, so they hold when CHANGE sends the tracks */
{
    ui.trk_m = (uint8_t)mute;
    ui.trk_s = (uint8_t)solo;
    trk_send();
}
void ui_param_set(int p, int v)               /* the editor (main_fm1.c px_service): a parameter as its knob sets it */
{
    if ((unsigned)p < (unsigned)P_NPARAMS) {
        knob_set(p, v);
        ui.act_t = plat_ms();
    }
}
int ui_param_get(int p) { return (unsigned)p < (unsigned)P_NPARAMS ? proj.par[p] : 0; }
void ui_voices_changed(int n, int kind)
{
    char t[16] = "";
    if (n < 0) {
        say("DX7 VOICES", n == -1 ? "BAD CHECKSUM" : "NOT TAKEN");
        return;
    }
    ui.vox_dirty = 1;
    if (kind == 4 || (kind == 3 && n == 0)) {
        say("DX7 VOICES", "CLEARED");
        return;
    }
    itoa_u((uint32_t)n, t);
    {
        int j = 0;
        const char *s = kind == 1 ? " LOADED" : kind == 2 ? " ADDED" : " SET";
        while (t[j])
            j++;
        while (*s && j < 15)
            t[j++] = *s++;
        t[j] = 0;
    }
    say("DX7 VOICES", t);
}
static void settings_save(void)
{
    set_t s;
    int i;
    memset(&s, 0, sizeof s);
    s.magic = SET_MAGIC;
    s.nfxs = EN_NFXS;
    s.nui = 12;
    for (i = 0; i < EN_NFXS; i++)
        s.fxs[i] = ui.fxs[i];
    if (proj.genre && set_have)                  /* in another genre: its own tape / vinyl / pump settings are not the player's */
        for (i = 0; i < 12; i++)
            s.fxs[GENRE_FXS[i]] = set_disk.fxs[GENRE_FXS[i]];
    for (i = 0; i < 11; i++)
        s.uiv[i] = *uiv(i);
    s.gx_preset = ui.gx_preset;
    s.gx_tgt = ui.gx_tgt;
    s.pm_tgt = ui.pm_tgt;
    s.gx_pat = ui.gx_pat;
    s.usb = (uint16_t)(ui.usb_fixed | (!ui.fm_dy) << 1 |   /* (bit 1: the DX set chosen; DY is the default, so older settings read as DY) */ (ui.dj_rounds % 3u ? ui.dj_rounds % 3u + 1u : 0u) << 3 |   /* (Pieces: 0 SHORT, 2 MID, 3 LONG, as settings_load reads it) */ (ui.dj_ramp & 7) << 6 | (ui.intro & 7) << 9 | (ui.sync & 3) << 12);
    s.flags = (uint8_t)(0x10u | (ui.adv & 1u) << 5);   /* (bit 4: the CHANGE page in uiv[11]; older records keep its defaults) */
    s.uiv[11] = (uint8_t)((ui.ch_snd & 1) | (ui.ch_drum & 3) << 1 | (ui.ch_parts & 1) << 3 | (ui.ch_fx & 1) << 4 | (~ui.ch_snd >> 1 & 1) << 5 | (ui.ch_fx >> 1 & 1) << 6);   /* (bit 5: CHANGE's knobs off, so an older record has them on) */
    s.dj_on = ui.dj_on;
    set_keys_read(s.keys);
    if (plat_store_save(OBJ_SET, &s, sizeof s) == 0) {
        set_disk = s;
        set_have = 1;
    }
}
static void settings_load(void)
{
    set_t s;
    uint8_t raw[sizeof(set_t)];
    int p, c, n = plat_store_load(OBJ_SET, raw, sizeof raw);
    if (n < 0 || !set_head_ok(raw, (uint32_t)n))
        return;
    {   /* the fields by their places: an older record has fewer effect settings, or ends at usb; what it lacks is at its default */
        const int old = raw[4] | raw[5] << 8;
        int q = 8, i;
        memset(&s, 0, sizeof s);
        s.magic = SET_MAGIC;
        s.nfxs = EN_NFXS;
        s.nui = 12;
        for (i = 0; i < EN_NFXS; i++)
            s.fxs[i] = (uint8_t)EN_FXS_DEF[i];
        for (i = 0; i < old; i++)
            s.fxs[i] = raw[q++];
        memcpy(s.uiv, raw + q, 12);
        q += 12;
        s.gx_preset = raw[q++];
        s.gx_tgt = raw[q++];
        s.pm_tgt = raw[q++];
        s.flags = raw[q++];
        if (q & 1)
            q++;
        s.gx_pat = (uint16_t)(raw[q] | raw[q + 1] << 8);
        s.usb = (uint16_t)(raw[q + 2] | raw[q + 3] << 8);
        q += 4;
        if (q + SET_TAIL <= n) {
            s.dj_on = raw[q] & 1u;
            memcpy(s.keys, raw + q + 1, SET_NKEYS);
        } else {
            s.dj_on = ui.dj_on;
            set_keys_read(s.keys);
        }
    }
    set_disk = s;
    set_have = 1;
    for (p = 0; p < NFXP; p++)
        for (c = 0; c < 4; c++) {
            const int k = K_FXP + 4 * p + c, kind = FXP[p].c[c].kind;
            if (kind == KN_NONE || kind == KN_PRESET || kind == KN_PAR)   /* (KN_PAR: the project's, not a setting) */
                continue;
            if (FXP[p].bit == 63) {              /* the UI's own (not the genre: 11) */
                if (FXP[p].c[c].idx < 11)
                    fxp_set(k, s.uiv[FXP[p].c[c].idx]);
                else if (FXP[p].c[c].idx == 12)
                    fxp_set(k, s.usb & 1);
                else if (FXP[p].c[c].idx == 13)
                    fxp_set(k, !(s.usb >> 1 & 1));
                else if (FXP[p].c[c].idx >= 15 && FXP[p].c[c].idx <= 17)
                    fxp_set(k, s.usb >> (3 + 3 * (FXP[p].c[c].idx - 15)) & 7);
            } else if (kind == KN_TGT) {
                fxp_set(k, s.gx_tgt);
            } else if (kind == KN_PTGT) {
                fxp_set(k, s.pm_tgt);
            } else {
                fxp_set(k, s.fxs[FXP[p].c[c].idx]);
            }
        }
    if (s.gx_preset < NGXP) {                    /* the gate's pattern, after its length (which says "the keys' own") */
        ui.gx_preset = s.gx_preset;
        ui.gx_pat = s.gx_pat;
        en_gate_pat(ui.gx_pat);
    }
    ui.jam_mode = 0, ui.jam_oct = 2;             /* (no page sets these: the keys play the scale at home) */
    ui.dj_len = (uint8_t)(s.uiv[1] % 5u);        /* (PERFORM's LENGTH and SHAPE, the rounds Pieces carries: on no settings page) */
    ui.dj_shape = (uint8_t)(s.uiv[2] > 100 ? 50 : s.uiv[2]);
    {   /* Pieces' length, kept as 0 SHORT, 2 MID, 3 LONG (an older record's 1 2 4 8 rounds read as SHORT SHORT MID LONG) */
        const unsigned r = s.usb >> 3 & 3u;
        ui.dj_rounds = (uint8_t)(r < 2u ? 0u : r - 1u);
    }
    if (ui.dj_piece)
        ui.dj_piece = (uint8_t)(ui.dj_rounds + 1);
    dj_roll_rounds();
    ui.adv = (s.flags >> 5) & 1u;
    ui.sync = s.usb >> 12 & 3u;
    en_sync(ui.sync);
    ui.dj_on = s.dj_on;                          /* (only the flag: dj_switch's message and fresh count are for a press, and the DJ waits for PLAY) */
    for (c = 0; c < SET_NKEYS; c++)
        if (!SET_KEYS[c][1] || s.keys[c] < SET_KEYS[c][1])
            *uiv(SET_KEYS[c][0]) = s.keys[c];
    arp_push();
    if (s.flags & 0x10u) {                         /* the CHANGE page */
        ui.ch_snd = (uint8_t)((s.uiv[11] & 1u) | (~s.uiv[11] >> 4 & 2u)), ui.ch_drum = (uint8_t)((s.uiv[11] >> 1 & 3u) % 3u);
        ui.ch_parts = s.uiv[11] >> 3 & 1u, ui.ch_fx = (uint8_t)((s.uiv[11] >> 4 & 1u) | (s.uiv[11] >> 6 & 1u) << 1);
    }
    ui.set_dirty = 0;
}

/* what's left waiting for flash (a store is written at once, store_now): stopped, all of it after a
 * quiet moment; playing, the player's three (theme, Tune, MIDI out), with a moment's gap */
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (ui.vox_dirty && !en_playing && !ui.btn && !ui.keys && !ui.store_wait && now - ui.act_t >= GLOB_QUIET) {   /* (written once stopped: a write while playing is a dip) */
        ui.vox_dirty = 0;
        quiet_write(3);                          /* the player's DX7 voices: kept */
        return;
    }
    if (ui.set_dirty && !en_playing && !ui.btn && !ui.keys && !ui.store_wait && now - ui.act_t >= GLOB_QUIET) {   /* (written once stopped: a write while playing is a dip) */
        ui.set_dirty = 0;
        quiet_write(1);                          /* the effects' and performing settings: a moment after the last change */
        return;
    }
    if (!project_pending() || ui.btn || ui.keys || ui.store_wait)
        return;
    if (!en_playing && now - ui.act_t >= KIT_QUIET)
        project_flush();                         /* stopped: all of it */
    else if (project_pending_globals() && now - ui.act_t >= (en_playing ? 2 * GLOB_QUIET : GLOB_QUIET))
        quiet_write(2);                          /* playing: the theme, Tune, MIDI out (faded) */
}


/* into flash now. Writing it stops the chip a moment (it runs from the same flash), so while the music
 * plays it fades out (en_hush), holds still while the store is written, and fades back in where it was:
 * a short pause, not a cut. Stopped: at once. */
static void store_now(const char *done)
{
    int i;
    if (ui.store_wait && ui.store_kind == 4) {   /* a restore is waiting for its fade: a store here would take its place and wedge it */
        say("RESTORING", "ONE MOMENT");
        return;
    }
    for (i = 0; done[i] && i < (int)sizeof ui.store_msg - 1; i++)
        ui.store_msg[i] = done[i];
    ui.store_msg[i] = 0;
    ui.store_kind = 0;
    if (en_playing && !plat_store_seamless()) {
        en_hush(1);
        ui.store_wait = 1;
        ui.store_t = plat_ms();
        say("STORING", 0);
    } else {
        say(ui.store_msg, project_flush() == 0 ? 0 : "NOT WRITTEN");
    }
}

static void quiet_write(int kind)
{
    if (!en_playing || plat_store_seamless()) {  /* (seamless: the audio goes on through the write, nothing to fade) */
        if (kind == 1)
            settings_save();
        else if (kind == 3)
            voices_save();
        else
            project_flush_globals();
        return;
    }
    ui.store_msg[0] = 0;
    ui.store_kind = (uint8_t)kind;
    en_hush(1);
    ui.store_wait = 1;
    ui.store_t = plat_ms();
}

static void store_tick(int force)               /* the music faded out (or long enough): write, then back in */
{
    static uint32_t hushed_at;
    if (!ui.store_wait) {
        hushed_at = 0;
        return;
    }
    if (!force) {
        if (!en_hushed && plat_ms() - ui.store_t < 150u)
            return;
        if (en_hushed) {                         /* faded right out in the render: the audio already queued still plays out (about two halves), and a write
                                                  * stops the chip for ~20 ms: wait it out, or the last of the fade loops through the write as a click */
            if (!hushed_at)
                hushed_at = plat_ms();
            if (plat_ms() - hushed_at < 35u)
                return;
        }
    }
    hushed_at = 0;
    ui.store_wait = 0;
    if (ui.store_kind == 1) {
        settings_save();
    } else if (ui.store_kind == 3) {
        voices_save();
    } else if (ui.store_kind == 2) {
        project_flush_globals();
    } else if (ui.store_kind == 4) {
        rs_state = plat_store_restore(rs_obj, rs_buf, rs_len) == 0 ? 2 : 3;
    } else {
        const int r = project_flush();
        if (ui.store_msg[0])
            say(ui.store_msg, r == 0 ? 0 : "NOT WRITTEN");
    }
    ui.store_kind = 0;
    en_hush(0);
}

/* RESTORE (backup_proto.h, main_fm1.c): an object from a backup, checked as the loaders check it, then written (the music fades out for it as for any store).
 * Afterwards nothing else is written until the unit restarts: what is in RAM is the old state. */
void ui_restore_start(uint32_t obj, const uint8_t *b, uint32_t len)
{
    if (ui.store_wait)
        store_tick(1);
    rs_obj = obj, rs_buf = b, rs_len = len;
    rs_state = 1;
    ui.store_kind = 4;
    if (en_playing && !plat_store_seamless()) {
        en_hush(1);
        ui.store_wait = 1;
        ui.store_t = plat_ms();
        say("RESTORING", 0);
    } else {
        rs_state = plat_store_restore(rs_obj, rs_buf, rs_len) == 0 ? 2 : 3;
        ui.store_kind = 0;
        say("RESTORING", rs_state == 2 ? "DONE" : "NOT WRITTEN");
    }
}

int ui_restore_state(void) { return rs_state; }

/* an update session is coming (the music already stopped): what waits for flash is written now and a store's fade is undone, since
 * ui_init afterwards starts from nothing (left alone, a store caught mid-fade keeps the output hushed and unsaved voices are lost) */
void ui_flush(void)
{
    if (ui.store_wait) {
        store_tick(1);
    }
    if (ui.vox_dirty) {
        ui.vox_dirty = 0;
        voices_save();
    }
    if (ui.set_dirty) {
        ui.set_dirty = 0;
        settings_save();
    }
    if (project_pending())
        project_flush();
    en_hush(0);
}

static int saves_locked(void)                    /* the style's saves are a later firmware's: say so, store nothing over them */
{
    if (!project_locked())
        return 0;
    say("SAVES LOCKED", "BACK UP FIRST");   /* (a later firmware's: the installer page backs them up) */
    return 1;
}

static void piece_store(void)                   /* Global, SAVE: the piece as it is heard, stored (store_val): FLIP's and CHANGE's moves become its own */
{
    char t[12] = "STORED ";
    const int pat_heard = proj.par[P_PATTERN];
    const uint16_t holds = ui.ch_seqm;
    int16_t held[NWQ];
    int p, s;
    if (saves_locked())
        return;
    for (s = 0; s < NWQ; s++)
        held[s] = (int16_t)wander_val(W_SEQ[s], proj.par[W_SEQ[s]]);
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = (int16_t)store_val(p);     /* (a knob inside its range: SAVE after SAVE never walks it out of the style) */
    ui.mood = 50;                                /* (the mood is in the piece now: the same sound, and the same after a reboot) */
    ui.dj_walk = 0;                              /* (and the key heard) */
    if (W_LIVE)
        wander_state_clear(1 | 2 | 4);
    if (holds) {                                 /* CHANGE's holds play on, and the next turn brings back the values stored */
        for (s = 0; s < NWQ; s++)
            if (holds >> s & 1u) {
                ui.w_seq[s] = (int16_t)(held[s] == proj.par[W_SEQ[s]] ? -1 : held[s]);
                ui.ch_seqv[s] = -1;
            }
        ui.ch_seqm = holds;
        ui.w_dice = 1;
    }
    ui.own_ok = 0;                               /* (the drums as they are become its own) */
    ui.lines_moved = 0;                          /* (and FLIP's and CHANGE's lines) */
    ui.rolled = 0;                               /* (the refills and rolls too: stored as they play) */
    if (!(proj.recd & RECD_CHORDS))
        en_chords_pack(proj.chl);                /* the chords heard: the piece starts from them (looping or walking on, as it was) */
    dv_swap();                                   /* (stored without CHANGE's rolls: they are this part's, and play on) */
    project_piece_save();
    dv_swap();
    if (ui.pat_rev)
        proj.par[P_PATTERN] = (int16_t)pat_heard;   /* (a held pattern plays on until its key is let go) */
    wander_send(P_BASS);                         /* (the store moved the level to the bass sound heard: it is home now) */
    en_bass_home();
    caps(t + 7, now_name(), 4);
    store_now(t);
}

static void piece_factory(void)                 /* Global, SAVE held: back to the factory settings */
{
    char t[12] = "FACTORY ";
    if (saves_locked())
        return;
    roll_restore();
    project_piece_factory();
    ui.lines_moved = 0;                          /* (it regrows from its recipe: the lines are its own) */
    project_apply();
    mood_apply();
    piece_press(EN_SD_REGROW, 0);                /* the regrow: a climb, a new pressing */
    en_regrow();
    caps(t + 8, now_name(), 4);
    store_now(t);
}
