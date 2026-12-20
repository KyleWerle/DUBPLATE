/* SPDX-License-Identifier: GPL-3.0-only */
/* knobs.c: The knobs' values: which parameter a knob is on a page, its range, its text, a turn. */
#ifndef APP_KNOBS_H
#define APP_KNOBS_H

static int knob_par(int k);
static void as_sync(void);
static int as_kind(int s);
static void as_put(int s, int note, int oct, int kind);
static int knob_get(int k);
static void knob_range(int k, int *lo, int *hi);
static void knob_text(int k, char *b);
static int cm_loop_len(void);
static void ps_hold(int loop);
static void ps_freeze(void);
static void knob_set(int k, int v);
static int32_t accel(int role, int32_t s, int range);
static void turn(int role, int k, int32_t e);
static int view_knob(int i);
static const char *view_label(int i);
static uint8_t *uiv(int i);
static int fxp_get(int k);
static void fxp_range(int k, int *lo, int *hi);
static void fxp_set(int k, int v);
static void fxp_text(int k, char *b);

#endif
