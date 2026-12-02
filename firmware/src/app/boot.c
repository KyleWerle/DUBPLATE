/* SPDX-License-Identifier: GPL-3.0-only */
/* THE BOOT CARD's picture: a turntable at night, seen low over the record, the arm coming in from the upper right.
 * Part of the unity build, included by ui.c.
 *
 * The plate (the turntable without the arm) is 120 x 120 cells of 2 x 2 pixels, kept in flash as runs (boot_data.h,
 * written by tools/art/boot_art.py from assets/startup). The arm is a set of small frames in one box over it: the first half
 * swings it in and holds it hovering while the piece loads, the rest lower it onto the record at the load's end. The
 * screen is drawn in two bands of 60 rows, each unpacked a row at a time, so the light on the record and the dust know
 * what lies under them.
 *
 * Three things move, none of them the picture: the arm, dust drifting through the lamp's light at three depths, and the
 * strobe dots on the platter's rim, which crawl while the platter comes up to speed and stand still at 33. The lamp's
 * light and the strobe take the style's colour. */

#include "boot_data.h"

#define BOOT_SWING_MS 220u                       /* each swing frame's time; the last one holds */
#define BOOT_LOWER_MS 130u                       /* each lowering frame's time, ending as the piece is loaded */
#define BOOT_BAND 60                             /* picture rows a band: 240 x 120 pixels, inside the canvas's most */

#define BOOT_NDUST 17

#define BOOT_STROBE_STEP 0.05236f                /* the strobe's dots: 3 degrees apart round the rim */
#define BOOT_STROBE_N 33                         /* the dots the rim shows (it shows 97.5 degrees of the turn) */
#define BOOT_STROBE_TURN 1.7017f                 /* the rim's turn shown, radians, from its far right end to the picture's left edge */
#define BOOT_STROBE_CRAWL (4.0f * BOOT_STROBE_STEP)   /* how far the dots crawl back while the platter comes up to speed */
#define BOOT_STROBE_COL BOOT_NCOL                /* the strobe's colour in boot_pal (the slot after the picture's colours) */

typedef struct {
    uint8_t x, y, size, t;                       /* a mote: where (pixels), its pixels square, how far toward the light (of 16) */
} boot_mote_t;

static uint16_t boot_pal[16];

static float boot_lum(float r, float g, float b) { return (0.299f * r + 0.587f * g + 0.114f * b) * (1.0f / 255.0f); }

/* the lamp's light in the style's colour: the label is the style's colour, a little darker; the lights go 2/5 of the way to it; the darks are
 * shaded toward its hue as far as they were coloured (the sky all the way, the grooves half, the black vinyl not) */
static void boot_light(void)
{
    const uint16_t s = STYLE_COL;
    const float sr = (float)((s >> 11) << 3), sg = (float)(((s >> 5) & 63u) << 2), sb = (float)((s & 31u) << 3);
    const float ls = fm_maxf(boot_lum(sr, sg, sb), 0.05f);
    int i;
    for (i = 0; i < BOOT_NCOL; i++) {
        const float r = BOOT_RGB[i][0], g = BOOT_RGB[i][1], b = BOOT_RGB[i][2];
        const float hi = fm_maxf(r, fm_maxf(g, b)), lo = fm_minf(r, fm_minf(g, b)), k = boot_lum(r, g, b) / ls;
        float w = 0.4f;
        if (BOOT_ROLE[i] == BOOT_LABEL) {
            boot_pal[i] = RGB((int)(sr * 0.7f), (int)(sg * 0.7f), (int)(sb * 0.7f));
            continue;
        }
        if (BOOT_ROLE[i] == BOOT_DARK)
            w = hi > 0.0f ? (hi - lo) / hi : 0.0f;
        boot_pal[i] = RGB((int)fm_clampf(r + (sr * k - r) * w, 0.0f, 255.0f), (int)fm_clampf(g + (sg * k - g) * w, 0.0f, 255.0f),
                          (int)fm_clampf(b + (sb * k - b) * w, 0.0f, 255.0f));
    }
    boot_pal[BOOT_STROBE_COL] = RGB((int)(sr + (255.0f - sr) * 0.6f), (int)(sg + (255.0f - sg) * 0.6f), (int)(sb + (255.0f - sb) * 0.6f));   /* (the lamp's lit points: paler than the rim it tints) */
}

