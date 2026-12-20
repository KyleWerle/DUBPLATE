/* SPDX-License-Identifier: GPL-3.0-only */
/* draw/canvas.c: Drawing helpers: discs, frames, text, blends, the style's colour. */
#ifndef APP_DRAW_CANVAS_H
#define APP_DRAW_CANVAS_H

static void band_blit(uint32_t y);
static uint32_t hash(uint32_t h, uint32_t v);
static uint32_t noise(uint32_t h, uint32_t v);
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c);
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c);
static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
static void cv_frame_closing(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
static void cv_segs(int32_t x, int32_t y, int n, int32_t h, int lit, int end, uint16_t on, uint16_t off);
static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c);
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a);
static void caps(char *d, const char *s, int n);
static uint16_t mix(uint16_t a, uint16_t b, int t);
static int q16(float x);

#endif
