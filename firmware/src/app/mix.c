/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build: dj.c includes it, next to the auto-DJ. */

/* THE MIX: the next piece comes in over one section of the piece playing, never by a cut. The old piece plays its OUTRO, or
 * its breakdown and build; the new piece's parts come over a style group at a time on phrase lines, and the new piece lands alone on its
 * groove A after an OUTRO, on the drop after a breakdown. The waves: the hats and the perc first, the kick and the snare last, the bass on
 * the middle line with the key (the pool, the root, the chords), the pad, the lead and the pluck on lines of their own among the rest. Until
 * the key comes over, an incoming pad, lead or pluck plays only the notes both keys share (en_snap_pool). The tempo glides bar by bar; two
 * tempos more than 12 BPM apart take the breakdown and jump on the drop. The shared settings (the MIX group: swing, the sends, the buses)
 * come over on the landing.
 *
 * The old piece is kept in its slot as the mix begins; the groups come over from the new piece's slot (project_take_groups), so the piece
 * that lands is the new one as it was left, and proj.piece names it from the landing on.
 *
 * A style mix (a style cued by hand) is the same mix into the new style's piece of the same number. As it begins, the old piece is kept in
 * its own bank and the new style's bank comes into the slots (project_load_style); each group that comes over plays in the new style
 * (en_part_style), the style's latched effects come with the bass, and the style heard (proj.genre: the screen, the scene) changes on the
 * landing. */
enum { MX_OUTRO, MX_BREAK };
enum { MX_IDLE, MX_WAIT, MX_RUN };             /* no mix; one waiting for the next phrase line; one running */
#define MX_LAND 255                            /* a group's line: the landing */
#define MX_TEMPO_JUMP 12                       /* BPM: tempos further apart jump on the drop */
#define MX_HAND_MAX 32                         /* bars: a hand cue's mix at most (LENGTH beyond it is the auto-DJ's) */
#define MX_TONAL (1u << PS_PAD | 1u << PS_LEAD | 1u << PS_PLUCK)
static struct {
    uint8_t state, to, span, dj;               /* the incoming piece; MX_OUTRO or MX_BREAK; the auto-DJ's mix */
    uint8_t g;                                 /* the incoming piece's style (proj.genre's, but for a style mix) */
    uint8_t bars, blen, n;                     /* the span's bars; a breakdown's bars (the build's after them); the span's bar about to start */
    uint8_t line[PS_N];                        /* the span bar each group comes over on (MX_LAND: on the landing) */
    uint16_t over, snap;                       /* the groups come over (a bit each); the pitch classes both keys share (a bit each, C = bit 0) */
    uint16_t old;                              /* of those, the groups from a piece cued before (a retarget): taken again on the landing */
    int16_t t0, t1;                            /* the tempo heard as the mix began (or was retargeted); the new piece's */
    uint8_t n0;                                /* the span bar the glide began on (a retarget's) */
    uint8_t tjump, last_pos, cut;             /* the tempo jumps on the landing; the drum step last seen; SAVE tapped: the landing on the next bar */
} mx;

static int mixing(void) { return mx.state != MX_IDLE; }
static int mx_style(void) { return mixing() && mx.g != proj.genre; }   /* a style mix: the slots hold the incoming style */
static const char *now_name(void) { return en_piece_name_g(proj.genre, proj.piece); }   /* the piece playing's name (through a style mix, the slots are the other style's) */
static int mx_open_to(int dj) { return !mixing() || (mx.state == MX_WAIT && mx.dj && !dj); }   /* a mix may start: none running, or a hand cue over the auto-DJ's waiting one */

static uint32_t mx_tracks(unsigned groups)     /* the engine's tracks the style groups play (the key and the shared settings play none) */
{
    return (groups >> PS_TOP & 1u ? 1u << EN_TR_HATS | 1u << EN_TR_PERC : 0u) | (groups >> PS_BEAT & 1u ? 1u << EN_TR_KICK | 1u << EN_TR_SNARE : 0u) |
           (groups >> PS_BASS & 1u ? 1u << EN_TR_DRONE : 0u) | (groups >> PS_LEAD & 1u ? 1u << EN_TR_ACID : 0u) |
           (groups >> PS_PAD & 1u ? 1u << EN_TR_PAD : 0u) | (groups >> PS_PLUCK & 1u ? 1u << EN_TR_PLUCK : 0u);
}

