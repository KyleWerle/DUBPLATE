/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* ------------------------------------------------------------ parameters --- */
static int pulse;
static float ck_per;                            /* the outside clock's tick, samples (core/sync.inc) */
static uint8_t ck_mode;                         /* Sync (EN_SYNC_*) */
static uint8_t cue;                             /* waiting for the outside clock to reach the grid's place: 1 from the top, 2 going on */
static float ck_bpm(void) { return fm_clampf(EN_SR * 2.5f / ck_per, (float)PARAMS[P_TEMPO].lo, (float)PARAMS[P_TEMPO].hi); }

static void tempo_set(void)
{
    tempo = en_ext ? ck_bpm() : (float)par[P_TEMPO];
    step_len = EN_SR * 60.0f / (tempo * 4.0f);
    duck_dec = fm_expf(-4.0f / (step_len * 3.0f));   /* the duck: back up in about three sixteenths (a style's own: DK_DUCK_TABLE) */
}

static void apply(int p, int v)
{
    const en_param_t *pi = &PARAMS[p];
    if (v < pi->lo)
        v = pi->lo;
    if (v > pi->hi)
        v = pi->hi;
    par[p] = (int16_t)v;
    if (p >= P_LANE && p < P_ECHO) {             /* a drum lane's level, tune or decay */
        int l = (p - P_LANE) / 3, k = (p - P_LANE) % 3;
        if (k == 0)
            lane_g[l] = (float)(v * v) * 0.0001f;
        else if (k == 1)
            lane_tune[l] = (float)v * 0.24f;     /* semitones: an octave either way */
        else
            lane_dec[l] = (float)v * 0.01f;
        return;
    }
    switch (p) {
    case P_PAD: pad_vol = (float)(v * v) * 0.0001f; break;
    case P_ACID: acid_vol = (float)(v * v) * 0.0001f; break;
    case P_CM_LVL: cm_vol = (float)(v * v) * 0.0001f; break;
    case P_BASS: bass_vol = (float)(v * v) * 0.0001f; break;
    case P_PULSE: pulse_vol = (float)(v * v) * 0.0001f; break;
    case P_NOISE: noise_vol = (float)(v * v) * 0.0001f; break;
    case P_DETUNE: detune = 0.00144f * fm_exp2f((float)v * 0.0332f); break;   /* 2.5 .. 25 cents */
    case P_CM_LOCK: if (v) cm_sync = 1; break;  /* frozen: the line starts with the bar */
    case P_NZ_COLOR: nz_color = v; break;
    case P_NZ_PUMP: nz_pump = (float)v * 0.01f; break;
    case P_BASSOCT:
        if (nsteps)
            bass_to(bass.midi_note % 12);
        break;
    case P_OCT: case P_PAD_OCT:                  /* the pad's voices cross over as for a new key */
        if (nsteps) {
            int i;
            for (i = 0; i < EN_NPAD; i++)       /* a voice's next note: from its register's middle */
                pad[i].target = (float)(55 + 12 * (par[P_PAD_OCT] + par[P_OCT]));
            pad_retarget();
            pad_handoff();
            if (p == P_OCT)
                bass_to(bass.midi_note % 12);
        }
        break;
    case P_AC_RESP: case P_AC_EVERY: case P_STYLE:   /* the answer's count starts again at the next bar and the next loop (so it stays in step with them when the settings change mid-way) */
        ac_resync_bar = ac_resync_loop = 1;
        break;
    case P_CHAIN:                                /* the chain starts over at the next bar */
        chain_i = 0;
        break;
    case P_BLANK:                                /* the composer off or on: every track in its place from the next bar */
        ar_snap = 1;
        break;
    case P_CM_LOOP:                              /* a new length (or a new piece): the loop is forgotten, the next notes are heard afresh */
        if (par[P_CM_LOCK]) {                   /* a frozen pluck line is the piece's own: kept, from the bar */
            cm_sync = 1;
        } else {
            int q;
            for (q = 0; q < EN_CM_SLOTS; q++)
                cm_f[q] = 0;
            cm_k = 0;
            mo_valid = mo_on = mo_rec = 0;      /* (and the motif: a new piece, a new idea) */
        }
        cm_publish();
        break;
    case P_BL_MODE:                              /* back to the drone: the root again; a line starts from silence */
        bl_up = sb_up = 0;
        bl_env = sb_env = 0.0f;
        bl_gate = 0.0f;
        if (nsteps)
            bass_to(chord_pcs[0]);
        break;
    case P_DR_RES: reso_k = 1.5f - 0.0138f * (float)v; break;   /* none .. near singing (k 1.5 .. 0.12) */
    case P_AC_LEN:
        if (ac_pos >= v)
            ac_pos = 0;
        en_acid_len = (uint8_t)v;
        break;
    case P_AC_DENS: case P_AC_RANGE:             /* heard at once: the line made again (1.0.4: not a kept one: Wander, the mood or a knob never wipes the line you made) */
        if (nsteps && !par[P_AC_LOCK])
            ac_regrow();
        break;
    case P_DRIVE: drive_k = 1.0f + 0.04f * (float)v; break;
    case P_SWING: swing = (float)v * 0.005f; break;   /* the off sixteenths up to half a step late */
    case P_PATTERN:                              /* waits for the bar (now, while stopped) */
        pat_next = v;
        if (!en_playing)
            pat_now = v;
        drum_publish();
        break;
    case P_DRIFT:
        if (hr_bars()) {                         /* a harmonic rhythm: a shorter chord takes effect now, a longer one from the next chord */
            const int hb = hr_bars();
            if (hr_left >= hb)
                hr_left = hb - 1;
        } else if (drift_total > 0.0f) {         /* keep the progress, at the new pace */
            float frac = drift_left / drift_total;
            drift_total = drift_secs(v) * EN_SR;
            drift_left = frac * drift_total;
        }
        break;
    case P_ECHO: echo_send = (float)(v * v) * 0.0001f; break;
    case P_ETIME: echo_time(); break;
    case P_REVERB: rev_send = (float)(v * v) * 0.0001f; break;
    case P_SIZE:
        pl_decay_t = 0.6f + 0.375f * (float)v * 0.01f;     /* to 0.975: a long hall */
        echo_fb = 0.5f + 0.32f * (float)v * 0.01f;
        break;
    case P_BRIGHT: bright = (float)v; break;
    case P_EVOLVE: evolve = (float)v * 0.01f; break;
    case P_PADTONE:                              /* the voices cross over as they did for a new key */
        if (stabs_were && !pad_stabs()) {        /* out of the stabs: the breaths start over, overlapping */
            int k;
            for (k = 0; k < EN_NPAD; k++) {
                pad[k].t = START_T[k];
                pad_breathe(&pad[k], k);
            }
        }
        stabs_were = (uint8_t)pad_stabs();
        pad_handoff();
        break;
    case P_MOTION: motion = (float)v * 0.01f; break;
    case P_KIT_KICK:                            /* the kit: at each drum's next hit */
        KK = &KITS[(unsigned)v < EN_NKIT ? v : 0];
        kp_stale = 1;
        break;
    case P_KIT_SNARE: KS = &KITS[(unsigned)v < EN_NKIT ? v : 0]; break;
    case P_KIT_PERC: KP = &KITS[(unsigned)v < EN_NKIT ? v : 0]; break;
    case P_KIT_HAT: KH = &KITS[(unsigned)v < EN_NKIT ? v : 0]; break;
    case P_TUNE: tunefac = fm_exp2f((float)v * (1.0f / 1200.0f)); break;
    case P_TEMPO:
        tempo_set();
        echo_time();
        break;
    case P_MODE: mt_set(); break;               /* (its notes come with the pool, C_POOL) */
    case P_ROOT: case P_CHORD: case P_VOICING:   /* the chord again: each voice moves at its next breath */
        kp_stale |= p == P_ROOT;                /* (the root seeds the kick's shape) */
        if (p == P_ROOT)
            mt_set();                           /* (a microtonal scale's tuning moves with the root) */
        if (nsteps) {
            pad_retarget();
            pad_handoff();
            bass_to(chord_pcs[0]);
        }
        break;
    case P_MIDI:
        if (!v)
            en_midi_out(0xB0, 123, 0);
        break;
    default: break;
    }
}

