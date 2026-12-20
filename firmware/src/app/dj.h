/* SPDX-License-Identifier: GPL-3.0-only */
/* dj.c: The auto-DJ: each groove's length and ending, its fills, the next piece and the mix into it (mix.c). */
#ifndef APP_DJ_H
#define APP_DJ_H

static int dj_fill(int kick_out, int edge);
static void fill_ask(int kind);
static int dj_rand(int n);
static void dj_roll_rounds(void);
static int dj_part_at(int n, int g);
static void dj_choose(int g, int must_break);
static void sec_ask(int cmd);
static void dj_next_part(void);
static void dj_arc(void);
static int dj_next_piece(void);
static void dj_walk_root(int was, uint16_t pool);
static void dj_mix_plan(int g);
static mx_shape_t dj_mix_shape(void);
static void dj_mix(int g);
static void dj_groove_start(int rounds);
static void dj_bar(void);
static void dj_tick(void);
static void key_tick(void);
static int dj_g(void);
static int dj_shape_now(void);
static int dj_break_len(int g);
static int dj_break_bars(void);
static int dj_mix_due(void);
static int dj_groove_end(int g);
static int dj_full_bars(int blen, int pb);
static void dj_switch(int on);

#endif
