/* SPDX-License-Identifier: GPL-3.0-only */
/* THE SCENES: each style's picture, drawn across the Play screen under its top row (PL_SCN_Y), and the one thing in it that moves with
 * the music. Part of the unity build, included by play.c.
 *
 * A picture is 120 x 65 cells of 2 x 2 pixels in 16 colours, kept in flash as runs (scenes_data.h, written by
 * tools/art/scene_c.py from the UX board), and unpacked straight into the canvas: no copy of it in RAM. The moving
 * things draw over it in cells. Where one needs to know what lies under it (a light's colour, a reflection), it
 * unpacks the rows it needs, one at a time.
 *
 * The picture never moves. The beat shows inside it: rain on the water, the tube light stuttering, the train's
 * windows, the dancer, the snow, the glints, the pirate signal, the sensor sweeping the tunnel. */

#include "../resources/scenes_data.h"

static int scn_g;                              /* the scene being drawn */
static int32_t scn_y0;                         /* the canvas row its top is on */
static const uint16_t *scn_pal;                /* its colours: the style's, or a darkened copy */


static void scn_clock(scn_clock_t *c)         /* the beat between the engine's sixteenths: from when the last one came, at the tempo */
{
    static uint32_t seen = 0xFFFFFFFFu, at;
    const uint32_t now = plat_ms(), s = en_bars;
    const int bpm = en_par_now(P_TEMPO) > 20 ? en_par_now(P_TEMPO) : 120;
    float frac;
    if (s != seen)
        seen = s, at = now;
    frac = en_playing ? fm_clampf((float)(now - at) * (float)bpm * (1.0f / 15000.0f), 0.0f, 0.999f) : 0.0f;
    c->t = (float)(now % 3600000u) * 0.001f;
    c->playing = en_playing;
    c->beat = en_playing ? ((float)s + frac) * 0.25f : 0.0f;
    c->bar = (int)(c->beat * 0.25f);
    c->in_beat = c->beat - (float)(int)c->beat;
    c->in_bar = (c->beat - (float)(c->bar * 4)) * 0.25f;
}

static float scn_rnd(uint32_t n)               /* a number 0..1 for n, the same every frame */
{
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 668265261u;
    n ^= n >> 15;
    return (float)(n >> 8) * (1.0f / 16777216.0f);
}

/* ------------------------------------------------------------- the picture --- */
static void scn_row(int y, uint8_t *out)       /* one row's colours */
{
    const uint8_t *r = SCN_RUNS + SCN_START[scn_g] + SCN_ROW[scn_g * SCN_H + y];
    int x = 0;
    while (x < SCN_W) {
        int n = (*r >> 4) + 1;
        const uint8_t c = *r++ & 15u;
        while (n-- && x < SCN_W)
            out[x++] = c;
    }
}

static void scn_row_at(int y, int32_t cy)      /* scene row y, drawn at canvas row cy */
{
    const uint16_t *P = scn_pal;
    const uint8_t *r = SCN_RUNS + SCN_START[scn_g] + SCN_ROW[scn_g * SCN_H + y];
    int x = 0;
    while (x < SCN_W) {
        const int n = (*r >> 4) + 1;
        cv_rect(x * 2, cy, n * 2, 2, P[*r & 15u]);
        x += n, r++;
    }
}

static void scn_picture(void)
{
    int y;
    for (y = 0; y < SCN_H; y++)
        scn_row_at(y, scn_y0 + y * 2);
}

static void scn_columns(int g, int c0, int c1, int32_t x_at, int32_t y0)   /* columns c0..c1 of style g's scene, drawn from canvas x x_at (the style picker's slivers) */
{
    const int keep = scn_g;
    uint8_t row[SCN_W];
    int x, y;
    scn_g = g;
    for (y = 0; y < SCN_H; y++) {
        scn_row(y, row);
        for (x = c0; x < c1; x++)
            cv_rect(x_at + (x - c0) * 2, y0 + y * 2, 2, 2, SCN_PAL[g][row[x]]);
    }
    scn_g = keep;
}

static int scn_light(int c) { return SCN_LIGHTS[scn_g] >> c & 1; }
static float scn_wrap01(float v) { return v - fm_floorf(v); }

/* ------------------------------------------------------------- drawing in cells --- */
static int scn_in(float x, float y) { return x >= 0.0f && y >= 0.0f && x < (float)SCN_W && y < (float)SCN_H; }
static void scn_put(float x, float y, uint16_t c)
{
    if (scn_in(x, y))
        cv_rect((int32_t)x * 2, scn_y0 + (int32_t)y * 2, 2, 2, c);
}
static void scn_tint(float x, float y, uint16_t c, float a)   /* what is there, a of the way to c */
{
    const int t = (int)(a * 16.0f + 0.5f);
    if (t > 0 && scn_in(x, y))
        cv_tint((int32_t)x * 2, scn_y0 + (int32_t)y * 2, 2, 2, c, t > 16 ? 16 : t);
}

