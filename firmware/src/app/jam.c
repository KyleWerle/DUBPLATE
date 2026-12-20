/* SPDX-License-Identifier: GPL-3.0-only */
/* The keys' voices and modes: what the keys play. Part of the unity build: ui.c includes it. */
/* THE KEYS play the KEYS part (Play's knob 3; a part's pages set it to that part) in the scale, each part in its own register. */
static const char *const JV_NAME[NJV] = {"PLUCK", "PAD", "LEAD", "BASS", "DRUMS"};
static const char *const JM_NAME[8] = {"SCALE", "CHORDS", "HARP", "7THS", "SUS2", "SUS4", "POWER", "ADD9"};
static const char *const JO_NAME[5] = {"-2", "-1", "0", "+1", "+2"};
static int jam_snap(int m, uint32_t pool)       /* the note, or the scale tone below it */
{
    int d;
    for (d = 0; d < 12; d++)
        if (pool >> (((m - d) % 12 + 12) % 12) & 1u)
            return m - d;
    return m;
}
static int8_t jam_tone = -1;                    /* a white key off the Jam page: the scale's tone it plays (home_down) */
static int jam_notes(int i, uint8_t *out)       /* the notes of key i: 1 (scale, harp) or 3 (chords) */
{
    const uint32_t pool = pool_abs();
    const int oct = 12 * ((int)ui.jam_oct - 2), base = 53 + i + oct;
    int m, r, n = 0, cnt = 0, t[8];
    if (ui.jam_mode == 2 || jam_tone >= 0) {     /* harp: the i-th tone of the scale up from the root, from C3 */
        const int tone = jam_tone >= 0 ? jam_tone : i;
        for (m = 48 + sound_root(); m < 128; m++)
            if (pool >> (m % 12) & 1u) {
                if (cnt == tone) {
                    r = m + oct;
                    out[0] = (uint8_t)(r < 0 ? 0 : r > 127 ? 127 : r);
                    return 1;
                }
                cnt++;
            }
        out[0] = 60;
        return 1;
    }
    r = jam_snap(base, pool);
    if (r < 0)
        r = 0;
    out[n++] = (uint8_t)(r > 127 ? 127 : r);
    if (ui.jam_mode == 6) {                      /* power: the fifth (the 4th tone above) and the octave */
        for (m = r + 1, cnt = 0; m < r + 25 && cnt < 4; m++)
            if (pool >> (m % 12) & 1u)
                t[cnt++] = m;
        if (cnt >= 4)
            out[n++] = (uint8_t)(t[3] > 127 ? 127 : t[3]);
        out[n++] = (uint8_t)(r + 12 > 127 ? 127 : r + 12);
        return n;
    }
    if (ui.jam_mode == 1 || ui.jam_mode >= 3) {  /* a triad of the scale: its third and fifth (the 2nd and 4th tones above); 7ths, sus2, sus4, add9 from the same tones */
        static const int8_t PICK[8][3] = {{0, 0, 0}, {1, 3, -1}, {0, 0, 0}, {1, 3, 5}, {0, 3, -1}, {2, 3, -1}, {0, 0, 0}, {1, 3, 7}};
        int k;
        for (m = r + 1, cnt = 0; m < r + 36 && cnt < 8; m++)
            if (pool >> (m % 12) & 1u)
                t[cnt++] = m;
        for (k = 0; k < 3; k++) {
            const int pi = PICK[ui.jam_mode & 7][k];
            if (pi >= 0 && pi < cnt && cnt >= 4 && (pi < 6 || cnt >= 8))
                out[n++] = (uint8_t)(t[pi] > 127 ? 127 : t[pi]);
        }
    }
    return n;
}
