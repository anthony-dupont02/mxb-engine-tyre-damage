/* SetupPilot MX (ex MX Setup Lab) - plugin MX Bikes (Windows, .dlo)
 * Enregistre la télémétrie des suspensions, affiche un panneau en jeu,
 * écrit un rapport + historique pour comparer les réglages.
 * Auteur : cross6200
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include "analysis.h"
#include "stp.h"
static const char *const SL_CODES_LANGUE[6] = { "fr", "en", "es", "it", "de", "pt" };
static const char *const SL_NOMS_LANGUE[6] = { "Francais", "English", "Espanol", "Italiano", "Deutsch", "Portugues" };

/* Compilé à l'intérieur de MXB Garage (LAB_EMBEDDED) : les fonctions du jeu
   sont renommées Lab_* et appelées par casse.cpp, qui garde les vraies. */
#ifdef LAB_EMBEDDED
#define EXPORT
#define Startup      Lab_Startup
#define Shutdown     Lab_Shutdown
#define EventInit    Lab_EventInit
#define EventDeinit  Lab_EventDeinit
#define RunInit      Lab_RunInit
#define RunDeinit    Lab_RunDeinit
#define RunStart     Lab_RunStart
#define RunStop      Lab_RunStop
#define RunLap       Lab_RunLap
#define RunSplit     Lab_RunSplit
#define RunTelemetry Lab_RunTelemetry
#define DrawInit     Lab_DrawInit
#define Draw         Lab_Draw
#define LAB_FONT     2                    /* RobotoMono-Regular dans mxb_engine_damage_data */
#define LAB_DIR      "suspension_lab\\"         /* même dossier que SetupPilot seul : rapports et réglages repris */
#define LAB_MENU_RETOUR 0                       /* Échap sur la fiche : pas d'ancien menu F2 */
#else
#define EXPORT __declspec(dllexport)
#define LAB_FONT     1
#define LAB_DIR      "suspension_lab\\"
#define LAB_MENU_RETOUR 1
#endif

/* ---- structures de l'API PiBoSo (MX Bikes, interface 9 / data 8) ---- */
typedef struct {
    char m_szRiderName[100]; char m_szBikeID[100]; char m_szBikeName[100];
    int m_iNumberOfGears; int m_iMaxRPM; int m_iLimiter; int m_iShiftRPM;
    float m_fEngineOptTemperature; float m_afEngineTemperatureAlarm[2];
    float m_fMaxFuel; float m_afSuspMaxTravel[2]; float m_fSteerLock;
    char m_szCategory[100]; char m_szTrackID[100]; char m_szTrackName[100];
    float m_fTrackLength; int m_iType; char m_szServerName[64]; int m_iServerType; char m_szGUID[100];
} SPluginsBikeEvent_t;

typedef struct {
    int m_iSession; int m_iConditions; float m_fAirTemperature; char m_szSetupFileName[100];
} SPluginsBikeSession_t;

typedef struct {
    int m_iRPM; float m_fEngineTemperature; float m_fWaterTemperature; int m_iGear; float m_fFuel;
    float m_fSpeedometer; float m_fPosX, m_fPosY, m_fPosZ; float m_fVelocityX, m_fVelocityY, m_fVelocityZ;
    float m_fAccelerationX, m_fAccelerationY, m_fAccelerationZ; float m_aafRot[3][3];
    float m_fYaw, m_fPitch, m_fRoll; float m_fYawVelocity, m_fPitchVelocity, m_fRollVelocity;
    float m_afSuspLength[2]; float m_afSuspVelocity[2]; int m_iCrashed; float m_fSteer;
    float m_fThrottle; float m_fFrontBrake; float m_fRearBrake; float m_fClutch;
    float m_afWheelSpeed[2]; int m_aiWheelMaterial[2]; float m_afBrakePressure[2]; float m_fSteerTorque;
} SPluginsBikeData_t;

typedef struct { int m_iLapNum; int m_iInvalid; int m_iLapTime; int m_iBest; } SPluginsBikeLap_t;

typedef struct { float m_aafPos[4][2]; int m_iSprite; unsigned long m_ulColor; } SPluginQuad_t;
typedef struct { char m_szString[100]; float m_afPos[2]; int m_iFont; float m_fSize; int m_iJustify; unsigned long m_ulColor; } SPluginString_t;

/* nom de la touche du menu affiché dans le panneau (intégré : celle du menu commun) */
#ifdef LAB_EMBEDDED
char Lab_NomToucheMenu[48] = "Ctrl+F8";
char Lab_NomToucheFiche[48] = "5";   /* 3.8 : nom de la touche de la fiche, donné par le plugin */
#define LAB_NOM_TOUCHE Lab_NomToucheMenu
#else
#define LAB_NOM_TOUCHE key_name(g_hotFiche)
#endif

