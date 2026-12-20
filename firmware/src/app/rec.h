/* SPDX-License-Identifier: GPL-3.0-only */
/* rec.c: The take's screen: the recorded line, its ruler and its parts. */
#ifndef APP_REC_H
#define APP_REC_H

static uint16_t jv_col(int part);
static int take_len(int part);
static int take_pos(int part);
static int take_mine(int part, int s);
static int take_note(int part, int s, int *row);
static int take_hold(int part, int s);
static int take_root_row(int part, int r);
static int32_t take_x(int s, int len, int32_t x0, int32_t w);
static uint32_t take_sig(void);
static void take_ruler(int32_t y, int len, int pos, int32_t x0, int32_t w);
static void take_title(int32_t y, int part, const char *right);
static const char *take_does(int part);
static void take_count(int32_t y, int part);
static void take_roll(int32_t y, int part);
static void take_drums(int32_t y);
static void deg_name(int d, char *nm);
static void take_chords(int32_t y);
static void draw_take(int32_t y);
static void draw_take_band(void);
static void draw_parts_row(int32_t y);

#endif
