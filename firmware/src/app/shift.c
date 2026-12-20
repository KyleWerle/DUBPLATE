/* SPDX-License-Identifier: GPL-3.0-only */
/* SEL held: the shifted keys and the effects pages. Part of the unity build: ui.c includes it. */
/* ------------------------------------------------------------- shift --- */
static void pat_name(int i, char *t)            /* "PATTERN 3" */
{
    const char *p = "PATTERN ";
    while (*p)
        *t++ = *p++;
    *t++ = (char)('1' + i);
    *t = 0;
}

/* the order the dial and SEL + FX walk the settings pages in (their numbers stay: the scopes and the keys use them): Talk and Wah beside the phaser and flanger */
static const uint8_t FX_ORDER[] = {1, 2, 3, 20, 21, 4, 5, 6, 7, 8, 9, 10, 11, 22, 12, 13, 14, 15, 16, 17, 18, 23, 24, 25, 19};   /* (22: the Repeat page, with the beat effects; 23: USB & MIDI, 24: CHANGE and 25: KEYS, with the settings) */
_Static_assert(sizeof FXP / sizeof FXP[0] == NFXP && sizeof FX_ORDER == NFXP, "NFXP counts the settings pages, and the walk takes each once");
static int fx_pos(int pg)                       /* where a page is in the walk (0 ..), -1: none */
{
    int i;
    for (i = 0; i < NFXP; i++)
        if (FX_ORDER[i] == pg)
            return i;
    return -1;
}
static int fx_page_of(int fx)                   /* the edit page (1 ..) of an effect, 0: it has none */
{
    int p;
    if (fx == FX_GATE16 || fx == FX_GATE8)
        fx = FX_GATEX;
    if ((fx >= FX_RPT2 && fx <= FX_RPT32) || fx == FX_RPT8T || fx == FX_RPT16T)   /* the eight repeats share one page */
        fx = FX_RPT2;
    for (p = 0; p < NFXP; p++)
        if (FXP[p].bit == fx)
            return p + 1;
    return 0;
}
static int fx_key_page(int key)                 /* the edit page of the effect a key plays (in this bank), 0: none */
{
    const int fx = KEY_FX[fx_bank][key];
    return fx == FX_FLEX ? 19 : fx == FX_NONE ? 0 : fx_page_of(fx);
}
static void shift_key(int key)                  /* a key pressed with SEL held */
{
    char t[16];
    int i;
    if (ui.fx_menu && !ui.fx_page) {             /* in the FX menu: SEL + a key opens that effect's settings page */
        const int fx = KEY_FX[fx_bank][key];
        int pg = fx_key_page(key);
        if (fx == FX_FLEX)
            ui.flex_last = FLEX_PAT[key];
        if (pg) {
            ui.fx_page = (uint8_t)pg;
            say(FXP[pg - 1].name, "SETTINGS");
        } else {
            say(fx == FX_NONE ? "NO EFFECT" : fx == FX_FLEX ? FLEX_LABEL[FLEX_PAT[key]] : FX_LABEL[fx], "HAS NO SETTINGS");
        }
        return;
    }
    if (ui.view != V_SEQ)
        return;
    for (i = 0; i < EN_NPAT; i++)
        if (WHITE_KEY[i] == key) {               /* the sequencer, white 1-6: the pattern it edits (and plays, on the bar) */
            if (!ui.pat_rev)
                ui.pat_rev = (uint8_t)(proj.par[P_PATTERN] + 1);   /* (a tap keeps it; held, it plays only while down: the key's release says which) */
            ui.pat_key = (int8_t)key;
            ui.pat_held = (uint8_t)i;
            ui.pat_up = 0;
            ui.pat_t = plat_ms();
            knob_set(P_PATTERN, i);
            pat_name(i, t);
            say(t, en_playing && en_pat_now != i ? "NEXT BAR" : 0);
            return;
        }
    for (i = 0; i < EN_NPAT; i++)
        if (BLACK_KEY[i] == key) {               /* the sequencer, black 1-6: the pattern copied there */
            int from = seq_pat(), l;
            if (i == from) {
                say("THAT'S THIS", "PATTERN");
                return;
            }
            for (l = 0; l < EN_NLANE; l++)
                en_pats[i][l] = en_pats[from][l];
            roll_keep(i);
            pat_name(i, t);
            say("COPIED TO", t);
            return;
        }
}