/* ---- état ---- */
static char g_dir[MAX_PATH];          /* ...\suspension_lab\ */
static SLConfig g_cfg;
static SLBuffer g_buf;
static SLResult g_res;
static SPluginsBikeEvent_t g_event;
static char g_setup[100] = "inconnu";
static char g_root[MAX_PATH];        /* dossier de sauvegarde du jeu (Documents\\PiBoSo\\MX Bikes\\) */
static int  g_autoStp = 0;           /* 1 = crée un réglage _auto après chaque test (3.0 : désactivé par défaut) */
static int  g_autoPiste = 0;         /* 3.1 : 1 = les réglages _auto vont dans le dossier de la piste (visibles sur elle seule) */
static int g_onTrack = 0, g_haveEvent = 0;
#ifdef LAB_EMBEDDED
/* Bêta 3.3 : copie récursive (fichiers et sous-dossiers), sans rien écraser ni supprimer */
static void copier_dossier(const char *src, const char *dst, int profondeur) {
    char motif[MAX_PATH], a[MAX_PATH], b[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    if (profondeur > 4) return;
    CreateDirectoryA(dst, NULL);
    snprintf(motif, sizeof motif, "%s\\*", src);
    h = FindFirstFileA(motif, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        snprintf(a, sizeof a, "%s\\%s", src, fd.cFileName);
        snprintf(b, sizeof b, "%s\\%s", dst, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;   /* pas de lien */
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copier_dossier(a, b, profondeur + 1);
        else CopyFileA(a, b, TRUE);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
#endif
static int g_laps = 0, g_bestLap = 0, g_testNum = 0;
static float g_minGaz = 1.0f, g_minFrein = 1.0f, g_tempsCommandesReduites = 0.0f;
static float g_tempsIncidents = 0.0f;   /* Bêta 3.1 : raté, casse moteur, crevaison, chaîne (pas l'usure) */
/* Bêta 3.3 : état mécanique qui fausse les mesures de suspension (1 joints fuient, 2 jante AV voilée,
   4 jante AR voilée, 8 amortisseur chaud, 16 roulement avec du jeu) : actuel et pendant l'essai */
static int g_etatMeca = 0, g_etatMecaEssai = 0;
void Lab_EtatMeca(int flags) {
    g_etatMeca = flags;
    if (g_onTrack) g_etatMecaEssai |= flags;
}
static void texte_meca(int f, char *o, size_t n) {
    o[0] = 0;
    if (f & 1) strncat(o, TR("joints de fourche qui fuient, ", "leaking fork seals, "), n - strlen(o) - 1);
    if (f & 2) strncat(o, TR("jante avant voilée, ", "bent front rim, "), n - strlen(o) - 1);
    if (f & 4) strncat(o, TR("jante arrière voilée, ", "bent rear rim, "), n - strlen(o) - 1);
    if (f & 8) strncat(o, TR("amortisseur très chaud, ", "very hot shock, "), n - strlen(o) - 1);
    if (f & 16) strncat(o, TR("roulement avec du jeu, ", "wheel bearing play, "), n - strlen(o) - 1);
    if (f & 32) strncat(o, TR("gaz ou frein bridés, ", "throttle or brake limited, "), n - strlen(o) - 1);   /* 3.8 */
    { size_t l = strlen(o); if (l >= 2) o[l - 2] = 0; }
}
static int g_filtrerCommande = 1;
static float g_gazEchantillon = -1.0f, g_freinEchantillon = -1.0f;

void Lab_ContexteCommandes(float gaz, float frein) {
    g_gazEchantillon = gaz;
    g_freinEchantillon = frein;
}

/* Bêta 3.1 : seuls les incidents excluent un essai de l'auto-réglage. L'usure (plaquettes,
   pneus, embrayage, filtre) reste la même pendant tout l'essai : elle n'en exclut plus aucun. */
void Lab_Incident(float dt) {
    if (g_onTrack && dt > 0.0f) g_tempsIncidents += dt;
}

void Lab_Commandes(float gaz, float frein, float dt) {
    if (!g_onTrack) return;
    if (gaz < g_minGaz) g_minGaz = gaz;
    if (frein < g_minFrein) g_minFrein = frein;
    if (gaz < 0.8f || frein < 0.8f) g_tempsCommandesReduites += dt;
}
static int g_writeRaw = 1, g_overlay = 1, g_hotToggle = 0, g_hotTest = 0;
static int g_reqNewTest = 0, g_hotFiche = VK_F2, g_page = 0;   /* g_page : 1 valeurs exactes, 3 fiche */
static const char *key_name(int vk);
static const char *grp_name(int k);
static int g_hotVoirFiche = 0x35;     /* 3.7.1 : touche 5 (et 5 du pavé) = afficher / cacher la fiche de réglage */
static int g_hotAuto = 0;              /* raccourcis directs facultatifs (0 = aucun : tout passe par le menu) */
static int g_menu = 0, g_menuSel = 0, g_capture = 0, g_ficheAfter = 1;   /* menu F2 */
static unsigned char g_kCur[256], g_kPrev[256];
static DWORD g_toastUntil = 0;
static char g_toast[100] = "";
static SLResult g_fiche;            /* fiche du dernier test terminé */
static int g_haveFiche = 0, g_ficheTest = 0;
static int g_rappelFiche = 0;        /* 3.1 : petit rappel de la touche en sortant du stand */
static DWORD g_ficheUntil = 0;      /* affichage auto de la fiche (GetTickCount) */
static FILE *g_raw = NULL;
static char g_runStamp[32];
static unsigned g_tick = 0;
static int g_haveFont = 0;
static int g_selLine = 0;          /* ligne choisie dans la fiche (édition des valeurs ACTUEL) */
static float g_liveC[2] = {0, 0}, g_peakC[2] = {0, 0}, g_peakT[2] = {0, 0};
static float g_lastT = 0;
/* couleurs ABGR */
#define C_BG    0xB0101010UL
#define C_BAR   0xFF303030UL
#define C_GREEN 0xFF40C040UL
#define C_ORANGE 0xFF0090FFUL
#define C_RED   0xFF2020E0UL
#define C_WHITE 0xFFFFFFFFUL
#define C_GREY  0xFFB0B0B0UL
#define C_YELLOW 0xFF00E0FFUL
/* 3.1 : couleurs de la fiche ; dans E&TD, celles du style choisi (Lab_SetTheme) */
static unsigned long T_FOND = 0xD8101010UL, T_ACCENT = C_YELLOW, T_POS = C_GREEN, T_ATT = C_ORANGE, T_NEG = C_RED, T_SEC = C_GREY;
static char g_msg[100] = "";
static float g_msgUntil = 0;

static void stamp(char *out, size_t n) {
    SYSTEMTIME st; GetLocalTime(&st);
    snprintf(out, n, "%04d%02d%02d_%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

static void sanitize(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; *src && i + 1 < n; src++) {
        char c = *src;
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c == ';') c = '_';
        dst[i++] = c;
    }
    dst[i] = 0;
    if (i > 4 && _stricmp(dst + i - 4, ".stp") == 0) dst[i - 4] = 0;
}

static float ini_float(const char *ini, const char *sec, const char *key, float def) {
    char b[64], d[64];
    snprintf(d, sizeof d, "%g", def);
    GetPrivateProfileStringA(sec, key, d, b, sizeof b, ini);
    { char *p; for (p = b; *p; p++) if (*p == ',') *p = '.'; }
    return (float)atof(b);
}

static void load_config(void) {
    char ini[MAX_PATH];
    FILE *f;
    sl_default_config(&g_cfg);
    snprintf(ini, sizeof ini, "%sconfig.ini", g_dir);
    f = fopen(ini, "r");
    if (!f) {
        f = fopen(ini, "w");
        if (f) {
            fprintf(f,
                "; SetupPilot MX - configuration\n"
                "; Valeurs en fraction de course (0.33 = 33 %%)\n"
                "[cibles]\n"
                "sag_av=0.22\n"
                "sag_ar=0.33\n"
                "tolerance_sag=0.04\n"
                "seuil_talonnage=0.95\n"
                "course_min=0.80\n\n"
                "[options]\n"
                "; 1 = enregistre la telemetrie brute (CSV) pour l'analyseur\n"
                "telemetrie_brute=1\n"
                "; panneau en jeu visible au demarrage\n"
                "panneau=1\n"
                "; touche du menu (code virtuel Windows, 113 = F2) - se change aussi dans le menu\n"
                "touches_v=3\n"
                "touche_menu=113\n"
                "; raccourcis directs facultatifs (0 = aucun) : 114 = F3, 115 = F4, 116 = F5\n"
                "touche_panneau=0\n"
                "touche_nouveau_test=0\n"
                "; 1 = cree un reglage _auto apres chaque test (F5 en jeu pour activer / desactiver)\n"
                "reglage_auto=0\n"
                "touche_reglage_auto=0\n"
                "; 1 = la fiche s'affiche 20 s apres chaque test\n"
                "fiche_apres_test=1\n"
                "; langue / language : auto, fr, en\n"
                "langue=auto\n");
            fclose(f);
        }
    } else fclose(f);
    g_cfg.sagTarget[0] = ini_float(ini, "cibles", "sag_av", g_cfg.sagTarget[0]);
    g_cfg.sagTarget[1] = ini_float(ini, "cibles", "sag_ar", g_cfg.sagTarget[1]);
    g_cfg.sagTol = ini_float(ini, "cibles", "tolerance_sag", g_cfg.sagTol);
    g_cfg.bottomThr = ini_float(ini, "cibles", "seuil_talonnage", g_cfg.bottomThr);
    g_cfg.usageMin = ini_float(ini, "cibles", "course_min", g_cfg.usageMin);
    g_writeRaw = GetPrivateProfileIntA("options", "telemetrie_brute", 1, ini);
    g_overlay = GetPrivateProfileIntA("options", "panneau", 1, ini);
    if (GetPrivateProfileIntA("options", "touches_v", 1, ini) < 3) {
        /* anciennes versions : plusieurs touches -> un seul menu (F2) */
        WritePrivateProfileStringA("options", "touche_menu", "113", ini);
        WritePrivateProfileStringA("options", "touche_panneau", "0", ini);
        WritePrivateProfileStringA("options", "touche_nouveau_test", "0", ini);
        WritePrivateProfileStringA("options", "touche_reglage_auto", "0", ini);
        WritePrivateProfileStringA("options", "touches_v", "3", ini);
    }
    g_hotToggle = GetPrivateProfileIntA("options", "touche_panneau", 0, ini);
    g_hotTest = GetPrivateProfileIntA("options", "touche_nouveau_test", 0, ini);
    g_hotFiche = GetPrivateProfileIntA("options", "touche_menu", VK_F2, ini);
    if (g_hotFiche <= 0 || g_hotFiche > 255) g_hotFiche = VK_F2;
    g_ficheAfter = GetPrivateProfileIntA("options", "fiche_apres_test", 1, ini);
    g_autoStp = GetPrivateProfileIntA("options", "reglage_auto", 0, ini);   /* 3.0 : choix déjà enregistré gardé */
    g_autoPiste = GetPrivateProfileIntA("options", "reglage_auto_piste", 0, ini);   /* 3.1 */
    g_filtrerCommande = GetPrivateProfileIntA("options", "filtrer_commandes_reduites", 1, ini) != 0;
    {   /* langue : auto (celle de Windows), fr, en, es, it, de ou pt (3.7) */
        char lg[16];
        int i;
        GetPrivateProfileStringA("options", "langue", "auto", lg, sizeof lg, ini);
        sl_lang = -1;
        for (i = 0; i < 6; i++) if (!_stricmp(lg, SL_CODES_LANGUE[i])) sl_lang = i;
        if (sl_lang < 0) {
            switch (GetUserDefaultUILanguage() & 0x3FF) {
            case 0x0C: sl_lang = 0; break; case 0x0A: sl_lang = 2; break; case 0x10: sl_lang = 3; break;
            case 0x07: sl_lang = 4; break; case 0x16: sl_lang = 5; break; default: sl_lang = 1; break;
            }
        }
    }
    g_hotAuto = GetPrivateProfileIntA("options", "touche_reglage_auto", 0, ini);
    g_hotVoirFiche = GetPrivateProfileIntA("options", "touche_fiche", 0x35, ini);   /* 0 = aucune */
    if (g_hotVoirFiche < 0 || g_hotVoirFiche > 255) g_hotVoirFiche = 0x35;
}

static void fmt_lap(char *o, size_t n, int ms) {
    if (ms <= 0) { snprintf(o, n, "-"); return; }
    snprintf(o, n, "%d:%02d.%03d", ms / 60000, (ms / 1000) % 60, ms % 1000);
}

static void pct(char *o, size_t n, float v) {
    if (v < 0) snprintf(o, n, "-"); else snprintf(o, n, "%.0f %%", v * 100);
}

/* nombre avec virgule décimale (Excel FR) */
static void fr(char *o, size_t n, float v, int dec) {
    char *p;
    if (v < -50.0f) { o[0] = 0; return; }
    snprintf(o, n, "%.*f", dec, v);
    for (p = o; *p; p++) if (*p == '.') *p = ',';
}

static void open_raw(void) {
    char path[MAX_PATH], set[100];
    if (!g_writeRaw) return;
    sanitize(set, g_setup, sizeof set);
    snprintf(path, sizeof path, "%stelemetrie\\%s_%s_test%d.csv", g_dir, g_runStamp, set, g_testNum);
    g_raw = fopen(path, "w");
    if (g_raw) {
        setvbuf(g_raw, NULL, _IOFBF, 1 << 16);
        fprintf(g_raw, "# SuspensionLab;moto=%s;piste=%s;setup=%s;course_av=%.4f;course_ar=%.4f\n",
                g_event.m_szBikeName, g_event.m_szTrackName, g_setup, g_buf.travel[0], g_buf.travel[1]);
        fprintf(g_raw, "t;long_av;long_ar;contact_av;contact_ar;chute;vitesse;gaz;frein_av;guidon;rpm;rapport;roue_av;roue_ar;lacet;pos_x;pos_z;position_piste;facteur_gaz;facteur_frein_av\n");
    }
}

static void close_raw(void) { if (g_raw) { fclose(g_raw); g_raw = NULL; } }

/* écrit le rapport + une ligne d'historique pour le test en cours */

/* ================= réglages de base (valeurs de l'écran Garage) =================
 * Le jeu ne donne pas les valeurs du réglage aux plugins : on les garde ici,
 * par nom de réglage, dans mxb_garage\reglages.ini. Valeurs de départ = celles
 * du réglage par défaut du jeu (Suzuki RM-Z450 OEM). Modifiables dans la fiche (F2) avec les flèches. */
typedef struct { const char *lab; const char *unit; float def, step, min, max; int dec; } BaseDef;
static const char *BD_EN[SL_F_N] = { "Spring", "Compression", "Rebound", "Preload", "Diameter", "Spring", "Low speed comp.", "High speed comp.", "Rebound", "Preload", "Fork offset", "Fork height", "Swingarm", "Rod length", "Mapping", "Rear sprocket" };
#define BD_LAB(k) sl_tr(BD[k].lab, BD_EN[k])
#define SL_NB_EDIT 14   /* les 14 premières lignes ont une valeur, + la couronne ; le Mapping reste en texte */
static int is_edit(int k) { return (k >= 0 && k < SL_NB_EDIT) || k == SL_F_GEARING; }
static const BaseDef BD[SL_F_N] = {
    {"Ressort",        "N/mm",  5.0f, 0.1f, 0.5f,  25.0f, 1},
    {"Compression",    "clics", 12,   1,    0,     40,   0},
    {"Rebond",         "clics", 12,   1,    0,     40,   0},
    {"Precharge",      "mm",    4,    1,    0,     30,   0},
    {"Diametre",       "mm",    100,  1,    0,     300,  0},
    {"Ressort",        "N/mm",  48.0f,0.5f, 10.0f, 150.0f,1},
    {"Comp. BV",       "clics", 14,   1,    0,     40,   0},
    {"Comp. HV",       "tours", 6,    1,    0,     16,   -1},  /* en quarts de tour : 6 = 1-1/2 */
    {"Rebond",         "clics", 14,   1,    0,     40,   0},
    {"Precharge",      "mm",    4,    1,    0,     40,   0},
    {"Decal. fourche", "mm",    22,   1,    10,    40,   0},
    {"Haut. fourche",  "mm",    5,    1,    0,     20,   0},
    {"Bras oscill.",   "",      4,    1,    0,     12,   0},
    {"Long. tige",     "mm",    135,  1,    80,    200,  0},
    {"Mapping",        "",      0,    0,    0,     0,    0},
    {"Couronne",       "dents", 50,   1,    35,    60,   0},   /* pignon 13 par défaut */
};
static float g_base[SL_F_N];
static int   g_known[SL_F_N];          /* 1 = valeur connue pour cette moto et ce réglage */
static char  g_baseName[100] = "";
static char  g_baseMsg[160] = "";      /* ce que le plugin a noté au changement de réglage */

/* Les valeurs sont rangées par moto (nom donné par le jeu) puis par nom de réglage. */
static int is_rmz450(void) { return strstr(g_event.m_szBikeName, "RM-Z450") || strstr(g_event.m_szBikeID, "RM-Z450"); }
static void bike_key(char *out, size_t n) {
    char t[100];
    sanitize(t, g_event.m_szBikeName[0] ? g_event.m_szBikeName : "moto", sizeof t);
    snprintf(out, n, "%s", t);
}
static void base_ini(char *out, size_t n) { snprintf(out, n, "%sreglages.ini", g_dir); }
static void base_section(char *out, size_t n, const char *setup) {
    char t[100], m[100];
    sanitize(t, setup, sizeof t); bike_key(m, sizeof m);
    snprintf(out, n, "%s | %s", m, t[0] ? t : "defaut");
}
static void etat_section(char *out, size_t n) { char m[100]; bike_key(m, sizeof m); snprintf(out, n, "etat | %s", m); }

static const char *unit_txt(int k) {
    if (!sl_lang) return BD[k].unit;
    if (!strcmp(BD[k].unit, "clics")) return sl_tr("clics", "clicks");
    if (!strcmp(BD[k].unit, "tours")) return sl_tr("tours", "turns");
    if (!strcmp(BD[k].unit, "dents")) return sl_tr("dents", "teeth");
    return BD[k].unit;
}
static void fmt_val(int k, float v, char *o, size_t n) {
    if (!is_edit(k)) { snprintf(o, n, "%s", TR("(voir Garage)", "(see Garage)")); return; }
    if (BD[k].dec < 0) {                  /* quarts de tour -> 1-3/4 tours */
        int q = (int)(v + 0.5f), t = q / 4, r = q % 4;
        static const char *fr[4] = {"", "1/4", "1/2", "3/4"};
        if (r == 0) snprintf(o, n, TR("%d tour%s", "%d turn%s"), t, t > 1 ? "s" : "");
        else if (t == 0) snprintf(o, n, TR("%s tour", "%s turn"), fr[r]);
        else snprintf(o, n, TR("%d-%s tours", "%d-%s turns"), t, fr[r]);
        return;
    }
    if (BD[k].dec) snprintf(o, n, "%.1f %s", v, unit_txt(k));
    else snprintf(o, n, "%.0f%s%s", v, BD[k].unit[0] ? " " : "", unit_txt(k));
}

/* changement seul, quand la valeur actuelle n'est pas connue : -2 clics, +3.0 N/mm, -1/4 tour */
static void fmt_delta(int k, float d, char *o, size_t n) {
    if (BD[k].dec < 0) { int q = (int)(d < 0 ? -d + 0.5f : d + 0.5f); snprintf(o, n, TR("%s%d/4 tour", "%s%d/4 turn"), d < 0 ? "-" : "+", q); return; }
    if (k == SL_F_GEARING) { snprintf(o, n, TR("%+.0f dent", "%+.0f tooth"), d); return; }
    if (BD[k].dec) snprintf(o, n, "%+.1f %s", d, unit_txt(k));
    else snprintf(o, n, "%+.0f%s%s", d, BD[k].unit[0] ? " " : "", unit_txt(k));
}

static float clampv(int k, float v) { return v < BD[k].min ? BD[k].min : v > BD[k].max ? BD[k].max : v; }

/* lit une section ; renvoie le nombre de valeurs trouvées */
static int load_sec(const char *ini, const char *sec, float *v, int *known) {
    char key[8], b[32];
    int k, found = 0;
    for (k = 0; k < SL_F_N; k++) {
        if (!is_edit(k)) continue;
        snprintf(key, sizeof key, "v%d", k);
        GetPrivateProfileStringA(sec, key, "", b, sizeof b, ini);
        if (b[0]) { v[k] = (float)atof(b); known[k] = 1; found++; }
    }
    return found;
}

static int base_load(const char *setup, float *v, int *known) {
    char ini[MAX_PATH], sec[200], t[100];
    int k;
    for (k = 0; k < SL_F_N; k++) { v[k] = BD[k].def; known[k] = 0; }
    base_ini(ini, sizeof ini); base_section(sec, sizeof sec, setup);
    if (load_sec(ini, sec, v, known)) return 1;
    /* anciennes versions : sections sans nom de moto, toutes faites sur la RM-Z450 */
    if (is_rmz450()) { sanitize(t, setup, sizeof t); if (load_sec(ini, t[0] ? t : "defaut", v, known)) return 1; }
    for (k = 0; k < SL_F_N; k++) known[k] = 0;
    return 0;
}

static void base_save(void) {
    char ini[MAX_PATH], sec[200], key[8], b[32];
    int k;
    base_ini(ini, sizeof ini); base_section(sec, sizeof sec, g_baseName);
    for (k = 0; k < SL_F_N; k++) {
        if (!is_edit(k)) continue;
        snprintf(key, sizeof key, "v%d", k);
        if (g_known[k]) { snprintf(b, sizeof b, "%g", g_base[k]); WritePrivateProfileStringA(sec, key, b, ini); }
        else WritePrivateProfileStringA(sec, key, NULL, ini);
    }
}

/* À la sortie du stand : retrouve les valeurs du réglage choisi dans le Garage, pour cette moto.
   Nouveau nom de réglage = on suppose que le conseil du test précédent a été appliqué. */
static void base_on_run(const char *setup) {
    char ini[MAX_PATH], es[120], prev[100], prevNext[100], b[32];
    int k, any = 0;
    base_ini(ini, sizeof ini); etat_section(es, sizeof es);
    snprintf(g_baseName, sizeof g_baseName, "%s", setup);
    g_baseMsg[0] = 0;
    if (base_load(setup, g_base, g_known)) return;                     /* réglage déjà connu */
    GetPrivateProfileStringA(es, "dernier_reglage", "", prev, sizeof prev, ini);
    if (prev[0] && base_load(prev, g_base, g_known)) {                 /* part du réglage précédent */
        GetPrivateProfileStringA(es, "conseil_reglage", "", prevNext, sizeof prevNext, ini);
        k = GetPrivateProfileIntA(es, "conseil_ligne", -1, ini);
        GetPrivateProfileStringA(es, "conseil_delta", "0", b, sizeof b, ini);
        if (is_edit(k) && g_known[k] && strcmp(prevNext, prev) == 0) {
            char a1[32], a2[32];
            float nv = clampv(k, g_base[k] + (float)atof(b));
            fmt_val(k, g_base[k], a1, sizeof a1); fmt_val(k, nv, a2, sizeof a2);
            snprintf(g_baseMsg, sizeof g_baseMsg, TR("Nouveau reglage : je note %s %s %s -> %s", "New setup: noted %s %s %s -> %s"),
                     grp_name(k), BD_LAB(k), a1, a2);
            g_base[k] = nv;
        } else snprintf(g_baseMsg, sizeof g_baseMsg, TR("Nouveau reglage : valeurs reprises de %s", "New setup: values taken from %s"), prev);
    } else if (is_rmz450()) {                                           /* réglage par défaut connu */
        for (k = 0; k < SL_F_N; k++) { g_base[k] = BD[k].def; g_known[k] = is_edit(k); }
#ifdef LAB_EMBEDDED
        snprintf(g_baseMsg, sizeof g_baseMsg, TR("Valeurs du reglage par defaut du jeu. Autre reglage ? Menu > Suspensions > Valeurs exactes", "Game default setup values. Other setup? Menu > Suspension > Exact values"));
#else
        snprintf(g_baseMsg, sizeof g_baseMsg, TR("Valeurs du reglage par defaut du jeu. Autre reglage ? F2 + fleches pour corriger", "Game default setup values. Other setup? F2 + arrows to fix"));
#endif
    } else {                                                            /* moto inconnue */
        for (k = 0; k < SL_F_N; k++) { g_base[k] = BD[k].def; g_known[k] = 0; }
        snprintf(g_baseMsg, sizeof g_baseMsg, TR("Mode automatique : changements en clics/crans, reglage _auto cree apres le test", "Automatic mode: changes in clicks/steps, _auto setup created after the test"));
    }
    for (k = 0; k < SL_F_N; k++) any |= g_known[k];
    if (any) base_save();
}

/* ---- fiche : ligne « actuel -> nouveau » ---- */
static void fiche_line(const SLResult *r, int k, char *actuel, size_t na, char *nouveau, size_t nn) {
    if (is_edit(k) && !g_known[k]) snprintf(actuel, na, "?");
    else fmt_val(k, g_base[k], actuel, na);
    if (r->kind[k] == 1 && is_edit(k)) {
        char v[32];
        if (g_known[k]) fmt_val(k, clampv(k, g_base[k] + r->delta[k]), v, sizeof v);
        else if (BD[k].dec == 1 || !strcmp(BD[k].unit, "mm")) {   /* ressorts, mm : en crans comme le réglage _auto */
            float st = stp_generic()->s[k];
            int n = st != 0 ? (int)lroundf(r->delta[k] / st) * (st < 0 ? -1 : 1) : 0;
            if (n == 0) n = r->delta[k] > 0 ? 1 : -1;
            if ((k == SL_F_FORK_SPRING || k == SL_F_SHOCK_SPRING) && (n > 3 || n < -3)) n = n > 0 ? 3 : -3;
            snprintf(v, sizeof v, TR("%+d cran%s", "%+d step%s"), n, (n > 1 || n < -1) ? "s" : "");
        }
        else fmt_delta(k, r->delta[k], v, sizeof v);
        snprintf(nouveau, nn, "%s  (%s)", v, r->why[k]);
    } else if (r->kind[k] == 2) snprintf(nouveau, nn, TR("a regler : %s", "to adjust: %s"), r->why[k]);
    else snprintf(nouveau, nn, "=");
}


/* ================= fichiers de réglage du Garage (.stt / .stp) =================
 * profiles\<profil>\setups\common\<moto>\<nom>.stp  (« * » devant le nom = toutes pistes)
 * profiles\<profil>\setups\<piste>\<moto>\<nom>.stp (sinon)
 * Le .stt est l'état laissé dans le Garage en sortant en piste ; le .stp, la version sauvegardée. */
static unsigned char g_stpBuf[STP_SIZE];
static const StpMap *g_stpMap = NULL;
static char g_stpDir[MAX_PATH] = "";       /* dossier du réglage en cours */
static char g_stpBase[100] = "";           /* nom sans « * » ni « _autoN » */
static char g_autoMsg[160] = "";           /* réglage _auto créé après le dernier test */
static char g_autoName[120] = "", g_autoBike[100] = "";   /* nom du dernier _auto et sa moto */
static char g_cmpMsg[200] = "";            /* verdict de l'auto-réglage (comparaison A/B) */
static unsigned long g_cmpCol = 0;
/* ressenti pilote du test en cours : 0 = pas répondu ; AV/AR : 1 dur, 2 bien, 3 mou ; moto : 1 stable, 2 guidonne, 3 tourne mal */
static int g_feel[3] = {0, 0, 0}, g_feelUsed[3] = {0, 0, 0};
/* profil de piste (gardé par piste) : 0 standard, 1 sable, 2 ornières, 3 supercross, 4 dur */
static int g_profile = 0;

static void setup_name(const char *raw, char *name, size_t n, int *common) {
    while (*raw == ':' || *raw == '\\' || *raw == '/') raw++;
    *common = (*raw == '*');
    if (*common) raw++;
    snprintf(name, n, "%s", raw);
    { size_t l = strlen(name); if (l > 4 && _stricmp(name + l - 4, ".stp") == 0) name[l - 4] = 0; }
}

static int read_file240(const char *path, unsigned char *buf) {
    FILE *f = fopen(path, "rb");
    int n;
    if (!f) return 0;
    n = (int)fread(buf, 1, STP_SIZE + 1, f);
    fclose(f);
    return n == STP_SIZE;
}

/* ressemblance entre le nom de la moto en jeu et le nom du dossier (mots de 3 lettres ou plus) */
static int name_score(const char *folder) {
    char nm[100], f[100], *t, *ctx = NULL;
    int sc = 0, i;
    snprintf(nm, sizeof nm, "%s", g_event.m_szBikeName);
    snprintf(f, sizeof f, "%s", folder);
    for (i = 0; f[i]; i++) f[i] = (char)tolower((unsigned char)f[i]);
    for (i = 0; nm[i]; i++) nm[i] = (char)tolower((unsigned char)nm[i]);
    t = nm;
    while (*t) {                                              /* mot par mot */
        char *e = t;
        while (*e && *e != ' ' && *e != '_') e++;
        if (e - t >= 3) {                                     /* mots en chiffres seuls (450, 2023) : pas assez précis */
            char c = *e, *q = t; int lettre = 0;
            for (; q < e; q++) if (isalpha((unsigned char)*q)) lettre = 1;
            *e = 0; if (lettre && strstr(f, t)) sc += (int)(e - t); *e = c;
        }
        t = *e ? e + 1 : e;
    }
    (void)ctx;
    return sc;
}

/* cherche <nom>.<ext> pour la moto en cours dans tous les profils ; garde le plus récent.
   Le dossier de la moto = son identifiant (m_szBikeID). Sinon : le dossier dont le nom ressemble
   le plus au nom de la moto. Si plusieurs motos ont ce réglage et qu'on ne sait pas laquelle : rien. */
static int find_setup(const char *name, int common, const char *ext, char *out, size_t n) {
    WIN32_FIND_DATAA fp, fb;
    HANDLE hp, hb;
    char pat[MAX_PATH], cand[MAX_PATH], folder[100], firstDir[100] = "";
    FILETIME best = {0, 0};
    int found = 0, bestSc = -1, dirs = 0;
    snprintf(folder, sizeof folder, "%s", common ? "common" : g_event.m_szTrackID);
    snprintf(pat, sizeof pat, "%sprofiles\\*", g_root);
    hp = FindFirstFileA(pat, &fp);
    if (hp == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!(fp.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fp.cFileName[0] == '.') continue;
        snprintf(pat, sizeof pat, "%sprofiles\\%s\\setups\\%s\\*", g_root, fp.cFileName, folder);
        hb = FindFirstFileA(pat, &fb);
        if (hb == INVALID_HANDLE_VALUE) continue;
        do {
            WIN32_FILE_ATTRIBUTE_DATA fa;
            unsigned char b[STP_SIZE];
            char id[33];
            int sc;
            if (!(fb.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fb.cFileName[0] == '.') continue;
            snprintf(cand, sizeof cand, "%sprofiles\\%s\\setups\\%s\\%s\\%s.%s", g_root, fp.cFileName, folder, fb.cFileName, name, ext);
            if (!GetFileAttributesExA(cand, GetFileExInfoStandard, &fa) || !read_file240(cand, b) || !stp_valid(b, STP_SIZE)) continue;
            memcpy(id, b + 6, 32); id[32] = 0;
            if (g_event.m_szBikeID[0] && (_stricmp(id, g_event.m_szBikeID) == 0 || _stricmp(fb.cFileName, g_event.m_szBikeID) == 0)) sc = 100000;
            else if (_stricmp(id, fb.cFileName) == 0) sc = name_score(fb.cFileName);
            else continue;
            if (_stricmp(firstDir, fb.cFileName) != 0) { if (!firstDir[0]) snprintf(firstDir, sizeof firstDir, "%s", fb.cFileName); else dirs = 2; }
            if (!dirs) dirs = 1;
            if (sc > bestSc || (sc == bestSc && CompareFileTime(&fa.ftLastWriteTime, &best) > 0)) {
                bestSc = sc; best = fa.ftLastWriteTime; found = 1;
                snprintf(out, n, "%s", cand);
            }
        } while (FindNextFileA(hb, &fb));
        FindClose(hb);
    } while (FindNextFileA(hp, &fp));
    FindClose(hp);
    if (found && bestSc == 0 && dirs > 1) return 0;          /* plusieurs motos, impossible de choisir */
    return found;
}

/* ---- CALIBRATION AUTOMATIQUE : chaque valeur ACTUEL entrée avec F2 est associée au cran lu
   dans le fichier du Garage. 1 point : pas d'une moto type (estimé) ; 2 crans différents : exact. ---- */
static StpMap g_learn;
static char   g_learnId[40] = "";
static int    g_learnN = 0, g_learnExact = 0;
static char   g_stpId[40] = "";                 /* identifiant de la moto lu dans l'en-tête du fichier */

static void calib_section(char *out, size_t n, const char *id) { snprintf(out, n, "calib | %s", id); }
static int calib_get(const char *ini, const char *sec, int k, int slot, int *c, float *v) {
    char key[16], b[32];
    snprintf(key, sizeof key, "k%d_c%d", k, slot);
    GetPrivateProfileStringA(sec, key, "", b, sizeof b, ini);
    if (!b[0]) return 0;
    *c = atoi(b);
    snprintf(key, sizeof key, "k%d_v%d", k, slot);
    *v = ini_float(ini, sec, key, 0);
    return 1;
}
static void calib_put(const char *ini, const char *sec, int k, int slot, int c, float v) {
    char key[16], b[32];
    snprintf(key, sizeof key, "k%d_c%d", k, slot); snprintf(b, sizeof b, "%d", c); WritePrivateProfileStringA(sec, key, b, ini);
    snprintf(key, sizeof key, "k%d_v%d", k, slot); snprintf(b, sizeof b, "%g", v); WritePrivateProfileStringA(sec, key, b, ini);
}
/* (re)construit la table apprise de cette moto ; renvoie le nombre de lignes connues */
static int calib_build(const char *id) {
    const StpMap *gm = stp_generic();
    char ini[MAX_PATH], sec[80];
    int k;
    memcpy(&g_learn, gm, sizeof g_learn);
    g_learn.bikeId = g_learnId;
    snprintf(g_learnId, sizeof g_learnId, "%s", id);
    g_learnN = 0; g_learnExact = 0;
    base_ini(ini, sizeof ini); calib_section(sec, sizeof sec, id);
    for (k = 0; k < SL_F_N; k++) {
        int c1, c2, h1, h2;
        float v1 = 0, v2 = 0, st = gm->s[k];
        g_learn.a[k] = 0; g_learn.s[k] = 0;                 /* 0 = ligne pas encore connue */
        if (!gm->off[k] || st == 0) continue;
        h1 = calib_get(ini, sec, k, 1, &c1, &v1);
        h2 = calib_get(ini, sec, k, 2, &c2, &v2);
        if (h1 && h2 && c1 != c2) {
            float s2 = (v2 - v1) / (float)(c2 - c1);
            if (fabsf(st) >= 1.0f) {                         /* clics, tours, mm : pas entier */
                float q = roundf(s2);
                if (q == 0) q = st > 0 ? 1.0f : -1.0f;
                s2 = q;
            } else s2 = roundf(s2 * 100.0f) / 100.0f;
            if (s2 != 0 && (s2 > 0) == (st > 0)) { st = s2; g_learnExact++; }
            g_learn.s[k] = st; g_learn.a[k] = v2 - st * (float)c2;
        } else if (h2 || h1) {
            int c = h2 ? c2 : c1; float v = h2 ? v2 : v1;
            g_learn.s[k] = st; g_learn.a[k] = v - st * (float)c;   /* pas d'une moto type */
        } else continue;
        g_learn.cmax[k] = 199;
        g_learnN++;
    }
    return g_learnN;
}
/* le pilote vient d'entrer la valeur v pour la ligne k du réglage en cours */
static void calib_learn(int k, float v) {
    char ini[MAX_PATH], sec[80];
    int c, c1, c2, h1, h2;
    float v1, v2;
    if (!g_stpMap || !g_stpId[0] || stp_map_by_id(g_stpId)) return;   /* motos déjà décodées : rien à apprendre */
    c = stp_index(stp_generic(), g_stpBuf, k);
    if (c < 0) return;
    base_ini(ini, sizeof ini); calib_section(sec, sizeof sec, g_stpId);
    h1 = calib_get(ini, sec, k, 1, &c1, &v1);
    h2 = calib_get(ini, sec, k, 2, &c2, &v2);
    if (h2 && c == c2) calib_put(ini, sec, k, 2, c, v);
    else if (h1 && c == c1) calib_put(ini, sec, k, 1, c, v);
    else if (!h2) calib_put(ini, sec, k, 2, c, v);
    else { calib_put(ini, sec, k, 1, c2, v2); calib_put(ini, sec, k, 2, c, v); }
    calib_build(g_stpId);
    g_stpMap = &g_learn;
}

/* À la sortie du stand : lit les vraies valeurs du Garage */
static void garage_read(void) {
    char name[100], path[MAX_PATH];
    int common, k, n;
    float v[SL_F_N];
    int kn[SL_F_N];
    g_stpMap = NULL; g_stpDir[0] = 0;
    setup_name(g_setup, name, sizeof name, &common);
    if (!name[0]) return;
    if (!find_setup(name, common, "stt", path, sizeof path) && !find_setup(name, common, "stp", path, sizeof path)) return;
    if (!read_file240(path, g_stpBuf)) return;
    if (!stp_valid(g_stpBuf, STP_SIZE)) return;
    memcpy(g_stpId, g_stpBuf + 6, 32); g_stpId[32] = 0;
    g_stpMap = stp_map_for(g_stpBuf, STP_SIZE);
    if (!g_stpMap && calib_build(g_stpId) > 0) g_stpMap = &g_learn;   /* calibration apprise */
    if (!g_stpMap) g_stpMap = stp_generic();               /* moto pas calibrée : mode universel */
    { char *sl = strrchr(path, '\\'); if (sl) { *sl = 0; snprintf(g_stpDir, sizeof g_stpDir, "%s", path); } }
    /* nom de base sans _autoN */
    snprintf(g_stpBase, sizeof g_stpBase, "%s", name);
    { char *a = strstr(g_stpBase, "_auto"); if (a) *a = 0; }
    if (stp_is_generic(g_stpMap)) {
        snprintf(g_baseMsg, sizeof g_baseMsg, TR("Reglage %s lu : mode automatique (changements en clics/crans)",
                                                 "Setup %s read: automatic mode (changes in clicks/steps)"), name);
        return;
    }
    memset(kn, 0, sizeof kn);
    n = stp_decode(g_stpMap, g_stpBuf, v, kn);
    for (k = 0; k < SL_F_N; k++) if (kn[k] && is_edit(k)) { g_base[k] = v[k]; g_known[k] = 1; }
    if (n && g_stpMap == &g_learn)
        snprintf(g_baseMsg, sizeof g_baseMsg, TR("Valeurs connues pour %d lignes sur 15, les autres en clics/crans", "Values known for %d of 15 lines, the others in clicks/steps"), g_learnN);
    else if (n) snprintf(g_baseMsg, sizeof g_baseMsg, TR("Valeurs lues dans le Garage (%s)", "Values read from the Garage (%s)"), name);
    if (n) base_save();
}

/* Écrit un réglage <stem>_autoN.stp (ou <reuse>.stp) dans dir avec le changement k appliqué à src.
   Renvoie 1 si c'est fait ; nmOut = nom du réglage, a1/a2 = avant / après pour les messages. */
static int write_auto_file(const SLResult *r, int k, const unsigned char *src, const StpMap *map,
                           const float *base, const int *known, const char *dir, const char *stem,
                           const char *reuse, char *nmOut, size_t nn, char *a1, char *a2, size_t na) {
    unsigned char b[STP_SIZE];
    char path[MAX_PATH];
    int i;
    FILE *f;
    if (!map || !dir[0] || k < 0 || r->kind[k] != 1 || !is_edit(k)) return 0;
    memcpy(b, src, STP_SIZE);
    if (known[k] && !stp_is_generic(map)) {
        float nv = clampv(k, base[k] + r->delta[k]);
        if (!stp_set(map, b, k, nv)) return 0;
        fmt_val(k, base[k], a1, na); fmt_val(k, nv, a2, na);
    } else {                                                  /* mode universel : écart en crans */
        int lim = (k == SL_F_FORK_SPRING || k == SL_F_SHOCK_SPRING) ? 3 : 0;
        int n = stp_shift(stp_is_generic(map) ? map : stp_generic(), b, k, r->delta[k], lim);
        if (!n) return 0;
        snprintf(a1, na, "%s", TR("actuel", "current"));
        if (!strcmp(BD[k].unit, "clics") || !strcmp(BD[k].unit, "tours") || k == SL_F_SHOCK_PRE || k == SL_F_GEARING) fmt_delta(k, r->delta[k], a2, na);
        else snprintf(a2, na, TR("%+d cran%s", "%+d step%s"), n, (n > 1 || n < -1) ? "s" : "");
    }
    if (reuse && reuse[0]) snprintf(nmOut, nn, "%s", reuse);
    else {
        for (i = 1; i < 100; i++) {
            snprintf(nmOut, nn, "%s_auto%d", stem, i);
            snprintf(path, sizeof path, "%s\\%s.stp", dir, nmOut);
            if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) break;
        }
        if (i >= 100) return 0;
    }
    snprintf(path, sizeof path, "%s\\%s.stp", dir, nmOut);
    f = fopen(path, "wb");
    if (!f) return 0;
    fwrite(b, 1, STP_SIZE, f);
    fclose(f);
    return 1;
}

static const char *grp_name(int k) {
    return k == SL_F_GEARING ? TR("Transmission", "Gearing") : k >= SL_F_OFFSET ? TR("Autres", "Other")
         : k >= SL_F_SHOCK_SPRING ? TR("Amort.", "Shock") : TR("Fourche", "Fork");
}

/* ---- AUTO-RÉGLAGE : compare chaque réglage _auto au réglage de référence, garde le meilleur ---- */
typedef struct { char ref[100]; int refCommon; float refScore; int refLap; char cand[120]; int candField; unsigned bloque; int refMeca; } AutoState;   /* 3.8 : refMeca = état de la moto pendant la référence */
static void auto_section(char *out, size_t n) {
    char m[100], t[100];
    bike_key(m, sizeof m); sanitize(t, g_event.m_szTrackID[0] ? g_event.m_szTrackID : "piste", sizeof t);
    snprintf(out, n, "auto | %s | %s", m, t);
}
static void auto_load(AutoState *a) {
    char ini[MAX_PATH], sec[160], b[32];
    base_ini(ini, sizeof ini); auto_section(sec, sizeof sec);
    memset(a, 0, sizeof *a);
    GetPrivateProfileStringA(sec, "reference", "", a->ref, sizeof a->ref, ini);
    a->refCommon = GetPrivateProfileIntA(sec, "reference_commun", 1, ini);
    a->refScore = ini_float(ini, sec, "reference_score", 0);
    a->refLap = GetPrivateProfileIntA(sec, "reference_tour_ms", 0, ini);
    GetPrivateProfileStringA(sec, "essai", "", a->cand, sizeof a->cand, ini);
    a->candField = GetPrivateProfileIntA(sec, "essai_ligne", -1, ini);
    GetPrivateProfileStringA(sec, "bloque", "0", b, sizeof b, ini);
    a->bloque = (unsigned)strtoul(b, NULL, 10);
    a->refMeca = GetPrivateProfileIntA(sec, "reference_meca", 0, ini);
}
static void auto_save(const AutoState *a) {
    char ini[MAX_PATH], sec[160], b[32];
    base_ini(ini, sizeof ini); auto_section(sec, sizeof sec);
    WritePrivateProfileStringA(sec, "reference", a->ref, ini);
    snprintf(b, sizeof b, "%d", a->refCommon); WritePrivateProfileStringA(sec, "reference_commun", b, ini);
    snprintf(b, sizeof b, "%.1f", a->refScore); WritePrivateProfileStringA(sec, "reference_score", b, ini);
    snprintf(b, sizeof b, "%d", a->refLap); WritePrivateProfileStringA(sec, "reference_tour_ms", b, ini);
    WritePrivateProfileStringA(sec, "essai", a->cand, ini);
    snprintf(b, sizeof b, "%d", a->candField); WritePrivateProfileStringA(sec, "essai_ligne", b, ini);
    snprintf(b, sizeof b, "%u", a->bloque); WritePrivateProfileStringA(sec, "bloque", b, ini);
    snprintf(b, sizeof b, "%d", a->refMeca); WritePrivateProfileStringA(sec, "reference_meca", b, ini);
}

/* 3.8 : un tour fait avec la moto abîmée ou bridée est marqué d'un « * » */
static void lap_part(char *o, size_t n, int lapA, int lapB, int mecaA, int mecaB) {
    char a[32], b[32];
    if (lapA > 0 && lapB > 0) {
        fmt_lap(a, sizeof a, lapA); fmt_lap(b, sizeof b, lapB);
        if (mecaA) strncat(a, "*", sizeof a - strlen(a) - 1);
        if (mecaB) strncat(b, "*", sizeof b - strlen(b) - 1);
        snprintf(o, n, TR(", tour %s / %s", ", lap %s / %s"), a, b);
    }
    else o[0] = 0;
}

/* 3.8 : état de la moto pendant l'essai en cours (dégâts qui faussent les mesures, bridage des commandes) */
static int meca_essai(void) { return g_etatMecaEssai | (g_tempsCommandesReduites >= 2.0f || g_tempsIncidents >= 0.5f ? 32 : 0); }
static char g_cmpAvert[200] = "";          /* 3.8 : comparaison peut-être faussée par l'état de la moto */

static int essaiExcluPourBridage(void) {
    return g_filtrerCommande && g_tempsIncidents >= 2.0f;
}

/* 3.1 : ...\setups\<common ou piste>\<moto> -> ...\setups\<piste actuelle>\<moto>, dossiers créés au besoin.
   Le Garage du jeu ne montre un réglage de ce dossier que sur cette piste. Renvoie 1 si dir a changé. */
static int dossier_piste(char *dir, size_t n) {
    char base[MAX_PATH], moto[100], piste[100];
    char *p = NULL, *q, *sl;
    const char *t = g_event.m_szTrackID;
    size_t i;
    if (!t[0] || !dir[0]) return 0;
    for (i = 0; t[i]; i++) if (strchr("\\/:*?\"<>|", t[i])) return 0;   /* nom de dossier impossible */
    for (q = dir; (q = strstr(q, "\\setups\\")) != NULL; q++) p = q;      /* dernier « \setups\ » */
    if (!p) return 0;
    sl = strrchr(dir, '\\');
    if (!sl || sl <= p + 8) return 0;
    snprintf(moto, sizeof moto, "%s", sl + 1);
    q = strchr(p + 8, '\\');
    snprintf(piste, sizeof piste, "%.*s", q ? (int)(q - (p + 8)) : 0, p + 8);
    if (_stricmp(piste, t) == 0) return 0;                       /* déjà le dossier de la piste */
    snprintf(base, sizeof base, "%.*s\\setups\\%s", (int)(p - dir), dir, t);
    CreateDirectoryA(base, NULL);
    snprintf(dir, n, "%s\\%s", base, moto);
    CreateDirectoryA(dir, NULL);
    return 1;
}

static void auto_loop(SLResult *r) {
    AutoState a;
    char cur[100], lp[64], nm[120], a1[48], a2[96], reuse[120] = "";
    int common, k, i, fromRef = 0;
    unsigned char rbuf[STP_SIZE];
    const unsigned char *src = g_stpBuf;
    const StpMap *map = g_stpMap;
    const float *base = g_base;
    const int *known = g_known;
    float rbase[SL_F_N];
    int rknown[SL_F_N];
    char dir[MAX_PATH], stem[100];

    g_cmpMsg[0] = 0; g_autoMsg[0] = 0; g_autoName[0] = 0; g_cmpCol = C_GREY; g_cmpAvert[0] = 0;
    if (essaiExcluPourBridage()) {
        snprintf(g_cmpMsg, sizeof g_cmpMsg, "%s", TR("Essai exclu : commandes reduites par les degats.",
                                                    "Test excluded: controls reduced by damage."));
        g_cmpCol = C_ORANGE;
        return;
    }
    setup_name(g_setup, cur, sizeof cur, &common);
    if (!cur[0]) return;
    auto_load(&a);
    snprintf(dir, sizeof dir, "%s", g_stpDir);
    snprintf(stem, sizeof stem, "%s", g_stpBase);

    if (a.cand[0] && _stricmp(cur, a.cand) == 0 && a.ref[0]) {
        /* on vient de tester l'essai : comparaison avec la référence */
        float gain = r->score - a.refScore;
        if (g_bestLap > 0 && a.refLap > 0) {
            float lg = (float)(a.refLap - g_bestLap) / 1000.0f * 2.0f;     /* 1 s plus rapide = +2 points */
            gain += lg < -6 ? -6 : lg > 6 ? 6 : lg;
        }
        const int mecaE = meca_essai(), fausse = mecaE | a.refMeca;
        lap_part(lp, sizeof lp, g_bestLap, a.refLap, mecaE, a.refMeca);
        if (fausse) {   /* 3.8 : dire où l'état de la moto a pu brouiller la comparaison */
            char me[160], mr[160];
            texte_meca(mecaE, me, sizeof me); texte_meca(a.refMeca, mr, sizeof mr);
            if (mecaE && a.refMeca) snprintf(g_cmpAvert, sizeof g_cmpAvert, TR("(!) Comparaison peu fiable : %s (essai), %s (référence)", "(!) Unreliable comparison: %s (test), %s (reference)"), me, mr);
            else snprintf(g_cmpAvert, sizeof g_cmpAvert, mecaE ? TR("(!) Comparaison peu fiable : %s pendant l'essai", "(!) Unreliable comparison: %s during the test")
                                                               : TR("(!) Comparaison peu fiable : %s pendant la référence", "(!) Unreliable comparison: %s during the reference"), mecaE ? me : mr);
        }
        if (gain <= -2.0f) {
            snprintf(g_cmpMsg, sizeof g_cmpMsg, TR("%s MOINS BIEN que %s (score %.0f / %.0f%s) : retour a %s",
                                                   "%s WORSE than %s (score %.0f / %.0f%s): back to %s"),
                     cur, a.ref, r->score, a.refScore, lp, a.ref);
            g_cmpCol = C_ORANGE;
            /* 3.8 : un essai brouillé par l'état de la moto ne condamne pas ce changement : il pourra être retenté */
            if (!fausse && a.candField >= 0 && a.candField < 32) a.bloque |= 1u << a.candField;
            fromRef = 1;
        } else {
            snprintf(g_cmpMsg, sizeof g_cmpMsg, gain >= 1.0f ? TR("%s MIEUX que %s (score %.0f / %.0f%s) : on le garde",
                                                                  "%s BETTER than %s (score %.0f / %.0f%s): kept")
                                                             : TR("%s EGAL a %s (score %.0f / %.0f%s) : on le garde",
                                                                  "%s SAME as %s (score %.0f / %.0f%s): kept"),
                     cur, a.ref, r->score, a.refScore, lp);
            g_cmpCol = C_GREEN;
            if (gain >= 1.0f) a.bloque = 0;
            snprintf(a.ref, sizeof a.ref, "%s", cur); a.refCommon = common;
            a.refScore = r->score; a.refLap = g_bestLap; a.refMeca = mecaE;
        }
        a.cand[0] = 0;
    } else if (!a.ref[0] || _stricmp(cur, a.ref) != 0) {
        /* nouveau réglage choisi à la main : il devient la référence */
        snprintf(a.ref, sizeof a.ref, "%s", cur); a.refCommon = common;
        a.refScore = r->score; a.refLap = g_bestLap; a.bloque = 0; a.cand[0] = 0; a.refMeca = meca_essai();
        snprintf(g_cmpMsg, sizeof g_cmpMsg, TR("Reference : %s (score %.0f). Le plugin va maintenant l'ameliorer.",
                                              "Reference: %s (score %.0f). The plugin will now improve it."), cur, r->score);
    } else {
        /* référence re-testée : moyenne des scores, meilleur tour gardé ; l'essai en attente est réécrit */
        a.refScore = (a.refScore + r->score) / 2.0f;
        if (g_bestLap > 0 && (a.refLap <= 0 || g_bestLap < a.refLap)) a.refLap = g_bestLap;
        if (!meca_essai()) a.refMeca = 0;   /* 3.8 : référence refaite avec une moto saine : redevient fiable */
        if (a.cand[0]) snprintf(reuse, sizeof reuse, "%s", a.cand);
        snprintf(g_cmpMsg, sizeof g_cmpMsg, TR("Reference %s re-testee (score moyen %.0f)", "Reference %s re-tested (average score %.0f)"), cur, a.refScore);
    }

    /* prochain essai : la ligne la plus prioritaire qui n'a pas déjà échoué */
    k = -1;
    for (i = 0; i < SL_F_N; i++)
        if (r->kind[i] == 1 && is_edit(i) && r->fieldPrio[i] > 10 && !(i < 32 && (a.bloque >> i) & 1u)
            && (k < 0 || r->fieldPrio[i] > r->fieldPrio[k])) k = i;
    r->next = k >= 0 ? k : (fromRef ? -1 : r->next);
    if (k >= 0 && r->next != k) r->next = k;

    if (fromRef) {                                            /* repartir du fichier de la référence */
        char path[MAX_PATH];
        map = NULL;
        if ((find_setup(a.ref, a.refCommon, "stp", path, sizeof path) || find_setup(a.ref, a.refCommon, "stt", path, sizeof path))
            && read_file240(path, rbuf) && stp_valid(rbuf, STP_SIZE)) {
            char *sl = strrchr(path, '\\');
            map = stp_map_for(rbuf, STP_SIZE);
            if (!map) { char id[40]; memcpy(id, rbuf + 6, 32); id[32] = 0; if (calib_build(id) > 0) map = &g_learn; }
            if (!map) map = stp_generic();
            memset(rknown, 0, sizeof rknown);
            for (i = 0; i < SL_F_N; i++) rbase[i] = BD[i].def;
            if (!stp_is_generic(map)) stp_decode(map, rbuf, rbase, rknown);
            src = rbuf; base = rbase; known = rknown;
            if (sl) { *sl = 0; snprintf(dir, sizeof dir, "%s", path); }
            snprintf(stem, sizeof stem, "%s", a.ref);
            { char *p = strstr(stem, "_auto"); if (p) *p = 0; }
        }
    }

    if (k < 0) {
        if (r->score >= 0 && !fromRef) {
            snprintf(g_autoMsg, sizeof g_autoMsg, TR("Plus rien a essayer : %s est ton meilleur reglage.", "Nothing left to try: %s is your best setup."), a.ref);
        } else if (fromRef) {
            snprintf(g_autoMsg, sizeof g_autoMsg, TR("Reprends %s au stand (Garage > Actuel).", "Load %s in the pits (Garage > Current)."), a.ref);
        }
        auto_save(&a);
        return;
    }
    if (!g_autoStp || !map) {
        if (fromRef) snprintf(g_autoMsg, sizeof g_autoMsg, TR("Reprends %s au stand, puis change : %s %s", "Load %s in the pits, then change: %s %s"), a.ref, grp_name(k), BD_LAB(k));
        else if (g_autoStp) snprintf(g_autoMsg, sizeof g_autoMsg, "%s", TR("Enregistre ton reglage (Garage > Enreg.sous) pour que le plugin cree le suivant.",
                                                                         "Save your setup (Garage > Save as) so the plugin can create the next one."));
        auto_save(&a);
        return;
    }
    if (g_autoPiste && dossier_piste(dir, sizeof dir) && reuse[0] && a.cand[0]) reuse[0] = 0;   /* 3.1 : essai rangé avec la piste */
    if (write_auto_file(r, k, src, map, base, known, dir, stem, reuse, nm, sizeof nm, a1, a2, sizeof a1)) {
        snprintf(a.cand, sizeof a.cand, "%s", nm); a.candField = k;
        snprintf(g_autoName, sizeof g_autoName, "%s", nm);
        snprintf(g_autoBike, sizeof g_autoBike, "%s", g_event.m_szBikeName);
        snprintf(g_autoMsg, sizeof g_autoMsg, TR("Reglage pret : %s (%s %s %s -> %s). Choisis-le dans Actuel au stand.",
                                                 "Setup ready: %s (%s %s %s -> %s). Pick it in Current in the pits."),
                 nm, grp_name(k), k == SL_F_GEARING ? "" : BD_LAB(k), a1, a2);
    }
    auto_save(&a);
}

/* ---- PROFILS DE PISTE : adaptent les cibles de l'analyse ---- */
static const char *profile_txt(int p) {
    static const char *fr[5] = { "standard", "sable", "ornieres", "supercross", "dur" };
    static const char *en[5] = { "standard", "sand", "ruts", "supercross", "hardpack" };
    if (p < 0 || p > 4) p = 0;
    return sl_tr(fr[p], en[p]);
}
static void profile_section(char *out, size_t n) { char t[100]; sanitize(t, g_event.m_szTrackID[0] ? g_event.m_szTrackID : "piste", sizeof t); snprintf(out, n, "piste | %s", t); }
static void profile_load(void) { char ini[MAX_PATH], sec[140]; base_ini(ini, sizeof ini); profile_section(sec, sizeof sec); g_profile = (int)GetPrivateProfileIntA(sec, "profil", 0, ini); if (g_profile < 0 || g_profile > 4) g_profile = 0; }
static void profile_save(void) { char ini[MAX_PATH], sec[140], b[8]; base_ini(ini, sizeof ini); profile_section(sec, sizeof sec); snprintf(b, sizeof b, "%d", g_profile); WritePrivateProfileStringA(sec, "profil", b, ini); }
static void profile_cfg(SLConfig *c) {
    *c = g_cfg;
    switch (g_profile) {
    case 1: c->sagTarget[1] += 0.02f; c->usageMin += 0.05f; break;                       /* sable : plus de sag AR, doit utiliser la course */
    case 2: c->sagTarget[0] += 0.02f; c->sagTarget[1] += 0.01f; break;                   /* ornières : avant plus bas pour entrer dans l'ornière */
    case 3: c->sagTarget[0] -= 0.02f; c->sagTarget[1] -= 0.02f; c->usageMin += 0.05f;    /* supercross : moto plus haute et plus ferme */
            if (c->bottomThr < 0.97f) c->bottomThr += 0.02f; break;
    case 4: c->usageMin -= 0.05f; break;                                                 /* terrain dur : souple, la course n'est pas toute utilisée */
    default: break;
    }
}

/* ---- RESSENTI PILOTE : les réponses corrigent les conseils de la télémétrie ---- */
static void feel_drop(SLResult *r, int k) { r->kind[k] = 0; r->fieldPrio[k] = 0; r->delta[k] = 0; r->field[k][0] = 0; r->why[k][0] = 0; }
static void feel_set(SLResult *r, int k, float d, int prio, const char *why) {
    r->kind[k] = 1; r->delta[k] = d; r->fieldPrio[k] = prio;
    snprintf(r->why[k], sizeof r->why[k], "%s", why);
    snprintf(r->field[k], SL_FIELD_LEN, "%s", why);
}
static const char *feel_txt(int q, int v) {
    static const char *fr[3][4] = { {"-", "trop dure", "bien", "trop molle"}, {"-", "trop dur", "bien", "trop mou"}, {"-", "stable", "guidonne", "tourne mal"} };
    static const char *en[3][4] = { {"-", "too harsh", "good", "too soft"}, {"-", "too harsh", "good", "too soft"}, {"-", "stable", "headshake", "won't turn"} };
    if (q < 0 || q > 2 || v < 0 || v > 3) return "-";
    return sl_tr(fr[q][v], en[q][v]);
}
static void apply_feel(SLResult *r) {
    int w, any = 0;
    char l[SL_RECO_LEN];
    for (w = 0; w < 2; w++) {
        int f = g_feel[w];
        int fs = w ? SL_F_SHOCK_SPRING : SL_F_FORK_SPRING, fc = w ? SL_F_SHOCK_LSC : SL_F_FORK_COMP, fp = w ? SL_F_SHOCK_PRE : SL_F_FORK_PRE;
        int bott = r->bottoms[w] >= 2;
        if (!f || f == 2) continue;
        any = 1;
        if (f == 1) {                                         /* trop dur */
            if (bott) {
                snprintf(l, sizeof l, TR("%s : tu la sens dure, mais elle talonne (%d fois) : on garde les conseils de la télémétrie.",
                                         "%s: feels harsh, but it bottoms out (%d times): telemetry advice kept."),
                         w ? TR("Amortisseur", "Shock") : TR("Fourche", "Fork"), r->bottoms[w]);
                sl_add_reco(r, 2, l, TR("Ressenti dur mais talonne", "Feels harsh but bottoms"));
                continue;
            }
            if (r->kind[fs] == 1 && r->delta[fs] > 0) { feel_drop(r, fs); if (r->kind[fp] == 2) feel_drop(r, fp); }
            if (r->kind[fc] == 1 && r->delta[fc] < 0) feel_drop(r, fc);
            if (w && r->kind[SL_F_SHOCK_HSC] == 1 && r->delta[SL_F_SHOCK_HSC] < 0) feel_drop(r, SL_F_SHOCK_HSC);
            if (!(r->kind[fc] == 1 && r->delta[fc] > 0) && !(r->kind[fs] == 1 && r->delta[fs] < 0))
                feel_set(r, fc, 2, 55, TR("ressenti : plus souple", "feel: softer"));
        } else {                                              /* trop mou */
            if (r->kind[fs] == 1 && r->delta[fs] < 0) { feel_drop(r, fs); if (r->kind[fp] == 2) feel_drop(r, fp); }
            if (r->kind[fc] == 1 && r->delta[fc] > 0) feel_drop(r, fc);
            if (w && r->kind[SL_F_SHOCK_HSC] == 1 && r->delta[SL_F_SHOCK_HSC] > 0) feel_drop(r, SL_F_SHOCK_HSC);
            if (!(r->kind[fc] == 1 && r->delta[fc] < 0) && !(r->kind[fs] == 1 && r->delta[fs] > 0))
                feel_set(r, fc, -2, 55, TR("ressenti : plus dur", "feel: firmer"));
        }
    }
    if (g_feel[2] == 2) {                                     /* guidonne */
        any = 1;
        if (!(r->kind[SL_F_FORK_HEIGHT] == 1 && r->delta[SL_F_FORK_HEIGHT] < 0))
            feel_set(r, SL_F_FORK_HEIGHT, -2, 52, TR("ressenti : plus stable", "feel: more stable"));
    } else if (g_feel[2] == 3) {                              /* tourne mal */
        any = 1;
        if (r->shakeTime < 1.0f && !(r->kind[SL_F_FORK_HEIGHT] == 1 && r->delta[SL_F_FORK_HEIGHT] < 0))
            feel_set(r, SL_F_FORK_HEIGHT, 2, 52, TR("ressenti : tourne mieux", "feel: turns better"));
    } else if (g_feel[2] == 1) any = 1;
    if (!any) return;
    sl_pick_next(r);
    snprintf(l, sizeof l, TR("Ressenti pilote : avant %s, arrière %s, moto %s (pris en compte dans les conseils).",
                             "Rider feel: front %s, rear %s, bike %s (used in the advice)."),
             feel_txt(0, g_feel[0]), feel_txt(1, g_feel[1]), feel_txt(2, g_feel[2]));
    sl_add_reco(r, 1, l, TR("Ressenti pris en compte", "Rider feel applied"));
}

static const char *disp_name(void) {
    static char nm[100]; int common;
    setup_name(g_baseName, nm, sizeof nm, &common);
    return nm[0] ? nm : "defaut";
}

static void csv_texte(FILE *f, const char *texte) {
    if (!strpbrk(texte, ";\r\n\"")) {
        fputs(texte, f);
        return;
    }
    fputc('"', f);
    for (; *texte; ++texte) {
        if (*texte == '"') fputc('"', f);
        fputc((unsigned char)*texte, f);
    }
    fputc('"', f);
}

static void finish_test(void) {
    char path[MAX_PATH], set[100], ts[32], a[32], b[32], lap[32];
    SLConfig pc;
    FILE *f;
    int i;
    SYSTEMTIME st;

    close_raw();
    if (g_buf.n < 500) return;  /* moins de 5 s : on ignore */
    profile_cfg(&pc);
    sl_analyze(&g_buf, &pc, &g_res);
    if (g_res.rideTime < 30.0f) return;  /* pas assez roulé : pas de rapport (évite les faux 99/100) */
    apply_feel(&g_res);
    memcpy(g_feelUsed, g_feel, sizeof g_feel); memset(g_feel, 0, sizeof g_feel);
    auto_loop(&g_res);
    g_fiche = g_res; g_haveFiche = 1; g_ficheTest = g_testNum;
    {   /* retient le conseil pour le prochain nom de réglage */
        char ini[MAX_PATH], valeur[32];
        char es[120];
        base_ini(ini, sizeof ini); etat_section(es, sizeof es);
        WritePrivateProfileStringA(es, "dernier_reglage", g_baseName, ini);
        WritePrivateProfileStringA(es, "conseil_reglage", g_baseName, ini);
        snprintf(valeur, sizeof valeur, "%d", (g_res.next >= 0 && g_res.kind[g_res.next] == 1) ? g_res.next : -1);
        WritePrivateProfileStringA(es, "conseil_ligne", valeur, ini);
        snprintf(valeur, sizeof valeur, "%g", g_res.next >= 0 ? g_res.delta[g_res.next] : 0.0f);
        WritePrivateProfileStringA(es, "conseil_delta", valeur, ini);
    }
    if (g_ficheAfter) g_ficheUntil = GetTickCount() + 20000;   /* montre la fiche 20 s */
    sanitize(set, g_setup, sizeof set);
    stamp(ts, sizeof ts);
    GetLocalTime(&st);
    fmt_lap(lap, sizeof lap, g_bestLap);

    snprintf(path, sizeof path, "%srapports\\%s_%s_test%d.txt", g_dir, ts, set, g_testNum);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "\xEF\xBB\xBF");
        fprintf(f, "=============================================\n");
        fprintf(f, TR("  SETUPPILOT MX - rapport de test n°%d\n", "  SETUPPILOT MX - test report #%d\n"), g_testNum);
        fprintf(f, "=============================================\n");
        fprintf(f, "Date      : %02d/%02d/%04d %02d:%02d\n", st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute);
        fprintf(f, TR("Moto      : %s\n", "Bike      : %s\n"), g_event.m_szBikeName);
        fprintf(f, TR("Piste     : %s\n", "Track     : %s\n"), g_event.m_szTrackName);
        fprintf(f, TR("Réglage   : %s\n", "Setup     : %s\n"), disp_name());
        fprintf(f, TR("Profil    : %s (cibles de sag %.0f / %.0f %%)\n", "Profile   : %s (sag targets %.0f / %.0f %%)\n"), profile_txt(g_profile),
                pc.sagTarget[0] * 100, pc.sagTarget[1] * 100);
        fprintf(f, TR("Roulage   : %.0f s  |  Tours : %d  |  Meilleur tour : %s\n", "Riding    : %.0f s  |  Laps: %d  |  Best lap: %s\n"), g_res.rideTime, g_laps, lap);
        fprintf(f, TR("Sauts     : %d\n", "Jumps     : %d\n"), g_res.landings);
        if (g_minGaz < 0.995f || g_minFrein < 0.995f) {
            fprintf(f, TR("Effets des dégâts pendant l'essai : gaz min. %.0f %% / frein avant min. %.0f %%\n",
                          "Damage effects during test: min. throttle %.0f %% / min. front brake %.0f %%\n"),
                    100.0f * g_minGaz, 100.0f * g_minFrein);
            fprintf(f, TR("Commandes sous 80 %% : %.1f s\n", "Controls below 80 %%: %.1f s\n"), g_tempsCommandesReduites);
        }
        if (g_tempsIncidents > 0.0f)
            fprintf(f, TR("Incidents (raté, crevaison, chaîne) : %.1f s\n", "Incidents (misfire, flat, chain): %.1f s\n"), g_tempsIncidents);
        fprintf(f, TR("SCORE SUSPENSION : %.0f / 100\n\n", "SUSPENSION SCORE: %.0f / 100\n\n"), g_res.score);

        fprintf(f, TR("                         AV          AR\n", "                      FRONT        REAR\n"));
        pct(a, sizeof a, g_res.sagStatic[0]); pct(b, sizeof b, g_res.sagStatic[1]);
        fprintf(f, TR("Sag statique        : %8s    %8s   (cible %.0f / %.0f %%)\n", "Static sag          : %8s    %8s   (target %.0f / %.0f %%)\n"), a, b, pc.sagTarget[0] * 100, pc.sagTarget[1] * 100);
        pct(a, sizeof a, g_res.sagDyn[0]); pct(b, sizeof b, g_res.sagDyn[1]);
        fprintf(f, TR("Assiette en roulant : %8s    %8s\n", "Ride height         : %8s    %8s\n"), a, b);
        pct(a, sizeof a, g_res.p95[0]); pct(b, sizeof b, g_res.p95[1]);
        fprintf(f, TR("Course 95e centile  : %8s    %8s\n", "Travel 95th pct     : %8s    %8s\n"), a, b);
        pct(a, sizeof a, g_res.maxUse[0]); pct(b, sizeof b, g_res.maxUse[1]);
        fprintf(f, TR("Course maxi         : %8s    %8s\n", "Max travel          : %8s    %8s\n"), a, b);
        fprintf(f, TR("Talonnages          : %8d    %8d\n", "Bottom-outs         : %8d    %8d\n"), g_res.bottoms[0], g_res.bottoms[1]);
        pct(a, sizeof a, g_res.landPeak[0]); pct(b, sizeof b, g_res.landPeak[1]);
        fprintf(f, TR("Enfonc. réception   : %8s    %8s\n", "Landing compression : %8s    %8s\n"), a, b);
        if (g_res.landings) {
            fprintf(f, TR("Oscillations/saut   : %8.1f    %8.1f   (idéal <= 1,5)\n", "Oscillations/jump   : %8.1f    %8.1f   (ideal <= 1.5)\n"), g_res.osc[0], g_res.osc[1]);
            fprintf(f, TR("Retour assiette (s) : %8.2f    %8.2f\n", "Recovery time (s)   : %8.2f    %8.2f\n"), g_res.recovery[0], g_res.recovery[1]);
        }
        pct(a, sizeof a, g_res.sagDyn[0] >= 0 && g_res.roughTime > 2 ? g_res.packing[0] : -1);
        pct(b, sizeof b, g_res.sagDyn[1] >= 0 && g_res.roughTime > 2 ? g_res.packing[1] : -1);
        fprintf(f, TR("Écrasement bosses   : %8s    %8s   (temps en bosses : %.0f s)\n", "Packing in bumps    : %8s    %8s   (time in bumps: %.0f s)\n"), a, b, g_res.roughTime);
        pct(a, sizeof a, g_res.brakeDive); pct(b, sizeof b, g_res.accelSquat);
        fprintf(f, TR("Plongée frein AV    : %8s\nÉcrasement accél AR : %20s\n", "Front brake dive    : %8s\nRear accel squat    : %20s\n"), a, b);

        fprintf(f, TR("\n--- MOTEUR & GÉOMÉTRIE ---\n", "\n--- ENGINE & GEOMETRY ---\n"));
        fprintf(f, TR("Guidonnage (>54 km/h): %.1f s sur %.0f s\n", "Headshake (>54 km/h): %.1f s of %.0f s\n"), g_res.shakeTime, g_res.fastTime);
        fprintf(f, TR("Wheelings involont.  : %d\n", "Unwanted wheelies    : %d\n"), g_res.wheelies);
        fprintf(f, TR("Patinage à l'accél.  : %.0f %% du temps gaz ouverts\n", "Wheel spin           : %.0f %% of time on throttle\n"), g_res.spinPct);
        fprintf(f, TR("Au rupteur           : %.1f %% du roulage\n", "On rev limiter       : %.1f %% of riding\n"), g_res.limiterPct);
        fprintf(f, TR("Plein gaz bas régime : %.0f %%\n", "Full throttle low rpm: %.0f %%\n"), g_res.bogPct);
        if (g_res.cornerSpeed > 0) fprintf(f, TR("Vitesse moy. virage  : %.1f km/h\n", "Avg corner speed     : %.1f km/h\n"), g_res.cornerSpeed);
        fprintf(f, TR("Chutes               : %d\n", "Crashes              : %d\n"), g_res.crashes);
        fprintf(f, TR("Rapports utilisés    : 1=%.0f%% 2=%.0f%% 3=%.0f%% 4=%.0f%% 5=%.0f%%\n", "Gears used           : 1=%.0f%% 2=%.0f%% 3=%.0f%% 4=%.0f%% 5=%.0f%%\n"),
                g_res.gearPct[1], g_res.gearPct[2], g_res.gearPct[3], g_res.gearPct[4], g_res.gearPct[5]);
        if (!g_res.calibrated[0] || !g_res.calibrated[1])
            fprintf(f, TR("\n(!) Détente totale non mesurée : les %% sont approximatifs. Fais un saut.\n", "\n(!) Full extension not measured: %% values are approximate. Do a jump.\n"));
        if (g_res.sagStatic[0] < 0)
            fprintf(f, TR("\n(i) Sag statique non mesuré : arrête-toi 2-3 s sur le plat, moto droite.\n", "\n(i) Static sag not measured: stop 2-3 s on flat ground, bike upright.\n"));

        fprintf(f, "\n=============================================\n");
        fprintf(f, TR("  PROCHAIN TEST : change SEULEMENT ceci\n", "  NEXT TEST: change ONLY this\n"));
        fprintf(f, "=============================================\n");
        if (g_res.next >= 0) {
            char a1[48], a2[96];
            fiche_line(&g_res, g_res.next, a1, sizeof a1, a2, sizeof a2);
            if (strcmp(a1, "?")) fprintf(f, "  %s : %s  ->  %s\n", sl_field_label(g_res.next), a1, a2);
            else fprintf(f, "  %s : %s\n", sl_field_label(g_res.next), a2);
        } else fprintf(f, TR("  Rien d'urgent. Essaie une variante (2 clics) et compare le chrono.\n", "  Nothing urgent. Try a variant (2 clicks) and compare lap times.\n"));
        if (g_etatMecaEssai) {   /* Bêta 3.3 */
            char m[256];
            texte_meca(g_etatMecaEssai, m, sizeof m);
            fprintf(f, TR("\n  (!) Mécanique abîmée pendant l'essai : %s.\n      Les mesures de suspension peuvent être faussées : répare avant de régler.\n",
                          "\n  (!) Damaged parts during the test: %s.\n      Suspension readings may be wrong: repair before tuning.\n"), m);
        }
        if (g_cmpMsg[0]) fprintf(f, "\n  %s : %s\n", TR("AUTO-RÉGLAGE", "AUTO-TUNING"), g_cmpMsg);
        if (g_cmpAvert[0]) fprintf(f, TR("  %s\n  (* = tour fait avec la moto abîmée ou bridée ; ce réglage pourra être retesté)\n", "  %s\n  (* = lap ridden with a damaged or limited bike; this change may be tried again)\n"), g_cmpAvert);
        if (g_autoMsg[0]) fprintf(f, "  >>> %s\n", g_autoMsg);
        if (g_feelUsed[0] || g_feelUsed[1] || g_feelUsed[2])
            fprintf(f, TR("  Ressenti pilote : avant %s, arrière %s, moto %s\n", "  Rider feel: front %s, rear %s, bike %s\n"),
                    feel_txt(0, g_feelUsed[0]), feel_txt(1, g_feelUsed[1]), feel_txt(2, g_feelUsed[2]));

        fprintf(f, TR("\n--- FICHE DE RÉGLAGE (%s, réglage « %s », comme dans le Garage) ---\n", "\n--- SETUP SHEET (%s, setup \"%s\", same as the Garage) ---\n"), g_event.m_szBikeName, disp_name());
        if (g_stpMap && !stp_is_generic(g_stpMap)) fprintf(f, TR("  Valeurs ACTUEL lues dans le fichier du Garage.\n", "  CURRENT values read from the Garage file.\n"));
        else fprintf(f, TR("  Mode automatique : la colonne NOUVEAU donne le changement à faire (clics / crans).\n", "  Automatic mode: the NEW column gives the change to make (clicks / steps).\n"));
        fprintf(f, TR("  Dans le jeu : clics et tours -> chiffre PLUS PETIT = PLUS DUR\n", "  In game: clicks and turns -> SMALLER number = STIFFER\n"));
        if (g_stpMap && !stp_is_generic(g_stpMap))
#ifdef LAB_EMBEDDED
            fprintf(f, "%s", TR("  Valeurs « actuel » fausses ? En piste : menu (Ctrl+F8) > Suspensions > Valeurs exactes, puis flèches haut/bas pour choisir la ligne et gauche/droite pour la valeur.\n", "  Wrong CURRENT values? On track: menu (Ctrl+F8) > Suspension > Exact values, then up/down arrows to pick the line and left/right for the value.\n"));
#else
            fprintf(f, "%s", TR("  Valeurs « actuel » fausses ? En piste : F2, puis flèches haut/bas pour choisir la ligne et gauche/droite pour la valeur.\n", "  Wrong CURRENT values? On track: F2, then up/down arrows to pick the line and left/right for the value.\n"));
#endif
        fprintf(f, "\n");
        fprintf(f, "  %-24s %-16s %s\n", "", TR("ACTUEL", "CURRENT"), TR("NOUVEAU", "NEW"));
        {
            int k;
            for (k = 0; k < SL_F_N; k++) {
                char a1[48], a2[96];
                if (k == SL_F_FORK_SPRING) fprintf(f, TR("  FOURCHE (onglet Suspensions)\n", "  FORK (Suspension tab)\n"));
                if (k == SL_F_SHOCK_SPRING) fprintf(f, TR("\n  AMORTISSEUR (onglet Suspensions)\n", "\n  SHOCK (Suspension tab)\n"));
                if (k == SL_F_OFFSET) fprintf(f, TR("\n  ONGLET AUTRES\n", "\n  OTHER TAB\n"));
                if (k == SL_F_GEARING) fprintf(f, TR("\n  ONGLET TRANSMISSION\n", "\n  GEARING TAB\n"));
                fiche_line(&g_res, k, a1, sizeof a1, a2, sizeof a2);
                fprintf(f, "  %s %-20s %-16s %s\n", k == g_res.next ? "->" : "  ", BD_LAB(k), strcmp(a1, "?") ? a1 : "", a2);
            }
        }
        fprintf(f, TR("\n  Ordre des tests suivants (un changement par test) :\n", "\n  Next tests, in order (one change per test):\n"));
        {
            int used[SL_F_N] = {0}, rank = 1, k, best;
            do {
                best = -1;
                for (k = 0; k < SL_F_N; k++)
                    if (!used[k] && g_res.kind[k] && g_res.fieldPrio[k] > 10 && (best < 0 || g_res.fieldPrio[k] > g_res.fieldPrio[best])) best = k;
                if (best >= 0) {
                    char a1[48], a2[96];
                    used[best] = 1;
                    fiche_line(&g_res, best, a1, sizeof a1, a2, sizeof a2);
                    if (strcmp(a1, "?")) fprintf(f, "  Test %d : %s : %s -> %s\n", rank++, sl_field_label(best), a1, a2);
                    else fprintf(f, "  Test %d : %s : %s\n", rank++, sl_field_label(best), a2);
                }
            } while (best >= 0);
        }
        fprintf(f, TR("  (refais un test après chaque changement : les conseils suivants peuvent changer)\n", "  (test again after each change: the next advice may change)\n"));

        fprintf(f, TR("\n--- DIAGNOSTIC DÉTAILLÉ ---\n", "\n--- DETAILED DIAGNOSIS ---\n"));
        for (i = 0; i < g_res.nReco; i++) {
            const char *tag = g_res.recoSeverity[i] >= 3 ? "[!!!]" : g_res.recoSeverity[i] == 2 ? "[ ! ]" : g_res.recoSeverity[i] == 1 ? "[ i ]" : "[ OK]";
            fprintf(f, "%d. %s %s\n", i + 1, tag, g_res.reco[i]);
        }
        fprintf(f, TR("\nMéthode : change UN réglage à la fois, Enreg.sous avec un NOUVEAU nom,\n", "\nMethod: change ONE setting at a time (or pick the _auto setup),\n"));
        fprintf(f, TR("fais 3-4 tours, %s (ou rentre au stand) puis compare dans historique.csv.\n", "ride 3-4 laps, %s (or go back to the pits), then compare in historique.csv.\n"), g_hotTest ? key_name(g_hotTest) : TR("menu > Terminer le test", "menu > Finish the test"));
        fclose(f);
    }

    /* historique (séparateur ; et virgule décimale pour Excel FR) */
    snprintf(path, sizeof path, "%shistorique.csv", g_dir);
    {
        int exists = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
        if (exists) {   /* ancien format (v1) : on le met de côté */
            char head[512] = "";
            FILE *h = fopen(path, "r");
            if (h) { if (!fgets(head, sizeof head, h)) head[0] = 0; fclose(h); }
            if (!strstr(head, "guidonnage_s")) {
                char old[MAX_PATH];
                snprintf(old, sizeof old, "%shistorique_ancien.csv", g_dir);
                if (GetFileAttributesA(old) != INVALID_FILE_ATTRIBUTES)
                    snprintf(old, sizeof old, "%shistorique_ancien_%s_test%d.csv", g_dir, ts, g_testNum);
                if (!MoveFileA(path, old)) return;
                exists = 0;
            }
        }
        f = fopen(path, "a");
        if (f) {
            char v[16][24];
            if (!exists)
                fprintf(f, "\xEF\xBB\xBF" "date;moto;piste;reglage;test;roulage_s;tours;meilleur_tour;meilleur_tour_ms;score;sag_av;sag_ar;assiette_av;assiette_ar;max_av;max_ar;talon_av;talon_ar;sauts;osc_av;osc_ar;ecrasement_av;ecrasement_ar;guidonnage_s;wheelings;patinage_pct;rupteur_pct;vitesse_virage;chutes;prochain_reglage;conseil\n");
            fr(v[0], 24, g_res.rideTime, 0); fr(v[1], 24, g_res.score, 0);
            fr(v[2], 24, g_res.sagStatic[0] * 100, 1); fr(v[3], 24, g_res.sagStatic[1] * 100, 1);
            fr(v[4], 24, g_res.sagDyn[0] * 100, 1); fr(v[5], 24, g_res.sagDyn[1] * 100, 1);
            fr(v[6], 24, g_res.maxUse[0] * 100, 1); fr(v[7], 24, g_res.maxUse[1] * 100, 1);
            fr(v[8], 24, g_res.landings ? g_res.osc[0] : -999, 2); fr(v[9], 24, g_res.landings ? g_res.osc[1] : -999, 2);
            fr(v[10], 24, g_res.packing[0] * 100, 1); fr(v[11], 24, g_res.packing[1] * 100, 1);
            char nxt[200] = "";
            if (g_res.next >= 0) snprintf(nxt, sizeof nxt, "%s : %s", sl_field_label(g_res.next), g_res.field[g_res.next]);
            fr(v[12], 24, g_res.shakeTime, 1); fr(v[13], 24, g_res.spinPct, 0); fr(v[14], 24, g_res.limiterPct, 1);
            fr(v[15], 24, g_res.cornerSpeed > 0 ? g_res.cornerSpeed : -999, 1);
            fprintf(f, "%02d/%02d/%04d %02d:%02d;", st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute);
            csv_texte(f, g_event.m_szBikeName); fputc(';', f);
            csv_texte(f, g_event.m_szTrackName); fputc(';', f);
            csv_texte(f, g_setup); fputc(';', f);
            fprintf(f, "%d;%s;%d;%s;%d;%s;%s;%s;%s;%s;%s;%s;%d;%d;%d;%s;%s;%s;%s;%s;%d;%s;%s;%s;%d;",
                    g_testNum, v[0], g_laps, lap, g_bestLap, v[1], v[2], v[3], v[4], v[5], v[6], v[7],
                    g_res.bottoms[0], g_res.bottoms[1], g_res.landings, v[8], v[9], v[10], v[11],
                    v[12], g_res.wheelies, v[13], v[14], v[15], g_res.crashes);
            csv_texte(f, nxt); fputc(';', f);
            char conseil[sizeof g_res.reco[0] + sizeof "[MXED:BRIDAGE] "];
            snprintf(conseil, sizeof conseil, "%s%s", essaiExcluPourBridage() ? "[MXED:BRIDAGE] " : "",
                     g_res.nReco ? g_res.reco[0] : "");
            csv_texte(f, conseil);
            fputc('\n', f);
            fclose(f);
        }
    }
}

static void start_test(void) {
    sl_buffer_clear(&g_buf);
    g_laps = 0; g_bestLap = 0; g_testNum++;
    g_minGaz = g_minFrein = 1.0f;
    g_tempsCommandesReduites = 0.0f;
    g_tempsIncidents = 0.0f;
    g_etatMecaEssai = g_etatMeca;
    memset(&g_res, 0, sizeof g_res); g_res.score = -1; g_res.next = -1;
    open_raw();
}

/* ================= exports API ================= */
#ifndef LAB_EMBEDDED
EXPORT char *GetModID(void) { static char id[] = "mxbikes"; return id; }
EXPORT int GetModDataVersion(void) { return 8; }
EXPORT int GetInterfaceVersion(void) { return 9; }
#endif

EXPORT int Startup(char *_szSavePath) {
    size_t n;
    char sub[MAX_PATH];
    snprintf(g_dir, sizeof g_dir, "%s", _szSavePath ? _szSavePath : "");
    n = strlen(g_dir);
    if (n && g_dir[n - 1] != '\\' && g_dir[n - 1] != '/') strncat(g_dir, "\\", sizeof g_dir - n - 1);
    snprintf(g_root, sizeof g_root, "%s", g_dir);
#ifdef LAB_EMBEDDED
    {   /* dans MXB Engine & Tyre Damage : reprend aussi les données d'un ancien MXB Garage.
           Bêta 3.3 : COPIE au lieu de déplacer, le dossier de MXB Garage reste intact
           (au cas où l'ancien plugin est encore installé). */
        char ancien[MAX_PATH], nouveau[MAX_PATH];
        snprintf(ancien, sizeof ancien, "%smxb_garage", g_dir);
        snprintf(nouveau, sizeof nouveau, "%ssuspension_lab", g_dir);
        if (GetFileAttributesA(nouveau) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(ancien) != INVALID_FILE_ATTRIBUTES)
            copier_dossier(ancien, nouveau, 0);
    }
    g_haveFont = 1;
#else
    {   /* retour de MXB Garage : reprend ses rapports, son historique et ses valeurs */
        char ancien[MAX_PATH], nouveau[MAX_PATH];
        snprintf(ancien, sizeof ancien, "%smxb_garage", g_dir);
        snprintf(nouveau, sizeof nouveau, "%ssuspension_lab", g_dir);
        if (GetFileAttributesA(nouveau) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(ancien) != INVALID_FILE_ATTRIBUTES)
            MoveFileA(ancien, nouveau);
    }
#endif
    strncat(g_dir, LAB_DIR, sizeof g_dir - strlen(g_dir) - 1);
    CreateDirectoryA(g_dir, NULL);
    snprintf(sub, sizeof sub, "%srapports", g_dir); CreateDirectoryA(sub, NULL);
    snprintf(sub, sizeof sub, "%stelemetrie", g_dir); CreateDirectoryA(sub, NULL);
    load_config();
#ifdef LAB_EMBEDDED
    g_hotFiche = 0;   /* pas de touche à part : on passe par le menu commun (onglet SUSPENSIONS) */
    g_hotVoirFiche = 0;   /* 3.8 : la touche de la fiche est gérée par le plugin (onglet COMMANDES) */
#endif
    sl_buffer_init(&g_buf, 0.3f, 0.3f);
    return 0; /* 0 = télémétrie à 100 Hz */
}

EXPORT void Shutdown(void) {
    if (g_onTrack) finish_test();
    close_raw();
    sl_buffer_free(&g_buf);
}

EXPORT void EventInit(void *_pData, int _iDataSize) {
    if (!_pData) return;
    memset(&g_event, 0, sizeof g_event);
    memcpy(&g_event, _pData, (size_t)_iDataSize < sizeof g_event ? (size_t)_iDataSize : sizeof g_event);
    sl_buffer_free(&g_buf);
    sl_buffer_init(&g_buf, g_event.m_afSuspMaxTravel[0], g_event.m_afSuspMaxTravel[1]);
    g_buf.maxRPM = g_event.m_iMaxRPM; g_buf.limiter = g_event.m_iLimiter;
    g_haveEvent = 1;
}

EXPORT void EventDeinit(void) { g_haveEvent = 0; }

EXPORT void RunInit(void *_pData, int _iDataSize) {
    SPluginsBikeSession_t *s = (SPluginsBikeSession_t *)_pData;
    (void)_iDataSize;
    if (s) { snprintf(g_setup, sizeof g_setup, "%s", s->m_szSetupFileName[0] ? s->m_szSetupFileName : "defaut"); }
    /* nouvelle sortie de piste : la calibration est refaite (le réglage a pu changer) */
    sl_buffer_free(&g_buf);
    sl_buffer_init(&g_buf, g_event.m_afSuspMaxTravel[0], g_event.m_afSuspMaxTravel[1]);
    g_buf.maxRPM = g_event.m_iMaxRPM; g_buf.limiter = g_event.m_iLimiter;
    stamp(g_runStamp, sizeof g_runStamp);
    g_testNum = 0;
    profile_load();
    base_on_run(g_setup);
    garage_read();
    /* message du réglage _auto : gardé jusqu'à ce qu'il soit choisi au stand */
    if (g_autoName[0] && strcmp(g_autoBike, g_event.m_szBikeName) == 0) {
        char cur[100]; int common;
        setup_name(g_setup, cur, sizeof cur, &common);
        if (_stricmp(cur, g_autoName) == 0) {
            snprintf(g_autoMsg, sizeof g_autoMsg, TR("Tu roules avec %s : changement applique. Fais ton test.", "Riding %s: change applied. Do your test."), g_autoName);
            g_autoName[0] = 0;
        }                                                     /* sinon : on garde « Reglage pret : ... » */
    } else { g_autoMsg[0] = 0; g_autoName[0] = 0; }
    g_onTrack = 1;
    /* 3.1 : plus de fiche plein écran en repartant (elle cachait la piste 15 s) : un message de 4 s */
    g_ficheUntil = 0;
    g_rappelFiche = g_haveFiche && g_ficheAfter && Lab_NomToucheFiche[0];
    start_test();
}

EXPORT void RunDeinit(void) {
    if (g_onTrack) finish_test();
    g_onTrack = 0;
}

EXPORT void RunStart(void) {}
EXPORT void RunStop(void) {}

EXPORT void RunLap(void *_pData, int _iDataSize) {
    SPluginsBikeLap_t *l = (SPluginsBikeLap_t *)_pData;
    (void)_iDataSize;
    if (!l) return;
    g_laps++;
    if (!l->m_iInvalid && l->m_iLapTime > 0 && (g_bestLap == 0 || l->m_iLapTime < g_bestLap)) g_bestLap = l->m_iLapTime;
}

EXPORT void RunSplit(void *_pData, int _iDataSize) { (void)_pData; (void)_iDataSize; }

EXPORT void RunTelemetry(void *_pData, int _iDataSize, float _fTime, float _fPos) {
    SPluginsBikeData_t *d = (SPluginsBikeData_t *)_pData;
    SLSample s;
    int w;
    if (!d || _iDataSize < (int)sizeof *d || !g_onTrack || !isfinite(_fTime)) return;

    if (g_reqNewTest) {
        g_reqNewTest = 0;
        finish_test();
        snprintf(g_msg, sizeof g_msg, TR("Test %d enregistre - nouveau test lance", "Test %d saved - new test started"), g_testNum);
        g_msgUntil = _fTime + 4.0f;
        start_test();
    }
    if (g_rappelFiche) {   /* 3.1 */
        g_rappelFiche = 0;
        snprintf(g_msg, sizeof g_msg, TR("Fiche de reglage : touche %s", "Setup sheet: key %s"), Lab_NomToucheFiche);
        g_msgUntil = _fTime + 4.0f;
    }

    s.t = _fTime;
    s.L[0] = d->m_afSuspLength[0]; s.L[1] = d->m_afSuspLength[1];
    s.speed = d->m_fSpeedometer; s.thr = d->m_fThrottle; s.fbrk = d->m_fFrontBrake;
    s.contact[0] = d->m_aiWheelMaterial[0] != 0; s.contact[1] = d->m_aiWheelMaterial[1] != 0;
    s.steer = d->m_fSteer; s.wheel[0] = d->m_afWheelSpeed[0]; s.wheel[1] = d->m_afWheelSpeed[1];
    s.yawVel = d->m_fYawVelocity; s.rpm = (short)(d->m_iRPM > 32000 ? 32000 : d->m_iRPM); s.gear = (signed char)d->m_iGear;
    s.crashed = d->m_iCrashed != 0;
    sl_buffer_push(&g_buf, &s);
    g_lastT = _fTime;

    for (w = 0; w < 2; w++) {
        g_liveC[w] = sl_live_comp(&g_buf, w, s.L[w]);
        if (g_liveC[w] >= g_peakC[w] || _fTime - g_peakT[w] > 3.0f) { g_peakC[w] = g_liveC[w]; g_peakT[w] = _fTime; }
    }
    if (g_raw)
        fprintf(g_raw, "%.3f;%.5f;%.5f;%d;%d;%d;%.2f;%.2f;%.2f;%.1f;%d;%d;%.2f;%.2f;%.0f;%.1f;%.1f;%.6f;%.4f;%.4f\n", s.t, s.L[0], s.L[1], s.contact[0], s.contact[1], s.crashed,
                s.speed, s.thr, s.fbrk, s.steer, s.rpm, s.gear, s.wheel[0], s.wheel[1], s.yawVel, d->m_fPosX, d->m_fPosZ,
                isfinite(_fPos) && _fPos >= 0.0f && _fPos <= 1.0f ? _fPos : -1.0f,
                g_gazEchantillon, g_freinEchantillon);

    if (++g_tick % 200 == 0) {             /* toutes les 2 s */
        static SLResult tmp;
        SLConfig pc;
        profile_cfg(&pc);
        sl_analyze(&g_buf, &pc, &tmp);
        g_res = tmp;
    }
}

/* ================= panneau en jeu ================= */
static char g_fonts[64] = "suspension_lab_data\\RobotoMono-Regular.fnt\0";
static SPluginQuad_t g_q[48];
static SPluginString_t g_s[110];

EXPORT int DrawInit(int *_piNumSprites, char **_pszSpriteName, int *_piNumFonts, char **_pszFontName) {
    /* la police est cherchée à côté du .dlo (dossier plugins) */
    char path[MAX_PATH] = "";
    HMODULE hm = NULL;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)&DrawInit, &hm) && GetModuleFileNameA(hm, path, MAX_PATH)) {
        char *slash = strrchr(path, '\\');
        if (slash) { slash[1] = 0; strncat(path, "suspension_lab_data\\RobotoMono-Regular.fnt", MAX_PATH - strlen(path) - 1); }
    }
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesA("plugins\\suspension_lab_data\\RobotoMono-Regular.fnt") != INVALID_FILE_ATTRIBUTES)
        g_haveFont = 1;
    *_piNumSprites = 0; *_pszSpriteName = NULL;
    if (g_haveFont) { *_piNumFonts = 1; *_pszFontName = g_fonts; }
    else { *_piNumFonts = 0; *_pszFontName = NULL; }
    return 0;
}

