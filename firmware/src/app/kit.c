/* SPDX-License-Identifier: GPL-3.0-only */
/* The kit's view: the sequencer's patterns and steps. Part of the unity build: ui.c includes it. */
/* ------------------------------------------------------------ the kit --- */
static int seq_pat(void) { return proj.par[P_PATTERN]; }   /* the pattern the sequencer edits: the one chosen */
static void seq_trick(int k, int32_t e)         /* SEL + K1: the lane as a Euclidean pattern of n hits in 16; K2: turned round; K3: how likely a hit is to sound */
{
    char t[20];
    const int l = ui.lane;
    int n = ui.eu_n[l], r = ui.eu_r[l];
    if (k == 3) {                               /* K4: the lane's length, 1 .. 16 steps: shorter than the bar, it runs against it */
        const int p = P_LLEN + l;
        knob_set(p, proj.par[p] + (int)e);
        itoa_u((uint32_t)proj.par[p], t);
        {
            int j = 0;
            while (t[j])
                j++;
            t[j++] = ' ', t[j++] = 'S', t[j++] = 'T', t[j++] = 'E', t[j++] = 'P', t[j++] = 'S', t[j] = 0;
        }
        say("LANE LENGTH", t);
        return;
    }
    if (k == 2) {
        const int p = P_PROB + l;
        knob_set(p, proj.par[p] + 5 * (int)e);
        itoa_u((uint32_t)proj.par[p], t);
        t[3] = 0;
        {
            int j = 0;
            while (t[j])
                j++;
            t[j++] = '%';
            t[j] = 0;
        }
        say("PROBABILITY", t);
        return;
    }
    if (k == 0)
        n = n + (int)e < 0 ? 0 : n + (int)e > 16 ? 16 : n + (int)e;
    else
        r = (r + (int)e + 16) & 15;
    ui.eu_n[l] = (uint8_t)n;
    ui.eu_r[l] = (uint8_t)r;
    en_pats[seq_pat()][l] = (uint16_t)en_euclid(n, 16, r);
    roll_keep(seq_pat());
    {
        int j = 0;
        const char *s = "EUCLID ";
        while (*s)
            t[j++] = *s++;
        itoa_u((uint32_t)n, t + j);
        while (t[j])
            j++;
        t[j++] = '/';
        t[j++] = '1';
        t[j++] = '6';
        t[j] = 0;
    }
    {
        char u[12] = "ROT ";
        itoa_u((uint32_t)r, u + 4);
        say(t, u);
    }
}

static void step_toggle(int s)                  /* a hit on or off: the lane's step s (its white key) */
{
    volatile uint16_t *p = &en_pats[seq_pat()][ui.lane];
    roll_keep(seq_pat());
    *p = (uint16_t)(*p ^ (1u << s));
}

