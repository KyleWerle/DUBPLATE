/* SPDX-License-Identifier: GPL-3.0-only */
/* Drawing helpers: discs, frames, text, blends, the style's colour. Part of the unity build: ui.c includes it. */
/* ------------------------------------------------------------- screen --- */
/* three bands: the header (28 px), the main area (144), the knobs (68) */
#define HDR_H 28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y 172

/* each style's colour: its tag on the top row, the boot card's title and label (the UX board's accents) */
static const uint16_t STYLE_ACC[] = {RGB(255, 59, 47), RGB(207, 232, 255), RGB(255, 154, 60), RGB(167, 123, 255),
                                              RGB(255, 212, 0), RGB(61, 123, 255), RGB(127, 224, 208), RGB(57, 255, 106),
                                              RGB(255, 180, 150), RGB(176, 200, 64), RGB(90, 200, 255), RGB(236, 226, 204)};
STYLE_ROWS(STYLE_ACC);
#define STYLE_COL STYLE_ACC[proj.genre < EN_NGENRE ? proj.genre : 0]
#define HDR_KEY_Y 1                              /* the top row's two lines of small text: the key and mode, the piece */
#define HDR_PIECE_Y 14                           /* (their capitals: rows 4 .. 10 and 17 .. 23, the style tag's top and bottom) */
#define KNB_H 68

/* AUTO-DJ on: a thin frame around the whole screen in the style's colour, seen from across the room. Each band draws its share
 * as it is sent, so the frame costs nothing while AUTO-DJ is off and never needs a redraw of its own. Its top edge is the header's
 * beat bar (header_extras). A take running folds to a band at the main area's top on a page without room for its view. */
#define DJ_FRAME_W 2
static uint8_t take_fold;                        /* a take runs and the page drawn has no room for its view */
static void band_blit(uint32_t y)
{
    const uint8_t fade = cv_fade;
    const int32_t h = (int32_t)cv_h;
    cv_band(0, h);
    cv_fade = 16;
    if (take_fold && y == MAIN_Y)
        draw_take_band();
    if (ui.dj_on) {
        cv_rect(0, 0, DJ_FRAME_W, h, STYLE_COL);
        cv_rect(240 - DJ_FRAME_W, 0, DJ_FRAME_W, h, STYLE_COL);
        if (y + cv_h >= 240u)
            cv_rect(0, h - DJ_FRAME_W, 240, DJ_FRAME_W, STYLE_COL);
    }
    cv_fade = fade;
    cv_blit(0, y);
}

/* the screens' signatures: a screen is redrawn when its hash changes. The shift folds the high bits down, so a high bit folded in twice (an
 * effect in both fx_mask and fx_lock: the sweep is bit 30, the scratch bit 31) still changes the hash; the multiply alone carries it only up */
static uint32_t hash(uint32_t h, uint32_t v)
{
    h = (h ^ v) * 16777619u;
    return h ^ h >> 16;
}
static uint32_t noise(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }   /* the drawings' noise (vinyl, random shapes) */

/* a rectangle with rounded corners (radius r, up to 6) */
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* a filled circle of radius r (0..6) centred on (cx, cy): HW[r][d] is the half width d rows from the middle */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {{0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0},
                                     {6, 6, 5, 5, 4, 3, 0}};
    int32_t j;
    if (r <= 0) {
        cv_rect(cx, cy, 1, 1, c);
        return;
    }
    if (r > 6)
        r = 6;
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

/* an outline: a cyberpunk frame with its corners cut */
static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x + 2, y, w - 4, 1, c);
    cv_rect(x + 2, y + h - 1, w - 4, 1, c);
    cv_rect(x, y + 2, 1, h - 4, c);
    cv_rect(x + w - 1, y + 2, 1, h - 4, c);
    cv_rect(x + 1, y + 1, 1, 1, c);
    cv_rect(x + w - 2, y + 1, 1, 1, c);
    cv_rect(x + 1, y + h - 2, 1, 1, c);
    cv_rect(x + w - 2, y + h - 2, 1, 1, c);
}

/* a frame round something waiting for the bar line: its top edge open in the middle, closing a step at a time, shut
 * on the downbeat (stopped: open) */
static void cv_frame_closing(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    const int32_t steps = en_playing ? 15 - (int32_t)(en_drum_pos & 15u) : 16, gap = (w - 6) * steps / 16;
    int32_t i;
    cv_rect(x, y + 2, 1, h - 4, c);              /* the sides, the bottom, the corners */
    cv_rect(x + w - 1, y + 2, 1, h - 4, c);
    cv_rect(x + 2, y + h - 1, w - 4, 1, c);
    cv_rect(x + 1, y + 1, 1, 1, c);
    cv_rect(x + w - 2, y + 1, 1, 1, c);
    cv_rect(x + 1, y + h - 2, 1, 1, c);
    cv_rect(x + w - 2, y + h - 2, 1, 1, c);
    for (i = x + 2; i < x + w - 2; i++)          /* the top, but for the gap in its middle */
        if (i < x + (w - gap) / 2 || i >= x + (w - gap) / 2 + gap)
            cv_rect(i, y, 1, 1, c);
}

/* a row of n square segments, 3 px and a 1 px seam each: the ones from lit to end lit in on, the rest recessed in off */
static void cv_segs(int32_t x, int32_t y, int n, int32_t h, int lit, int end, uint16_t on, uint16_t off)
{
    int k;
    for (k = 0; k < n; k++)
        cv_rect(x + k * 4, y, 3, h, k >= lit && k < end ? on : off);
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* a pixel blended over the canvas (16 steps from the canvas to the colour) */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r, g, bl;
    if (t <= 0)
        return a;
    if (t >= 16)
        return b;
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16;
    g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int q16(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 16 : (int)(x * 16.0f + 0.5f); }

/* the header: the piece in a tag, its root and mode; on the right, the tempo with a beat light (a play
 * triangle while stopped), the section and a dot while the kit is unsaved. Messages take its place
 * for a moment. */
