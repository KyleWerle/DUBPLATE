/* SPDX-License-Identifier: GPL-3.0-only */
/* The UI's state (ui), the theme's colours, the message line (say), the change routine's knob lists. Part of the unity build: ui.c includes it. */
/* ---------------------------------------------------------------- themes --- */
/* six palettes for the screen (Global > Theme; the look is the same in all of them): a ground, its panel and lines, the text, an accent for what is
 * happening now, a primary for the music in three shades (the pad and the chord; the acid; the drone),
 * the drums' colour, and a colour for the sections and freeze. Each layer has a dark tint for shapes at rest. */
typedef struct {
    uint16_t bg, panel, line, dim, text, acc, pad, pad_t, acid, acid_t, bass, bass_t, pulse, pulse_t, frost, pluck;
} theme_t;
static const theme_t THEMES[EN_NTHEME] = {
    /* Crimson: warm black, bone, crimson, lime, pink; ember is for "now" (the playhead, the knob you touched) */
    {RGB(20, 14, 12), RGB(42, 30, 27), RGB(78, 56, 49), RGB(166, 140, 126), RGB(244, 232, 200), RGB(255, 212, 71),
     RGB(242, 230, 196), RGB(86, 78, 62), RGB(182, 242, 60), RGB(60, 80, 22), RGB(224, 52, 79), RGB(84, 22, 32),
     RGB(255, 143, 143), RGB(88, 52, 52), RGB(150, 210, 255), RGB(111, 224, 210)},
    /* Synth: demon synthwave: a night sky, crimson to magenta neon, a banded sun on the horizon behind the sigil. */
    {RGB(12, 3, 24), RGB(28, 6, 32), RGB(69, 18, 63), RGB(154, 95, 134), RGB(255, 233, 242), RGB(255, 225, 74),
     RGB(192, 140, 255), RGB(60, 36, 96), RGB(182, 255, 46), RGB(50, 80, 16), RGB(255, 47, 95), RGB(84, 16, 36),
     RGB(255, 138, 61), RGB(88, 44, 24), RGB(150, 210, 255), RGB(62, 240, 255)},
    /* Acid: black, a 303's yellow-green, hot pink */
    {RGB(12, 13, 10), RGB(30, 34, 24), RGB(52, 60, 40), RGB(140, 152, 118), RGB(236, 242, 222), RGB(255, 60, 160),
     RGB(196, 255, 40), RGB(54, 72, 16), RGB(240, 255, 120), RGB(70, 80, 30), RGB(120, 200, 30), RGB(40, 62, 14),
     RGB(210, 220, 190), RGB(56, 62, 46), RGB(255, 90, 180), RGB(110, 230, 240)},
    /* Ice: deep navy, cyan, a cold pink */
    {RGB(10, 16, 28), RGB(22, 34, 54), RGB(38, 56, 84), RGB(120, 150, 186), RGB(226, 240, 255), RGB(255, 84, 130),
     RGB(0, 200, 255), RGB(10, 56, 84), RGB(120, 228, 255), RGB(26, 70, 96), RGB(40, 130, 230), RGB(16, 44, 82),
     RGB(196, 216, 236), RGB(48, 64, 86), RGB(255, 120, 160), RGB(255, 196, 110)},
    /* Ember: black-brown, red, amber */
    {RGB(20, 12, 10), RGB(40, 24, 20), RGB(70, 40, 34), RGB(170, 130, 116), RGB(250, 232, 220), RGB(255, 176, 32),
     RGB(255, 46, 66), RGB(92, 20, 26), RGB(255, 110, 90), RGB(96, 38, 32), RGB(200, 40, 40), RGB(72, 18, 18),
     RGB(230, 200, 186), RGB(82, 56, 50), RGB(255, 200, 80), RGB(110, 220, 200)},
    /* Phosphor: a green screen's black, its green, a brighter green */
    {RGB(6, 14, 8), RGB(14, 32, 18), RGB(26, 58, 32), RGB(80, 160, 96), RGB(170, 255, 190), RGB(220, 255, 120),
     RGB(60, 255, 120), RGB(14, 70, 30), RGB(150, 255, 170), RGB(24, 76, 40), RGB(30, 190, 90), RGB(10, 56, 26),
     RGB(120, 220, 140), RGB(20, 52, 28), RGB(240, 255, 140), RGB(200, 240, 150)},
};
static const theme_t *th = &THEMES[0];
#define K_BG (th->bg)
#define K_PANEL (th->panel)
#define K_LINE (th->line)
#define K_DIM (th->dim)
#define K_TEXT (th->text)
#define K_ACC (th->acc)
#define K_PAD (th->pad)
#define K_PAD_T (th->pad_t)
#define K_ACID (th->acid)
#define K_ACID_T (th->acid_t)
#define K_BASS (th->bass)
#define K_BASS_T (th->bass_t)
#define K_PULSE (th->pulse)
#define K_PULSE_T (th->pulse_t)
#define K_FROST (th->frost)

