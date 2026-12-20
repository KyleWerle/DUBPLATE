/* SPDX-License-Identifier: GPL-3.0-only */
/* draw/pages.c: The pages' main areas: the sequencer, help, the effects, the save map, shift, the mixer. */
#ifndef APP_DRAW_PAGES_H
#define APP_DRAW_PAGES_H

/* a button's card (help_tick): its name, then what it does, in the main area's place */
#define HELP_LINES 5

static void draw_seq(void);
static int help_lines(int b, const char *l[HELP_LINES]);
static void draw_help(void);
static void draw_fx(void);
static void draw_savemap(void);
static int gx_head(void);
static void draw_fxedit(void);
static int shift_show(void);
static void draw_shift(void);
static void cpu_line(char *c);
static void draw_mix(void);

#endif