static uint16_t mx_shared(void)                /* the pitch classes both keys share, heard as they sound; under 3, the old root, its fifth and their octaves */
{
    const slot_t *s = &proj.slot[mx.to];
    const uint32_t p = (uint32_t)s->pool | 1u, r = (uint32_t)(s->par[P_ROOT] % 12);
    const uint32_t both = pool_abs() & ((p << r | p >> (12u - r)) & 0xFFFu);
    const int home = sound_root();
    return (uint16_t)(pool_count(both) >= 3 ? both : 1u << home | 1u << (home + 7) % 12);
}

static void mx_plan(void)                      /* each group's line: the span's phrase lines after its first, the breakdown's build */
{
    uint8_t ln[32];
    int nl = 0, b;
    const int end = mx.span == MX_BREAK ? mx.blen : mx.bars;
    for (b = 4; b < end && nl < 31; b += 4)
        ln[nl++] = (uint8_t)b;
    if (mx.span == MX_BREAK)
        ln[nl++] = mx.blen;                    /* (the build's start: the bass and the key) */
    else if (nl == 1)
        ln[nl++] = (uint8_t)(ln[0] + 2);       /* one line: two waves two bars apart */
    mx.line[PS_TOP] = ln[0];
    mx.line[PS_BASS] = mx.line[PS_HARM] = mx.span == MX_BREAK ? mx.blen : ln[nl / 2];
    mx.line[PS_BEAT] = mx.span == MX_BREAK ? MX_LAND : ln[nl - 1];
    mx.line[PS_PAD] = ln[dj_rand(nl)];
    mx.line[PS_LEAD] = ln[dj_rand(nl)];
    mx.line[PS_PLUCK] = ln[dj_rand(nl)];
    mx.line[PS_MIX] = MX_LAND;
}

static void mx_snap_send(void)                 /* the incoming pad, lead and pluck snap until the incoming key is heard: to what the key heard shares with it */
{
    const unsigned to = (unsigned)(mx.over & ~mx.old);   /* (the groups from the piece the mix goes to) */
    const unsigned groups = to >> PS_HARM & 1u ? 0u : mx.old >> PS_HARM & 1u ? to & MX_TONAL : mx.over & MX_TONAL;
    en_snap_pool(groups, mx.snap);
}

static void mx_bring(unsigned groups)          /* the new piece's groups come over now (on the bar line, the caller on a bar's last step; or at once, for a take) */
{
    const int was = sound_root();
    const uint16_t pool = proj.pool;
    groups &= PG_PIECE & (~(unsigned)mx.over | mx.old);
    if (!groups)
        return;
    if (groups >> PS_HARM & 1u)
        ui.key_on = 0, ui.dj_walk = 0;         /* (the drop's key change and the root walk belong to the old key) */
    mx.over = (uint16_t)(mx.over | groups);
    mx.old = (uint16_t)(mx.old & ~groups);
    mx_snap_send();                            /* (before the sounds: a new pad tone breathes at once) */
    project_take_groups(mx.to, groups);
    project_apply_groups_g(groups, mx.g);
    if (mx_style() && (groups >> PS_BASS & 1u))
        genre_fx(mx.g);                        /* (a style's latched effects come with its bass) */
    mood_apply();
    if ((groups >> PS_HARM & 1u) && mx.dj && ui.dj_on && ui.key_set % 6 == KEY_WALK)
        dj_walk_root(was, pool);               /* Key: WALK steps on the key's line */
    en_mix_in(mx_tracks(mx.over));
}