uint32_t ui_splash_ms = 3200u;           /* the boot cards: RedtailWorks, then HYP-1 (the host's tests set 0) */

#define NWK 53                           /* the knobs FLIP and CHANGE move (W_KNOB) */
#define NWQ 15                           /* the sequence settings FLIP and CHANGE pick (W_SEQ) */
static struct {
    uint8_t view, last_dial;
    uint8_t home_v;                      /* the home screen last on (V_TEMPO, Play; V_PERF, Perform): HOME out of the FX menu and the settings goes back to it */
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last knob turn */
    uint8_t help;                      /* a button's card is up: the button + 1 */
    uint8_t save_held;                 /* SAVE held long enough (or with a key): the map, and no step of the ring on letting go */
    uint8_t save_map, save_q;          /* SAVE held: the map on the keys; the section queued by tapping (ring place + 1) until its bar comes */
    uint8_t dj_hold;                   /* HOLD: the auto-DJ stays in this section (its ring place + 1) until the player moves on */
    uint32_t save_bar, sp_until;       /* the bar the section was queued in; the special's end (ms) */
    uint8_t sec_ask;                   /* a section the UI asked the engine for (EN_CMD_* + 1) until its bar comes: the engine takes it a block later */
    uint32_t sec_ask_bar;              /* the bar it was asked in */
    uint64_t sp_mask;                  /* the special playing (SAVE + a black key): its effect, held until sp_until */
    uint8_t seq_held;                  /* SEQ held long enough: the sequencer opened this hold */
    uint8_t fx_menu;                   /* the FX menu is on: the keys are effects, the knobs the FX knobs */
    int8_t fxk[4];                     /* the FX knobs' values (filter -50..50, crush, throw, wash): not stored */
    uint8_t grp_last[8];               /* the page last on in each button's group (a button from elsewhere returns there) */
    uint8_t fx_page;                   /* with the FX menu on: 0 the keys, 1.. an effect's edit page (FXP) */
    uint8_t fxs[EN_NFXS];              /* the effects' settings (en_fxs), mirrored; stored (settings_save) */
    uint8_t gx_preset, gx_tgt, pm_tgt; /* the gate: its pattern's name (NGXP - 1: the keys' own); its targets; the pump's */
    uint16_t gx_pat;                   /* the gate's pattern: bit s, step s open */
    uint8_t trk_m, trk_s;              /* the tracks muted and soloed (GLO held, the keys): a bit a track, not stored */
    uint32_t tap_t[4];                 /* tap tempo: the last taps */
    uint8_t tap_n;
    uint8_t dj_on, dj_len, dj_piece;   /* the auto-DJ: on; its groove length (8 .. 128 bars, DJ_LEN); Pieces: 0 off, else dj_rounds + 1 */
    uint8_t dj_shape;                  /* SHAPE (0..100): how big the arc, the odds of how a groove ends and its breakdown's length */
    /* the change routine behind FLIP and CHANGE (wander_fire): its settings for the change it is making, and what it has put on the piece */
    uint8_t w_amt;                     /* how much (subtle, medium, wild) */
    uint8_t w_kits, w_voices, w_knobs, w_layers;   /* and what it may change: the drum kits, the sounds, the knobs, the layers */
    uint8_t ch_snd, ch_drum, ch_parts, ch_fx;   /* the CHANGE page: sounds; drums (off, patterns, + rolls); parts sitting out; effects */
    uint8_t ch_sec, ch_part;           /* the section and part last bar: a turn is where either changes */
    uint8_t w_mute, w_prev;            /* the layers it sits out (a MIX bit each); the categories seen last frame (w_cat) */
    uint16_t w_n;                      /* bars since the last change */
    uint32_t w_rng, w_t;               /* its dice; the glide's clock */
    uint8_t w_dice;                    /* FLIP or CHANGE has put something on the piece: it stays until another piece */
    uint8_t lines_moved;               /* FLIP or CHANGE wrote a lead or pluck line, a chord walk or bass figures since the load or SAVE */
    int8_t w_off[NWK], w_tgt[NWK];     /* each wandering knob: the offset now, and where it is going (W_KNOB) */
    uint64_t w_fast, w_down;           /* each wandering knob: FLIP sent it (it glides two steps a tick); CHANGE drifts it down (else up) */
    int16_t w_ovr[8];                  /* each wandering sound: the one playing instead of the piece's (-1: the piece's own) (W_SND) */
    int16_t w_seq[NWQ];                /* the sequence settings playing instead of the piece's (-1: its own) (W_SEQ) */
    int16_t ch_seqv[NWQ];              /* the ones CHANGE set for this part only (ch_seqm): what was there before */
    uint16_t ch_seqm;
    uint8_t ch_now;                    /* CHANGE is making its changes (not FLIP) */
    uint16_t own_pats[EN_NPAT][EN_NLANE];   /* the piece's own drums, kept at the first lend (own_ok) so a lend can bring them back */
    uint8_t own_ok;
    uint8_t flip_taps;                 /* FLIPs pooled for the next bar */
    uint8_t key_set, key_on, sec_last; /* the drop's key change (0 same, 1 +2, 2 +3, 3 +5, 4 +7); it is on; the section last seen */
    uint8_t mix;                       /* the MIX fader (K_MIX): 0 the tonal parts alone .. 50 the full mix .. 100 the drums alone (en_mix) */
    uint8_t eu_n[EN_NLANE], eu_r[EN_NLANE];   /* the sequencer's Euclid tricks: each lane's hits and rotation, as last set */
    uint8_t flex_last;                 /* the Flex Beat pad pressed last (0..14) */
    uint8_t flex_lock;                 /* the Flex pattern that is latched (with the one FX_FLEX bit in fx_lock) */
    uint8_t flex_cur;                  /* the pattern the engine was last told to play (en_flex_select) */
    uint8_t saver, lights, saver_on;   /* the STAGE page: the screensaver (off, 1, 3, 10 minutes), the key lights (off, show); it is on */
    uint8_t usb_fixed;                           /* the USB page: 1, the USB audio at a fixed level, not the master knob's */
    uint8_t fm_dy;                               /* the Settings page's Voices: 1, the DY set stands in for the DX voices (kept in set_t.usb's bit 1) */
    uint8_t sync;                                /* the outside clock followed (EN_SYNC_*; set_t.usb's bits 12 and 13) */
    uint8_t adv;                                 /* Advanced: the pages and screens most people never need are shown (set_t.flags's bit 5) */
    uint32_t saver_t;
    uint8_t vox_dirty;                 /* the player's DX7 voices changed: written when you leave them alone a moment (voices_save) */
    uint8_t set_dirty;                 /* the effects' / performing settings changed: written when you leave them alone a moment */
    uint32_t fx_open_t;                /* when the FX menu was opened (a second tap soon after goes to the settings) */
    uint8_t fx_lastpg;                 /* the edit page of the effect key pressed last */
    uint8_t mix_trk;                   /* the mixer page's layer: pad, drone, acid, pluck, drums (0..4) */
    uint8_t gr_all;                    /* the groove page's all-lanes density, as last set */
    int8_t pat_key;                    /* a pattern key (SEL + white 1-6) held: a tap keeps the pattern, a hold plays it only while down */
    uint8_t pat_rev, pat_held, pat_up; /* the pattern to go back to (+1), the one held, and the key let go after a hold */
    uint32_t pat_t;
    uint8_t jam_voice, jam_mode, jam_oct;   /* the keys: the KEYS part (JV_*), the keys' mode (scale; chords, harp unused), the octave (0..4: -2..+2) */
    uint8_t jam_n[NKEYS], jam_vc[NKEYS], jam_note[NKEYS][4];   /* what each key is sounding, to let go */
    uint8_t jam_hold;                  /* the arp's Hold (keys let go ring on until the next ones) */
    uint8_t jst_arm;                             /* live record's count-in: recording starts at the next bar line */
    uint8_t jst_line, jst_rec, jst_s, jst_pos;   /* REC: the line (0 pluck, 1 acid), recording, the step written last, the playhead last seen */
    uint32_t jst_pt, jst_dt;             /* when the playhead moved last, and how long a sixteenth takes (ms) */
    uint8_t rec_keys, rec_fresh, rec_parts;   /* REC records the keys (not the dots page's line); the parts (JV_* bits) whose line empties when the take starts, and those it writes into */
    uint8_t blank_wiped;                         /* the parts (JV_* bits) cleared with the composer off: the composer's again when it comes on */
    uint8_t rec_hint;                    /* REC held: the hold is counting to a clear */
    uint32_t rec_tap_t;                  /* the last REC tap (a second one soon after clears every part) */
    uint16_t take_ac, take_dr[EN_NLANE];   /* the steps this take wrote: the lead's, each drum lane's */
    uint32_t take_cm[2];                 /* (the pluck's, its 64 slots) */
    uint16_t take_bl;                    /* (the bass line's) */
    uint8_t take_pr;                     /* the progression's bars this take set */
    uint8_t hd_key, hd_part, hd_note;    /* the held key a take is writing (its index + 1; 0 none), its part and its note */
    uint8_t hd_s, hd_at, hd_acc;         /* the step it went down on, the last step it holds, its accent (the lead's) */
    uint16_t roll_own[EN_NPAT][EN_NLANE];   /* the drum slots' rolling window: a refilled slot's own pattern, as loaded or last saved */
    uint8_t rolled;                      /* the slots refilled (bits; bit 0: pattern 1's top rolled) */
    uint8_t roll_fresh;                  /* pattern 1 as loaded, its first groove not begun: the auto-DJ's next round keeps it */
    uint8_t roll_due;                    /* a round begun: pattern 1's top rolls on its groove's first bar */
    uint32_t roll_n;                     /* the refills so far this piece (the stream's count) */
    uint8_t arp_snd, arp_dk, arp_lv, arp_tn, arp_mode, arp_rate, arp_range, arp_gate, arp_swing, arp_ratch, arp_rest, arp_jump;   /* the arp (pattern; rate; range -1; gate; swing; ratchet -1; rests; octave jumps) */
    uint8_t ap_n, ap_note[8], ap_on_n, ap_on[4], ap_cur_n, ap_cur[4], ap_vc, ap_pos, ap_pend;   /* the arp's notes (as played), what sounds now, the step's notes */
    int32_t ap_tick, ap_base;
    uint32_t ap_t0, ap_bar_ms, ap_bar_seen, ap_rng;
    uint8_t lt_n, lt_note[8], lt_vc[8];   /* Hold: the notes ringing on */
    uint8_t jv_tr[32], jv_w;              /* the keys' trail: the last 32 notes played (the pitch), by hand or by the arp */
    uint8_t dv_n, dv_lane[8], dv_step[8], dv_orig[8];   /* CHANGE's drum rolls: the steps marked this part (put back at the next turn) */
    uint8_t far;                                 /* the climb mark: how far the piece is from the one stored, 0 (the same) .. 5 (climb_tick) */
    uint32_t dv_rng;
    uint8_t af_last;                   /* CHANGE's effect on a turn: the last one, its mask, the bar it ends */
    uint64_t af_mask;
    uint32_t af_end;
    uint64_t fx_hand;                  /* the effects the player holds (keys down, a SAVE special): CHANGE's effect gives way to them */
    uint16_t bk_held;                  /* the black keys holding effects (HOME_FX), a bit a key */
    uint8_t bk_named;                  /* the black key the header names while any is held: the latest pressed of those held */
    uint8_t mood;                      /* the mood macro, 0 (chill) .. 100 (peak); 50 leaves the piece as it is */
    uint8_t dj_phase;                  /* groove 0, breakdown 1, build 2 */
    uint8_t fill_q;                    /* the drum fill asked for the next bar line (FILL_NAME's kind + 1), FILL_NOW added while it plays */
    uint8_t dj_rounds, dj_ramp, intro; /* the SET page: Pieces' length (0 SHORT, 1 MID, 2 LONG), the tempo's climb over a piece, the intro (kept in set_t.usb's bits 3 ..) */
    uint8_t dj_nr;                     /* the rounds this piece gets (rolled from dj_rounds when it comes in) */
    uint8_t dj_round;                  /* the round the piece is in (from 0) */
    int8_t dj_toff;                    /* the ramp: BPM on the piece's tempo now (never stored) */
    int8_t dj_gstep, dj_shoff, dj_eoff;   /* the arc (dj_arc): this round's groove a step from the player's, SHAPE and CHANGE's amount moved */
    uint16_t dj_order;                 /* the pieces played since the round of pieces began (bit i: piece i) */
    uint8_t dj_walk;                   /* the root walk (Key: WALK): semitones on the piece's root */
    uint16_t dj_n;                     /* bars in the phase */
    uint8_t dj_way, dj_blen;           /* how this groove ends (DJ_WAY_*), and its breakdown's bars */
    uint8_t dj_parts;                  /* the phrases of this groove that open in its next part (bit p: its bar 8p) */
    uint8_t dj_fk;                     /* the fill planned for this groove's last bar (FILL_NAME's kind + 1), so the plan can name it */
    uint8_t dj_mto, dj_mspan, dj_mbars;   /* the mix this groove ends in (dj_mix_plan): the next piece + 1 (0: none), its span (MX_*), its bars */
    uint64_t fx_mask;                  /* the effects held (and locked), as last sent */
    uint64_t fx_lock;                  /* the effects latched on */
    uint32_t lock_keys;                /* keys that turned a latched effect off: not played while they're held */
    uint32_t fx_tap;                   /* FX keys down that may yet be a tap (a latch) */
    uint32_t fx_down_t[NKEYS];
    uint8_t lane;                      /* the sequencer's lane (OCT- / OCT+) */
    uint8_t stp;                       /* the Steps page's step (a white key) */
    uint8_t astp;                      /* the Acid steps page's step (a white key) */
    uint8_t pstp;                      /* the Pluck steps page's */
    uint8_t as_off[16], as_oct[16];    /* its working copy of the line while it is edited (the engine takes the edits a chunk later) */
    uint16_t as_gate, as_acc, as_slide;
    uint32_t as_t;                     /* when it was last edited */
    uint8_t save_global;               /* SAVE went down on Global: the piece is stored when it comes up */
    uint8_t store_wait;                /* a store while playing: the music fading out to write it (store_tick) */
    uint8_t store_kind;                /* and what: 0 the piece's, 1 the settings, 2 the globals (quiet_write) */
    uint32_t store_t;
    char store_msg[12];
    uint8_t factory_done;              /* SEL + SAVE held on Global: the factory reset asked (no store on letting go) */
    uint8_t save_fact;                 /* SAVE went down on Global with SEL held: a store, or held on, the factory reset asked */
    uint32_t fact_ask_until;           /* the factory reset asked: SAVE before this confirms it; anything else, or the time, drops it */
    uint32_t shift_keys;               /* keys pressed while SEL (shift) was held: not notes, not effects */
    uint8_t piece_q;                   /* a piece chosen by hand while playing: its number + 1 */
    uint8_t genre_q;                   /* a style chosen while playing (STYLE, GLO + PRESETS): its number + 1 */
    uint32_t piece_t, genre_t;         /* when the choice was last turned: it locks after SEL_REST_MS of rest */
    uint32_t piece_at, genre_at;       /* the bar a locked choice comes in on (sel_land_bar); 0 while it is not locked */
    uint8_t shift_hint;                /* SEL held alone: its hint shown this hold */
    uint8_t scm, scm_pg;               /* the shortcut menu (SEL tapped, or held and let go): open until SEL, HOME or any button; SELECT turns its pages */
    uint8_t splash, theme;             /* the boot cards are up (2: the HYP-1 card); the theme drawn */
    uint32_t boot_t, act_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[3];                   /* what each band shows: redrawn when it changes */
} ui;

