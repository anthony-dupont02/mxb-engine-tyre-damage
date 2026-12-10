#include "stp.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int verifier_reglage(void)
{
    unsigned char fichier[STP_SIZE] = {0xc8, 0x53, 0x93, 0x45, 0x16, 0x01};
    const char id[] = "MX1OEM_2023_Suzuki_RM-Z450";
    memcpy(fichier + 6, id, sizeof id);
    const StpMap *m = stp_map_for(fichier, sizeof fichier);
    if (!m || !stp_valid(fichier, sizeof fichier) || stp_valid(fichier, sizeof fichier - 1))
        return 0;

    if (!stp_set(m, fichier, SL_F_SHOCK_HSC, 5) ||
        !stp_set(m, fichier, SL_F_SHOCK_SPRING, 51) ||
        !stp_set(m, fichier, SL_F_FORK_SPRING, 5.3f) ||
        stp_set(m, fichier, SL_F_SHOCK_SPRING, 200))
        return 0;

    float valeurs[SL_F_N] = {0};
    int connues[SL_F_N] = {0};
    stp_decode(m, fichier, valeurs, connues);
    return connues[SL_F_SHOCK_HSC] && valeurs[SL_F_SHOCK_HSC] == 5 &&
           connues[SL_F_SHOCK_SPRING] && valeurs[SL_F_SHOCK_SPRING] == 51 &&
           connues[SL_F_FORK_SPRING] && fabsf(valeurs[SL_F_FORK_SPRING] - 5.3f) < 0.001f &&
           memcmp(fichier + m->off[SL_F_FORK_SPRING], fichier + m->off2[SL_F_FORK_SPRING], 4) == 0;
}

int main(void)
{
    if (!verifier_reglage()) {
        puts("SetupPilot STP: echec");
        return 1;
    }
    puts("SetupPilot STP: lecture, ecriture et limites validees en memoire");
    return 0;
}