static void quad(int *n, float x0, float y0, float x1, float y1, unsigned long col) {
    SPluginQuad_t *q;
    if (*n >= 48) return;
    q = &g_q[(*n)++];
    q->m_aafPos[0][0] = x0; q->m_aafPos[0][1] = y0;
    q->m_aafPos[1][0] = x0; q->m_aafPos[1][1] = y1;
    q->m_aafPos[2][0] = x1; q->m_aafPos[2][1] = y1;
    q->m_aafPos[3][0] = x1; q->m_aafPos[3][1] = y0;
    q->m_iSprite = 0; q->m_ulColor = col;
}

static void text(int *n, float x, float y, float size, unsigned long col, const char *str) {
    SPluginString_t *s;
    if (!g_haveFont || *n >= 110) return;
    s = &g_s[(*n)++];
    snprintf(s->m_szString, sizeof s->m_szString, "%s", str);
    s->m_afPos[0] = x; s->m_afPos[1] = y; s->m_iFont = LAB_FONT; s->m_fSize = size; s->m_iJustify = 0; s->m_ulColor = col;
}
/* 3.1 : texte en gras (police grasse d'E&TD ; police normale sinon) */
static void textb(int *n, float x, float y, float size, unsigned long col, const char *str) {
    text(n, x, y, size, col, str);
#ifdef LAB_EMBEDDED
    if (g_haveFont && *n > 0 && *n <= 110) g_s[*n - 1].m_iFont = 3;
#endif
}
/* texte aligné : 0 gauche, 1 centré, 2 droite */
static void textj(int *n, float x, float y, float size, unsigned long col, const char *str, int just) {
    text(n, x, y, size, col, str);
    if (g_haveFont && *n > 0 && *n <= 110) g_s[*n - 1].m_iJustify = just;
}

