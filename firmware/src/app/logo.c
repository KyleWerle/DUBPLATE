/* SPDX-License-Identifier: GPL-3.0-only */
/* The logo and the screen saver. Part of the unity build: ui.c includes it. */
/* THE LOGO: the wrong count symbol, drawn from its pieces' shapes (logo_data.h, from assets/branding/wrong-count.svg) at any size, so it
 * costs no bitmap. The screensaver shows it with DUBPLATE under it; the boot card's title shows it beside DUBPLATE. */
#include "../resources/logo_data.h"

#define LOGO_SPAN 92.0f                          /* the symbol's drawn box in its units: the outer red piece reaches 45 from the centre */
#define LOGO_RED RGB(215, 25, 38)                /* the logo's red */
#define SAVER_LOGO_PX 100                        /* the screensaver's symbol, pixels */

static int logo_piece_at(float x, float y)       /* the piece under a point (the symbol's units, from its centre): its index, or -1 */
{
    const float r2 = x * x + y * y;
    int i;
    for (i = 0; i < LOGO_NPIECE; i++) {
        const logo_piece_t *p = &LOGO_PIECES[i];
        if (r2 >= p->r_in * p->r_in && r2 < p->r_out * p->r_out && p->e0x * y - p->e0y * x >= 0.0f && x * p->e1y - y * p->e1x >= 0.0f)
            return i;
    }
    return -1;
}

static void draw_logo(int32_t x0, int32_t y0, int32_t px, uint16_t ink, uint16_t red)   /* the symbol in a px box at x0, y0, over the canvas */
{
    const float k = LOGO_SPAN / (float)px, c = LOGO_SPAN * 0.5f;
    int32_t x, y;
    for (y = 0; y < px; y++)
        for (x = 0; x < px; x++) {
            int s, n_ink = 0, n_red = 0;
            for (s = 0; s < 4; s++) {            /* four samples a pixel: the arcs' edges shade into what lies under them */
                const int i = logo_piece_at(((float)x + 0.25f + 0.5f * (float)(s & 1)) * k - c, ((float)y + 0.25f + 0.5f * (float)(s >> 1)) * k - c);
                if (i >= 0 && LOGO_PIECES[i].red)
                    n_red++;
                else if (i >= 0)
                    n_ink++;
            }
            if (n_ink + n_red)
                px_blend(x0 + x, y0 + y, n_red > n_ink ? red : ink, (uint32_t)(n_ink + n_red) * 4u);
        }
}

static void draw_saver(void)
{
    const uint16_t ink = mix(K_BG, K_TEXT, 8), red = mix(K_BG, LOGO_RED, 12);   /* the logo's ink and red, dimmed */
    cv_begin(240, 144, K_BG);
    draw_logo((240 - SAVER_LOGO_PX) / 2, 0, SAVER_LOGO_PX, ink, red);
    text_c(120, SAVER_LOGO_PX + 6, &FONT_L, "DUBPLATE", ink);
    cv_blit(0, 48);
}

/* the screensaver (STAGE page): left alone while playing, the screen goes dark with the logo on it (the keys' light show too, if Lights is on);
 * any key, button or dial turn brings the page back (that touch only wakes it) */
static void saver_tick(void)
{
    static const uint32_t MS[4] = {0u, 60000u, 180000u, 600000u};
    const uint32_t now = plat_ms(), last = ui.act_t > ui.turn_t ? ui.act_t : ui.turn_t;
    if (ui.saver_on) {
        if (last > ui.saver_t || !en_playing) {
            ui.saver_on = 0;
            ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;   /* the page, its header and knobs, redrawn */
            lcd_fill(0, 0, 240, 240, K_BG);
        }
        return;
    }
    if (ui.saver && ui.saver < 4 && en_playing && !ui.fx_menu && !ui.help && !ui.btn && !ui.keys && now - last >= MS[ui.saver]) {
        ui.saver_on = 1;
        ui.saver_t = now;
        lcd_fill(0, 0, 240, 240, K_BG);
        draw_saver();
    }
}