static void pool_set(uint32_t p)
{
    pool = (p | 1u) & 0xFFFu;
    scale_set();
    if (deg >= nsteps)
        deg = 0;
    dom_apply();
    pad_retarget();
    pad_handoff();
    bass_to(chord_pcs[0]);
}

static void regrow(void)                        /* a new piece: a fresh acid line, the home chord, an empty progression loop */
{
    if (seed_root) {                            /* with a root, a piece starts as at power-on whatever played before it: the chords'
                                                 * story from its start, the pad's voices led from their first places */
        int i;
        deg_prev = cad_n = 0;
        for (i = 0; i < EN_NPAD; i++)
            pad[i].target = (float)(50 + 7 * i);
    }
    deg = 0;
    dh_n = dh_i = 0;
    if (ch_seed_n) {                            /* a stored set: the loop holds it (the last of it, a shorter loop) and starts on its first chord */
        const int lp = par[P_CH_LOOP], ln = lp ? 2 << ((lp - 1) % 3) : 0, n = ch_seed_n < ln ? ch_seed_n : ln;
        int k;
        for (k = 0; k < n; k++)
            dh[k] = ch_seed[ch_seed_n - n + k];
        dh_n = (uint8_t)n;
        dh_ln = (uint8_t)ln;
        dh_i = (uint8_t)(n > 1 ? 1 : 0);
        if (n && dh[0] < nsteps)
            deg = dh[0];
        else if (!ln && ch_seed[ch_seed_n - 1] < nsteps)
            deg = ch_seed[ch_seed_n - 1];        /* no loop: the walk goes on from the last chord stored */
        ch_seed_n = 0;
    }
    if (par[P_BLANK])
        deg = 0;                                /* the composer off: the home chord */
    if (pr_n) {                                 /* the player's progression: its first bar */
        deg = pr[0] < nsteps ? pr[0] : 0;
        pr_i = 0;
    }
    ch_cnt = ch_ri = 0;
    ch_heard(deg);
    dom_apply();
    pad_retarget();
    pad_handoff();
    bass_to(chord_pcs[0]);
    bass.rest = 0;
    if (!par[P_AC_LOCK] && !ac_kept)            /* a frozen or a stored line is the piece's own (project_apply loaded it) */
        ac_regrow();
    else
        ac_publish();
    ac_kept = 0;
    ac_pos = 0;
    sec = SEC_GROOVE;
    part = en_part = EN_PART_A;
    half_left = 0;
    sec_req = 0;
    drum_publish();
    drift_reset();
    change_pending = 0;
}

