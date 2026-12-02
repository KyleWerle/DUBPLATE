/* SPDX-License-Identifier: GPL-3.0-only */
/* The power-on noise sources. The WL82's RAND64 register pair (the SDK's JL_RAND: lsfr_base + map_adr(0x3b, 0)), read-only:
 * a few bits change from boot to boot, none between reads (the entropy diagnostic, EN_ENTROPY). And the RAM nothing has
 * written since power-on. */
#ifndef FM1_RAND_H
#define FM1_RAND_H
#include <stdint.h>

#define FM1_RAND_R64L (*(volatile const uint32_t *)0x1EC00u)
#define FM1_RAND_R64H (*(volatile const uint32_t *)0x1EC04u)

static inline uint32_t fm1_rand_lo(void) { return FM1_RAND_R64L; }
static inline uint32_t fm1_rand_hi(void) { return FM1_RAND_R64H; }

/* The RAM no one has written since power-on, hashed (FNV-1a, 64 bits): the user stack's lowest 4 KB, which the boot never
 * reaches, and the RAM between .bss and the pool, which no section claims. Neither crt0 nor fm1_cstart clears them. After a
 * power cut they hold the cells' power-up state, a few hundred bits that differ from boot to boot; after a reset, what the
 * last run left there. Call it first thing in fm1_cstart, before the .bss clear and before the stack goes deep. */
extern char _ustack_lo[];
extern uint32_t _bss_end[], _ram_end[];
static inline uint64_t fm1_ram_hash(uint64_t h, const void *lo, const void *hi)
{
    const volatile uint32_t *p = (const volatile uint32_t *)lo;
    for (; (const void *)p < hi; p++)
        h = (h ^ *p) * 0x100000001B3ull;
    return h;
}
static inline uint64_t fm1_ram_noise(void)
{
    return fm1_ram_hash(fm1_ram_hash(0xCBF29CE484222325ull, _ustack_lo, _ustack_lo + 4096), _bss_end, _ram_end);
}

#endif
