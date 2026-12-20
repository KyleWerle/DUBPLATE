/* SPDX-License-Identifier: GPL-3.0-only */
/* HYP-1 UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   SELECT         the pages, in order
 *   HOME           Play (tempo, mix, the part the keys play, style); again, PERFORM, the auto-DJ's panel (on,
 *                  the groove's length, how much changes, how big the breakdown); again, Play. Held: the settings
 *   ENV            Pad, then Pad env, Pad LFO, Chords (each press the next)
 *   LFO            Bass, then Bass filter, Bass env, Bass LFO, Bass line
 *   EDIT           Acid, then Acid env, Acid line, Acid answer, Acid steps
 *   ARP            Pluck, then Pluck 2, Deja vu, Pluck steps
 *   SEQ            Drums, then Links, Kit ...; held, the sequencer (six lanes, sixteen steps)
 *   GLO            Global (root, scale, tune, chord length); Mixer and Space are on the SELECT dial only.
 *                  On Global, SAVE stores the piece as it is (patterns and all); held, the piece goes
 *                  back to its factory settings and out of the store. Held: the mixer on the keys (white
 *                  keys mute, black keys solo, G5 tap tempo)
 *   KNOB 1-4       the page's four values (in the sequencer: the lane's level, tune, decay; the pattern)
 *   FX             the effects menu, on and off: while it is on, each key is an effect while held.
 *                  SAVE held is lock mode: each key tapped locks its effect on (or, locked, off again),
 *                  one at a time or together; keys held as SAVE goes down lock too. A locked effect's
 *                  key tapped (no SAVE) turns that one off; closing FX lets them all go. SAVE tapped
 *                  alone still steps the sections
 *   SAVE           tapped: the next section on the ring (INTRO, A, B, C, BREAK, BUILD, DROP, OUTRO), on the next bar;
 *                  held: a map on the keys, the white keys the sections (and THIN), the black keys the fills and the specials
 *                  (on Global: the piece stored, above)
 *   OCT- / OCT+    the octave (3 down .. 3 up) of the voice whose page it is (pad, drone, acid); on any
 *                  other page, the whole song's; in the sequencer, the lane
 *   keys           the scale (each adds or removes its note); in the sequencer, the sixteen white keys
 *                  (the lower row) are the lane's steps: lit where it hits, tapped to turn a hit on or off
 *   SEL            shift, held: ALGORITHM the sound of the part on screen (on the drums' pages the kit); an FX
 *                  key, its settings; in the sequencer, white keys 1-6 the pattern, black keys 1-6 copy the
 *                  pattern there, OCT- clears the drum's lane, OCT+ puts back the piece's own. Tapped: the shortcuts
 *   PLAY           play / stop         REC  FREEZE       F#5  FLIP
 *   ALGORITHM      the mood (0 chill .. 100 peak) on every page; the scale is on Global
 *   PRESETS        the piece (01 .. 10); while playing, on the next bar
 *
 * Each piece has its own settings and six drum patterns. Power-on starts on a piece at random, as it was
 * stored, or its factory settings nudged a little if it never was (project_start). A store is written
 * at once (store_now: playing, the music hushes around the write); the theme, Tune and MIDI out two
 * seconds after a change. */
#include "../dsp/fastmath.h"

#include "pages.h"
#include "state.h"
#include "wander.h"
#include "flip.h"
#include "change.h"
#include "knobs.h"
#include "mix.h"
#include "dj.h"
#include "pool.h"
#include "choice.h"
#include "kit.h"
#include "shift.h"
#include "buttons.h"
#include "help.h"
#include "remote.h"
#include "input.h"
#include "draw/canvas.h"
#include "draw/header.h"
#include "draw/pages.h"
#include "draw/scope.h"
#include "play.h"
#include "scene.h"
#include "rec.h"
#include "draw/main.h"
#include "jam.h"
#include "arp.h"
#include "keys.h"
#include "takes.h"
#include "logo.h"
#include "settings.h"
#include "card.h"
#include "boot.h"