static void mx_land(void)                      /* the rest comes over, and the new piece plays alone from the next bar */
{
    char t[12] = "PIECE ";
    const int style = mx_style();
    mx_bring(PG_PIECE);
    if (style) {                               /* a style mix: the new style is the style heard now */
        proj.genre = mx.g;
        ui.dj_order = 0;                       /* (a new style: a new round of pieces) */
        crate_until = plat_ms() + 1500u;       /* (its picture in the crate a moment, as a style switched) */
    }
    project_land(mx.to);
    en_mix_in(0);
    en_snap_pool(0, 0);
    if ((mx.span == MX_OUTRO || mx.cut || mx.state == MX_WAIT) && en_playing)
        sec_ask(EN_CMD_A);                  /* (by way of the drop from a breakdown or a build; a breakdown mix's own build drops by itself) */
    ui.dj_toff = 0;
    wander_send(P_TEMPO);
    ui.dj_round = 0;                           /* the auto-DJ's rounds and its ramp start over with the piece */
    dj_roll_rounds();
    ui.dj_phase = 0, ui.dj_n = 0, ui.dj_way = DJ_WAY_FULL, ui.dj_blen = 0, ui.dj_fk = 0;
    ui.roll_due = 0;
    if (ui.dj_on)
        dj_choose(DJ_G(), ui.dj_piece && ui.dj_nr <= 1);
    ui.own_ok = 0;
    ui.ch_part = EN_PART_INTRO;                /* (CHANGE waits for the piece's next part) */
    ui.w_n = 0;
    piece_press(EN_SD_PIECE, 1);
    mx.state = MX_IDLE;
    caps(t + 6, now_name(), 4);
    say(style ? en_genre_name(proj.genre) : t, style ? t : 0);
    label_show();
}

static int mx_jumps(int t0, int t1) { return t1 - t0 > MX_TEMPO_JUMP || t0 - t1 > MX_TEMPO_JUMP; }   /* tempos too far apart to glide */
/* A mix's span from tempo t0 to t1 over `bars` bars (at least 8): tempos a jump apart go by the breakdown; a breakdown's span is its bars
 * and the build's, the drop on a phrase line */
static mx_shape_t mx_shape(int t0, int t1, int span, int bars)
{
    mx_shape_t s;
    s.span = (uint8_t)(mx_jumps(t0, t1) ? MX_BREAK : span);
    bars = bars < 8 ? 8 : bars > 128 ? 128 : bars & ~3;
    s.blen = 0;
    if (s.span == MX_BREAK) {
        const int build = en_build_bars();
        int blen = bars - build < 4 ? 4 : bars - build;
        blen += (4 - (blen + build) % 4) % 4;  /* (the drop on a phrase line) */
        s.blen = (uint8_t)blen;
        bars = blen + build;
    }
    s.bars = (uint8_t)bars;
    return s;
}
static int mx_tempo_now(void) { return proj.par[P_TEMPO] + ui.dj_toff; }

/* A mix into style g's piece `to` over `bars` bars of the span, from the next phrase line (mx_shape). dj: the auto-DJ's (Key: WALK steps
 * with it). */
static void mx_start_g(int g, int to, int span, int bars, int dj)
{
    if ((mixing() && !mx_open_to(dj)) || (g == proj.genre && to == proj.piece) || (unsigned)to >= NPIECES || (unsigned)g >= EN_NGENRE)
        return;
    if (g != proj.genre && ui.store_wait) {    /* a store is being written (the fade): its bank stays until it is */
        say("STORING", "ONE MOMENT");
        return;
    }
    if (ui.rec_keys)
        rec_stop();
    dv_restore();                              /* (the old piece kept as it is, without CHANGE's rolls and FLIP's moves) */
    roll_restore();
    wander_state_clear(7);
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    if (g == proj.genre)
        project_keep();
    else if (project_load_style(g) != 0)
        say(en_genre_name(proj.genre), "NOT WRITTEN");   /* (a piece saved in the old style that the flash did not take) */
    mx.g = (uint8_t)g;
    mx.to = (uint8_t)to, mx.dj = (uint8_t)(dj != 0), mx.over = mx.old = 0, mx.n0 = 0;
    mx.t0 = (int16_t)mx_tempo_now();
    mx.t1 = proj.slot[to].par[P_TEMPO];
    mx.tjump = (uint8_t)mx_jumps(mx.t0, mx.t1);
    {
        const mx_shape_t s = mx_shape(mx.t0, mx.t1, span, bars);
        mx.span = s.span, mx.bars = s.bars;
        if (s.span == MX_BREAK)
            mx.blen = s.blen;
    }
    mx.snap = mx_shared();
    mx_plan();
    mx.state = MX_WAIT;
    mx.cut = 0;
    mx.last_pos = en_drum_pos;
}
static void mx_start(int to, int span, int bars, int dj) { mx_start_g(proj.genre, to, span, bars, dj); }   /* a mix inside the style */

