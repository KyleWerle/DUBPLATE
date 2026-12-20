/* SPDX-License-Identifier: GPL-3.0-only */
/* pool.c: The pool: the notes of the scale and the style's sounds, a style or piece picked (also from the browser). */
#ifndef APP_POOL_H
#define APP_POOL_H

static void toggle_note(int pc);
static void set_mode(int m);
static const char *piece_title(void);
static void set_piece(int i);
static void sel_note(uint32_t a, uint32_t b);
static void fxs_put(int i, int v);
static void genre_fx(int g);
static void genre_set(int g);
static int pool_count(uint32_t p);
static int sound_root(void);
static uint32_t pool_abs(void);
static const char *mode_name(void);
static const char *mode_short(int m, uint32_t pool);
static int pool_size(int p);
static int sound_from_pool(int p, int cur, uint32_t r);

#endif