#include "pages.c"
#include "state.c"
#include "wander.c"
#include "flip.c"
#include "change.c"
#include "knobs.c"
#include "dj.c"
#include "pool.c"
#include "choice.c"
#include "kit.c"
#include "shift.c"
#include "buttons.c"
#include "help.c"
#include "remote.c"
#include "input.c"
#include "draw/canvas.c"
#include "draw/header.c"
#include "draw/pages.c"
#include "draw/scope.c"

#include "play.c"
#include "rec.c"


#include "draw/main.c"
#include "jam.c"
#include "arp.c"
#include "keys.c"
#include "takes.c"
#include "logo.c"
#include "settings.c"
#include "card.c"
void ui_init(void)
{
    if (rm.on)
        en_mute(0);
    memset(&rm, 0, sizeof rm);
    memset(&ui, 0, sizeof ui);
    rs_state = 0;
    ui.pat_key = -1;                             /* (no pattern key held) */
    ui.mix = 50;                                 /* (the full mix: the engine starts there) */
    ui.gr_all = 50;
    {   /* the effects' settings start at the engine's defaults; the gate at its first pattern, on the synths */
        int i;
        for (i = 0; i < EN_NFXS; i++)
            ui.fxs[i] = (uint8_t)EN_FXS_DEF[i];
        ui.gx_pat = GX_PRE[0].pat;
        ui.gx_preset = 0;
        ui.gx_tgt = 0;
        ui.ch_snd = 3, ui.ch_drum = 2, ui.ch_parts = 1, ui.ch_fx = 1;   /* CHANGE may swap sounds and move knobs on, drum patterns with rolls, sit parts out, and from 75 add effects */
        wander_state_clear(15);
        ui.dj_on = 1;                          /* the auto-DJ: on from the first boot, 16 bars of groove, a half-length breakdown, a fill before it */
        ui.dj_len = 1;
        ui.dj_shape = 50;
        ui.mood = 50;                          /* the mood macro: the middle leaves the piece as it is */
        ui.jam_oct = 2;                        /* the keys: octave 0 */
        ui.arp_dk = 1, ui.arp_lv = 1, ui.arp_tn = 1;          /* the arp's own voice (Sound: with the line until chosen): a medium decay, medium level */
        arp_push();
        ui.arp_rate = 2, ui.arp_range = 1, ui.arp_gate = 2;   /* the arp: 1/16, two octaves, half gate */
        ui.fm_dy = 1;                          /* the DY voices: the human-made set by default */
        en_fm_set_dy(1);
    }
    settings_load();                             /* the effects' and performing settings as you left them */
    voices_load();                               /* and the player's DX7 voices */
    genre_fx(proj.genre);                        /* the style's own effects latched on, as a style change does */
    ui.touched = -1;
    ui.boot_t = plat_ms();
    ui.theme = (uint8_t)proj.par[P_THEME];
    th = &THEMES[ui.theme < EN_NTHEME ? ui.theme : 0];
    ui.splash = ui_splash_ms > 0u;
    if (ui.splash) {
        draw_splash();
    } else {
        lcd_fill(0, 0, 240, 240, K_BG);
        if (!en_playing)
            en_play(1);                          /* it plays from the start */
    }
}