/* A hand cue locked during a mix that has begun (running, or a take brought a part over) retargets it: the groups not over come from the
 * new cue on their lines; those over stay on the piece cued before until the landing takes them again from the new one. The tempo glides
 * from where it is to the new piece's over the bars left (or jumps on the landing, more than 12 BPM apart). */
static void mx_retarget_now(int to)
{
    mx.old = mx.over;
    mx.to = (uint8_t)to, mx.dj = 0;
    mx.snap = mx_shared();
    mx_snap_send();
    mx.t0 = (int16_t)(proj.par[P_TEMPO] + ui.dj_toff);
    mx.t1 = proj.slot[to].par[P_TEMPO];
    mx.tjump = (uint8_t)mx_jumps(mx.t0, mx.t1);
    mx.n0 = mx.state == MX_RUN ? mx.n : 0;
}
static void mx_retarget(int to)
{
    if (to != mx.to)
        mx_retarget_now(to);
}

static void mx_cue(int to, int bars)           /* a hand cue locked, the composer on: a mix from the next phrase line, or the mix begun retargeted */
{
    if (mixing() && (mx.state == MX_RUN || mx.over || mx_style())) {   /* (a style mix's slots are the new style's: a piece cued is one of them) */
        mx_retarget(to);
        return;
    }
    if (mixing())
        mx.state = MX_IDLE;                    /* (a mix still waiting for its line, nothing over: the cue's replaces it) */
    mx_start(to, MX_OUTRO, bars, 0);
}

/* A style locked during a mix retargets it, as a piece cued does: the style's bank comes into the slots, and the mix goes on into its piece
 * of the number the mix was going to. The groups not over come in the new style on their lines; those over change on the landing. Back to the
 * style playing, the mix goes into that style's piece. */
static void mx_style_retarget(int g)
{
    if (g == mx.g)
        return;
    if (project_load_style(g) != 0)
        say(en_genre_name(mx.g), "NOT WRITTEN");
    mx.g = (uint8_t)g;
    mx_retarget_now(mx.to);
}

static void mx_style_cue(int g, int bars)      /* a style locked by hand, the composer on: a mix into its piece of the same number (over an auto-DJ mix still
                                                 * waiting), or the mix begun retargeted */
{
    if (mixing() && !mx_open_to(0)) {
        mx_style_retarget(g);
        return;
    }
    if (mixing())
        mx.state = MX_IDLE;                    /* (the auto-DJ's mix still waiting: the player's wins) */
    mx_start_g(g, proj.piece, MX_OUTRO, bars, 0);
}

static void mx_rec(int part)                  /* a take entering a part during a mix (waiting or running): the part's wave over at once, the take then the incoming piece's */
{
    static const uint8_t WAVE[NJV] = {1u << PS_PLUCK, 1u << PS_PAD, 1u << PS_LEAD, 1u << PS_BASS | 1u << PS_HARM, 1u << PS_TOP | 1u << PS_BEAT};
    if (mixing())
        mx_bring(WAVE[part % NJV]);
}

static const char *const MX_WAVE_NAME[PS_N] = {"HATS", "KICK", "BASS", "", "LEAD", "PLUCK", "PAD", ""};   /* (the key comes with the bass, the shared settings with the landing) */
#define MX_WAVE(g) ((g) != PS_HARM && (g) != PS_MIX)

static uint16_t mx_col(void) { return K_ACC; }   /* the incoming piece's colour on the screen */

static void mx_key_name(char *t)               /* the incoming piece's key, as the header says it: "F PHR" */
{
    const slot_t *s = &proj.slot[mx.to];
    const int m = s->par[P_MODE];
    const char *mn = mode_short(m, s->pool);
    int j = 0, k;
    for (k = 0; k < 3 && EN_NOTE_NAME[s->par[P_ROOT] % 12][k]; k++)
        t[j++] = EN_NOTE_NAME[s->par[P_ROOT] % 12][k];
    t[j++] = ' ';
    for (k = 0; k < 3 && mn[k]; k++)
        t[j++] = mn[k] >= 'a' && mn[k] <= 'z' ? (char)(mn[k] - 32) : mn[k];
    t[j] = 0;
}

