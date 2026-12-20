/* SPDX-License-Identifier: GPL-3.0-only */
/* The buttons: pages, sounds, octaves, the black keys' effects, SAVE's ring of sections, MIDI in. Part of the unity build: ui.c includes it. */
/* ------------------------------------------------------------ buttons --- */
/* the tab chain along the bottom (tab_chain), and the breadcrumb's names: a tab a voice or group, with its pages */
#define NTB 9
static const struct { const char *name; char ltr; uint8_t first, n; } TB[NTB] = {
    {"TEMPO", 'T', V_TEMPO, 1}, {"PAD", 'P', V_PAD, 4}, {"BASS", 'B', V_DRONE, 5}, {"LEAD", 'L', V_ACID, 5}, {"PLUCK", 'K', V_CMEL, 4},
    {"DRUMS", 'R', V_DRUMS, 8}, {"SPACE", 'S', V_SPACE, 2}, {"MIX", 'M', V_MASTER, 2}, {"GLOBAL", 'G', V_GLOBAL, 1}};
static int nm_eq(const char *a, const char *b)   /* two names the same */
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int view_adv(int v)                      /* a page only Advanced shows: the envelopes and LFOs, the links, the feel, the phrase, the master and the second pluck pages */
{
    return v == V_PADENV || v == V_PADLFO || v == V_DRENV || v == V_DRLFO || v == V_ACENV || v == V_CMEL2 || v == V_CMVU || v == V_LINKS ||
           v == V_STEPS || v == V_FEEL || v == V_PHRASE || v == V_MASTER;
}
static int page_part(int v)                     /* the part page v belongs to (JV_*), or -1 */
{
    static const int8_t TAB_PART[NTB] = {-1, JV_PAD, JV_BASS, JV_ACID, JV_PLUCK, JV_DRUMS, -1, -1, -1};
    int t;
    if (v == V_SEQ)
        return JV_DRUMS;
    for (t = 0; t < NTB; t++)
        if (v >= TB[t].first && v < TB[t].first + TB[t].n)
            return TAB_PART[t];
    return -1;
}
static void set_view(int v)
{
    int g;
    if (v == V_TEMPO || v == V_PERF)
        ui.home_v = (uint8_t)v;
    if (page_part(v) >= 0)                       /* a part's page: the keys play that part (and KEYS shows it) */
        keys_to(page_part(v));
    for (g = 0; g < NGROUP; g++)                 /* remembered: the page last on in its group */
        if (v >= GROUP[g].first && v < GROUP[g].first + GROUP[g].n)
            ui.grp_last[g] = (uint8_t)v;
    ui.view = (uint8_t)v;
    if (v < NDIAL)
        ui.last_dial = (uint8_t)v;
    ui.touched = -1;
}

static int voice_of(int v)                      /* the voice page v belongs to (EN_V_*), or -1 */
{
    if (v >= V_PAD && v <= V_CHORDS)
        return EN_V_PAD;
    if (v >= V_DRONE && v <= V_DRBASS)
        return EN_V_DRONE;
    if (v >= V_ACID && v <= V_ACLINE)
        return EN_V_ACID;
    return -1;
}
static const int SOUND_PAR[3] = {P_PADTONE, P_DR_INST, P_AC_WAVE};
static int kit_view(int v) { return v == V_DRUMS || v == V_LINKS || v == V_KIT || v == V_SEQ; }

