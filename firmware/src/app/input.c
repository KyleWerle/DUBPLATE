/* SPDX-License-Identifier: GPL-3.0-only */
/* The panel read each frame and handed to the modules. Part of the unity build: ui.c includes it. */
#define SCM_N 6
static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    if (btn != ui.btn || keys != ui.keys)        /* a press or a release: its tick into the stir */
        stir_in();
    if (ui.saver_on) {                           /* the screensaver: the touch that wakes it only wakes */
        const uint32_t nb = btn & ~ui.btn, nk = keys & ~ui.keys;
        int r;
        ui.btn_used |= nb;                       /* its button does nothing when let go, nor held */
        ui.shift_keys |= nk;                     /* its key is no note, effect or mute until let go */
        ui.btn = btn;
        ui.keys = keys;
        for (r = 0; r < NE; r++)
            if (enc_read(r))
                ui.turn_t = plat_ms();
        if (nb || nk)
            ui.act_t = plat_ms();
        return;
    }
    if (ui.scm) {                                /* the shortcut menu: SELECT turns the pages, any button closes it (and does nothing else) */
        const uint32_t nb = btn & ~ui.btn, nk = keys & ~ui.keys;
        int r;
        ui.btn_used |= nb;
        ui.shift_keys |= nk;
        ui.btn = btn;
        ui.keys = keys;
        for (r = 0; r < NE; r++) {
            const int32_t d = enc_read(r);
            if (d && r == EN_SELECT) {
                const int n = (int)ui.scm_pg + (d > 0 ? 1 : -1);
                ui.scm_pg = (uint8_t)(n < 0 ? SCM_N - 1 : n >= SCM_N ? 0 : n);
            }
            if (d)
                ui.turn_t = plat_ms();
        }
        if (nb) {
            ui.scm = 0;
            ui.btn_used |= btn;
            ui.sig[1] = 0;
            ui.sig[0] = 0;
        }
        if (nb || nk)
            ui.act_t = plat_ms();
        return;
    }
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (ui.fact_ask_until) {             /* the factory reset asked: SAVE confirms it, any other button drops it */
                const int yes = i == B_SAVE && ui.view == V_GLOBAL && (int32_t)(ui.fact_ask_until - plat_ms()) > 0;
                ui.fact_ask_until = 0;
                if (yes) {
                    ui.btn_used |= m;            /* (not a store, a section or the map) */
                    ui.save_held = 1;
                    ui.save_global = 0;
                    piece_factory();
                    continue;
                }
                say("FACTORY", "CANCELLED");
            }
            if (i == B_SAVE) {
                ui.save_held = 0;
                ui.save_global = 0;
            }
            if (i == B_SAVE && (btn >> B_SEL & 1u) && ui.view != V_GLOBAL && !ui.fx_menu) {   /* SEL + SAVE, anywhere: store the piece */
                ui.btn_used |= m | 1u << B_SEL;  /* (not a section, not the map, and letting go of SEL does nothing) */
                ui.save_held = 1;
                if (mixing())
                    say("NO SAVE", "MIXING");    /* (two pieces play: neither is what SAVE would store) */
                else
                    piece_store();
            }
            if (i == B_SAVE && ui.view == V_GLOBAL && !ui.fx_menu) {   /* Global: store the piece */
                ui.save_global = 1;
                ui.factory_done = 0;
                ui.save_fact = (uint8_t)(btn >> B_SEL & 1u);
                if (ui.save_fact)
                    ui.btn_used |= 1u << B_SEL;       /* SEL as the modifier: letting go of it does nothing */
                ui.btn_used |= m;              /* not a breakdown */
                ui.save_held = 1;              /* nor a drop */
            }
            if (i == B_SEQ)
                ui.seq_held = 0;
#ifndef EN_WEB
            if (i == B_GLO && (btn >> B_SEL & 1u)) {   /* shift: remote, the panel plays the browser (stopped only: it stops the music) */
                if (en_playing) {
                    ui.btn_used |= m | 1u << B_SEL;
                    say("REMOTE", "STOP FIRST");
                } else {
                    rm_enter();
                    return;
                }
            }