static void flip_seq(int what)                  /* FLIP's sequence moves (EN_FS_*), on the bar the UI sends them */
{
    if (what == EN_FS_ACID && !par[P_AC_LOCK]) {
        ac_regrow();
    } else if (what == EN_FS_BASS && par[P_BL_MODE] == 6 && BL_BANK[sty(PS_BASS)][0].mask) {
        bl_fig = 0xFF;
        bl_away = 1;
    } else if (what == EN_FS_CHORDS && !pr_n) {   /* a new walk from the chord playing: the loop fills again behind it */
        dh_n = dh_i = 0;
        change_pending = 1;
    } else if (what == EN_FS_PLUCK && !par[P_CM_LOCK]) {
        unsigned k;
        for (k = 0; k < sizeof cm_f; k++)       /* the pluck's loop forgets what it heard: a new line grows */
            cm_f[k] = 0;
    }
}

static void notes_off(void)
{
    int i;
    cm_midi_flush();
    for (i = 0; i < 4; i++)
        en_midi_out(0xB0 | (uint32_t)i, 123, 0);
    en_midi_out(0xB9, 123, 0);
}

/* A NOTE FROM THE KEYS takes its step's accent, as the composer's own notes do (the keys have no velocity): a drum hit the step's level,
 * a lead note the line's accent, a pluck note the loop's level, a bass note the role the bar's place gives. Its step is the one nearest
 * the key (the one coming, in the playing one's second half), as a take writes it. Stopped, there is no step: the note plays plain. */
