/* SPDX-License-Identifier: GPL-3.0-only */
/* wander.c: The change routine FLIP and CHANGE share: the pressing (the piece's seeds) and wander (knobs gliding to new places). */
#ifndef APP_WANDER_H
#define APP_WANDER_H

static void stir_in(void);
static uint32_t root_seed(uint32_t label, uint32_t clock);
static uint64_t climb64(uint32_t label);
static uint32_t climb(uint32_t label);
static void climb_engine(uint32_t label, int clock);
static void press(uint64_t p);
static uint64_t saved_pressing(void);
static void piece_press(uint32_t label, int clock);
static void play_seed(void);
static int32_t enc_read(int role);
static uint32_t w_rnd(void);
static int composer_off(void);
static int w_cat(void);
static int w_range(int i, int base, int *lo, int *hi);
static int w_bounce(int v, int lo, int hi);
static int w_knob_val(int i, int base);
static void w_move(int i, int span, int home);
static int w_part_of(int p);
static int w_in_hand(int p);
static int w_free(int i);
static int w_span(int i, int pct);
static int wander_val(int p, int v);
static void wander_release(int p);
static void wander_send(int p);
static void trk_send(void);
static void wander_state_clear(int mask);
static int piece_cued(void);
static void label_show(void);
static void flip_note(const char *what, const char *to);
static void wander_fire(void);
static int w_index(int p);
static void seq_set(int s, int v, int part);
static void change_seq_restore(void);
static int lane_move(void);
static void line_move(int pluck);
static void space_move(void);
static int accent_move(void);
static void flip_seq_move(int k);

#endif