static void say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
}
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

int ui_dirty(void) { return project_pending(); }


static const uint8_t KEY_SH[6] = {0, 2, 3, 5, 7, 0};   /* the drop's key change: semitones up (WALK: none) */
#define KEY_WALK 5

static const uint8_t DJ_LEN[5] = {8, 16, 32, 64, 128};
#define DJ_G() (dj_g())
enum { DJ_WAY_FULL, DJ_WAY_SHORT, DJ_WAY_BUILD, DJ_WAY_ON };   /* how a groove ends: see dj_choose */

/* the MOOD macro (the PERFORM screen, the ALGORITHM dial): 0 chill .. 100 peak, 50 leaves the piece as it is. Each setting listed
 * moves by its share of the distance from 50: the engine is given the moved value; the piece (proj.par) and the screens keep their
 * own. SAVE stores the moved values as the piece's and sets the mood back to 50. A setting turned by hand while the mood is off 50
 * is moved the same way. A style may add a row of its own (presets: copy.mood, en_style_mood): one parameter and its swing. */
static const struct {
    uint8_t p;
    int8_t d;                                  /* the change at 0 (minus this) and at 100 (plus this) */
} MOOD[] = {{P_AC_DENS, 30}, {P_AC_CUT, 25}, {P_LANE_LVL(3), 25}, {P_LANE_LVL(4), 20}, {P_LANE_LVL(5), 25}, {P_BRIGHT, 20},
            {P_CM_DENS, 25}, {P_CM_LVL, 20}, {P_CM_DEC, -15}, {P_DR_CUT, 20},  {P_DRIVE, 20},  {P_REVERB, -15},     {P_ECHO, -10},        {P_EVOLVE, 20},       {P_PULSE, 10}};
#define NMOOD (int)(sizeof MOOD / sizeof MOOD[0])
