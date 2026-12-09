/* SPDX-License-Identifier: GPL-3.0-only */
/* AMB-1 in the browser: the host simulator (host/amb_host.c: the whole app, UI and instrument,
 * against a simulated FM-1) compiled to WebAssembly and run in an AudioWorklet (from X0X's). The worklet asks
 * for audio; producing it advances the device's clock one millisecond at a time, which runs the
 * engine every 256 samples (the I2S half buffer) and the UI every 16 ms, as on the FM-1. The page
 * sends input, and reads the screen, the lights and the saved objects back through these exports.
 *
 *   web/emu/build.sh   ->  build/emu/amb.wasm (+ the page) */
#include <stdint.h>

static void web_audio(const int32_t *blk, uint32_t n);
#include "../../host/amb_host.c"

#undef __attribute__

/* output ring, stereo float, filled by run_ms, drained by web_render */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r;
static void web_audio(const int32_t *blk, uint32_t n)
{
    uint32_t k;
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_w++ % RING) * 2u;
        ring[i] = (float)blk[2 * k] / 8388608.0f;
        ring[i + 1] = (float)blk[2 * k + 1] / 8388608.0f;
    }
}

static float out_l[1024], out_r[1024];
__attribute__((used, visibility("default"))) float *web_out_l(void) { return out_l; }
__attribute__((used, visibility("default"))) float *web_out_r(void) { return out_r; }

/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
__attribute__((used, visibility("default"))) void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        run_ms(1);
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

__attribute__((used, visibility("default"))) void web_boot(void)
{
    ui_splash_ms = 3200u;                        /* the boot cards, as on the FM-1 */
    boot();
}
__attribute__((used, visibility("default"))) void web_seed(uint32_t s) { host_seed = s; }   /* before web_boot */
__attribute__((used, visibility("default"))) void web_root(uint32_t lo, uint32_t hi) { host_root = (uint64_t)hi << 32 | lo; }   /* before web_boot: every random stream from it (0: their constants) */
__attribute__((used, visibility("default"))) void web_buttons(uint32_t m) { held_btn = m; }
__attribute__((used, visibility("default"))) void web_keys(uint32_t m) { held_keys = m; }
__attribute__((used, visibility("default"))) void web_enc(int role, int32_t n)
{
    if (role >= 0 && role < NE)
        enc_acc[role] += n;
}
__attribute__((used, visibility("default"))) void web_master(uint32_t v) { master = v > 4096u ? 4096u : v; }
__attribute__((used, visibility("default"))) uint32_t web_lit_buttons(void) { return lit_btn; }
__attribute__((used, visibility("default"))) uint32_t web_lit_keys(void) { return lit_keys; }
__attribute__((used, visibility("default"))) uint16_t *web_fb(void) { return fb; }
__attribute__((used, visibility("default"))) uint32_t web_blits(void) { return blits; }
__attribute__((used, visibility("default"))) uint32_t web_now(void) { return now_ms; }
__attribute__((used, visibility("default"))) uint32_t web_cpu(void) { return cpu_pct; }

/* saved objects: the page keeps them (localStorage) and gives them back before boot */
__attribute__((used, visibility("default"))) uint8_t *web_store(uint32_t obj) { return obj < OBJ_NOBJ ? store[obj] : 0; }
__attribute__((used, visibility("default"))) int web_store_len(uint32_t obj) { return obj < OBJ_NOBJ ? store_len[obj] : -1; }
__attribute__((used, visibility("default"))) void web_store_set_len(uint32_t obj, int n)
{
    if (obj < OBJ_NOBJ)
        store_len[obj] = n < 0 ? -1 : n > (int)PLAT_STORE_MAX ? (int)PLAT_STORE_MAX : n;
}
__attribute__((used, visibility("default"))) uint32_t web_store_writes(void) { return store_writes; }
__attribute__((used, visibility("default"))) uint32_t web_nobj(void) { return OBJ_NOBJ; }
__attribute__((used, visibility("default"))) uint32_t web_store_max(void) { return PLAT_STORE_MAX; }

static float bg_out[12];                         /* for the stream view's background: what the screen shows */
static void bg_rgb(int at, uint16_t c)
{
    bg_out[at] = (float)(c >> 11) / 31.0f;
    bg_out[at + 1] = (float)((c >> 5) & 63u) / 63.0f;
    bg_out[at + 2] = (float)(c & 31u) / 31.0f;
}
/* the stream view's background: the screen theme's primary, accent and ground */
__attribute__((used, visibility("default"))) float *web_bg(void)
{
    bg_rgb(0, th->pad);
    bg_rgb(3, th->acc);
    bg_rgb(6, th->bg);
    bg_rgb(9, th->acid);
    return bg_out;
}