static int boot_arm_frame(uint32_t t, uint32_t load_ms)   /* which of the arm's frames shows at t */
{
    const uint32_t up = (BOOT_NARM + 1u) / 2u, lower = (BOOT_NARM - up) * BOOT_LOWER_MS;
    const uint32_t drop = load_ms > lower ? load_ms - lower : 0u;
    uint32_t f;
    if (t < drop) {
        f = t / BOOT_SWING_MS;
        return (int)(f < up ? f : up - 1u);
    }
    f = up + (t - drop) / BOOT_LOWER_MS;
    return (int)(f < BOOT_NARM ? f : BOOT_NARM - 1u);
}

/* the dust: far motes a faint pixel, slow; near ones bigger and quicker. Each shows only in the lamp's pool (round the
 * record's middle) and brighter over what the lamp lights. d holds BOOT_NDUST. */
static int boot_dust(boot_mote_t *d, float t)
{
    static const uint8_t DEPTH[BOOT_NDUST] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2};
    static const float SPEED[3] = {2.5f, 5.0f, 9.0f}, AMT[3] = {7.0f, 10.0f, 13.0f};
    static const uint8_t SIZE[3] = {1, 2, 3};
    int k, n = 0;
    for (k = 0; k < BOOT_NDUST; k++) {
        const int z = DEPTH[k];
        const float sp = SPEED[z] * (0.7f + 0.6f * scn_rnd((uint32_t)k * 7u + 1u));
        const float x = scn_wrap01((scn_rnd((uint32_t)k * 7u + 2u) * 240.0f + t * sp * 0.6f + fm_sinf(t * 0.4f + (float)k) * 6.0f) / 240.0f) * 240.0f;
        const float y = scn_wrap01((scn_rnd((uint32_t)k * 7u + 3u) * 240.0f + t * sp * 0.35f) / 240.0f) * 240.0f;
        const float dx = (x - 90.0f) * (1.0f / 130.0f), dy = (y - 115.0f) * (1.0f / 105.0f);
        const float pool = 1.0f - (dx * dx + dy * dy);
        if (pool <= 0.0f)
            continue;
        d[n].x = (uint8_t)x, d[n].y = (uint8_t)y;
        d[n].size = SIZE[z];
        d[n].t = (uint8_t)(AMT[z] * pool + 0.5f);
        n++;
    }
    return n;
}

/* the rim's middle line in pixels, from its far right end round to the picture's left edge (measured on needle-plate.png) */
static const uint8_t BOOT_RIM_X[] = {207, 205, 201, 193, 185, 177, 161, 145, 121, 81, 41, 1};
static const uint8_t BOOT_RIM_Y[] = {142, 150, 163, 172, 177, 183, 190, 195, 202, 210, 217, 222};

static float boot_rim_y(float x)
{
    int i = 0;
    while (i < (int)sizeof BOOT_RIM_X - 2 && x < BOOT_RIM_X[i + 1])
        i++;
    return BOOT_RIM_Y[i] + (BOOT_RIM_Y[i + 1] - BOOT_RIM_Y[i]) * (BOOT_RIM_X[i] - x) / (float)(BOOT_RIM_X[i] - BOOT_RIM_X[i + 1]);
}

/* the strobe: a row of dots round the platter's rim, lit by the lamp. While the platter comes up to speed (up seconds)
 * the dots crawl back against the turn, slower and slower; at speed they stand still, a little brighter. The dots
 * at the front are bigger and brighter than the ones where the rim turns away. d holds BOOT_STROBE_N + 1. */
