/* Module « réglages moto » (ex-MX Setup Lab) intégré à MXB Garage */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int  Lab_Startup(char *savePath);
void Lab_Shutdown(void);
void Lab_EventInit(void *data, int size);
void Lab_RunInit(void *data, int size);
void Lab_RunDeinit(void);
void Lab_RunLap(void *data, int size);
void Lab_RunTelemetry(void *data, int size, float time, float pos);
void Lab_Commandes(float gaz, float frein, float dt);
void Lab_Incident(float dt);   /* Bêta 3.1 */
void Lab_EtatMeca(int flags); /* Bêta 3.3 : 1 joints, 2 jante AV, 4 jante AR, 8 amortisseur chaud, 16 roulement */
void Lab_ContexteCommandes(float gaz, float frein);
void Lab_Draw(int state, int *nq, void **q, int *ns, void **s);
int  Lab_GetOverlay(void);
void Lab_SetOverlay(int on);
void Lab_ToggleFiche(void);
void Lab_BasculerFiche(void);   /* 3.8 : touche de la fiche de réglage */
int  Lab_FicheVisible(void);
void Lab_NewTest(void);
int  Lab_BaseCount(void);
int  Lab_BaseGroup(int i);
const char *Lab_BaseLabel(int i);
void Lab_BaseValueText(int i, char *buf, int n);
void Lab_BaseStep(int i, int sens);
const char *Lab_BaseSetupName(void);
#ifdef __cplusplus
}
#endif
/* onglet SUSPENSIONS du menu commun */
#ifdef __cplusplus
extern "C" {
#endif
extern char Lab_NomToucheMenu[48];
extern char Lab_NomToucheFiche[48];   /* 3.8 : "" = pas de touche */
void Lab_EventDeinit(void);
int  Lab_MenuCount(void);
int  Lab_MenuSection(int e);
const char *Lab_MenuLabel(int e);
void Lab_MenuValue(int e, char *o, int n, unsigned long *col, int *btn);
int  Lab_MenuAct(int e, int sens);
void Lab_StatusText(char *o, int n, unsigned long *col);
void Lab_SetLang(int anglais);
void Lab_SetLangue(int langue);   /* 3.7 : 0 fr, 1 en, 2 es, 3 it, 4 de, 5 pt */
/* 3.1 : couleurs du style choisi dans E&TD (fond, accent, positif, attention, négatif, secondaire) */
void Lab_SetTheme(unsigned long fond, unsigned long accent, unsigned long positif, unsigned long attention, unsigned long negatif, unsigned long secondaire);
#ifdef __cplusplus
}
#endif
