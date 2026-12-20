/* SPDX-License-Identifier: GPL-3.0-only */
/* draw/header.c: The header: the page's name, the beat bar, the chips. */
#ifndef APP_DRAW_HEADER_H
#define APP_DRAW_HEADER_H

static void header_extras(void);
static uint16_t tb_col(int i);
static void hdr_div(int32_t *x);
static void hdr_cell(int32_t *x, const char *label, const char *value, uint16_t c);
static void hdr_tag(int32_t *x, int32_t left, const char *s, uint16_t c);
static int hdr_chip(int32_t *x, int32_t left, const char *s, int done, int of, uint16_t c);
static int page_header(void);
static int page_tab(char *name, char *place);
static void climb_mark(int32_t x, int32_t y);
static void draw_header(void);

#endif