static void scn_wobble(int x0, int x1, int y0, int y1, float t, float speed)   /* a reflection in water broken up: each row taken from a cell or two aside, more toward the viewer */
{
    uint8_t row[SCN_W];
    int x, y;
    for (y = y0; y < y1; y++) {
        const float near = (float)(y - y0) / (float)(y1 - y0), w = fm_sinf(t * speed + (float)y * 1.3f) * (0.4f + near * 1.2f);
        const int sh = (int)(w + (w < 0.0f ? -0.5f : 0.5f));
        if (!sh)
            continue;
        scn_row(y, row);
        for (x = x0; x < x1; x++) {
            const int k = x + sh < 0 ? 0 : x + sh >= SCN_W ? SCN_W - 1 : x + sh;
            scn_put((float)x, (float)y, SCN_PAL[scn_g][row[k]]);
        }
    }
}

static void scn_ripples(const scn_clock_t *c, const scn_rain_t *r)
{
    int k, a;
    for (k = 0; k < r->life; k++) {
        const int s = (int)(c->beat * (float)r->per) - k;
        const float age = (c->beat * (float)r->per - (float)s) / (float)r->life;
        const float px = r->x + scn_rnd((uint32_t)s * 7u + 1u) * r->w, q = scn_rnd((uint32_t)s * 7u + 2u);
        const float py = r->y + (q + fm_sqrtf(q)) * 0.5f * r->h;   /* (more of them near the horizon) */
        const float near = fm_clampf((py - r->horizon) / r->depth, 0.15f, 1.0f), rad = 0.3f + age * 4.5f * near;
        const int n = rad * 9.0f > 8.0f ? (int)(rad * 9.0f) : 8;
        for (a = 0; a < n; a++) {
            const float th = (float)a * (FM_TWO_PI / (float)n), x = px + fm_cosf(th) * rad, y = py + fm_sinf(th) * rad * 0.28f;
            if (!r->inside || r->inside(x, y))
                scn_tint(x, y, r->col, 0.5f * (1.0f - age) * (0.3f + 0.5f * near));
        }
    }
}

/* ------------------------------------------------------------- what moves, a style each --- */
static void scn_heavy(const scn_clock_t *c)   /* rain at three depths: far past the deck, the lamp's reflection, the puddle */
{
    static const scn_rain_t R = {16, 6, 42.0f, 76.0f, 51.0f, 13.0f, 48.0f, 16.0f, RGB(255, 186, 96), 0};
    int k;
    for (k = 0; k < 30; k++) {                 /* far: single points, fainter higher up where they are further away */
        const float y = scn_wrap01((c->t * (34.0f + scn_rnd((uint32_t)k) * 12.0f) + scn_rnd((uint32_t)k * 11u + 2u) * 56.0f) / 56.0f) * 56.0f - 4.0f;
        const float x = 96.0f + scn_rnd((uint32_t)k * 11u + 1u) * 24.0f - y * 0.1f;
        scn_tint(x, y, RGB(190, 190, 160), 0.1f + 0.16f * fm_maxf(0.0f, y) / 50.0f);
    }
    scn_wobble(99, 113, 51, 64, c->t, 4.0f);
    if (c->playing)
        scn_ripples(c, &R);
}

static void scn_minimal(const scn_clock_t *c)   /* the tube stutters on the beat every second bar, and everything it lights with it */
{
    static const float K[5] = {0.7f, 0.1f, 0.6f, 0.0f, 0.5f};
    uint8_t row[SCN_W];
    float k;
    int x, y;
    if (!c->playing || c->bar % 2 != 1 || c->in_bar >= 0.25f)
        return;
    k = K[(int)(c->in_bar * 20.0f) % 5];
    if (k <= 0.0f)
        return;
    for (y = 26; y < SCN_H; y++) {
        scn_row(y, row);
        for (x = 76; x < SCN_W; x++)
            if (row[x] >= 12 || (row[x] >= 7 && x >= 82))   /* the tube, the door's lit frame, the spill on the floor */
                scn_tint((float)x, (float)y, RGB(0, 0, 0), k * (row[x] >= 12 ? 1.0f : 0.6f));
    }
}

