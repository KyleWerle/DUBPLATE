/* SPDX-License-Identifier: GPL-3.0-only */
/* scene.c: The styles' scenes, drawn from runs in flash. */
#ifndef APP_SCENE_H
#define APP_SCENE_H

typedef struct {
    float t;                                   /* seconds (wrapping hourly) */
    float beat, in_beat, in_bar;               /* beats since the start, and how far into the beat and the bar */
    int bar, playing;
} scn_clock_t;
/* rain on standing water, in perspective: per drops a beat, each ring growing for life of them; far rings (near y0,
 * the horizon) small and faint, near ones wide; the ring lit toward col. inside: where a ring may show (0: anywhere) */
typedef struct {
    int per, life;
    float x, w, y, h, horizon, depth;
    uint16_t col;
    int (*inside)(float x, float y);
} scn_rain_t;
/* DRILL's snow: a few flecks at three depths, in screen pixels. Far ones are single pixels, faint and slow; near ones
 * are 3 pixels across, bright and quick, and blow a little to the left. A fleck catches the light where it passes
 * through the glow of the street lamp, its pool on the pavement, the lit window or the transom over the door: it
 * brightens and takes on the light's colour. Everywhere else it stays a dim cold white, over the dark too. */
typedef struct {
    uint8_t n;                                 /* how many flecks */
    uint8_t size;                              /* pixels across: 1, 2, or 3 (a plus) */
    float fall, fall_spread;                   /* pixels a second, and how much more for some */
    float sway, drift;                         /* side to side, pixels; blown left, pixels a second */
    float dark_a, lit_a;                       /* how strong, in the dark and full in a light */
} scn_flecks_t;
typedef struct {
    float x, y, rx, ry;                        /* the glow's centre and reach, scene cells */
    uint16_t col;
} scn_glow_t;
typedef struct { uint8_t top0, top1, left0, left1, right0, right1; } scn_arch_t;   /* a TRACE arch's lit bands: its top's rows, its posts' columns */

static void scn_clock(scn_clock_t *c);
static float scn_rnd(uint32_t n);
static void scn_row(int y, uint8_t *out);
static void scn_row_at(int y, int32_t cy);
static void scn_picture(void);
static void scn_columns(int g, int c0, int c1, int32_t x_at, int32_t y0);
static int scn_light(int c);
static float scn_wrap01(float v);
static int scn_in(float x, float y);
static void scn_put(float x, float y, uint16_t c);
static void scn_tint(float x, float y, uint16_t c, float a);
static void scn_wobble(int x0, int x1, int y0, int y1, float t, float speed);
static void scn_ripples(const scn_clock_t *c, const scn_rain_t *r);
static void scn_heavy(const scn_clock_t *c);
static void scn_minimal(const scn_clock_t *c);
static int scn_ghost_glass(float x, float y);
static void scn_ghost(const scn_clock_t *c);
static void scn_footwork(const scn_clock_t *c);
static void scn_dancer(int move, int frame);
static void scn_battle(const scn_clock_t *c);
static float scn_drill_glow(float x, float y, uint16_t *col);
static void scn_snow(const scn_clock_t *c, const scn_flecks_t *L, uint32_t seed);
static void scn_drill(const scn_clock_t *c);
static void scn_atmos(const scn_clock_t *c);
static void scn_grime(const scn_clock_t *c);
static void scn_daybreak(const scn_clock_t *c);
static int scn_roots_water(float x, float y);
static void scn_roots(const scn_clock_t *c);
static void scn_updraft(const scn_clock_t *c);
static float scn_mid(uint8_t a, uint8_t b);
static float scn_arch_at(int k);
static void scn_tint_px(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, float a);
static int32_t scn_px(float v);
static void scn_line(float x0, float y0, float x1, float y1, uint16_t c, float a);
static void scn_trace_line(int n, uint16_t c, float a);
static int scn_reflect(int top);
static void scn_trace_lit(const float *lit, uint16_t c);
static void scn_ping(float u, uint16_t c);
static void scn_bracket(const scn_clock_t *c, float a);
static void scn_trace(const scn_clock_t *c);
static void draw_scene_of(int g, int32_t y0, int dim);
static void draw_scene(int32_t y0, int dim);

#endif