static uint8_t sel_seen = 255;
void ui_frame(void)
{
    if (sel_seen != proj.genre) {
        if (sel_seen != 255)
            sel_note(sel_seen, 0x200u | proj.genre);
        sel_seen = proj.genre;
    }
    if (ui.splash) {
        uint32_t held = plat_buttons() | plat_keys();
        if (plat_ms() - ui.boot_t < ui_splash_ms && !held) {
            splash_tick();
            return;
        }
        ui.splash = 0;                           /* the card's time is up (or skipped): the UI, stopped until PLAY */
        if (plat_buttons() >> B_PLAY & 1u) {    /* PLAY on the card drops the needle (a key only skips it) */
            stir_in();
            play_seed();
            en_play(1);
        }
        ui.btn = plat_buttons();                 /* a press that skipped them does nothing more */
        ui.keys = plat_keys();
        ui.btn_used = ui.btn;
        ui.shift_keys = ui.keys;
        lcd_fill(0, 0, 240, 240, K_BG);
    }
    if (ui.theme != (uint8_t)proj.par[P_THEME]) {    /* a new theme: everything again */
        ui.theme = (uint8_t)proj.par[P_THEME];
        th = &THEMES[ui.theme < EN_NTHEME ? ui.theme : 0];
        ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;
        lcd_fill(0, 0, 240, 240, K_BG);
    }
    store_tick(0);
    climb_tick();
    take_tick();
    roll_tick();
    {   /* drum drift changed the pattern: the knob follows, and says so */
        static uint32_t seen;
        if (en_dd_changes != seen) {
            char t[12] = "PATTERN ";
            seen = en_dd_changes;
            proj.par[P_PATTERN] = (int16_t)en_pat_next;
            t[8] = (char)('1' + en_pat_next % 10u);
            t[9] = 0;
            if (plat_ms() >= ui.msg_until)
                say("DRUM DRIFT", t);
        }
    }
    if (rm.on) {                                 /* remote: the browser's screen, the browser's lights */
        rm_tick();
        if (rm.on) {
            plat_glow(1);
            plat_leds(rm.lit_b, rm.lit_k);
            return;
        }
    }
    input();
    dj_tick();
    mx_tick();
    wander_tick();
    autofx_tick();
    key_tick();
    saver_tick();
    arp_tick();
    {   /* the load: a half that was never rendered (a real dropout) or renders that keep running past their half (the margin is gone) make the engine drop the chorus and hold
         * the DX voices to four, then two, then give up the Echoplex and the vinyl; and it eases back a step after twenty seconds of neither. One step at a time (four seconds
         * after the last on a dropout, ten on the other: a step needs time to show, and the peak of the last second still reads 100 % after one overrun).
         * (A single late render is not a dropout: the next one starts at once. The average CPU and the peaks are not the gauge: they sit high in the heavy pieces.) */
        static uint32_t calm_t, step_t, last_xr, last_late, win_t, win_n;
        const uint32_t now = plat_ms(), xr = plat_xruns(), lt = plat_late();
        const int lost = xr != last_xr;
        win_n += lt - last_late;
        last_xr = xr;
        last_late = lt;
        if (!en_playing) {
            calm_t = step_t = win_t = now;
            win_n = 0;
        } else {
            if (now - win_t > 10000u) {             /* the late renders of the last ten seconds */
                win_t = now;
                win_n = 0;
            }
            if (lost || win_n >= 6u) {
                calm_t = now;
                if (en_shed_level < 3 && now - step_t > (lost ? 4000u : 10000u)) {
                    en_shed(en_shed_level + 1);
                    step_t = now;
                    win_n = 0;
                }
            } else if (now - calm_t > 20000u && en_shed_level > 0) {
                en_shed(en_shed_level - 1);
                calm_t = now;
            }
        }
    }
    if (!ui.rec_keys) {                           /* REC: the playhead's timing, for the nearest sixteenth */
        ui.jst_rec = 0;
    } else {
        const int part = rec_part();
        const uint8_t pos = part == JV_DRUMS || part == JV_BASS || part == JV_PAD ? en_drum_pos : ui.jst_line ? en_acid_pos : en_cm_pos;   /* (the bass and the pad write on the drums' grid) */
        if (pos != ui.jst_pos) {
            const uint32_t t = plat_ms();
            if (t - ui.jst_pt < 2000u)
                ui.jst_dt = t - ui.jst_pt;
            ui.jst_pt = t;
            ui.jst_pos = pos;
        }
    }
    autosave();
    if (!ui.saver_on) {                          /* (the screensaver: the screen dark) */
        draw_header();
        draw_main();
        draw_knobs();
    }
    leds();
    ui.frame++;
}

void ui_input_only(void)
{
    if (rm.on)
        rm_tick();
    else
        input();
}