static int scn_ghost_glass(float x, float y)   /* inside the bus window: right of its frame, above the sill, off the pillar */
{
    return x > 33.0f && y < 57.0f + (x - 43.0f) * 0.04f && fm_fabsf(x - (110.0f - y * 0.19f)) > 1.5f;
}
static void scn_ghost(const scn_clock_t *c)   /* the shelter's light rippling in the wet street; a few drops sliding down the glass */
{
    static const scn_rain_t R = {8, 4, 64.0f, 46.0f, 49.0f, 7.0f, 46.0f, 12.0f, RGB(255, 196, 130), scn_ghost_glass};
    uint8_t row[SCN_W];
    int k, j;
    scn_wobble(72, 100, 49, 57, c->t, 3.0f);
    if (c->playing)
        scn_ripples(c, &R);
    for (k = 0; k < 7; k++) {
        const float sp = 1.2f + scn_rnd((uint32_t)k * 17u) * 1.6f;
        const float y = scn_wrap01((c->t * sp + scn_rnd((uint32_t)k * 17u + 1u) * 62.0f) / 62.0f) * 62.0f - 4.0f;
        const float x0 = 38.0f + scn_rnd((uint32_t)k * 17u + 2u) * 60.0f, ph = (float)k * 2.0f;
        float x;
        for (j = 1; j < 9; j++) {              /* the trail, fading behind it */
            const float yy = y - (float)j, xx = x0 + fm_sinf(yy * 0.35f + ph) * 1.2f;
            if (scn_ghost_glass(xx, yy))
                scn_tint(xx, yy, RGB(175, 180, 225), 0.14f * (1.0f - (float)j / 9.0f));
        }
        x = x0 + fm_sinf(y * 0.35f + ph) * 1.2f;
        if (!scn_ghost_glass(x, y) || !scn_ghost_glass(x, y + 1.0f) || y < 3.0f)
            continue;
        scn_row((int)y - 3, row);              /* the drop: the street above seen through it, a dark edge under, a point of light */
        scn_tint(x, y, mix(SCN_PAL[scn_g][row[(int)x]], RGB(175, 180, 225), 5), 0.75f);
        scn_tint(x, y + 1.0f, RGB(0, 0, 0), 0.28f);
        scn_tint(x, y - 0.5f, RGB(225, 225, 245), 0.35f);
    }
}

static void scn_footwork(const scn_clock_t *c)   /* a light running along the train's windows on the sixteenths; the lamp in the wet road */
{
    static const uint8_t WIN[4][4] = {{56, 22, 66, 30}, {66, 16, 77, 24}, {79, 10, 93, 19}, {101, 1, 112, 11}};
    const int lit = c->playing ? (int)(c->beat * 4.0f) % 4 : -1;
    uint8_t row[SCN_W];
    int w, x, y;
    for (w = 0; w < 4; w++)
        for (y = WIN[w][1]; y < WIN[w][3]; y++) {
            scn_row(y, row);
            for (x = WIN[w][0]; x < WIN[w][2]; x++)
                if (scn_light(row[x]))
                    scn_tint((float)x, (float)y, w == lit ? RGB(255, 236, 190) : RGB(0, 0, 0), w == lit ? 0.55f : 0.18f);
        }
    scn_wobble(35, 44, 54, SCN_H, c->t, 3.0f);
}

static void scn_dancer(int move, int frame)    /* one of the dancer's frames over the room, run by run */
{
    const scn_move_t *m = &SCN_MOVE[move];
    const uint8_t *r = SCN_DANCE + SCN_FRAME[m->first + frame];
    int y;
    for (y = 0; y < m->h; y++) {
        int x = 0;
        while (x < m->w) {
            const int n = (*r >> 4) + 1, c = *r++ & 15;
            if (c != SCN_CLEAR)
                cv_rect((m->x + x) * 2, scn_y0 + (m->y + y) * 2, n * 2, 2, scn_pal[c]);
            x += n;
        }
    }
}

/* the dancer (battle-timing.md): standing while stopped; playing, the hop a bar at a time from the first downbeat, the ginga
 * once in the last bar of each four-bar phrase, then the hop again. Each frame holds for its own share of the bar (SCN_MOVE's
 * at), read from the bar's phase, so a late screen refresh never delays the bar line. */
static void scn_battle(const scn_clock_t *c)
{
    const scn_move_t *m;
    int move, f = 0;
    if (!c->playing) {
        scn_dancer(SCN_MV_IDLE, 0);
        return;
    }
    move = (c->bar & 3) == 3 ? SCN_MV_GINGA : SCN_MV_HOP;
    m = &SCN_MOVE[move];
    while (f + 1 < m->n && c->in_bar * 256.0f >= (float)m->at[f + 1])
        f++;
    scn_dancer(move, f);
}


static const scn_glow_t SCN_DRILL_GLOW[5] = {
    {109.0f, 16.0f, 15.0f, 13.0f, RGB(255, 236, 196)},   /* the lamp's head */
    {105.0f, 30.0f, 11.0f, 10.0f, RGB(245, 236, 210)},   /* under it, falling toward the pavement */
    {101.0f, 43.0f, 15.0f, 6.0f, RGB(225, 234, 255)},    /* its pool on the pavement */
    {54.0f, 22.0f, 9.0f, 10.0f, RGB(255, 186, 104)},     /* the lit window */
    {39.0f, 17.0f, 5.0f, 4.0f, RGB(255, 186, 104)},      /* the transom over the door */
};

static float scn_drill_glow(float x, float y, uint16_t *col)   /* how lit cell (x, y) is, 0..1, and by which light */
{
    float best = 0.0f;
    int i;
    for (i = 0; i < 5; i++) {
        const scn_glow_t *g = &SCN_DRILL_GLOW[i];
        const float dx = (x - g->x) / g->rx, dy = (y - g->y) / g->ry, v = 1.0f - (dx * dx + dy * dy);
        if (v > best)
            best = v, *col = g->col;
    }
    return best;
}