enum { SND_PAD, SND_BASS, SND_ACID, SND_PLUCK, SND_KIT };   /* whose sound sound_step steps: a voice (as voice_of), the pluck, the kit */
static void sound_step(int who, int d)         /* a voice's next sound (d: 1) or the last (-1), through all of them, or the whole kit's; said */
{
    char a[16], b[16];
    const int vc = who;
    if (who <= SND_ACID) {
        static const char *const WHO[3] = {"PAD", "BASS", "LEAD"};
        int p = SOUND_PAR[vc];
        const int ns = vc == 2 ? EN_NACID : EN_NSOUND;
        knob_set(p, (proj.par[p] + d + ns) % ns);
        en_param_text(p, proj.par[p], b);
        caps(a, b, sizeof a);
        say(WHO[vc], a);
    } else if (who == SND_PLUCK) {              /* the counter-melody's sound */
        const int ns = en_ncm_snd() + 1, felt = EN_NCMSND - 1;   /* the sounds there are now, then FOG PIANO */
        const int cur = proj.par[P_CM_SND] == felt ? ns - 1 : proj.par[P_CM_SND] < ns - 1 ? proj.par[P_CM_SND] : 0;   /* (a loaded voice that is gone: from the first) */
        const int nxt = (cur + d + ns) % ns;
        knob_set(P_CM_SND, nxt == ns - 1 ? felt : nxt);
        caps(a, EN_CM_SOUND[proj.par[P_CM_SND]], sizeof a);
        say("PLUCK", a);
    } else {                                    /* the drums: all four to the next kit */
        int k = (proj.par[P_KIT_KICK] + d + EN_NKIT) % EN_NKIT;
        knob_set(P_KIT_KICK, k);
        knob_set(P_KIT_SNARE, k);
        knob_set(P_KIT_HAT, k);
        knob_set(P_KIT_PERC, k);
        caps(a, EN_KIT_NAME[k], sizeof a);
        say("KIT", a);
    }
}
static void shift_sound(int d)                  /* SEL + ALGORITHM: the sound of the voice on screen, or the whole kit's */
{
    const int vc = voice_of(ui.view);
    if (vc >= 0)
        sound_step(vc, d);
    else if (ui.view == V_CMEL || ui.view == V_CMEL2 || ui.view == V_CMVU || ui.view == V_CMSTEP)
        sound_step(SND_PLUCK, d);
    else if (kit_view(ui.view))
        sound_step(SND_KIT, d);
    else
        say("SOUND", "ON A VOICE'S PAGE");
}

static int oct_par(int v)                       /* what OCT moves on page v */
{
    if (v >= V_PAD && v <= V_CHORDS)
        return P_PAD_OCT;
    if (v >= V_DRONE && v <= V_DRBASS)
        return P_BASSOCT;
    if ((v >= V_ACID && v <= V_ACLINE) || v == V_ACSTEP)
        return P_AC_OCT;
    if (v == V_CMEL || v == V_CMEL2 || v == V_CMVU || v == V_CMSTEP)
        return P_CM_OCT;
    return P_OCT;
}

static int group_of(int v)
{
    int g;
    for (g = 0; g < NGROUP; g++)
        if (v >= GROUP[g].first && v < GROUP[g].first + GROUP[g].n)
            return g;
    return -1;
}

static int keys_play(void)                       /* the keys play: white keys the scale (home_down), black keys hold the sound-system effects (HOME_FX) */
{
    return !ui.fx_menu && ui.view != V_SEQ && ui.view != V_JAM && ui.view != V_ACSTEP && ui.view != V_CMSTEP && ui.view != V_STEPS;
}
/* the black keys while the keys play, F#3 to D#5 (F#5 is the dice): each effect lasts while its key is held. A family to a group of
 * black keys: echo and space (F#3 G#3 A#3), taking away (C#4 D#4), the repeats (F#4 G#4 A#4), the endings (C#5 D#5) */
static const uint8_t HOME_FX[11] = {FX_THROW, FX_SPIRAL, FX_SPLASH, FX_SUBOUT, FX_HP, FX_RPT4, FX_RPT8, FX_RPT16, FX_STOP, FX_SPIN, FX_NONE};
static void bk_track(uint32_t held)             /* the black keys held now: the header names the latest pressed (that one let go: another still held) */
{
    const uint32_t fresh = held & ~(uint32_t)ui.bk_held;
    int i;
    if (fresh || !(held >> ui.bk_named & 1u))   /* a key pressed, or the named one let go */
        for (i = 0; i < 10; i++)
            if ((fresh ? fresh : held) >> i & 1u)
                ui.bk_named = (uint8_t)i;
    ui.bk_held = (uint16_t)held;
}

