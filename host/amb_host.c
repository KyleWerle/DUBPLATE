/* SPDX-License-Identifier: GPL-3.0-only */
/* AMB-1 on the host: the whole app (UI, project, engine) against a simulated FM-1 driven by a script.
 * Audio goes to a WAV, the screen to PNGs, the lights to text, MIDI out to a log. The device-only
 * parts (HAL, USB, OTA, flash driver) are replaced by plat.h implemented here. (From X0X's x0x_host.)
 *
 *   amb_host SCRIPT [OUTDIR]
 *
 * Script, one command per line (# comments):
 *   wait MS                      run the device for MS milliseconds
 *   press BTN | release BTN | tap BTN     (BTN: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+)
 *   key K down|up | tapkey K     (K: 0..26 = F3..G5, or w0..w15 white keys, b0..b10 black keys)
 *   turn ENC N [MS]              (ENC: SELECT ALGO PRESET K1 K2 K3 K4; N detents, MS apart, default 80)
 *   spin ENC N                   N detents at once, exactly N (no acceleration)
 *   master N                     MASTER pot 0..4096
 *   midi B0 B1 B2                incoming USB MIDI message (hex bytes)
 *   clock BPM                    MIDI clock ticks on USB at BPM from now on (0: none)
 *   wav FILE | wavstop           start / stop recording the output
 *   peakreset                    restart the output peak (expect peak_db_min / peak_db_max)
 *   shot FILE.png                save the screen
 *   leds                         print the lit buttons and keys
 *   expect WHAT VALUE            check state: exit 1 on mismatch; VALUE "<N" / ">N" is a bound
 *   reboot                       re-run boot (power off and on)
 *   seed N                       the seed the next boot uses (0: the first piece, exact)
 *   dj 0|1                       the auto-DJ off or on (a fresh unit has it on)
 *   mix I SPAN BARS              a mix into piece I (0-based) from the next phrase line: SPAN 0 the outro, 1 the breakdown and build
 *                                (expect mixing, mixn, mixover, mixline G)
 *   root N                       every random stream from root N, now and at each reboot (a unit's log replayed)
 *   unit ID                      from the next reboot, each power-on's root as a unit with flash ID ID makes it, the core in it
 *                                (expect boots, rootnew, corenew, seedcore)
 *   oldglob TUNE MIDI THEME      the glob in flash as version 1 wrote it (expect globlen, tune, midi, theme)
 *   hitszero                     zero the hit counters (expect drumhits, fillhits, filloff, fillaimed, fillaway, fillkindN, thincut,
 *                                thinkeep, thingated, recextra, recaway, acidfired, bldrops, afframes)
 *   restore OBJ [bad]            write an object back as a restored backup's (checked first); expect rsvalid, rsstate, storelock
 *   seamless 0/1                 a store without the fade (the sliced erase)
 *   battery N                    the battery divider's reading, 0..1023 (default: none)
 *   storefuzz SEED               fill the first style's bank with random damage (for the sanitizer runs)
 *   pick G I                     style G's piece I (as the browser's list picks it)
 *   piecemark, pickmark          remember the piece playing; pick it again (expect atmark, marksaved)
 *   snap                         FLIP's and CHANGE's knobs as they are now (expect roammoved, roamout, roamends)
 *   patmark                      the drum slots as they play now (expect markdiff, markspine, marktop; slotdiff: the stored slot)
 *   seqmove K                    one of FLIP's sequence moves (flip_seq_move; expect linesmoved)
 *   chhold, chturn               CHANGE holds a drum lane for the part; its next turn, at amount 0 (expect chseqm)
 *   objsave OBJ FILE             a flash object to a file (tests/golden/: a released save form, frozen)
 *   objload OBJ FILE             a flash object from a file (expect locked, bankver)
 *   objver OBJ V                 the object's form byte set to V (a later firmware's form)
 *   objrec OBJ N                 a bank's record size set to N (a development form of this version)
 */
#define EN_HOST 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#ifndef EN_WEB                                 /* the scenario runner's (main's) alone: the browser's libc has neither */
#include <fcntl.h>
#include <unistd.h>
#endif
#define __attribute__(x)

/* ------------------------------------------------------------ screen --- */
static uint16_t fb[240 * 240];          /* RGB565, byte-swapped as the panel takes it (gfx.c) */
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sc = (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8));
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = sc;
}
static uint32_t blits;
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    blits++;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u)
                fb[(y + j) * 240u + x + i] = px[j * w + i];
}
#include "../firmware/src/drivers/gfx.c"


/* ---------------------------------------------------------- platform --- */
#include "../firmware/src/app/plat.h"

static uint32_t now_ms, held_btn, held_keys, master = 2048;
static int32_t enc_acc[NE];
static uint32_t lit_btn, lit_keys;

uint32_t plat_ms(void) { return now_ms; }
static uint32_t boot_ms;                       /* the last power-on's ms: the stir's clock counts from it, as the unit's timer */
uint32_t plat_ticks(void) { return (now_ms - boot_ms) * 1000u; }
uint32_t plat_buttons(void) { return held_btn; }
uint32_t plat_keys(void) { return held_keys; }
int32_t plat_enc(int role)
{
    int32_t v = enc_acc[role];
    enc_acc[role] = 0;
    return v;
}
uint32_t plat_master(void) { return master; }
static uint32_t host_batt = 0xFFFFFFFFu;
uint32_t plat_battery(void) { return host_batt; }
static int host_usb;
int plat_usb_power(void) { return host_usb; }
void plat_leds(uint32_t b, uint32_t k)
{
    lit_btn = b;
    lit_keys = k;
}
static int glow_on = 1;                 /* the device's button glow (plat_glow); the lights printed are the bright ones */
void plat_glow(int on) { glow_on = on; }
void plat_play_red(int red) { (void)red; }      /* the device's PLAY colour: green, red while recording */

#define MQ 256
static uint32_t min_q[MQ], mi_w, mi_r;
static FILE *midi_log;
static uint32_t last_out;                        /* the last packet out, not clock: status << 16 | d1 << 8 | d2 */
static uint32_t midi_out_count, clock_out_count;
int plat_midi_in(uint32_t *pkt)
{
    if (mi_r == mi_w)
        return 0;
    *pkt = min_q[mi_r++ % MQ];
    return 1;
}
void plat_midi_out(uint32_t pkt)
{
    midi_out_count++;
    if (((pkt >> 8) & 0xFF) != 0xF8)
        last_out = (pkt >> 8 & 0xFFu) << 16 | (pkt >> 16 & 0xFFu) << 8 | pkt >> 24;
    if (((pkt >> 8) & 0xFF) == 0xF8) {
        clock_out_count++;
        return;
    }
    if (midi_log)
        fprintf(midi_log, "%u ms: %02X %02X %02X\n", now_ms, (pkt >> 8) & 0xFF, (pkt >> 16) & 0xFF, (pkt >> 24) & 0xFF);
}
/* the engine's MIDI out, as the device's glue sends it (USB-MIDI packet, cable 0) */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { plat_midi_out(st >> 4 | st << 8 | d1 << 16 | d2 << 24); }

/* flash: one buffer per object, kept across a simulated reboot */
static uint8_t store[OBJ_NOBJ][PLAT_STORE_MAX];
static int store_len[OBJ_NOBJ] = {-1, -1, -1, -1};
static uint32_t store_writes;
int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    int n;
    if (obj >= OBJ_NOBJ || (n = store_len[obj]) < 0)
        return -1;
    if ((uint32_t)n > max)
        n = (int)max;
    memcpy(dst, store[obj], (size_t)n);
    return n;
}
static int store_lock, rs_valid;                 /* a restored object was written (nothing else is until the restart); the last restore's check */
static int host_seamless;
int plat_store_seamless(void) { return host_seamless; }
int plat_store_locked(void) { return store_lock; }
int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    if (obj >= OBJ_NOBJ || len > PLAT_STORE_MAX)
        return -1;
    if (store_lock)
        return -8;
    memcpy(store[obj], src, len);
    store_len[obj] = (int)len;
    store_writes++;
    return 0;
}
int plat_store_restore(uint32_t obj, const void *src, uint32_t len)
{
    if (obj >= OBJ_NOBJ || len > PLAT_STORE_MAX)
        return -1;
    store_lock = 1;
    memcpy(store[obj], src, len);
    store_len[obj] = (int)len;
    store_writes++;
    return 0;
}

static uint32_t cpu_pct;
uint32_t plat_cpu_pct(void) { return cpu_pct; }
uint32_t plat_xruns(void) { return 0; }
uint32_t plat_late(void) { return 0; }
uint32_t plat_peak_pct(void) { return cpu_pct; }
uint32_t plat_cpu1_pct(void) { return 0; }
uint32_t plat_core2(void) { return 0; }

/* -------------------------------------------------------------- app --- */
#include "../firmware/src/app/app.h"
#include "../firmware/src/app/project.c"
#include "../firmware/src/app/ui.c"