static void scn_snow(const scn_clock_t *c, const scn_flecks_t *L, uint32_t seed)
{
    const float span = (float)(SCN_H * 2 + 8);             /* a fleck falls past the foot and comes back in above the top */
    int k;
    for (k = 0; k < L->n; k++) {
        const uint32_t s = seed + (uint32_t)k * 7u;
        const float sp = L->fall + scn_rnd(s + 1u) * L->fall_spread;
        const float y = scn_wrap01((c->t * sp + scn_rnd(s + 2u) * span) / span) * span - 4.0f;
        const float x = scn_wrap01((scn_rnd(s + 3u) * (float)(SCN_W * 2) - c->t * L->drift) / (float)(SCN_W * 2)) * (float)(SCN_W * 2)
                        + fm_sinf(c->t * (0.6f + scn_rnd(s + 4u)) + (float)k * 2.1f) * L->sway;
        uint16_t lit = RGB(255, 255, 255);
        const float glow = fm_clampf(scn_drill_glow(x * 0.5f, y * 0.5f, &lit) * 1.6f, 0.0f, 1.0f);
        const int a = (int)((L->dark_a + (L->lit_a - L->dark_a) * glow) * 16.0f + 0.5f);
        const uint16_t col = mix(RGB(200, 214, 240), lit, (int)(glow * 12.0f));
        const int32_t px = (int32_t)x, py = (int32_t)y;
        if (px < 1 || py < 1 || px >= SCN_W * 2 - 1 || py >= SCN_H * 2 - 1)
            continue;
        if (L->size == 3) {
            cv_tint(px - 1, scn_y0 + py, 3, 1, col, a);
            cv_tint(px, scn_y0 + py - 1, 1, 1, col, a);
            cv_tint(px, scn_y0 + py + 1, 1, 1, col, a);
        } else {
            cv_tint(px, scn_y0 + py, L->size, L->size, col, a);
        }
    }
}

static void scn_drill(const scn_clock_t *c)   /* snow between the parked cars: a few flecks at three depths, catching the lights */
{
    static const scn_flecks_t SNOW_FAR = {12, 1, 7.0f, 4.0f, 1.0f, 1.0f, 0.22f, 0.55f};
    static const scn_flecks_t SNOW_MID = {7, 2, 17.0f, 7.0f, 3.0f, 3.0f, 0.38f, 0.8f};
    static const scn_flecks_t SNOW_NEAR = {4, 3, 42.0f, 14.0f, 6.0f, 9.0f, 0.55f, 0.95f};
    scn_snow(c, &SNOW_FAR, 100u);
    scn_snow(c, &SNOW_MID, 300u);
    scn_snow(c, &SNOW_NEAR, 500u);
}

static void scn_atmos(const scn_clock_t *c)   /* the glints on the lake, the skyline's windows */
{
    static const uint8_t G[2][3] = {{35, 51, 50}, {76, 92, 52}};
    const uint16_t bright = SCN_PAL[scn_g][15];
    int g, x, k;
    for (g = 0; g < 2; g++)
        for (x = G[g][0]; x < G[g][1]; x++)
            if (fm_sinf((float)x * 0.8f - c->t * 1.6f) > 0.35f)
                scn_tint((float)x, (float)G[g][2], bright, 0.6f);
    for (k = 0; k < 4; k++) {
        const uint32_t s = (uint32_t)c->beat * 4u + (uint32_t)k;
        scn_tint(scn_rnd(s) * 25.0f, 42.0f + scn_rnd(s + 9u) * 5.0f, RGB(255, 230, 170), 0.8f);
    }
}

static void scn_grime(const scn_clock_t *c)   /* the aerial's red light on the beat, the pirate signal going out */
{
    static const float TIP_X = 60.0f, TIP_Y = 21.0f;    /* the light on the aerial's tip: two cells */
    const uint16_t lit = c->in_beat < 0.5f || !c->playing ? RGB(255, 40, 40) : RGB(70, 18, 18);   /* (the picture's own red is the lit one) */
    int a;
    float r;
    scn_put(TIP_X, TIP_Y, lit);
    scn_put(TIP_X + 1.0f, TIP_Y, lit);
    if (!c->playing)
        return;
    r = 3.0f + c->in_beat * 26.0f;
    for (a = 0; a < 48; a++) {                 /* the upper half of a ring, fading as it grows into the open sky */
        const float th = FM_PI + (float)a * (FM_PI / 48.0f);
        scn_tint(TIP_X + 0.5f + fm_cosf(th) * r, TIP_Y + 0.5f + fm_sinf(th) * r * 0.8f, RGB(57, 255, 106), 0.55f * (1.0f - c->in_beat));
    }
}

static void scn_daybreak(const scn_clock_t *c)   /* the sun's path breaking up on the lake; glints on it, wider toward the shore */
{
    static const float SUN_X = 23.0f, HORIZON = 36.0f, DEPTH = 18.0f;
    const uint16_t bright = SCN_PAL[scn_g][15];
    int k;
    scn_wobble(10, 36, 36, 44, c->t, 2.0f);
    if (!c->playing)
        return;
    for (k = 0; k < 5; k++) {
        const uint32_t s = (uint32_t)c->beat * 5u + (uint32_t)k;
        const float near = scn_rnd(s), y = HORIZON + near * DEPTH;
        const float x = SUN_X + (scn_rnd(s + 7u) - 0.5f) * (6.0f + near * 22.0f);
        scn_tint(x, y, bright, 0.7f * (1.0f - c->in_beat));
    }
}