#ifdef EN_HOST
int en_key_lvl[EN_V_DRUM + 1], en_key_st[EN_V_DRUM + 1];
#endif
static uint32_t key_rng;                        /* the drums' looseness for the keys (off frand) */
static float key_six(void) { return (float)en_drum_pos + (float)step_t / step_len; }   /* sixteenths into the bar, now */
static int key_step(void) { return (int)(key_six() + 0.5f); }                       /* the nearest sixteenth (16: the next bar's first) */
static float key_drum_vel(int d)                /* the composer's hit on that step: its place, its level and Accents, Humanize's looseness */
{
    const int st = key_step() & 15;
    float vel;
    if (!en_playing)
        return 0.9f;
    vel = dr_marked(d == L_KICK ? kick_place_vel(st) : 0.9f, en_mod[d][st]);
    if (par[P_HUMAN])
        vel *= 1.0f - 0.002f * (float)par[P_HUMAN] * (float)(mix32(++key_rng) >> 8) * (1.0f / 16777216.0f);
    if (d == L_HAT || d == L_OHAT)
        vel *= fm_clampf(1.0f + 0.4f * arcm, 0.6f, 1.1f);
    return vel;
}
static int cm_key_slot(int *st)                 /* the pluck loop's slot nearest now, and its place in the bar */
{
    const int ri = par[P_CM_RATE] < 0 ? 0 : par[P_CM_RATE] > 4 ? 4 : par[P_CM_RATE], r = CM_RATE_ST[ri];
    const int len = 4 << (par[P_CM_LOOP] < 0 ? 0 : par[P_CM_LOOP] > 4 ? 4 : par[P_CM_LOOP]);
    const float pos = key_six();
    const int g0 = r == 3 ? (pos >= 12.0f ? 12 : (int)pos / 3 * 3) : (int)pos / r * r, g1 = r == 3 && g0 == 12 ? 16 : g0 + r;   /* (the dotted eighth: 0 3 6 9 12) */
    const int next = pos - (float)g0 > (float)g1 - pos;
    *st = (next ? g1 : g0) & 15;
    return (int)((cm_k - (next ? 0u : 1u)) % (uint32_t)len);   /* (cm_k: the slot to come) */
}
#ifdef EN_HOST
float en_cm_vel(int slot) { slot %= EN_CM_SLOTS; return cm_f[slot] && cm_g[slot] ? (float)cm_vl[slot] * (1.0f / 255.0f) : 0.0f; }
#endif
static float cm_key_vel(int slot)               /* a key's pluck note into slot: the loop's level there if it sounds, else the style's for the place nearest now */
{
    const dk_pdyn_t *D = &CM_DYN[sty(PS_PLUCK)];
    int st;
    if (!en_playing)
        return 0.95f;
    if (cm_f[slot] && cm_g[slot])
        return (float)cm_vl[slot] * (1.0f / 255.0f);
    cm_key_slot(&st);
    return fm_minf(fm_exp2f((float)(st ? cm_place_db(D, st) : D->head) * (1.0f / 6.02f)), 1.0f);
}

/* KEYS PLAYED ON A VOICE'S PAGE (en_note, from the UI): the pad takes up to four at once, each on one of its
 * voices, which breathes again when let go; the drone and the acid take the last key held (the drone
 * two octaves down, the acid one; a second key while one is held slides to it), the drone's root and the
 * acid's line waiting meanwhile. The voice's octaves and the song's move them, as the generative notes. */
