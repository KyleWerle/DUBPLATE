/* SPDX-License-Identifier: GPL-3.0-only */
/* AMB-1 platform interface (from X0X's): everything the app needs from the hardware.
 *
 * The device implementation (plat_fm1.c) wraps Felucca's HAL and panel map; the
 * host implementation (host/amb_host.c) is a simulator fed by a script, which is
 * what lets the whole app — UI, sequencer, engines — run and be tested on a Mac.
 * Drawing goes through Felucca's lcd_fill / lcd_blit (lcd.c on the device, a
 * framebuffer on the host) and gfx.c on top. */
#pragma once
#include <stdint.h>

/* big zero-initialised buffers go in the .pool RAM region on the device */
#ifdef EN_HOST
#define EN_POOL
#else
#define EN_POOL __attribute__((section(".pool")))
#endif

/* panel controls, by printed label (Felucca's panel.c map turns these into matrix ids; Felucca
 * calls the second button SCL, the panel prints SEL) */
enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC,
       B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };

#define NKEYS 27                       /* F3 .. G5 */

uint32_t plat_ms(void);
uint32_t plat_buttons(void);           /* held: bit B_* */
uint32_t plat_keys(void);              /* held: bit k = key k (0 = F3) */
int32_t plat_enc(int role);            /* detents since the last call, + = clockwise; EN_* */
int plat_usb_power(void);              /* a USB host has the unit configured (it is powered, and charging, from it) */
uint32_t plat_battery(void);           /* the battery divider's ADC reading, 0..1023 (smoothed, about a second), 0xFFFFFFFF when there is none */
uint32_t plat_master(void);            /* MASTER pot, 0..4096 gain Q12 */
uint32_t plat_seed(void);              /* at power-on: a seed, different each time (0 on the host: no chance) */
uint64_t plat_root(uint32_t boots);    /* at power-on, after plat_seed, with this power-on's count (project_boot): the root of every
                                        * random stream (0 on the host unless a test sets one) */
uint32_t plat_ticks(void);             /* a fine clock for the stir: microseconds on the unit, the simulated ms in thousands on the host */
void plat_leds(uint32_t buttons, uint32_t keys);   /* lit: bit B_*, bit key */
void plat_glow(int on);                /* the unlit buttons glow dimly, readable in the dark (call before plat_leds) */
void plat_play_red(int red);           /* PLAY lights green; red (its other LED) while recording (before plat_leds) */

/* USB MIDI, 4-byte USB-MIDI event packets (cable 0) */
int plat_midi_in(uint32_t *pkt);       /* 1 = got one (called from the audio ISR) */
void plat_midi_out(uint32_t pkt);      /* queue one (audio ISR or main loop) */

/* persistent storage (Felucca storage.c objects: A/B sectors, CRC, torn-write safe) */
int plat_store_load(uint32_t obj, void *dst, uint32_t max);   /* bytes loaded, < 0 = none / bad */
int plat_store_save(uint32_t obj, const void *src, uint32_t len);   /* 0 = ok */
int plat_store_restore(uint32_t obj, const void *src, uint32_t len);   /* a restored backup's object: written, and no other store is written after it (the unit restarts) */
int plat_store_locked(void);
int plat_store_seamless(void);        /* a flash write does not stop the audio (the erase goes in slices with the interrupts on between): no fade around it */
#define PLAT_STORE_MAX 3840u           /* bytes per object */
/* The flash objects. The numbers are written in each object's header (storage.c), so they keep their order: the first five as they
 * are, so the panel's calibration and the player's settings outlive a new layout of the styles. Each style has two: its bank
 * (OBJ_BANK + style: the pieces saved) and its recordings (OBJ_RECS + style), for up to PLAT_NSTYLE styles.
 *   OBJ_PROJ    0xFC000  not used (it keeps the numbers after it in place)
 *   OBJ_PANEL   0xDC000  the panel's calibration: this unit's own, never in a backup
 *   OBJ_SET     0xDE000  the effects' and the performing settings
 *   OBJ_VOICES  0x97000  the player's DX7 voices
 *   OBJ_GLOB    0x99000  Tune, MIDI out, the theme, the piece stored last
 *   OBJ_BANK .. 0x9B000  the styles' banks, then their recordings: 2 sectors each, up to 0xDAFFF */
#define PLAT_NSTYLE 16                 /* the most styles storage holds (the piece stored last keeps its style in 4 bits) */
enum { OBJ_PROJ, OBJ_PANEL, OBJ_SET, OBJ_VOICES, OBJ_GLOB, OBJ_BANK, OBJ_RECS = OBJ_BANK + PLAT_NSTYLE, OBJ_NOBJ = OBJ_RECS + PLAT_NSTYLE };

/* audio load in % of the render budget, and xruns since boot (device: from the ISR) */
uint32_t plat_cpu_pct(void);
uint32_t plat_xruns(void);                  /* halves that were never rendered (their buffer played again): the real dropouts */
uint32_t plat_late(void);                   /* renders that ran past their half (the next one started at once: nothing lost, but the margin is thin) */
uint32_t plat_peak_pct(void);               /* the longest render of the last second or two, in percent of the time it has: 100 is a late render */
uint32_t plat_cpu1_pct(void);                /* the other core's load, in percent of a chunk (0 when it is not there) */
uint32_t plat_core2(void);                  /* the second core: 0 not in this build, 1 reverbing, 2 not (lost, or barred after a crash) */