static int key_on(int k)                        /* the effect on the FX menu's key k is sounding (a Flex key: its own pattern) */
{
    const int fp = key_flex(k);
    return (int)(ui.fx_mask >> KEY_FX[fx_bank][k] & 1u) && (fp < 0 || fp == ui.flex_cur);
}
static int key_locked(int k)                    /* ... and latched */
{
    const int fp = key_flex(k);
    return (int)(ui.fx_lock >> KEY_FX[fx_bank][k] & 1u) && (fp < 0 || fp == ui.flex_lock);
}

/* SAVE: the sections on a ring (a tap queues the next one for the next bar), and held, a map on the keys: the white keys the sections, the black
 * keys the fills and the specials, and THIN on the white key after the sections */
enum { SR_INTRO, SR_A, SR_B, SR_C, SR_BREAK, SR_BUILD, SR_DROP, SR_OUTRO, SR_N };
static const char *const SAVE_NAME[SR_N] = {"INTRO", "A", "B", "C", "BREAK", "BUILD", "DROP", "OUTRO"};
static const uint8_t SAVE_CMD[SR_N] = {EN_CMD_INTRO, EN_CMD_A, EN_CMD_B, EN_CMD_C, EN_CMD_BREAK, EN_CMD_BUILD, EN_CMD_DROP, EN_CMD_OUTRO};
static const char *const FILL_NAME[NFILL] = {"FILL", "RUSH", "DRAG", "STUMBLE", "DROPOUT", "SPLIT", "NO KICK", "THIN"};   /* the engine's kinds: FILL the style's pick */
typedef struct { const char *name; uint8_t fx, beats; } special_t;
#define THIN_KEY WHITE_KEY[SR_N]                 /* G4: THIN on the map */
static const special_t SPECIAL[3] = {{"RISER", FX_RISER, 8}, {"SPIN BK", FX_SPIN, 2}, {"BRAKE", FX_BRAKE, 2}};   /* the black keys after the fills; F#5 stays FLIP */

static int ring_of_cmd(int c)
{
    int r;
    for (r = 0; r < SR_N; r++)
        if (SAVE_CMD[r] == c)
            return r;
    return SR_A;
}
static int ring_now(void)                        /* the section playing, as a place on the ring */
{
    return en_sec == EN_SEC_BREAK ? SR_BREAK : en_sec == EN_SEC_BUILD ? SR_BUILD : en_part == EN_PART_INTRO ? SR_INTRO :
           en_part == EN_PART_B ? SR_B : en_part == EN_PART_C ? SR_C : en_part == EN_PART_OUTRO ? SR_OUTRO : SR_A;
}
static int ring_queued(void)                     /* the section coming on the next bar, or -1 */
{
    return ui.save_q ? ui.save_q - 1 : en_sec_req ? ring_of_cmd(en_sec_req - 1) : ui.sec_ask ? ring_of_cmd(ui.sec_ask - 1) : -1;
}
static void save_queue(int r)                   /* a section on the next bar; it lets go of HOLD */
{
    ui.dj_hold = 0;
    en_section(SAVE_CMD[r]);
    ui.save_q = (uint8_t)(en_playing ? r + 1 : 0);
    ui.save_bar = en_bars;
    say(SAVE_NAME[r], en_playing ? "NEXT BAR" : 0);
}
static void save_key(int k)                      /* SAVE held, a key: a section, a fill or a special */
{
    int i;
    for (i = 0; i < SR_N; i++)
        if (WHITE_KEY[i] == k) {
            if (i == ring_now() && ui.dj_hold != i + 1 && ring_queued() < 0) {   /* the section playing: HOLD (again: let go) */
                ui.dj_hold = (uint8_t)(i + 1);
                say("HOLD", ui.dj_on ? SAVE_NAME[i] : "AUTO-DJ IS OFF");
            } else if (ui.dj_hold == i + 1) {
                ui.dj_hold = 0;
                say("HOLD", "LET GO");
            } else {
                save_queue(i);
            }
            return;
        }
    if (k == THIN_KEY) {                         /* the white key after the sections: THIN (the black keys are full) */
        fill_ask(FILL_THIN);
        say(FILL_NAME[FILL_THIN], en_playing ? "NEXT BAR" : 0);
        return;
    }
    if (k == DICE_KEY) {                         /* F#5 is FLIP here too */
        dice_roll();
        return;
    }
    for (i = 0; i < 11; i++)
        if (BLACK_KEY[i] == k) {
            if (i < SAVE_NFILL) {
                fill_ask(i);
                say(FILL_NAME[i], en_playing ? "NEXT BAR" : 0);
            } else {
                const special_t *s = &SPECIAL[i - SAVE_NFILL];
                ui.sp_mask = FXB(s->fx);
                ui.sp_until = plat_ms() + (uint32_t)s->beats * 60000u / (uint32_t)(en_par_now(P_TEMPO) > 0 ? en_par_now(P_TEMPO) : 120);
                say(s->name, 0);
            }
            return;
        }
}