static uint8_t held[3][8], nheld[3];
static uint32_t play_seq;
static int fold_note(int n, int lo, int hi)
{
    while (n < lo)
        n += 12;
    while (n > hi)
        n -= 12;
    return n;
}
static void pad_play(int key, int on)
{
    int i, best = -1;
    float bv = 1e9f;
    if (!on) {
        for (i = 0; i < EN_NPAD; i++)
            if (pad[i].play == 1 && pad[i].pnote == key) {
                pad[i].play = 2;
                midi(0x80, pad[i].midi_note, 0);
            }
        return;
    }
    for (i = 0; i < EN_NPAD; i++)               /* a free voice, the quietest; else one ringing out; else the oldest */
        if (pad[i].play == 0 && pad[i].amp < bv)
            bv = pad[i].amp, best = i;
    if (best < 0)
        for (i = 0, bv = 1e9f; i < EN_NPAD; i++)
            if (pad[i].play == 2 && pad[i].pamp < bv)
                bv = pad[i].pamp, best = i;
    if (best < 0)
        for (i = 0, bv = 4e9f; i < EN_NPAD; i++)
            if ((float)pad[i].pord < bv)
                bv = (float)pad[i].pord, best = i;
    {
        pad_t *v = &pad[best];
        if (v->midi_note)
            midi(0x80, v->midi_note, 0);
        v->play = 1;
        v->pnote = (uint8_t)key;
        v->pord = ++play_seq;
        v->note = (float)fold_note(key + 12 * (par[P_PAD_OCT] + par[P_OCT]), 24, 108);
        v->pamp = fm_minf(v->amp / 0.8f, 1.0f);
        v->hand = 0;
        v->hf = 1.0f;
        v->voices = (uint8_t)pad_osc();
        v->midi_note = (uint8_t)v->note;
        midi(0x90, v->midi_note, 100);
    }
}
static void note_cmd(int voice, int key, int on)
{
    int k, t, legato;
    if (on && en_playing) {                     /* a note from the keys: its part in hand (the arp's own voice is no part) */
        static const int8_t PART_OF[EN_V_DRUM] = {EN_TR_PAD, EN_TR_DRONE, EN_TR_ACID, EN_TR_PLUCK, -1};
        if (voice == EN_V_DRUM && (key & 7) < EN_NDRUM)
            ar_played(ar_track(key & 7), key & 7);
        else if ((unsigned)voice < EN_V_DRUM && PART_OF[voice] >= 0)
            ar_played(PART_OF[voice], -1);
    }
    if (voice == EN_V_PLUCK) {                  /* the counter-melody played by hand: the note's pitch, its slot's level (the off does nothing: it rings out) */
        if (on) {
            int st;
            const int slot = cm_key_slot(&st);
            const float vel = cm_key_vel(slot);
#ifdef EN_HOST
            en_key_lvl[EN_V_PLUCK] = (int)(vel * 100.0f + 0.5f);
            en_key_st[EN_V_PLUCK] = slot;
#endif
            cm_play(key, vel);
        }
        return;
    }
    if (voice == EN_V_ARP) {                    /* the arp's own voice (the off does nothing: it rings out) */
        if (on && arp_snd)
            arp_trigger(key);
        return;
    }
    if (voice == EN_V_DRUM) {                   /* the kit played by hand: a lane's hit, pitched up by the note's top bits (the off does nothing: it rings out) */
        const int d = key & 7;
        if (on && d < EN_NDRUM) {
            const float tune = lane_tune[d], vel = key_drum_vel(d);
#ifdef EN_HOST
            en_key_lvl[EN_V_DRUM] = (int)(vel * 100.0f + 0.5f);
            en_key_st[EN_V_DRUM] = key_step() & 15;
#endif
            lane_tune[d] += (float)(key >> 3);
            sig_pl[d] = 0;                      /* (the signals play it as a hit of the player's, not the plan's) */
            drum_fire(d, vel);
            lane_tune[d] = tune;
        }
        return;
    }
    if (voice < 0 || voice > 2)
        return;
    for (k = 0; k < nheld[voice]; k++)          /* the held keys: this one out of the list, and in at the top */
        if (held[voice][k] == key) {
            for (; k + 1 < nheld[voice]; k++)
                held[voice][k] = held[voice][k + 1];
            nheld[voice]--;
            break;
        }
    legato = nheld[voice] > 0;
    if (on) {
        if (nheld[voice] == 8) {
            for (k = 0; k < 7; k++)
                held[voice][k] = held[voice][k + 1];
            nheld[voice] = 7;
        }
        held[voice][nheld[voice]++] = (uint8_t)key;
    }
    t = nheld[voice] ? held[voice][nheld[voice] - 1] : -1;
    en_held = (uint8_t)(nheld[0] + nheld[1] + nheld[2]);
    if (voice == EN_V_PAD) {
        pad_play(key, on);
    } else if (voice == EN_V_DRONE) {
        if (t >= 0) {
            int m = fold_note(t - 24 + 12 * (par[P_BASSOCT] + par[P_OCT]), 24, 83);
            if (on && !legato) {                /* a new press: a note of the line, its role by its place, held while the key is (Length at least) */
                const int k = en_playing ? key_step() : 0, st = k & 15;
                const int role = en_playing ? bl_role_at(st, bars - 1u + (uint32_t)(k >> 4)) : BR_RIFF;
#ifdef EN_HOST
                en_key_lvl[EN_V_DRONE] = role;
                en_key_st[EN_V_DRONE] = st;
#endif
                bl_sl = step_len;
                bl_note(m, 0, role, st);
            } else if (bass.midi_note != m) {
                midi(0x82, bass.midi_note, 0);
                midi(0x92, (uint32_t)m, 100);
            }
            if (bass.amp < 0.02f)
                bass.note = (float)m;           /* from silence: straight there, no glide */
            bass.play = 1;
            bass.target = (float)m;
            bass.midi_note = (uint8_t)m;
        } else if (bass.play) {                 /* let go: back to the chord's root */
            bass.play = 0;
            bass_to((int)bass.gtarget % 12);
        }
    } else if (t >= 0) {                        /* the acid */
        int m = fold_note(t - 12 + 12 * (par[P_AC_OCT] + par[P_OCT]), 28, 96);
        acid.inc_t = mtof((float)m) * (1.0f / EN_SR);
        if (legato && acid.play && acid.amp_t > 0.0f) {
            acid.sliding = 1;                   /* legato: a slide, no new attack */
        } else {                                /* a new note: the accent the line has on its step, as the line's own note there would */
            const int s = 2.0f * (float)step_t >= step_len ? ac_pos : en_acid_pos;   /* (ac_pos: the step to come) */
            const float dec = 0.06f * fm_exp2f((float)par[P_AC_DEC] * 0.05f);
            acid.inc = acid.inc_t;
            acid.env = 1.0f;
            if (en_playing) {
                ac_accent_env(ac_key_acc(ac_gate, ac_accent, s) ? 1.0f : 0.0f, dec);
            } else {                            /* stopped, no step: half an accent, the whole fall */
                acid.acc = 0.6f;
                acid.edec = fm_expf(-6.9f * 32.0f / (dec * EN_SR));
            }
#ifdef EN_HOST
            en_key_lvl[EN_V_ACID] = (int)(acid.acc * 100.0f + 0.5f);
            en_key_st[EN_V_ACID] = s;
#endif
            acid.sliding = 0;
        }
        if (acid.note)
            midi(0x83, acid.note, 0);
        midi(0x93, (uint32_t)m, !en_playing ? 110u : acid.acc > 0.0f ? 120u : 90u);
        acid.note = (uint8_t)m;
        acid.amp_t = 1.0f;
        acid.gate_left = -1;                    /* held while the key is */
        acid.play = 1;
        en_acid_glow = 1.0f;
    } else if (acid.play) {
        acid.play = 0;
        acid.amp_t = 0.0f;
        acid.gate_left = 0;
        acid.sliding = 0;
        if (acid.note)
            midi(0x83, acid.note, 0);
    }
}

