/* SPDX-License-Identifier: GPL-3.0-only */
/* draw/scope.c: The scopes: envelopes, LFOs and filters drawn from the knobs. */
#ifndef APP_DRAW_SCOPE_H
#define APP_DRAW_SCOPE_H

static int scope_kind(int v);
static uint32_t scope_tick(void);
static float lfo_wave(int shape, float ph);
static void scope_trace(uint16_t col);
static void scope_dot(float u, uint16_t col);
static float scope_expo(float t, float k);
static int draw_fxscope(int p);
static void draw_scope(int kind);

#endif