/* ---------------------------------------------------------- outputs --- */
static void png_write(const char *path)
{
    /* RGB PNG with stored (uncompressed) deflate blocks: no zlib needed */
    static uint8_t raw[240 * (1 + 240 * 3)];
    FILE *f = fopen(path, "wb");
    uint32_t crc_t[256], i, j, k, n = 0, a = 1, b = 0, pos, len = sizeof raw;
    uint8_t hdr[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    for (i = 0; i < 256; i++) {
        uint32_t c = i;
        for (k = 0; k < 8; k++)
            c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_t[i] = c;
    }
    for (j = 0; j < 240; j++) {
        raw[n++] = 0;
        for (i = 0; i < 240; i++) {
            uint16_t p = fb[j * 240 + i];
            p = (uint16_t)((p >> 8) | (p << 8));
            raw[n++] = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            raw[n++] = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            raw[n++] = (uint8_t)((p & 31) * 255 / 31);
        }
    }
    for (i = 0; i < len; i++) {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }
#define PUT32(v) do { uint8_t q_[4] = {(uint8_t)((v) >> 24), (uint8_t)((v) >> 16), (uint8_t)((v) >> 8), (uint8_t)(v)}; fwrite(q_, 1, 4, f); } while (0)
    fwrite(hdr, 1, 8, f);
    {
        uint8_t ih[17] = {'I', 'H', 'D', 'R', 0, 0, 0, 240, 0, 0, 0, 240, 8, 2, 0, 0, 0};
        uint32_t c = 0xFFFFFFFFu;
        PUT32(13u);
        fwrite(ih, 1, 17, f);
        for (i = 0; i < 17; i++)
            c = crc_t[(c ^ ih[i]) & 255] ^ (c >> 8);
        PUT32(~c);
    }
    {
        uint32_t nblk = (len + 65534) / 65535, zlen = 2 + len + nblk * 5 + 4, c = 0xFFFFFFFFu;
        uint8_t *z = malloc(zlen + 4), *q = z;
        memcpy(q, "IDAT", 4);
        q += 4;
        *q++ = 0x78;
        *q++ = 0x01;
        for (pos = 0; pos < len;) {
            uint32_t m = len - pos > 65535 ? 65535 : len - pos;
            *q++ = pos + m >= len ? 1 : 0;
            *q++ = (uint8_t)m;
            *q++ = (uint8_t)(m >> 8);
            *q++ = (uint8_t)~m;
            *q++ = (uint8_t)(~m >> 8);
            memcpy(q, raw + pos, m);
            q += m;
            pos += m;
        }
        *q++ = (uint8_t)(b >> 8);
        *q++ = (uint8_t)b;
        *q++ = (uint8_t)(a >> 8);
        *q++ = (uint8_t)a;
        PUT32(zlen);
        fwrite(z, 1, zlen + 4, f);
        for (i = 0; i < zlen + 4; i++)
            c = crc_t[(c ^ z[i]) & 255] ^ (c >> 8);
        PUT32(~c);
        free(z);
    }
    {
        uint8_t ie[4] = {'I', 'E', 'N', 'D'};
        uint32_t c = 0xFFFFFFFFu;
        PUT32(0u);
        fwrite(ie, 1, 4, f);
        for (i = 0; i < 4; i++)
            c = crc_t[(c ^ ie[i]) & 255] ^ (c >> 8);
        PUT32(~c);
    }
    fclose(f);
}

static FILE *wav;
static uint32_t wav_frames;
static float peak_out;
static void wav_open(const char *path)
{
    static const uint8_t h[44] = {0};
    wav = fopen(path, "wb");
    if (wav)
        fwrite(h, 1, 44, wav);
    wav_frames = 0;
}
static void wav_close(void)
{
    uint32_t bytes = wav_frames * 4, v;
    if (!wav)
        return;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav);
    v = 36 + bytes;
    fwrite(&v, 4, 1, wav);
    fwrite("WAVEfmt ", 1, 8, wav);
    v = 16;
    fwrite(&v, 4, 1, wav);
    {
        uint16_t fmt[2] = {1, 2};
        uint32_t r[2] = {44100, 44100 * 4};
        uint16_t al[2] = {4, 16};
        fwrite(fmt, 2, 2, wav);
        fwrite(r, 4, 2, wav);
        fwrite(al, 2, 2, wav);
    }
    fwrite("data", 1, 4, wav);
    fwrite(&bytes, 4, 1, wav);
    fclose(wav);
    wav = 0;
}

/* --------------------------------------------------------- the device --- */
static double audio_due_ms, render_ns_total, render_budget_ns_total;
static double clk_per_ms, clk_due_ms;          /* the clock command's ticks */
static void host_clock(int msg, int v, double ms)   /* a clock message that came at ms */
{
    en_clock(EN_CLK_USB, msg, v, en_frames - (uint32_t)(int32_t)((audio_due_ms - ms) * 44.1));
}
static uint32_t ui_due;
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

static uint32_t host_seed;                     /* 0: power-on is the first piece, exact (the tests) */
uint32_t plat_seed(void) { return host_seed; }
static uint64_t host_root;                     /* 0: every stream at its constant (the tests); the scenario's root N, the browser's web_root */
static uint64_t host_unit;                     /* the scenario's "unit ID": each power-on's root as a unit makes it, from ID and the count */
uint64_t plat_root(uint32_t boots)
{
    if (host_unit) {
        const uint64_t r = en_mix64(en_mix64(boots, EN_SD_UNIT) ^ host_unit, EN_SD_UNIT);
        return r ? r : 1u;
    }
    return host_root;
}
static uint64_t boot_root, boot_seed, last_root, last_core;   /* this power-on's root and the streams' root; the last power-on's root and core */
static uint64_t press_mark;                    /* a pressing remembered (pressmark) */
static uint16_t pat_mark[EN_NPAT][EN_NLANE];   /* the drum slots remembered (patmark) */
static int mark_g = -1, mark_i = -1;             /* the piece remembered (piecemark) */

static void boot(void)
{
    const uint32_t writes = store_writes;
    boot_ms = now_ms;
    en_init();
    project_start(plat_seed());
    last_root = boot_root, last_core = project_core_now();
    boot_root = plat_root(project_boot());
    {
        const uint64_t core = project_core(boot_root);
        boot_seed = host_unit ? en_pressing(boot_root, core) : boot_root;   /* (root N: the streams' root as given, a unit's log replayed) */
    }
    if (boot_seed) {                           /* (root 0: no reseed, the streams go on from the last power-on) */
        ui_root(boot_seed);
        ui_press_start();
    }
    project_boot_write();
    store_writes = writes;                     /* (store_writes: what the player's actions wrote; the power-on's write is every boot's) */
    project_apply();
    en_regrow();                     /* (as the device boots: the stored chords take hold now) */
    lcd_fill(0, 0, 240, 240, 0);
    ui_init();
}

static FILE *route_log;                        /* routelog FILE: each UI frame, the sections sure to come (play_stations), for tools/route_check.py */
static void route_line(void)
{
    station_t st[PS_MAX];
    const int n = play_stations(st);
    int j;
    fprintf(route_log, "%u %u %u %d %d %d %d %d", now_ms, en_bars, en_drum_pos, ring_now(), ring_queued(), en_sec, ui.dj_n, mixing());
    for (j = 0; j < n; j++)
        fprintf(route_log, " %d:%d", st[j].kind, st[j].at);
    fputc('\n', route_log);
}

static uint32_t af_frames;                     /* UI frames with CHANGE's effect on, since hitszero (expect afframes) */
static void run_ms(uint32_t ms)
{
    static int32_t blk[512];
    uint32_t i, k;
    for (i = 0; i < ms; i++) {
        now_ms++;
        while (clk_per_ms > 0.0 && clk_due_ms <= (double)now_ms) {
            host_clock(EN_CLK_TICK, 0, clk_due_ms);
            clk_due_ms += clk_per_ms;
        }
        while (audio_due_ms <= (double)now_ms) {      /* 256-frame blocks, as the device renders them */
            double t0 = now_ns(), dt;
            en_render(blk, 256, master);
#ifdef EN_WEB
            web_audio(blk, 256);
#endif
            dt = now_ns() - t0;
            render_ns_total += dt;
            render_budget_ns_total += 256.0 * 1e9 / 44100.0;
            cpu_pct = (uint32_t)(100.0 * dt / (256.0 * 1e9 / 44100.0));
            for (k = 0; k < 256; k++) {
                float l = (float)blk[2 * k] / 8388608.0f, r = (float)blk[2 * k + 1] / 8388608.0f;
                int16_t s[2];
                if (fabsf(l) > peak_out)
                    peak_out = fabsf(l);
                if (fabsf(r) > peak_out)
                    peak_out = fabsf(r);
                s[0] = (int16_t)(l * 32767.0f);
                s[1] = (int16_t)(r * 32767.0f);
                if (wav) {
                    fwrite(s, 2, 2, wav);
                    wav_frames++;
                }
            }
            audio_due_ms += 256.0 * 1000.0 / 44100.0;
        }
        if (now_ms >= ui_due) {
            ui_due = now_ms + 16;
            ui_frame();
            af_frames += ui.af_mask != 0;
            if (route_log && en_playing)
                route_line();
        } else {
            ui_input_only();
        }
    }
}

