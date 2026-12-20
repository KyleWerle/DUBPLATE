/* SPDX-License-Identifier: GPL-3.0-only */
/* takes.c: Recording: the line's notes and chords, Hold, the composer off and back, clearing. */
#ifndef APP_TAKES_H
#define APP_TAKES_H

static void jst_clear_line(int line);
static int rec_step(int pos, int len);
static int line_len(int part);
static int line_pos(int part);
static int jst_record(int note);
static int rec_part(void);
static int drums_recorded(void);
static int rec_recorded(int part);
static unsigned players_tracks(void);
static uint32_t bl_ties(void);
static void bl_put(int s, int v, int tie);
static void bl_untie(int s);
static int prog_deg(int k);
static void prog_put(int k, int d);
static int scale_n(void);
static void prog_start(void);
static int rec_writes(int part);
static void rec_stop(void);
static void rec_begin(void);
static void rec_enter(int part);
static int rec_bass_down(int key);
static void hold_start(int part, int i, int note, int s);
static void hold_step(int s);
static void hold_tick(void);
static void hold_end(int i);
static void rec_chord(void);
static void prog_tick(void);
static void rec_note(int part, int i, int key);
static void keys_to(int part);
static void rec_open(int count_in);
static void rec_start(int count_in);
static void rec_join(int part);
static void rec_toggle(void);
static uint32_t part_tracks(int part);
static void take_tick(void);
static void rec_drum(int lane);
static void composer_back(int part);
static void rec_wipe(int part);
static void composer_on(void);
static void take_marks_clear(int part);
static void rec_clear(void);
static void rec_clear_all(void);
static void rec_tick(uint32_t btn);
static void jst_sel(int s);

#endif