/* ROOTS's canal: the water lies right of the lock gate and under both walls' feet, which run down to the near corners */
static int scn_roots_water(float x, float y)
{
    return x > 22.5f && y > 33.0f && y > 39.0f - (x - 23.0f) * 0.4f && y > 33.0f + (x - 50.0f) * 0.1f;
}

/* the teal lamp's reflection breaking up on the canal, a slow ripple out from the gate, a drip from the moss now and then. Depth as the
 * eye sees the water: toward the horizon small and faint, toward the viewer wider and brighter. */
static void scn_roots(const scn_clock_t *c)
{
    static const float LAMP_X = 74.5f, REFL_Y = 37.0f, HORIZON = 33.0f, DEPTH = 32.0f, GATE_X = 22.0f, GATE_Y = 50.0f;
    static const float DRIP[3][3] = {{28.0f, 36.0f, 39.0f}, {85.0f, 35.0f, 37.0f}, {112.0f, 36.0f, 40.0f}};   /* a moss tip: x, its foot, where it lands */
    const uint16_t lamp = SCN_PAL[scn_g][15], sheen = SCN_PAL[scn_g][14];
    const uint32_t slot = (uint32_t)(c->t * (1.0f / 2.3f));
    const float drip = c->t * (1.0f / 2.3f) - (float)slot;
    int k, a;
    scn_wobble(68, 82, 37, 47, c->t, 2.0f);
    if (scn_rnd(slot * 3u + 11u) < 0.5f) {      /* a drip: it swells on the moss, falls, and rings on the water */
        const float *d = DRIP[(int)(scn_rnd(slot * 3u + 12u) * 2.99f)];
        const float near = fm_clampf((d[2] - HORIZON) / 8.0f, 0.3f, 1.0f);
        if (drip < 0.3f)
            scn_tint(d[0], d[1], sheen, drip * 1.6f);
        else if (drip < 0.42f)
            scn_tint(d[0], d[1] + (d[2] - d[1]) * (drip - 0.3f) * (drip - 0.3f) * 69.0f, sheen, 0.55f);
        else
            for (a = 0; a < 12; a++) {
                const float age = (drip - 0.42f) * 1.72f, rad = 0.8f + fm_sqrtf(age) * 3.0f * near, th = (float)a * (FM_TWO_PI / 12.0f);
                scn_tint(d[0] + fm_cosf(th) * rad, d[2] + fm_sinf(th) * rad * 0.3f, sheen, 0.4f * (1.0f - age) * near);
            }
    }
    if (!c->playing)
        return;
    for (k = 0; k < 5; k++) {                   /* the reflection breaking up on the beat: dashes under the lamp, longer and wider toward the viewer */
        const uint32_t s = (uint32_t)c->beat * 5u + (uint32_t)k;
        const float near = scn_rnd(s), y = REFL_Y + near * 14.0f;
        const float x = LAMP_X + (scn_rnd(s + 7u) - 0.5f) * (3.0f + near * 12.0f);
        const int len = 1 + (int)(near * 3.0f);
        for (a = 0; a < len; a++)
            scn_tint(x + (float)a, y, lamp, (0.25f + 0.5f * near) * (1.0f - c->in_beat));
    }
    for (k = 0; k < 2; k++) {                   /* the ripple: a ring a bar from the gate's foot, out over two bars */
        const float age = (c->beat * 0.25f - (float)(c->bar - k)) * 0.5f, r = 2.0f + age * 56.0f;
        const int n = 16 + (int)(r * 2.0f);
        for (a = 0; a < n; a++) {
            const float th = -0.5f * FM_PI + (float)a * (FM_PI / (float)(n - 1)), x = GATE_X + fm_cosf(th) * r, y = GATE_Y + fm_sinf(th) * r * 0.3f;
            const float near = fm_clampf((y - HORIZON) / DEPTH, 0.0f, 1.0f), lit = 0.4f * (1.0f - age) * near * (0.6f + 0.4f * (1.0f - c->in_beat));
            if (!scn_roots_water(x, y))
                continue;
            scn_tint(x, y, sheen, lit);
            if (near > 0.6f)                    /* the near side two cells deep */
                scn_tint(x, y + 1.0f, sheen, lit * 0.5f);
        }
    }
}

/* UPDRAFT's sea of cloud swaying under the balcony: each row of sky and cloud slides a cell or a few to and fro over 32 beats, the
 * rows a little behind one another so the crests roll; far rows (near the horizon) move one cell, near rows three. Only sky and
 * cloud cells move and only into sky and cloud, so the tower and the rail stay where they are drawn. */