static const char *key_name(int vk) {
    static char b[4][12]; static int i = 0;
    i = (i + 1) & 3;
    if (vk <= 0) snprintf(b[i], sizeof b[i], "%s", TR("aucune", "none"));
    else if (vk >= 0x70 && vk <= 0x87) snprintf(b[i], sizeof b[i], "F%d", vk - 0x6F);
    else if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) snprintf(b[i], sizeof b[i], "%c", vk);
    else if (vk >= 0x60 && vk <= 0x69) snprintf(b[i], sizeof b[i], TR("Pave %d", "Num %d"), vk - 0x60);
    else if (vk == VK_INSERT) snprintf(b[i], sizeof b[i], "%s", TR("Inser", "Insert"));
    else if (vk == VK_HOME) snprintf(b[i], sizeof b[i], "%s", TR("Debut", "Home"));
    else if (vk == VK_END) snprintf(b[i], sizeof b[i], "%s", TR("Fin", "End"));
    else if (vk == VK_PRIOR) snprintf(b[i], sizeof b[i], "%s", TR("Page haut", "Page Up"));
    else if (vk == VK_NEXT) snprintf(b[i], sizeof b[i], "%s", TR("Page bas", "Page Down"));
    else snprintf(b[i], sizeof b[i], TR("touche %d", "key %d"), vk);
    return b[i];
}


