/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* -------------------------------------------------------- the outside clock ---
 * MIDI clock ticks (24 to the beat) arrive early and late. A straight line is fitted through their times: where it stands now is
 * the master's place, its slope the master's tempo. The grid plays from the line, on its own samples, so one late tick moves
 * nothing and the tempo-timed effects, the swing and the echo have the master's tempo. Times are in frames of audio as heard
 * (en_frames counts them as rendered). A transport loses no ticks, so every tick counts as one, however late it comes. */
#define CK_FIT 48                               /* the line's memory, ticks: two beats */
#define CK_PER_MIN (EN_SR * 2.5f / 300.0f)      /* a tick, samples, at 300 bpm and at 30 */
#define CK_PER_MAX (EN_SR * 2.5f / 30.0f)
#define CK_LOST ((uint32_t)EN_SR)               /* Sync AUTO: a second without a message and the clock is silent, the line runs on by itself */
#define CK_HOLD (10u * (uint32_t)EN_SR)         /* and after this it is let go */
#define CK_CUT ((uint32_t)EN_SR / 4)            /* Sync USB, TRS: a silent clock stops the grid (three ticks at 30 bpm) */
#define CK_BAR 96                               /* ticks in a bar */
#define CK_SURE 6                               /* ticks before a clock with no start is followed */

static uint8_t ck_src;                          /* the input followed (EN_CLK_USB, EN_CLK_TRS), 0: none */
static uint8_t ck_off;                          /* ticks in a row far from the line */
static uint8_t ck_fresh;                        /* a start: the next tick is the first, and may begin a new line */
static uint8_t ck_gap;                          /* the clock is silent (CK_LOST), its tempo held */
static int ck_n;                                /* ticks in the line, 0: no line */
static uint32_t ck_t;                           /* the last tick's place on the line: whole frames, and the rest */
static float ck_f;
static uint32_t ck_heard;                       /* en_frames when a message last came */
static int32_t ck_k, ck_o;                      /* the last tick's number, and the number of the tick the master's bar 1 began on */
static int32_t ck_song;                         /* the master stopped: the song tick it goes on from */
static uint8_t ck_known, ck_run;                /* the master's place in its bar is known (a start or a song position came); it is running */
static int32_t ck_g;                            /* the tick the grid's next pulse is on */

static void ck_tick(uint32_t t)
{
    float e;
    if (ck_gap) {                               /* back: a new line from here, this tick the nearest of the old line's (a start has its own number) */
        if (!ck_fresh)
            ck_k += (int32_t)(((float)(int32_t)(t - ck_t) - ck_f) / ck_per + 0.5f) - 1;
        ck_n = ck_gap = 0;
    }
    ck_k++;
    e = ck_n ? (float)(int32_t)(t - ck_t) - ck_f - ck_per : 0.0f;
    if (!ck_n || (ck_fresh && fm_fabsf(e) > 0.25f * ck_per)) {
        if (ck_per <= 0.0f)
            ck_per = step_len * (1.0f / 6.0f);
        ck_t = t;
        ck_f = 0.0f;
        ck_n = 1;
        ck_off = 0;
        ck_fresh = 0;
        return;
    }
    ck_fresh = 0;
    ck_off = (uint8_t)(fm_fabsf(e) > 0.3f * ck_per ? ck_off + 1 : 0);
    if (ck_off >= 4) {                          /* not jitter, a new tempo: the line is learned again from here */
        ck_n = 2;
        ck_off = 0;
    } else if (ck_n > 1) {
        e = fm_clampf(e, -0.5f * ck_per, 0.5f * ck_per);
    }
    if (ck_n < CK_FIT)
        ck_n++;
    {   /* the least-squares line through ck_n evenly spaced ticks, one tick at a time */
        const float n = (float)ck_n, d = 1.0f / (n * (n + 1.0f));
        int32_t w;
        ck_f += ck_per + 2.0f * (2.0f * n - 1.0f) * d * e;
        ck_per = fm_clampf(ck_per + 6.0f * d * e, CK_PER_MIN, CK_PER_MAX);
        w = (int32_t)ck_f;
        ck_t += (uint32_t)w;
        ck_f -= (float)w;
    }
}

static float ck_due(uint32_t pos)               /* frames from pos to the grid's next pulse */
{
    return (float)(int32_t)(ck_t - pos) + ck_f + (float)(ck_g - ck_k) * ck_per;
}

static int grid_place(void) { return (int)((sixteenth - (pulse != 0)) & 15u) * 6 + pulse; }   /* the next pulse's tick in the bar (sixteenth counts on at its first pulse) */

/* the grid starts on the next tick, or when the master is at the grid's place in the bar if its place is known (going on, a grid less
 * than a sixteenth behind catches up instead of waiting the bar round) */
static void grid_cue(int how)
{
    const int place = how == 1 ? 0 : grid_place();
    cue = (uint8_t)how;
    ck_g = ck_k + 1;
    while (en_ext && !ck_fresh && ck_due(en_frames) < 0.0f)   /* (the next tick still to come) */
        ck_g++;
    if (ck_known && ck_run) {
        int32_t d = (place - (ck_g - ck_o)) % CK_BAR;
        d += d < 0 ? CK_BAR : 0;
        ck_g += how == 2 && d > CK_BAR - 6 ? d - CK_BAR : d;
    }
}

static void ck_follow(void)                     /* the line is good: the grid goes over to it */
{
    if (en_ext)
        return;
    en_ext = 1;
    tempo_set();
    echo_time();
    if (en_playing && !cue) {                   /* the tick nearest to where the next pulse was due */
        ck_g = ck_k + 1;
        while (ck_due(en_frames) < pulse_left - 0.5f * ck_per)
            ck_g++;
    } else if (cue && !ck_run) {
        grid_cue(cue);                          /* (it waited for a clock: from the next tick) */
    }
}

