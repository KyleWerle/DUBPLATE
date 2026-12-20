/* SPDX-License-Identifier: GPL-3.0-only */
/* The boot card: the needle drop (boot.c). Part of the unity build: ui.c includes it. */
/* THE BOOT CARD: the needle drop. DUBPLATE in big letters over a turntable at night (boot.c), the lamp's light in the
 * style's colour; at the bottom the style stamped, the piece, its key and tempo, and the piece's title in marker. While
 * the piece loads (CUEING) the record comes up to speed and the arm swings in and hovers; at the load's end it lowers
 * onto the record. The white keys light one by one as it loads. Then it waits on PLAY TO DROP until the card's time is
 * up. PLAY drops the needle (the music starts); any other button or key goes straight to the UI, stopped. */
#include "boot.c"

#define DROP_LOAD 3u                             /* the record is at speed and the needle down at 3/4 of the card */
#define DROP_OF 4u
#define DROP_TEXT_X 228                          /* the bottom lines' right edge */

static void drop_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* text over the picture: a dark shadow under it */
{
    cv_text(x + 1, y + 1, f, s, boot_pal[0]);
    cv_text(x, y, f, s, c);
}

#define TITLE_LOGO_PX 30                         /* the symbol beside the title: about 1.5 times the letters' cap height, as the logo draws it */
#define TITLE_GAP 6                              /* between the symbol and DUBPLATE */
#define TITLE_TEXT_Y 9                           /* DUBPLATE's top; the symbol is centred on its capitals */

static void draw_drop_title(int32_t y)          /* the logo: the symbol and DUBPLATE in the stencil, in the logo's ink and red over a dark shadow; the version */
{
    static const char VER[] = "V" EN_VERSION;
    const int32_t w = TITLE_LOGO_PX + TITLE_GAP + text_w(&FONT_M, "DUBPLATE"), x = (240 - w) / 2, tx = x + TITLE_LOGO_PX + TITLE_GAP;
    const int32_t ly = y + TITLE_TEXT_Y + 11 - TITLE_LOGO_PX / 2;
    draw_logo(x + 2, ly + 2, TITLE_LOGO_PX, boot_pal[0], boot_pal[0]);
    draw_logo(x, ly, TITLE_LOGO_PX, K_TEXT, LOGO_RED);
    cv_text(tx + 2, y + TITLE_TEXT_Y + 2, &FONT_M, "DUBPLATE", boot_pal[0]);
    cv_text(tx, y + TITLE_TEXT_Y, &FONT_M, "DUBPLATE", K_TEXT);
    drop_text(236 - text_w(&FONT_XS, VER), y + 40, &FONT_XS, VER, boot_pal[BOOT_NCOL - 2]);
}

static void draw_load_line(int32_t y, int ready, uint32_t t)   /* what loads: the style stamped, the piece, its key, its tempo; CUEING; the title */
{
    const char *sty = en_genre_name(proj.genre), *cue = ready ? "PLAY TO DROP" : "CUEING";
    char info[32];
    int32_t sw, w, x;
    int n = 0, j;
    for (j = 0; now_name()[j]; j++)
        info[n++] = now_name()[j];
    info[n++] = ' ', info[n++] = ' ';
    for (j = 0; EN_NOTE_NAME[proj.par[P_ROOT]][j]; j++)
        info[n++] = EN_NOTE_NAME[proj.par[P_ROOT]][j];
    info[n++] = ' ';
    for (j = 0; mode_name()[j] && n < 20; j++)
        info[n++] = mode_name()[j];
    info[n++] = ' ', info[n++] = ' ';
    itoa_u((uint32_t)proj.par[P_TEMPO], info + n);
    while (info[n])
        n++;
    info[n++] = ' ', info[n++] = 'B', info[n++] = 'P', info[n++] = 'M', info[n] = 0;
    sw = text_w(&FONT_XS, sty) + 6;
    w = sw + 8 + text_w(&FONT_XS, info);
    x = DROP_TEXT_X - w;                         /* the style rubber-stamped in its colour, then the rest */
    cv_frame(x, y, sw, 13, STYLE_COL);
    cv_text(x + 3, y, &FONT_XS, sty, STYLE_COL);
    drop_text(x + sw + 8, y, &FONT_XS, info, K_TEXT);
    if (!ready || (t / 300u) % 2u == 0u)         /* PLAY blinks with it */
        drop_text(DROP_TEXT_X - text_w(&FONT_XS, cue), y + 15, &FONT_XS, cue, ready ? RGB(61, 255, 110) : K_DIM);
    drop_text(DROP_TEXT_X - text_w(&FONT_MK, piece_title()), y + 31, &FONT_MK, piece_title(), K_TEXT);
}

static void draw_card(uint32_t t)                /* the whole card at t ms into it, in two bands */
{
    const uint32_t load_ms = ui_splash_ms * DROP_LOAD / DROP_OF;
    const int arm = boot_arm_frame(t, load_ms);
    boot_mote_t dust[BOOT_NDUST], dots[BOOT_STROBE_N + 1];
    int nd, ns, band;
    boot_light();
    nd = boot_dust(dust, (float)t * 0.001f);
    ns = boot_strobe(dots, (float)t * 0.001f, (float)load_ms * (0.7f * 0.001f));   /* at speed before the arm lowers */
    for (band = 0; band < 2; band++) {
        cv_begin(240, BOOT_BAND * 2, K_BG);
        boot_picture(band * BOOT_BAND, arm, dots, ns, dust, nd);
        if (band == 0)
            draw_drop_title(0);
        else
            draw_load_line(176 - BOOT_BAND * 2, t >= load_ms, t);
        cv_blit(0, (uint32_t)(band * BOOT_BAND * 2));
    }
}

static void draw_splash(void)
{
    draw_card(0);
    ui.splash = 2;
}

static void splash_tick(void)                    /* the needle drop: the whole card every frame */
{
    const uint32_t t = plat_ms() - ui.boot_t, load_ms = ui_splash_ms * DROP_LOAD / DROP_OF;
    const int ready = t >= load_ms;
    uint32_t n = ready ? 16u : t * 16u / (load_ms + 1u), k = 0, i;
    ui.splash = 2;
    draw_card(t);
    for (i = 0; i < n; i++)
        k |= 1u << WHITE_KEY[i];
    plat_glow(1);
    plat_leds(ready && (t / 300u) % 2u == 0u ? 1u << B_PLAY : 0u, k);   /* PLAY blinks once it is ready */
}