/* UTF-8 (Latin-1) -> CP1252 pour la police du jeu */
static void to_cp1252(char *str) {
    unsigned char *rd = (unsigned char *)str, *wr = (unsigned char *)str;
    while (*rd) {
        if ((rd[0] == 0xC2 || rd[0] == 0xC3) && rd[1]) { *wr++ = (unsigned char)(rd[0] == 0xC3 ? rd[1] + 0x40 : rd[1]); rd += 2; }
        else if (*rd >= 0x80) rd++;
        else *wr++ = *rd++;
    }
    *wr = 0;
}

void Lab_BaseStep(int i, int sens);
void Lab_BasculerFiche(void);

/* couleurs ABGR */

static void draw_fiche(int *nq, int *ns) {
    const float X0 = 0.50f, X1 = 0.995f, Y0 = 0.08f;
    const float CA = X0 + 0.130f, CN = X0 + 0.245f;     /* colonnes ACTUEL / NOUVEAU */
    const SLResult *r = g_haveFiche ? &g_fiche : &g_res;
    char line[100], a1[48], a2[96];
    float y;
    int k;
    quad(nq, X0, Y0, X1, Y0 + 0.645f, T_FOND);
    quad(nq, X0, Y0, X1, Y0 + 0.0035f, T_ACCENT);              /* 3.1 : barre d'accent, comme le compteur */
    if (g_haveFiche) snprintf(line, sizeof line, TR("FICHE DE REGLAGE - %s  (test %d, score %.0f)", "SETUP SHEET - %s  (test %d, score %.0f)"), disp_name(), g_ficheTest, r->score);
    else snprintf(line, sizeof line, TR("FICHE DE REGLAGE - %s  (test en cours)", "SETUP SHEET - %s  (test running)"), disp_name());
    to_cp1252(line);
    textb(ns, X0 + 0.010f, Y0 + 0.012f, 0.020f, C_WHITE, line);
    {
        char hint[100];
#ifdef LAB_EMBEDDED
        /* RC7 : dans le plugin, la fiche se ferme avec sa touche (5 par défaut) ou Échap : on l'écrit */
        if (g_page == 1) snprintf(hint, sizeof hint, TR("Haut/bas : ligne | gauche/droite : valeur ACTUEL | Echap : fermer", "Up/down: line | left/right: CURRENT value | Esc: close"));
        else if (Lab_NomToucheFiche[0]) snprintf(hint, sizeof hint, TR("Au stand, choisis le reglage _auto. %s ou Echap : fermer", "In the pits, pick the _auto setup. %s or Esc: close"), Lab_NomToucheFiche);
        else snprintf(hint, sizeof hint, TR("Au stand, choisis le reglage _auto. Echap : fermer", "In the pits, pick the _auto setup. Esc: close"));
#else
        if (g_page == 1) snprintf(hint, sizeof hint, TR("Haut/bas : ligne | gauche/droite : valeur ACTUEL | %s : menu", "Up/down: line | left/right: CURRENT value | %s: menu"), key_name(g_hotFiche));
        else if (g_page == 3) snprintf(hint, sizeof hint, TR("Au stand, choisis le reglage _auto. %s ou Echap : retour au menu", "In the pits, pick the _auto setup. %s or Esc: back to menu"), key_name(g_hotFiche));
        else snprintf(hint, sizeof hint, TR("Au stand, choisis le reglage _auto : c'est tout. %s : menu", "In the pits, pick the _auto setup: that's all. %s: menu"), key_name(g_hotFiche));
#endif
        text(ns, X0 + 0.010f, Y0 + 0.038f, 0.014f, (g_autoMsg[0] || g_baseMsg[0]) ? (g_autoMsg[0] ? T_POS : T_ATT) : T_SEC, g_autoMsg[0] ? g_autoMsg : g_baseMsg[0] ? g_baseMsg : hint);
        if (g_cmpMsg[0]) text(ns, X0 + 0.010f, Y0 + (g_cmpAvert[0] ? 0.054f : 0.058f), 0.014f, g_cmpCol ? g_cmpCol : T_SEC, g_cmpMsg);
        if (g_cmpMsg[0] && g_cmpAvert[0]) {   /* 3.8 */
            char av[200]; snprintf(av, sizeof av, "%s", g_cmpAvert); to_cp1252(av);
            text(ns, X0 + 0.010f, Y0 + 0.069f, 0.013f, T_ATT, av);
        }
    }
    y = Y0 + 0.084f;
    quad(nq, X0 + 0.008f, y - 0.006f, X1 - 0.008f, y - 0.0048f, 0xFF646464UL);   /* 3.1 : séparateur */
    if (r->next >= 0) {
        fiche_line(r, r->next, a1, sizeof a1, a2, sizeof a2);
        { char *p = strstr(a2, "  ("); if (p) *p = 0; }
        snprintf(line, sizeof line, TR("A CHANGER : %s %s   %s%s%s", "TO CHANGE: %s %s   %s%s%s"),
                 r->next >= SL_F_GEARING ? TR("Transmission", "Gearing") : r->next >= SL_F_OFFSET ? TR("Autres", "Other") : r->next >= SL_F_SHOCK_SPRING ? TR("Amortisseur", "Shock") : TR("Fourche", "Fork"),
                 BD_LAB(r->next), strcmp(a1, "?") ? a1 : "", strcmp(a1, "?") ? " -> " : "", a2);
        to_cp1252(line);
        textb(ns, X0 + 0.010f, y, 0.018f, T_ATT, line);
    } else textb(ns, X0 + 0.010f, y, 0.018f, T_POS, TR("Rien d'urgent : teste une variante et compare le chrono", "Nothing urgent: try a variant and compare lap times"));
    y += 0.036f;
    {
        int any = 0;
        for (k = 0; k < SL_F_N; k++) if (is_edit(k) && g_known[k]) any = 1;
        if (any) text(ns, CA, y, 0.013f, T_SEC, TR("ACTUEL", "CURRENT"));
        text(ns, CN, y, 0.013f, T_SEC, any ? TR("NOUVEAU", "NEW") : TR("A FAIRE", "TO DO"));
    }
    y += 0.020f;
    for (k = 0; k < SL_F_N; k++) {
        unsigned long col;
        if (k == SL_F_FORK_SPRING)  { textb(ns, X0 + 0.010f, y, 0.016f, T_ACCENT, TR("FOURCHE", "FORK")); quad(nq, X0 + 0.010f, y + 0.0205f, X1 - 0.008f, y + 0.0214f, 0x60646464UL); y += 0.024f; }
        if (k == SL_F_SHOCK_SPRING) { y += 0.006f; textb(ns, X0 + 0.010f, y, 0.016f, T_ACCENT, TR("AMORTISSEUR", "SHOCK")); quad(nq, X0 + 0.010f, y + 0.0205f, X1 - 0.008f, y + 0.0214f, 0x60646464UL); y += 0.024f; }
        if (k == SL_F_OFFSET)       { y += 0.006f; textb(ns, X0 + 0.010f, y, 0.016f, T_ACCENT, TR("AUTRES", "OTHER")); quad(nq, X0 + 0.010f, y + 0.0205f, X1 - 0.008f, y + 0.0214f, 0x60646464UL); y += 0.024f; }
        if (k == SL_F_GEARING)      { y += 0.006f; textb(ns, X0 + 0.010f, y, 0.016f, T_ACCENT, TR("TRANSMISSION", "GEARING")); quad(nq, X0 + 0.010f, y + 0.0205f, X1 - 0.008f, y + 0.0214f, 0x60646464UL); y += 0.024f; }
        fiche_line(r, k, a1, sizeof a1, a2, sizeof a2);
        if (!strcmp(a1, "?")) a1[0] = 0;                  /* valeur inconnue : on n'affiche rien */
        to_cp1252(a2);
        if (g_page == 1 && k == g_selLine && is_edit(k)) {     /* ligne en cours de correction */
            char t[56];
            quad(nq, X0 + 0.004f, y - 0.003f, X1 - 0.004f, y + 0.0195f, 0x40FFFFFFUL);
            snprintf(t, sizeof t, "< %s >", a1);
            snprintf(a1, sizeof a1, "%s", t);
        }
        col = k == r->next ? T_ATT : r->kind[k] ? (r->fieldPrio[k] > 10 ? T_ATT : T_SEC) : 0xFF8C8C8CUL;
        snprintf(line, sizeof line, "%s %s", k == r->next ? ">" : " ", BD_LAB(k));
        if (k == r->next) textb(ns, X0 + 0.012f, y, 0.0155f, col, line); else text(ns, X0 + 0.012f, y, 0.0155f, col, line);
        text(ns, CA, y, 0.0155f, r->kind[k] ? col : T_SEC, a1);
        text(ns, CN, y, 0.0155f, col, a2);
        y += 0.0225f;
    }
}


