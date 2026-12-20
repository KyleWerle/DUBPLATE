/* SPDX-License-Identifier: GPL-3.0-only */
/* The USB MIDI input (usb.c, ep1_rx): packets as the host's bulk transfer leaves them, the clock's messages out to their hook and the
 * notes into the queue, in the order they came. The controller's registers are an array here. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void clock_in(uint32_t src, uint32_t st, uint32_t v);
#define MIDI_CLOCK(src, st, v) clock_in(src, st, v)
#include "fm1_usb.h"
static uint32_t sie[256], sie_at;
#define fm1_usb_sie_on() 1
#define fm1_usb_sie_done() 1
#define fm1_usb_sie_wr_start(r, v) (sie[(r) & 255u] = (v))
#define fm1_usb_sie_rd_start(r) (sie_at = (r) & 255u)
#define fm1_usb_sie_data() sie[sie_at]
#define fm1_usb_rx_sync() ((void)0)
#include "drivers/usb.c"

static int fails;
static uint32_t got[64], n_got;
static void clock_in(uint32_t src, uint32_t st, uint32_t v)
{
    if (src != MIDI_USB)
        fails++;
    got[n_got++ % 64u] = st << 16 | v;
}
static void packet(const uint8_t *b, uint32_t n)
{
    memcpy(ep1rx, b, n);
    sie[S_RXCOUNT1] = n;
    sie[S_RXCOUNT2] = 0;
    sie[S_RXCSR1] = 1;
    if (!ep1_waiting()) {
        printf("FAIL the packet waiting is not seen\n");
        fails++;
    }
    ep1_rx();
}
static void want(const char *what, const uint32_t *p, uint32_t n, uint32_t notes)
{
    if (n_got != n || memcmp(got, p, n * 4u) || mi_w - mi_r != notes) {
        printf("FAIL %s: %u clock messages (wanted %u), %u notes (wanted %u)\n", what, n_got, n, mi_w - mi_r, notes);
        fails++;
    }
    n_got = 0;
    mi_r = mi_w;
}

int main(void)
{
    {
        static const uint8_t b[] = {0x0F, 0xFA, 0, 0, 0x0F, 0xF8, 0, 0, 0x09, 0x90, 60, 100, 0x0F, 0xF8, 0, 0, 0x0F, 0xFC, 0, 0, 0x0F, 0xFB, 0, 0};
        static const uint32_t p[] = {0xFAu << 16, 0xF8u << 16, 0xF8u << 16, 0xFCu << 16, 0xFBu << 16};
        packet(b, sizeof b);
        want("start, ticks round a note, stop, continue", p, 5, 1);
    }
    {
        static const uint8_t b[] = {0x05, 0xF8, 0, 0, 0x15, 0xFA, 0, 0};
        static const uint32_t p[] = {0xF8u << 16, 0xFAu << 16};
        packet(b, sizeof b);
        want("single bytes sent as CIN 5, on any cable", p, 2, 0);
    }
    {
        static const uint8_t b[] = {0x03, 0xF2, 0x10, 0x02, 0x0F, 0xFE, 0, 0};
        static const uint32_t p[] = {0xF2u << 16 | 0x110u};
        packet(b, sizeof b);
        want("the song position, and active sensing left out", p, 1, 0);
    }
    {   /* a tick while the notes' queue is full still counts */
        static const uint8_t b[] = {0x0F, 0xF8, 0, 0, 0x09, 0x90, 60, 100};
        static const uint32_t p[] = {0xF8u << 16};
        mi_w = mi_r + MQ;
        packet(b, sizeof b);
        want("a tick past a full queue", p, 1, MQ);
    }
    {   /* a clock inside a SysEx's packets leaves the SysEx as it was */
        static const uint8_t b[] = {0x04, 0xF0, 0x7D, 1, 0x0F, 0xF8, 0, 0, 0x07, 2, 3, 0xF7};
        static const uint32_t p[] = {0xF8u << 16};
        packet(b, sizeof b);
        want("a tick inside a SysEx", p, 1, 0);
    }
    printf(fails ? "usb midi: %d FAILED\n" : "usb midi: ok\n", fails);
    return fails != 0;
}
