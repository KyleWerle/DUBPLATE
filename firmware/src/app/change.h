/* SPDX-License-Identifier: GPL-3.0-only */
/* change.c: CHANGE (PERFORM's third knob, the piece's Evolve): a new section or a new part of the groove on every turn. */
#ifndef APP_CHANGE_H
#define APP_CHANGE_H

static void dv_swap(void);
static int store_val(int p);
static int climb_far(void);
static void climb_tick(void);
static void change_rolls(void);
static int change_amt(void);
static void change_knobs(int amt, int big);
static void change_fx(int big);
static void change_one(void);
static int change_count(int amt, int big);
static void change_turn(int big);
static void wander_bar(void);
static void mood_apply(void);
static void gx_load(int p);
static void gx_step(int s);
static void pieces_bars(int lv, char *b);

#endif
