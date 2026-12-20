/* SPDX-License-Identifier: GPL-3.0-only */
/* arp.c: The arp: the keys held played one after another on the sixteenths. */
#ifndef APP_ARP_H
#define APP_ARP_H

static void jam_trail(int note);
static uint32_t ap_rand(void);
static void arp_release(void);
static void arp_clear(void);
static void arp_add(int note);
static void arp_del(int note);
static int arp_pick(int s, uint8_t *out);
static void arp_tick(void);
static void arp_push(void);

#endif
