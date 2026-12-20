/* SPDX-License-Identifier: GPL-3.0-only */
/* flip.c: FLIP (F#5) and the dice: a flip pooled for the next bar, the rolling window that refills the drums' slots. */
#ifndef APP_FLIP_H
#define APP_FLIP_H

static void dice_roll(void);
static void flip_apply(void);
static int dice_key(uint32_t btn);
static void wander_tick(void);
static int mood_move(int p, int v);
static int mood_val(int p, int v);
static void autofx_tick(void);
static void roll_restore(void);
static void roll_keep(int p);
static int roll_free(int p);
static uint32_t roll_open(int p);
static void roll_tick(void);
static void groove_roll(void);
static void blank_drums(void);
static void dv_restore(void);

#endif
