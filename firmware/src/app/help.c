/* SPDX-License-Identifier: GPL-3.0-only */
/* The help cards: a button held alone says what it does. Part of the unity build: ui.c includes it. */
/* HELP CARDS (X0X's): hold one button alone for HELP_HOLD and a card says what it does. A key, a
 * turn or another button puts it away; letting go after its card does nothing else. The buttons whose
 * hold means something else (HOME, PLAY, SEL, SEQ, SAVE, FX, REC) have no card: the shortcut menu (SEL) lists those. */
static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0)
            ui.help = 0;
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys)
        return;
    if (btn == 1u << B_HOME && !(ui.btn_used & btn) && now - ui.down_t[B_HOME] >= 700u && (int32_t)(ui.turn_t - ui.down_t[B_HOME]) <= 0) {   /* HOME held: the settings */
        int p;
        for (p = 0; p < NFXP; p++)
            if (FXP[p].name[0] == 'S' && FXP[p].name[1] == 'E' && FXP[p].name[2] == 'T')
                break;
        ui.btn_used |= btn;                      /* its release now does nothing */
        ui.fx_menu = 1;
        ui.fx_page = (uint8_t)(p < NFXP ? p + 1 : 1);
        say("SETTINGS", "ADVANCED PAGES");
        return;
    }
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && i != B_HOME && i != B_PLAY && i != B_SEL && i != B_FX && i != B_SAVE && i != B_SEQ && i != B_REC &&
            !(ui.btn_used & btn) && now - ui.down_t[i] >= HELP_HOLD && (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                  /* its release now does nothing */
        }
}

