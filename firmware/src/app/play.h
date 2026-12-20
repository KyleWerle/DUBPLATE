/* SPDX-License-Identifier: GPL-3.0-only */
/* play.c: The Play screen: the route, the section row, the scene, the meter, PERFORM. */
#ifndef APP_PLAY_H
#define APP_PLAY_H

typedef struct {
    int16_t at;                                /* bars from the start of this bar */
    uint8_t kind;                              /* the section that starts there: PS_* */
} station_t;
typedef struct {
    int8_t rel;                                /* bars from the start of this bar: 0 playing now, 1 on the next bar line */
    uint8_t kind;                              /* PF_* */
    const char *name;
} pf_item_t;

static int32_t isqrt(int32_t v);
static void cv_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c);
static void cv_tint(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int t);
static int span_stations(station_t *s, int from, mx_shape_t sh);
static int mix_stations(station_t *s);
static int play_stations(station_t *s);
static void append(char *t, int *j, const char *q);
static void plan_bar(const station_t *st, int n, int now, int32_t y, int32_t x0);
static int draw_rail(int32_t y);
static void draw_section_row(int plan);
static void draw_chord_sign(int32_t y0);
static int om_seg(float db);
static void draw_out_meter(int32_t y);
static void draw_backdrop(void);
static void draw_crate(void);
static int32_t isqrt_i(int32_t v);
static void lb_disc(int32_t cx, int32_t cy, int32_t r, int32_t sx, uint16_t c);
static void lb_grooves(int32_t cx, int32_t cy, int32_t r0, int32_t r1, int32_t sx, int dir);
static int lb_lines(const char *s, char ln[2][24]);
static void draw_label_cue(int32_t cy);
static void draw_label(void);
static void draw_flip_card(void);
static void draw_play(void);
static int32_t text_ring(int32_t x, int32_t y, const char *s, uint16_t c);
static void rect_ring(int32_t x, int32_t y, int32_t w, int32_t h);
static uint16_t pf_col(int kind);
static uint16_t sec_text_col(int k);
static int pf_items(pf_item_t *it);
static int32_t pf_x(int bars);
static void pf_slant(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c);
static void pf_junction(int32_t y);
static int32_t pf_junction_key(int32_t y, int32_t below);
static void pf_route(void);
static void pf_mixer(void);
static void pf_fx(void);
static void pf_mood(void);
static void draw_perf(void);

#endif
