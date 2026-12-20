/* SPDX-License-Identifier: GPL-3.0-only */
/* buttons.c: The buttons: pages, sounds, octaves, the black keys' effects, SAVE's ring of sections, MIDI in. */
#ifndef APP_BUTTONS_H
#define APP_BUTTONS_H

static int nm_eq(const char *a, const char *b);
static int view_adv(int v);
static int page_part(int v);
static void set_view(int v);
static int voice_of(int v);
static int kit_view(int v);
static void sound_step(int who, int d);
static void shift_sound(int d);
static int oct_par(int v);
static int group_of(int v);
static int keys_play(void);
static void bk_track(uint32_t held);
static int key_on(int k);
static int key_locked(int k);
static int ring_of_cmd(int c);
static int ring_now(void);
static int ring_queued(void);
static void save_queue(int r);
static void save_key(int k);
static void button(int b);
static void midi_in(void);
static int mix_show(void);
static int mix_state(int k);
static void tap_tempo(void);
static void mix_key(int k);

#endif
