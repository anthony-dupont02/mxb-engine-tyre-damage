#include "shim/windows.h"
ULONGLONG g_fakeTick = 100000; bool g_keys[256]; float g_mx = 0.95f, g_my = 0.95f;
#include "../src/casse.cpp"
char Lab_NomToucheMenu[48]{};
char Lab_NomToucheFiche[48]{};
void Lab_BasculerFiche(){}
int Lab_Startup(char*) {return 0;}
void Lab_Shutdown(){}
void Lab_EventInit(void*,int){}
void Lab_EventDeinit(){}
void Lab_RunInit(void*,int){}
void Lab_RunDeinit(){}
void Lab_RunLap(void*,int){}
void Lab_RunTelemetry(void*,int,float,float){}
void Lab_Commandes(float,float,float){}
void Lab_Incident(float){}
void Lab_EtatMeca(int){}
void Lab_ContexteCommandes(float,float){}
void Lab_Draw(int,int* nq,void** q,int* ns,void** s){*nq=*ns=0;*q=*s=nullptr;}
int Lab_MenuCount(){return NB_SUSP;}
const char* Lab_MenuLabel(int){return "SetupPilot option";}
void Lab_MenuValue(int,char* b,int n,unsigned long* c,int* btn){snprintf(b,n,"Normal");*c=PRIMAIRE;*btn=0;}
int Lab_MenuAct(int,int){return 0;}
void Lab_StatusText(char* b,int n,unsigned long* c){snprintf(b,n,"SetupPilot test");*c=PRIMAIRE;}
void Lab_SetLang(int){}
void Lab_SetLangue(int){}
void Lab_SetTheme(unsigned long,unsigned long,unsigned long,unsigned long,unsigned long,unsigned long){}
#include <string>
static void dump(const std::string& nom) {
    int nq, ns; void *pq, *ps; Draw(0, &nq, &pq, &ns, &ps);
    FILE* f = fopen(nom.c_str(), "w");
    for (int i = 0; i < nq; ++i) { auto& q = g_quads[i]; fprintf(f, "Q %f %f %f %f %d %08lx\n", q.m_aafPos[0][0], q.m_aafPos[0][1], q.m_aafPos[2][0], q.m_aafPos[2][1], q.m_iSprite, q.m_ulColor); }
    for (int i = 0; i < ns; ++i) { auto& s = g_textes[i]; std::string t; for (const char* p = s.m_szString; *p; ++p) { unsigned char c = *p; if (c < 0x80) t += c; else if (c == 0xB7) t += "\xC2\xB7"; else { t += char(0xC0 | (c >> 6)); t += char(0x80 | (c & 0x3F)); } }
        fprintf(f, "S %f %f %f %d %d %08lx %s\n", s.m_afPos[0], s.m_afPos[1], s.m_fSize, s.m_iJustify, s.m_iFont, s.m_ulColor, t.c_str()); }
    fprintf(f, "N %d %d\n", nq, ns);
    fclose(f);
}
int main() {
    Startup((char*)"/tmp/x");
    SPluginsBikeEvent_t ev{}; snprintf(ev.m_szBikeName, 100, "2023 Husqvarna TC 125 Factory Replica Edition Long Name"); snprintf(ev.m_szCategory, 100, "125 OEM");
    ev.m_iLimiter = 13000; EventInit(&ev, sizeof(ev));
    RunInit(nullptr, 0); RunStart(); g_fakeTick += 10000;
    const char* codes[6] = {"fr", "en", "es", "it", "de", "pt"};
    for (int lang = 0; lang < 6; ++lang) {
        g_langue = lang; std::string c = codes[lang];
        // Pire cas pour la largeur : valeurs les plus longues
        g_cfg.axeFrein = 5; g_cfg.axeGaz = 3; g_cfg.niveauFreins = 4; g_cfg.dureeReparation = 3; g_cfg.toucheReparation = {0x60, 7};
        g_cfg.vibrations = 2; g_cfg.sons = 2; g_cfg.chutes = 1; g_cfg.niveauMoteur = 3; g_cfg.niveauPneus = 3; g_cfg.niveauEmbrayage = 3;
        g_menuOuvert = true; g_capture = -1;
        for (int o = 0; o < NB_ONGLETS; ++o) {
            changerOnglet(o);
            g_bilan.temps = 1234; g_bilan.distance = 23456; g_bilan.usureMoteur = 45.5f; g_bilan.receptionsDures = 123; g_bilan.chocMax = 12.3f;
            g_bilan.crevaisons = 2; g_bilan.chutes = 12; g_bilan.tempsRupteur = 123; g_bilan.surregimes = 12;
            g_bilan.nCourbe = 28; for (int k = 0; k < 28; ++k) { g_bilan.courbe[k] = 0.2f + 0.1f * (k % 7) + (k == 9 ? 2.0f : 0.0f); g_bilan.cause[k] = k == 9 ? 2 : (k % 5 == 0 ? 1 : 0); }   // 3.0 RC6
            dump("menu" + std::to_string(o) + "_" + c + ".txt");
        }
        // Atelier avec l'économie : pièces dans tous les états
        g_cfg.economie = 1; g_credits = 1234567; g_modele.restaurer(63.0f, true, false); g_freins.user(45.0f); g_embrayage.user(100.0f);
        g_commandes = P_PNEU_AV; g_piecesEnCours = P_FREINS; changerOnglet(ONGLET_ATELIER); dump("atelier_" + c + ".txt");
        g_cfg.modeCourse = 1; g_modele.casserMoteur(); g_commandes = 0; g_piecesEnCours = 0; g_credits = 10; changerOnglet(ONGLET_ATELIER); dump("atelier2_" + c + ".txt");
        changerOnglet(ONGLET_BILAN); g_bilan.creditsGagnes = 12345; dump("bilaneco_" + c + ".txt");
        g_heuresRevision = 50; changerOnglet(ONGLET_ATELIER); g_modele.restaurer(10, false, false); dump("atelier3_" + c + ".txt"); g_heuresRevision = 0;
        g_cfg.economie = 0; changerOnglet(ONGLET_ATELIER); dump("atelier4_" + c + ".txt"); g_cfg.economie = 1;
        g_cfg.modeCourse = 0; g_cfg.modeReparation = 0; changerOnglet(ONGLET_ATELIER); dump("atelier5_" + c + ".txt"); changerOnglet(1); dump("menu0c_" + c + ".txt");
        g_menuOuvert = false; g_modele.casserMoteur(); dump("casseeco2_" + c + ".txt"); g_cfg.modeReparation = 2;
        g_menuOuvert = false; g_modele.casserMoteur(); dump("casseeco_" + c + ".txt"); g_finMessage = 0; dump("widgeteco_" + c + ".txt");
        g_cfg.economie = 0; g_cfg.modeCourse = 0; g_modele.reparer(); g_freins.reparer(); g_embrayage.reparer(); g_menuOuvert = true;
        g_typeDetecte = MOTEUR_2T; g_cfg.typeMoteur = 0; changerOnglet(1); g_selection = EL_TYPE; dump("menu0b_" + c + ".txt");
        g_capture = EL_TOUCHE_MENU; changerOnglet(ONGLET_CARB); g_capture = EL_TOUCHE_MENU; dump("menu1b_" + c + ".txt"); g_capture = -1;
        g_cfg.niveauFreins = 1; g_cfg.niveauEmbrayage = 1;
        g_menuOuvert = false;
        // Widget : tout abîmé, moteur à 92 %
        g_modele.restaurer(92.0f, true, true);
        g_freins.user(85.0f); for (int i = 0; i < 900; ++i) g_freins.mettreAJour(1.0f, 20.0f, 0.01f);
        g_embrayage.user(60.0f); for (int i = 0; i < 900; ++i) g_embrayage.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f);
        g_fakeTick = 100000 + 250 * 4 * (lang + 1);   // clignotement visible
        g_finMessage = 0; dump("widget_" + c + ".txt");
        g_cfg.toucheReparation = {0x7B, 2}; dump("widgetF12_" + c + ".txt"); g_cfg.toucheReparation = {0x60, 7};
        // Tous les messages un par un
        const char* msgs[][2] = {{"PNEU AR CREVÉ (TEST)", "REAR FLAT (TEST)"}, {"PNEU AV CREVÉ (TEST)", "FRONT FLAT (TEST)"}, {"RÉVISION MOTEUR À FAIRE", "ENGINE SERVICE DUE"},
            {"LÈVE LE PIED !", "EASE OFF!"}, {"MOTEUR EN DANGER !", "ENGINE ABOUT TO BLOW!"}, {"EMBRAYAGE CHAUD", "CLUTCH OVERHEATING"}, {"EMBRAYAGE USÉ", "CLUTCH WORN"},
            {"FREINS CHAUDS", "BRAKES OVERHEATING"}, {"FREINS USÉS", "BRAKES WORN"}, {"MODE COURSE : AU STAND", "RACE MODE: PITS ONLY"}, {"RÉPARÉE AU STAND", "REPAIRED IN PITS"},
            {"PNEU AV CREVÉ !", "FRONT TYRE FLAT!"}, {"PNEU AR CREVÉ !", "REAR TYRE FLAT!"}, {"TOUCHE DÉJÀ UTILISÉE", "KEY ALREADY USED"}, {"RATÉS MOTEUR", "ENGINE MISFIRING"},
            {"MOTEUR FATIGUÉ", "ENGINE WORN"}, {"MOTO RÉPARÉE", "BIKE REPAIRED"}};
        int k = 0;
        for (auto& m : msgs) { afficherMessage(L(m[0], m[1]), ATTENTION, 3000); dump("msg" + std::to_string(k++) + "_" + c + ".txt"); }
        g_finMessage = 0;
        g_cfg.modeCourse = 0; g_reparationRestante = 0; reparerMaintenant("t"); g_reparationBouge = true; dump("rep1_" + c + ".txt");
        g_reparationBouge = false; dump("rep2_" + c + ".txt");
        g_reparationRestante = 0;
        // Moteur cassé : grand panneau
        g_modele.casserMoteur(); dump("casse_" + c + ".txt");
        // Panneau de fin de course
        g_finPanneauBilan = g_fakeTick + 5000; dump("bilan_" + c + ".txt"); g_finPanneauBilan = 0;
        g_modele.reparer(); g_freins.reparer(); g_embrayage.reparer(); g_cfg.dureeReparation = 0;
    }
}
