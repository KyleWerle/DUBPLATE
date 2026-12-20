/* SPDX-License-Identifier: GPL-3.0-only */
/* settings.c: What is stored: the store written (store_now, store_tick), the effects' and performing settings, the player's voices,
 * autosave, a piece stored or set back to its factory settings, a restore from a backup. */
#ifndef APP_SETTINGS_H
#define APP_SETTINGS_H

static void set_keys_read(uint8_t *keys);
static uint32_t set_tail_at(uint32_t nfxs);
static int set_head_ok(const uint8_t *b, uint32_t len);
static void voices_save(void);
static void voices_load(void);
static void settings_save(void);
static void settings_load(void);
static void autosave(void);
static void store_now(const char *done);
static void quiet_write(int kind);
static void store_tick(int force);
static int saves_locked(void);
static void piece_store(void);
static void piece_factory(void);

#endif
