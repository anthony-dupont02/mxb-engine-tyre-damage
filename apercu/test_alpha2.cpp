// Banc de tests local, sans MX Bikes. Win32 INI et SetupPilot simules.
// g++ -std=c++17 -fexec-charset=CP1252 -Iapercu/shim apercu/test_alpha2.cpp src/degats.cpp -o /tmp/test_mxb && /tmp/test_mxb
#define MXB_SHIM_INI_TEST
#include "shim/windows.h"
ULONGLONG g_fakeTick=100000; bool g_keys[256]{}; float g_mx=0.95f,g_my=0.95f;
#include "../src/casse.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>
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
static bool near(float a,float b){return std::fabs(a-b)<0.0011f;}
static void geom(float x,float y,float w,float h){
    const float e=0.0001f;
    for(int i=0;i<g_nq;++i)for(int j=0;j<4;++j){
        const auto& pt=g_quads[i].m_aafPos[j];
        assert(pt[0]>=x-e && pt[0]<=x+w+e && pt[1]>=y-e && pt[1]<=y+h+e);
    }
    for(int i=0;i<g_ns;++i){
        const auto& t=g_textes[i]; const float len=strlen(t.m_szString)*LARGEUR_CAR*t.m_fSize/TAILLE_POLICE;
        const float left=t.m_afPos[0]-(t.m_iJustify==2?len:t.m_iJustify==1?len/2:0);
        assert(left>=x-e && left+len<=x+w+e && t.m_afPos[1]>=y-e && t.m_afPos[1]+t.m_fSize<=y+h+e);
    }
}
int main(){
    strcpy(g_dossier,"MXB-test"); chargerReglages(); assert(g_langue==LANGUE_FR && !g_cfg.langueAuto);
    ecrireIniInt("general","langue",LANGUE_EN); chargerReglages(); assert(g_langue==LANGUE_EN);
    ecrireIniInt("widget","taille",1); ecrireIniInt("widget","opacite",6); ecrireIniFloat("widget","x",0.22f);
    snprintf(g_event.m_szBikeName,sizeof(g_event.m_szBikeName),"Bike A"); chargerMoto(); assert(g_cfg.taille==1 && g_cfg.opacite==6 && near(g_cfg.widgetX,0.22f));
    g_cfg.widgetX=0.34f;g_cfg.rideX=0.64f;g_cfg.alertY=0.44f;
    g_cfg.taille=4;g_cfg.rideSize=3;g_cfg.alertSize=0;g_cfg.rideOpacity=2;g_cfg.alertOpacity=9;g_cfg.rideVisible=0;
    g_modele.restaurer(37.0f,false,false); sauverMoto();
    snprintf(g_event.m_szBikeName,sizeof(g_event.m_szBikeName),"Bike B"); chargerMoto();
    assert(g_cfg.taille==1 && g_cfg.opacite==6 && near(g_cfg.widgetX,0.22f) && g_cfg.rideVisible==1 && g_cfg.rideSize==2 && near(g_cfg.rideX,0.02f));
    snprintf(g_event.m_szBikeName,sizeof(g_event.m_szBikeName),"Bike A"); chargerMoto();
    assert(g_cfg.taille==4 && g_cfg.rideSize==3 && g_cfg.alertSize==0 && g_cfg.rideOpacity==2 && g_cfg.alertOpacity==9 && !g_cfg.rideVisible);
    assert(near(g_cfg.widgetX,0.34f)&&near(g_cfg.rideX,0.64f)&&near(g_cfg.alertY,0.44f)&&near(g_modele.usureMoteur(),37));
    modifierElement(EL_RIDE_VISIBLE,1); assert(g_cfg.rideVisible);
    modifierElement(EL_RIDE_SIZE,1); assert(g_cfg.rideSize==4); modifierElement(EL_RIDE_SIZE,1); assert(g_cfg.rideSize==4);
    modifierElement(EL_ACCENT_R,1); assert(g_cfg.theme==5 && (g_cfg.accentPersonnalise&255UL)==255UL); // default red already max
    for(int i=0;i<NB_PREREGLAGES;++i){appliquerPrereglage(i);assert(prereglageActuel()==i);}
    appliquerPrereglage(2);assert(g_cfg.modeCourse&&g_cfg.dureeReparation==1);
    modifierElement(EL_PRESET,1);assert(prereglageActuel()==3); modifierElement(EL_PRESET,1);assert(prereglageActuel()==0);
    appliquerPrereglage(1);
    std::cout<<"OK: four presets, language, RGB, independent HUD and per-bike persistence (simulated INI).\n";
    MENU_X=0.16f; MENU_Y=0.06f; assert(MENU_Y+hauteurMenu()<1.0f);
    int seen[NB_LIGNES]{}; int menuChecks=0;
    for(int hu=0;hu<4;++hu){ const int h0=g_cfg.hudUnique; g_cfg.hudUnique=hu; assert(MENU_Y+hauteurMenu()<1.0f);   // 3.1 : lignes masquées selon la disposition
        for(int o=0;o<NB_ONGLETS;++o){ changerOnglet(o); for(int e=premiereLigne(o);e<finLignes(o);++e){ if(!ligneVisible(e)) continue;
            bool g2=false; assert(yElement(e)+MENU_LIGNE<yBoutons()); assert(elementSous((estTuile(e)?xTuile(e):xContenu())+0.02f,yElement(e)+MENU_LIGNE/2,g2)==e); } }
        g_cfg.hudUnique=h0; }
    for(int o=0;o<NB_ONGLETS;++o){
        changerOnglet(o); for(int e=premiereLigne(o);e<finLignes(o);++e){
            ++seen[e]; assert(ongletDe(e)==o); if(!ligneVisible(e)) continue; assert(yElement(e)+MENU_LIGNE<yBoutons());
            bool gauche=false; assert(elementSous((estTuile(e)?xTuile(e):xContenu())+0.02f,yElement(e)+MENU_LIGNE/2,gauche)==e);
            assert(elementSous(xFamille(0)+0.01f,yFamilles()+0.01f,gauche)==-1);   // 3.1 : les familles ne sont pas des lignes
        }
        bool gauche=false; assert(elementSous(xBouton(EL_REPARER)+0.01f,yBoutons()+MENU_BOUTON/2,gauche)==EL_REPARER);
        for(int lang=0;lang<NB_LANGUES;++lang)for(int eco=0;eco<2;++eco){
            g_langue=lang;g_cfg.economie=eco;g_nq=g_ns=0;
            dessinerMenu(0,0,false);geom(MENU_X,MENU_Y,MENU_L,hauteurMenu());++menuChecks;
        }
    }
    for(int e=0;e<NB_LIGNES;++e)assert(seen[e]==1);
    std::cout<<"OK: "<<menuChecks<<" menu variants, all rows and hitboxes, no off-window drawing.\n";
    g_vitesse=45;g_rpm=14000;g_rapport=6;g_tempMoteur=123;g_tempEau=115;g_gazTelemetry=1;
    g_cfg.rideX=g_cfg.rideY=g_cfg.alertX=g_cfg.alertY=0.99f;
    g_modele.restaurer(100,true,true);g_chocs.restaurer(50,50,0.05f);
    int hudChecks=0;
    for(int lang=0;lang<NB_LANGUES;++lang)for(int size=0;size<5;++size){
        g_langue=lang;g_cfg.rideSize=g_cfg.alertSize=size;
        g_nq=g_ns=0;dessinerCarteRide();auto r=geomModule(true);geom(r.x,r.y,r.w,r.h);assert(r.x+r.w<=1.0001f&&r.y+r.h<=1.0001f);++hudChecks;
        g_nq=g_ns=0;dessinerCarteAlertes();auto a=geomModule(false);geom(a.x,a.y,a.w,a.h);assert(a.x+a.w<=1.0001f&&a.y+a.h<=1.0001f&&g_ns==6);++hudChecks;
    }
    std::cout<<"OK: "<<hudChecks<<" HUD variants, 5 simultaneous alerts, no out-of-panel drawing.\nALL ALPHA 2 TESTS PASS\n";
}