static void scn_updraft(const scn_clock_t *c)
{
    static const int HORIZON = 27;
    static const uint16_t SKY_CLOUD = 1u << 4 | 1u << 6 | 1u << 8 | 1u << 11 | 1u << 13 | 1u << 14 | 1u << 15;   /* palette indices */
    uint8_t row[SCN_W];
    int x, y;
    if (!c->playing)
        return;
    for (y = HORIZON; y < SCN_H; y++) {
        const float near = (float)(y - HORIZON) / (float)(SCN_H - HORIZON);
        const float w = fm_sinf(c->beat * (FM_TWO_PI / 32.0f) - (float)y * 0.15f) * (1.0f + near * 2.0f);
        const int sh = (int)(w + (w < 0.0f ? -0.5f : 0.5f));
        if (!sh)
            continue;
        scn_row(y, row);
        for (x = 0; x < SCN_W; x++) {
            const int k = x - sh < 0 ? 0 : x - sh >= SCN_W ? SCN_W - 1 : x - sh;
            if ((SKY_CLOUD >> row[x] & 1u) && (SKY_CLOUD >> row[k] & 1u) && row[k] != row[x])
                scn_put((float)x, (float)y, SCN_PAL[scn_g][row[k]]);
        }
    }
}

/* TRACE's tunnel, measured from the picture by tools/art/trace_geometry.py: the vanishing point, how far the right wall and
 * the ceiling stand per cell of depth (the cells from the vanishing point to the left wall), the water line, and the four
 * arches' lit bands, outer to inner. Coordinates are cells, a cell's centre on its index. */
#define TR_VX 45.4f
#define TR_VY 40.1f
#define TR_RIGHT 1.69f
#define TR_UP 1.12f
#define TR_WATER 44.5f
#define TR_MIRROR 0.4f                           /* the water shows a wall this much of its height (the posts' reflections as drawn) */
#define TR_FOOT 0.6f                             /* the floor under the vanishing point per cell of depth: at the water by the inner arch */
static const scn_arch_t SCN_ARCH[4] = {{4, 5, 12, 14, 98, 103}, {15, 17, 24, 26, 78, 81}, {25, 25, 32, 32, 66, 67}, {32, 33, 38, 38, 59, 59}};
#define TR_NEAR 32.4f                            /* the outer arch's depth */
#define TR_PING0 2.0f                            /* the ping's depth on the beat, and a beat later (past the screen's edges) */
#define TR_PING1 48.0f
#define TR_LIT 0.5f                              /* an arch's band as the ping passes, toward the style's colour */
#define TR_TRACE 0.6f                            /* the trace's lines; its newest starts 1.6 times as strong */
#define TR_HELD 0.3f                             /* the trace and the bracket held while stopped */

static uint8_t scn_trace_n = 16;                 /* the trace's lines drawn so far this bar (stopped: the bar's last, held) */
static uint32_t scn_trace_phrase;                /* the phrase the bracket locked in (stopped: held) */

static float scn_mid(uint8_t a, uint8_t b) { return 0.5f * (float)(a + b); }
static float scn_arch_at(int k)                  /* when in the beat the ping passes arch k: its depth on the ping's curve */
{
    const float d = TR_VX - scn_mid(SCN_ARCH[k].left0, SCN_ARCH[k].left1);
    return fm_logf(d * (1.0f / TR_PING0)) / fm_logf(TR_PING1 / TR_PING0);
}

static void scn_tint_px(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, float a)   /* a rect of the scene's pixels, a of the way to c */
{
    const int t = (int)(a * 16.0f + 0.5f);
    if (x < 0)
        w += x, x = 0;
    if (y < 0)
        h += y, y = 0;
    if (x + w > SCN_W * 2)
        w = SCN_W * 2 - x;
    if (y + h > SCN_H * 2)
        h = SCN_H * 2 - y;
    if (t > 0 && w > 0 && h > 0)
        cv_tint(x, scn_y0 + y, w, h, c, t > 16 ? 16 : t);
}
static int32_t scn_px(float v) { return (int32_t)fm_floorf(v * 2.0f + 1.0f); }   /* a cell coordinate's pixel */

static void scn_line(float x0, float y0, float x1, float y1, uint16_t c, float a)   /* a pixel-wide line between two cell points */
{
    const int32_t px0 = scn_px(x0), py0 = scn_px(y0), px1 = scn_px(x1), py1 = scn_px(y1);
    const int32_t dx = px1 - px0, dy = py1 - py0, n = dx * dx > dy * dy ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int32_t i;
    if (!dx || !dy) {                            /* level or plumb: one rect */
        scn_tint_px(dx < 0 ? px1 : px0, dy < 0 ? py1 : py0, (dx < 0 ? -dx : dx) + 1, (dy < 0 ? -dy : dy) + 1, c, a);
        return;
    }
    for (i = 0; i <= n; i++)
        scn_tint_px(px0 + dx * i / n, py0 + dy * i / n, 1, 1, c, a);
}

/* the wireframe's sixteen lines, in the order the sweep draws them: on each beat the ping passes the four arches, inner to
 * outer, and each passing draws that arch's left post (the first beat), its top (the second), its right post (the third),
 * or the rails along the ceiling's corners and the water out to it (the fourth) */