static int boot_strobe(boot_mote_t *d, float t, float up)
{
    const float lag = 1.0f - fm_minf(t / up, 1.0f);
    const float crawl = BOOT_STROBE_CRAWL * (1.0f - lag * lag * lag) / BOOT_STROBE_STEP;   /* (its speed falls as lag squared) */
    const float lit = lag > 0.0f ? 10.0f : 14.0f;
    int k, n = 0;
    for (k = 0; k <= BOOT_STROBE_N; k++) {
        const float a = ((float)k + 1.0f - (crawl - (float)(int)crawl)) * BOOT_STROBE_STEP;   /* (crawling back: toward the right end) */
        const float x = 25.0f + 183.0f * fm_cosf(a), front = fm_sinf(a);
        if (a > BOOT_STROBE_TURN || x < 0.0f)
            continue;
        d[n].size = front > 0.6f ? 2u : 1u;
        d[n].x = (uint8_t)x;
        d[n].y = (uint8_t)boot_rim_y(x) & (uint8_t)(d[n].size == 2u ? ~1u : ~0u);   /* (a 2-pixel dot sits in one picture row) */
        d[n].t = (uint8_t)(lit * (0.6f + 0.4f * front) + 0.5f);
        n++;
    }
    return n;
}

static void boot_row(int y, uint8_t *row, int arm)   /* picture row y's colours, the arm's frame over the plate */
{
    const uint8_t *r = BOOT_RUNS + BOOT_ROW[y];
    int x = 0, ay = y - BOOT_ARM_Y;
    while (x < BOOT_W) {
        int n = (*r >> 4) + 1;
        const uint8_t c = *r++ & 15u;
        while (n-- && x < BOOT_W)
            row[x++] = c;
    }
    if (ay < 0 || ay >= BOOT_ARM_H)
        return;
    r = BOOT_ARM_RUNS + BOOT_ARM[arm];
    for (x = 0; x < ay * BOOT_ARM_W;)            /* (the frame's rows above this one) */
        x += (*r++ >> 4) + 1;
    for (x = 0; x < BOOT_ARM_W;) {
        int n = (*r >> 4) + 1;
        const uint8_t c = *r++ & 15u;
        for (; n-- && x < BOOT_ARM_W; x++)
            if (c != BOOT_CLEAR)
                row[BOOT_ARM_X + x] = c;
    }
}

/* picture rows y0 .. y0 + BOOT_BAND - 1 into the canvas, the strobe on the rim, the dust over both */
static void boot_picture(int y0, int arm, const boot_mote_t *dots, int ndots, const boot_mote_t *dust, int ndust)
{
    const uint16_t glint = boot_pal[BOOT_NCOL - 1];
    uint8_t row[BOOT_W];
    int y, x, i;
    for (y = y0; y < y0 + BOOT_BAND; y++) {
        const int32_t cy = (y - y0) * 2;
        boot_row(y, row, arm);
        for (x = 0; x < BOOT_W;) {
            const int x0 = x;
            while (x < BOOT_W && row[x] == row[x0])
                x++;
            cv_rect(x0 * 2, cy, (x - x0) * 2, 2, boot_pal[row[x0]]);
        }
        for (i = 0; i < ndots; i++)
            if (dots[i].y / 2 == y && BOOT_ROLE[row[dots[i].x / 2]] == BOOT_LIGHT)   /* (only on the lit rim: the arm hides it) */
                cv_tint(dots[i].x, cy + (dots[i].y & 1), dots[i].size, dots[i].size, boot_pal[BOOT_STROBE_COL], dots[i].t);
        for (i = 0; i < ndust; i++)
            if (dust[i].y / 2 == y) {
                const int lit = BOOT_ROLE[row[dust[i].x / 2]] != BOOT_DARK;
                cv_tint(dust[i].x, cy + (dust[i].y & 1), dust[i].size, dust[i].size, glint, dust[i].t + (lit ? 3 : 0));
            }
    }
}
