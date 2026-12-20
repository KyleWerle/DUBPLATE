/* SPDX-License-Identifier: GPL-3.0-only */
/* mix.c: The mix: a piece or style change played as a DJ's mix, a style group at a time on phrase lines. */
#ifndef APP_MIX_H
#define APP_MIX_H

typedef struct { uint8_t span, bars, blen; } mx_shape_t;

static int mixing(void);
static int mx_style(void);
static const char *now_name(void);
static int mx_open_to(int dj);
static uint32_t mx_tracks(unsigned groups);
static uint16_t mx_shared(void);
static void mx_plan(void);
static void mx_snap_send(void);
static void mx_bring(unsigned groups);
static void mx_land(void);
static int mx_jumps(int t0, int t1);
static mx_shape_t mx_shape(int t0, int t1, int span, int bars);
static int mx_tempo_now(void);
static void mx_start_g(int g, int to, int span, int bars, int dj);
static void mx_start(int to, int span, int bars, int dj);
static void mx_retarget_now(int to);
static void mx_retarget(int to);
static void mx_cue(int to, int bars);
static void mx_style_retarget(int g);
static void mx_style_cue(int g, int bars);
static void mx_rec(int part);
static uint16_t mx_col(void);
static void mx_key_name(char *t);
static int mx_start_at(void);
static int mx_flip(void);
static void mx_cut(void);
static void mx_tag(char *t);
static void mx_tick(void);

#endif
