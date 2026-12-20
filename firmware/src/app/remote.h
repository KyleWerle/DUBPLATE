/* SPDX-License-Identifier: GPL-3.0-only */
/* remote.c: REMOTE (SEL + GLO): the panel plays the browser over USB MIDI. */
#ifndef APP_REMOTE_H
#define APP_REMOTE_H

static void rm_out(uint32_t st, uint32_t d1, uint32_t d2);
static void rm_draw(void);
static void rm_enter(void);
static void rm_leave(void);
static void rm_tick(void);

#endif
