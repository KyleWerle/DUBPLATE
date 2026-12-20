/* SPDX-License-Identifier: GPL-3.0-only */
/* logo.c: The logo and the screen saver. */
#ifndef APP_LOGO_H
#define APP_LOGO_H

static int logo_piece_at(float x, float y);
static void draw_logo(int32_t x0, int32_t y0, int32_t px, uint16_t ink, uint16_t red);
static void draw_saver(void);
static void saver_tick(void);

#endif
