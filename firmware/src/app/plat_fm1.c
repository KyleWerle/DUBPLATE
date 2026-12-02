/* SPDX-License-Identifier: GPL-3.0-only */
/* AMB-1 platform on the FM-1: plat.h over Felucca's HAL, panel map, USB rings and storage.
 * Part of the unity build (amb.c), after the HAL, usb.c, storage.c and panel.c. */

uint32_t plat_ms(void) { return fm1_ms; }

/* the power-on seed: the MASTER pot's noise and the timer between reads, with what the last boot left
 * (RAM that survives a reset; after a power cut, whatever it powered up as) */
static uint32_t seed_carry __attribute__((section(".noinit")));
static uint32_t seed_last;                      /* this power-on's (plat_root widens it) */
uint32_t plat_seed(void)
{
    uint32_t h = 2166136261u ^ seed_carry, i;
#if EN_ENTROPY
    fm1_ent[22] = seed_carry;
#endif
    for (i = 0; i < 24u; i++) {
        const uint32_t a = (uint32_t)fm1_adc_read(FM1_ADC_MASTER), t = fm1_ticks();
#if EN_ENTROPY
        if (i < 8u) {
            fm1_ent[24 + i / 2u] |= (a & 0xFFFFu) << (16u * (i & 1u));
            fm1_ent[28 + i / 2u] |= (t & 0xFFFFu) << (16u * (i & 1u));
        }
#endif
        h = (h ^ a) * 16777619u;
        h = (h ^ t) * 16777619u;
        fm1_delay_ms(1);
    }
    h ^= h >> 15;
#if EN_ENTROPY
    fm1_ent[23] = h;
#endif
    seed_carry = h * 2654435761u + 1u;
    seed_last = h ? h : 1u;
    return seed_last;
}
/* The power-on root, each source folded in with splitmix64's finaliser, heaviest first: the boot counter (every power-on of a
 * unit differs), the flash part's unique ID (every unit differs), the RAM no one has written since power-on (a new install
 * differs at once), RAND64, and plat_seed's pot, timer and carry (a few bits each). */
static uint64_t flash_uid;                      /* the part's 128-bit ID folded to 64 (fm1_main reads it with the JEDEC id) */
static uint64_t ram_noise;                      /* fm1_ram_noise(), read in fm1_cstart before anything wrote there */
uint64_t plat_root(uint32_t boots)
{
    uint64_t r = en_mix64(boots, EN_SD_UNIT);
    r = en_mix64(r ^ flash_uid, EN_SD_UNIT);
    r = en_mix64(r ^ ram_noise, EN_SD_UNIT);
    r = en_mix64(r ^ ((uint64_t)fm1_rand_hi() << 32 | fm1_rand_lo()), EN_SD_UNIT);
    r = en_mix64(r ^ seed_last, EN_SD_UNIT);
    return r ? r : 1u;
}
uint32_t plat_ticks(void) { return fm1_ticks(); }

#if EN_PANEL_TEST
#define INJ_TAP_MS 80u                          /* a button tapped from the computer is held this long, as a finger would */
static uint32_t inj_held, inj_until;
#endif

uint32_t plat_buttons(void)
{
    uint32_t raw = fm1_in.buttons, out = 0, i;
    for (i = 0; i < NB; i++)
        if (raw & (1u << panel.btn[i]))
            out |= 1u << i;
#if EN_PANEL_TEST
    if (usb.inj_btn) {                          /* the computer's taps (usb.c): held for a moment */
        inj_held = usb.inj_btn;
        usb.inj_btn = 0;
        inj_until = plat_ms() + INJ_TAP_MS;
    }
    if (inj_held && (int32_t)(plat_ms() - inj_until) < 0)
        out |= inj_held;
    else
        inj_held = 0;
#endif
    return out;
}

uint32_t plat_keys(void) { return fm1_in.notes & ((1u << NKEYS) - 1u); }

int32_t plat_enc(int role)
{
    int32_t inj = 0;
    if (role < 0 || role >= NE)
        return 0;
#if EN_PANEL_TEST
    inj = usb.inj_enc[role];                    /* the computer's detents (usb.c), on top of the knob's own */
    usb.inj_enc[role] = 0;
#endif
    return fm1_enc_take(panel.enc[role]) * panel.dir[role] + inj;
}

