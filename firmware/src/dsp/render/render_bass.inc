/* SPDX-License-Identifier: GPL-3.0-only */
/* Part of the unity build, included by amb.c. */

/* (0.14.4 tried this in RAM, .ram_hot: on the device the bass costs about 200 us a chunk whatever the chunk's length, the most of any stage, which
 * looks like its code fetched cold from the flash each chunk. It makes 43 calls out to helpers the compiler keeps in the flash, and a pi32v2 call
 * cannot reach the flash from RAM (R_PI32V2_LONG_JUMP_23M2 truncated), so it needs those helpers inlined or in RAM with it first.) */
static lowcut_t top_cut;                        /* the top keeps its harmonics above the style's corner (DK_BASS_LAYERS_TABLE): under it the sub is the bass alone */

/* The sub plays the note's pitch class between 31 and 62 Hz (B0 to B1), where the references put theirs (the lowest holds C1 at
 * 33 Hz; none goes under 30 Hz): an octave under a high top, the top's own octave or above a low one. The octave follows the
 * note the bass is going to, not the gliding pitch, so a glide never jumps. Returns the sub's frequency over the note's. */
#define SUB_LO 31.0f
EN_INL float sub_octave(float note_hz)
{
    float k = 1.0f;
    while (note_hz * k >= 2.0f * SUB_LO)
        k *= 0.5f;
    while (note_hz * k < SUB_LO)
        k *= 2.0f;
    return k;
}
/* A SOUND SWAPPED (FLIP, CHANGE, NEW BASS, a mix's changeover): the voice fades out over 5 ms on an S curve, takes the new sound
 * while silent (its filter type with it), and fades back in. Switched under a held sub, the sound's jump clicked (hub
 * tools/dubplate/host/swap_click.c: up to 33 dB over the bass's own edges). A bass not sounding takes the sound at once. */