static void grid_go(void)                       /* the cued start, on its pulse */
{
    const int how = cue;
    cue = en_cued = 0;
    if (how == 1)
        intro_t = 0;                            /* the intro from the start */
    if (how)
        play_start(how == 1);
}

static int ck_only(void) { return ck_mode == EN_SYNC_USB || ck_mode == EN_SYNC_TRS; }   /* the grid never plays at the piece's own tempo */
static void grid_alone(void)                    /* no clock: a start still waiting begins now, or (ck_only) the grid waits for one */
{
    if (!ck_only()) {
        grid_go();
    } else if (en_playing) {
        play_stop();
        cue = 2;
    }
    en_cued = cue;
}

static void ck_drop(void)                       /* the clock let go: the piece's own tempo */
{
    const int was = en_ext;
    ck_n = 0;
    ck_known &= !ck_run;                        /* (a stopped master keeps its place through the silence) */
    ck_src = ck_run = ck_fresh = ck_gap = 0;
    en_ext = 0;
    if (was) {
        tempo_set();
        echo_time();
        pulse_left = fm_clampf(pulse_left, 0.0f, step_len * (1.0f / 6.0f));
    }
    grid_alone();
    en_master = 0;
}

static void ck_silence(void)                    /* the clock is silent: it is let go, or (AUTO, for a while) the master's tempo is held, its place in the bar is not known any more */
{
    float ticks;
    if (!en_ext || ck_only() || en_frames - ck_heard > CK_HOLD) {
        ck_drop();
        return;
    }
    ck_gap = 1;
    ck_known &= !ck_run;
    ck_run = en_master = 0;
    if (ck_fresh) {                             /* a start whose first tick never came: the line goes on from now */
        ck_fresh = 0;
        ck_t = en_frames;
        ck_f = 0.0f;
    }
    ticks = ((float)(int32_t)(en_frames - ck_t) - ck_f) / ck_per;
    if (ticks >= 1.0f) {
        const int32_t k = (int32_t)ticks;
        const float f = ck_f + (float)k * ck_per;
        ck_k += k;
        ck_t += (uint32_t)(int32_t)f;
        ck_f = f - (float)(int32_t)f;
    }
}

static int ck_takes(int src) { return ck_mode == EN_SYNC_AUTO || ck_mode == (src == EN_CLK_USB ? EN_SYNC_USB : EN_SYNC_TRS); }
static void ck_sync(int mode)                   /* the Sync setting: an input it leaves out is let go at once */
{
    ck_mode = (uint8_t)mode;
    if (ck_src && !ck_takes(ck_src))
        ck_drop();
    else if (!en_ext)
        grid_alone();
}

static void ck_msg(int src, int msg, int v, uint32_t t)
{
    if (!ck_takes(src) || (ck_src && src != ck_src && !ck_gap))   /* (the other input takes over from a silent one) */
        return;
    ck_src = (uint8_t)src;
    ck_heard = en_frames;
    switch (msg) {
    case EN_CLK_TICK:
        ck_tick(t);
        if (ck_n >= CK_SURE || ck_run)
            ck_follow();
        break;
    case EN_CLK_POS:
        if (!ck_run) {
            ck_song = v * 6;
            ck_known = 1;
        }
        break;
    case EN_CLK_START:
    case EN_CLK_CONTINUE:
        if (msg == EN_CLK_START) {
            ck_song = 0;
            ck_known = 1;
        } else if (ck_run) {
            break;
        }
        ck_o = ck_k + 1 - ck_song;
        ck_run = ck_fresh = 1;
        grid_cue(msg == EN_CLK_START ? 1 : 2);
        if (msg == EN_CLK_CONTINUE && en_playing) {
            if (ck_g - ck_k <= 6)
                cue = 0;                        /* in place already: it plays on */
            else
                play_stop();
        }
        break;
    default:                                    /* stop */
        if (ck_run)
            ck_song = ck_k + 1 - ck_o;
        ck_run = cue = 0;
        ck_fresh = 0;
        if (en_playing)
            play_stop();
        break;
    }
    en_cued = cue;
    en_master = (uint8_t)(ck_known && ck_run);
}

static void ck_block(void)                      /* each render: the messages that came, then the tempo of the line */
{
    while (ck_r != ck_w) {
        const uint32_t i = ck_r % CK_Q;
        BARRIER();
        ck_msg(ck_q[i].src, ck_q[i].msg, ck_q[i].v, ck_q[i].t);
        BARRIER();
        ck_r++;
    }
    if (ck_src && en_frames - ck_heard > (ck_only() ? CK_CUT : CK_LOST))
        ck_silence();
    if (en_ext && fm_fabsf(ck_bpm() - tempo) > 0.002f * tempo) {   /* (held still for less: the echo glides at each change) */
        tempo_set();
        echo_time();
    }
}

static int grid_on(void) { return en_playing || cue; }
static void grid_sync(uint32_t pos)             /* on the line: how far the next pulse is (a start waits for its first tick) */
{
    if (en_ext)
        pulse_left = ck_fresh ? 1e6f : ck_due(pos);
    else if (cue)
        pulse_left = 1e6f;
}
static void grid_next(uint32_t pos)             /* a pulse played: the next one */
{
    ck_g++;
    if (en_ext)
        pulse_left = ck_due(pos);
    else
        pulse_left += step_len * (1.0f / 6.0f);
}
