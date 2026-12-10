/* Lecture / écriture des fichiers de réglage MX Bikes - voir stp.h */
#include "stp.h"
#include <string.h>
#include <math.h>

/* Suzuki RM-Z450 2023 (MX1 OEM) : décodé avec default, calib, 450, 450.stt et repere (30/11/2026) */
static const StpMap MAP_RMZ450 = {
    "MX1OEM_2023_Suzuki_RM-Z450",
    /*            ressAV comp reb  pre  diam ressAR BV  HV   rebAR preAR decal haut bras tige map coum */
    /* off  */ {  60,    68,  72,  76,  84,  88,    92, 96,  100,  104,  48,   80,  56,  112, 0,  144 },
    /* off2 */ {  64,    0,   0,   0,   0,   0,     0,  0,   0,    0,    0,    0,   0,   0,   0,  0   },
    /* a    */ {  4.0f,  23,  20,  0,   80,  30,    20, 8,   20,   0,    20,   20,  0,   131, 0,  46  },
    /* s    */ {  0.1f,  -1,  -1,  1,   5,   1,     -1, -1,  -1,   1,    1,    -1,  1,   2,   0,  1   },
    /* cmax */ {  50,    23,  20,  20,  24,  60,    20, 8,   20,   30,   20,   20,  12,  30,  0,  14  },
};

static const StpMap *MAPS[] = { &MAP_RMZ450 };

/* Mode universel (motos pas encore calibrées) : même disposition du fichier sur toutes les motos
   (vérifié RM-Z450 + KTM 450 SX-F). On ne connaît pas les valeurs affichées, seulement les crans :
   sens et pas repris de la RM-Z450, limites larges. */
static const StpMap MAP_GENERIC = {
    "*",
    {  60,  68,  72,  76,  84,  88,  92,  96,  100, 104, 48,  80,  56,  112, 0,  144 },
    {  64,  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  0   },
    {  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,  0   },
    {  0.1f,-1,  -1,  1,   5,   1,   -1,  -1,  -1,  1,   1,   -1,  1,   2,   0,  1   },
    {  99,  60,  60,  60,  60,  99,  60,  60,  60,  60,  40,  40,  20,  60,  0,  40  },
};
static const unsigned char MAGIC[6] = { 0xc8, 0x53, 0x93, 0x45, 0x16, 0x01 };

const StpMap *stp_generic(void) { return &MAP_GENERIC; }
int stp_is_generic(const StpMap *m) { return m == &MAP_GENERIC; }
int stp_valid(const unsigned char *buf, int len) { return buf && len == STP_SIZE && memcmp(buf, MAGIC, 6) == 0 && buf[6]; }

const StpMap *stp_map_by_id(const char *bikeId) {
    size_t i;
    for (i = 0; i < sizeof MAPS / sizeof MAPS[0]; i++)
        if (bikeId && strcmp(bikeId, MAPS[i]->bikeId) == 0) return MAPS[i];
    return NULL;
}

const StpMap *stp_map_for(const unsigned char *buf, int len) {
    char id[33];
    if (!buf || len != STP_SIZE) return NULL;
    memcpy(id, buf + 6, 32); id[32] = 0;
    return stp_map_by_id(id);
}

static int rd(const unsigned char *b, int o) { return (int)(b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | ((unsigned)b[o + 3] << 24)); }
static void wr(unsigned char *b, int o, int v) { b[o] = (unsigned char)v; b[o + 1] = (unsigned char)(v >> 8); b[o + 2] = (unsigned char)(v >> 16); b[o + 3] = (unsigned char)(v >> 24); }

int stp_decode(const StpMap *m, const unsigned char *buf, float *vals, int *known) {
    int k, n = 0;
    for (k = 0; k < SL_F_N; k++) {
        if (!m->off[k] || m->s[k] == 0) continue;
        vals[k] = m->a[k] + m->s[k] * (float)rd(buf, m->off[k]);
        if (m->s[k] != 1 && m->s[k] != -1) vals[k] = roundf(vals[k] * 100.0f) / 100.0f;
        known[k] = 1; n++;
    }
    return n;
}

int stp_set(const StpMap *m, unsigned char *buf, int field, float value) {
    int c;
    if (field < 0 || field >= SL_F_N || !m->off[field] || m->s[field] == 0) return 0;
    c = (int)lroundf((value - m->a[field]) / m->s[field]);
    if (c < 0 || c > m->cmax[field]) return 0;
    wr(buf, m->off[field], c);
    if (m->off2[field]) wr(buf, m->off2[field], c);
    return 1;
}

/* change d'un écart (unités de la fiche) en crans ; garde au moins 1 cran dans le bon sens */
int stp_shift(const StpMap *m, unsigned char *buf, int field, float delta, int maxSteps) {
    int c, d;
    float q;
    if (field < 0 || field >= SL_F_N || !m->off[field] || m->s[field] == 0 || delta == 0) return 0;
    q = delta / m->s[field];
    d = (int)lroundf(q);
    if (d == 0) d = q > 0 ? 1 : -1;
    if (maxSteps > 0) { if (d > maxSteps) d = maxSteps; if (d < -maxSteps) d = -maxSteps; }
    c = rd(buf, m->off[field]) + d;
    if (c < 0) c = 0;
    if (c > m->cmax[field]) c = m->cmax[field];
    if (c == rd(buf, m->off[field])) return 0;
    d = c - rd(buf, m->off[field]);
    wr(buf, m->off[field], c);
    if (m->off2[field]) wr(buf, m->off2[field], c);
    return d * (m->s[field] < 0 ? -1 : 1);       /* crans dans le sens de la valeur affichée */
}

int stp_index(const StpMap *m, const unsigned char *buf, int field) {
    if (!m || field < 0 || field >= SL_F_N || !m->off[field]) return -1;
    return rd(buf, m->off[field]);
}
