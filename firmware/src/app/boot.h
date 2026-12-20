/* SPDX-License-Identifier: GPL-3.0-only */
/* boot.c: The boot card's turntable, drawn from runs in flash. */
#ifndef APP_BOOT_H
#define APP_BOOT_H

typedef struct {
    uint8_t x, y, size, t;                       /* a mote: where (pixels), its pixels square, how far toward the light (of 16) */
} boot_mote_t;

static float boot_lum(float r, float g, float b);
static void boot_light(void);
static int boot_arm_frame(uint32_t t, uint32_t load_ms);
static int boot_dust(boot_mote_t *d, float t);
static float boot_rim_y(float x);
static int boot_strobe(boot_mote_t *d, float t, float up);
static void boot_row(int y, uint8_t *row, int arm);
static void boot_picture(int y0, int arm, const boot_mote_t *dots, int ndots, const boot_mote_t *dust, int ndust);

#endif