/* ================= MENU (une seule touche, comme le menu Moteur) ================= */
enum { M_FICHE, M_TEST, M_VALEURS, M_AV, M_AR, M_MOTO, M_PISTE, M_AUTO, M_AUTO_PISTE, M_PANNEAU, M_FICHEAPRES, M_FILTRE, M_LANGUE, M_TOUCHE, M_N };
static const float MX0 = 0.30f, MX1 = 0.70f, MY0 = 0.10f, M_TITRE = 0.050f, M_LIGNE = 0.031f, M_SECT = 0.030f, M_CTRL = 0.165f;

static int  menu_section_at(int e) { return e == M_FICHE ? 0 : e == M_AV ? 1 : e == M_AUTO ? 2 : -1; }
static float menu_y(int e) {
    float y = MY0 + M_TITRE + 0.034f;
    int i;
    for (i = 0; i <= e; i++) { if (menu_section_at(i) >= 0) y += M_SECT; if (i < e) y += M_LIGNE; }
    return y;
}
static float menu_bottom(void) { return menu_y(M_N - 1) + M_LIGNE + 0.040f; }

static void ini_opt(const char *key, const char *val) {
    char ini[MAX_PATH];
    snprintf(ini, sizeof ini, "%sconfig.ini", g_dir);
    WritePrivateProfileStringA("options", key, val, ini);
}
static void toast(const char *msg) { snprintf(g_toast, sizeof g_toast, "%s", msg); g_toastUntil = GetTickCount() + 2500; }
static void set_auto(int on) {
    g_autoStp = on;
    ini_opt("reglage_auto", on ? "1" : "0");
    if (!on) { g_autoMsg[0] = 0; g_autoName[0] = 0; }
}