static void scn_trace_line(int n, uint16_t c, float a)
{
    const int k = 3 - (n & 3);
    const scn_arch_t *A = &SCN_ARCH[k];
    const float l = scn_mid(A->left0, A->left1), r = scn_mid(A->right0, A->right1), t = scn_mid(A->top0, A->top1);
    float l1, r1, t1;
    switch (n >> 2) {
    case 0:
        scn_line(l, t, l, TR_WATER, c, a);
        return;
    case 1:
        scn_line(l, t, r, t, c, a);
        return;
    case 2:
        scn_line(r, t, r, TR_WATER, c, a);
        return;
    }
    if (k == 3) {                                /* the inner arch: the rails half way on toward the vanishing point */
        l1 = 0.5f * (l + TR_VX), r1 = 0.5f * (r + TR_VX), t1 = 0.5f * (t + TR_VY);
    } else {
        l1 = scn_mid(A[1].left0, A[1].left1), r1 = scn_mid(A[1].right0, A[1].right1), t1 = scn_mid(A[1].top0, A[1].top1);
    }
    scn_line(l, t, l1, t1, c, a);
    scn_line(r, t, r1, t1, c, a);
    scn_line(l, TR_WATER, l1, TR_WATER, c, a);
    scn_line(r, TR_WATER, r1, TR_WATER, c, a);
}

static int scn_reflect(int top) { return (int)TR_WATER + 1 + (int)((TR_WATER - (float)top) * TR_MIRROR); }   /* where the water's reflection of a wall from row top ends */
static void scn_trace_lit(const float *lit, uint16_t c)   /* the arches' bands lit, and their posts' reflections in the water; the pipes in front stay dark */
{
    uint8_t row[SCN_W];
    int x, y, k;
    for (y = SCN_ARCH[0].top0; y < scn_reflect(SCN_ARCH[0].top0); y++) {   /* (the outer arch reaches highest and lowest) */
        scn_row(y, row);
        for (k = 0; k < 4; k++) {
            const scn_arch_t *A = &SCN_ARCH[k];
            const float a = y > (int)TR_WATER ? lit[k] * 0.4f : lit[k];   /* (the reflection dimmer, as the picture draws it) */
            if (lit[k] <= 0.03f || y < A->top0 || y >= scn_reflect(A->top0))
                continue;
            if (y <= A->top1) {
                for (x = A->left0; x <= A->right1; x++)
                    if (row[x] >= 2)
                        scn_tint((float)x, (float)y, c, a);
                continue;
            }
            for (x = A->left0; x <= A->left1; x++)
                if (row[x] >= 2)
                    scn_tint((float)x, (float)y, c, a);
            for (x = A->right0; x <= A->right1; x++)
                if (row[x] >= 2)
                    scn_tint((float)x, (float)y, c, a);
        }
    }
}

static void scn_ping(float u, uint16_t c)        /* the ping u of a beat out from the vanishing point: a ring on the tunnel's walls, its reflection under it */
{
    const float d = TR_PING0 * fm_expf(u * fm_logf(TR_PING1 / TR_PING0));
    const float l = TR_VX - d, r = TR_VX + d * TR_RIGHT, t = TR_VY - d * TR_UP, b = fm_minf(TR_WATER, TR_VY + d * TR_FOOT);
    const float a = fm_clampf(u * 12.0f, 0.0f, 1.0f) * (0.4f + 0.5f * fm_clampf(d / TR_NEAR, 0.0f, 1.0f));
    scn_line(l, t, r, t, c, a);
    scn_line(l, t, l, b, c, a);
    scn_line(r, t, r, b, c, a);
    if (b < TR_WATER) {                          /* deep in, under the water's line: closed */
        scn_line(l, b, r, b, c, a);
    } else {                                     /* out at the walls: the water shows it, shorter and dimmer */
        const float rb = TR_WATER + (TR_WATER - t) * TR_MIRROR;
        scn_line(l, TR_WATER + 0.5f, l, rb, c, a * 0.35f);
        scn_line(r, TR_WATER + 0.5f, r, rb, c, a * 0.35f);
        scn_line(l, rb, r, rb, c, a * 0.35f);
    }
}

/* the IFF bracket: a return deep in the tunnel, a new one each phrase. Through the phrase's first beat it searches, a sixteenth at a
 * time closing in, the readout running; then it holds, the return's range beside it. */
