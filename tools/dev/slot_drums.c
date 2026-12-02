/* Print a style's ten slots' core drums (pattern 0), one lane a line, as x. strings with the hit count: what each piece's
 * index gives it (amb.c en_piece_pats_g): the drum part a piece starts from. `just slot-drums STYLE`. */
#include <stdio.h>
#include <stdlib.h>
#include "amb.h"

void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }

int main(int argc, char **argv)
{
    const int g = argc > 1 ? atoi(argv[1]) : 0;
    uint16_t pats[EN_NPAT][EN_NLANE];
    for (int i = 0; i < EN_NPIECES; i++) {
        int hits = 0;
        en_piece_pats_g(g, i, pats);
        printf("slot %d\n", i + 1);
        for (int l = 0; l < EN_NLANE; l++) {
            char s[17];
            for (int st = 0; st < 16; st++) {
                const int on = pats[0][l] >> st & 1;
                s[st] = on ? 'x' : '.';
                hits += on;
            }
            s[16] = 0;
            printf("  %-8s %s\n", EN_LANE_NAME[l], s);
        }
        printf("  hits %d\n", hits);
    }
    return 0;
}
