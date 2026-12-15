// Banc de tests local, sans MX Bikes. Win32 INI et SetupPilot simules.
// g++ -std=c++17 -fexec-charset=CP1252 -Iapercu/shim apercu/test_alpha2.cpp src/degats.cpp -o /tmp/test_mxb && /tmp/test_mxb
#define MXB_SHIM_INI_TEST
#include "shim/windows.h"
#include <chrono>
ULONGLONG g_fakeTick=100000; bool g_keys[256]{}; float g_mx=0.95f,g_my=0.95f;
#include "../src/casse.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>
#include <limits>
extern "C" {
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
}

// Banc d'équilibrage (3.3) : une heure de roulage simulée, pilotage normal, réglages Normal.
// Mesure l'usure de chaque pièce, les crédits gagnés et le coût d'entretien à l'heure.
struct Resultat { double usure[NB_PIECES] = {}; int gains = 0; double km = 0; int tours = 0; bool moteurCasse = false; };
static Resultat rouler(float minutes, int moto, bool agressif)
{
    snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), moto == 450 ? "Equilibre YZ450F" : moto == 125 ? "Equilibre YZ125" : "Equilibre YZ250F");
    g_cylindree = devinerCylindree("", g_event.m_szBikeName); g_motoConnue = true; chargerMoto();
    g_cfg.actif = 1; g_cfg.economie = 1; g_cfg.modeCourse = 0; appliquerPrereglage(1);   // Simulation
    g_event.m_iLimiter = moto == 125 ? 12500 : 11500; g_event.m_iMaxRPM = g_event.m_iLimiter + 400; g_event.m_afEngineTemperatureAlarm[1] = 115;
    g_typeDetecte = devinerTypeMoteur(g_event.m_szCategory, g_event.m_szBikeName); appliquerProfil(); appliquerRenforts();
    g_enPiste = true; g_credits = 100000; RunStart();
    const int avant = g_saison.gains;
    SPluginsBikeData_t d{}; d.m_aiWheelMaterial[0] = d.m_aiWheelMaterial[1] = 1;
    d.m_fEngineTemperature = 92; d.m_fWaterTemperature = 85; g_tempsPrecedent = -1;
    double t = 1000.0, prochainTour = 1000.0 + 90.0; Resultat r;
    const float limite = static_cast<float>(g_event.m_iLimiter);
    const int ticks = static_cast<int>(minutes * 60.0f * 100.0f);
    for (int i = 0; i < ticks; ++i) {
        t += 0.01;
        const double c = fmod(t, 18.0);            // un « virage + ligne droite + saut » toutes les 18 s
        const bool freine = c > 13.5 && c < 15.0, air = c > 7.0 && c < 7.9;
        const bool atterrit = c >= 7.9 && c < 8.0;
        d.m_fThrottle = freine ? 0.0f : (c < 13.5 ? (agressif ? 1.0f : 0.85f) : 0.3f);
        d.m_fFrontBrake = freine ? (agressif ? 0.9f : 0.6f) : 0.0f; d.m_fRearBrake = freine ? 0.4f : 0.0f;
        const float monte = static_cast<float>(fmod(c, 4.5) / 4.5);
        d.m_iRPM = static_cast<int>(limite * (freine ? 0.55f : 0.62f + (agressif ? 0.40f : 0.32f) * monte));
        d.m_iGear = 3; d.m_fClutch = 0.0f;
        d.m_fSpeedometer = freine ? 10.0f : 18.0f; d.m_afWheelSpeed[0] = d.m_fSpeedometer; d.m_afWheelSpeed[1] = d.m_fSpeedometer * (d.m_fThrottle > 0.9f ? 1.04f : 1.0f);
        for (int w = 0; w < 2; ++w) {
            d.m_aiWheelMaterial[w] = air ? 0 : 1;
            d.m_afSuspVelocity[w] = atterrit ? (agressif ? 6.5f : 4.5f) : (freine && w == 0 ? 1.2f : 0.4f);
            d.m_afSuspLength[w] = 0.2f;
        }
        RunTelemetry(&d, sizeof(d), static_cast<float>(t), 0);
        if (t >= prochainTour) { SPluginsBikeLap_t l{}; l.m_iLapNum = ++r.tours; RunLap(&l, sizeof(l)); prochainTour += 90.0; }
    }
    char txt[64];
    for (int i = 0; i < NB_PIECES; ++i) {
        if (BITS_PIECES[i] == P_MOTEUR) { r.usure[i] = g_modele.usureMoteur(); continue; }
        if (BITS_PIECES[i] == P_PISTON) { r.usure[i] = 100.0 * g_heuresRevision / profilDe(typeMoteurEffectif()).heuresRevision; continue; }
        if (BITS_PIECES[i] == P_LIQUIDE) { r.usure[i] = 100.0 - g_refroid.niveau(); continue; }
        if (BITS_PIECES[i] == P_JANTE_AV || BITS_PIECES[i] == P_JANTE_AR) { r.usure[i] = g_roues.voile(BITS_PIECES[i] == P_JANTE_AR); continue; }
        if (BITS_PIECES[i] == P_ROULEMENTS) { r.usure[i] = std::max(g_roues.roulement(0), g_roues.roulement(1)); continue; }
        if (BITS_PIECES[i] == P_ECHAPPEMENT) { r.usure[i] = g_pot.cabosse(); continue; }
        if (BITS_PIECES[i] == P_RADIATEUR || BITS_PIECES[i] == P_RADIATEUR_D || BITS_PIECES[i] == P_GUIDON) { r.usure[i] = 0; continue; }
        etatPiece(i, txt, sizeof(txt));
        float v = 0; if (sscanf(txt, "%f", &v) == 1) r.usure[i] = v; else { const char* p = strpbrk(txt, "0123456789"); if (p) r.usure[i] = atof(p); }
    }
    r.gains = g_saison.gains - avant; r.km = g_bilan.distance / 1000.0; r.moteurCasse = g_modele.moteurCasse();
    RunStop();
    return r;
}
int main()
{
    int rc = 0; (void)rc;
    printf("Banc d'equilibrage MXB 3.3 : 60 min, preglage Simulation\n");
    for (int moto : {125, 250, 450}) for (bool agressif : {false, true}) {
        const Resultat r = rouler(60.0f, moto, agressif);
        double cout = 0;
        printf("\n== %d cc, pilotage %s : %.1f km, %d tours, %d credits gagnes%s\n", moto, agressif ? "agressif" : "normal", r.km, r.tours, r.gains, r.moteurCasse ? "  MOTEUR CASSE" : "");
        for (int i = 0; i < NB_PIECES; ++i) if (r.usure[i] > 0.05) {
            const double c = r.usure[i] / 100.0 * PRIX_PIECES[i];
            cout += c; printf("   %-28s %6.1f %%  -> %6.0f cr/h\n", NOMS_PIECES[0][i], r.usure[i], c);
        }
        const double rapport = 100.0 * cout / std::max(1, r.gains);
        printf("   cout d'entretien %.0f cr/h, gains %d cr/h, rapport %.0f %%\n", cout, r.gains, rapport);
        // Cible 3.3 : pilotage normal rentable (20 à 50 % des gains), pilotage abusif à perte
        if (agressif) { if (rapport < 80.0) { printf("ECHEC : pilotage abusif trop rentable\n"); return 1; } }
        else if (rapport < 20.0 || rapport > 50.0) { printf("ECHEC : entretien normal hors de la cible 20-50 %%\n"); return 1; }
    }
    {   // 3.3 : coût de l'affichage (HUD complet + menu ouvert), pour surveiller les performances
        g_cfg.afficherWidget = 1; g_cfg.engineVisible = g_cfg.rideVisible = g_cfg.alertVisible = 1; g_cfg.detailsMeca = 1;
        g_roues.chute(0, 0.8f); g_pot.chute(0.6f); g_refroid.restaurer(35.0f); g_chocs.percer(0, 50.0f);
        int nq, ns; void *q, *s;
        for (int menu = 0; menu < 2; ++menu) {
            g_menuOuvert = menu; if (menu) changerOnglet(ONGLET_HISTO);
            const auto t0 = std::chrono::steady_clock::now();
            g_enPiste = true;
            for (int i = 0; i < 3000; ++i) { g_fakeTick += 16; Draw(0, &nq, &q, &ns, &s); }
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 3000.0;
            printf("Affichage %s : %.1f us par image (%d rectangles, %d textes)\n", menu ? "menu HISTORIQUE" : "HUD complet", us, nq, ns);
            if (us > 2000.0) { printf("ECHEC : affichage trop lent\n"); return 1; }
        }
        g_menuOuvert = false;
    }
    printf("\nEQUILIBRE OK\n");
    return 0;
}
