/* SPDX-License-Identifier: GPL-3.0-only */
/* shift.c: SEL held: the shifted keys and the effects pages. */
#ifndef APP_SHIFT_H
#define APP_SHIFT_H

static void pat_name(int i, char *t);
static int fx_pos(int pg);
static int fx_page_of(int fx);
static int fx_key_page(int key);
static void shift_key(int key);

#endif