static void button(int b)
{
    int g;
    if (b == B_HOME) {                           /* HOME: the Play screen; again, the perform screen; and back */
        if (ui.fx_menu) {                        /* out of the FX menu and the settings (latched effects play on): the home screen last on */
            ui.fx_menu = 0;
            ui.fx_page = 0;
            ui.fx_open_t = 0;
            set_view(ui.home_v);
            return;
        }
        set_view(ui.view == V_TEMPO ? V_PERF : V_TEMPO);
        return;
    }
    for (g = 0; g < NGROUP; g++)                 /* a page's button: its page, or the next in its group */
        if (GROUP[g].btn == b) {
            int v = ui.view;
            if (ui.fx_menu) {                    /* a page's button leaves the FX menu (latched effects play on) */
                ui.fx_menu = 0;
                ui.fx_page = 0;
                ui.fx_open_t = 0;
            }
            if (group_of(v) == g && GROUP[g].n > 1)
            {
                int nx = GROUP[g].first + (v - GROUP[g].first + 1) % GROUP[g].n, guard = 0;       /* inside: the next page (Advanced walks all of them; otherwise not the Acid answer's, nor the Acid steps and Pluck steps) */
                while (((!ui.adv && (nx == V_ACANS || nx == V_ACSTEP || nx == V_CMSTEP || view_adv(nx))) || nx == V_DDRIFT) && guard++ < 16)   /* (Drum drift: CHANGE drives it, no page) */
                    nx = GROUP[g].first + (nx - GROUP[g].first + 1) % GROUP[g].n;
                set_view(nx);
            }
            else if (ui.grp_last[g] >= GROUP[g].first && ui.grp_last[g] < GROUP[g].first + GROUP[g].n)
                set_view(ui.grp_last[g]);                                               /* from elsewhere: back where you were */
            else
                set_view(GROUP[g].first);
            return;
        }
    switch (b) {
    case B_FX:
        ui.fx_menu = (uint8_t)!ui.fx_menu;
        ui.fx_page = 0;                          /* (from an edit page too: closed) */
        say("FX", ui.fx_menu ? "TAP: LATCH  HOLD: PLAY" : ui.fx_lock ? "LATCHED ONES STAY ON" : "OFF");
        break;
    case B_PLAY:
        if (en_playing || en_cued) {
            en_play(0);
            say("STOPPED", 0);
        } else {
            play_seed();
            en_play(1);
            if (ui.sync >= EN_SYNC_USB && !en_ext)
                say("NO CLOCK", ui.sync == EN_SYNC_USB ? "USB" : "TRS");
            else
                say(en_master ? "NEXT BAR" : "PLAYING", 0);
        }
        break;
    case B_REC:
        rec_toggle();
        break;
    case B_OCTDN: case B_OCTUP:
        if (ui.view == V_SEQ) {                  /* the sequencer: the lane */
            ui.lane = (uint8_t)((ui.lane + (b == B_OCTUP ? 1 : EN_NLANE - 1)) % EN_NLANE);
            ui.touched = -1;
        } else {                                 /* the page's voice's octave, or the song's */
            int p = oct_par(ui.view);
            char t[16];                          /* (en_param_text writes up to 12) */
            knob_set(p, proj.par[p] + (b == B_OCTUP ? 1 : -1));
            en_param_text(p, proj.par[p], t);
            say(p == P_PAD_OCT ? "PAD OCTAVE" : p == P_BASSOCT ? "BASS OCTAVE" : p == P_AC_OCT ? "LEAD OCTAVE" : p == P_CM_OCT ? "PLUCK OCTAVE" : "SONG OCTAVE", t);
        }
        break;
    case B_SAVE: {                               /* nothing is saved by it: a tap takes a style or piece browsed, else queues the next section on the ring */
        const int from = ring_queued() >= 0 ? ring_queued() : ring_now();
        int r = (from + 1) % SR_N;
        if (mixing()) {                          /* a mix: the cut into the new piece */
            mx_cut();
            break;
        }
        if (sel_take())
            break;
        if (r == SR_DROP && en_sec == EN_SEC_GROOVE)
            r = SR_OUTRO;                        /* the drop only out of a breakdown or a build */
        save_queue(r);
        break;
    }
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): channel 1 notes add or remove their note from the scale (the clock goes to the engine, en_clock) */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0x90u && v)
            toggle_note((int)(n % 12u));
    }
}


