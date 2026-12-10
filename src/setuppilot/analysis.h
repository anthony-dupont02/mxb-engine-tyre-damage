/* SetupPilot MX - analyse des suspensions MX Bikes
 * Partie portable (sans Windows) : stockage des échantillons + analyse + recommandations.
 */
#ifndef SL_ANALYSIS_H
#define SL_ANALYSIS_H

#include <stddef.h>

/* langue des textes : 0 = français, 1 = anglais */
extern int sl_lang;
/* 3.7 : sl_lang = 0 fr, 1 en, 2 es, 3 it, 4 de, 5 pt (même ordre que le plugin) */
const char *sl_tr(const char *fr, const char *en);
#define TR(fr, en) sl_tr((fr), (en))

#define SL_MAX_RECO 12
#define SL_RECO_LEN 200

/* lignes de l'écran Garage > Suspensions */
enum { SL_F_FORK_SPRING, SL_F_FORK_COMP, SL_F_FORK_REB, SL_F_FORK_PRE, SL_F_FORK_OIL,
       SL_F_SHOCK_SPRING, SL_F_SHOCK_LSC, SL_F_SHOCK_HSC, SL_F_SHOCK_REB, SL_F_SHOCK_PRE,
       /* onglet Autres */
       SL_F_OFFSET, SL_F_FORK_HEIGHT, SL_F_SWINGARM, SL_F_ROD, SL_F_MAPPING,
       /* onglet Transmission */
       SL_F_GEARING, SL_F_N };
#define SL_FIELD_LEN 96

typedef struct {
    float t;            /* temps sur piste (s) */
    float L[2];         /* longueur amortisseur (m) 0=AV 1=AR */
    float speed;        /* m/s */
    float thr;          /* gaz 0..1 */
    float fbrk;         /* frein AV 0..1 */
    float steer;        /* degrés */
    float wheel[2];     /* vitesse roues m/s */
    float yawVel;       /* °/s */
    short rpm;
    signed char gear;
    unsigned char contact[2];
    unsigned char crashed;
} SLSample;

typedef struct {
    /* cibles (config) */
    float sagTarget[2];     /* sag statique pilote dessus, fraction de course */
    float sagTol;
    float bottomThr;        /* seuil de talonnage, fraction de course */
    float usageMin;         /* course p99 minimale attendue */
} SLConfig;

typedef struct {
    int   calibrated[2];    /* détente totale vue en l'air */
    float Lext[2];
    float travel[2];

    float rideTime;         /* s, temps en roulant */
    float staticTime;       /* s, temps arrêté sur les roues */

    float sagStatic[2];     /* -1 si pas mesuré */
    float sagDyn[2];        /* médiane en roulant */
    float p95[2], p99[2], maxUse[2];
    int   bottoms[2];
    int   landings;
    float landPeak[2];      /* moyenne enfoncement max à la réception */
    float osc[2];           /* oscillations moyennes après réception */
    float recovery[2];      /* temps moyen pour revenir à l'assiette (s) */
    float roughTime;        /* s passés dans les bosses/trous */
    float packing[2];       /* enfoncement médian dans les bosses - assiette */
    float brakeDive;        /* p90 AV au freinage */
    float accelSquat;       /* p90 AR à l'accélération */

    char  field[SL_F_N][SL_FIELD_LEN]; /* changement à faire ("" = ne pas toucher) */
    int   fieldPrio[SL_F_N];
    int   next;             /* ligne à changer au prochain test, -1 = aucune */
    float delta[SL_F_N];    /* changement chiffré (unités du Garage ; tours en 1/4) */
    int   kind[SL_F_N];     /* 0 = ne pas toucher, 1 = chiffré, 2 = à régler à l'oeil (texte) */
    char  why[SL_F_N][40];  /* raison courte : "plus dur", "freine le retour"... */

    /* moteur / géométrie */
    float shakeTime;        /* s de guidonnage à haute vitesse */
    float fastTime;         /* s au-dessus de 15 m/s */
    int   wheelies;         /* wheelings involontaires à l'accélération */
    float spinPct;          /* % du temps gaz ouverts avec patinage */
    float limiterPct;       /* % du temps au rupteur (roue au sol) */
    float bogPct;           /* % du temps plein gaz à bas régime */
    float cornerSpeed;      /* km/h moyenne en virage */
    int   crashes;
    float gearPct[7];       /* temps par rapport (1..6) */

    float score;            /* 0..100 */
    int   nReco;
    int   recoSeverity[SL_MAX_RECO]; /* 3 = important, 2 = moyen, 1 = info */
    char  reco[SL_MAX_RECO][SL_RECO_LEN];       /* UTF-8, pour le rapport */
    char  recoShort[SL_MAX_RECO][SL_RECO_LEN];  /* CP1252 court, pour l'écran */
} SLResult;

typedef struct {
    SLSample *s;
    size_t n, cap;
    float travel[2];
    float Lext[2];          /* estimation en direct */
    int   cal[2];
    int   maxRPM, limiter;
} SLBuffer;

void sl_default_config(SLConfig *c);
void sl_buffer_init(SLBuffer *b, float travelF, float travelR);
void sl_buffer_free(SLBuffer *b);
int  sl_buffer_push(SLBuffer *b, const SLSample *s);
void sl_buffer_clear(SLBuffer *b);
/* enfoncement en direct (fraction de course) */
float sl_live_comp(const SLBuffer *b, int w, float L);

const char *sl_field_label(int f);
/* ajoute un conseil (trié par gravité) ; recalcule la ligne à changer en premier */
void sl_add_reco(SLResult *r, int sev, const char *lng, const char *shrt);
void sl_pick_next(SLResult *r);
void sl_analyze(const SLBuffer *b, const SLConfig *cfg, SLResult *r);

#endif