static int mx_start_at(void)                   /* the span's first bar, in bars from the start of this bar (mx_tick counts a bar on its last step: until
                                                * the bar line, a bar less) */
{
    const int counted = mx.last_pos == EN_NSTEP - 1 && en_drum_pos == EN_NSTEP - 1;
    return mx.state == MX_WAIT ? 4 - en_phrase_bar() : counted - (int)mx.n;
}

static int mx_flip(void)                      /* FLIP during a running mix: the next wave not yet over or on its way comes on the next bar line; 0 when none is left */
{
    const int next = mx.n + 1;
    int g, best = -1;
    if (mx.state != MX_RUN || mx.cut)
        return 0;
    for (g = 0; g < PS_N; g++)                 /* (the key comes with the bass; the shared settings only on the landing) */
        if (MX_WAVE(g) && !(mx.over >> g & 1u) && mx.line[g] > next && (best < 0 || mx.line[g] < mx.line[best]))
            best = g;
    if (best < 0)
        return 0;
    mx.line[best] = (uint8_t)next;
    if (best == PS_BASS)
        mx.line[PS_HARM] = (uint8_t)next;
    say(MX_WAVE_NAME[best], "NEXT BAR");
    return 1;
}

static void mx_cut(void)                      /* SAVE tapped during a mix: every group not over comes over on the next bar, the new piece alone from it */
{
    char t[12] = "PIECE ";
    mx.cut = 1;
    caps(t + 6, piece_name(mx.to), 4);
    say(t, "NEXT BAR");
}

static void mx_tag(char *t)                    /* the header's word: MIX IN 3 while the mix waits for its phrase line, MIX>H07 3/6 as its waves come over */
{
    const char *s = mx.state == MX_WAIT ? "MIX IN " : "MIX>";
    int n = 0, k = 0, g;
    while (*s)
        t[n++] = *s++;
    if (mx.state == MX_WAIT) {
        t[n++] = (char)('0' + 4 - en_phrase_bar());
        t[n] = 0;
        return;
    }
    for (s = piece_name(mx.to); *s && n < 10; )
        t[n++] = *s++;
    for (g = 0; g < PS_N; g++)
        k += MX_WAVE(g) && ((mx.over & ~mx.old) >> g & 1u);
    t[n++] = ' ', t[n++] = (char)('0' + k), t[n++] = '/', t[n++] = '6', t[n] = 0;
}

static void mx_tick(void)                      /* each frame: on a bar's last step, what the next bar brings */
{
    const uint8_t p = en_drum_pos;
    unsigned due = 0;
    int g;
    if (!mixing())
        return;
    if (!en_playing) {                         /* STOP: the mix done at once, the new piece playing */
        mx_land();
        return;
    }
    if (p == mx.last_pos)
        return;
    mx.last_pos = p;
    if (p != EN_NSTEP - 1)
        return;
    if (mx.cut) {
        mx_land();
        return;
    }
    if (mx.state == MX_WAIT) {                 /* the span starts on a phrase line */
        if (en_phrase_bar() != 3)
            return;
        mx.state = MX_RUN;
        mx.n = 0;
        sec_ask(mx.span == MX_OUTRO ? EN_CMD_OUTRO : EN_CMD_BREAK);
        return;
    }
    mx.n++;
    if (mx.n >= mx.bars) {
        mx_land();
        return;
    }
    if (mx.span == MX_BREAK && mx.n == mx.blen)
        sec_ask(EN_CMD_BUILD);
    if (!mx.tjump) {                           /* the tempo, a step a bar (on the old piece's tempo until the shared settings come over) */
        ui.dj_toff = (int8_t)(mx.t0 + (mx.t1 - mx.t0) * (mx.n - mx.n0) / (mx.bars - mx.n0) - proj.par[P_TEMPO]);
        wander_send(P_TEMPO);
    }
    for (g = 0; g < PS_N; g++)
        due |= (unsigned)(mx.line[g] == mx.n) << g;
    mx_bring(due);                             /* (together, in the order a piece loads in) */
}