/* GLO held (not with SEL): the keys mute and solo the tracks. Shown from a short hold, or at once on a key. */
static int mix_show(void)
{
    return (ui.btn >> B_GLO & 1u) && !(ui.btn >> B_SEL & 1u) &&
           ((ui.btn_used >> B_GLO & 1u) || plat_ms() - ui.down_t[B_GLO] >= 400u);
}

static int mix_state(int k)
{
    int c = MIXK[k];
    if (c < 0)
        return 0;
    if (c < 8)
        return ui.trk_m >> c & 1u;
    if (c < 16)
        return ui.trk_s >> (c - 8) & 1u;
    return c == 16 ? (ui.trk_m & 15u) == 15u : c == 17 ? (ui.trk_s & 15u) == 15u : 0;
}

static void tap_tempo(void)                    /* four taps or so: the tempo from their average */
{
    const uint32_t now = plat_ms();
    if (ui.tap_n && now - ui.tap_t[(ui.tap_n - 1) & 3u] > 2000u)
        ui.tap_n = 0;                          /* too long since the last: a new count */
    ui.tap_t[ui.tap_n & 3u] = now;
    ui.tap_n++;
    if (ui.tap_n >= 2) {
        const int n = ui.tap_n < 4 ? ui.tap_n : 4;
        const uint32_t last = ui.tap_t[(ui.tap_n - 1) & 3u], first = ui.tap_t[(ui.tap_n - n) & 3u];
        const uint32_t bpm = (60000u * (uint32_t)(n - 1) + (last - first) / 2u) / (last - first);
        char t[12];
        knob_set(P_TEMPO, (int)bpm);
        itoa_u((uint32_t)proj.par[P_TEMPO], t);
        say("TEMPO", t);
    } else {
        say("TAP TEMPO", "TAP AGAIN");
    }
}

static void mix_key(int k)
{
    int c = MIXK[k];
    uint8_t *m = &ui.trk_m, *s = &ui.trk_s;
    if (c < 0)
        return;
    if (c < 8) {
        *m ^= (uint8_t)(1u << c);
        say(*m >> c & 1u ? "MUTE" : "UNMUTE", MIX_NAME[c]);
    } else if (c < 16) {
        *s ^= (uint8_t)(1u << (c - 8));
        say(*s >> (c - 8) & 1u ? "SOLO" : "UNSOLO", MIX_NAME[c - 8]);
    } else if (c == 16 || c == 17) {          /* the four drums together: all on, or (all on already) all off */
        uint8_t *x = c == 16 ? m : s;
        *x = (*x & 15u) == 15u ? (uint8_t)(*x & ~15u) : (uint8_t)(*x | 15u);
        say(c == 16 ? ((*x & 15u) ? "MUTE" : "UNMUTE") : ((*x & 15u) ? "SOLO" : "UNSOLO"), "ALL DRUMS");
    } else if (c == 18) {
        *m = *s = 0;
        say("ALL TRACKS", "BACK");
    } else if (c == 29) {
        tap_tempo();
    }
    trk_send();
}