static void scn_bracket(const scn_clock_t *c, float a)
{
    static const float SPOT[3][2] = {{42.0f, 40.0f}, {52.5f, 41.0f}, {47.0f, 42.5f}};   /* clear of the chord's sign over the tunnel */
    const uint16_t col = STYLE_ACC[scn_g];
    const float *s = SPOT[scn_trace_phrase % 3u];
    const int step = c->playing && (c->bar & 3) == 0 ? (int)(c->in_bar * 16.0f) : 4;
    const uint32_t seed = scn_trace_phrase * 8u + (uint32_t)step;
    const float spread = step < 4 ? (float)(4 - step) * 2.5f : 0.0f;
    const float x = s[0] + (scn_rnd(seed) - 0.5f) * spread * 2.0f, y = s[1] + (scn_rnd(seed + 3u) - 0.5f) * spread;
    const int32_t px = scn_px(x), py = scn_px(y), h = 5 + (int32_t)spread;   /* the bracket's half size, pixels */
    const int range = 140 + (int)(scn_rnd(scn_trace_phrase * 8u + 7u) * 260.0f);
    char t[5] = {'R', '-', '-', '-', 0};
    if (step >= 4 || step == 3) {
        const int v = step >= 4 ? range : (int)(scn_rnd(seed + 5u) * 999.0f);
        t[1] = (char)('0' + v / 100), t[2] = (char)('0' + v / 10 % 10), t[3] = (char)('0' + v % 10);
    }
    a *= step < 4 ? 0.6f : 1.0f;
    scn_tint_px(px - h, py - h, 3, 1, col, a), scn_tint_px(px - h, py - h, 1, 3, col, a);
    scn_tint_px(px + h - 2, py - h, 3, 1, col, a), scn_tint_px(px + h, py - h, 1, 3, col, a);
    scn_tint_px(px - h, py + h, 3, 1, col, a), scn_tint_px(px - h, py + h - 2, 1, 3, col, a);
    scn_tint_px(px + h - 2, py + h, 3, 1, col, a), scn_tint_px(px + h, py + h - 2, 1, 3, col, a);
    cv_text(px + h + 4, scn_y0 + py - 6, &FONT_XS, t, mix(RGB(0, 0, 0), col, (int)(a * 16.0f + 0.5f)));
}

/* TRACE: an old sensor tracing the tunnel. On each beat a ping comes out of the vanishing point along the walls, as a ring in
 * perspective (slow far in, quicker as it nears); each arch's band lights as it passes and falls back over the beat. Each passing
 * also draws a line of the sensor's wireframe, so the picture builds over the bar and clears on the downbeat. Stopped, the last
 * trace and the bracket hold, dimmed. */
static void scn_trace(const scn_clock_t *c)
{
    const uint16_t col = STYLE_ACC[scn_g];
    float lit[4];
    int k, n;
    if (!c->playing) {
        for (n = 0; n < scn_trace_n; n++)
            scn_trace_line(n, col, TR_HELD);
        scn_bracket(c, TR_HELD * 2.0f);
        return;
    }
    n = (int)(c->in_bar * 4.0f) * 4;
    for (k = 3; k >= 0; k--) {
        const float at = scn_arch_at(k), age = c->in_beat - at;
        lit[k] = c->beat < at ? 0.0f : TR_LIT * (1.0f - (age < 0.0f ? age + 1.0f : age));
        n += age >= 0.0f;
    }
    scn_trace_lit(lit, col);
    scn_ping(c->in_beat, col);
    for (k = 0; k < n; k++) {
        float age = c->in_beat - scn_arch_at(3 - (k & 3));   /* the newest line fades down to the rest over a sixteenth */
        age += age < 0.0f ? 1.0f : 0.0f;
        scn_trace_line(k, col, k == n - 1 ? TR_TRACE * (1.6f - 0.6f * fm_clampf(age * 4.0f, 0.0f, 1.0f)) : TR_TRACE);
    }
    scn_trace_n = (uint8_t)n;
    scn_trace_phrase = (uint32_t)c->bar >> 2;
    scn_bracket(c, 0.85f);
}

static void (*const SCN_ANIM[])(const scn_clock_t *) = {scn_heavy, scn_minimal, scn_ghost, scn_footwork, scn_battle, scn_drill, scn_atmos, scn_grime,
                                                        scn_daybreak, scn_roots, scn_updraft, scn_trace};
STYLE_ROWS(SCN_ANIM);
STYLE_ROWS(SCN_PAL);
STYLE_ROWS(SCN_LIGHTS);
STYLE_ROWS(SCN_START);
_Static_assert(sizeof SCN_ROW / sizeof SCN_ROW[0] == EN_NGENRE * SCN_H, "SCN_ROW needs every style's rows");

/* the style's scene with its top at canvas row y0; dim: the picture alone at a quarter of its light, its top row
 * carried up to the top of the canvas (behind a page's own graph, whose title sits over that band) */
static void draw_scene_of(int g, int32_t y0, int dim)   /* style g's scene (the picker shows the one coming) */
{
    static uint16_t dark[16];
    scn_clock_t c;
    int32_t cy;
    int i;
    scn_g = g < EN_NGENRE ? g : 0;
    scn_y0 = y0;
    scn_pal = SCN_PAL[scn_g];
    if (dim) {                                 /* the colours darkened, not the pixels: each channel shifted down two bits */
        for (i = 0; i < 16; i++)
            dark[i] = (uint16_t)((SCN_PAL[scn_g][i] >> 2) & 14823u);
        scn_pal = dark;
    }
    scn_picture();
    if (dim) {
        for (cy = 0; cy < y0; cy += 2)
            scn_row_at(0, cy);
        return;
    }
    scn_clock(&c);
    SCN_ANIM[scn_g](&c);
}
static void draw_scene(int32_t y0, int dim) { draw_scene_of(proj.genre, y0, dim); }   /* the style playing */