static void menu_act(int e, int sens) {
    switch (e) {
    case M_FICHE:   g_menu = 0; g_page = 3; g_ficheUntil = 0; break;
    case M_TEST:
        if (g_onTrack) { g_reqNewTest = 1; g_menu = 0; toast(TR("Test termine : nouveau test lance", "Test finished: new test started")); }
        break;
    case M_VALEURS: g_menu = 0; g_page = 1; g_ficheUntil = 0; break;
    case M_AV: case M_AR: case M_MOTO: { int q = e - M_AV; g_feel[q] = (g_feel[q] + (sens > 0 ? 1 : 3)) % 4; break; }
    case M_PISTE:   g_profile = (g_profile + (sens > 0 ? 1 : 4)) % 5; profile_save(); break;
    case M_AUTO:    set_auto(!g_autoStp); break;
    case M_AUTO_PISTE: g_autoPiste = !g_autoPiste; ini_opt("reglage_auto_piste", g_autoPiste ? "1" : "0"); break;
    case M_PANNEAU: g_overlay = !g_overlay; ini_opt("panneau", g_overlay ? "1" : "0"); break;
    case M_FICHEAPRES: g_ficheAfter = !g_ficheAfter; ini_opt("fiche_apres_test", g_ficheAfter ? "1" : "0"); break;
    case M_FILTRE:
        g_filtrerCommande = !g_filtrerCommande;
        ini_opt("filtrer_commandes_reduites", g_filtrerCommande ? "1" : "0");
        break;
    case M_LANGUE:  sl_lang = (sl_lang + (sens < 0 ? 5 : 1)) % 6; ini_opt("langue", SL_CODES_LANGUE[sl_lang]); break;
    case M_TOUCHE:  g_capture = 1; break;
    default: break;
    }
}

static const char *menu_label(int e) {
    switch (e) {
    case M_FICHE:   return TR("Fiche de reglage", "Setup sheet");
    case M_TEST:    return TR("Terminer le test", "Finish the test");
    case M_VALEURS: return TR("Valeurs exactes (facultatif)", "Exact values (optional)");
    case M_AV:      return TR("Avant (fourche)", "Front (fork)");
    case M_AR:      return TR("Arriere (amortisseur)", "Rear (shock)");
    case M_MOTO:    return TR("Moto", "Bike");
    case M_PISTE:   return TR("Type de piste", "Track type");
    case M_AUTO:    return TR("Creer les reglages _auto", "Create _auto setups");
    case M_AUTO_PISTE: return TR("Reglages _auto : pour cette piste seulement", "_auto setups: this track only");
    case M_PANNEAU: return TR("Panneau en direct", "Live panel");
    case M_FICHEAPRES: return TR("Fiche apres chaque test", "Sheet after each test");
    case M_FILTRE:  return TR("Exclure les essais avec bridage", "Exclude tests with limited controls");
    case M_LANGUE:  return "Langue / Language";
    case M_TOUCHE:  return TR("Touche de ce menu", "This menu's key");
    default: return "";
    }
}
/* valeur affichée ; *btn = 1 pour un bouton (pas de < >) */
static void menu_value(int e, char *o, size_t n, unsigned long *col, int *btn) {
    *col = C_WHITE; *btn = 0;
    switch (e) {
    case M_FICHE:   *btn = 1; {
#ifdef LAB_EMBEDDED
        const char *nt = Lab_NomToucheFiche[0] ? Lab_NomToucheFiche : NULL;
#else
        const char *nt = g_hotVoirFiche ? key_name(g_hotVoirFiche) : NULL;
#endif
        if (nt) snprintf(o, n, "%s  (%s)", TR("Voir", "Show"), nt); else snprintf(o, n, "%s", TR("Voir", "Show"));
    } break;
    case M_TEST:    *btn = 1; snprintf(o, n, "%s", g_onTrack ? TR("Terminer", "Finish") : "-"); break;
    case M_VALEURS: *btn = 1; snprintf(o, n, "%s", TR("Entrer", "Enter")); break;
    case M_AV: case M_AR: case M_MOTO: {
        int q = e - M_AV, v = g_feel[q];
        snprintf(o, n, "%s", v ? feel_txt(q, v) : TR("pas repondu", "no answer"));
        *col = !v ? C_GREY : (v == 2 || (q == 2 && v == 1)) ? C_GREEN : C_ORANGE;
        break; }
    case M_PISTE:   snprintf(o, n, "%s", profile_txt(g_profile)); break;
    case M_AUTO:    snprintf(o, n, "%s", g_autoStp ? TR("Oui", "Yes") : TR("Non", "No")); *col = g_autoStp ? C_GREEN : C_ORANGE; break;
    case M_AUTO_PISTE: snprintf(o, n, "%s", g_autoPiste ? TR("Oui", "Yes") : TR("Non", "No")); *col = g_autoPiste ? C_GREEN : C_WHITE; break;
    case M_PANNEAU: snprintf(o, n, "%s", g_overlay ? TR("Affiche", "Shown") : TR("Masque", "Hidden")); break;
    case M_FICHEAPRES: snprintf(o, n, "%s", g_ficheAfter ? TR("Oui", "Yes") : TR("Non", "No")); break;
    case M_FILTRE:  snprintf(o, n, "%s", g_filtrerCommande ? TR("Oui", "Yes") : TR("Non", "No")); break;
    case M_LANGUE:  snprintf(o, n, "%s", SL_NOMS_LANGUE[(sl_lang >= 0 && sl_lang < 6) ? sl_lang : 1]); break;
    case M_TOUCHE:  *btn = 1; if (g_capture) { snprintf(o, n, "%s", TR("Appuie...", "Press...")); *col = C_YELLOW; } else snprintf(o, n, "%s", key_name(g_hotFiche)); break;
    default: o[0] = 0; break;
    }
}

/* ---- clavier / souris ---- */
static int fg_game(void) { DWORD pid = 0; HWND h = GetForegroundWindow(); if (h) GetWindowThreadProcessId(h, &pid); return pid == GetCurrentProcessId(); }
static int kp(int vk) { return vk > 0 && vk < 256 && g_kCur[vk] && !g_kPrev[vk]; }
static int mods_down(void) { return g_kCur[VK_CONTROL] || g_kCur[VK_MENU] || g_kCur[VK_SHIFT]; }
static int mouse_pos(float *x, float *y) {   /* position dans la zone 16:9 du jeu (0..1) */
    HWND h = GetForegroundWindow(); POINT p; RECT rc; int w, hh, vx = 0, vy = 0, vw, vh;
    if (!h || !GetCursorPos(&p) || !ScreenToClient(h, &p) || !GetClientRect(h, &rc)) return 0;
    w = rc.right - rc.left; hh = rc.bottom - rc.top;
    if (w <= 0 || hh <= 0) return 0;
    vw = w; vh = hh;
    if (w * 9 > hh * 16) { vw = hh * 16 / 9; vx = (w - vw) / 2; } else if (w * 9 < hh * 16) { vh = w * 9 / 16; vy = (hh - vh) / 2; }
    *x = (float)(p.x - vx) / (float)vw; *y = (float)(p.y - vy) / (float)vh;
    return 1;
}
static int menu_hit(float mx, float my, int *left) {
    int e;
    *left = 0;
    if (mx < MX0 || mx > MX1) return -1;
    for (e = 0; e < M_N; e++) {
        float y = menu_y(e);
        if (my >= y && my < y + M_LIGNE) { float xc = MX1 - 0.010f - M_CTRL; *left = mx >= xc && mx < xc + M_CTRL * 0.3f; return e; }
    }
    return -1;
}

static void handle_input(void) {
    int vk, fg = fg_game();
    static float lastX = -1, lastY = -1;
    memcpy(g_kPrev, g_kCur, sizeof g_kCur);
    for (vk = 1; vk < 256; vk++) g_kCur[vk] = fg && (GetAsyncKeyState(vk) & 0x8000) ? 1 : 0;
    if (!fg) return;

    if (g_capture) {                      /* choix de la touche du menu */
        for (vk = 8; vk < 256; vk++) {
            if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || (vk >= VK_LSHIFT && vk <= VK_RMENU) || vk == VK_LWIN || vk == VK_RWIN || !kp(vk)) continue;
            if (vk == VK_ESCAPE) { g_capture = 0; return; }
            if (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_RETURN) continue;
            g_hotFiche = vk; g_capture = 0;
            { char b[8]; snprintf(b, sizeof b, "%d", vk); ini_opt("touche_menu", b); }
            return;
        }
        return;
    }
    /* 3.7.1 : touche directe de la fiche de réglage (5 par défaut, aussi 5 du pavé numérique) */
    if (g_hotVoirFiche && !mods_down() && (kp(g_hotVoirFiche) || (g_hotVoirFiche == 0x35 && kp(VK_NUMPAD5)))) {
        Lab_BasculerFiche();
        return;
    }
    if (kp(g_hotFiche) && !mods_down()) {
        if (g_page) { g_page = 0; g_menu = LAB_MENU_RETOUR; }          /* fiche ouverte depuis le menu : retour au menu */
        else { g_menu = !g_menu; g_ficheUntil = 0; }
        return;
    }
    /* raccourcis directs facultatifs (désactivés par défaut) */
    if (!mods_down()) {
        if (kp(g_hotToggle)) { g_overlay = !g_overlay; ini_opt("panneau", g_overlay ? "1" : "0"); }
        if (kp(g_hotTest) && g_onTrack) g_reqNewTest = 1;
        if (kp(g_hotAuto)) { set_auto(!g_autoStp); toast(g_autoStp ? TR("Reglages _auto : ACTIVES", "_auto setups: ON") : TR("Reglages _auto : DESACTIVES", "_auto setups: OFF")); }
    }
    if (g_menu) {
        float mx, my;
        if (kp(VK_ESCAPE)) { g_menu = 0; return; }
        if (kp(VK_UP))   g_menuSel = (g_menuSel + M_N - 1) % M_N;
        if (kp(VK_DOWN)) g_menuSel = (g_menuSel + 1) % M_N;
        if (kp(VK_RIGHT) || kp(VK_RETURN)) menu_act(g_menuSel, +1);
        else if (kp(VK_LEFT)) menu_act(g_menuSel, -1);
        if (mouse_pos(&mx, &my)) {
            int left, e = menu_hit(mx, my, &left);
            int moved = (mx != lastX || my != lastY);
            lastX = mx; lastY = my;
            if (e >= 0 && moved) g_menuSel = e;
            if (kp(VK_LBUTTON)) {
                if (mx >= MX1 - 0.035f && mx <= MX1 && my >= MY0 && my <= MY0 + M_TITRE) { g_menu = 0; return; }   /* croix */
                if (e >= 0) { g_menuSel = e; menu_act(e, left ? -1 : +1); }
            }
            if (kp(VK_RBUTTON) && e >= 0) menu_act(e, -1);
        }
        return;
    }
    if (g_page == 1) {                    /* valeurs exactes : flèches */
        if (kp(VK_ESCAPE)) { g_page = 0; g_menu = LAB_MENU_RETOUR; return; }
        if (kp(VK_UP))   do g_selLine = (g_selLine + SL_F_N - 1) % SL_F_N; while (!is_edit(g_selLine));
        if (kp(VK_DOWN)) do g_selLine = (g_selLine + 1) % SL_F_N; while (!is_edit(g_selLine));
        if (kp(VK_LEFT))  Lab_BaseStep(g_selLine, -1);
        if (kp(VK_RIGHT)) Lab_BaseStep(g_selLine, +1);
    } else if (g_page == 3) {
        if (kp(VK_ESCAPE)) { g_page = 0; g_menu = LAB_MENU_RETOUR; }
    } else if (GetTickCount() < g_ficheUntil && kp(VK_ESCAPE)) g_ficheUntil = 0;
}

