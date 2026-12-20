/* SPDX-License-Identifier: GPL-3.0-only */
/* The outside clock (core/sync.inc): a master whose ticks come early and late, heard as the unit hears them (a half of 512 frames
 * rendered while the one before it plays), and where the grid's sixteenths fall against the master's own. */
#include <stdio.h>
#include <math.h>
#include "amb.c"

void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }

#define HALF 512u
#define MS 44.1
static int fails;
#define CHECK(c, ...)                                                                                              \
    do {                                                                                                           \
        if (!(c)) {                                                                                                \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                            \
            printf(__VA_ARGS__);                                                                                   \
            printf("\n");                                                                                          \
            fails++;                                                                                               \
        }                                                                                                          \
    } while (0)

/* ------------------------------------------------------- the master --- */
static double m_next, m_per;                    /* its next tick (frames), and the ticks' distance; 0: silent */
static int m_src = EN_CLK_USB;
static double m_jit;                            /* a tick comes up to this late, frames */
static double m_tick[40000];                    /* when each tick was due, from the last start */
static int m_n;
static uint32_t m_rng = 1;
static double m_rand(void) { return (double)((m_rng = m_rng * 1664525u + 1013904223u) >> 8) / 16777216.0; }
static void m_bpm(double bpm) { m_per = bpm > 0.0 ? 44100.0 * 2.5 / bpm : 0.0; }
static double now(void) { return (double)en_frames - HALF; }   /* the frame being heard */
static double m_held_t[64];                       /* ticks on their way */
static int m_held;
static void m_send(int msg, int v)              /* after the ticks before it: a cable keeps its order */
{
    int k;
    for (k = 0; k < m_held; k++)
        en_clock(m_src, EN_CLK_TICK, 0, (uint32_t)(int32_t)m_held_t[k]);
    m_held = 0;
    en_clock(m_src, msg, v, (uint32_t)(int32_t)now());
}
static void m_mark(void) { m_n = 0; }           /* the next tick is number 0 */

/* ------------------------------------------------------- the grid --- */
static double g_at[8000];                       /* when each sixteenth began, frames, and its place in the bar */
static int g_pos[8000], g_n;
static double g_loud;                           /* the loudest sample of the last run */
static void run(double secs)
{
    static int32_t out[512];
    const double end = (double)en_frames + secs * 44100.0;
    g_loud = 0.0;
    while ((double)en_frames < end) {
        int k, j;
        while (m_per > 0.0 && m_next < now()) {
            m_held_t[m_held++] = m_next + m_rand() * m_jit;
            m_tick[m_n++ % 40000] = m_next;
            m_next += m_per;
        }
        for (k = j = 0; k < m_held; k++)          /* (a late one waits for the half it is heard in) */
            if (m_held_t[k] < now())
                en_clock(m_src, EN_CLK_TICK, 0, (uint32_t)(int32_t)m_held_t[k]);
            else
                m_held_t[j++] = m_held_t[k];
        m_held = j;
        for (k = 0; k < 2; k++) {
            const uint32_t s = sixteenth;
            en_render(out, 256, 1024);
            for (j = 0; j < 512; j++)
                g_loud = fmax(g_loud, fabs((double)out[j]));
            if (en_playing && sixteenth != s && g_n < 8000) {
                g_pos[g_n] = (int)((sixteenth - 1u) & 15u);
                g_at[g_n++] = (double)en_frames - (double)step_t;
            }
        }
    }
}
static void fresh(double bpm, double jit_ms)
{
    m_bpm(0.0);
    m_held = 0;
    en_init();
    en_play(0);
    run(1.2);                                   /* (the last clock forgotten) */
    m_src = EN_CLK_USB;
    m_jit = jit_ms * MS;
    m_bpm(bpm);
    m_next = now();
    m_mark();
    g_n = 0;
    run(0.02);
}
/* the sixteenths from g_at[from] on against the master's ticks: the widest miss, ms (the jitter's mean taken off: it is only lateness),
 * the widest change between two neighbours, and whether each falls on its own place in the bar, tick 0 being bar 1 */
