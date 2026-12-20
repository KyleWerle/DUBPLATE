/* SPDX-License-Identifier: GPL-3.0-only */
/* card.c: The boot card: the needle drop (boot.c). */
#ifndef APP_CARD_H
#define APP_CARD_H

static void drop_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c);
static void draw_drop_title(int32_t y);
static void draw_load_line(int32_t y, int ready, uint32_t t);
static void draw_card(uint32_t t);
static void draw_splash(void);
static void splash_tick(void);

#endif