static void fl_quiet(int all);                  /* (voices/felt.inc) */
static void tn_quiet(void);                     /* (voices/steady.inc) */
static void quiet(void)
{
    int i;
    nheld[0] = nheld[1] = nheld[2] = 0;
    arpv[0].env = arpv[1].env = arpv[2].env = 0.0f;
    en_held = 0;
    for (i = 0; i < EN_NPAD; i++)
        pad[i].play = 0, pad[i].pamp = 0.0f;
    bass.play = 0;
    acid.play = 0;
    for (i = 0; i < EN_NDRUM; i++)
        drum[i].on = 0, drum[i].wait = 0, drum[i].rn = 0;
    cm_wait = cm_wait2 = ac_wait = bl_wait = stab_wait = 0;
    for (i = 0; i < EN_NPAD; i++)
        pad[i].amp = 0.0f;
    bass.amp = 0.0f;
    acid.amp = acid.amp_t = 0.0f;
    sig_silence();
    fl_quiet(0);
    tn_quiet();
    notes_off();
}

static void master_dyn_reset(void);
void en_init(void)
{
    int i, l;
    plate_init();
    fm_init();
    fm_reset();
    master_dyn_reset();
    ar_reset();
    pad_ring_clear(0, PAD_R);
    pad_ctr = 0;
    sig_reset();
    fl_quiet(1);
    tn_quiet();
    copy_reset();
    for (i = 0; i < CM_MN; i++)
        cm_mn[i] = 0, cm_moff[i] = 0;          /* (no pluck notes out) */
    for (i = 0; i < TAPE_N; i++)
        tape[i] = 0;
    for (i = 0; i < PLEX_N; i++)
        plex[i] = 0;
    tape_w = plex_w = tape_ph = 0;
    head2 = head2_t = 0.75f;
    head2_v = 0.0f;
    echo_len = 0.0f;
    q_r = q_w = 0;
    ck_r = ck_w;
    ck_mode = EN_SYNC_AUTO;
    cue = en_cued = en_master = en_ext = 0;
    for (i = 0; i < NMOD; i++) {
        mod[i].v = mod[i].tgt = 0.0f;
        mod[i].left = 0;
    }
    for (i = 0; i < EN_NPAD; i++) {
        pad[i].note = pad[i].target = (float)(50 + 7 * i);
        pad[i].pan = PAD_PAN[i];
        pad[i].amp = 0.0f;
        pad[i].ph[0] = 0.0f;
        pad[i].ph[1] = 0.37f;
        pad[i].ph[2] = 0.61f;
        pad[i].ph[3] = 0.19f;
        pad[i].vib = 0.3f * (float)i;
        pad[i].midi_note = 0;
        pad[i].hf = 1.0f;
        pad[i].hand = 0;
        pad[i].fa = 0.4f;
        pad[i].fh = 0.15f;
        pad[i].fr = 0.35f;
    }
    {                                           /* the factory patterns of the first piece (the app loads the player's after) */
        uint16_t first[EN_NPAT][EN_NLANE];
        en_piece_pats_g(0, 0, first);
        for (i = 0; i < EN_NPAT; i++)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[i][l] = first[i][l];
    }
    arcm = 0.0f;
    pad_gain = 0.0f;
    for (i = 0; i < P_NPARAMS; i++)
        apply(i, PARAMS[i].def);
    pool_set(EN_MODE_POOL[par[P_MODE]]);
    for (i = 0; i < EN_NPAD; i++)
        pad[i].note = pad[i].target;
    bass.note = bass.target;
    ac_regrow();
    ac_pos = 0;
    sec = SEC_GROOVE;
    part = en_part = EN_PART_A;
    half_left = 0;
    sec_req = 0;
    pat_now = pat_next = 0;
    drum_publish();
    drift_reset();
    pl_decay = pl_decay_t;
}