static volatile uint32_t master_q12 = 2048;
uint32_t plat_master(void) { return master_q12; }
static volatile uint32_t batt_raw = 0xFFFFFFFFu;
uint32_t plat_battery(void) { return batt_raw; }
int plat_usb_power(void) { return usb.config && !usb.suspended; }

/* LEDs: the picture is built off-line and copied one byte per column (Felucca: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker) */
static uint8_t led_pos[FM1_NKEY];
static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < FM1_NKEY; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}
/* Glow: every button not lit is lit dim, on one scan frame in GLOW_DIV (the HAL's fm1_led_dim) */
#define GLOW_DIV 4u
static uint8_t glow_on = 1;
void plat_glow(int on) { glow_on = (uint8_t)(on != 0); }
/* PLAY has two LEDs: its red at the button's own position, a green at the keyless matrix position
 * column 8, row PA5 (found on the device). Green, unless recording. */
static uint8_t play_red;
void plat_play_red(int red) { play_red = (uint8_t)(red != 0); }
void plat_leds(uint32_t buttons, uint32_t keys)
{
    uint8_t nl[FM1_NCOL] = {0}, dl[FM1_NCOL] = {0};
    uint32_t i, c;
    for (i = 0; i < NB + NKEYS; i++) {
        uint32_t id = i < NB ? panel.btn[i] : 14u + (i - NB);
        int on = i < NB ? (buttons >> i) & 1u : (keys >> (i - NB)) & 1u;
        uint8_t q = led_pos[id];
        if (i == B_PLAY && !play_red)            /* PLAY's green LED instead (keyless position col 8, row PA5) */
            q = (uint8_t)((8u << 3) | 1u);
        if (q == 0xFF)
            continue;
        if (on)
            nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
        else if (i < NB && glow_on)
            dl[q >> 3] |= (uint8_t)(1u << (q & 7u));
    }
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led[c] = nl[c];
        fm1_led_dim[c] = dl[c];
    }
    fm1_led_dim_div = glow_on ? GLOW_DIV : 0u;
}

/* MIDI: Felucca's rings carry 4-byte USB-MIDI event packets, byte 0 = cable / CIN */
int plat_midi_in(uint32_t *pkt)
{
    if (mi_r == mi_w)
        return 0;
    *pkt = midi_in_q[mi_r % MQ];
    mi_r++;
    return 1;
}
void plat_midi_out(uint32_t pkt)                    /* the ring has one writer at a time: IRQs off */
{
    uint32_t f = irq_save();
    midi_out_event(pkt);
    irq_restore(f);
}
/* the engine's MIDI out (from the render): a USB-MIDI packet, cable 0, CIN = the status's high nibble */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { plat_midi_out(st >> 4 | st << 8 | d1 << 16 | d2 << 24); }

int plat_store_load(uint32_t obj, void *dst, uint32_t max) { return flash_ok ? st_load(obj, dst, max) : -1; }
static volatile uint32_t tel_stores, tel_store_us;       /* telemetry: flash writes so far, and how long the last one stopped the chip */
static uint8_t store_lock;                               /* a backup was restored: what is in RAM is out of date, so nothing more is written until the restart */
int plat_store_locked(void) { return store_lock; }
int plat_store_seamless(void) { return flash_ok && !susp_bad; }
int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t t0, r;
    if (!flash_ok)
        return -9;
    if (store_lock)
        return -8;
    t0 = fm1_ticks();
    r = (uint32_t)st_save(obj, src, len);
    tel_store_us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    tel_stores++;
    return (int)r;
}
int plat_store_restore(uint32_t obj, const void *src, uint32_t len)
{
    int r;
    if (!flash_ok)
        return -9;
    store_lock = 1;
    r = st_save(obj, src, len);
    tel_stores++;
    return r;
}

static volatile uint32_t audio_cpu_pct, audio_xruns, audio_late;
uint32_t plat_cpu_pct(void) { return audio_cpu_pct; }
uint32_t plat_xruns(void) { return audio_xruns; }
uint32_t plat_late(void) { return audio_late; }
static volatile uint32_t pk_cur_pct, pk_prev_pct, pk_n;   /* the longest render, in percent of its time, in this second and the last */
uint32_t plat_peak_pct(void) { return pk_cur_pct > pk_prev_pct ? pk_cur_pct : pk_prev_pct; }
uint32_t plat_cpu1_pct(void) { return fm1_core1_load(); }
uint32_t plat_core2(void) { return EN_CORE2 ? (fm1_core1_online() ? 1u : 2u) : 0u; }