static double miss_ms, step_ms;
static int placed;
static void measure(int from)
{
    int i, k = 0;
    double last = 0.0;
    miss_ms = step_ms = 0.0;
    placed = 1;
    for (i = from; i < g_n; i++) {
        double e;
        while (k + 1 < m_n && fabs(m_tick[k + 1] - g_at[i] + 0.5 * m_jit) <= fabs(m_tick[k] - g_at[i] + 0.5 * m_jit))
            k++;
        if (k + 1 >= m_n)
            break;
        e = (g_at[i] - m_tick[k] - 0.5 * m_jit) / MS;
        miss_ms = fmax(miss_ms, fabs(e));
        if (i > from)
            step_ms = fmax(step_ms, fabs(e - last));
        last = e;
        placed &= k % 6 == 0 && k / 6 % 16 == g_pos[i];
    }
}

/* the keys play while the sequencer waits for its clock: each voice from rest, and a note held through the cut */
static void keys_alone(void)
{
    static const struct { const char *name; int voice, note; } KEY[] = {
        {"kick", EN_V_DRUM, 0}, {"pluck", EN_V_PLUCK, 60}, {"pad", EN_V_PAD, 60}, {"lead", EN_V_ACID, 48}, {"bass", EN_V_DRONE, 36}};
    double rest, held;
    unsigned i;
    fresh(0.0, 0.0);
    en_sync(EN_SYNC_USB);
    en_play(1);
    for (i = 0; i < sizeof KEY / sizeof KEY[0]; i++) {
        run(1.0);
        rest = g_loud;
        en_note(KEY[i].voice, KEY[i].note, 1);
        run(3.0);
        CHECK(!en_playing && en_cued && g_loud > 10.0 * rest + 1000.0, "the %s by hand, no clock: %.0f, at rest %.0f", KEY[i].name, g_loud, rest);
        en_note(KEY[i].voice, KEY[i].note, 0);
        run(20.0);                              /* (it rings out) */
    }
    for (i = 2; i < sizeof KEY / sizeof KEY[0]; i++) {
        fresh(140.0, 0.0);
        en_sync(EN_SYNC_USB);
        en_play(1);
        run(3.0);
        en_note(KEY[i].voice, KEY[i].note, 1);
        run(1.0);
        m_bpm(0.0);
        run(2.0);
        run(1.0);                               /* (a bass dies away under the key) */
        held = g_loud;
        CHECK(!en_playing && en_cued, "the %s held through the cut: playing %d, waiting %d", KEY[i].name, en_playing, en_cued);
        en_note(KEY[i].voice, KEY[i].note, 0);
        run(20.0);
        run(1.0);
        CHECK(held > 5.0 * g_loud + 1000.0, "the %s held through the cut: %.0f, let go %.0f", KEY[i].name, held, g_loud);
    }
}