/* ---- the preset list and what is playing, for the page (and the tests) ---- */
#define WEBX __attribute__((used, visibility("default")))
WEBX int web_ngenre(void) { return EN_NGENRE; }
WEBX float web_comp_gr(void) { return en_comp_gr; }     /* dB the master's compressor and limiter take now */
WEBX float web_lim_gr(void) { return en_lim_gr; }
WEBX int web_npiece(void) { return NPIECES; }
WEBX const char *web_genre_name(int g) { return en_genre_name(g); }
WEBX int web_style_at(int pos) { return en_style_at(pos); }   /* the style at a place in the STYLE knob's order (the browser lists them so) */
WEBX const char *web_piece_name(int g, int i) { return en_piece_name_g(g, i); }
WEBX void web_select(int g, int i) { ui_select_preset(g, i); }
WEBX int web_cur_genre(void) { return proj.genre; }
WEBX int web_cur_piece(void) { return proj.piece; }
WEBX void web_trk(int mute, int solo) { ui_trk_set(mute, solo); }   /* the tracks' mutes and solos (EN_TR_* bits) as the player's: a voice alone for the tests, held through CHANGE */
WEBX int web_par(int p) { return (unsigned)p < P_NPARAMS ? proj.par[p] : -32768; }
WEBX int web_nparams(void) { return P_NPARAMS; }
WEBX void web_set(int p, int v) { en_set(p, v); }   /* a parameter straight to the engine (the sound auditions: tests/dark/render_sounds.mjs) */
WEBX void web_part_style(int group, int g) { en_part_style(group, g); }   /* one style group (PS_*) played by style g: a hybrid for the tests (render_wav.mjs --hybrid) */
WEBX void web_fill(int kind) { en_fill_kind(kind); }   /* a fill on the next bar line (the fill auditions: tests/dark/render_fills.mjs) */
WEBX void web_section(int cmd) { en_section(cmd); }   /* a breakdown, a build or the drop (EN_CMD_*) on the next bar (tests/dark/render_sections.mjs) */
WEBX void web_bass_filter(int type) { en_bass_filter(type); }   /* the bass filter's type (EN_BF_*): the filter auditions (tests/dark/render_bassfilter.mjs) */
WEBX void web_bass_home(void) { en_bass_home(); }   /* the bass sound playing is home: a sound audition plays at its own loudness (tests/dark/render_sounds.mjs) */
WEBX int web_snd_par(int k)                      /* the sound parameters: 0 pad, 1 bass, 2 acid, 3 pluck, 4 .. 7 the kick, snare, hat and perc kits */
{
    static const int SP[8] = {P_PADTONE, P_DR_INST, P_AC_WAVE, P_CM_SND, P_KIT_KICK, P_KIT_SNARE, P_KIT_HAT, P_KIT_PERC};
    return (unsigned)k < 8u ? SP[k] : -1;
}
WEBX const char *web_snd_name(int k, int v)      /* sound v of web_snd_par(k), by name */
{
    return k == 0 ? EN_PAD_SOUND[v] : k == 1 ? EN_DRONE_SOUND[v] : k == 2 ? EN_ACID_SOUND[v] : k == 3 ? EN_CM_SOUND[v] : EN_KIT_NAME[v];
}
WEBX int web_pat(int p, int l) { return (unsigned)p < EN_NPAT && (unsigned)l < EN_NLANE ? en_pats[p][l] : -1; }
WEBX int web_pool(void) { return proj.pool; }
WEBX const char *web_build_id(void) { return "DUBPLATE (DARK-1 and PERF-1 engine, GPL-3.0-only)"; }
/* the factory recipe of (g,i) straight from the engine's table: param p (-32768 if out of range) */
WEBX int web_recipe_par(int g, int i, int p)
{
    static int16_t par[P_NPARAMS];
    static uint16_t pool;
    if ((unsigned)g >= EN_NGENRE || (unsigned)i >= NPIECES || (unsigned)p >= P_NPARAMS)
        return -32768;
    en_piece_g(g, i, par, &pool);
    return par[p];
}
/* an FNV-1a hash over every factory recipe: the page shows it, the tests compare it to the one the native tool computes */
WEBX uint32_t web_preset_hash(void)
{
    static int16_t par[P_NPARAMS];
    static uint16_t pool;
    uint32_t h = 2166136261u;
    int g, i, p;
    for (g = 0; g < EN_NGENRE; g++)
        for (i = 0; i < NPIECES; i++) {
            en_piece_g(g, i, par, &pool);
            for (p = 0; p < P_NPARAMS; p++)
                h = (h ^ (uint16_t)par[p]) * 16777619u;
            h = (h ^ pool) * 16777619u;
        }
    return h;
}
WEBX int web_store_wait(void) { return ui.store_wait; }
WEBX uint32_t web_sel_log(int k) { return (unsigned)k < 4u ? ui_sel_log[k] : 0u; }
WEBX uint32_t *web_sel_ring(void) { return &ui_sel_ring[0][0]; }

/* the buses' peaks into their clips since the last read (the tools measure the levels the clips' thresholds stand on) */
WEBX float web_dbus_pk(void) { const float p = en_dbus_pk; en_dbus_pk = 0.0f; return p; }
WEBX int web_epar(int p) { return en_par_now(p); }   /* a parameter as the engine has it (web_par: as the UI has it) */
WEBX float web_probe(int k) { const float p = (unsigned)k < EN_PROBE_N ? en_probe[k] : 0.0f; if ((unsigned)k < EN_PROBE_N) en_probe[k] = 0.0f; return p; }   /* the mix's peaks to the master (EN_PROBE_*), held until read */
WEBX float web_bbus_pk(void) { const float p = en_bbus_pk; en_bbus_pk = 0.0f; return p; }