/* ---------------------------------------------------------- script --- */
static const char *const BTN_N[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                      "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_N[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};

static int find_name(const char *const *t, int n, const char *s)
{
    int i;
    for (i = 0; i < n; i++)
        if (!strcmp(t[i], s))
            return i;
    return -1;
}

static const uint8_t WHITE_K[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK_K[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static int key_of(const char *s)
{
    if (s[0] == 'w')
        return WHITE_K[atoi(s + 1) & 15];
    if (s[0] == 'b')
        return BLACK_K[atoi(s + 1) % 11];
    return atoi(s);
}

#define DJ_PLANS 1000
static int dj_plans_ending(int way)             /* of DJ_PLANS plans made at the current SHAPE, how many end that way; the plan in force is kept */
{
    const uint8_t keep_way = ui.dj_way, keep_blen = ui.dj_blen, keep_fk = ui.dj_fk, keep_parts = ui.dj_parts;
    int i, n = 0;
    for (i = 0; i < DJ_PLANS; i++) {
        ui.dj_way = DJ_WAY_FULL;                /* (the last plan breaking down, so "never twice with no breakdown" does not skew the count) */
        dj_choose(DJ_G(), 0);
        n += ui.dj_way == way;
    }
    ui.dj_way = keep_way, ui.dj_blen = keep_blen, ui.dj_fk = keep_fk, ui.dj_parts = keep_parts;
    return n;
}
/* FLIP's and CHANGE's knobs (W_KNOB) as the engine has them: a snapshot (snap), how many moved since, how many are out of their
 * style's range or sit at one of its ends (the tempo against its band) */
static int roam_snap[NWK];
static void roam_snapshot(void)
{
    int i;
    for (i = 0; i < NWK; i++)
        roam_snap[i] = en_par_now(W_KNOB[i]);
}
static int roam_count(int what)                 /* 0 moved since the snapshot, 1 out of range, 2 at an end, 3 the average move (percent of the range) */
{
    int i, n = 0, k = 0;
    for (i = 0; i < NWK; i++) {
        const int p = W_KNOB[i], v = i == WK_TEMPO ? wander_val(p, proj.par[p]) : en_par_now(p);
        int lo, hi;
        if (what == 0) {
            n += v != roam_snap[i];
            continue;
        }
        if (!en_roam(proj.genre, p, &lo, &hi) || lo >= hi)
            continue;
        if (what == 3) {
            n += abs(v - roam_snap[i]) * 100 / (hi - lo);
            k++;
            continue;
        }
        if (what == 1 && (v < lo || v > hi)) {
            printf("  roam: %s (param %d) at %d, range %d..%d\n", en_param_info(p)->name, p, v, lo, hi);
            n++;
        }
        n += what == 2 && (v == lo || v == hi);
    }
    return what == 3 ? (k ? n / k : 0) : n;
}
static int dj_order_ok(void)                    /* nine of the DJ's next pieces in a row: 1 when none repeats and they are not simply the next number up */
{
    const int keep_piece = proj.piece;
    const uint16_t keep_order = ui.dj_order;
    int k, seen = 1 << proj.piece, ok = 1, stepwise = 1;
    ui.dj_order = 0;
    for (k = 0; k < NPIECES - 1; k++) {
        const int p = dj_next_piece() - 1;
        ok &= !(seen >> p & 1);
        stepwise &= p == (proj.piece + 1) % NPIECES;
        seen |= 1 << p;
        proj.piece = (uint8_t)p;
    }
    proj.piece = (uint8_t)keep_piece;
    ui.dj_order = keep_order;
    return ok && !stepwise;
}
static int dj_arc_ok(void)                      /* 400 rounds of the arc: 1 when the groove took every step, SHAPE's and CHANGE's offsets stayed within 20 and reached past 10 both ways */
{
    const int8_t kg = ui.dj_gstep, ks = ui.dj_shoff, ke = ui.dj_eoff;
    int k, steps = 0, out = 0, lo = 0, hi = 0;
    for (k = 0; k < 400; k++) {
        dj_arc();
        steps |= 1 << (ui.dj_gstep + 1);
        out |= ui.dj_shoff < -20 || ui.dj_shoff > 20 || ui.dj_eoff < -20 || ui.dj_eoff > 20;
        lo = ui.dj_shoff < lo ? ui.dj_shoff : lo;
        hi = ui.dj_eoff > hi ? ui.dj_eoff : hi;
    }
    ui.dj_gstep = kg, ui.dj_shoff = ks, ui.dj_eoff = ke;
    return steps == 7 && !out && lo < -10 && hi > 10;
}
static int own_drums_back(void)                 /* a kin piece's drums lent, then more lends: 1 when the piece's own come back */
{
    uint16_t own[EN_NPAT][EN_NLANE];
    int p, l, k, same = 0;
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            own[p][l] = en_pats[p][l];
    ui.own_ok = 0;
    for (k = 0; k < 30 && !same; k++) {
        flip_seq_move(0);
        same = k > 0;
        for (p = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                same &= en_pats[p][l] == own[p][l];
    }
    return same;
}
static int space_ok(void)                       /* the echo's time and the reverb's type as heard: the piece's own or one of the style's */
{
    const int et = wander_val(P_ETIME, proj.par[P_ETIME]), rv = wander_val(P_RV_TYPE, proj.par[P_RV_TYPE]);
    return (et == proj.par[P_ETIME] || (en_roam_set(proj.genre, P_ETIME) >> et & 1)) && (rv == proj.par[P_RV_TYPE] || (en_roam_set(proj.genre, P_RV_TYPE) >> rv & 1));
}
static int change_lanes_back(void)              /* CHANGE holds lanes for a part, then a turn with CHANGE at 0: the lanes not back as they were (-1: none held) */
{
    int16_t before[NWQ];
    const int16_t keep_evolve = proj.par[P_EVOLVE];
    int s, tries, left = 0;
    memcpy(before, ui.w_seq, sizeof before);
    ui.ch_now = 1;
    for (tries = 0; tries < 40 && !ui.ch_seqm; tries++)
        lane_move();
    ui.ch_now = 0;
    if (!ui.ch_seqm)
        return -1;
    proj.par[P_EVOLVE] = 0;
    change_turn(0);
    proj.par[P_EVOLVE] = keep_evolve;
    for (s = 0; s < NWQ; s++)
        left += ui.w_seq[s] != before[s];
    return left | ui.ch_seqm << 8;
}
static int change_comes_back(void)              /* parts sat out and hits rolled, then a turn with CHANGE at 0: what is still out or rolled */
{
    uint8_t before[EN_NLANE][16];
    const int16_t keep_evolve = proj.par[P_EVOLVE];
    int l, s, left = 0;
    memcpy(before, (const void *)en_mod, sizeof before);
    ui.w_mute = (uint8_t)(1u << 1 | 1u << 5);   /* the hats and the acid sit out */
    change_rolls();
    if (!ui.dv_n)
        return -1;
    proj.par[P_EVOLVE] = 0;
    change_turn(0);
    proj.par[P_EVOLVE] = keep_evolve;
    for (l = 0; l < EN_NLANE; l++)
        for (s = 0; s < 16; s++)
            left += en_mod[l][s] != before[l][s];
    return ui.w_mute | left << 8 | ui.dv_n << 16;
}

static int mix_matches_slot(void)                 /* the piece playing as its slot holds it: every setting of the piece's, its scale, lines and drums */
{
    const slot_t *s = &proj.slot[proj.piece];
    int p, l;
    for (p = 0; p < P_NPARAMS; p++)
        if (!en_par_sticky(p) && project_par_group(p) != PG_PLAYER && proj.par[p] != s->par[p]) {
            printf("       (par%d %d, its slot's %d)\n", p, proj.par[p], s->par[p]);
            return 0;
        }
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            if (en_pats[p][l] != s->pats[p][l]) {
                printf("       (drum pattern %d lane %d)\n", p, l);
                return 0;
            }
    if (proj.pool != s->pool)
        printf("       (the pool %03x, its slot's %03x)\n", proj.pool, s->pool);
    return proj.pool == s->pool && !memcmp(proj.acl, s->acl, sizeof s->acl) && !memcmp(proj.cml, s->cml, sizeof s->cml) &&
           !memcmp(proj.bll, s->bll, sizeof s->bll) && !memcmp(proj.chl, s->chl, sizeof s->chl);
}
static int expect(const char *what, const char *val)
{
    int got, i;
    if (!strcmp(what, "playing"))
        got = en_playing;
    else if (!strcmp(what, "frozen"))
        got = en_frozen;
    else if (!strcmp(what, "view"))
        got = ui.view;
    else if (!strcmp(what, "dd_changes"))          /* drum drift: patterns changed, mutations, bars left */
        got = (int)en_dd_changes;
    else if (!strcmp(what, "dd_mutations"))
        got = (int)en_dd_mutations;
    else if (!strcmp(what, "dd_left"))
        got = en_dd_left;
    else if (!strcmp(what, "pattern_synced"))
        got = proj.par[P_PATTERN] == en_pat_next;
    else if (!strcmp(what, "piece"))
        got = proj.piece;
    else if (!strcmp(what, "bareven"))            /* the nearest bar line is an even bar from the play's start (a choice came in on its 2-bar line) */
        got = (en_bars + 8u) / 16u % 2u == 0u;
    else if (!strcmp(what, "pool"))               /* the scale, relative to the root (hex ok) */
        got = proj.pool;
    else if (!strcmp(what, "acidgate"))           /* the acid line's steps that play (a 16-bit mask) */
        got = en_acid_gate;
    else if (!strncmp(what, "acidoff", 7))        /* the acid line's step N: scale steps above the chord */
        got = en_acid_off[atoi(what + 7) & 15];
    else if (!strncmp(what, "acidoct", 7))        /* its octave */
        got = en_acid_oct[atoi(what + 7) & 15];
    else if (!strncmp(what, "acidkind", 8)) {     /* the acid line's step N as the page says: 0 rest, 1 note, 2 accent, 3 slide, 4 accent and slide */
        const int s = atoi(what + 8) & 15, g = en_acid_gate >> s & 1, ac = en_acid_acc >> s & 1, sl = en_acid_slide >> s & 1;
        got = !g ? 0 : ac ? (sl ? 4 : 2) : (sl ? 3 : 1);
    }
    else if (!strcmp(what, "acidacc"))
        got = en_acid_acc;
    else if (!strcmp(what, "acidslide"))
        got = en_acid_slide;
    else if (!strcmp(what, "hushed"))             /* the output is faded out (a store waiting to write) */
        got = en_hushed;
    else if (!strcmp(what, "storewait"))          /* a store is waiting for the fade */
        got = ui.store_wait;
    else if (!strcmp(what, "dirty"))              /* the bank has changes not yet in flash */
        got = project_pending();
    else if (!strcmp(what, "saved"))              /* the pieces in the bank (bit i: piece i) */
        got = (int)(project_saved(0) | project_saved(1) << 1 | project_saved(2) << 2 | project_saved(3) << 3 |
                    project_saved(4) << 4 | project_saved(5) << 5 | project_saved(6) << 6 | project_saved(7) << 7 |
                    project_saved(8) << 8 | project_saved(9) << 9);
    else if (!strcmp(what, "parsbad")) {          /* settings out of range: the playing piece's and every slot's */
        int p, i;
        got = 0;
        for (p = 0; p < P_NPARAMS; p++) {
            const en_param_t *pi = en_param_info(p);
            got += proj.par[p] < pi->lo || proj.par[p] > pi->hi;
            for (i = 0; i < NPIECES; i++)
                got += proj.slot[i].par[p] < pi->lo || proj.slot[i].par[p] > pi->hi;
        }
        for (i = 0; i < NPIECES; i++)
            got += !(proj.slot[i].pool & 1u) || (proj.slot[i].pool >> 12);
    } else if (!strcmp(what, "edited"))             /* the climb mark: bit i lit while piece i plays and SAVE would store something new */
        got = climb_far() ? 1 << proj.piece : 0;
    else if (!strcmp(what, "linesmoved"))           /* FLIP or CHANGE wrote new lines since the load or SAVE */
        got = ui.lines_moved;
    else if (!strcmp(what, "far"))                  /* how far, the five segments: 0 .. 5 */
        got = climb_far();
    else if (!strcmp(what, "store_writes"))
        got = (int)store_writes;
    else if (!strcmp(what, "clocks_out"))
        got = (int)clock_out_count;
    else if (!strcmp(what, "sixteenths"))
        got = (int)en_bars;
    else if (!strcmp(what, "ext"))
        got = en_ext;
    else if (!strcmp(what, "cued"))               /* a start waiting for the outside clock */
        got = en_cued;
    else if (!strcmp(what, "sync"))               /* the Sync setting */
        got = ui.sync;
    else if (!strcmp(what, "midi_out"))
        got = (int)midi_out_count;
    else if (!strcmp(what, "pad_level"))
        got = (int)(en_pad_level * 100.0f);
    else if (!strcmp(what, "bass_level"))
        got = (int)(en_bass_level * 100.0f);
    else if (!strcmp(what, "chordroot"))
        got = en_chord_root;
    else if (!strcmp(what, "chl"))                /* the chords stored with the piece: eight nibbles, oldest lowest (15: none) */
        got = (int)((uint32_t)proj.chl[0] | (uint32_t)proj.chl[1] << 8 | (uint32_t)proj.chl[2] << 16 | (uint32_t)proj.chl[3] << 24);
    else if (!strcmp(what, "heard")) {            /* the last eight chords heard, packed as chl */
        uint8_t h[4];
        en_chords_pack(h);
        got = (int)((uint32_t)h[0] | (uint32_t)h[1] << 8 | (uint32_t)h[2] << 16 | (uint32_t)h[3] << 24);
    } else if (!strcmp(what, "chl_n")) {            /* how many chords are stored with the piece */
        got = 0;
        while (got < 8 && (proj.chl[got >> 1] >> (4 * (got & 1)) & 15u) != 15u)
            got++;
    } else if (!strcmp(what, "chl_prefix")) {     /* the chords heard since the piece began that match the stored ones, in order */
        uint8_t h[4];
        const int n = en_chords_pack(h);
        got = 0;
        while (got < n && (h[got >> 1] >> (4 * (got & 1)) & 15u) == (proj.chl[got >> 1] >> (4 * (got & 1)) & 15u))
            got++;
    }
    else if (!strcmp(what, "chordiv")) {          /* the pad's notes as intervals over the chord's root (bits) */
        int k;
        got = 0;
        for (k = 0; k < EN_NPAD; k++)
            got |= 1 << ((en_chord[k] - en_chord_root + 120) % 12);
    }
    else if (!strncmp(what, "chord", 5))          /* chordN: pad voice N's note */
        got = en_chord[atoi(what + 5) & 3];
    else if (!strcmp(what, "buildmove"))          /* the build the engine picked: EN_BM_* */
        got = en_build_move;
    else if (!strcmp(what, "dropmove"))           /* the drop it picked: EN_DM_* */
        got = en_drop_move;
    else if (!strcmp(what, "part"))               /* the groove's part: 0 intro, 1 A, 2 B, 3 C, 4 outro */
        got = en_part;
    else if (!strcmp(what, "openleft"))           /* the style's opening: its bars to go (0: none) */
        got = en_open_left;
    else if (!strcmp(what, "sec"))                /* the section: 0 groove, 1 breakdown, 2 build */
        got = en_sec;
    else if (!strcmp(what, "fxmask"))             /* the effects held (FX menu) */
        got = (int)(uint32_t)ui.fx_mask;
    else if (!strcmp(what, "trkmute"))            /* the tracks muted (GLO held, the keys): a bit a track */
        got = ui.trk_m;
    else if (!strncmp(what, "fxk", 3))           /* fxkN: the FX knobs' values (filter, crush, throw, wash) */
        got = ui.fxk[atoi(what + 3) & 3];
    else if (!strncmp(what, "uiv", 3))            /* uivN: the settings pages' setting N (the UI's own) */
        got = *uiv(atoi(what + 3));
    else if (!strcmp(what, "chsnd"))              /* the CHANGE page: sounds, drums, parts, effects, knobs */
        got = (ui.ch_snd & 1) | ui.ch_drum << 1 | ui.ch_parts << 3 | ui.ch_fx << 4 | (ui.ch_snd >> 1 & 1) << 5;
    else if (!strcmp(what, "roammoved"))          /* FLIP's and CHANGE's knobs moved since snap */
        got = roam_count(0);
    else if (!strcmp(what, "roamout"))            /* ... out of their style's range (each printed) */
        got = roam_count(1);
    else if (!strcmp(what, "roamends"))           /* ... at an end of their style's range */
        got = roam_count(2);
    else if (!strcmp(what, "roamdist"))           /* ... how far they moved since snap, on average, in percent of their range */
        got = roam_count(3);
    else if (!strcmp(what, "tempoheard"))         /* the tempo the engine plays (FLIP's, the ramp's) */
        got = en_par_now(P_TEMPO);
    else if (!strcmp(what, "wseqs"))              /* FLIP's and CHANGE's sequence settings in force (W_SEQ slots set) */
        for (got = 0, i = 0; i < NWQ; i++)
            got += ui.w_seq[i] >= 0;
    else if (!strncmp(what, "wseq", 4))           /* wseqN: sequence slot N (-1: the piece's own; 3 the answer, 4 the lead's length, 5..10 the lanes' sources, 11..12 conditions) */
        got = ui.w_seq[atoi(what + 4) % NWQ];
    else if (!strcmp(what, "chseqm"))             /* the sequence slots CHANGE holds for this part (bits, W_SEQ's) */
        got = ui.ch_seqm;
    else if (!strcmp(what, "chlanes"))            /* CHANGE's lanes held for a part, after the next turn: 0 all back as they were */
        got = change_lanes_back();
    else if (!strcmp(what, "djorder"))            /* the DJ's pieces: 1 a random order without repeats */
        got = dj_order_ok();
    else if (!strcmp(what, "djarc"))              /* the DJ's arc: 1 roaming its bounds */
        got = dj_arc_ok();
    else if (!strcmp(what, "owndrums"))           /* a lend brings the piece's own drums back now and then: 1 */
        got = own_drums_back();
    else if (!strcmp(what, "spaceok"))            /* FLIP's echo time and reverb type: 1 the style's */
        got = space_ok();
    else if (!strcmp(what, "djwalk"))             /* the root walk: semitones on the piece's root */
        got = ui.dj_walk;
    else if (!strcmp(what, "rootheard"))          /* the root the engine plays, against the piece's and the walk: 0 when they agree */
        got = (en_par_now(P_ROOT) - proj.par[P_ROOT] - ui.dj_walk - (ui.key_on ? KEY_SH[ui.key_set % 6] : 0) + 48) % 12;
    else if (!strcmp(what, "dice"))               /* a dice roll is on the piece */
        got = ui.w_dice;
    else if (!strcmp(what, "wn"))                 /* bars since its last change */
        got = ui.w_n;
    else if (!strcmp(what, "wmute"))              /* the layers it muted (a MIX bit each) */
        got = ui.w_mute;
    else if (!strncmp(what, "wovr", 4))           /* wovrN: sound N's override (-1 none; N: 0-3 kits, 4 pad, 5 bass, 6 acid, 7 pluck) */
        got = ui.w_ovr[atoi(what + 4) & 7];
    else if (!strncmp(what, "woff", 4))           /* woffN: knob N's offset */
        got = ui.w_off[atoi(what + 4) % NWK];
    else if (!strncmp(what, "wtgt", 4))
        got = ui.w_tgt[atoi(what + 4) % NWK];
    else if (!strcmp(what, "fxpage"))             /* the FX menu's page: 0 the keys, 1.. an effect's edit page */
        got = ui.fx_menu ? ui.fx_page : -1;
    else if (!strncmp(what, "fxlit", 5)) {        /* fxlitK: the FX menu's key K drawn lit on the screen (inside its tile, past the name: not the background) */
        const int k = atoi(what + 5) % NKEYS;
        const uint16_t px = fb[(MAIN_Y + 16 + (k % 9) * 14 + 10) * 240 + (k / 9) * 80 + 76];
        got = px != (uint16_t)(K_BG >> 8 | (K_BG & 0xFFu) << 8);
    } else if (!strcmp(what, "fxmaskhi"))           /* the effects held: bits 32 and up */
        got = (int)(uint32_t)(ui.fx_mask >> 32);
    else if (!strcmp(what, "hdrfx"))              /* the effect the header names (a black key held), -1 none */
        got = ui.bk_held ? HOME_FX[ui.bk_named] : -1;
    else if (!strcmp(what, "afon"))               /* CHANGE's effect on a turn is on */
        got = ui.af_mask != 0;
    else if (!strcmp(what, "afframes"))           /* UI frames with CHANGE's effect on, since hitszero */
        got = (int)af_frames;
    else if (!strcmp(what, "djlen"))              /* the auto-DJ's groove length: 0 .. 4 (8, 16, 32, 64, 128 bars) */
        got = ui.dj_len;
    else if (!strcmp(what, "djhold"))             /* HOLD: the section held (ring place + 1), 0 none */
        got = ui.dj_hold;
    else if (!strcmp(what, "djshape"))
        got = ui.dj_shape;
    else if (!strcmp(what, "djfull"))             /* of a thousand plans at this SHAPE: how many end in the full breakdown */
        got = dj_plans_ending(DJ_WAY_FULL);
    else if (!strcmp(what, "djnone"))             /* and how many go on with no breakdown */
        got = dj_plans_ending(DJ_WAY_ON);
    else if (!strcmp(what, "djblen"))             /* the full breakdown's bars at this SHAPE and groove length */
        got = dj_break_len(DJ_G());
    else if (!strcmp(what, "rec"))                /* REC: 1 recording, 2 counting in, 4 the KEYS part's (not the dots page's line) */
        got = ui.jst_rec | ui.jst_arm << 1 | ui.rec_keys << 2;
    else if (!strcmp(what, "recparts"))           /* the parts the take writes into (JV_* bits) */
        got = ui.rec_parts;
    else if (!strcmp(what, "rolled"))             /* the drum slots the rolling window refilled (bits) */
        got = ui.rolled;
    else if (!strcmp(what, "kept"))               /* the drum slots edited in the sequencer (bits) */
        got = proj.kept;
    else if (!strcmp(what, "rolldiff")) {         /* the refilled slots' lanes that differ from the slot's own */
        int p, l;
        for (p = 0, got = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                got += (ui.rolled >> p & 1u) && en_pats[p][l] != ui.roll_own[p][l];
    } else if (!strcmp(what, "markdiff") || !strcmp(what, "markspine") || !strcmp(what, "marktop")) {   /* the lanes that differ from patmark's:
                                                                                  * every slot's; pattern 1's kick, snare and clap; its hats, open hat and perc */
        const int p1 = what[4] == 'd' ? EN_NPAT : 1, l0 = what[4] == 't' ? 3 : 0, l1 = what[4] == 's' ? 3 : EN_NLANE;
        int p, l;
        for (p = 0, got = 0; p < p1; p++)
            for (l = l0; l < l1; l++)
                got += en_pats[p][l] != pat_mark[p][l];
    } else if (!strncmp(what, "slotdiff", 8)) {   /* the lanes where the playing piece's stored slot differs from the slots as they play (slotdiffP: slot P alone) */
        int p, l;
        for (p = 0, got = 0; p < EN_NPAT; p++)
            if (!what[8] || p == atoi(what + 8))
                for (l = 0; l < EN_NLANE; l++)
                    got += proj.slot[proj.piece].pats[p][l] != en_pats[p][l];
    } else if (!strcmp(what, "flipgroove")) {     /* the FLIP card lists pattern 1's new top (1) */
        int i;
        for (i = 0, got = 0; i < flip_n; i++)
            got |= nm_eq(flip_what[i], "GROOVE");
    } else if (!strcmp(what, "rollgen")) {        /* en_pat_roll at 100 % generated: GHOST's slot 1 by seed 1..50, how many lanes not one of its figures */
        uint16_t pats[EN_NPAT][EN_NLANE], out[EN_NLANE];
        int sd, l, k;
        got = 0;
        for (sd = 1; sd <= 50; sd++) {
            en_pat_roll(2, 1, 100, (uint32_t)sd, out);
            for (l = 0; l < EN_NLANE; l++) {
                int written = 0;
                for (k = 0; k < EN_NPIECES && !written; k++) {
                    int p;
                    en_piece_pats_g(2, k, pats);
                    for (p = 0; p < EN_NPAT; p++)
                        written |= pats[p][l] == out[l];
                }
                got += !written;
            }
        }
    } else if (!strcmp(what, "recd"))               /* what the player recorded (RECD_*) */
        got = proj.recd;
    else if (!strncmp(what, "slotrecd", 8))       /* slotrecdN: what the player recorded in piece N's slot (RECD_*) */
        got = proj.slot[atoi(what + 8) % NPIECES].recd;
    else if (!strcmp(what, "progn"))              /* the player's progression: its bars (0: the walk) */
        got = en_prog_n;
    else if (!strcmp(what, "prog")) {             /* and its degrees, a digit a bar, the first bar highest ("1021") */
        int k;
        for (k = 0, got = 0; k < en_prog_n; k++)
            got = got * 10 + (proj.chl[k >> 1] >> (4 * (k & 1)) & 15);
    } else if (!strcmp(what, "deg"))              /* the chord's degree now */
        got = en_deg();
    else if (!strcmp(what, "bassnotes")) {        /* the player's bass line: its notes */
        int s;
        for (s = 0, got = 0; s < EN_BL_STEPS; s++)
            got += proj.bll[s] != 0;
    } else if (!strcmp(what, "basssteps")) {      /* ... the steps they start on (bits) */
        int s;
        for (s = 0, got = 0; s < EN_BL_STEPS; s++)
            got |= (proj.bll[s] != 0) << s;
    } else if (!strcmp(what, "bassline"))         /* the engine plays the player's bass line */
        got = en_bass_line_playing();
    else if (!strcmp(what, "takesteps")) {        /* the steps this take wrote, every part's (the take's view lights them) */
        int l;
        got = __builtin_popcount(ui.take_ac) + __builtin_popcount(ui.take_cm[0]) + __builtin_popcount(ui.take_cm[1]) +
              __builtin_popcount(ui.take_bl) + __builtin_popcount(ui.take_pr);
        for (l = 0; l < EN_NLANE; l++)
            got += __builtin_popcount(ui.take_dr[l]);
    }
    else if (!strcmp(what, "hand"))               /* the parts in hand (EN_TR_* bits) */
        got = en_hand;
    else if (!strcmp(what, "cmpos"))              /* the pluck line's step playing */
        got = en_cm_pos;
    else if (!strcmp(what, "pluckhead")) {        /* the pluck line's first sixteen steps that play */
        int s;
        for (s = 0, got = 0; s < 16; s++)
            got += en_cm_lvl[s] != 0;
    } else if (!strcmp(what, "plucktail")) {        /* the pluck line's notes past its sixteenth step */
        int s;
        for (s = 16, got = 0; s < EN_CM_SLOTS; s++)
            got += en_cm_lvl[s] != 0;
    } else if (!strcmp(what, "recdrums"))           /* the piece playing has its drums recorded */
        got = proj.recd & RECD_DRUMS;
    else if (!strcmp(what, "blank"))              /* SETTINGS' Composer: 1 off (every part empty until recorded into) */
        got = proj.par[P_BLANK];
    else if (!strcmp(what, "fliptaps"))           /* FLIP taps pooled for the next bar */
        got = ui.flip_taps;
    else if (!strcmp(what, "flipsnds"))           /* the sounds and kits FLIP and CHANGE have put on the piece */
        for (got = 0, i = 0; i < NWS; i++)
            got += ui.w_ovr[i] >= 0;
    else if (!strcmp(what, "patbits")) {          /* the hits written in all six drum slots */
        int p, l;
        for (p = 0, got = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                got += __builtin_popcount(en_pats[p][l]);
    }
    else if (!strcmp(what, "chback"))             /* CHANGE's sat-out parts and rolls after the next turn: 0 all back, -1 no rolls to test */
        got = change_comes_back();
    else if (!strcmp(what, "mood"))               /* the mood macro, 0 .. 100 */
        got = ui.mood;
    else if (!strcmp(what, "mix"))                /* the MIX fader, 0 .. 100 */
        got = ui.mix;
    else if (!strncmp(what, "trkg", 4))           /* trkgN: track N's gain in the engine now, 0 .. 100 (EN_TR_*) */
        got = en_trk_gain(atoi(what + 4));
    else if (!strncmp(what, "partstyle", 9))      /* partstyleG: the style style group G (PS_*) plays in */
        got = en_part_style_of(atoi(what + 9));
    else if (!strncmp(what, "mixline", 7))        /* mixlineG: the span bar style group G comes over on (PS_*; 255 the landing) */
        got = mx.line[atoi(what + 7) % PS_N];
    else if (!strncmp(what, "mixg", 4))           /* mixgN: the MIX fader's gain on track N, 0 .. 100 (the style's drums: DK_MIX_DRUMS_TABLE) */
        got = en_mix_gain(atoi(what + 4));
    else if (!strcmp(what, "flexq"))              /* Flex Beat: quantize, mode, state (0 idle, 1 armed, 2 playing), one shots done, the last pad */
        got = ui.fxs[EN_FXS_FX_QUANT];
    else if (!strcmp(what, "flexmode"))
        got = ui.fxs[EN_FXS_FX_MODE];
    else if (!strcmp(what, "flexstate"))
        got = en_flx_state;
    else if (!strcmp(what, "flexdone"))
        got = (int)en_flx_done;
    else if (!strcmp(what, "flexlast"))
        got = ui.flex_last;
    else if (!strcmp(what, "jamv"))               /* the JAM page: voice, keys, the answer's memory, whether it is playing */
        got = ui.jam_voice;
    else if (!strcmp(what, "subm"))               /* the Bass page's Sub move, the piece's: 100 the style's whole motion */
        got = 100 - proj.sub_flat;
    else if (!strcmp(what, "bft"))                /* the bass filter's type (EN_BF_*), the piece's */
        got = proj.bft;
    else if (!strncmp(what, "blpair", 6))         /* blpairN: the bass bank's pair set N (0 home, 1 answer) last planned, 0x80 | a | b << 2 (0: none since the load) */
        got = en_bass_pair(atoi(what + 6));
    else if (!strcmp(what, "blf"))                /* the bass's figures stored with the piece playing (en_bass_figs' form) */
        got = proj.blf;
    else if (!strcmp(what, "blfnow"))             /* ... and as SAVE would store them now */
        got = en_bass_figs();
    else if (!strncmp(what, "glow", 4))           /* glowN: drum lane N's light (a hit: 100, fading), 0 .. 100 */
        got = (int)(en_drum_glow[atoi(what + 4) % EN_NDRUM] * 100.0f);
    else if (!strcmp(what, "jamm"))
        got = ui.jam_mode;
    else if (!strcmp(what, "saver"))              /* the STAGE page: the screensaver setting, it is on, the lights */
        got = ui.saver;
    else if (!strcmp(what, "saveron"))
        got = ui.saver_on;
    else if (!strcmp(what, "dyvoices"))           /* the Settings page's Voices: 1, the DY set */
        got = en_fm_dy;
    else if (!strcmp(what, "lights"))
        got = ui.lights;
    else if (!strcmp(what, "keyon"))              /* the drop's key change is on */
        got = ui.key_on;
    else if (!strcmp(what, "keyset"))
        got = ui.key_set;
    else if (!strcmp(what, "moodacid"))           /* the acid density as the engine is given it */
        got = mood_val(P_AC_DENS, proj.par[P_AC_DENS]);
    else if (!strcmp(what, "genre"))              /* the bank of pieces: 0 the original, 1 lofi */
        got = proj.genre;
    else if (!strcmp(what, "fxbank"))             /* the FX keys' bank (the dial in the FX menu) */
        got = fx_bank;
    else if (!strcmp(what, "gxpat"))              /* the gate's pattern (bit s: step s open) */
        got = ui.gx_pat;
    else if (!strcmp(what, "gxpreset"))
        got = ui.gx_preset;
    else if (!strncmp(what, "fxs", 3))            /* fxsN: the effects' setting N (EN_FXS_*) */
        got = ui.fxs[atoi(what + 3) % EN_NFXS];
    else if (!strcmp(what, "drumhits"))           /* drum hits sounded since hitszero, every lane */
        got = (int)en_drum_hits;
    else if (!strcmp(what, "fillhits"))           /* a fill's hits since hitszero */
        got = (int)en_fill_hits;
    else if (!strcmp(what, "filloff"))            /* ... those off the sixteenths' grid */
        got = (int)en_fill_off;
    else if (!strcmp(what, "fillaimed"))          /* the composer off: a fill's main hits since hitszero */
        got = (int)en_fill_aimed;
    else if (!strcmp(what, "fillaway"))           /* ... those not on or next to a recorded step of the fill's lane */
        got = (int)en_fill_away;
    else if (!strcmp(what, "filllane"))           /* the lane the last fill played (0 kick, 1 snare, 2 clap, 3 hat, 4 open hat, 5 perc) */
        got = en_fill_lane;
    else if (!strncmp(what, "fillkind", 8))       /* fillkindN: the fills of kind N played since hitszero (en_fill_kind's numbers: 1..5 the gestures, 6 the kick out, 7 THIN, 8 STUTTER, 9 ROLL) */
        got = (int)en_fill_kinds[(unsigned)atoi(what + 8) % (sizeof en_fill_kinds / sizeof *en_fill_kinds)];
    else if (!strcmp(what, "thincut"))            /* in a THIN since hitszero: hits of the lanes it stops (the hats, the open hat, the perc) */
        got = (int)en_thin_cut;
    else if (!strcmp(what, "thinkeep"))           /* ... the kick's, the snare's and the clap's */
        got = (int)en_thin_keep;
    else if (!strcmp(what, "thingated"))          /* ... the hits it stopped */
        got = (int)en_thin_gated;
    else if (!strcmp(what, "recextra"))           /* the composer off: drum hits on steps the player did not record, since hitszero */
        got = (int)en_rec_extra;
    else if (!strcmp(what, "recaway"))            /* ... those not next to a recorded hit of their lane */
        got = (int)en_rec_away;
    else if (!strcmp(what, "acidfired"))          /* the acid voice's notes since hitszero */
        got = (int)en_acid_fired;
    else if (!strcmp(what, "smoved"))             /* the chunks the sub motion moved anything in since hitszero */
        got = (int)en_sm_moved;
    else if (!strcmp(what, "bldrops"))            /* the bass line's drop notes since hitszero */
        got = (int)en_bl_drops;
    else if (!strncmp(what, "keylvl", 6))         /* keylvlN: the last note from the keys on voice N (EN_V_*): its level x 100 (the acid: its accent; the bass: its role) */
        got = en_key_lvl[atoi(what + 6) % (EN_V_DRUM + 1)];
    else if (!strncmp(what, "keyst", 5))          /* keystN: ... its step (the pluck: its loop slot) */
        got = en_key_st[atoi(what + 5) % (EN_V_DRUM + 1)];
    else if (!strncmp(what, "keymark", 7))        /* keymarkN: drum lane N's level mark (en_mod, 0 normal .. 3 accent) on the keys' last drum step */
        got = en_mod[atoi(what + 7) % EN_NLANE][en_key_st[EN_V_DRUM] & 15] >> 6 & 3;
    else if (!strcmp(what, "bltop"))              /* the bass line's top: its note's envelope now x 100 (a key's held while the key is) */
        got = (int)(en_bl_env() * 100.0f);
    else if (!strcmp(what, "keyslot"))            /* the pluck loop's level in the keys' last pluck slot x 100 (what it plays back at) */
        got = (int)(en_cm_vel(en_key_st[EN_V_PLUCK]) * 100.0f + 0.5f);
    else if (!strcmp(what, "keyacstep"))          /* the lead line's step under the keys' last lead note: 1 it plays, 3 it plays accented */
        got = (en_acid_gate >> (en_key_st[EN_V_ACID] & 15) & 1u) * (1 + 2 * (en_acid_acc >> (en_key_st[EN_V_ACID] & 15) & 1u));
    else if (!strcmp(what, "acacc"))              /* the lead line's accented steps (bits) */
        got = en_acid_acc;
    else if (!strcmp(what, "acgate"))             /* the lead line's steps that play (bits) */
        got = en_acid_gate;
    else if (!strcmp(what, "takecm"))             /* the pluck slots this take wrote, the first 32 (bits) */
        got = (int)ui.take_cm[0];
    else if (!strcmp(what, "takeac"))             /* the lead steps this take wrote (bits) */
        got = ui.take_ac;
    else if (!strcmp(what, "drumpos"))            /* the sixteenth playing, in the bar */
        got = en_drum_pos;
    else if (!strcmp(what, "acpos"))              /* the lead line's step playing */
        got = en_acid_pos;
    else if (!strcmp(what, "phrasebar"))          /* the bar playing in its phrase of four, 0 .. 3 */
        got = en_phrase_bar();
    else if (!strcmp(what, "progpos"))            /* the player's progression: the bar of it playing */
        got = en_prog_pos;
    else if (!strcmp(what, "blends"))             /* the bass's phrase-end gestures since boot */
        got = (int)en_bl_ends;
    else if (!strcmp(what, "mixing"))             /* a mix: 0 none, 1 waiting for its phrase line, 2 running */
        got = mx.state;
    else if (!strcmp(what, "mixn"))               /* the mix's span bar playing (from 0) */
        got = mx.n;
    else if (!strcmp(what, "mixover"))            /* the style groups come over, a bit each (PS_*) */
        got = mx.over;
    else if (!strcmp(what, "mixbars"))            /* the mix's span in bars */
        got = mx.bars;
    else if (!strcmp(what, "mixsnap"))            /* the pitch classes both keys share (C = bit 0) */
        got = mx.snap;
    else if (!strcmp(what, "mixmatch"))           /* every setting of the piece playing equals its slot's (the piece as loaded alone) */
        got = mix_matches_slot();
    else if (!strcmp(what, "djon"))               /* the auto-DJ: on */
        got = ui.dj_on;
    else if (!strcmp(what, "djphase"))            /* groove 0, breakdown 1, build 2 */
        got = ui.dj_phase;
    else if (!strcmp(what, "djn"))                /* bars in the phase */
        got = ui.dj_n;
    else if (!strcmp(what, "djway"))              /* how this groove ends: 0 a full breakdown, 1 a short cut, 2 a cut and a build, 3 none */
        got = ui.dj_way;
    else if (!strcmp(what, "djround"))            /* the piece's rounds begun since the auto-DJ came on (0: its first groove) */
        got = ui.dj_round;
    else if (!strcmp(what, "atmark"))             /* the piece playing is the one piecemark remembered */
        got = proj.genre == mark_g && proj.piece == mark_i;
    else if (!strcmp(what, "marksaved"))          /* the remembered piece is saved (in the style playing) */
        got = proj.genre == mark_g && project_saved(mark_i);
    else if (!strcmp(what, "trksolo"))
        got = ui.trk_s;
    else if (!strcmp(what, "tempo"))
        got = proj.par[P_TEMPO];
    else if (!strcmp(what, "nextkind") || !strcmp(what, "nextat")) {   /* the section line's next station: its section (SR_*), bars to it (-1: none) */
        station_t st[PS_MAX];
        got = play_stations(st) ? (what[4] == 'k' ? st[0].kind : st[0].at) : -1;
    } else if (!strcmp(what, "msgon"))            /* a message holds the header */
        got = plat_ms() < ui.msg_until;
    else if (!strcmp(what, "playtempo"))          /* the tempo playing: the piece's, with the auto-DJ's and a mix's glide */
        got = proj.par[P_TEMPO] + ui.dj_toff;
    else if (!strcmp(what, "pat"))                /* the drum pattern playing (0..5) */
        got = en_pat_now;
    else if (!strncmp(what, "lanesrc", 7) && what[7] >= '0' && what[7] <= '5')   /* the pattern lane N plays (0..5) */
        got = en_lane_src[what[7] - '0'];
    else if (!strncmp(what, "lanemask", 8) && what[8] >= '0' && what[8] <= '5')  /* lane N of the pattern playing, at its density, as it would sound (a 16-bit mask) */
        got = en_lane_mask(what[8] - '0', en_lane_src[what[8] - '0'], proj.par[P_DENS + (what[8] - '0')]);
    else if (!strncmp(what, "lanewrit", 8) && what[8] >= '0' && what[8] <= '5')  /* the same, as written */
        got = en_pats[en_lane_src[what[8] - '0']][what[8] - '0'];
    else if (!strncmp(what, "mod", 3) && what[3] >= '0' && what[3] <= '5' && what[4] == '_')   /* a lane's step trick byte: modL_S (lane L, step S, 0 .. 15) */
        got = en_mod[what[3] - '0'][atoi(what + 5) & 15];
    else if (!strcmp(what, "rsvalid"))            /* the last restore command's check: 1 valid */
        got = rs_valid;
    else if (!strcmp(what, "rsstate"))            /* 0 none, 1 waiting, 2 written, 3 not written */
        got = ui_restore_state();
    else if (!strcmp(what, "storelock"))
        got = store_lock;
    else if (!strcmp(what, "patkey"))             /* the held pattern's state: 1 a pattern key is down, 2 one let go and waiting to go back */
        got = ui.pat_key >= 0 ? 1 : ui.pat_up ? 2 : 0;
    else if (!strcmp(what, "patnext"))            /* the one waiting for the bar */
        got = en_pat_next;
    else if (!strncmp(what, "lane", 4))           /* laneL: lane L's steps in the pattern chosen (bits) */
        got = (int)en_pats[proj.par[P_PATTERN]][atoi(what + 4) % EN_NLANE];
    else if (!strncmp(what, "pats", 4))           /* patsP_L: pattern P's lane L (bits) */
        got = (int)en_pats[atoi(what + 4) % EN_NPAT][atoi(strchr(what, '_') ? strchr(what, '_') + 1 : "0") % EN_NLANE];
    else if (!strcmp(what, "fxlock"))             /* the effects locked on (SAVE with their keys held) */
        got = (int)ui.fx_lock;
    else if (!strcmp(what, "fxon"))               /* the FX menu is on */
        got = ui.fx_menu;
    else if (!strcmp(what, "held"))               /* keys held playing a voice */
        got = en_held;
    else if (!strcmp(what, "remote"))             /* remote (SEL + GLO) on; the browser answering */
        got = rm.on;
    else if (!strcmp(what, "remotelink"))
        got = rm.link;
    else if (!strcmp(what, "lastout"))            /* the last MIDI out: status << 16 | d1 << 8 | d2 */
        got = (int)last_out;
    else if (!strcmp(what, "litbtn"))             /* the buttons lit (bit b: B_*) */
        got = (int)lit_btn;
    else if (!strcmp(what, "litkeys"))            /* the keys lit (bit k: key k) */
        got = (int)lit_keys;
    else if (!strcmp(what, "seqlane"))            /* the sequencer's lane (OCT- / OCT+) */
        got = ui.lane;
    else if (!strcmp(what, "acidnotes"))          /* the acid loop's steps that play */
        got = __builtin_popcount(en_acid_gate);
    else if (!strcmp(what, "theme"))
        got = proj.par[P_THEME];
    else if (!strcmp(what, "tune"))
        got = proj.par[P_TUNE];
    else if (!strcmp(what, "midi"))
        got = proj.par[P_MIDI];
    else if (!strcmp(what, "boots"))              /* the power-on count (OBJ_GLOB) */
        got = (int)project_boots();
    else if (!strcmp(what, "globlen"))            /* the glob's stored length: 12 version 1, 276 version 2 */
        got = store_len[OBJ_GLOB];
    else if (!strcmp(what, "rootnew"))            /* this power-on's root differs from the last power-on's (1) */
        got = boot_root != last_root;
    else if (!strcmp(what, "corenew"))            /* this power-on's core differs from the last power-on's (1) */
        got = project_core_now() != last_core;
    else if (!strcmp(what, "seedcore"))           /* the streams' root differs from the root alone: the core is in it (1) */
        got = boot_seed != boot_root;
    else if (!strcmp(what, "recslen"))            /* the playing style's recordings object: 688 now; 678 before the sub motion, 488 before bass lines, 408 before pressings */
        got = store_len[OBJ_RECS + proj.genre];
    else if (!strcmp(what, "locked"))             /* the playing style's saves are in a form this firmware does not read (1): kept, not written */
        got = project_locked();
    else if (!strcmp(what, "bankver"))            /* the playing style's bank in flash: its form byte (-1: none) */
        got = store_len[OBJ_BANK + proj.genre] < 0 ? -1 : store[OBJ_BANK + proj.genre][4];
    else if (!strcmp(what, "pressed"))            /* the playing piece has a pressing (1) */
        got = project_pressing() != 0;
    else if (!strcmp(what, "presskept"))          /* the playing piece's pressing is the one marked (pressmark) (1) */
        got = project_pressing() == press_mark;
    else if (!strcmp(what, "pressstored"))        /* the playing piece is saved with the pressing it plays (1) */
        got = project_saved_pressing(proj.piece) == project_pressing() && project_pressing();
    else if (!strcmp(what, "presssession"))       /* the playing piece plays on the session's pressing (1) */
        got = project_pressing() == boot_seed;
    else if (!strcmp(what, "flipsig")) {          /* what FLIP and CHANGE put on the piece, as one number: the sounds, the knobs' targets, the sequence settings, the layers out */
        uint32_t h = 2166136261u, k;
        const uint8_t *p[4] = {(const uint8_t *)ui.w_ovr, (const uint8_t *)ui.w_tgt, (const uint8_t *)ui.w_seq, &ui.w_mute};
        const uint32_t n[4] = {sizeof ui.w_ovr, sizeof ui.w_tgt, sizeof ui.w_seq, sizeof ui.w_mute};
        for (i = 0; i < 4; i++)
            for (k = 0; k < n[i]; k++)
                h = (h ^ p[i][k]) * 16777619u;
        got = (int)(h & 0x7FFFFFFFu);
    }
    else if (!strncmp(what, "enpar", 5))        /* enparN: the engine's own value (the mood's, the JAM page's hand switch) */
        got = en_par_now(atoi(what + 5));
    else if (!strncmp(what, "par", 3))          /* parN: parameter N (amb.h P_*) */
        got = proj.par[atoi(what + 3)];
    else if (!strcmp(what, "peak_db_max") || !strcmp(what, "peak_db_min")) {
        double db = 20.0 * log10(peak_out > 1e-9f ? peak_out : 1e-9f);
        int bad = what[8] == 'm' && what[9] == 'a' ? db > atof(val) : db < atof(val);
        printf("%s peak %.1f dBFS (%s %s)\n", bad ? "FAIL" : "  ok", db, what + 8, val);
        return bad;
    } else {
        printf("FAIL unknown expect %s\n", what);
        return 1;
    }
    if (val[0] == '&') {                          /* &MASK: every bit of MASK is set */
        const int mask = (int)strtol(val + 1, 0, 0);
        if ((got & mask) != mask) {
            printf("FAIL expect %s has bits %s, got 0x%04X\n", what, val + 1, (unsigned)got);
            return 1;
        }
        printf("  ok %s == 0x%04X (%s)\n", what, (unsigned)got, val);
        return 0;
    }
    if (val[0] == '<' || val[0] == '>') {
        int lim = (int)strtol(val + 1, 0, 0);
        if (val[0] == '<' ? got >= lim : got <= lim) {
            printf("FAIL expect %s %s, got %d\n", what, val, got);
            return 1;
        }
        printf("  ok %s == %d (%s)\n", what, got, val);
        return 0;
    }
    if (got != (int)strtol(val, 0, 0)) {
        printf("FAIL expect %s == %s, got %d\n", what, val, got);
        return 1;
    }
    printf("  ok %s == %d\n", what, got);
    return 0;
}

#ifndef EN_WEB
int main(int argc, char **argv)
{
    FILE *sc;
    char line[512], out[400];
    const char *dir = argc > 2 ? argv[2] : ".";
    int lineno = 0, fails = 0;
    if (argc < 2) {
        fprintf(stderr, "usage: amb_host SCRIPT [OUTDIR]\n");
        return 2;
    }
    sc = fopen(argv[1], "r");
    if (!sc) {
        perror(argv[1]);
        return 2;
    }
    snprintf(out, sizeof out, "%s/midi_out.txt", dir);
    midi_log = fopen(out, "w");
    ui_splash_ms = 0u;                           /* the tests start at the UI (script: splash MS) */
    boot();
    while (fgets(line, sizeof line, sc)) {
        char cmd[32] = {0}, a[256] = {0}, b[64] = {0}, c[64] = {0};
        lineno++;
        if (line[0] == '#' || sscanf(line, "%31s %255s %63s %63s", cmd, a, b, c) < 1)
            continue;
        if (!strcmp(cmd, "wait"))
            run_ms((uint32_t)atoi(a));
        else if (!strcmp(cmd, "routelog"))
            route_log = fopen(a, "w");
        else if (!strcmp(cmd, "press") || !strcmp(cmd, "release") || !strcmp(cmd, "tap")) {
            int i = find_name(BTN_N, NB, a);
            if (i < 0) {
                printf("line %d: no button %s\n", lineno, a);
                return 2;
            }
            if (cmd[0] != 'r')
                held_btn |= 1u << i;
            if (cmd[0] == 't')
                run_ms(40);
            if (cmd[0] != 'p')
                held_btn &= ~(1u << i);
            run_ms(cmd[0] == 't' ? 40 : 2);
        } else if (!strcmp(cmd, "key") || !strcmp(cmd, "tapkey")) {
            int k = key_of(a);
            if (cmd[0] == 't') {
                held_keys |= 1u << k;
                run_ms(60);
                held_keys &= ~(1u << k);
                run_ms(30);
            } else {
                if (!strcmp(b, "down"))
                    held_keys |= 1u << k;
                else
                    held_keys &= ~(1u << k);
                run_ms(2);
            }
        } else if (!strcmp(cmd, "strum")) {          /* strum A B [MS]: a finger across the white keys */
            int x = atoi(a), y = atoi(b), gap = c[0] ? atoi(c) : 25, s = y >= x ? 1 : -1;
            for (;; x += s) {
                held_keys |= 1u << WHITE_K[x & 15];
                run_ms((uint32_t)gap);
                held_keys &= ~(1u << WHITE_K[x & 15]);
                if (x == y)
                    break;
            }
            run_ms(2);
        } else if (!strcmp(cmd, "turn")) {
            int e = find_name(ENC_N, NE, a), n = atoi(b), s = n > 0 ? 1 : -1;
            uint32_t gap = c[0] ? (uint32_t)atoi(c) : 80u;
            if (e < 0) {
                printf("line %d: no encoder %s\n", lineno, a);
                return 2;
            }
            for (; n; n -= s) {
                enc_acc[e] += s;
                run_ms(gap);
            }
        } else if (!strcmp(cmd, "spin")) {
            int e = find_name(ENC_N, NE, a);
            if (e < 0) {
                printf("line %d: no encoder %s\n", lineno, a);
                return 2;
            }
            enc_acc[e] += atoi(b);
            accel_off = 1;
            run_ms(1);
            accel_off = 0;
        } else if (!strcmp(cmd, "master"))
            master = (uint32_t)atoi(a);
        else if (!strcmp(cmd, "midi")) {
            uint32_t s = (uint32_t)strtoul(a, 0, 16), d1 = (uint32_t)strtoul(b, 0, 16), d2 = (uint32_t)strtoul(c, 0, 16);
            uint32_t cin = s >= 0xF0 ? 0x0F : s >> 4;
            if (s == 0xFA || s == 0xFB || s == 0xFC || s == 0xF8 || s == 0xF2)
                host_clock(s == 0xF8 ? EN_CLK_TICK : s == 0xFA ? EN_CLK_START : s == 0xFB ? EN_CLK_CONTINUE : s == 0xFC ? EN_CLK_STOP : EN_CLK_POS,
                           (int)(d1 | d2 << 7), (double)now_ms);
            else
                min_q[mi_w++ % MQ] = cin | s << 8 | d1 << 16 | d2 << 24;
        } else if (!strcmp(cmd, "clock")) {
            clk_per_ms = atof(a) > 0.0 ? 2500.0 / atof(a) : 0.0;
            clk_due_ms = (double)now_ms;
        } else if (!strcmp(cmd, "wav")) {
            snprintf(out, sizeof out, "%s/%s", dir, a);
            wav_open(out);
        } else if (!strcmp(cmd, "wavstop"))
            wav_close();
        else if (!strcmp(cmd, "peakreset"))
            peak_out = 0.0f;
        else if (!strcmp(cmd, "frames")) {           /* frames N [FPS]: a video's frames, at their exact times
                                                         * from the first: frame_NNNNN.png, and frames.txt
                                                         * (frame, lit buttons, lit keys, held buttons, held keys) */
            static FILE *flog;
            static uint32_t fn, ft0, fps = 30;
            int k, n = atoi(a);
            if (b[0])
                fps = (uint32_t)atoi(b);
            if (!flog) {
                snprintf(out, sizeof out, "%s/frames.txt", dir);
                flog = fopen(out, "w");
                ft0 = now_ms;
            }
            for (k = 0; k < n; k++, fn++) {
                uint32_t t = ft0 + (uint32_t)((uint64_t)fn * 1000u / fps);
                if (t > now_ms)
                    run_ms(t - now_ms);
                snprintf(out, sizeof out, "%s/frame_%05u.png", dir, fn);
                png_write(out);
                fprintf(flog, "%u %u %u %u %u\n", fn, lit_btn, lit_keys, held_btn, held_keys);
            }
            fflush(flog);
        } else if (!strcmp(cmd, "shot")) {
            snprintf(out, sizeof out, "%s/%s", dir, a);
            png_write(out);
        } else if (!strcmp(cmd, "leds")) {
            int i;
            printf("  leds: buttons");
            for (i = 0; i < NB; i++)
                if (lit_btn >> i & 1u)
                    printf(" %s", BTN_N[i]);
            printf(" | white ");
            for (i = 0; i < 16; i++)
                printf("%c", (lit_keys >> WHITE_K[i] & 1u) ? '#' : '.');
            printf(" black ");
            for (i = 0; i < 11; i++)
                printf("%c", (lit_keys >> BLACK_K[i] & 1u) ? '#' : '.');
            printf("\n");
        } else if (!strcmp(cmd, "expect")) {
            const int bad = expect(a, b);
            if (bad)
                printf("  (scenario line %d)\n", lineno);   /* DARK-1: tests/dark/rebase_scenarios.py reads it */
            fails += bad;
        } else if (!strcmp(cmd, "until")) {           /* until WHAT VAL MS: run until the expectation holds (MS at most), then expect it */
            const uint32_t most = (uint32_t)atoi(c);
            uint32_t t = 0;
            int bad, out = dup(1), null = open("/dev/null", O_WRONLY);
            fflush(stdout);
            dup2(null, 1);                           /* (the tries are not reported) */
            while (expect(a, b) && t < most) {
                fflush(stdout);
                run_ms(10);
                t += 10;
            }
            fflush(stdout);
            dup2(out, 1);
            close(out), close(null);
            bad = expect(a, b);
            printf("       (after %u ms)\n", t);
            if (bad)
                printf("  (scenario line %d)\n", lineno);
            fails += bad;
        }
        else if (!strcmp(cmd, "storefuzz")) {         /* storefuzz SEED: the first style's bank filled with damage:
                                                         * random bytes behind a header that is now valid, now not */
            static uint8_t bk[PLAT_STORE_MAX];
            uint32_t r = (uint32_t)strtoul(a, 0, 10) * 2654435761u + 1u, k, n;
#define FZ() (r ^= r << 13, r ^= r >> 17, r ^= r << 5, r)
            n = FZ() % (PLAT_STORE_MAX + 1u);
            for (k = 0; k < n; k++)
                bk[k] = (uint8_t)FZ();
            if (n >= IMG_HDR && (FZ() & 3u)) {          /* mostly a real header, so the parser goes deep */
                wr32(bk, IMG_MAGIC);
                bk[4] = IMG_VER, bk[5] = 0;
                wr16(bk + 6, (FZ() & 1u) ? FZ() % 200u : P_NPARAMS);
                wr16(bk + 10, IMG_REC);
                if (FZ() & 1u)                         /* and values mostly in range */
                    for (k = IMG_HDR; k < n; k++)
                        bk[k] = (FZ() & 7u) ? (uint8_t)(bk[k] & 15u) : bk[k];
            }
#undef FZ
            plat_store_save(OBJ_BANK, bk, n);
        } else if (!strcmp(cmd, "restore")) {          /* restore OBJ [bad]: the object as it is in flash, checked and written back as a backup's (bad: one byte changed) */
            static uint8_t tmp[PLAT_STORE_MAX];
            const int o = atoi(a), n = plat_store_load((uint32_t)o, tmp, sizeof tmp);
            if (b[0] == 'b' && n > 0)
                tmp[0] ^= 0xFFu;
            rs_valid = n > 0 && ui_restore_valid((uint32_t)o, tmp, (uint32_t)n);
            if (rs_valid)
                ui_restore_start((uint32_t)o, tmp, (uint32_t)n);
        } else if (!strcmp(cmd, "splash")) {         /* splash MS: the next boot's RedtailWorks card */
            ui_splash_ms = (uint32_t)strtoul(a, 0, 10);
        } else if (!strcmp(cmd, "setpar")) {         /* setpar N V: parameter N set as its knob sets it */
            ui_param_set(atoi(a), atoi(b));
        } else if (!strcmp(cmd, "usbpower")) {       /* usbpower 0/1: a USB host powers the unit (a bolt in the battery) */
            host_usb = atoi(a);
        } else if (!strcmp(cmd, "seamless")) {       /* seamless 0/1: a flash write does not stop the audio (as the unit's sliced erase): no fade around a store */
            host_seamless = atoi(a);
        } else if (!strcmp(cmd, "battery")) {        /* battery N: the divider's ADC reading (0..1023; the indicator shows from about 500) */
            host_batt = (uint32_t)strtoul(a, 0, 10);
        } else if (!strcmp(cmd, "adv")) {            /* adv 0/1: the Advanced setting (every page shown); reboot clears it */
            ui.adv = (uint8_t)atoi(a);
        } else if (!strcmp(cmd, "setui")) {          /* setui N V: the UI's own setting N (as uivN reads it), for demonstrations */
            *uiv(atoi(a)) = (uint8_t)atoi(b);
        } else if (!strcmp(cmd, "pick")) {           /* pick G I: style G's piece I, as the browser's list picks it */
            ui_select_preset(atoi(a), atoi(b));
        } else if (!strcmp(cmd, "piecemark")) {      /* piecemark: remember the piece playing (expect atmark, marksaved) */
            mark_g = proj.genre, mark_i = proj.piece;
        } else if (!strcmp(cmd, "pickmark")) {       /* pickmark: the remembered piece, as pick picks it */
            ui_select_preset(mark_g, mark_i);
        } else if (!strcmp(cmd, "snap")) {           /* snap: FLIP's and CHANGE's knobs as the engine has them now (expect roammoved) */
            roam_snapshot();
        } else if (!strcmp(cmd, "seqmove")) {        /* seqmove K: one of FLIP's sequence moves (flip_seq_move: 5 a new lead line, 7 a pluck line, 9 a chord walk) */
            flip_seq_move(atoi(a));
        } else if (!strcmp(cmd, "chhold")) {         /* chhold: CHANGE holds a drum lane for this part, as its turn does (expect chseqm) */
            int tries;
            ui.w_dice = 1;
            ui.ch_now = 1;
            for (tries = 0; tries < 40 && !ui.ch_seqm; tries++)
                lane_move();
            ui.ch_now = 0;
        } else if (!strcmp(cmd, "chturn")) {         /* chturn: CHANGE's next turn at amount 0: what it held for the part comes back */
            const int16_t keep = proj.par[P_EVOLVE];
            proj.par[P_EVOLVE] = 0;
            change_turn(0);
            proj.par[P_EVOLVE] = keep;
        } else if (!strcmp(cmd, "savenow")) {        /* savenow: SAVE held, the key of the section playing (HOLD; again, let go) */
            save_key(WHITE_KEY[ring_now()]);
        } else if (!strcmp(cmd, "djtrace")) {        /* djtrace BARS: a line a bar: the engine's section, the auto-DJ's plan, the forecast */
            static const char *const SEC[] = {"GROOVE", "BREAK", "BUILD"}, *const WAY[] = {"full", "short", "build", "on"};
            static const char *const PS[] = {"INTRO", "A", "B", "C", "BREAK", "BUILD", "DROP", "OUTRO"};
            const uint32_t end = en_bars / 16u + (uint32_t)atoi(a);   /* (en_bars counts sixteenths) */
            uint32_t bar = en_bars / 16u;
            while (en_bars / 16u < end) {
                run_ms(5);
                if (en_bars / 16u == bar)
                    continue;
                bar = en_bars / 16u;
                run_ms(30);                           /* (the UI's bar tick) */
                {
                    station_t st[PS_MAX];
                    const int n = play_stations(st);
                    int j;
                    printf("bar %3u  %-6s part %d req %d | dj ph %d n %2d way %-5s blen %d | now %-5s",
                           (unsigned)bar, SEC[en_sec % 3u], en_part, en_sec_req, ui.dj_phase, ui.dj_n, WAY[ui.dj_way & 3u],
                           ui.dj_blen, PS[ring_now() % 8]);
                    for (j = 0; j < n; j++)
                        printf("  %s@%d", PS[st[j].kind % 8], st[j].at);
                    printf("\n");
                }
            }
        } else if (!strcmp(cmd, "hitszero")) {
            en_drum_hits = en_fill_hits = en_fill_off = en_acid_fired = en_bl_drops = en_sm_moved = 0;
            en_fill_aimed = en_fill_away = en_rec_extra = en_rec_away = 0;
            en_thin_cut = en_thin_keep = en_thin_gated = 0;
            memset(en_fill_kinds, 0, sizeof en_fill_kinds);
            af_frames = 0;
        } else if (!strcmp(cmd, "seed")) {           /* seed N: the next power-on's (reboot) */
            host_seed = (uint32_t)strtoul(a, 0, 10);
        } else if (!strcmp(cmd, "mix")) {            /* mix I SPAN BARS: a mix into piece I (mx_start, as the auto-DJ's) */
            mx_start(atoi(a), atoi(b), atoi(c), 1);
        } else if (!strcmp(cmd, "dj")) {             /* dj 0|1: the auto-DJ off or on, as its knob sets it (a fresh unit has it on) */
            dj_switch(atoi(a) != 0);
        } else if (!strcmp(cmd, "root")) {           /* root N: every random stream from root N, now and at each reboot (reboot after it: the whole power-on from it) */
            host_root = strtoull(a, 0, 0);
            ui_root(host_root);
        } else if (!strcmp(cmd, "unit")) {           /* unit ID: from the next reboot, each power-on's root as a unit with flash ID ID makes it (0: off) */
            host_unit = strtoull(a, 0, 0);
        } else if (!strcmp(cmd, "oldglob")) {        /* oldglob TUNE MIDI THEME: the glob in flash as version 1 wrote it (12 bytes, no count, no core) */
            const int16_t v[4] = {(int16_t)atoi(a), (int16_t)atoi(b), (int16_t)atoi(c), 0};
            const uint32_t magic = GLOB_MAGIC;
            memcpy(store[OBJ_GLOB], &magic, 4);
            memcpy(store[OBJ_GLOB] + 4, v, 8);
            store_len[OBJ_GLOB] = (int)GLOB_V1_LEN;
        } else if (!strcmp(cmd, "oldrecs")) {        /* oldrecs: the playing style's recordings in flash as written before pressings (the records alone) */
            if (store_len[OBJ_RECS + proj.genre] > (int)RECS_LEN_OLD)
                store_len[OBJ_RECS + proj.genre] = (int)RECS_LEN_OLD;
        } else if (!strcmp(cmd, "recscut")) {        /* recscut LEN: the playing style's recordings in flash cut to LEN bytes (an older firmware's form) */
            if (store_len[OBJ_RECS + proj.genre] > atoi(a))
                store_len[OBJ_RECS + proj.genre] = atoi(a);
        } else if (!strcmp(cmd, "objsave") || !strcmp(cmd, "objload")) {   /* objsave / objload OBJ FILE: a flash object to a file, or back */
            const int o = atoi(a), saving = !strcmp(cmd, "objsave");
            FILE *f = o >= 0 && o < OBJ_NOBJ ? fopen(b, saving ? "wb" : "rb") : NULL;
            if (!f || (saving && store_len[o] < 0)) {
                printf("FAIL %s %s %s: no such object or file\n", cmd, a, b);
                fails++;
            } else if (saving) {
                fwrite(store[o], 1, (size_t)store_len[o], f);
            } else {
                store_len[o] = (int)fread(store[o], 1, PLAT_STORE_MAX, f);
            }
            if (f)
                fclose(f);
        } else if (!strcmp(cmd, "objver")) {         /* objver OBJ V: the object's form byte set to V (a later firmware's form, as far as this one knows) */
            store[atoi(a)][4] = (uint8_t)atoi(b);
        } else if (!strcmp(cmd, "objrec")) {         /* objrec OBJ N: a bank's record size set to N (a development form of this version) */
            store[atoi(a)][10] = (uint8_t)(atoi(b) & 255), store[atoi(a)][11] = (uint8_t)(atoi(b) >> 8);
        } else if (!strcmp(cmd, "pressmark")) {      /* pressmark: remember the playing piece's pressing (expect presskept) */
            press_mark = project_pressing();
        } else if (!strcmp(cmd, "patmark")) {        /* patmark: remember the drum slots as they play (expect markdiff, markspine, marktop) */
            memcpy(pat_mark, (const void *)en_pats, sizeof pat_mark);
        } else if (!strcmp(cmd, "reboot")) {
            store_lock = 0;
            memset(&proj, 0, sizeof proj);
            boot();
        } else if (!strcmp(cmd, "echo"))
            printf("%s", line + 5);
        else {
            printf("line %d: unknown command %s\n", lineno, cmd);
            return 2;
        }
    }
    wav_close();
    if (midi_log)
        fclose(midi_log);
    printf("host: %u ms simulated, %u blits, render %.1f%% of real time (host CPU)%s\n", now_ms, blits,
           render_budget_ns_total > 0 ? 100.0 * render_ns_total / render_budget_ns_total : 0.0,
           fails ? ", EXPECTATIONS FAILED" : "");
    return fails ? 1 : 0;
}
#endif /* EN_WEB */