int main(void)
{
    static const double BPM[] = {60.0, 87.5, 120.0, 140.0, 174.0, 190.0};
    unsigned i;
    keys_alone();

    for (i = 0; i < sizeof BPM / sizeof *BPM; i++) {   /* a start, the piece at another tempo, ticks up to 6 ms late */
        fresh(BPM[i], 6.0);
        run(1.0);
        m_mark();
        m_send(EN_CLK_START, 0);
        run(30.0);
        CHECK(g_n && g_pos[0] == 0 && g_at[0] - m_tick[0] > 0.0 && g_at[0] - m_tick[0] < m_jit + 2.0 * HALF, "%.1f: the first hit %.2f ms after the first tick",
              BPM[i], (g_at[0] - m_tick[0]) / MS);   /* (its lateness, the half it arrives in, the half playing) */
        measure(1);
        CHECK(en_playing && en_ext, "%.1f: not following", BPM[i]);
        CHECK(placed, "%.1f: off the master's places", BPM[i]);
        CHECK(miss_ms < 6.0, "%.1f: %.2f ms off at worst", BPM[i], miss_ms);
        measure(16);
        printf("%.1f bpm, 6 ms jitter: %d sixteenths, %.2f ms off, %.2f ms between two, shown %d\n", BPM[i], g_n, miss_ms, step_ms, en_par_now(P_TEMPO));
        CHECK(miss_ms < 2.5 && step_ms < 1.5, "%.1f: %.2f ms off, %.2f ms between two, after a bar", BPM[i], miss_ms, step_ms);
        CHECK(fabs(en_par_now(P_TEMPO) - BPM[i]) <= 1.0 && fabs((double)step_len - 6.0 * m_per) < 0.01 * (double)step_len, "%.1f: played at %d", BPM[i], en_par_now(P_TEMPO));
    }

    /* the clock starts with the transport: no tick before it */
    fresh(0.0, 2.0);
    m_jit = 2.0 * MS;
    m_bpm(150.0);
    m_next = now() + 30.0;
    m_mark();
    g_n = 0;
    m_send(EN_CLK_START, 0);
    run(10.0);
    measure(1);
    printf("from silence: %.2f ms off\n", miss_ms);
    CHECK(placed && miss_ms < 20.0, "from silence: placed %d, %.2f ms off", placed, miss_ms);
    measure(8);
    CHECK(miss_ms < 2.5, "from silence: %.2f ms off after two beats", miss_ms);

    /* the master's tempo jumps, then climbs slowly */
    m_bpm(128.0);
    run(4.0);
    i = (unsigned)g_n;
    run(10.0);
    measure((int)i);
    printf("150 to 128: %.2f ms off, shown %d\n", miss_ms, en_par_now(P_TEMPO));
    CHECK(placed && miss_ms < 2.5 && en_par_now(P_TEMPO) == 128, "a jump: placed %d, %.2f ms off, shown %d", placed, miss_ms, en_par_now(P_TEMPO));
    for (i = 0; i < 100; i++) {
        m_bpm(128.0 + 0.2 * i);
        run(0.2);
    }
    measure(g_n - 60);
    printf("a climb of 1 bpm a second: %.2f ms off\n", miss_ms);
    CHECK(placed && miss_ms < 8.0, "a climb: placed %d, %.2f ms off", placed, miss_ms);

    /* stop and continue in place; then from another place: the grid waits for its own */
    m_send(EN_CLK_STOP, 0);
    run(0.5);
    CHECK(!en_playing, "a stop: still playing");
    for (i = 0; i < 4; i++) {
        const int place = grid_place(), songs[4] = {place / 6, 64, 64 + 5, 0};
        int ticks;
        m_send(EN_CLK_POS, songs[i]);
        m_mark();
        for (ticks = 0; ticks < songs[i] * 6; ticks++)   /* the song's ticks before it */
            m_tick[m_n++] = -1e9;
        g_n = 0;
        m_send(EN_CLK_CONTINUE, 0);
        run(6.0);
        measure(1);
        CHECK(en_playing && placed && miss_ms < 4.0, "continue from sixteenth %d, the grid at %d: playing %d, placed %d, %.2f ms off", songs[i], place, en_playing, placed, miss_ms);
        m_send(EN_CLK_STOP, 0);
        run(0.2);
    }

    /* PLAY on the unit while the master runs: the top waits for the master's bar; pressed again, the wait is off */
    fresh(120.0, 3.0);
    m_mark();
    m_send(EN_CLK_START, 0);
    run(3.3);
    en_play(0);
    run(0.3);
    CHECK(!en_playing, "the unit's stop");
    g_n = 0;
    en_play(1);
    run(0.1);
    CHECK(en_cued && !en_playing, "PLAY does not wait for the bar");
    en_play(0);
    run(3.0);
    CHECK(!en_cued && !en_playing, "the wait was not called off");
    en_play(1);
    run(6.0);
    measure(0);
    CHECK(g_n && g_pos[0] == 0 && placed && miss_ms < 4.0, "PLAY into a running master: %d sixteenths, placed %d, %.2f ms off", g_n, placed, miss_ms);

    /* a clock with no transport: PLAY starts at once */
    fresh(100.0, 3.0);
    run(1.0);
    en_play(1);
    run(0.15);
    CHECK(en_playing && en_ext, "PLAY on a clock with no transport: playing %d, following %d", en_playing, en_ext);

    /* a clock that appears while the grid plays is taken over without a stop; lost again its tempo is held for 10 s, then the piece's comes back */
    fresh(0.0, 3.0);
    en_set(P_TEMPO, 128);
    en_play(1);
    run(2.0);
    m_bpm(132.0);
    m_next = now();
    run(5.0);
    CHECK(en_ext && en_par_now(P_TEMPO) == 132, "a clock while playing: following %d at %d", en_ext, en_par_now(P_TEMPO));
    m_bpm(0.0);
    i = (unsigned)g_n;
    run(9.5);
    CHECK(en_playing && en_ext && en_par_now(P_TEMPO) == 132, "9.5 s of silence: following %d at %d", en_ext, en_par_now(P_TEMPO));
    run(4.0);
    CHECK(en_playing && !en_ext && en_par_now(P_TEMPO) == 128, "the clock lost: playing %d, following %d at %d", en_playing, en_ext, en_par_now(P_TEMPO));
    for (; i + 1 < (unsigned)g_n; i++)
        CHECK(g_at[i + 1] - g_at[i] > 4500.0 && g_at[i + 1] - g_at[i] < 5600.0, "the clock lost: a sixteenth of %.0f frames", g_at[i + 1] - g_at[i]);

    /* Sync USB and TRS play on their clock alone: PLAY waits for it, its silence stops the music, its return goes on */
    for (i = EN_SYNC_USB; i <= EN_SYNC_TRS; i++) {
        int from, last;
        fresh(0.0, 3.0);
        en_sync((int)i);
        m_src = i == EN_SYNC_USB ? EN_CLK_USB : EN_CLK_TRS;
        en_set(P_TEMPO, 128);
        g_n = 0;
        en_play(1);
        run(15.0);
        CHECK(!en_playing && en_cued && !g_n, "Sync %u, PLAY with no clock ever: playing %d, waiting %d, %d sixteenths", i, en_playing, en_cued, g_n);
        m_next = now();
        m_bpm(150.0);
        run(5.3);
        CHECK(en_playing && en_par_now(P_TEMPO) == 150 && g_pos[0] == 0 && g_n >= 49 && g_n <= 52, "Sync %u, the clock it waited for: playing %d at %d, %d sixteenths in 5.3 s", i, en_playing, en_par_now(P_TEMPO), g_n);
        m_mark();
        m_send(EN_CLK_START, 0);
        run(5.0);
        m_bpm(0.0);
        from = g_n;
        run(0.4);
        CHECK(!en_playing && en_cued && !en_ext && g_n - from <= 4, "Sync %u, 0.4 s of silence: playing %d, waiting %d, %d sixteenths more", i, en_playing, en_cued, g_n - from);
        from = g_n;
        last = g_pos[g_n - 1];
        run(20.0);
        CHECK(!en_playing && en_cued && g_n == from, "Sync %u, 20 s of silence: playing %d, waiting %d, %d sixteenths", i, en_playing, en_cued, g_n - from);
        m_next = now();
        m_bpm(140.0);
        run(5.0);
        CHECK(en_playing && en_par_now(P_TEMPO) == 140 && g_n - from >= 44 && g_n - from <= 48, "Sync %u, the clock back: playing %d at %d, %d sixteenths in 5 s", i, en_playing, en_par_now(P_TEMPO), g_n - from);
        CHECK(((g_pos[from] - last) & 15) <= 1, "Sync %u, the clock back: from sixteenth %d, it stopped on %d", i, g_pos[from], last);
        m_bpm(0.0);
        run(1.0);
        en_play(0);
        run(0.1);
        m_next = now();
        m_bpm(140.0);
        run(2.0);
        CHECK(!en_playing && !en_cued, "Sync %u, stopped by hand in the silence: playing %d, waiting %d", i, en_playing, en_cued);
        m_mark();
        m_send(EN_CLK_START, 0);
        g_n = 0;
        run(5.0);
        measure(1);
        CHECK(placed && miss_ms < 4.0, "Sync %u, a start after the silence: placed %d, %.2f ms off", i, placed, miss_ms);
    }

    /* AUTO in the silence: PLAY goes at the held tempo, and the clock's return is taken up without a stop */
    {
        int from;
        fresh(150.0, 3.0);
        run(1.0);
        m_mark();
        m_send(EN_CLK_START, 0);
        run(5.0);
        m_bpm(0.0);
        run(3.0);
        en_play(0);
        run(1.0);
        from = g_n;
        en_play(1);
        run(2.0);
        CHECK(en_playing && en_par_now(P_TEMPO) == 150 && g_n - from >= 19 && g_n - from <= 21, "AUTO, PLAY in the silence: playing %d at %d, %d sixteenths in 2 s", en_playing, en_par_now(P_TEMPO), g_n - from);
        m_next = now();
        m_bpm(140.0);
        from = g_n;
        run(5.0);
        CHECK(en_playing && en_par_now(P_TEMPO) == 140 && g_n - from >= 45 && g_n - from <= 48, "AUTO, the clock back: playing %d at %d, %d sixteenths in 5 s", en_playing, en_par_now(P_TEMPO), g_n - from);
    }

    /* Sync USB chosen while the piece plays at its own tempo: it waits for a clock and goes on; INT chosen in the wait goes on at once */
    fresh(0.0, 0.0);
    en_set(P_TEMPO, 128);
    en_play(1);
    run(2.0);
    en_sync(EN_SYNC_USB);
    run(3.0);
    CHECK(!en_playing && en_cued, "USB chosen with no clock: playing %d, waiting %d", en_playing, en_cued);
    m_next = now();
    m_bpm(100.0);
    run(2.0);
    CHECK(en_playing && en_par_now(P_TEMPO) == 100, "USB chosen, then a clock: playing %d at %d", en_playing, en_par_now(P_TEMPO));
    en_sync(EN_SYNC_TRS);
    run(1.0);
    CHECK(!en_playing && en_cued, "from USB to a silent TRS: playing %d, waiting %d", en_playing, en_cued);
    en_sync(EN_SYNC_OFF);
    run(1.0);
    CHECK(en_playing && !en_ext && en_par_now(P_TEMPO) == 128, "INT chosen in the wait: playing %d at %d", en_playing, en_par_now(P_TEMPO));

    /* AUTO: the other input takes over from a silent one */
    fresh(120.0, 0.0);
    run(1.0);
    m_bpm(0.0);
    run(2.0);
    m_src = EN_CLK_TRS;
    m_next = now();
    m_bpm(100.0);
    run(4.0);
    CHECK(en_ext && en_par_now(P_TEMPO) == 100, "from USB to TRS: following %d at %d", en_ext, en_par_now(P_TEMPO));

    /* two inputs at once: the first holds; the Sync setting leaves one or both out */
    fresh(120.0, 0.0);
    run(1.0);
    for (i = 0; i < 200; i++) {
        en_clock(EN_CLK_TRS, EN_CLK_TICK, 0, (uint32_t)(int32_t)now());
        run(0.03);
    }
    CHECK(en_par_now(P_TEMPO) == 120, "two inputs: played at %d", en_par_now(P_TEMPO));
    en_sync(EN_SYNC_TRS);
    run(0.5);
    CHECK(!en_ext, "Sync TRS follows USB");
    en_sync(EN_SYNC_USB);
    run(0.5);
    CHECK(en_ext, "Sync USB does not follow USB");
    en_sync(EN_SYNC_OFF);
    run(0.5);
    m_send(EN_CLK_START, 0);
    run(0.5);
    CHECK(!en_ext && !en_playing, "Sync INT follows");

    printf(fails ? "sync: %d FAILED\n" : "sync: ok\n", fails);
    return fails != 0;
}