#endif
            if (i == B_SEL)
                ui.shift_hint = 0;
            if (i == B_PLAY)                     /* transport on the press */
                button((int)i);
        } else if (i == B_SAVE && ui.save_global) {
            ui.save_global = 0;                /* Global: SAVE let go, the piece stored (unless held to ask for the factory reset) */
            if (!ui.factory_done && mixing())
                say("NO SAVE", "MIXING");
            else if (!ui.factory_done)
                piece_store();
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            if (i == B_SEL) {
                ui.scm = 1;                    /* SEL tapped (or held alone and let go): the shortcut menu, page 1 */
                ui.scm_pg = 0;
                ui.shift_hint = 0;
                ui.sig[1] = 0;
            } else if (i == B_SEQ && ui.view == V_SEQ)
                set_view(V_DRUMS);             /* SEQ tapped in the sequencer: back to Drums */
            else
                button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    ui.shift_keys &= keys;                     /* let go: no longer the shift's */
    if (ui.pat_key >= 0 && !(keys >> ui.pat_key & 1u)) {   /* the pattern key let go: a tap kept its pattern; a hold sends it back, once it has played */
        ui.pat_key = -1;
        if (plat_ms() - ui.pat_t < TAP_MS)
            ui.pat_rev = 0;
        else
            ui.pat_up = 1;
    }
    if ((btn >> B_SAVE & 1u) && !ui.fx_menu && !ui.save_global && (ch & keys & ~ui.shift_keys)) {   /* SAVE held: the keys pressed are the map's */
        const uint32_t p = ch & keys & ~ui.shift_keys;
        ui.shift_keys |= p;
        ui.btn_used |= 1u << B_SAVE;
        ui.save_held = ui.save_map = 1;
        for (i = 0; i < NKEYS; i++)
            if (p >> i & 1u)
                save_key((int)i);
        ch &= ~p;
    }
    if (dice_key(btn) && ((ch & keys) >> DICE_KEY & 1u)) {
        ui.shift_keys |= 1u << DICE_KEY;
        dice_roll();
    }
    if ((btn >> B_SEL & 1u) && (ch & keys)) {  /* SEL held: the keys pressed are the shift's */
        ui.shift_keys |= ch & keys;
        ui.btn_used |= 1u << B_SEL;
        for (i = 0; i < NKEYS; i++)
            if ((ch & keys) >> i & 1u)
                shift_key((int)i);
    }
    if (!(btn >> B_SEL & 1u) && (btn >> B_GLO & 1u) && (ch & keys & ~ui.shift_keys)) {   /* GLO held: the track mix on the keys */
        uint32_t p = ch & keys & ~ui.shift_keys;
        ui.shift_keys |= p;
        ui.btn_used |= 1u << B_GLO;            /* not a trip to the Global page */
        for (i = 0; i < NKEYS; i++)
            if (p >> i & 1u)
                mix_key((int)i);
    }
    if ((btn >> B_GLO & 1u) && !(btn >> B_SEL & 1u) && !(ui.btn_used >> B_GLO & 1u) &&
        plat_ms() - ui.down_t[B_GLO] >= 400u)
        ui.btn_used |= 1u << B_GLO;            /* held for the mix: letting go does nothing either */
    ui.lock_keys &= keys;
    if (!ui.fx_menu || ui.fx_page)
        ui.fx_tap = 0;
    if (ui.fx_menu && !ui.fx_page) {           /* the FX keys: tapped, latched; held, played; a latched one tapped, off */
        const uint32_t down = ch & keys & ~ui.shift_keys, up = ch & ~keys;
        for (i = 0; i < NKEYS; i++) {
            const uint64_t bit = fxbit((int)i);
            if (!bit)
                continue;
            if (down >> i & 1u) {
                ui.fx_open_t = 0;              /* (a key since the menu opened: FX again closes it) */
                if ((ui.fx_lock & bit) && (key_flex((int)i) < 0 || ui.flex_lock == key_flex((int)i))) {   /* (Flex: only the latched pattern's own key) */
                    ui.fx_lock &= ~bit;        /* off at once, and not played while it's held */
                    ui.lock_keys |= 1u << i;
                } else {
                    ui.fx_down_t[i] = plat_ms();
                    ui.fx_tap |= 1u << i;
                    if (fx_key_page((int)i))
                        ui.fx_lastpg = (uint8_t)fx_key_page((int)i);
                }
            }
            if ((up >> i & 1u) && (ui.fx_tap >> i & 1u)) {
                ui.fx_tap &= ~(1u << i);
                if (plat_ms() - ui.fx_down_t[i] < TAP_MS) {
                    ui.fx_lock |= bit;         /* let go quickly: latched */
                    if (key_flex((int)i) >= 0)
                        ui.flex_lock = (uint8_t)key_flex((int)i);
                }
            }
        }
    }    {   /* the effects: each key held while the FX menu is on, and those locked */
        uint64_t m = 0, hand;
        {   /* a Flex Beat one shot is over: a latched pad lets go */
            static uint32_t flx_seen;
            if (en_flx_done != flx_seen) {
                flx_seen = en_flx_done;
                ui.fx_lock &= ~FXB(FX_FLEX);
            }
        }
        m = ui.fx_lock;
        if (ui.fx_menu && ui.fx_page && FXP[ui.fx_page - 1].bit != 63 &&
            (!FXP[ui.fx_page - 1].hold || (keys & ~ui.shift_keys)))   /* an edit page: its effect on, */
            m |= FXB(FXP[ui.fx_page - 1].bit);                                                 /* to be heard as it is edited (a roll or riser: with a key held) */
        {
            uint8_t flxh = 0;                  /* a Flex Beat pad held down by hand (the engine goes on with a one shot while it is) */
            static uint8_t flxh_sent;
            int fsel = (m >> FX_FLEX & 1u) ? ui.flex_lock : -1;   /* the Flex pattern to play: a pad held (the lowest), else the latched one */
            uint32_t bk = 0;
            hand = ui.sp_mask;                 /* a special from SAVE's map, held for its beats; then the keys held */
            if (keys_play())
                for (i = 0; i < 10; i++)
                    if ((keys & ~ui.shift_keys) >> BLACK_KEY[i] & 1u) {
                        hand |= FXB(HOME_FX[i]);
                        bk |= 1u << i;
                    }
            bk_track(bk);
            if (ui.fx_menu && !ui.fx_page) {
                for (i = 0; i < NKEYS; i++)
                    if ((keys & ~ui.shift_keys & ~ui.lock_keys) >> i & 1u) {
                        hand |= fxbit(i);
                        if (key_flex((int)i) >= 0 && !flxh) {
                            ui.flex_last = FLEX_PAT[i];
                            fsel = FLEX_PAT[i];
                            flxh = 1;
                        }
                    }
            }
            if (fsel >= 0 && ((m | hand) >> FX_FLEX & 1u) && fsel != ui.flex_cur) {
                ui.flex_cur = (uint8_t)fsel;
                en_flex_select(fsel);          /* (before the bit goes out) */
            }
            if (flxh != flxh_sent) {
                flxh_sent = flxh;
                en_flx_hold(flxh);
            }
        }
        ui.fx_hand = hand;
        if (hand)
            ui.af_mask = 0;                        /* the player's effect first: CHANGE's own stops while one is held */
        m |= hand;
        m |= ui.af_mask;                           /* Auto FX's, held for a few beats */
        if (m != ui.fx_mask) {
            ui.fx_mask = m;
            en_fx(m);
        }
    }
    if (ui.fx_menu && ui.fx_page == 1)           /* the gate's page: the white keys are the pattern's steps */
        for (i = 0; i < NKEYS; i++)
            if ((ch & keys & ~ui.shift_keys) >> i & 1u) {
                int s;
                for (s = 0; s < 16; s++)
                    if (WHITE_KEY[s] == i)
                        gx_step(s);
            }
    if (!ui.fx_menu)
        for (i = 0; i < NKEYS; i++)
            if ((ch & keys & ~ui.shift_keys) >> i & 1u) {
                if (ui.view == V_SEQ) {          /* the sequencer: a white key is a step */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            step_toggle(s);
                    for (s = 0; s < 7; s++)      /* black 1-6: the lane plays that pattern's, from the next bar; black 7: it follows the piece's again */
                        if (BLACK_KEY[s] == i) {
                            char t[16] = "";
                            int j = 0;
                            const char *q = LANE_SHORT[ui.lane];
                            while (*q)
                                t[j++] = *q++;
                            t[j] = 0;
                            knob_set(P_LSRC + ui.lane, s < 6 ? s + 1 : 0);
                            if (s < 6) {
                                char u[12] = "PATTERN 1";
                                u[8] = (char)('1' + s);
                                say(t, u);
                            } else {
                                say(t, "FOLLOWS THE PIECE");
                            }
                        }
                } else if (ui.view == V_ACSTEP) { /* the Acid steps page: a white key chooses the step */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            ui.astp = (uint8_t)s;
                } else if (ui.view == V_CMSTEP) { /* the Pluck steps page: likewise */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            ui.pstp = (uint8_t)s;
                } else if (ui.view == V_STEPS) { /* the Steps page: a white key chooses the step */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            ui.stp = (uint8_t)s;
                } else {
                    home_down((int)i);
                }
            }
    for (i = 0; i < NKEYS; i++)                  /* the keys let go */
        if (ui.jam_n[i] && !(keys >> i & 1u))
            jam_up((int)i);
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    midi_in();
    if ((btn >> B_SEQ & 1u) && !ui.seq_held && ui.view != V_SEQ && plat_ms() - ui.down_t[B_SEQ] >= SEQ_HOLD) {
        ui.seq_held = 1;                       /* SEQ held: the sequencer */
        ui.btn_used |= 1u << B_SEQ;
        set_view(V_SEQ);
    }
    if ((e = enc_read(EN_SELECT)) != 0) {        /* SELECT: the pages (the steps); with HOME held, the tempo */
        if (!(btn >> B_HOME & 1u) && ui.fx_menu && !ui.fx_page) {   /* the FX keys: the dial is the bank (the effects, the beat effects) (HOME held: the tempo) */
            fx_bank = (uint8_t)(e > 0 ? (fx_bank < 2 ? fx_bank + 1 : 2) : (fx_bank > 0 ? fx_bank - 1 : 0));
            say(fx_bank == 2 ? "FLEX BEAT" : fx_bank ? "BEAT FX" : "FX", "HOLD A KEY");
        } else if (!(btn >> B_HOME & 1u) && ui.fx_menu && ui.fx_page) {   /* the FX edit pages: the dial walks them */
            const int pos = fx_pos(ui.fx_page) + (e > 0 ? 1 : -1);
            if (pos >= 0 && pos < NFXP) {
                ui.fx_page = FX_ORDER[pos];
                say(FXP[ui.fx_page - 1].name, "EDIT");
            }
        } else {
            int v = (ui.view == V_SEQ ? V_DRUMS : ui.view == V_PERF ? V_TEMPO : (int)ui.view) + (e > 0 ? 1 : -1);   /* (out of the sequencer and PERFORM too) */
            while (v >= 0 && v < NDIAL && ((!ui.adv && (v == V_ACANS || v == V_ACSTEP || v == V_CMSTEP || view_adv(v))) || v == V_DDRIFT || v == V_JAM))   /* (Advanced walks every page, including the Acid answer, Acid steps and Pluck steps; the plain walk skips what Jam Steps replaced) */
                v += e > 0 ? 1 : -1;
            if (v >= 0 && v < NDIAL)
                set_view(v);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = enc_read(EN_ALGO)) != 0) {
        if (btn >> B_SEL & 1u) {                      /* shift: the sound of the voice on screen (drums: the kit) */
            ui.btn_used |= 1u << B_SEL;
            shift_sound(e > 0 ? 1 : -1);
        } else {                                      /* the mood, on every page (the scale is on Global) */
            int m = ui.mood + 2 * e;
            char t[8];
            ui.mood = (uint8_t)(m < 0 ? 0 : m > 100 ? 100 : m);
            mood_apply();
            itoa_u(ui.mood, t);
            say("MOOD", t);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = enc_read(EN_PRESET)) != 0) {
        if (en_playing) {                        /* playing: the piece is browsed, then locks and waits for its bar; stopped: at once */
            int t = ((ui.piece_q ? ui.piece_q - 1 : proj.piece) + (e > 0 ? 1 : -1) + NPIECES) % NPIECES;
            char u[12] = "PIECE ";
            caps(u + 6, piece_name(t), 4);
            ui.piece_t = plat_ms(), ui.piece_at = 0;
            if (t == proj.piece && !mx_style()) {   /* (through a style mix the numbers are the new style's pieces) */
                ui.piece_q = 0;
                say(u, "STAYS");
                label_show();                    /* (the piece playing on its label, which then goes) */
            } else {
                if (!piece_cued())
                    label_show();                /* the label comes up with the piece browsed, and stays while it is cued */
                ui.piece_q = (uint8_t)(t + 1);
                say(u, "CUEING");
                ui.msg_until = plat_ms() + 60000u;   /* until it comes */
            }
        } else {
            ui.piece_q = 0;
            set_piece(proj.piece + (e > 0 ? 1 : -1));
        }
        ui.turn_t = plat_ms();
    }
    if (en_playing && ui.genre_q && !ui.genre_at && plat_ms() - ui.genre_t >= SEL_REST_MS) {   /* the style rested on: locked */
        ui.genre_at = sel_land_bar();
        say(en_genre_name(ui.genre_q - 1), "LOCKED");
    }
    if (en_playing && ui.piece_q && !ui.piece_at && plat_ms() - ui.piece_t >= SEL_REST_MS) {   /* the piece rested on: locked */
        char u[12] = "PIECE ";
        caps(u + 6, piece_name(ui.piece_q - 1), 4);
        ui.piece_at = sel_land_bar();
        say(u, "LOCKED");
        ui.msg_until = plat_ms() + 60000u;
    }
    if (en_playing && ui.piece_q && ui.piece_at && !composer_off()) {   /* the composer on: a locked piece mixes in from the next phrase line, over
                                                                         * LENGTH's bars (8 .. MX_HAND_MAX); during a mix, it retargets the mix */
        const int t = ui.piece_q - 1, len = DJ_LEN[ui.dj_len % 5u];
        ui.piece_q = 0, ui.piece_at = 0;
        mx_cue(t, len > MX_HAND_MAX ? MX_HAND_MAX : len);
        if (mixing())
            ui.msg_until = plat_ms() + 1300u;    /* LOCKED a moment, then the header's MIX IN 3 */
    }
    if (en_playing && ui.genre_q && ui.genre_at && !composer_off() && !ui.store_wait) {   /* the composer on: a locked style mixes in (its piece of
                                                                                      * the same number) from the next phrase line, over LENGTH's
                                                                                      * bars; during a mix it retargets the mix */
        const int g = ui.genre_q - 1, len = DJ_LEN[ui.dj_len % 5u];
        ui.genre_q = 0, ui.genre_at = 0;
        crate_until = 0;                        /* (the picker down: the header counts the mix in) */
        mx_style_cue(g, len > MX_HAND_MAX ? MX_HAND_MAX : len);
        if (mixing())
            ui.msg_until = plat_ms() + 1300u;    /* LOCKED a moment, then the header's MIX IN 3 */
    }
    if (ui.genre_q && !mixing() && (!en_playing || sel_due(ui.genre_at))) {   /* the style (and its first piece) on its bar (the composer off, or stopped) */
        const int g = ui.genre_q - 1;
        ui.genre_q = 0;
        ui.genre_at = 0;
        ui.msg_until = crate_until = 0;         /* (genre_set puts the picker up again for the style come) */
        genre_set(g);
    }
    if (ui.piece_q && !mixing() && (!en_playing || sel_due(ui.piece_at))) {   /* the piece on its bar (the composer off, or stopped) */
        const int t = ui.piece_q - 1;
        ui.piece_q = 0;
        ui.piece_at = 0;
        set_piece(t);
    }
    if (ui.fact_ask_until && (int32_t)(ui.fact_ask_until - plat_ms()) <= 0) {
        ui.fact_ask_until = 0;                 /* the question unanswered: nothing changes */
        say("FACTORY", "CANCELLED");
    }
    if ((btn >> B_SEL & 1u) && !(ui.btn_used >> B_SEL & 1u) && !ui.shift_hint &&
        plat_ms() - ui.down_t[B_SEL] >= 400u) {
        ui.shift_hint = 1;                     /* SEL held alone: what the shift does (draw_shift) */
    }
    if (ui.save_global && ui.save_fact && !ui.factory_done && (btn >> B_SAVE & 1u)) {
        uint32_t held = plat_ms() - ui.down_t[B_SAVE];
        if (held >= FACTORY_HOLD) {
            ui.factory_done = 1;
            ui.fact_ask_until = plat_ms() + FACTORY_ASK;
            say("FACTORY?", "SAVE AGAIN: YES");
            ui.msg_until = ui.fact_ask_until;
        } else if (held >= 400u && plat_ms() >= ui.msg_until) {
            say("KEEP HOLDING:", "FACTORY");   /* what holding on does */
            ui.msg_until = ui.down_t[B_SAVE] + FACTORY_HOLD;
        }
    }
    if ((btn >> B_SAVE & 1u) && !ui.save_held && plat_ms() - ui.down_t[B_SAVE] >= MAP_HOLD) {
        ui.save_held = 1;                      /* held: the map (in FX, lock mode: no map, and no step of the ring on letting go) */
        ui.save_map = (uint8_t)!ui.fx_menu;
        ui.btn_used |= 1u << B_SAVE;
    }
    if (!(btn >> B_SAVE & 1u))
        ui.save_map = 0;
    rec_tick(btn);
    if (ui.save_q && en_bars != ui.save_bar)    /* the queued section's bar has come: the engine has it */
        ui.save_q = 0;
    if (ui.sec_ask && (en_bars != ui.sec_ask_bar || !en_playing))
        ui.sec_ask = 0;
    if (ui.sp_mask && (int32_t)(plat_ms() - ui.sp_until) >= 0)
        ui.sp_mask = 0;
    for (i = 0; i < 4; i++)
        if ((e = enc_read(EN_K1 + (int)i)) != 0) {
            if (ui.view == V_SEQ && (btn >> B_SEL & 1u)) {   /* the sequencer's tricks, SEL + a knob: a Euclidean pattern (hits, rotation), the lane's probability and length */
                ui.btn_used |= 1u << B_SEL;
                seq_trick((int)i, e);
                ui.act_t = ui.turn_t = plat_ms();
                continue;
            }
            if (ui.view == V_ACLINE && i == 3 && (btn >> B_SEL & 1u)) {   /* SEL + Mutate: what a mutation changes (all, the notes, the rhythm, the accents) */
                char t[16];
                ui.btn_used |= 1u << B_SEL;
                turn(EN_K1 + (int)i, P_AC_CHG, e);
                knob_text(P_AC_CHG, t);
                say("MUTATES", t);
                ui.act_t = ui.turn_t = plat_ms();
                continue;
            }
            turn(EN_K1 + (int)i, view_knob((int)i), e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    help_tick(btn, keys);
}

