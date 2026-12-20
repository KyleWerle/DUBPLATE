/* SPDX-License-Identifier: GPL-3.0-only */
/* choice.c: A choice while playing: a style or piece browsed, then locked to land on a bar. */
#ifndef APP_CHOICE_H
#define APP_CHOICE_H

static uint32_t sel_land_bar(void);
static int sel_due(uint32_t at);
static int sel_bars_left(uint32_t at);
static int sel_take(void);
static int style_ahead(void);
static void genre_goto(int g);

#endif
