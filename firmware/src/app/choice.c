/* SPDX-License-Identifier: GPL-3.0-only */
/* A choice while playing: a style or piece browsed, then locked to land on a bar. Part of the unity build: ui.c includes it. */
/* A CHOICE WHILE PLAYING (a style, a piece by hand): turning only browses. The choice locks once the knob has rested on
 * it for SEL_REST_MS, and then comes in on the next 2-bar line at least SEL_LEAD_STEPS away: 1 to 3 bars after it
 * locks, never on an odd bar. Turning again unlocks it; turning back to what plays cancels it. Stopped, it comes at once. */
#define SEL_REST_MS 2000u
#define SEL_LEAD_STEPS 16u                       /* (a bar of sixteenths) */
static uint32_t sel_land_bar(void)              /* the bar a choice locked now comes in on: even, counted from the play's start */
{
    return (en_bars + SEL_LEAD_STEPS + 31u) / 32u * 2u;
}
static int sel_due(uint32_t at)                 /* the bar before `at` is on its last step: the choice comes in now */
{
    return at && en_bars >= at * 16u;
}
static int sel_bars_left(uint32_t at)           /* bars until a locked choice comes in, counting the one playing */
{
    return at * 16u > en_bars ? (int)((at * 16u - en_bars + 15u) / 16u) : 0;
}
static int sel_take(void)                       /* SAVE tapped while a style or piece is browsed: it locks now and comes on the next 2-bar line */
{
    const uint32_t at = en_bars / 32u * 2u + 2u;
    char u[12] = "PIECE ";
    if (!en_playing)
        return 0;
    if (ui.genre_q) {
        if (!ui.genre_at || at < ui.genre_at)
            ui.genre_at = at;
        say(en_genre_name(ui.genre_q - 1), "LOCKED");
        return 1;
    }
    if (!ui.piece_q)
        return 0;
    if (!ui.piece_at || at < ui.piece_at)
        ui.piece_at = at;
    caps(u + 6, piece_name(ui.piece_q - 1), 4);
    say(u, "LOCKED");
    ui.msg_until = plat_ms() + 60000u;
    return 1;
}
static int style_ahead(void) { return mixing() ? mx.g : proj.genre; }   /* the style the music is going to: a mix's, else the one playing */
static void genre_goto(int g)                    /* playing, the style is browsed, then locks and waits for its bar; stopped, it comes now */
{
    if (!en_playing) {
        ui.genre_q = 0;
        genre_set(g);
        return;
    }
    ui.genre_q = (uint8_t)(g == style_ahead() ? 0 : g + 1);
    ui.genre_t = plat_ms(), ui.genre_at = 0;
    say(en_genre_name(g), g == style_ahead() ? "STAYS" : "CUEING");
    ui.msg_until = plat_ms() + 60000u;           /* until it comes */
    crate_until = plat_ms() + (ui.genre_q ? 60000u : 1500u);   /* the picker follows the turns, and stays up until the style comes */
}

static const uint8_t *rs_buf;                    /* a restore waiting to be written (backup_proto.h): the object, its bytes and how long */
static uint32_t rs_obj, rs_len;
static uint8_t rs_state;                         /* 0 none, 1 waiting for the music to fade, 2 written, 3 not written */
/* an autosave while the music plays: the same fade out, write, fade in (the write stops the chip, so unfaded it is a crack and an xrun);
 * kind 1: the effects' and performing settings; 2: the theme, Tune, MIDI out */