static void draw_menu(int *nq, int *ns) {
    char v[64], line[200];
    unsigned long col;
    int e, btn;
    float yb = menu_bottom(), mx, my;
    const float xc = MX1 - 0.010f - M_CTRL;
    quad(nq, MX0, MY0, MX1, yb, 0xEB000000UL);
    /* bandeau de titre */
    text(ns, MX0 + 0.012f, MY0 + 0.010f, 0.030f, C_WHITE, "SETUPPILOT MX");
    textj(ns, MX1 - 0.045f, MY0 + 0.019f, 0.014f, C_GREY, TR("Tu roules, il regle.", "Ride. It tunes."), 2);
    textj(ns, MX1 - 0.014f, MY0 + 0.014f, 0.022f, C_GREY, "X", 2);
    quad(nq, MX0, MY0 + M_TITRE, MX1, MY0 + M_TITRE + 0.0015f, 0xFF646464UL);
    /* ligne d'état : dernier verdict / réglage prêt */
    if (g_autoMsg[0]) snprintf(line, sizeof line, "%s", g_autoMsg);
    else if (g_cmpMsg[0]) snprintf(line, sizeof line, "%s", g_cmpMsg);
    else snprintf(line, sizeof line, TR("Test %d en cours (%s)", "Test %d running (%s)"), g_testNum, disp_name());
    to_cp1252(line);
    if (strlen(line) > 74) strcpy(line + 71, "...");          /* reste dans la fenêtre */
    text(ns, MX0 + 0.012f, MY0 + M_TITRE + 0.010f, 0.0145f, g_autoMsg[0] ? C_GREEN : g_cmpMsg[0] ? (g_cmpCol ? g_cmpCol : C_GREY) : C_GREY, line);
    /* sections */
    for (e = 0; e < M_N; e++) {
        int sct = menu_section_at(e);
        if (sct >= 0) {
            static const char *fr[3] = { "TEST", "RESSENTI DU TEST EN COURS", "OPTIONS" };
            static const char *en[3] = { "TEST", "RIDER FEEL (CURRENT TEST)", "OPTIONS" };
            text(ns, MX0 + 0.012f, menu_y(e) - M_SECT + 0.008f, 0.0145f, 0xFF8C8C8CUL, sl_tr(fr[sct], en[sct]));
        }
    }
    for (e = 0; e < M_N; e++) {
        float y = menu_y(e), yt = y + (M_LIGNE - 0.018f) / 2.0f;
        int sel = e == g_menuSel;
        if (sel) quad(nq, MX0 + 0.004f, y, MX1 - 0.004f, y + M_LIGNE, 0x22FFFFFFUL);
        text(ns, MX0 + 0.012f, yt, 0.018f, sel ? C_WHITE : 0xFFBEBEBEUL, menu_label(e));
        menu_value(e, v, sizeof v, &col, &btn);
        quad(nq, xc, y + 0.004f, xc + M_CTRL, y + M_LIGNE - 0.004f, btn ? (sel ? 0x55FFFFFFUL : 0x30FFFFFFUL) : (sel ? 0x1AFFFFFFUL : 0x0DFFFFFFUL));
        if (!btn) {
            text(ns, xc + 0.006f, yt, 0.018f, sel ? C_YELLOW : 0xFF8C8C8CUL, "<");
            textj(ns, xc + M_CTRL - 0.006f, yt, 0.018f, sel ? C_YELLOW : 0xFF8C8C8CUL, ">", 2);
        }
        textj(ns, xc + M_CTRL / 2.0f, yt, 0.017f, col, v, 1);
    }
    /* aide */
    if (g_capture) snprintf(line, sizeof line, "%s", TR("Appuie sur la nouvelle touche - Echap : annuler", "Press the new key - Esc: cancel"));
    else snprintf(line, sizeof line, TR("Fleches ou souris : changer  -  %s ou Echap : fermer", "Arrows or mouse: change  -  %s or Esc: close"), key_name(g_hotFiche));
    textj(ns, (MX0 + MX1) / 2.0f, yb - 0.028f, 0.0135f, g_capture ? C_YELLOW : 0xFF8C8C8CUL, line, 1);
    /* pointeur de souris (sauf si MXBMRP3 dessine déjà le sien) */
    if (mouse_pos(&mx, &my) && !GetModuleHandleA("mxbmrp3.dlo") && mx >= 0 && mx <= 1 && my >= 0 && my <= 1) {
        quad(nq, mx, my, mx + 0.009f, my + 0.016f, 0xFF000000UL);
        quad(nq, mx + 0.0015f, my + 0.0025f, mx + 0.0075f, my + 0.0135f, C_WHITE);
    }
}

EXPORT void Draw(int _iState, int *_piNumQuads, void **_ppQuad, int *_piNumString, void **_ppString) {
    int nq = 0, ns = 0, w, i;
    char line[100];
    const float X0 = 0.745f, X1 = 0.995f, Y0 = 0.08f;
    const float BT = Y0 + 0.08f, BB = Y0 + 0.30f, BH = BB - BT;

    handle_input();

    *_piNumQuads = 0; *_piNumString = 0;
    if (_iState != 0 || !g_onTrack) return;
    if (GetTickCount() < g_toastUntil) {  /* bandeau F5, visible même panneau caché */
        quad(&nq, 0.35f, 0.02f, 0.65f, 0.065f, 0xE0101010UL);
        text(&ns, 0.36f, 0.032f, 0.018f, g_autoStp ? C_GREEN : C_ORANGE, g_toast);
    }
    if (g_menu) { draw_menu(&nq, &ns); goto done; }
    if (g_page == 1 || g_page == 3 || GetTickCount() < g_ficheUntil) { draw_fiche(&nq, &ns); goto done; }
    if (!g_overlay) goto done;

    quad(&nq, X0, Y0, X1, Y0 + 0.47f, C_BG);
    text(&ns, X0 + 0.008f, Y0 + 0.008f, 0.022f, C_WHITE, "SETUPPILOT MX");
    snprintf(line, sizeof line, TR("Test %d  |  %s : menu  |  auto : %s", "Test %d  |  %s: menu  |  auto: %s"),
             g_testNum, LAB_NOM_TOUCHE, g_autoStp ? TR("oui", "on") : TR("non", "off"));
    text(&ns, X0 + 0.008f, Y0 + 0.040f, 0.014f, C_GREY, line);

    for (w = 0; w < 2; w++) {
        float bx0 = X0 + 0.012f + w * 0.040f, bx1 = bx0 + 0.026f;
        float c = g_liveC[w] > 1.0f ? 1.0f : g_liveC[w];
        float pk = g_peakC[w] > 1.0f ? 1.0f : g_peakC[w];
        float sy = BB - BH * g_cfg.sagTarget[w];
        unsigned long col = c < 0.75f ? C_GREEN : c < g_cfg.bottomThr ? C_ORANGE : C_RED;
        quad(&nq, bx0, BT, bx1, BB, C_BAR);
        quad(&nq, bx0, BB - BH * c, bx1, BB, col);
        quad(&nq, bx0 - 0.004f, sy - 0.0015f, bx1 + 0.004f, sy + 0.0015f, C_WHITE);       /* cible de sag */
        quad(&nq, bx0, BB - BH * pk - 0.002f, bx1, BB - BH * pk + 0.002f, C_YELLOW);       /* pic 3 s */
        text(&ns, bx0 + 0.004f, BB + 0.006f, 0.016f, C_WHITE, w ? TR("AR", "R") : TR("AV", "F"));
    }

    {
        float tx = X0 + 0.100f, ty = BT;
        char a[16], b[16];
        if (g_res.sagStatic[0] >= 0) { snprintf(a, sizeof a, "%.0f%%", g_res.sagStatic[0] * 100); snprintf(b, sizeof b, "%.0f%%", g_res.sagStatic[1] * 100); }
        else { snprintf(a, sizeof a, "--"); snprintf(b, sizeof b, "--"); }
        snprintf(line, sizeof line, TR("Sag    AV %-4s AR %s", "Sag    F %-4s  R %s"), a, b); text(&ns, tx, ty, 0.016f, C_WHITE, line);
        snprintf(line, sizeof line, TR("Max    AV %.0f%%  AR %.0f%%", "Max    F %.0f%%   R %.0f%%"), g_res.maxUse[0] * 100, g_res.maxUse[1] * 100); text(&ns, tx, ty + 0.030f, 0.016f, C_WHITE, line);
        snprintf(line, sizeof line, TR("Talon. AV %d    AR %d", "Bottom F %d     R %d"), g_res.bottoms[0], g_res.bottoms[1]); text(&ns, tx, ty + 0.060f, 0.016f, C_WHITE, line);
        snprintf(line, sizeof line, TR("Sauts  %d", "Jumps  %d"), g_res.landings); text(&ns, tx, ty + 0.090f, 0.016f, C_WHITE, line);
        if (g_res.score >= 0) { snprintf(line, sizeof line, "Score  %.0f/100", g_res.score); text(&ns, tx, ty + 0.130f, 0.020f, C_YELLOW, line); }
        else text(&ns, tx, ty + 0.130f, 0.016f, C_GREY, TR("Analyse...", "Analysing..."));
    }

    if (g_msgUntil > g_lastT) text(&ns, X0 + 0.008f, BB + 0.040f, 0.015f, C_YELLOW, g_msg);
    else {
        int row = 0;
        if (g_res.next >= 0) {
            snprintf(line, sizeof line, TR("PROCHAIN TEST: %s %s", "NEXT TEST: %s %s"), grp_name(g_res.next), BD_LAB(g_res.next));
            text(&ns, X0 + 0.008f, BB + 0.040f, 0.015f, C_YELLOW, line);
            {
                char a1[48], a2[96], *p;
                fiche_line(&g_res, g_res.next, a1, sizeof a1, a2, sizeof a2);
                if ((p = strstr(a2, "  (")) != NULL) *p = 0;
                if (strcmp(a1, "?")) snprintf(line, sizeof line, "  %s -> %s", a1, a2);
                else snprintf(line, sizeof line, "  %s", a2);
                to_cp1252(line);
            }
            text(&ns, X0 + 0.008f, BB + 0.064f, 0.015f, C_YELLOW, line);
            row = 2;
        }
        if (g_etatMeca & 7) {   /* Bêta 3.3 : fourche ou jante abîmée : le dire avant les conseils */
            snprintf(line, sizeof line, "%s", TR("Repare fourche/jante avant de regler", "Repair fork/rim before tuning"));
            to_cp1252(line);
            text(&ns, X0 + 0.008f, BB + 0.040f + row * 0.026f + (row >= 2 ? 0.008f : 0), 0.015f, C_RED, line);
            row++;
        }
        for (i = 0; i < g_res.nReco && row < 4; i++, row++) {
            unsigned long col = g_res.recoSeverity[i] >= 3 ? C_RED : g_res.recoSeverity[i] == 2 ? C_ORANGE : C_GREEN;
            text(&ns, X0 + 0.008f, BB + 0.040f + row * 0.026f + (row >= 2 ? 0.008f : 0), 0.015f, col, g_res.recoShort[i]);
        }
    }

done:
    *_piNumQuads = nq; *_ppQuad = g_q;
    *_piNumString = ns; *_ppString = g_s;
}

/* ---- commandes du menu de MXB Garage ---- */
int  Lab_GetOverlay(void) { return g_overlay; }
void Lab_SetOverlay(int on) { g_overlay = on ? 1 : 0; }
/* 3.8 : afficher / cacher la fiche de réglage (touche réglable dans le plugin, onglet COMMANDES) */
void Lab_BasculerFiche(void) {
    /* RC7 : la fiche affichée toute seule (après un test, en sortant du stand) ou la page des valeurs
     * se ferment aussi avec cette touche ; avant, le 1er appui la gardait ouverte au lieu de la fermer. */
    if (g_page != 0 || GetTickCount() < g_ficheUntil) { g_page = 0; g_ficheUntil = 0; }
    else { g_menu = 0; g_page = 3; g_ficheUntil = 0; }
}
void Lab_ToggleFiche(void) { if (g_page) g_page = 0; else g_menu = !g_menu; g_ficheUntil = 0; }
int  Lab_FicheVisible(void) { return g_menu || g_page != 0 || GetTickCount() < g_ficheUntil; }
void Lab_NewTest(void) { if (g_onTrack) g_reqNewTest = 1; }

/* ---- page « Réglage de base » du menu ---- */
int  Lab_BaseCount(void) { return SL_NB_EDIT; }
int  Lab_BaseGroup(int i) { return i >= SL_F_OFFSET ? 2 : i >= SL_F_SHOCK_SPRING ? 1 : 0; }
const char *Lab_BaseLabel(int i) { return (i >= 0 && i < SL_F_N) ? BD[i].lab : ""; }
void Lab_BaseValueText(int i, char *buf, int n) { if (is_edit(i) && !g_known[i]) snprintf(buf, (size_t)n, "?"); else if (is_edit(i)) fmt_val(i, g_base[i], buf, (size_t)n); else if (n) buf[0] = 0; }
void Lab_BaseStep(int i, int sens) {
    if (!is_edit(i) || !g_baseName[0]) return;
    if (!g_known[i]) { g_known[i] = 1; g_base[i] = BD[i].def; }   /* 1er appui : part d'une valeur type */
    else g_base[i] = clampv(i, g_base[i] + sens * BD[i].step);
    if (BD[i].dec == 1) g_base[i] = (float)((int)(g_base[i] * 10.0f + (g_base[i] >= 0 ? 0.5f : -0.5f))) / 10.0f;
    base_save();
    calib_learn(i, g_base[i]);
    g_baseMsg[0] = 0;
}
const char *Lab_BaseSetupName(void) { return g_baseName[0] ? g_baseName : TR("(pas encore en piste)", "(not on track yet)"); }

/* ---- onglet SUSPENSIONS du menu commun (MXB Engine & Tyre Damage) ----
 * Mêmes lignes que l'ancien menu F2, sauf la langue et la touche (réglées par le menu commun). */
int  Lab_MenuCount(void) { return M_LANGUE; }          /* M_FICHE .. M_FILTRE */
int  Lab_MenuSection(int e) { return menu_section_at(e); }
const char *Lab_MenuLabel(int e) { return menu_label(e); }
void Lab_MenuValue(int e, char *o, int n, unsigned long *col, int *btn) { menu_value(e, o, (size_t)n, col, btn); to_cp1252(o); }
/* renvoie 1 si la fiche ou la page des valeurs s'ouvre : le menu commun doit se fermer */
int  Lab_MenuAct(int e, int sens) { menu_act(e, sens); return g_page != 0; }
void Lab_StatusText(char *o, int n, unsigned long *col) {
    if (g_autoMsg[0]) { snprintf(o, (size_t)n, "%s", g_autoMsg); *col = C_GREEN; }
    else if (g_cmpMsg[0]) { snprintf(o, (size_t)n, "%s%s", g_cmpAvert[0] ? "(!) " : "", g_cmpMsg); *col = g_cmpAvert[0] ? C_ORANGE : (g_cmpCol ? g_cmpCol : C_GREY); }
    else if (g_onTrack && (g_minGaz < 0.995f || g_minFrein < 0.995f)) {
        snprintf(o, (size_t)n, TR("Gaz / frein avant min. : %.0f %% / %.0f %%", "Min. throttle / front brake: %.0f %% / %.0f %%"),
                 100.0f * g_minGaz, 100.0f * g_minFrein);
        *col = C_ORANGE;
    }
    else { snprintf(o, (size_t)n, TR("Test %d en cours (%s)", "Test %d running (%s)"), g_testNum, disp_name()); *col = C_GREY; }
    to_cp1252(o);
}
void Lab_SetLang(int anglais) { sl_lang = anglais ? 1 : 0; }
/* 3.7 : langue complète du plugin (0 fr, 1 en, 2 es, 3 it, 4 de, 5 pt) */
void Lab_SetLangue(int langue) { sl_lang = (langue >= 0 && langue <= 5) ? langue : 1; }
void Lab_SetTheme(unsigned long fond, unsigned long accent, unsigned long positif, unsigned long attention, unsigned long negatif, unsigned long secondaire) {
    T_FOND = fond; T_ACCENT = accent; T_POS = positif; T_ATT = attention; T_NEG = negatif; T_SEC = secondaire;
}

#ifdef SL_HARNESS
/* banc d'écrans uniquement (jamais compilé dans le plugin) : affiche un verdict et son avertissement */
void Lab_TestAvert(const char *cmp, const char *av) {
    snprintf(g_cmpMsg, sizeof g_cmpMsg, "%s", cmp); snprintf(g_cmpAvert, sizeof g_cmpAvert, "%s", av); g_cmpCol = C_ORANGE;
}
#endif
