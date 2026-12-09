/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

static void drain(void)
{
    while (q_r != q_w) {
        uint32_t c = q[q_r % QN];
        int a = (int)(c >> 16 & 0xFFu), b = (int)(int16_t)(c & 0xFFFFu);
        BARRIER();
        q_r++;
        switch (c >> 24) {
        case C_SET:
            if (a < P_NPARAMS)
                apply(a, b);
            break;
        case C_POOL: pool_set((uint32_t)b & 0xFFFu); break;
        case C_PLAY:
            if (a && !en_playing) {
                intro_t = 0;                     /* the intro from the start */
                play_start(1);
            }
            else if (!a && en_playing)
                play_stop();
            break;
        case C_NEXT:
            if (en_playing)
                change_pending = 1;
            else if (!pr_n && !par[P_BLANK])
                chord_change();
            break;
        case C_FREEZE: en_frozen = (uint8_t)(a != 0); break;
        case C_SEED: {                           /* the low half, then the high half; a >> 1: the stream */
            static uint16_t lo;
            uint32_t s;
            if (!(a & 1)) {
                lo = (uint16_t)b;
                break;
            }
            s = (uint32_t)lo | (uint32_t)(uint16_t)b << 16;
            if (a >> 1 == EN_SEED_NEWBASS) {
                nb_rng = s;
                break;
            }
            rng ^= s * 2654435761u;
            if (!rng)
                rng = 1u;
            break;
        }
        case C_ROOT: {                           /* four words, lowest first */
            static uint64_t in;
            const int sh = 16 * (a & 3);
            in = (in & ~(0xFFFFull << sh)) | (uint64_t)(uint16_t)b << sh;
            if (a == 3)
                root_take(in);
            break;
        }
        case C_CLOCK:
            en_ext = 1;
            ext_age = 0;
            if (a == EN_CLK_TICK) {
                if (en_playing)
                    clock_pulse();
            } else if (a == EN_CLK_START) {
                play_start(1);
            } else if (a == EN_CLK_CONTINUE) {
                if (!en_playing)
                    play_start(0);
            } else if (en_playing) {
                play_stop();
            }
            break;
        case C_PANIC: quiet(); break;
        case C_MUTE: muted = (uint8_t)(a != 0); break;
        case C_HUSH: hush = (uint8_t)(a != 0); break;
        case C_NOTE: note_cmd(a, b & 0x7F, b >> 8); break;
        case C_REGROW: regrow(); break;
        case C_INTRO:                            /* set while playing: no intro now, the next Play's (unless play has only just begun: the boot's) */
            intro_len = a * (int32_t)EN_SR;
            intro_t = en_playing && en_bars >= 16u ? intro_len : 0;
            break;
        case C_OPEN:                             /* a style or a piece comes in while playing: the opening playing ends; the new one's from the next bar */
            open_left = en_open_left = 0;
            open_q = (uint8_t)(en_playing && !intro_len && OPEN[sty(PS_MIX)].bars);
            break;
        case C_SNAP: {                           /* the shared notes: the pad moves to them (or back) at its next breaths, as on a new key */
            const int pad_was = snap_groups >> PS_PAD & 1u;
            snap_pcs = (uint16_t)(b & 0xFFF);
            snap_groups = (uint8_t)(snap_pcs ? a & (1 << PS_LEAD | 1 << PS_PLUCK | 1 << PS_PAD) : 0);
            if (nsteps && (pad_was || snap_groups >> PS_PAD & 1u)) {
                pad_retarget();
                pad_handoff();
            }
            break;
        }
        case C_SECTION:
            if (a == EN_CMD_BREAK && sec != SEC_GROOVE && sec != SEC_BUILD)
                break;                          /* already down */
            sec_req = a + 1;
            en_sec_req = (uint8_t)sec_req;
            if (!en_playing) {                  /* resting: now */
                section_cmd(a);
                sec_req = 0;
                drum_publish();
            }
            break;
        case C_FXK:
            if (a < EN_NFXK)
                fxk_v[a] = (int16_t)b;
            break;
        case C_MIX: {                           /* the faded side: (1 - d)^2, d the distance from the middle (0..1): small turns are heard, the end stop is silent */
            const float d = fm_clampf((float)(b - 50) * (1.0f / 50.0f), -1.0f, 1.0f), u = 1.0f - (d < 0.0f ? -d : d);
            mix_drums = d < 0.0f ? u * u : 1.0f;
            mix_tonal = d > 0.0f ? u * u : 1.0f;
            break;
        }
        case C_SITOUT: ar_sit = (uint8_t)(b & 0xFF); break;
        case C_MIXIN: ar_mix_in = (uint8_t)(b & 0xFF); break;
        case C_TAKE: ar_take_set((uint8_t)a, (uint8_t)b); break;
        case C_PROG: prog_take(a, b); break;
        case C_BLINE:
            if (a < EN_BL_STEPS) {
                blr[a] = (uint8_t)(b & 63);
                blr_tie = (uint16_t)((blr_tie & ~(1u << a)) | (uint32_t)(b >> 6 & 1) << a);
            } else {
                blr_on = (uint8_t)(b != 0);
            }
            break;
        case C_TRK:
            trk_mute = (uint8_t)(b & 0xFF);
            trk_solo = (uint8_t)(b >> 8 & 0xFF);
            break;
        case C_GATEPAT: gx_pat = (uint16_t)b; break;
        case C_MOVES: moves_pick(); break;
        case C_FLIPSEQ: flip_seq(a); break;
        case C_BFILT: bf_type = (uint8_t)((unsigned)a < EN_BF_N ? a : EN_BF_SOUND); break;
        case C_SUBM: sm_depth = (float)(a < 0 ? 0 : a > 100 ? 100 : a) * 0.01f; break;
        case C_BHOME:                            /* the sound playing is the one the bass level was set for */
            bass_home = (uint8_t)par[P_DR_INST];
            swap_g = 1.0f;
            break;
        case C_CHSEED: {                         /* the stored set's low half, then its high half */
            static uint16_t lo;
            if (a == 0)
                lo = (uint16_t)b;
            else
                ch_seed_take((uint32_t)lo | (uint32_t)(uint16_t)b << 16);
            break;
        }
        case C_FILLQ:
            fill_q = 1;
            fill_q_kind = (uint8_t)a;
            break;
        case C_FLXH: flx_phys = (uint8_t)a; break;
        case C_SHED: en_shed_level = (uint8_t)a; break;
        case C_USERVOICE: fm_user_take(a); break;
        case C_USERCLEAR: fm_user_wipe(); break;
        case C_ARPCFG:
            if (a == 0)
                arp_snd = (uint8_t)(b < 0 ? 0 : b > CM_NPLAIN + ARP_NX ? CM_NPLAIN + ARP_NX : b);
            else if (a == 1)
                arp_dec = (uint8_t)(b < 0 ? 0 : b > 100 ? 100 : b);
            else if (a == 3)
                arp_lpk = b <= 0 ? 0.25f : b == 1 ? 0.12f : b == 2 ? 0.06f : 1.0f;
            else if (a == 2)
                arp_lvl = (uint8_t)(b < 0 ? 0 : b > 100 ? 100 : b);
            if (!arp_snd)
                arpv[0].env = arpv[1].env = arpv[2].env = 0.0f;
            break;
        case C_ACKEPT: ac_kept = 1; break;
        case C_ACSTEP: ac_step_set(a & 15, b & 15, b >> 4 & 3, b >> 6 & 1, b >> 7 & 1, b >> 8 & 1); break;
        case C_ACCAP: ac_capture(a & 15, b & 127, a >> 4 & 1, a >> 5 & 1); break;
        case C_CMCAP: cm_capture(a % EN_CM_SLOTS, b & 128 ? -1 : b & 127); cm_publish(); break;
        case C_CMSTEP: cm_step_set(a % EN_CM_SLOTS, b & 15, b >> 4 & 3); break;
        case C_FXS:
            if (a < EN_NFXS)
                fxs_v[a] = (int16_t)b;
            break;
        case C_FX:
            fx_req = (fx_req & ~(0xFFFFull << (16 * (a & 3)))) | (uint64_t)(b & 0xFFFF) << (16 * (a & 3));
            break;
        }
    }
}