static uint8_t bass_snd = 255;                  /* the sound the voice plays (EN_NSOUND or more: none yet) */
static float bass_xf = 1.0f;                    /* the swap's fade: 1 the sound full, 0 silent */
#define BASS_XF_K (1.0f / (0.005f * EN_SR))
static EN_HOT void render_bass(uint32_t n)
{
    uint32_t j;
    const int style = sty(PS_BASS), want = (unsigned)par[P_DR_INST] < EN_NSOUND ? par[P_DR_INST] : 0;
    if (bass_snd >= EN_NSOUND || (want != bass_snd && (bass_xf <= 0.0f || bass.amp < 1e-5f))) {
        if (bass.amp < 1e-5f)
            bass_xf = 1.0f;
        bass_snd = (uint8_t)want;
    }
    const int snd = bass_snd;
    const float xf_step = want == snd ? BASS_XF_K : -BASS_XF_K;
    const drone_snd_t *DS = &DRONE_SOUND[snd];
    const int dest = par[P_DL_DEST], osc = DS->osc;
    const float depth = (float)par[P_DL_DEPTH] * 0.01f, lv = dest == 2 ? 1.0f - 0.8f * depth * (0.5f - 0.5f * drone_lfo.v) : 1.0f,
                drv = 1.4f * DS->drive * (osc == DO_SINE ? 0.1f * (float)BASS_LAYERS[style][2] : 1.0f) *
                      (dest == 3 ? 1.0f + 2.5f * depth * (0.5f + 0.5f * drone_lfo.v) : 1.0f),
                sine_h2 = (float)BASS_LAYERS[style][3] / 100.0f,   /* (15: exactly 0.15f) */
                g = bass_vol * 0.36f * DS->g / fm_minf(1.0f + 0.15f * (DS->drive - 1.0f), 1.3f),
                dsaw = DS->saw, dsub = DS->sub,
                tgt = (en_playing && (bl_lined() || ar_in(EN_TR_DRONE))) || bass.play ? 1.0f : 0.0f,   /* (the drone lets go when the arrangement takes it out) */
                rate = tgt > 0.0f ? 1.0f / ((bass.play ? 0.03f : 2.0f) * EN_SR) : 1.0f / (4.0f * EN_SR),
                fmi = 0.5f + 2.2f * bass.env + 0.3f * arcm, pw = 0.5f + 0.3f * mod[9].v,
                sub_g = BASS_SUB * fm_exp2f((float)BASS_LAYERS[style][0] * 0.16609640f),
                top_g = fm_exp2f((float)BASS_LAYERS[style][1] * 0.16609640f),
                top_k = (float)BASS_LAYERS[style][4] * (1.0f / 15.0f) * LOWCUT_K;   /* (15, 150 Hz: exactly LOWCUT_K) */
    const int keyed = bass.play, bl_on = bl_lined() || keyed;   /* the drone as a bass line (or the keys' notes): its notes' envelope in the loop, a key's held while it is */
    const int fam = DRONE_FAM[snd], bf = bf_type ? bf_type : BFAM[fam].bf, swap_db = bass_swap_db(style, bass_home, snd);
    const float swap_t = swap_db ? fm_exp2f((float)swap_db * 0.16609640f) : 1.0f;
    if (bf != bass.bf) {                        /* another type: its stages from silence, its coefficients at the next sample */
        bass.s[0] = bass.s[1] = bass.s[2] = bass.s[3] = bass.s[4] = bass.s[5] = bass.s[6] = bass.s[7] = 0.0f;   /* (no loop: it */
        bass.lad[0] = bass.lad[1] = bass.lad[2] = bass.lad[3] = 0.0f;                                          /* compiles to a memset call) */
        dr_ctl = 0;
        bass.bf = (uint8_t)bf;
    }
    float p0 = bass.ph[0], p1 = bass.ph[1], p2 = bass.ph[2], sp = bass.sph, mp = bass.mph, amp = bass.amp, f, i0, i1, i2, mi, isub;
    if (amp < 1e-5f && !en_playing && !bass.play) {
        bass.amp = 0.0f;
        en_bass_level = 0.0f;
        for (j = 0; j < n; j++)
            bass_o[j] = 0.0f;
        return;
    }
    {
        float gk = bass.play ? GLIDE_K * 12.0f : GLIDE_K;
        if (bl_on && !keyed)                    /* a bass line: no glide is the note itself; else its time, 10 .. 410 ms */
            gk = par[P_BL_GLIDE] ? 1.0f / ((0.01f + 0.004f * (float)par[P_BL_GLIDE]) * EN_SR) : 1.0f;
        if (bl_dive_k > 0.0f)                   /* the phrase end's dive */
            gk = bl_dive_k;
        bass.note += (bass.target - bass.note) * fm_minf((float)n * gk, 1.0f);
    }
    f = mtof(bass.note + sl_pitch + (dest == 1 ? depth * drone_lfo.v : 0.0f));   /* the sub motion's pitch; the LFO on the pitch: a semitone at most */
    i0 = f * (osc == DO_FIFTHS ? 1.49831f : osc == DO_HOOVER ? 0.9862f : osc == DO_REESE ? 0.99367f : 0.99481f) *
         (1.0f / EN_SR);                        /* -9, 0, +9 cents (Reese: 11, Hoover: 24; Fifths: a fifth) */
    i1 = f * (1.0f / EN_SR);
    isub = i1 * sub_octave(mtof(bass.target));
    i2 = f * (osc == DO_HOOVER ? 1.0140f : osc == DO_REESE ? 1.00637f : 1.00521f) * (1.0f / EN_SR);
    mi = osc == DO_METAL ? i1 * 1.4142f : osc == DO_FMR ? i1 * DRONE_FR[snd] : i1 * (1.5f + 2.5f * bass.env);   /* Metal's and FMR's modulator; Sync's slave */
    for (j = 0; j < n; j++) {
        float x;
        if (!(dr_ctl++ & 31u)) {                /* the filter, every 32 samples (counted across chunks) */
            float oct, fc;
            oct = (float)par[P_DR_CUT] * 0.075f - 1.5f + DS->cut + (dest == 0 ? 2.5f * depth * drone_lfo.v : 0.0f) +
                  4.0f * (float)par[P_DE_AMT] * 0.01f * bass.env + 0.8f * motion * mod[9].v + 0.8f * arcm -
                  (ar_held(EN_TR_DRONE) ? 0.0f : 2.0f * fm_maxf(brk, 0.0f) + 1.6f * fm_minf(brk, 0.0f)) - 0.35f * bass_duck * pulse_vol +
                  4.0f * (float)par[P_LK_KICK] * 0.01f * lk_kick +   /* the links: the kick opens it */
                  0.1f * (float)BM[style].oct * bm_lift +            /* the lift: a fill in the bass */
                  bl_cut + sm_close;                     /* the note's role, a struck top: where its filter starts; the sub motion's close */
            bl_cut *= BL_CUT_OPEN;
            sm_close += (sm_close_to - sm_close) * sm_close_k;
            fc = fm_clampf(f * 2.0f * fm_exp2f(oct), 45.0f, 9000.0f);
            {
                const float k = fm_maxf(reso_k * (1.0f - 0.007f * (float)BM[style].res * bm_lift), 0.12f);   /* 1.5 none .. 0.12 singing */
                if (bf == EN_BF_LADDER) {
                    bass.lg = fm_minf(1.0f - fm_expf(-6.2831853f * fc * (1.0f / EN_SR)), BF_LADDER_G);
                    bass.lres = 3.8f * (1.5f - k) * (1.0f / 1.38f);       /* the same knob: no feedback .. near self-oscillation */
                } else if (bf == EN_BF_LP48) {
                    svf_coefs(bass.c1, fc, fm_maxf(BF_LP48_K * k * (1.0f / 1.5f), 0.04f));
                    svf_coefs(bass.c2, fc, 1.111f);
                    svf_coefs(bass.c3, fc, 1.663f);
                    svf_coefs(bass.c4, fc, 1.962f);
                } else {
                    svf_coefs(bass.c1, fc, k);
                    svf_coefs(bass.c2, fc * 1.3f, 1.4f);
                }
            }
        }
        switch (osc) {
        case DO_REESE:                          /* two saws far apart: a slow phasing growl */
            x = (blep_saw(p0, i0) + blep_saw(p2, i2)) * dsaw * 1.35f;
            break;
        case DO_PULSE: {                        /* a pulse, its width wandering */
            float q = p1 + pw;
            if (q >= 1.0f)
                q -= 1.0f;
            x = (blep_saw(p1, i1) - blep_saw(q, i1)) * dsaw * 1.4f;
            break;
        }
        case DO_FM:                             /* two-operator FM, the envelope opening the index */
            x = sine_any(p1 + fmi * sine(p0)) * dsaw * 2.2f;
            break;
        case DO_ORGAN:
            x = (sine(p1) + 0.5f * sine(2.0f * p1) + 0.33f * sine(3.0f * p1) + 0.2f * sine(4.0f * p1)) * dsaw * 1.5f;
            break;
        case DO_SINE:
            x = (sine(p1) + sine_h2 * sine(2.0f * p1)) * dsaw * 1.8f;
            break;
        case DO_SQUARE: {                       /* a square: the saw less itself half a turn on */
            float q = p1 + 0.5f;
            if (q >= 1.0f)
                q -= 1.0f;
            x = (blep_saw(p1, i1) - blep_saw(q, i1)) * dsaw * 1.2f;
            break;
        }
        case DO_HOOVER: {                       /* two pulses (a third wide), far apart, and the saw's octave down */
            float q0 = p0 + 0.3f, q2 = p2 + 0.3f;
            if (q0 >= 1.0f)
                q0 -= 1.0f;
            if (q2 >= 1.0f)
                q2 -= 1.0f;
            x = (blep_saw(p0, i0) - blep_saw(q0, i0) + blep_saw(p2, i2) - blep_saw(q2, i2)) * dsaw * 0.9f +
                0.5f * dsaw * (2.0f * sp - 1.0f);
            break;
        }
        case DO_FIFTHS:                         /* the root and the fifth (p0 runs at 3/2) */
            x = (blep_saw(p1, i1) + 0.75f * blep_saw(p0, i0)) * dsaw * 1.1f;
            break;
        case DO_FMR:                            /* FM at the sound's own ratio, the envelope opening the index */
            x = sine_any(p1 + (0.25f + 1.5f * bass.env) * sine(mp)) * dsaw * 2.0f;
            break;
        case DO_METAL:                          /* FM, the modulator at 1.41: off the harmonics */
            x = sine_any(p1 + (0.3f + 1.6f * bass.env) * sine(mp)) * dsaw * 2.0f;
            break;
        case DO_SYNC:                           /* a saw synced to the note, the envelope sweeping it */
            x = blep_saw(mp, mi) * dsaw * 1.3f;
            break;
        default:                                /* three saws a few cents apart */
            x = (blep_saw(p0, i0) + blep_saw(p1, i1) + blep_saw(p2, i2)) * dsaw;
            break;
        }
        const float sub = dsub * sine(sp);      /* the sub: a clean sine between 31 and 62 Hz (sub_octave), apart from the filter and the drive */
        p0 += i0;
        p1 += i1;
        p2 += i2;
        sp += isub;
        mp += mi;
        if (mp >= 1.0f)
            mp -= (float)(int)mp;
        if (osc == DO_SYNC && p1 >= 1.0f)
            mp = (p1 - 1.0f) * (mi / i1);       /* the sync: the slave starts again with the note */
        if (p0 >= 1.0f)
            p0 -= 1.0f;
        if (p1 >= 1.0f)
            p1 -= 1.0f;
        if (p2 >= 1.0f)
            p2 -= 1.0f;
        if (sp >= 1.0f)
            sp -= 1.0f;
        x = fm_tanhf(x * drv);                  /* the top: driven first, then filtered, so an open filter is bright and a closed one clean */
        if (bf == EN_BF_LADDER) {               /* the feedback from the last pole, saturated; half its loss made back */
            const float g = bass.lg, u = bf_sat(x - bass.lres * bass.lad[3]);
            bass.lad[0] += g * (u - bass.lad[0]);
            bass.lad[1] += g * (bass.lad[0] - bass.lad[1]);
            bass.lad[2] += g * (bass.lad[1] - bass.lad[2]);
            bass.lad[3] += g * (bass.lad[2] - bass.lad[3]);
            x = bass.lad[3] * (1.0f + 0.5f * bass.lres);
        } else {
            x = svf_lp(x, bass.c1, &bass.s[0]);
            x = svf_lp(x, bass.c2, &bass.s[2]);
            if (bf == EN_BF_LP48) {
                x = svf_lp(x, bass.c3, &bass.s[4]);
                x = svf_lp(x, bass.c4, &bass.s[6]);
            }
        }
        if (fam == BFAM_REESE) {                /* the vowel: the band-pass's output added */
            const float v3 = x - bass.fs[1], v1 = FORMANT_C[0] * bass.fs[0] + FORMANT_C[1] * v3, v2 = bass.fs[1] + FORMANT_C[1] * bass.fs[0] + FORMANT_C[2] * v3;
            bass.fs[0] = 2.0f * v1 - bass.fs[0];
            bass.fs[1] = 2.0f * v2 - bass.fs[1];
            x += 0.8f * v1;
        }
        if (osc == DO_SINE)                     /* a sine's top is the bass's body (an 808, a deep sub): whole */
            x *= lv * BASS_BODY * top_g;
        else                                    /* harmonics: the layer above the sub */
            x = lowcut_at(&top_cut, x, top_k) * lv * BASS_TOP * top_g;
        amp += (tgt - amp) * rate;
        bl_so_g += ((bl_subout && !ar_held(EN_TR_DRONE) ? 0.0f : sl_lvl) - bl_so_g) * 0.005f;   /* the phrase end's sub out and the sub motion's level, about 5 ms (no sub out on a bass in hand) */
        if (!bl_on) {
            x += sub * sub_g * bl_so_g;         /* the wobble's level moves the top; the sub holds */
        } else {                                /* the line's note: the top 4 ms in, a slow fall while it holds, 4 ms out; the sub its own */
            if (bl_up) {
                bl_env += 1.0f / (0.004f * EN_SR);
                if (bl_env >= 1.0f) {
                    bl_env = 1.0f;
                    bl_up = 0;
                }
            } else if (bl_gate > 0.0f || keyed) {
                bl_gate -= 1.0f;
                bl_env *= bl_fall;
            } else {
                bl_env *= 0.9948f;
            }
            if (sb_up) {
                sb_env += 1.0f / (SB_ATTACK_S * EN_SR);
                if (sb_env >= 1.0f) {
                    sb_env = 1.0f;
                    sb_up = 0;
                }
            } else {
                sb_env *= bl_gate > 0.0f || keyed ? sb_fall : SB_RELEASE;
            }
            x = x * bl_env * bl_top_g + sub * sub_g * sb_env * bl_sub_g * bl_so_g;
        }
        if (swap_g != swap_t)
            swap_g = fm_fabsf(swap_t - swap_g) < 1e-4f ? swap_t : swap_g + (swap_t - swap_g) * SWAP_K;
        if (xf_step < 0.0f ? bass_xf > 0.0f : bass_xf < 1.0f)
            bass_xf = fm_clampf(bass_xf + xf_step, 0.0f, 1.0f);
        bass_o[j] = x * amp * (g * swap_g) * (bass_xf * bass_xf * (3.0f - 2.0f * bass_xf)) * TG(TR_DRONE, j);   /* (into the mix by render_chunk, with its sends: 0.06 and 0.04 of it) */
    }
    for (j = 0; j < 8; j++)
        bass.s[j] = fm_flush(bass.s[j]);
    for (j = 0; j < 4; j++)
        bass.lad[j] = fm_flush(bass.lad[j]);
    bass.fs[0] = fm_flush(bass.fs[0]);
    bass.fs[1] = fm_flush(bass.fs[1]);
    sb_env = fm_flush(sb_env);
    bass.ph[0] = p0;
    bass.ph[1] = p1;
    bass.ph[2] = p2;
    bass.sph = sp;
    bass.mph = mp;
    bass.amp = amp;
    en_bass_level = bl_on ? amp * bl_env : amp;
}

