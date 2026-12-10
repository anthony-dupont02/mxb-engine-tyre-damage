/* Lecture / écriture des fichiers de réglage MX Bikes (.stp / .stt).
 * Le fichier fait 240 octets : en-tête (nom de la moto à l'octet 6), puis des entiers
 * 32 bits = la position (cran) de chaque réglage. valeur affichée = a + s × cran.
 * Les tables sont décodées moto par moto (calibration : réglage « calib » au minimum). */
#ifndef SL_STP_H
#define SL_STP_H

#include "analysis.h"

#define STP_SIZE 240

typedef struct {
    const char *bikeId;            /* nom écrit dans l'en-tête, ex. MX1OEM_2023_Suzuki_RM-Z450 */
    int   off[SL_F_N];             /* octet du cran, 0 = ligne non décodée */
    int   off2[SL_F_N];            /* copie à garder identique (ex. 2e jambe de fourche), 0 = aucune */
    float a[SL_F_N], s[SL_F_N];    /* valeur = a + s × cran */
    int   cmax[SL_F_N];            /* cran maxi accepté */
} StpMap;

/* table de la moto du fichier, ou NULL si cette moto n'est pas encore décodée */
const StpMap *stp_map_for(const unsigned char *buf, int len);
const StpMap *stp_map_by_id(const char *bikeId);
/* lit les valeurs (unités de la fiche : N/mm, clics, quarts de tour, mm, dents) */
int  stp_decode(const StpMap *m, const unsigned char *buf, float *vals, int *known);
/* écrit une valeur ; renvoie 1 si c'est fait, 0 si la ligne n'est pas décodée ou hors limites */
int  stp_set(const StpMap *m, unsigned char *buf, int field, float value);

/* cran brut d'une ligne (-1 si la ligne n'est pas dans le fichier) */
int  stp_index(const StpMap *m, const unsigned char *buf, int field);
/* mode universel : table pour toutes les motos pas encore calibrées */
const StpMap *stp_generic(void);
int  stp_is_generic(const StpMap *m);
/* 1 si c'est bien un fichier de réglage MX Bikes */
int  stp_valid(const unsigned char *buf, int len);
/* applique un écart en crans (maxSteps = crans maxi, 0 = sans limite) ; renvoie le nombre de crans (0 = rien changé) */
int  stp_shift(const StpMap *m, unsigned char *buf, int field, float delta, int maxSteps);

#endif
