/* SPDX-License-Identifier: GPL-3.0-only */
/* The keys down and up: a note, a drum, Hold. Part of the unity build: ui.c includes it. */
static void lt_release(void)                     /* Hold: the notes ringing on, let go */
{
    int k;
    for (k = 0; k < ui.lt_n; k++)
        en_note(ui.lt_vc[k], ui.lt_note[k], 0);
    ui.lt_n = 0;
}
/* the DRUMS voice: the keys' tones t up from the bottom are the kick, snare, clap, closed hat, open hat, perc and the
 * perc a fourth up; the next seven again, the perc a fifth and an octave up. A note for EN_V_DRUM: the lane | the
 * semitones << 3. */
static int jam_drum(int t)
{
    const int d = t % 7, up = d < 5 ? 0 : (d == 6 ? 5 : 0) + t / 7 * 7;
    return (d == 6 ? 5 : d) | (up > 15 ? 15 : up) << 3;
}
static void jam_down(int i)
{
    static const int8_t REG[JV_DRUMS] = {12, 0, 0, -12};   /* each part in its own register over the keys' scale from C3: the pluck from C4, the bass from C2 */
    static const int8_t DROP[JV_DRUMS] = {0, 0, 12, 24};   /* the engine plays the acid an octave and the drone two below the key */
    uint8_t nn[4];
    const int n = jam_notes(i, nn), vc = ui.jam_voice % NJV;
    int k, others = 0;
    rec_join(vc);
    if (vc == JV_DRUMS) {                        /* the kit: a hit, no note held */
        const int hit = jam_drum(jam_tone >= 0 ? jam_tone : i);
        en_note(EN_V_DRUM, hit, 1);
        if (rec_writes(JV_DRUMS))
            rec_drum(hit & 7);
        return;
    }
    for (k = 0; k < NKEYS; k++)
        if (k != i)
            others |= ui.jam_n[k];
    if (!others) {                               /* a new hand: what Hold kept goes */
        lt_release();
        if (ui.arp_mode && ui.jam_hold)
            arp_clear();
    }
    if (vc == 0 && proj.par[P_CM_LVL] < 15)
        knob_set(P_CM_LVL, 40);                  /* the pluck has to be audible to be played */
    ui.jam_n[i] = (uint8_t)n;
    ui.jam_vc[i] = JVC[vc];
    if (ui.arp_mode) {                           /* the arp takes the notes */
        for (k = 0; k < n; k++) {
            const int key = nn[k] + REG[vc] + DROP[vc];
            ui.jam_note[i][k] = (uint8_t)(key > 127 ? 127 : key);
            arp_add(ui.jam_note[i][k]);
        }
        if (rec_writes(vc))                  /* (recording works with the arp on too) */
            rec_note(vc, i, nn[0] + REG[vc] + (vc == JV_BASS ? DROP[vc] : 0));
        return;
    }
    for (k = 0; k < n; k++) {
        const int key = nn[k] + REG[vc] + DROP[vc];
        ui.jam_note[i][k] = (uint8_t)(key > 127 ? 127 : key);
        en_note(JVC[vc], ui.jam_note[i][k], 1);
        jam_trail(ui.jam_note[i][k]);
    }
    if (rec_writes(vc))
        rec_note(vc, i, nn[0] + REG[vc] + (vc == JV_BASS ? DROP[vc] : 0));
}
static void home_down(int k)                    /* a white key on a playing page: the scale from the root up, in the keys' part's register */
{
    int s;
    for (s = 0; s < 16; s++)
        if (WHITE_KEY[s] == k) {
            jam_tone = (int8_t)s;
            jam_down(k);
            jam_tone = -1;
        }
}
static void jam_up(int i)
{
    int k;
    hold_end(i);                                 /* (a held note a take is writing: it ends here) */
    if (ui.arp_mode) {                           /* the arp: the note leaves it, unless Hold keeps it */
        if (!ui.jam_hold)
            for (k = 0; k < ui.jam_n[i]; k++)
                arp_del(ui.jam_note[i][k]);
        ui.jam_n[i] = 0;
        return;
    }
    for (k = 0; k < ui.jam_n[i]; k++) {
        if (ui.jam_hold && ui.lt_n < 8) {        /* Hold: it rings on until the next keys */
            ui.lt_note[ui.lt_n] = ui.jam_note[i][k];
            ui.lt_vc[ui.lt_n++] = ui.jam_vc[i];
        } else {
            en_note(ui.jam_vc[i], ui.jam_note[i][k], 0);
        }
    }
    ui.jam_n[i] = 0;
}
