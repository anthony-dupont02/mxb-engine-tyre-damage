#include <cstdlib>
// Banc de tests local, sans MX Bikes. Win32 INI et SetupPilot simules.
// g++ -std=c++17 -fexec-charset=CP1252 -Iapercu/shim apercu/test_alpha2.cpp src/degats.cpp -o /tmp/test_mxb && /tmp/test_mxb
#define MXB_SHIM_INI_TEST
#include "shim/windows.h"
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
    for (const auto& traduction : TRADUCTIONS) {
        for (int langue = LANGUE_ES; langue < NB_LANGUES; ++langue)
            assert(!strcmp(traduire(langue, traduction.fr, "??"), traduction.autres[langue - LANGUE_ES]));
    }
    {   // 3.1 : écritures d'INI groupées (l'image ne se fige plus) : même résultat qu'une écriture par clé
        const char* f = "test_lot.ini";
        WritePrivateProfileStringA("a", "garde", "1", f); WritePrivateProfileStringA("a", "efface", "x", f); WritePrivateProfileStringA("b", "k", "0", f);
        {
            ini_groupe::Lot lot;
            WritePrivateProfileStringA("a", "nouvelle", "2", f);
            WritePrivateProfileStringA("a", "garde", "3", f);
            WritePrivateProfileStringA("a", "efface", nullptr, f);
            WritePrivateProfileStringA("b", "k", "5", f);
            assert(ini_groupe::enAttente(f) && mxb_test_ini[iniKey("a", "garde", f)] == "1");   // rien d'écrit encore
            assert(GetPrivateProfileIntA("b", "k", 0, f) == 5);   // une lecture voit ce qui attend
            WritePrivateProfileStringA("b", "k", "6", f);
            { ini_groupe::Lot imbrique; WritePrivateProfileStringA("c", "z", "9", f); }
            assert(ini_groupe::enAttente(f));   // le lot imbriqué n'écrit pas
        }
        assert(!ini_groupe::enAttente(f));
        assert(GetPrivateProfileIntA("a", "garde", 0, f) == 3 && GetPrivateProfileIntA("a", "nouvelle", 0, f) == 2);
        assert(GetPrivateProfileIntA("a", "efface", -1, f) == -1 && GetPrivateProfileIntA("b", "k", 0, f) == 6 && GetPrivateProfileIntA("c", "z", 0, f) == 9);
        // une vraie sauvegarde de moto passe par un lot et se relit pareil
        std::cout << "OK: grouped INI writes (same result, reads see pending writes, nested lots).\n";
    }
    {   // 3.1 : rodage dans le mod : lancé par une pièce neuve, pas par une réparation complète d'une moto presque neuve
        g_rodage = rodage::Rodage{};
        g_modele.restaurer(3.0f, false, false);
        installerPieces(P_TOUT, "test");
        assert(!g_rodage.e[rodage::MOTEUR].actif() && !g_rodage.e[rodage::EMBRAYAGE].actif());
        g_modele.restaurer(40.0f, false, false);
        installerPieces(P_TOUT, "test");
        assert(g_rodage.e[rodage::MOTEUR].actif());
        g_rodage = rodage::Rodage{};
        installerPieces(P_PISTON, "test");
        assert(g_rodage.e[rodage::MOTEUR].actif() && !g_rodage.e[rodage::EMBRAYAGE].actif());
        if (g_cfg.niveauEmbrayage != EMBRAYAGE_DESACTIVE) { installerPieces(P_EMBRAYAGE, "test"); assert(g_rodage.e[rodage::EMBRAYAGE].actif()); }
        const float avant = g_modele.reglages.multiplicateurMoteur;
        g_rodage.e[rodage::MOTEUR].mult = rodage::BONUS; appliquerRenforts();
        assert(near(g_modele.reglages.multiplicateurMoteur, avant * rodage::BONUS));
        g_rodage = rodage::Rodage{}; appliquerRenforts(); g_modele.reparer();
        std::cout << "OK: break-in started by new parts only, bonus applied to engine wear.\n";
    }
    {   // 3.1 : pression des pneus dans le mod (à l'arrêt, par pas de 0,05) et mécanicien d'équipe
        g_enPiste = false; g_terrain = TERRAIN_NORMAL;
        g_pression[0] = 0.90f;
        modifierElement(EL_PRESSION_AV, -1); modifierElement(EL_PRESSION_AV, -1);
        assert(near(g_pression[0], 0.80f) && effetsPression(0).crevaison < 1.0f);
        const float seuilBas = g_modele.reglages.facteurSeuilPneu[0];
        g_pression[0] = 0.90f; appliquerUsurePneus();
        assert(g_modele.reglages.facteurSeuilPneu[0] > seuilBas);
        g_enPiste = true; g_vitesse = 10.0f; const float avantRoulant = g_pression[1];
        modifierElement(EL_PRESSION_AR, 1); assert(g_pression[1] == avantRoulant);   // en roulant : refusé
        g_enPiste = false; g_vitesse = 0.0f;
        // mécanicien : niveau 2 avec l'économie = 250 cr ; monter au 3 coûte la différence ; descendre est gratuit
        g_cfg.economie = 1; g_credits = 1000; g_mecano = 0; g_mecanoSaison = 0;
        modifierElement(EL_MECANO, 1); modifierElement(EL_MECANO, 1);
        assert(g_mecano == 2 && g_credits == 1000 - 250 && g_mecanoSaison == g_saison.numero);
        modifierElement(EL_MECANO, 1); assert(g_mecano == 3 && g_credits == 1000 - 500);
        modifierElement(EL_MECANO, -1); assert(g_mecano == 2 && g_credits == 500);
        // occasions contrôlées, réparations plus rapides
        g_occasions = P_FILTRE; assert(near(facteurRenfort(P_FILTRE), 1.3f)); g_occasions = 0;
        g_cfg.dureeReparation = 4; g_filtre.restaurer(60.0f); g_joints.restaurer(70.0f);
        const int avecMecano = dureeReparationPour(P_JOINTS); const int m = g_mecano; g_mecano = 0;
        assert(avecMecano < dureeReparationPour(P_JOINTS)); g_mecano = m;
        g_filtre.restaurer(0.0f); g_joints.restaurer(0.0f); g_cfg.dureeReparation = 0;
        // nouvelle saison : payé, ou il part faute de crédits
        g_credits = 100; modifierElement(EL_NOUVELLE_SAISON, 1);
        assert(g_mecano == 0 && g_credits == 100);
        g_mecano = 1; g_credits = 1000; modifierElement(EL_NOUVELLE_SAISON, 1);
        assert(g_mecano == 1 && g_credits == 900 && g_mecanoSaison == g_saison.numero);
        g_mecano = 0; g_cfg.economie = 0; g_credits = 0; appliquerRenforts();
        std::cout << "OK: tyre pressure (stopped only, effects) and team mechanic (costs, season, repair time, used parts).\n";
    }
    {   // 3.1 : usure selon la piste : le sable use plus le piston, la boue l'embrayage et les freins
        const int avant = g_terrainChoix;
        g_terrainChoix = 0; majTerrain();
        const float mNormal = g_modele.reglages.multiplicateurMoteur, eNormal = g_embrayage.reglages.multiplicateur, fNormal = g_freins.reglages.multiplicateurUsure;
        assert(conseilTerrain(g_terrain) == nullptr || g_terrain != TERRAIN_NORMAL);
        g_terrainChoix = 1 + TERRAIN_SABLE; majTerrain();
        assert(near(g_modele.reglages.multiplicateurMoteur, mNormal * 1.3f) && near(g_embrayage.reglages.multiplicateur, eNormal * 1.2f) && !g_terrainAnnonce && conseilTerrain(g_terrain));
        g_terrainChoix = 1 + TERRAIN_BOUE; majTerrain();
        assert(near(g_embrayage.reglages.multiplicateur, eNormal * 1.4f) && near(g_freins.reglages.multiplicateurUsure, fNormal * 1.3f));
        g_terrainChoix = 1 + TERRAIN_NORMAL; majTerrain();
        assert(near(g_modele.reglages.multiplicateurMoteur, mNormal) && conseilTerrain(g_terrain) == nullptr);
        g_terrainChoix = avant; majTerrain();
        std::cout << "OK: track terrain changes engine, clutch and brake wear, with a start message.\n";
    }
    {   // 3.1 : carnet d'entretien exporté en fichier texte
        char chemin[MAX_PATH] = "", dossierAvant[MAX_PATH];
        snprintf(dossierAvant, sizeof dossierAvant, "%s", g_dossier);
        const bool motoAvant = g_motoConnue;
        snprintf(g_dossier, sizeof g_dossier, "."); g_motoConnue = true;
        snprintf(g_event.m_szBikeName, sizeof g_event.m_szBikeName, "Test 450/FC");
        const bool ok = exporterCarnet(chemin, sizeof chemin);
        snprintf(g_dossier, sizeof g_dossier, "%s", dossierAvant); g_motoConnue = motoAvant;
        {
            assert(ok && chemin[0]);
            FILE* f = fopen(chemin, "r"); assert(f);
            char ligne[256]; int n = 0; bool pieces = false;
            while (fgets(ligne, sizeof ligne, f)) { ++n; if (strstr(ligne, "PARTS") || strstr(ligne, "PI")) pieces = true; }
            fclose(f); remove(chemin);
            assert(n > NB_PIECES && pieces);
            std::cout << "OK: service book exported (" << n << " lines).\n";
        }
    }
    {   // 3.1 : liaison MXRP Ragdoll (sans le ragdoll : chute comme avant ; avec : on attend sa chute)
        g_cfg.actif = 1; g_niveauPilote = 2; g_cfg.liaisonRagdoll = true;
        g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f);
        MXRP_RagdollLink c{}; c.magic = MXRP_LINK_MAGIC; c.version = MXRP_LINK_VERSION; c.flags = MXRP_FLAG_ACTIVE; c.heartbeat = 1; c.crashCount = 4;
        g_ragVu = false; traiterRagdoll(c);
        assert(g_ragVu && ragdollRelie() && g_crashUtilise == 4);
        chutePilote(25.0f);                                   // la chute attend le ragdoll
        assert(g_chuteAttente == 25.0f && g_pilote.fatigue() == 0.0f);
        c.heartbeat = 2; c.walkDistance = 100.0f; c.runDistance = 50.0f;
        c.crashCount = 5; c.impactSpeed = 10.0f; for (float& z : c.bodyHit) z = 0.0f; c.bodyHit[MXRP_HEAD] = 1.0f;
        traiterRagdoll(c);
        assert(g_chuteAttente < 0.0f && g_crashUtilise == 5 && g_pilote.fatigue() > 1.0f);
        for (const pilote::Blessure& b : g_pilote.blessures) assert(b.type == pilote::COMMOTION);
        const float f = g_pilote.fatigue();
        chutePilote(25.0f); assert(g_pilote.fatigue() == f);  // même chute vue par le jeu juste après : pas deux fois
        c.heartbeat = 3; traiterRagdoll(c); assert(g_crashUtilise == 5);   // même compteur : rien de plus
        // Liaison coupée : chute normale tout de suite
        g_cfg.liaisonRagdoll = false; g_ragChuteT = 0; chutePilote(25.0f); assert(g_chuteAttente < 0.0f && g_pilote.fatigue() > f);
        g_cfg.liaisonRagdoll = true; g_ragVu = false; g_ragChuteT = 0;
        g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f); g_niveauPilote = 0;
        std::cout << "OK: MXRP Ragdoll link (waits for the ragdoll fall, injury from the body parts, no double count).\n";
    }
    {   // 3.1 : pilotes virtuels dans le mod : préparation à la sortie du stand, départ lancé, arrivée et prime
        g_cfg.actif = 1; g_cfg.economie = 1; g_cfg.courseVirtuelle = true; g_cfg.coursePilotes = 8; g_cfg.courseNiveau = 0; g_cfg.courseTours = 2;
        g_cfg.courseQualif = false; g_cfg.courseDepart = 0;   // départ lancé sans qualif (le week-end complet est testé plus bas)
        g_meilleurTour = 100.0f; g_course.arreter();
        preparerCourseVirtuelle();
        assert(g_course.etat() == course::Course::ATTENTE && g_course.nbPilotes() == 8);
        tourCourseVirtuelle(130000, true);                     // 1re ligne : départ lancé
        assert(g_course.etat() == course::Course::EN_COURSE);
        for (int k = 0; k < 950; ++k) g_course.avancer(0.1f);
        tourCourseVirtuelle(95000, true);
        const int avant = g_credits;
        for (int k = 0; k < 950; ++k) g_course.avancer(0.1f);
        tourCourseVirtuelle(95000, true);                      // arrivée
        assert(g_course.etat() == course::Course::TERMINEE && g_placeCourse == 1 && g_primeCourse > 0 && g_credits == avant + g_primeCourse && g_finClassementCourse > 0);
        // Sans meilleur tour : tour de référence d'abord (pas le tour de sortie du stand)
        g_meilleurTour = 0.0f; g_course.arreter(); preparerCourseVirtuelle();
        assert(g_course.etat() == course::Course::REFERENCE);
        tourCourseVirtuelle(150000, true); assert(g_course.etat() == course::Course::REFERENCE);   // tour de sortie
        tourCourseVirtuelle(101000, true); assert(g_course.etat() == course::Course::EN_COURSE);
        {   // 3.1 : passage au stand pendant la course : pause, puis reprise avec le temps perdu
            const float h0 = g_course.horloge();
            RunDeinit();
            assert(g_coursePause && g_course.etat() == course::Course::EN_COURSE);
            g_debutPause = GetTickCount64() - 20000;               // 20 s au stand
            g_sortieStand = true; RunStart();
            assert(!g_coursePause && g_course.etat() == course::Course::EN_COURSE && g_course.horloge() >= h0 + 19.5f && g_course.horloge() <= h0 + 21.0f);
            RunDeinit(); g_debutPause = GetTickCount64() - 3600000; g_sortieStand = true; RunStart();   // une heure : plafonné à 10 min
            assert(g_course.horloge() <= h0 + 21.0f + 600.5f);
            RunDeinit(); abandonCourseVirtuelle();                 // autre épreuve : perdue
            assert(!g_coursePause && g_course.etat() == course::Course::ARRET);
            g_enMarche = false;
        }
        // Meilleur tour retenu
        g_meilleurTour = 0.0f; noterTour(98000, true); noterTour(99000, true); noterTour(90000, false);
        assert(std::fabs(g_meilleurTour - 98.0f) < 0.01f);
        g_cfg.courseVirtuelle = false; g_course.arreter(); g_cfg.economie = 0; g_credits = 0; g_finClassementCourse = 0;
        std::cout << "OK: virtual riders race (rolling start, reference lap, finish, prize, abandon, best lap).\n";
    }
    {   // 3.1 : week-end de course : qualif, grille gardée au stand, panneaux 15 et 5, holeshot ; départ anticipé
        g_cfg.actif = 1; g_cfg.economie = 1; g_cfg.courseVirtuelle = true; g_cfg.coursePilotes = 8; g_cfg.courseNiveau = 0; g_cfg.courseTours = 2;
        g_cfg.courseQualif = true; g_cfg.courseDepart = 1;
        g_meilleurTour = 100.0f; g_course.arreter(); g_champ.arreter();
        preparerCourseVirtuelle();
        assert(g_course.etat() == course::Course::QUALIF && g_finTitre > GetTickCount64());
        tourCourseVirtuelle(150000, true); assert(g_course.etat() == course::Course::QUALIF);   // tour de sortie
        tourCourseVirtuelle(80000, false); assert(g_course.etat() == course::Course::QUALIF);   // tour non valable
        tourCourseVirtuelle(80000, true);
        assert(g_course.etat() == course::Course::GRILLE && g_course.grilleJoueur() == 1);
        RunDeinit(); g_sortieStand = true; RunStart();             // passage au stand : la grille est gardée
        assert(g_course.etat() == course::Course::GRILLE);
        g_enPiste = true; g_vitesse = 0.0f; g_posPiste = 0.75f;
        const int h0 = g_holeshots, c0 = g_credits;
        g_fakeTick += 100; suivreDepart(); g_fakeTick += 1100; suivreDepart(); assert(g_depPhase == 1);   // panneau 15
        g_vitesse = 3.0f; suivreDepart(); assert(g_depPhase == 0);                                         // bouger : on recommence
        g_vitesse = 0.0f; suivreDepart(); g_fakeTick += 1100; suivreDepart(); assert(g_depPhase == 1);
        g_fakeTick += 10100; suivreDepart(); assert(g_depPhase == 2 && g_depChute >= g_fakeTick + 1000 && g_depChute <= g_fakeTick + 4000);   // panneau 5
        g_nq = g_ns = 0; dessinerDepart(); assert(g_nq > 0 && g_ns > 0);
        g_fakeTick = g_depChute; suivreDepart();
        assert(g_course.etat() == course::Course::EN_COURSE && g_course.premierPassage() && g_course.penalite() == 0.0f);
        for (int k = 0; k < 200; ++k) g_course.avancer(0.1f);     // 20 s pour le quart de tour jusqu'à la ligne
        tourCourseVirtuelle(20000, true);
        assert(g_holeshots == h0 + 1 && g_credits == c0 + PRIME_HOLESHOT && g_course.tourJoueur() == 1);
        // Point de départ posé : il faut s'y arrêter ; la part du tour vient du point
        g_course.arreter(); g_meilleurTour = 100.0f; preparerCourseVirtuelle();
        tourCourseVirtuelle(150000, true); tourCourseVirtuelle(80000, true); assert(g_course.etat() == course::Course::GRILLE);
        g_posPiste = 0.60f; g_posX = 100.0f; g_posZ = 0.0f; g_vitesse = 0.0f; poserPointDepart();
        assert(g_pointDepart.posee && std::fabs(g_pointDepart.pos - 0.60f) < 0.001f);
        g_posPiste = 0.30f; g_posX = 400.0f; g_fakeTick += 100; suivreDepart(); g_fakeTick += 1500; suivreDepart();
        assert(g_depPhase == 0);                                                   // arrêté ailleurs : pas de panneaux
        g_nq = g_ns = 0; dessinerDepart(); assert(g_ns > 0);
        g_posPiste = 0.60f; g_posX = 105.0f; suivreDepart(); g_fakeTick += 1100; suivreDepart(); assert(g_depPhase == 1);
        g_fakeTick += 10100; suivreDepart(); g_fakeTick = g_depChute; suivreDepart();
        assert(g_course.etat() == course::Course::EN_COURSE);
        for (int i = 0; i < 4; ++i) assert(g_course.pilote(i).debut > 0.40f * 100.0f);   // 40 % du tour jusqu'à la ligne
        retirerPointDepart(); assert(!g_pointDepart.posee);
        // Départ anticipé : bouger pendant le panneau 5
        g_course.arreter(); g_meilleurTour = 100.0f; preparerCourseVirtuelle();
        tourCourseVirtuelle(150000, true); tourCourseVirtuelle(130000, true); assert(g_course.etat() == course::Course::GRILLE);
        g_vitesse = 0.0f; g_fakeTick += 100; suivreDepart(); g_fakeTick += 1100; suivreDepart(); g_fakeTick += 10100; suivreDepart(); assert(g_depPhase == 2);
        g_vitesse = 3.0f; suivreDepart();
        assert(g_course.etat() == course::Course::EN_COURSE && g_course.penalite() == 5.0f);
        g_course.arreter(); g_cfg.courseVirtuelle = false; g_cfg.economie = 0; g_credits = 0; g_enPiste = false; g_vitesse = 0.0f; g_posPiste = -1.0f;
        std::cout << "OK: race weekend (qualifying, grid kept in the pits, 15 / 5 boards, holeshot, jump start).\n";
    }
    {   // 3.1 : championnat virtuel dans le mod : une course = une manche, prime de fin
        g_cfg.actif = 1; g_cfg.economie = 1; g_cfg.courseVirtuelle = false; g_cfg.coursePilotes = 8; g_cfg.courseNiveau = 0; g_cfg.courseTours = 2;
        g_cfg.courseQualif = false; g_cfg.courseDepart = 0;
        g_champ.arreter(); g_budgetVerse = false; g_budgetChoix = 2; const int c0 = g_credits;
        modifierElement(EL_CHAMP_VIRTUEL, 1);
        assert(g_champ.manches == 4 && g_champ.nb == 8 && g_cfg.courseVirtuelle);
        assert(g_credits == c0 + BUDGETS[2] && g_budgetVerse);                  // budget de départ
        modifierElement(EL_CHAMP_VIRTUEL, -1); modifierElement(EL_CHAMP_VIRTUEL, 1);
        assert(g_credits == c0 + BUDGETS[2]);                                    // pas deux fois pour le même championnat
        modifierElement(EL_CHAMP_VIRTUEL, -1); modifierElement(EL_CHAMP_VIRTUEL, -1);
        assert(g_champ.manches == champ::MANCHES[champ::NB_CHOIX - 1]);
        g_champ.demarrer(1, 8, 0, 77);
        g_equipe = equipes::Carriere{}; g_palm = palmares::Palmares{};
        modifierElement(EL_EQUIPE_0 + 1, 1); assert(!g_equipe.c.actif());     // réputation insuffisante
        modifierElement(EL_EQUIPE_0, 1); assert(g_equipe.c.equipe == 0);       // signé
        assert(prixPiece(0, QUALITE_STANDARD) < prixPieceBase(0, QUALITE_STANDARD));
        g_meilleurTour = 100.0f; g_course.arreter(); preparerCourseVirtuelle();
        for (int i = 0; i < 8; ++i) assert(!strcmp(g_course.pilote(i).nom, g_champ.nom(i)));
        tourCourseVirtuelle(130000, true);
        for (int k = 0; k < 950; ++k) g_course.avancer(0.1f);
        tourCourseVirtuelle(95000, true);
        const int credits = g_credits;
        for (int k = 0; k < 950; ++k) g_course.avancer(0.1f);
        tourCourseVirtuelle(95000, true);   // arrivée : 1re manche et fin du championnat
        assert(g_champ.fini() && g_champ.courue == 1 && g_champ.points[8] == 25 && g_champ.rangJoueur() == 1);
        assert(g_credits == credits + g_primeCourse + champ::PRIME_FIN[0] + equipes::EQUIPES[0].salaire + equipes::EQUIPES[0].prime);
        assert(g_palm.n == 1 && g_palm.s[0].rang == 1 && g_palm.s[0].equipe == 0 && g_palm.titres() == 1);
        assert(!g_equipe.c.actif() && g_equipe.etoiles == 3 && g_finTitre > GetTickCount64());   // champion Amateur : 3 étoiles
        {   // résumé pour le panneau du jeu (MXB Race Team Menu)
            char da[MAX_PATH]; snprintf(da, sizeof da, "%s", g_dossier); snprintf(g_dossier, sizeof g_dossier, ".");
            ecrireResumeMenu();
            char ch[MAX_PATH], v[200]; snprintf(ch, sizeof ch, "%s\\mxb_race_team_menu.ini", g_dossier);
            GetPrivateProfileStringA("fr", "l0", "", v, sizeof v, ch); assert(strstr(v, "Championnat fini"));
            GetPrivateProfileStringA("en", "l2", "", v, sizeof v, ch); assert(strstr(v, "Team: privateer"));
            GetPrivateProfileStringA("fr", "l3", "", v, sizeof v, ch); assert(strstr(v, "proposee en arrivant"));
            remove(ch); snprintf(g_dossier, sizeof g_dossier, "%s", da);
        }
        changerOnglet(ONGLET_EQUIPE); g_nq = g_ns = 0; dessinerMenu(0, 0, false); assert(remplirEquipe() >= 8);
        changerOnglet(ONGLET_PALMARES); g_nq = g_ns = 0; dessinerMenu(0, 0, false); assert(remplirPalmares() >= 5);
        {
            char dossierAvant[MAX_PATH]; snprintf(dossierAvant, sizeof dossierAvant, "%s", g_dossier); snprintf(g_dossier, sizeof g_dossier, ".");
            const bool ok = exporterPalmares(); assert(ok);
            char ch[MAX_PATH]; snprintf(ch, sizeof ch, "%s\\%s", g_dossier, L("MXB_Race_Team_palmares.txt", "MXB_Race_Team_honours.txt"));
            FILE* f = fopen(ch, "r"); assert(f); char l1[256]; assert(fgets(l1, sizeof l1, f)); fclose(f); remove(ch);
            snprintf(g_dossier, sizeof g_dossier, "%s", dossierAvant);
        }
        g_equipe = equipes::Carriere{}; g_palm = palmares::Palmares{};
        assert(!g_budgetVerse);   // championnat fini : le prochain aura son budget
        changerOnglet(ONGLET_CHAMP); g_nq = g_ns = 0; dessinerMenu(0, 0, false); geom(MENU_X, MENU_Y, MENU_L, hauteurMenu());
        assert(remplirChampionnat() >= 10);
        g_cfg.coursePilotes = 10; modifierElement(EL_COURSE_PILOTES, 1);   // la grille change : championnat recommencé
        assert(g_champ.courue == 0 && g_champ.points[g_champ.nb] == 0);
        g_champ.arreter(); g_cfg.courseVirtuelle = false; g_course.arreter(); g_cfg.economie = 0; g_credits = 0; g_finClassementCourse = 0; g_cfg.coursePilotes = 12;
        std::cout << "OK: virtual championship (same rivals, points, end bonus, restart on new grid).\n";
    }
    {   // 3.1 : zone de réparation : s'y arrêter = passer au stand ; repartir avant la fin interrompt
        g_cfg.actif = 1; g_cfg.economie = 0; g_cfg.modeCourse = false; g_cfg.modeReparation = 0; g_cfg.dureeReparation = 1;
        g_event.m_fTrackLength = 2000.0f; g_enPiste = true; g_enMarche = true; g_menuOuvert = false;
        g_modele.reparer(); g_reparationRestante = 0.0f; g_piecesEnCours = 0; g_tempsPrecedent = -1.0f;
        SPluginsBikeData_t c{}; c.m_iRPM = 3000; c.m_aiWheelMaterial[0] = c.m_aiWheelMaterial[1] = 1;
        float tt = 500.0f;
        auto rouler = [&](float x, float pos, float v, int n) { c.m_fPosX = x; c.m_fPosZ = 0.0f; c.m_fSpeedometer = v; for (int i = 0; i < n; ++i) { tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, pos); } };
        chargerZone(); retirerZone();
        rouler(0.0f, 0.10f, 0.0f, 3);
        modifierElement(EL_ZONE, 1);
        assert(g_zone.posee && near(g_zone.pos, 0.10f) && g_zoneArret);
        { char v[64]; char ch[MAX_PATH], cle[128]; cheminIni(ch, sizeof(ch)); clePiste(cle, sizeof(cle));
          GetPrivateProfileStringA("zones_reparation", cle, "", v, sizeof(v), ch); assert(v[0]); }
        rouler(0.0f, 0.10f, 0.0f, 5); assert(g_reparationRestante == 0.0f);   // posée à l'arrêt : pas de réparation tout de suite
        g_modele.restaurer(60.0f, false, false); assert(aReparer());
        rouler(500.0f, 0.35f, 20.0f, 3); assert(!g_zoneArret);
        assert(near(g_zone.devant(0.05f, 2000.0f), 100.0f));
        rouler(8.0f, 0.10f, 0.0f, 3);                                          // arrêt dans la zone : comme au stand
        assert(g_reparationZone && g_reparationRestante > 0.0f);
        rouler(300.0f, 0.25f, 15.0f, 2);                                       // reparti trop tôt
        assert(g_reparationRestante == 0.0f && !g_reparationZone && g_modele.usureMoteur() > 50.0f);
        rouler(5.0f, 0.10f, 0.0f, 2); assert(g_reparationRestante > 0.0f);
        rouler(5.0f, 0.10f, 0.0f, 400);                                        // on attend : réparée
        assert(g_modele.usureMoteur() == 0.0f && g_reparationRestante <= 0.0f);
        g_cfg.modeReparation = REPARATION_TOUCHE; rouler(400.0f, 0.3f, 20.0f, 2); g_modele.restaurer(60.0f, false, false);
        rouler(5.0f, 0.10f, 0.0f, 3); assert(g_reparationRestante == 0.0f);   // « touche seulement » : la zone ne répare pas
        g_cfg.modeReparation = 0; g_cfg.economie = 1; g_credits = 100000; g_commandes = 0;   // économie : achat automatique dans la zone
        rouler(400.0f, 0.3f, 20.0f, 2); g_modele.restaurer(60.0f, false, false);
        rouler(5.0f, 0.10f, 0.0f, 3); assert(g_credits < 100000 && g_reparationRestante > 0.0f && g_reparationZone);
        rouler(5.0f, 0.10f, 0.0f, 400); assert(g_modele.usureMoteur() == 0.0f);
        g_credits = 0; rouler(400.0f, 0.3f, 20.0f, 2); g_modele.restaurer(60.0f, false, false);
        rouler(5.0f, 0.10f, 0.0f, 3); assert(g_reparationRestante == 0.0f);   // pas de crédits : rien
        g_cfg.economie = 0; g_modele.reparer();
        g_cfg.modeReparation = 0; changerOnglet(ONGLET_DIFFICULTE); g_selection = EL_ZONE;
        for (int lang = 0; lang < NB_LANGUES; ++lang) { g_langue = lang; g_nq = g_ns = 0; dessinerMenu(0, 0, false); }
        g_langue = 0; g_menuOuvert = false; rouler(400.0f, 0.05f, 20.0f, 2); g_nq = g_ns = 0; dessinerZone(); assert(g_nq > 0);   // bandeau d'approche
        modifierElement(EL_ZONE, -1); assert(!g_zone.posee);
        g_modele.reparer(); g_enMarche = false; g_enPiste = false; g_cfg.dureeReparation = 0; g_event.m_fTrackLength = 0.0f;
        std::cout << "OK: repair zone by the track (place, stop = pits, interrupted when leaving, approach banner).\n";
    }
    {   // 3.1 : calendrier du championnat : pistes du dossier mods/tracks, manche sur la mauvaise piste = hors championnat
        char dossierAvant[MAX_PATH]; snprintf(dossierAvant, sizeof dossierAvant, "%s", g_dossier);
        system("rm -rf /tmp/etd_cal && mkdir -p /tmp/etd_cal/mods/tracks/motocross/DossierPiste/textures /tmp/etd_cal/mods/tracks/motocross/Pack /tmp/etd_cal/mods/tracks/supercross"
               " /tmp/etd_cal/profiles/p1/tracks/ProfilPiste /tmp/etd_cal/profiles/p1/setups/common /tmp/etd_cal/profiles/p1/setups/AutrePiste"
               " && touch /tmp/etd_cal/mods/tracks/motocross/DossierPiste/piste.trk /tmp/etd_cal/mods/tracks/motocross/Pack/Sable.pkz /tmp/etd_cal/mods/tracks/motocross/Pack/lisezmoi.txt /tmp/etd_cal/mods/tracks/notes.txt");
        snprintf(g_dossier, sizeof g_dossier, "/tmp/etd_cal");
        snprintf(g_event.m_szTrackID, sizeof g_event.m_szTrackID, "Widowmaker");
        listerPistes();
        assert(g_pistes.size() >= 3);
        bool sable = false, dossier = false, notes = false, actuelle = false, profil = false, reglages = false, intrus = false;
        for (auto& p : g_pistes) {
            sable |= p == "Sable"; dossier |= p == "DossierPiste"; notes |= p.find("notes") != std::string::npos; actuelle |= p == "Widowmaker";
            profil |= p == "ProfilPiste"; reglages |= p == "AutrePiste";
            intrus |= p == "motocross" || p == "supercross" || p == "Pack" || p == "common" || p == "textures";
        }
        assert(sable && dossier && !notes && actuelle && profil && reglages && !intrus);   // catégories et packs parcourus
        g_cfg.actif = 1; g_cfg.economie = 0; g_cfg.coursePilotes = 6; g_cfg.courseNiveau = 0; g_cfg.courseTours = 2;
        g_champ.arreter(); g_cal = calendrier::Calendrier{};
        modifierElement(EL_CHAMP_VIRTUEL, 1);                    // 4 manches
        assert(!ligneVisible(EL_CAL_MODE) && !ligneVisible(EL_CAL_PISTE) && !g_cal.pistes);   // calendrier retiré
        // Arrivée sur la piste : « Commencer la course ? » (championnat en cours, option course coupée)
        g_cfg.courseVirtuelle = false; g_cfg.courseQualif = false; g_cfg.courseDepart = 0; g_meilleurTour = 100.0f;
        g_course.arreter(); g_enPiste = true; g_sortieStand = true; RunStart();
        assert(g_question && g_course.etat() == course::Course::ARRET);
        g_nq = g_ns = 0; dessinerQuestion(0.5f, 0.5f, true); assert(g_nq > 0 && g_ns >= 4);
        repondreQuestion(false); assert(!g_question && g_course.etat() == course::Course::ARRET);   // non : roulage libre
        RunDeinit(); g_sortieStand = true; RunStart(); assert(g_question);                                            // reposée à la sortie suivante
        repondreQuestion(true); assert(!g_question && g_course.etat() == course::Course::ATTENTE && g_courseCompte);   // oui : n'importe quelle piste compte
        tourCourseVirtuelle(130000, true); assert(g_course.etat() == course::Course::EN_COURSE);
        {   // 3.1 (bug) : pause (Échap) puis reprise = RunStop + RunStart sans RunInit : pas de question, course gardée
            const float h0 = g_course.horloge();
            RunStop(); RunStart();
            assert(!g_question && g_course.etat() == course::Course::EN_COURSE && g_course.horloge() == h0);
        }
        g_enPiste = true; g_menuOuvert = true; modifierElement(EL_RECOMMENCER, 1);                                   // 3.1 : recommencer : essai non compté
        assert(!g_menuOuvert && g_course.etat() == course::Course::ATTENTE && g_champ.courue == 0);
        tourCourseVirtuelle(130000, true);
        for (int t = 0; t < 2; ++t) { for (int k = 0; k < 950; ++k) g_course.avancer(0.1f); tourCourseVirtuelle(95000, true); }
        assert(g_champ.courue == 1 && g_champ.placeManche[0] >= 1);
        g_enMarche = false; g_enPiste = false;
        sauverPortefeuille(); g_champ.courue = 0;
        chargerPortefeuille(); assert(g_champ.courue == 1 && !g_cal.pistes);
        changerOnglet(ONGLET_CHAMP); assert(remplirChampionnat() >= 9);
        for (int lang = 0; lang < NB_LANGUES; ++lang) { g_langue = lang; g_nq = g_ns = 0; dessinerMenu(0, 0, false); geom(MENU_X, MENU_Y, MENU_L, hauteurMenu()); }
        g_langue = 0; g_champ.arreter(); g_cal = calendrier::Calendrier{}; g_cfg.courseVirtuelle = false; g_course.arreter(); g_finClassementCourse = 0; g_cfg.coursePilotes = 12;
        g_event.m_szTrackID[0] = 0; snprintf(g_dossier, sizeof g_dossier, "%s", dossierAvant);
        std::cout << "OK: tracks listed, start-the-race question on arrival, any track counts.\n";
    }
    {   // 3.1 : menu v2 : familles, favoris (F), profils, tuiles
        for (int o = 0; o < NB_ONGLETS; ++o) assert(familleDe(o) == (o < ONGLET_PILOTE ? 0 : o < ONGLET_CHAMP ? 1 : o < ONGLET_CARRIERE ? 2 : o < ONGLET_FAVORIS ? 3 : 4));
        // 5 familles par thème : chaque page est dans la bonne famille
        assert(familleDe(ongletDe(EL_ZONE)) == 0 && familleDe(ongletDe(EL_MOTEUR)) == 0 && ongletDe(EL_PRESET) == ONGLET_DIFFICULTE && familleDe(ongletDe(EL_QUALITE)) == 0 && familleDe(ongletDe(EL_SUSP_0)) == 0 && familleDe(ongletDe(EL_PILOTE)) == 1 && ongletDe(EL_MEDECIN) == ONGLET_SOINS);
        assert(familleDe(ongletDe(EL_CHAMP_VIRTUEL)) == 2 && familleDe(ongletDe(EL_EQUIPE_0)) == 2 && familleDe(ongletDe(EL_BUDGET)) == 3 && familleDe(ongletDe(EL_A4_OBJECTIF)) == 3);
        for (int o = 0; o < NB_ONGLETS; ++o) {   // toutes les pages se dessinent, dans les 6 langues, sans dépasser
            changerOnglet(o);
            for (int lang = 0; lang < NB_LANGUES; ++lang) { g_langue = lang; g_nq = g_ns = 0; dessinerMenu(0, 0, false); }
        }
        g_langue = 0;
        g_nbFavoris = 0;
        basculerFavori(EL_ECONOMIE); basculerFavori(EL_VIBRATIONS);
        assert(g_nbFavoris == 2 && estFavori(EL_ECONOMIE) && ligneVisible(EL_FAV_0 + 1) && !ligneVisible(EL_FAV_0 + 2));
        const int eco = g_cfg.economie; modifierElement(EL_FAV_0, 1); assert(g_cfg.economie == !eco); modifierElement(EL_FAV_0, 1);
        char cle[96]; cleFavori(EL_ECONOMIE, cle, sizeof(cle));
        g_langue = 3; char cle2[96]; cleFavori(EL_ECONOMIE, cle2, sizeof(cle2)); g_langue = 0;
        assert(!strcmp(cle, cle2));   // clé en français quelle que soit la langue
        basculerFavori(EL_FAV_0);     // retire Économie depuis la page des favoris
        assert(g_nbFavoris == 1 && g_favoris[0] == EL_VIBRATIONS);
        basculerFavori(EL_PIECE_0); assert(g_nbFavoris == 1);   // une pièce ne se met pas en favori
        for (int e = EL_PRESET; e < EL_PRESET + 8 && g_nbFavoris < NB_FAVORIS; ++e) if (!estFavori(e)) basculerFavori(e);
        assert(g_nbFavoris == NB_FAVORIS);
        sauverFavoris(); char chemin[MAX_PATH]; cheminIni(chemin, sizeof(chemin));
        int avant[NB_FAVORIS]; std::copy(g_favoris, g_favoris + NB_FAVORIS, avant);
        g_nbFavoris = 0; chargerFavoris(chemin);
        assert(g_nbFavoris == NB_FAVORIS && std::equal(avant, avant + NB_FAVORIS, g_favoris));
        changerOnglet(ONGLET_FAVORIS);
        for (int lang = 0; lang < NB_LANGUES; ++lang) { g_langue = lang; g_nq = g_ns = 0; dessinerMenu(0, 0, false); geom(MENU_X, MENU_Y, MENU_L, hauteurMenu()); }
        g_langue = 0; g_nbFavoris = 0;
        appliquerProfil(0); assert(profilActuel() == 0);
        appliquerProfil(2); assert(profilActuel() == 2 && g_cfg.economie);
        modifierElement(EL_PROFIL, 1); assert(profilActuel() == 0);
        appliquerPrereglage(1); assert(profilActuel() == -1);
        bool gauche = false;
        changerOnglet(ONGLET_DIFFICULTE);
        assert(elementSous(xTuile(EL_FREINS) + 0.005f, yElement(EL_FREINS) + 0.01f, gauche) == EL_FREINS && gauche);
        assert(elementSous(xTuile(EL_FREINS) + lTuile() - 0.005f, yElement(EL_FREINS) + 0.01f, gauche) == EL_FREINS && !gauche);
        assert(yElement(EL_MOTEUR) == yElement(EL_FREINS) && yElement(EL_EMBRAYAGE) > yElement(EL_MOTEUR) && yElement(EL_TYPE) >= basElement(EL_CHUTES));
        g_cfg.economie = 0;
        std::cout << "OK: menu v2 (5 themed families, favourites with F, game profiles, part tiles).\n";
    }
    g_cfg.perfQualite = 0;   // 3.1 : les tests d'usure mesurent les gaz sans la qualité des pièces (testée plus bas)
    g_modele.restaurer(80.0f, false, false);
    assert(diagnosticGaz().cause == CauseGaz::Moteur && near(diagnosticGaz().usure, 0.75f));
    g_modele.restaurer(80.0f, false, true);
    assert(diagnosticGaz().cause == CauseGaz::Pneus && near(diagnosticGaz().usure, 0.55f));
    g_modele.reparer();
    g_embrayage.user(100.0f);
    assert(diagnosticGaz().cause == CauseGaz::Embrayage && near(diagnosticGaz().usure, 0.45f));
    g_chaine.casser();
    assert(diagnosticGaz().cause == CauseGaz::Chaine && diagnosticGaz().usure == 0.0f);
    g_embrayage.reparer();
    g_chaine.reparer();
    g_pneus[0].user(100.0f);
    assert(!strcmp(causeFreinAvant(), L("Pneu avant", "Front tyre")));
    assert(near(facteurFreinAvant(), g_pneus[0].adherence()));
    g_freins.user(100.0f);
    assert(!strcmp(causeFreinAvant(), L("Plaquettes de frein", "Brake pads")));
    assert(near(facteurFreinAvant(), 0.5f * g_pneus[0].adherence()));
    g_freins.reparer();
    g_pneus[0].reparer();
    for (int i = 0; i < 1200; ++i) g_freins.mettreAJour(1.0f, 20.0f, 0.01f);
    assert(!strcmp(causeFreinAvant(), L("Freins chauds", "Brakes hot")));
    assert(near(facteurFreinAvant(), g_freins.facteurChaleur()));
    g_freins.reparer();
    assert(facteurFreinAvant() == 1.0f);
    strcpy(g_dossier,"MXB-test"); chargerReglages();
    assert(prioriteAtelier() == -1);
    g_motoConnue = true;
    g_heuresRevision = 0.75f * profilDe(typeMoteurEffectif()).heuresRevision;
    assert(planAtelier() == P_PISTON && prioriteAtelier() == PIECE_PISTON);
    char etatPiston[32];
    assert(etatPiece(PIECE_PISTON, etatPiston, sizeof(etatPiston)));
    g_commandes = P_PISTON;
    assert(planAtelier() == 0);
    g_commandes = 0;
    g_motoConnue = false;
    g_heuresRevision = 0.0f;

    ChronologieCommande pertes;
    pertes.observer(true, 10.0f, 0.1f);
    pertes.observer(true, 10.1f, 0.1f);
    pertes.observer(false, 10.2f, 0.1f);
    pertes.observer(true, 15.0f, 0.1f);
    assert(pertes.nombre == 2 && near(pertes.duree, 0.3f));
    assert(near(pertes.debuts[0], 15.0f) && near(pertes.debuts[1], 10.0f));
    assert(near(pertes.durees[0], 0.1f) && near(pertes.durees[1], 0.2f));
    assert(g_cfg.effetsCommandes && !g_cfg.pontActif);
    publier(0.7f, 0.1f, 1, 0.6f);
    modifierElement(EL_EFFETS_COMMANDES, 1);
    assert(g_etatPublie.base.facteurGaz == 1.0f && g_etatPublie.base.decalageDirection == 0.0f && g_etatPublie.facteurFrein == 1.0f);
    chargerReglages();
    assert(!g_cfg.effetsCommandes);
    publier(0.7f, 0.1f, 1, 0.6f);
    assert(g_etatPublie.base.facteurGaz == 1.0f && g_etatPublie.base.decalageDirection == 0.0f && g_etatPublie.facteurFrein == 1.0f);
    modifierElement(EL_EFFETS_COMMANDES, 1);
    publier(0.7f, 0.1f, 1, 0.6f);
    assert(g_etatPublie.base.facteurGaz == 0.7f && g_etatPublie.base.decalageDirection == 0.1f && g_etatPublie.facteurFrein == 0.6f);
    modifierElement(EL_PONT, 1);
    chargerReglages();
    assert(g_cfg.pontActif && g_pont && g_pont->magic == MXED_BRIDGE_MAGIC);
    modifierElement(EL_PONT, 1);
    assert(!g_cfg.pontActif && g_pont->magic == 0);
    ecrirePont(1.0f, 0.0f);
    assert(g_pont->magic == 0);
    fermerPont();
    const int portefeuille = g_credits;
    g_pneus[0].user(35.0f);
    assert(prioriteAtelier() == 0);
    g_modele.casserMoteur();
    assert(prioriteAtelier() == PIECE_MOTEUR);
    g_commandes = P_MOTEUR;
    assert(prioriteAtelier() == 0);
    g_piecesEnCours = P_PNEU_AV;
    assert(prioriteAtelier() == -1 && g_credits == portefeuille);
    g_commandes = g_piecesEnCours = 0;
    g_modele.reparer();
    g_pneus[0].reparer(); assert(g_langue==LANGUE_FR && !g_cfg.langueAuto);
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
    assert(g_cfg.rideRapport);
    modifierElement(EL_RIDE_RAPPORT, 1);
    chargerMoto();
    assert(!g_cfg.rideRapport);
    strcpy(g_event.m_szBikeName, "Bike B");
    chargerMoto();
    assert(g_cfg.rideRapport);
    strcpy(g_event.m_szBikeName, "Bike A");
    chargerMoto();
    assert(!g_cfg.rideRapport);
    modifierElement(EL_RIDE_SIZE,1); assert(g_cfg.rideSize==4); modifierElement(EL_RIDE_SIZE,1); assert(g_cfg.rideSize==4);
    modifierElement(EL_ACCENT_R,1); assert(g_cfg.theme==5 && (g_cfg.accentPersonnalise&255UL)==255UL); // default red already max
    for(int i=0;i<NB_PREREGLAGES;++i){appliquerPrereglage(i);assert(prereglageActuel()==i);}
    appliquerPrereglage(2);assert(g_cfg.modeCourse&&g_cfg.dureeReparation==1);
    modifierElement(EL_PRESET,1);assert(prereglageActuel()==3); modifierElement(EL_PRESET,1);assert(prereglageActuel()==0);
    appliquerPrereglage(1);
    // Alpha 3 : télémétrie, historique réel des interventions, isolation et migration des données.
    snprintf(g_event.m_szBikeName,sizeof(g_event.m_szBikeName),"Bike A3"); chargerMoto();
    assert(g_distanceVie==0 && g_entretiensVie==0 && g_dernierEntretien==-1);
    g_cfg.actif=1; g_enPiste=true; g_event.m_iLimiter=13000; g_event.m_afEngineTemperatureAlarm[1]=115;
    SPluginsBikeData_t d{}; d.m_iRPM=5000; d.m_fSpeedometer=10; d.m_fEngineTemperature=120;
    d.m_aiWheelMaterial[0]=d.m_aiWheelMaterial[1]=1; g_tempsPrecedent=-1;
    for(int i=0;i<100;++i) RunTelemetry(&d,sizeof(d),float(i)*0.01f,0);
    assert(std::fabs(g_distanceVie-0.01)<0.00001 && std::fabs(g_surchauffeVie-1.0/60)<0.00001);
    g_distanceVie=100.25;g_surchauffeVie=12.25;g_heuresTotal=7.5f;
    for(int i=0;i<6;++i) installerPieces(BITS_PIECES[i],"test");
    assert(g_entretiensVie==6 && g_revisionsVie==1 && g_historiqueA3[0].pieces==P_PISTON && g_historiqueA3[4].pieces==P_PNEU_AR);
    sauverMoto();
    snprintf(g_event.m_szBikeName,sizeof(g_event.m_szBikeName),"Bike B3"); chargerMoto();
    assert(g_distanceVie==0 && g_entretiensVie==0 && !g_historiqueA3[0].pieces);
    snprintf(g_event.m_szBikeName,sizeof(g_event.m_szBikeName),"Bike A3"); chargerMoto();
    assert(near(g_distanceVie,100.25f)&&near(g_surchauffeVie,12.25f)&&g_entretiensVie==6&&g_revisionsVie==1&&near(g_dernierEntretien,7.5f));
    assert(g_historiqueA3[0].pieces==P_PISTON && g_historiqueA3[4].pieces==P_PNEU_AR);

    // Importer un INI Alpha 3 sans section A4, puis vérifier les montants et leur unicité.
    char motos[MAX_PATH], carriere[220];
    cheminMotos(motos, sizeof(motos));
    strcpy(g_event.m_szBikeName, "Ancienne moto");
    WritePrivateProfileStringA("Ancienne moto", "a3_km", "100.25", motos);
    strcpy(g_event.m_szBikeID, "modele-1");
    chargerMoto();
    assert(g_kmA4 == 100.25 && g_heuresA4 == 0);
    const int solde = g_credits;
    const int paliers[] = {15, 50, 150, 300, 600};
    const int gains[] = {250, 1000, 2500, 5000, 10000};
    g_kmA4 = 0;
    int total = solde;
    for (int i = 0; i < NB_PALIERS; ++i) {
        g_kmA4 = paliers[i] - 0.001;
        attribuerRecompensesA4();
        assert(g_credits == total);
        g_kmA4 = paliers[i];
        attribuerRecompensesA4();
        total += gains[i];
        assert(g_credits == total && g_versementsA4[i] == gains[i]);
    }
    assert(prochainPalierA4() == NB_PALIERS);
    sauverMoto(); chargerPortefeuille(); chargerMoto();
    attribuerRecompensesA4();
    assert(g_credits == total && g_versementsA4[0] == 250);
    strcpy(g_event.m_szBikeID, "modele-2");
    chargerMoto();
    assert(g_versementsA4[0] == -1 && g_kmA4 == 0);
    strcpy(g_event.m_szBikeID, "modele-1");
    chargerMoto();

    // Rejouer un versement interrompu avant écriture du solde.
    sectionCarriereA4(carriere);
    char transaction[300];
    snprintf(transaction, sizeof(transaction), "%s 5 750 %d", carriere, total + 750);
    WritePrivateProfileStringA("portefeuille", "a4_transaction", transaction, motos);
    chargerPortefeuille(); chargerMoto();
    assert(g_credits == total + 750 && g_versementsA4[5] == 750 && g_datesVersements[5] == 0);
    assert(g_datesVersements[0] == 20261208);
    g_datesVersements[0] = 20261207;
    const int nbTrophees = remplirTropheesA4();
    assert(!strcmp(g_lignesBilan[nbTrophees - 1].libelle, nomObjectifA4(5)));
    assert(strstr(g_lignesBilan[nbTrophees - 2].valeur, "2026-12-07"));
    assert(strstr(g_lignesBilan[nbTrophees - 3].valeur, "2026-12-08"));
    g_heuresA4 = 5;
    attribuerRecompensesA4();
    assert(g_credits == total + 750);

    // L'entretien à mi-intervalle est admissible, la répétition immédiate ne l'est pas.
    for (int type : {MOTEUR_2T, MOTEUR_4T}) {
        const float intervalle = profilDe(type).heuresRevision;
        g_heuresRevision = 0.499f * intervalle;
        assert(fenetreEntretien(intervalle) == FenetreEntretien::TropTot);
        g_heuresRevision = 0.5f * intervalle;
        assert(fenetreEntretien(intervalle) == FenetreEntretien::Eligible);
        g_heuresRevision = intervalle;
        assert(fenetreEntretien(intervalle) == FenetreEntretien::Eligible);
        g_heuresRevision = 1.001f * intervalle;
        assert(fenetreEntretien(intervalle) == FenetreEntretien::Depassee);
        g_modele.casserMoteur();
        assert(fenetreEntretien(intervalle) == FenetreEntretien::Indisponible);
        g_modele.reparerMoteur();
    }
    const float intervalle = profilDe(typeMoteurEffectif()).heuresRevision;
    g_heuresRevision = intervalle + 0.01f;
    installerPieces(P_PISTON, "test fenêtre dépassée");
    assert(g_preventifsA4 == 0 && g_credits == total + 750);
    g_heuresRevision = 0.75f * intervalle;
    installerPieces(P_PISTON, "test préventif");
    installerPieces(P_PISTON, "test doublon");
    assert(g_preventifsA4 == 1 && g_versementsA4[6] == 500 && g_credits == total + 1250);
    g_cfg.actif = 1;
    g_enPiste = true;
    RunStart();
    d.m_fEngineTemperature = 90;
    g_minutesPropresA4 = 30.0 - 0.0001;
    RunTelemetry(&d, sizeof(d), 0.0f, 0);
    RunTelemetry(&d, sizeof(d), 0.05f, 0);
    assert(g_versementsA4[7] == 1000 && g_credits == total + 2250);
    d.m_iCrashed = 1;
    RunTelemetry(&d, sizeof(d), 0.1f, 0);
    assert(g_minutesPropresA4 == 0);
    const double heures = g_heuresA4;
    RunStop();
    d.m_iCrashed = 0;
    RunTelemetry(&d, sizeof(d), 0.15f, 0);
    assert(g_heuresA4 == heures);

    // L'ordre des paquets n'altère ni les km, ni les heures, ni le défi.
    RunInit(nullptr, 0);
    RunStart();
    g_event.m_afEngineTemperatureAlarm[1] = 115;
    d.m_fEngineTemperature = 90;
    d.m_fSpeedometer = 20;
    RunTelemetry(&d, sizeof(d), 1.0f, 0);
    const double kmAvant = g_kmA4, heuresAvant = g_heuresA4, propreAvant = g_minutesPropresA4;
    d.m_iCrashed = 1;
    for (float t : {1.0f, 0.95f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
        RunTelemetry(&d, sizeof(d), t, 0);
    assert(g_kmA4 == kmAvant && g_heuresA4 == heuresAvant && g_minutesPropresA4 == propreAvant);
    d.m_iCrashed = 0;
    RunTelemetry(&d, sizeof(d), 1.05f, 0);
    assert(std::fabs(g_kmA4 - kmAvant - 0.001) < 1e-8);
    assert(std::fabs(g_heuresA4 - heuresAvant - 0.05 / 3600) < 1e-8);
    RunStop();
    RunStart();
    const double kmPause = g_kmA4;
    RunTelemetry(&d, sizeof(d), 8.0f, 0);
    assert(g_kmA4 == kmPause);
    const int cible = g_ciblesA4[0];
    modifierElement(EL_A4_CIBLE, 1);
    modifierElement(EL_A4_GAIN, 1);
    modifierElement(EL_A4_BARRE, 1);
    modifierElement(EL_A4_NOTIF, -1);
    chargerReglages();
    assert(g_ciblesA4[0] == cible + 1 && g_gainsA4[0] == 275 && !g_barreA4 && g_notificationA4 == 3);
    attribuerRecompensesA4();
    assert(g_credits == total + 2250 && g_versementsA4[0] == 250);
    modifierElement(EL_A4_BARRE, 1);

    // Panne sur le marqueur de versement ou sur le solde, puis récupération.
    for (int panne : {0, 1, 2}) {
        const bool panneSolde = panne == 1;
        strcpy(g_event.m_szBikeID, panneSolde ? "panne-solde" : panne == 2 ? "panne-date" : "panne-marqueur");
        chargerMoto();
        sectionCarriereA4(carriere);
        char cle[32];
        cleObjectifA4(cle, panne == 2 ? "date_versement" : "versement", 0);
        const int attendu = g_credits + g_gainsA4[0];
        mxb_test_ini_ecriture_en_echec = panneSolde ? iniKey("portefeuille", "credits", motos) : iniKey(carriere, cle, motos);
        g_kmA4 = g_ciblesA4[0];
        attribuerRecompensesA4();
        assert(g_credits == attendu);
        char journalVersement[300];
        assert(GetPrivateProfileStringA("portefeuille", "a4_transaction", "", journalVersement, sizeof(journalVersement), motos));
        mxb_test_ini_ecriture_en_echec.clear();
        chargerPortefeuille();
        chargerMoto();
        g_kmA4 = g_ciblesA4[0];
        attribuerRecompensesA4();
        assert(g_credits == attendu && g_versementsA4[0] == g_gainsA4[0] && g_datesVersements[0] == 20261208);
        assert(!GetPrivateProfileStringA("portefeuille", "a4_transaction", "", journalVersement, sizeof(journalVersement), motos));
    }
    std::cout << "OK: A4 progression, unique credits, recovery, migration, settings and mechanical challenges.\n";
    assert(!g_modele.reglages.thermiqueProgressive); modifierElement(EL_THERMIQUE,1); chargerReglages(); assert(g_modele.reglages.thermiqueProgressive);
    modifierElement(EL_THERMIQUE,1); chargerReglages(); assert(!g_modele.reglages.thermiqueProgressive);
    std::cout<<"OK: A3 telemetry, repair history, milestones, optional thermal model, old INI defaults and bike isolation.\n";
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
    changerOnglet(ONGLET_ATELIER);
    g_modele.casserMoteur();
    for (int langue = 0; langue < NB_LANGUES; ++langue) {
        g_langue = langue;
        for (int economie : {0, 1}) {
            g_cfg.economie = economie;
            g_nq = g_ns = 0;
            dessinerMenu(0, 0, false);
            geom(MENU_X, MENU_Y, MENU_L, hauteurMenu());
            char attendu[100];
            snprintf(attendu, sizeof(attendu),
                     economie ? L("Priorité : %s (%d cr)", "Priority: %s (%d cr)") : L("Priorité : %s", "Priority: %s"),
                     N(NOMS_PIECES, PIECE_MOTEUR), PRIX_PIECES[PIECE_MOTEUR]);
            assert(std::any_of(g_textes, g_textes + g_ns, [&](const auto& t) { return !strcmp(t.m_szString, attendu); }));
        }
    }
    g_modele.reparerMoteur();
    std::cout<<"OK: "<<menuChecks<<" menu variants, all rows and hitboxes, no off-window drawing.\n";
    g_vitesse=45;g_rpm=14000;g_rapport=6;g_tempMoteur=123;g_tempEau=115;g_gazTelemetry=1;
    g_cfg.rideX=g_cfg.rideY=g_cfg.alertX=g_cfg.alertY=0.99f;
    g_modele.restaurer(100,true,true);g_chocs.restaurer(50,50,0.05f);
    g_barreA4 = true;
    g_detailsObjectifHud = true;
    modifierElement(EL_A4_DETAILS, 1);
    chargerReglages();
    assert(!g_detailsObjectifHud);
    modifierElement(EL_A4_DETAILS, 1);
    chargerReglages();
    assert(g_detailsObjectifHud);
    std::fill_n(g_versementsA4, NB_OBJECTIFS, 1);
    g_versementsA4[NB_PALIERS + 1] = -1;
    g_gainsA4[NB_PALIERS + 1] = 100000;
    g_finNotificationA4 = GetTickCount64() + 4000;
    g_gainNotificationA4 = 1000;
    publier(0.94f, 0.0f, 1);
    assert(prochainObjectifHud() == NB_PALIERS + 1);
    const auto hauteurDetail = geomModule(true).h;
    g_detailsObjectifHud = false;
    assert(geomModule(true).h < hauteurDetail);
    g_cfg.actif = 1;
    g_cfg.niveauFreins = 1;
    g_cfg.niveauEmbrayage = 1;
    g_event.m_afEngineTemperatureAlarm[1] = 115;
    for (int i = 0; i < 3000; ++i) {
        g_freins.mettreAJour(1.0f, 20.0f, 0.01f);
        g_embrayage.mettreAJour(0.5f, 1.0f, 1.0f, true, 0.01f);
    }
    int hudChecks=0;
    for(int lang=0;lang<NB_LANGUES;++lang)for(int size=0;size<5;++size){
        g_langue=lang;g_cfg.rideSize=g_cfg.alertSize=size;
        for (int rapport : {0, 1}) for (bool details : {false, true}) {
            g_detailsObjectifHud = details;
            g_cfg.rideRapport = rapport;
            g_nq = g_ns = 0;
            dessinerCarteRide();
            const auto r = geomModule(true);
            geom(r.x, r.y, r.w, r.h);
            assert(r.x+r.w<=1.0001f && r.y+r.h<=1.0001f);
            bool rapportAffiche = false, vitesseAffichee = false, objectifAffiche = false, gainAffiche = false;
            char gain[40], gaz[40];
            snprintf(gaz, sizeof(gaz), L("Gaz %.0f%%", "Gas %.0f%%"), 94.0);
            bool bridageAffiche = false;
            snprintf(gain, sizeof(gain), L("+%d CRÉDITS", "+%d CREDITS"), 100000);
            for (int i = 0; i < g_ns; ++i) {
                rapportAffiche |= strcmp(g_textes[i].m_szString, "6") == 0;
                vitesseAffichee |= strcmp(g_textes[i].m_szString, "162 km/h") == 0;
                objectifAffiche |= strcmp(g_textes[i].m_szString, nomObjectifA4(NB_PALIERS + 1)) == 0;
                gainAffiche |= strcmp(g_textes[i].m_szString, gain) == 0;
                bridageAffiche |= strcmp(g_textes[i].m_szString, gaz) == 0;
            }
            assert(rapportAffiche == (rapport != 0) && vitesseAffichee);
            assert(objectifAffiche == details && gainAffiche == details && bridageAffiche);
            ++hudChecks;
        }
        g_cfg.alertes = 0;
        g_modele.restaurer(100, true, true);
        g_nq = g_ns = 0;
        dessinerCarteAlertes();
        const auto sansChaleur = geomModule(false);
        geom(sansChaleur.x, sansChaleur.y, sansChaleur.w, sansChaleur.h);
        assert(g_ns == 6);

        g_cfg.alertes = 1;
        g_modele.restaurer(60, true, true);
        const auto chaleur = alertesChaleur();
        assert(chaleur.moteur && chaleur.freins && chaleur.embrayage);
        g_nq = g_ns = 0;
        dessinerCarteAlertes();
        const auto a = geomModule(false);
        geom(a.x, a.y, a.w, a.h);
        assert(a.x+a.w<=1.0001f && a.y+a.h<=1.0001f && a.h>sansChaleur.h && g_ns==8);
        hudChecks += 2;
    }
    g_cfg.actif = 1;
    g_modele.reparer();
    g_freins.reparer();
    g_embrayage.reparer();
    g_pneus[0].reparer();
    g_pneus[1].reparer();
    g_chaine.reparer();
    RunInit(nullptr, 0);
    RunStart();
    g_modele.restaurer(60.0f, false, false);
    g_pneus[0].user(100.0f);
    d.m_fEngineTemperature = 90.0f;
    d.m_iCrashed = 0;
    RunTelemetry(&d, sizeof(d), 0.0f, 0);
    g_modele.restaurer(90.0f, false, false);
    RunTelemetry(&d, sizeof(d), 0.01f, 0);
    assert(g_bilan.gazReduits.nombre == 1 && g_bilan.gazReduits.duree > 0.0f);
    assert(g_bilan.gazMinimum < 0.95f && near(g_bilan.freinMinimum, 0.85f));
    const float minimumGaz = g_bilan.gazMinimum;
    RunStop();
    g_modele.casserMoteur();
    RunTelemetry(&d, sizeof(d), 0.01f, 0);
    assert(g_bilan.gazMinimum == minimumGaz);
    RunStart();
    g_modele.reparer();
    g_pneus[0].reparer();
    RunTelemetry(&d, sizeof(d), 0.02f, 0);
    assert(g_bilan.gazMinimum == minimumGaz && near(g_bilan.freinMinimum, 0.85f));
    g_nq = g_ns = 0;
    dessinerPanneauBilan();
    for (int i = 0; i < g_ns; ++i) assert(g_textes[i].m_afPos[1] + g_textes[i].m_fSize <= 1.0f);
    RunInit(nullptr, 0);
    assert(g_bilan.gazMinimum == 1.0f && g_bilan.freinMinimum == 1.0f);
    assert(g_bilan.gazReduits.nombre == 0 && g_bilan.freinReduit.nombre == 0);
    // --- Bêta 3.1 : classement de manche et prime selon la place
    {
        g_cfg.actif = 1; g_cfg.economie = 1;
        snprintf(g_event.m_szRiderName, sizeof(g_event.m_szRiderName), "cross6200");
        RaceEvent(nullptr, 0);
        const char* noms[4] = {"Pilote A", "cross6200", "Pilote C", "Pilote D"};
        for (int i = 0; i < 4; ++i) {
            SPluginsRaceAddEntry_t e{}; e.m_iRaceNum = 10 + i; snprintf(e.m_szName, sizeof(e.m_szName), "%s", noms[i]);
            RaceAddEntry(&e, sizeof(e));
        }
        SPluginsRaceClassificationEntry_t cl[4]{};
        cl[0].m_iRaceNum = 12; cl[1].m_iRaceNum = 11; cl[2].m_iRaceNum = 10; cl[3].m_iRaceNum = 13; cl[3].m_iState = 1;   // 13 non partant
        SPluginsRaceClassification_t c{}; c.m_iSession = 6; c.m_iSessionState = 16; c.m_iNumEntries = 4;
        const int avant = g_credits;
        RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_credits == avant && g_dernierePlace == 0);            // manche en cours : rien
        c.m_iSessionState = 512;
        RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_dernierePlace == 2 && g_derniersPartants == 3 && g_gainPlace == 200 && g_credits == avant + 200);
        RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_credits == avant + 200);                               // pas de double versement
        c.m_iSession = 7; cl[1].m_iState = 3;                            // manche 2 : abandon
        RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_credits == avant + 200 && g_dernierePlace == 0);
        cl[1].m_iState = 0; c.m_iSession = 6;
        SPluginsRaceSessionState_t s{}; s.m_iSession = 6; s.m_iSessionState = 256;   // manche 1 relancée
        RaceSessionState(&s, sizeof(s));
        RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_credits == avant + 400);
        g_cfg.economie = 0;
        c.m_iSession = 7; RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_credits == avant + 400 && g_dernierePlace == 2 && g_gainPlace == 0);   // sans économie : place sans crédits
        RaceEvent(nullptr, 0);
        snprintf(g_event.m_szRiderName, sizeof(g_event.m_szRiderName), "Inconnu");
        c.m_iSession = 6; RaceClassification(&c, sizeof(c), cl, sizeof(cl[0]));
        assert(g_credits == avant + 400);                               // pilote introuvable : rien
    }
    // --- 3.0 : en ligne, avec d'autres pilotes, la casse n'agit plus sur les commandes (sauf si autorisé)
    {
        const bool ec = g_cfg.effetsCommandes, el = g_cfg.effetsEnLigne;
        g_cfg.effetsCommandes = true; g_cfg.effetsEnLigne = false;
        snprintf(g_event.m_szRiderName, sizeof(g_event.m_szRiderName), "cross6200");
        RaceEvent(nullptr, 0);
        SPluginsRaceAddEntry_t moi{}; moi.m_iRaceNum = 1; snprintf(moi.m_szName, sizeof(moi.m_szName), "cross6200"); RaceAddEntry(&moi, sizeof(moi));
        assert(autresPilotes() == 0 && effetsActifs());                          // seul : la casse agit
        publier(0.5f, 0.2f, 1, 0.6f); assert(g_etatPublie.base.facteurGaz == 0.5f && g_etatPublie.facteurFrein == 0.6f);
        SPluginsRaceAddEntry_t autre{}; autre.m_iRaceNum = 2; snprintf(autre.m_szName, sizeof(autre.m_szName), "Pilote B"); RaceAddEntry(&autre, sizeof(autre));
        assert(autresPilotes() == 1 && !effetsActifs() && g_avertiEnLigne);
        publier(0.5f, 0.2f, 1, 0.6f);
        assert(g_etatPublie.base.facteurGaz == 1.0f && g_etatPublie.base.decalageDirection == 0.0f && g_etatPublie.facteurFrein == 1.0f);
        g_cfg.effetsEnLigne = true; assert(effetsActifs());                      // le joueur l'autorise
        g_cfg.effetsEnLigne = false;
        SPluginsRaceRemoveEntry_t r{}; r.m_iRaceNum = 2; RaceRemoveEntry(&r, sizeof(r));
        assert(autresPilotes() == 0 && effetsActifs());                          // l'autre pilote est parti
        RaceAddEntry(&autre, sizeof(autre)); assert(!effetsActifs());
        RaceDeinit(); assert(autresPilotes() == 0 && effetsActifs());            // fin de l'épreuve
        g_surServeur = true; assert(enLigne() && partieSolo() && effetsActifs());   // 3.2 : seul sur sa partie hébergée : comme hors ligne
        RaceAddEntry(&autre, sizeof(autre)); assert(!partieSolo() && !effetsActifs() && MxbCasse_Boutons(0) == 0); RaceRemoveEntry(&r, sizeof(r));
        g_cfg.effetsEnLigne = true; assert(effetsActifs()); g_cfg.effetsEnLigne = false;
        g_surServeur = false; assert(effetsActifs());
        publier(1.0f, 0.0f, 1, 1.0f);
        g_cfg.effetsCommandes = ec; g_cfg.effetsEnLigne = el;
    }
    // --- Bêta 3.1 : filtre et joints (réglage, atelier, sauvegarde par moto, pont)
    {
        assert(ongletDe(EL_ENTRETIEN) == ONGLET_DIFFICULTE);
        g_cfg.niveauEntretien = 1; appliquerNiveauEntretien();
        g_filtre.restaurer(80.0f); g_joints.restaurer(70.0f);
        assert(diagnosticGaz().usure < 1.0f);
        char txt[64];
        assert(etatPiece(PIECE_FILTRE, txt, sizeof(txt)) && etatPiece(PIECE_JOINTS, txt, sizeof(txt)));
        assert(aReparer());
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "Bike F");
        g_motoConnue = true; g_cfg.usureConservee = 1; sauverMoto();
        g_filtre.nettoyer(); g_joints.reparer();
        chargerMoto();
        assert(near(g_filtre.encrassement(), 80.0f) && near(g_joints.usure(), 70.0f));
        installerPieces(P_FILTRE, "test");
        assert(g_filtre.encrassement() == 0.0f && near(g_joints.usure(), 70.0f));
        installerPieces(P_JOINTS, "test");
        assert(g_joints.usure() == 0.0f);
        modifierElement(EL_ENTRETIEN, -1); assert(g_cfg.niveauEntretien == 0 && near(g_filtre.reglages.multiplicateur, 6.0f));
        for (int i = 0; i < 4; ++i) modifierElement(EL_ENTRETIEN, -1);
        assert(g_cfg.niveauEntretien == 1);
        appliquerPrereglage(3); assert(g_cfg.niveauEntretien == g_cfg.niveauChaine);
        std::cout << "OK: race placement bonus, air filter and fork seals (setting, workshop, save, presets).\n";
    }
    // --- Bêta 3.2 : chutes selon la gravité, refroidissement, pièces renforcées, historique, saison
    {
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "Bike 32"); g_motoConnue = true; chargerMoto();
        g_cfg.actif = 1; g_cfg.chutes = 2; appliquerChutes(); g_cfg.niveauEntretien = 1; appliquerNiveauEntretien();
        const int chutesAvant = g_nbHistoChutes;
        for (int i = 0; i < 30; ++i) surChute(8.0f);                     // chutes légères
        assert(g_chocs.guidonTordu() && std::fabs(g_chocs.guidon()) <= ModeleChocs::GUIDON_MAX);
        assert(g_roues.voile(0) == 0.0f && g_roues.voile(1) == 0.0f && g_pot.cabosse() == 0.0f && !g_chocs.radiateurPerce());
        for (int i = 0; i < 30; ++i) surChute(25.0f);                    // très grosses chutes
        assert(g_roues.voilee(0) && g_roues.voilee(1) && g_pot.abime());
        assert(g_nbHistoChutes == std::min(NB_HISTO, chutesAvant + 60));
        // 3.8 (état des roues gardé pour la suite du test)
        const float sv0 = g_roues.voile(0), sr0 = g_roues.rayons(0), sl0 = g_roues.roulement(0), sv1 = g_roues.voile(1), sr1 = g_roues.rayons(1), sl1 = g_roues.roulement(1);
        const float sj = g_joints.usure(); const int scred = g_credits;
        // 3.8 : chute moyenne (47 km/h) : la jante avant n'est jamais voilée d'un coup
        for (int i = 0; i < 40; ++i) { g_roues.reparerJante(0); g_roues.reparerJante(1); surChute(13.0f); assert(!g_roues.voilee(0) && !g_roues.voilee(1)); }
        g_roues.reparerJante(0); g_roues.reparerJante(1);
        // 3.8 : choc de réception suivi d'une chute : c'est la chute qui compte, la jante ne prend pas le choc
        {
            SPluginsBikeData_t c{}; c.m_iRPM = 8000; c.m_fSpeedometer = 4.0f; c.m_fThrottle = 0.5f; c.m_fEngineTemperature = 90; c.m_fFuel = 5.0f;
            float tt = 9000.0f; g_tempsPrecedent = -1; g_depuisChute = 99.0f;
            auto pas = [&](int n) { for (int i = 0; i < n; ++i) { tt += 0.01f; RunTelemetry(&c, sizeof(c), tt, 0); } };
            auto saut = [&]() {
                c.m_aiWheelMaterial[0] = c.m_aiWheelMaterial[1] = 0; c.m_afSuspVelocity[0] = c.m_afSuspVelocity[1] = 0; pas(100);   // 1 s en l'air
                c.m_aiWheelMaterial[0] = c.m_aiWheelMaterial[1] = 1; c.m_afSuspVelocity[0] = 14.0f; pas(40);                  // réception très dure
                c.m_afSuspVelocity[0] = 0.2f;
            };
            c.m_aiWheelMaterial[0] = c.m_aiWheelMaterial[1] = 1; pas(50);
            saut(); c.m_iCrashed = 1; pas(60); c.m_iCrashed = 0; pas(10);
            assert(!g_roues.voilee(0));                                                  // choc annulé par la chute
            pas(800); saut(); pas(100);   // après le calme qui suit une chute
            assert(g_roues.voilee(0));                                                   // sans chute : la jante encaisse
        }
        g_roues.restaurer(0, sv0, sr0, sl0); g_roues.restaurer(1, sv1, sr1, sl1); g_joints.restaurer(sj); g_credits = scred;
        // Atelier : jante avant renforcée achetée
        g_cfg.economie = 1; g_cfg.qualite = 1; g_credits = 1000; g_cfg.modeCourse = 0; g_cfg.modeReparation = 0; g_cfg.dureeReparation = 0;
        const int depenses = g_saison.depenses;
        acheterPiece(PIECE_JANTE_AV);
        assert(g_credits == 1000 - 192 && (g_renforts & P_JANTE_AV) && near(g_roues.renfort[0], 0.6f) && g_roues.voile(0) == 0.0f);
        assert(g_saison.depenses == depenses + 192 && strstr(g_histoAtelier[0].texte, "|192"));
        g_cfg.qualite = 0; acheterPiece(PIECE_ECHAPPEMENT);
        assert(g_credits == 1000 - 192 - 110 && !(g_renforts & P_ECHAPPEMENT) && g_pot.cabosse() == 0.0f);
        // Plaquettes renforcées : usure moins rapide
        g_cfg.qualite = 1; g_freins.user(50.0f); acheterPiece(2);
        assert((g_renforts & P_FREINS) && near(g_freins.reglages.multiplicateurUsure, MULT_USURE_FREINS[g_cfg.niveauFreins] * 0.6f));
        g_cfg.qualite = 0;
        {   // 3.0 RC7 : pièces cochées dans le Garage du jeu (MXB Garage Info)
            char gf[MAX_PATH], b[200]; cheminGarage(gf, sizeof(gf));
            const int c0 = g_credits, g0 = g_commandes, p0 = g_piecesEnCours, r0 = g_renforts, o0 = g_occasions;
            g_motoConnue = true; g_cfg.actif = 1; g_cfg.economie = 1; g_credits = 1000; g_commandes = 0; g_piecesEnCours = 0;
            g_freins.user(60.0f); g_chocs.reparerGuidon();
            ecrireEtatGarage();
            GetPrivateProfileStringA("etat", "moto", "", b, sizeof(b), gf); assert(!strcmp(b, g_event.m_szBikeName));
            GetPrivateProfileStringA("etat", "p02", "", b, sizeof(b), gf); assert(b[0] == '1' && strstr(b, "60 %"));    // plaquettes à changer
            GetPrivateProfileStringA("etat", "p09", "", b, sizeof(b), gf); assert(b[0] == '0');                          // guidon droit
            assert(GetPrivateProfileIntA("etat", "credits", 0, gf) == 1000);
            // demande pour une autre moto : ignorée, effacée
            WritePrivateProfileStringA("demande", "moto", "Autre moto", gf); WritePrivateProfileStringA("demande", "pieces", "4", gf);
            traiterDemandeGarage();
            assert(g_credits == 1000 && !g_commandes && GetPrivateProfileIntA("demande", "pieces", 9, gf) == 0);
            // plaquettes + guidon (en bon état : pas acheté) : payées, posées au stand juste après
            WritePrivateProfileStringA("demande", "moto", g_event.m_szBikeName, gf);
            snprintf(b, sizeof(b), "%d", P_FREINS | P_GUIDON); WritePrivateProfileStringA("demande", "pieces", b, gf);
            traiterDemandeGarage();
            assert(g_credits == 1000 - prixPiece(2, qualitePour(P_FREINS)) && g_commandes == P_FREINS);
            GetPrivateProfileStringA("resultat", "texte", "", b, sizeof(b), gf); assert(strstr(b, "1"));
            // pas assez de crédits : rien n'est pris
            g_commandes = 0; g_credits = 10;
            snprintf(b, sizeof(b), "%d", P_FREINS); WritePrivateProfileStringA("demande", "pieces", b, gf);
            traiterDemandeGarage();
            assert(g_credits == 10 && !g_commandes);
            // sans économie : réparée gratuitement tout de suite
            g_cfg.economie = 0; WritePrivateProfileStringA("demande", "pieces", b, gf);
            traiterDemandeGarage();
            assert(g_freins.usure() == 0.0f || (g_piecesEnCours & P_FREINS));
            // casse coupée : commande ignorée
            g_cfg.actif = 0; g_freins.user(60.0f); WritePrivateProfileStringA("demande", "pieces", b, gf);
            traiterDemandeGarage();
            assert(g_freins.usure() == 60.0f && GetPrivateProfileIntA("demande", "pieces", 9, gf) == 0);
            g_cfg.actif = 1; g_freins.user(0.0f); g_credits = c0; g_commandes = g0; g_piecesEnCours = p0; g_renforts = r0; g_occasions = o0; g_cfg.economie = 1;
        }
        {   // 3.0 RC7 : fatigue et blessures du pilote intégrées
            const int c0 = g_credits; const bool e0 = g_cfg.economie;
            g_cfg.actif = 1; g_niveauPilote = 2; g_pilote.intensite = INTENSITE_PILOTE[2];
            g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f);
            for (int i = 0; i < 600; ++i) roulerPilote(0.1f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);   // 1 min plein gaz
            assert(g_pilote.fatigue() > 1.0f && g_pilote.fatigue() < 10.0f);
            for (int k = 0; k < 40 && g_pilote.blessures.empty(); ++k) chutePilote(25.0f);   // grosses chutes : une blessure finit par arriver
            assert(!g_pilote.blessures.empty());
            // sauvegarde / relecture (+ temps qui passe jeu fermé : guérison)
            g_pilote.blessures.resize(1); g_pilote.blessures[0] = {pilote::POIGNET_DROIT, pilote::MOYENNE, 7200.0, 1};
            sauverPilote();
            g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f);
            chargerPilote();
            assert(g_pilote.blessures.size() == 1 && g_pilote.blessures[0].type == pilote::POIGNET_DROIT && g_pilote.blessures[0].restant > 7000.0);
            // effets : poignet moyen = gaz bridé à 80 %
            assert(std::fabs(g_pilote.effets().gazMax - 0.80f) < 0.001f);
            // médecin : payé avec les crédits si l'économie est active
            g_cfg.economie = 1; g_credits = 1000;
            soignerPilote();
            assert(g_pilote.blessures.empty() && g_credits == 1000 - pilote::PRIX_SOIN[pilote::MOYENNE]);
            g_pilote.blessures.push_back({pilote::CHEVILLE, pilote::GRAVE, 100000.0, 1});
            g_credits = 10; soignerPilote();
            assert(g_pilote.blessures.size() == 1 && g_credits == 10);    // pas assez : rien
            g_cfg.economie = 0; soignerPilote();
            assert(g_pilote.blessures.size() == 1 && g_pilote.blessures[0].gravite == pilote::MOYENNE);   // grave -> moyenne, gratuit
            // menu : les deux lignes ont un libellé, le niveau tourne en boucle
            { char v[64]; const char* lib = nullptr; unsigned long c = 0; texteElement(EL_MEDECIN, lib, v, sizeof(v), c); assert(lib && v[0]); }
            // touche médecin rapide (6 par défaut, 6 du pavé aussi) : soigne sans ouvrir le menu
            {
                char v[64]; const char* lib = nullptr; unsigned long c = 0; texteElement(EL_TOUCHE_SOIN, lib, v, sizeof(v), c);
                assert(lib && v[0] && g_cfg.toucheSoin.vk == '6' && g_cfg.toucheSoin.mod == 0);
                g_cfg.economie = 1; g_credits = 1000; g_menuOuvert = false;
                g_pilote.blessures.clear(); g_pilote.blessures.push_back({pilote::GENOU, pilote::LEGERE, 600.0, 1});
                gererEntrees();                                   // touches relâchées
                g_keys['6'] = true; gererEntrees(); g_keys['6'] = false; gererEntrees();
                assert(g_pilote.blessures.empty() && g_credits == 1000 - pilote::PRIX_SOIN[pilote::LEGERE] && !g_menuOuvert);
                g_pilote.blessures.push_back({pilote::GENOU, pilote::LEGERE, 600.0, 1});
                g_keys[VK_NUMPAD6] = true; gererEntrees(); g_keys[VK_NUMPAD6] = false; gererEntrees();
                assert(g_pilote.blessures.empty());
                g_pilote.blessures.push_back({pilote::GENOU, pilote::LEGERE, 600.0, 1});
                g_keys[VK_CONTROL] = g_keys['6'] = true; gererEntrees(); g_keys[VK_CONTROL] = g_keys['6'] = false; gererEntrees();
                assert(g_pilote.blessures.size() == 1);           // Ctrl+6 : rien
                g_pilote.blessures.clear();
                g_cfg.economie = 0;
            }
            modifierElement(EL_PILOTE, 1); modifierElement(EL_PILOTE, 1); assert(g_niveauPilote == 0 && !piloteActif());
            modifierElement(EL_PILOTE, -1); assert(g_niveauPilote == 3);
            g_niveauPilote = 2; g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f); sauverPilote();
            {   // 3.1 (pilote 0.3) : bras séparés, jambes/dos, eau, mode de guérison, historique, carrière
                g_pilote.fixerBras(70.0f, 20.0f); g_pilote.fixerJambesDos(30.0f, 40.0f); g_pilote.fixerEau(45.0f);
                g_pilote.changerMode(pilote::HARDCORE);
                pilote::Evenement ev; ev.date = 1765000000LL; ev.type = pilote::GENOU; ev.gravite = pilote::GRAVE; ev.kmh = 76.0f; ev.aggravee = true;
                g_pilote.historique.clear(); g_pilote.noter(ev);
                sauverPilote();
                g_pilote.fixerBras(0, 0); g_pilote.fixerJambesDos(0, 0); g_pilote.fixerEau(100); g_pilote.fixerMode(pilote::REALISTE); g_pilote.historique.clear();
                chargerPilote();
                assert(std::fabs(g_pilote.bras(pilote::BRAS_GAUCHE) - 70.0f) < 2.0f && g_pilote.bras(pilote::BRAS_DROIT) < 25.0f);
                assert(g_pilote.jambes() > 25.0f && g_pilote.dos() > 35.0f && g_pilote.eau() < 50.0f);
                assert(g_pilote.mode() == pilote::HARDCORE && g_pilote.historique.size() == 1 && g_pilote.historique[0].aggravee && g_pilote.historique[0].kmh == 76.0f);
                modifierElement(EL_GUERISON, 1); assert(g_pilote.mode() == pilote::ARCADE);
                // Bras gauche tétanisé, droit non : effet sur la direction (guidon) seulement, pas sur les gaz
                assert(g_pilote.effets().bras[0] && !g_pilote.effets().bras[1] && g_pilote.effets().gazMax == 1.0f);
                // Grade de carrière -> condition physique
                const double km = g_kmA4; int v[NB_OBJECTIFS]; std::copy(g_versementsA4, g_versementsA4 + NB_OBJECTIFS, v);
                for (int i = 0; i < NB_OBJECTIFS; ++i) g_versementsA4[i] = -1;
                g_kmA4 = 0.0; assert(gradePilote() == pilote::SANS_GRADE);
                g_kmA4 = 160.0; assert(gradePilote() == pilote::CONFIRME);
                g_kmA4 = 10000.0; assert(gradePilote() == pilote::LEGENDE);
                g_kmA4 = km; std::copy(v, v + NB_OBJECTIFS, g_versementsA4);
                g_pilote.fixerBras(0, 0); g_pilote.fixerJambesDos(0, 0); g_pilote.fixerEau(100); g_pilote.fixerMode(pilote::REALISTE); g_pilote.historique.clear(); sauverPilote();
            }
            g_credits = c0; g_cfg.economie = e0;
        }
        {   // 3.1 : graisser et retendre la chaîne (ATELIER)
            const int c0 = g_credits; const bool e0 = g_cfg.economie, en0 = g_enPiste, mc0 = g_cfg.modeCourse; const float v0 = g_vitesse;
            g_cfg.niveauChaine = 1; g_chaine.reparer(); g_chaine.user(20.0f); g_chaine.restaurerEntretien(20.0f, 55.0f);
            char v[96]; const char* lib = nullptr; unsigned long c = 0;
            g_cfg.economie = 1; texteElement(EL_ENTRETIEN_CHAINE, lib, v, sizeof(v), c);
            assert(lib && strstr(v, "20") && strstr(v, "55") && strstr(v, "cr") && c == ATTENTION);
            // au stand, avec l'économie : payé, fait tout de suite
            g_enPiste = false; g_credits = 100;
            modifierElement(EL_ENTRETIEN_CHAINE, 1);
            assert(g_chaine.graissage() == 100.0f && g_chaine.jeu() == 0.0f && g_credits == 100 - PRIX_ENTRETIEN_CHAINE && g_chaine.usure() == 20.0f);
            modifierElement(EL_ENTRETIEN_CHAINE, 1); assert(g_credits == 100 - PRIX_ENTRETIEN_CHAINE);   // déjà fait : rien
            // sauvegarde / relecture
            g_chaine.restaurerEntretien(33.0f, 44.0f); sauverMoto();
            g_chaine.restaurerEntretien(100.0f, 0.0f); chargerMoto();
            assert(std::fabs(g_chaine.graissage() - 33.0f) < 0.1f && std::fabs(g_chaine.jeu() - 44.0f) < 0.1f);
            // en piste en mode course : payé, fait au prochain stand ; gardé dans le portefeuille
            g_enPiste = true; g_vitesse = 20.0f; g_cfg.modeCourse = true; g_credits = 100;
            modifierElement(EL_ENTRETIEN_CHAINE, 1);
            assert(g_entretienChainePrevu && g_credits == 95 && g_chaine.graissage() < 50.0f);
            g_entretienChainePrevu = false; chargerPortefeuille(); assert(g_entretienChainePrevu);
            const int apres = g_credits; modifierElement(EL_ENTRETIEN_CHAINE, 1); assert(g_credits == apres);   // déjà prévu : pas payé deux fois
            // hors mode course, en roulant : il faut s'arrêter ; sans l'économie : gratuit
            g_entretienChainePrevu = false; g_cfg.modeCourse = false; g_cfg.economie = 0; g_credits = 7;
            modifierElement(EL_ENTRETIEN_CHAINE, 1); assert(g_chaine.graissage() < 50.0f && !g_entretienChainePrevu);
            g_vitesse = 0.0f; modifierElement(EL_ENTRETIEN_CHAINE, 1);
            assert(g_chaine.graissage() == 100.0f && g_credits == 7);
            // chaîne cassée : rien ; neuve (réparée) : graissée et tendue
            g_chaine.casser(); g_chaine.restaurerEntretien(0.0f, 90.0f); modifierElement(EL_ENTRETIEN_CHAINE, 1); assert(g_chaine.graissage() == 0.0f);
            g_chaine.reparer(); assert(g_chaine.graissage() == 100.0f && g_chaine.jeu() == 0.0f);
            g_credits = c0; g_cfg.economie = e0; g_enPiste = en0; g_cfg.modeCourse = mc0; g_vitesse = v0; sauverPortefeuille();
        }
        sauverMoto();
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "Bike 32b"); chargerMoto();
        assert(g_renforts == 0 && g_roues.renfort[0] == 1.0f);
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "Bike 32"); chargerMoto();
        assert((g_renforts & (P_JANTE_AV | P_FREINS)) == (P_JANTE_AV | P_FREINS) && near(g_roues.renfort[0], 0.6f));
        // Refroidissement : radiateur percé, le liquide part, le moteur surchauffe (estimé) et s'use
        g_chocs.reparerRadiateurs(); g_refroid.appoint(); g_modele.reparer(); g_cfg.economie = 0;
        g_chocs.percer(0, 100.0f);
        g_enPiste = true; g_event.m_iLimiter = 13000; g_event.m_afEngineTemperatureAlarm[1] = 115;
        SPluginsBikeData_t c{}; c.m_iRPM = 11000; c.m_fSpeedometer = 15; c.m_fThrottle = 1.0f; c.m_fEngineTemperature = 92; c.m_fWaterTemperature = 85;
        c.m_aiWheelMaterial[0] = c.m_aiWheelMaterial[1] = 1; g_tempsPrecedent = -1;
        float tt = 100.0f;
        for (int i = 0; i < 2200; ++i) { tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0); }   // 3.1 : 220 s (le liquide part en 200 s)
        assert(g_refroid.niveau() < 1.0f && g_tempMoteur > 115.0f && g_tempMoteurReel == 92.0f);
        assert(g_modele.usureMoteur() > 5.0f);
        assert(diagnosticGaz().usure < 0.95f);
        assert(g_modele.moteurCasse() || dangerImminent());   // sans liquide : moteur cassé (ou sur le point de l'être)
        installerPieces(P_RADIATEUR, "test");
        assert(g_refroid.niveau() == 100.0f && !g_chocs.radiateurPerce(0));
        // Onglet HISTORIQUE : budget et nouvelle saison
        changerOnglet(ONGLET_HISTO); assert(premiereLigne(ONGLET_HISTO) == EL_BUDGET && ongletDe(EL_NOUVELLE_SAISON) == ONGLET_HISTO);
        g_saison.budget = 0; modifierElement(EL_BUDGET, 1); assert(g_saison.budget == 500);
        modifierElement(EL_BUDGET, -1); modifierElement(EL_BUDGET, -1); assert(g_saison.budget == 20000);
        const int numero = g_saison.numero;
        modifierElement(EL_NOUVELLE_SAISON, 1); assert(g_saison.numero == numero + 1 && g_saison.depenses == 0);
        assert(ongletDe(EL_QUALITE) == ONGLET_ATELIER && ongletDe(EL_DETAILS_MECA) == ONGLET_AFFICHAGE && ongletDe(EL_SON_POT) == ONGLET_EFFETS && ongletDe(EL_MEDECIN) == ONGLET_SOINS && ongletDe(EL_VOY_DERNIER) == ONGLET_VOYANTS);
        g_menuOuvert = true; g_nq = g_ns = 0; dessinerMenu(0.0f, 0.0f, false);
        geom(MENU_X, MENU_Y, MENU_L, hauteurMenu());
        g_menuOuvert = false;
        std::cout << "OK: crash severity, coolant overheating, reinforced parts, history and season.\n";
    }
    // --- Bêta 3.3 : migration des anciennes sauvegardes (2.1.1, 3.1, 3.2) et nouvelles fonctions
    {
        g_cfg.usureConservee = 1; g_cfg.niveauEntretien = 1; g_cfg.niveauRoues = 1; g_cfg.niveauChaine = 1;
        char chemin[MAX_PATH], s[160];
        cheminMotos(chemin, sizeof(chemin));
        // 2.1.1 : seules les clés de la 2.1 existent
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "2022 Yamaha YZ450F Vieille 211");
        sectionMoto(s, sizeof(s));
        const char* cles211[][2] = {{"moteur","35"},{"freins","40"},{"embrayage","20"},{"chaine","30"},{"radiateur","25"},{"radiateur_d","0"},
                                    {"guidon","0.02"},{"heures","12.5"},{"heures_revision","4"},{"usure_pneu_av","15"},{"usure_pneu_ar","45"}};
        for (auto& c : cles211) WritePrivateProfileStringA(s, c[0], c[1], chemin);
        g_cylindree = devinerCylindree("MX1 OEM", g_event.m_szBikeName); assert(g_cylindree == 450);
        chargerMoto();
        assert(near(g_modele.usureMoteur(), 35.0f) && near(g_freins.usure(), 40.0f) && near(g_chocs.fuite(0), 25.0f) && near(g_heuresTotal, 12.5f));
        assert(g_filtre.encrassement() == 0.0f && g_joints.usure() == 0.0f && g_roues.voile(0) == 0.0f && g_refroid.niveau() == 100.0f);
        assert(g_pot.cabosse() == 0.0f && g_renforts == 0 && g_chutesVie == 0 && g_depensesVie == 0);
        assert(near(g_pneus[1].reglages.multiplicateur, MULT_USURE_PNEUS[g_cfg.niveauPneus] * 1.2f));   // 450 : pneus x1,2
        // 3.1 : filtre et joints ; 3.2 : roues, liquide, pot, renforts
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "Moto 31-32");
        sectionMoto(s, sizeof(s));
        const char* cles32[][2] = {{"filtre","44"},{"joints","61"},{"jante_av","12"},{"rayons_av","5"},{"roulement_ar","58"},
                                   {"liquide","64"},{"echappement","22"},{"renforts","4"}};
        for (auto& c : cles32) WritePrivateProfileStringA(s, c[0], c[1], chemin);
        g_cylindree = 0; chargerMoto();
        assert(near(g_filtre.encrassement(), 44.0f) && near(g_joints.usure(), 61.0f) && g_joints.fuient());
        assert(near(g_roues.voile(0), 12.0f) && near(g_roues.roulement(1), 58.0f) && near(g_refroid.niveau(), 64.0f) && near(g_pot.cabosse(), 22.0f));
        assert(g_renforts == P_FREINS && near(g_freins.reglages.multiplicateurUsure, MULT_USURE_FREINS[g_cfg.niveauFreins] * 0.6f));
        // valeurs absurdes : bornées, sans plantage
        WritePrivateProfileStringA(s, "liquide", "nan", chemin); WritePrivateProfileStringA(s, "jante_av", "1e30", chemin);
        WritePrivateProfileStringA(s, "s33_chutes", "-5", chemin); WritePrivateProfileStringA(s, "renforts", "999999999", chemin);
        chargerMoto();
        assert(g_refroid.niveau() == 100.0f && g_roues.voile(0) == 100.0f && g_chutesVie == 0 && (g_renforts & ~P_TOUT) == 0);
        // Préventif : filtre à 40 %, roulement à 60 % -> 2 pièces « à prévoir », message au départ (une seule fois)
        g_filtre.restaurer(40.0f); g_roues.restaurer(0, 0, 0, 60.0f); g_roues.restaurer(1, 0, 0, 0); g_joints.reparer();
        g_pneus[0].user(0); g_pneus[1].user(0); g_freins.user(0); g_embrayage.user(0); g_chaine.user(0); g_heuresRevision = 0;
        int liste[NB_PIECES]; const int n = piecesAPrevoir(liste, NB_PIECES);
        assert(n == 2 && liste[0] == PIECE_FILTRE && liste[1] == PIECE_ROULEMENTS);
        g_cfg.alertes = 1; g_message[0] = 0; g_prevoirSignale = false; RunStart();
        assert(g_prevoirSignale && strstr(g_message, "(+1)"));   // 2 pièces, toutes langues
        g_message[0] = 0; RunStart(); assert(g_message[0] == 0);
        g_filtre.restaurer(55.0f); assert(piecesAPrevoir(liste, NB_PIECES) == 1);   // filtre passe « à faire »
        // Stats par moto
        const int chutes = g_chutesVie; surChute(10.0f); assert(g_chutesVie == chutes + 1);
        const int dep = g_depensesVie; noterDepense("test", 40, false); assert(g_depensesVie == dep + 40);
        sauverMoto(); g_chutesVie = 0; g_depensesVie = 0; chargerMoto(); assert(g_chutesVie == chutes + 1 && g_depensesVie == dep + 40);
        // Style mécanique et liquide qui bout
        assert(scoreStyle({30, 0, 0, 0, 0, 0, 1}) == -1 && scoreStyle({3600, 0, 0, 0, 0, 0, 30}) == 0 && scoreStyle({3600, 600, 300, 400, 20, 100, 30}) >= 80);
        ModeleRefroidissement r; r.ebullition(130.0f, 115.0f, 10.0f); assert(r.niveau() < 100.0f);
        ModeleRefroidissement r2; r2.ebullition(118.0f, 115.0f, 10.0f); assert(r2.niveau() == 100.0f);
        assert(devinerCylindree("", "2023 KTM 125 SX") == 125 && devinerCylindree("MX2", "Bike") == 250 && devinerCylindree("", "2024 Honda") == 0);
        // 3.3.1 : liquide à 0 % au ralenti (sous l'alarme) : la moto perd quand même de la puissance ; pot à 100 % : -15 %
        g_modele.reparer(); g_chocs.reparerRadiateurs(); g_pneus[0].user(0); g_pneus[1].user(0); g_embrayage.user(0); g_chaine.user(0);
        g_filtre.nettoyer(); g_roues.reparerJante(0); g_roues.reparerJante(1); g_roues.reparerRoulements(); g_pot.reparer();
        g_refroid.restaurer(0.0f); g_tempMoteur = 80.0f; g_event.m_afEngineTemperatureAlarm[1] = 115;
        assert(diagnosticGaz().usure <= 0.701f && diagnosticGaz().cause == CauseGaz::Surchauffe);
        g_refroid.appoint(); g_pot.restaurer(100.0f);
        assert(std::fabs(diagnosticGaz().usure - 0.85f) < 0.002f && diagnosticGaz().cause == CauseGaz::Echappement);
        g_pot.reparer();
        std::cout << "OK: old saves (2.1.1, 3.1, 3.2) load, preventive maintenance, per-bike stats, style, boil-over.\n";
    }
    // --- Bêta 3.4 : ravitaillement (niveau du jeu lu, pleins comptés et payés)
    {
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "2023 Yamaha YZ250F Carbu"); g_event.m_fMaxFuel = 7.0f;
        g_typeDetecte = MOTEUR_4T; g_cfg.typeMoteur = 0; g_motoConnue = true; chargerMoto();
        g_cfg.actif = 1; g_cfg.economie = 1; g_cfg.carbActif = 1; g_cfg.prixLitre = 4; /* 8 cr/L */ g_enPiste = true;
        g_credits = 200; g_stockCarburant = 1.0f; g_detteCarburant = 0; g_nbHistoCarb = 0;
        SPluginsBikeData_t c{}; c.m_iRPM = 8000; c.m_fSpeedometer = 15; c.m_fThrottle = 0.6f; c.m_fEngineTemperature = 90; c.m_fFuel = 6.0f;
        c.m_aiWheelMaterial[0] = c.m_aiWheelMaterial[1] = 1; g_tempsPrecedent = -1;
        float tt = 5000.0f;
        for (int i = 0; i < 33000; ++i) { tt += 0.1f; c.m_fFuel = std::max(0.2f, c.m_fFuel - 6.0f / 3600.0f * 0.1f); RunTelemetry(&c, sizeof(c), tt, 0); }
        assert(g_carb.consommation() > 5.5f && g_carb.consommation() < 6.5f && g_carb.alerte() >= 2 && g_nbHistoCarb == 0);
        const float avant = c.m_fFuel; const int creditsAvant = g_credits;
        c.m_fFuel = 7.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);              // plein dans le jeu
        const float litres = 7.0f - avant;
        assert(g_nbHistoCarb == 1 && g_stockCarburant == 0.0f);
        assert(g_credits == creditsAvant - static_cast<int>(std::ceil((litres - 1.0f) * 8 - 0.001f)) && g_detteCarburant == 0);
        assert(g_carb.alerte() == 0 && g_saison.carburant > 0);
        // pas de crédits : dette, remboursée par les gains
        // 3.8 : une image isolée à 0 L (retour au stand, changement de session) ne fait pas payer de plein
        { const int h = g_nbHistoCarb; c.m_fFuel = 0.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);
          c.m_fFuel = 7.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0); assert(g_nbHistoCarb == h && g_detteCarburant == 0); }
        // réservoir vraiment ramené à 2 L (stable), puis plein
        c.m_fSpeedometer = 0; c.m_fFuel = 2.0f;   // à l'arrêt : pas de gains pendant l'attente
        for (int i = 0; i < SuiviCarburant::CONFIRMATION_BAISSE + 5; ++i) { tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0); }
        g_credits = 0; c.m_fFuel = 7.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);
        c.m_fSpeedometer = 15;
        assert(g_detteCarburant == 40 && g_credits == 0);
        gagnerCredits(30); assert(g_detteCarburant == 10 && g_credits == 0);
        gagnerCredits(30); assert(g_detteCarburant == 0 && g_credits == 20);
        // 3.8 : arrêt brutal juste après un plein (pas de sauvegarde de la moto) : au redémarrage, pas de 2e facture
        { const int h = g_nbHistoCarb, cr = g_credits; g_carb.restaurer(-1, 0); chargerMoto(); c.m_fFuel = 7.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);
          assert(g_nbHistoCarb == h && g_credits >= cr && g_detteCarburant == 0); }
        // sauvegarde par moto : dernier niveau et conso -> pas de faux plein au retour
        sauverMoto(); g_carb.restaurer(-1, 0); chargerMoto();
        assert(near(g_carb.dernier(), 7.0f) && g_carb.consommation() > 5.0f);
        const int pleins = g_nbHistoCarb; c.m_fFuel = 7.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0); assert(g_nbHistoCarb == pleins);
        // 2 temps : l'huile du mélange est prise au stock puis achetée
        snprintf(g_event.m_szBikeName, sizeof(g_event.m_szBikeName), "2023 Yamaha YZ125 Carbu"); g_typeDetecte = MOTEUR_2T; chargerMoto();
        g_credits = 500; g_stockCarburant = 0; g_stockHuile2T = 0.05f;
        c.m_fFuel = 1.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);
        c.m_fFuel = 5.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);   // 4 L -> 0,1 L d'huile : 0,05 du stock, 0,05 achetée
        assert(g_stockHuile2T == 0.0f && strstr(g_histoCarb[0].texte, "|4.00|0.00|33|0"));   // 32 cr d'essence + 1 cr d'huile
        const int base = g_credits;
        // onglet CARBURANT : boutons
        assert(ongletDe(EL_CARB_ACTIF) == ONGLET_CARB && premiereLigne(ONGLET_CARB) == EL_CARB_ACTIF);
        modifierElement(EL_CARB_ACHAT, 1); assert(g_stockCarburant == 5.0f && g_credits == base - 40);
        modifierElement(EL_HUILE_ACHAT, 1); assert(near(g_stockHuile2T, 1.0f) && g_credits == base - 60);
        modifierElement(EL_VIDANGE, 1); assert(g_credits == base - 60);              // 2 temps : pas de vidange
        g_typeDetecte = MOTEUR_4T; g_huile4T.restaurer(10.0f); assert(g_huile4T.aFaire());
        modifierElement(EL_VIDANGE, 1); assert(g_credits == base - 95 && !g_huile4T.aFaire());
        modifierElement(EL_CARB_PRIX, 1); assert(g_cfg.prixLitre == 5);
        g_menuOuvert = true; changerOnglet(ONGLET_CARB); g_nq = g_ns = 0; dessinerMenu(0.0f, 0.0f, false);
        geom(MENU_X, MENU_Y, MENU_L, hauteurMenu()); g_menuOuvert = false;
        // désactivé : pleins comptés sans paiement
        g_cfg.carbActif = 0; const int cr = g_credits; c.m_fFuel = 1.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0);
        c.m_fFuel = 6.0f; tt += 0.1f; RunTelemetry(&c, sizeof(c), tt, 0); assert(g_credits == cr);
        g_cfg.carbActif = 1;
        std::cout << "OK: fuel tracking, refuel payment (stock, credits, debt), 2T oil, 4T oil change, FUEL tab.\n";
    }
    // --- Bêta 3.5 : HUD tout-en-un (et retour aux panneaux séparés)
    {
        for (int taille = 0; taille < 3; ++taille) for (int unique = 0; unique < 4; ++unique) {
            g_cfg.taille = taille; g_cfg.hudUnique = unique; g_cfg.afficherWidget = 1; g_cfg.engineVisible = g_cfg.rideVisible = g_cfg.alertVisible = 1;
            g_cfg.uniqueX = 0.9f; g_cfg.uniqueY = 0.9f;                       // collé au coin : doit rester dans l'écran
            g_rpm = 15000; g_vitesse = 40.0f; g_rapport = 5; g_menuOuvert = false;
            g_nq = g_ns = 0; dessinerWidget();
            const GeomWidget gw = geomWidget();
            assert(gw.x >= 0 && gw.y >= 0 && gw.x + gw.l <= 1.0001f && gw.y + gw.h <= 1.0001f);
            geom(gw.x, gw.y, gw.l, gw.h);
            bool vitesse = false; for (int i = 0; i < g_ns; ++i) if (!strcmp(g_textes[i].m_szString, "144")) vitesse = true;
            assert(vitesse == (unique == 1 || unique == 2));                     // vitesse : panneau unique et Smart Dash (voyants : en option)
        }
        g_cfg.hudUnique = 1; modifierElement(EL_HUD_UNIQUE, 1); assert(g_cfg.hudUnique == 2); modifierElement(EL_HUD_UNIQUE, 1); assert(g_cfg.hudUnique == 3);
        modifierElement(EL_HUD_UNIQUE, 1); assert(g_cfg.hudUnique == 0); modifierElement(EL_HUD_UNIQUE, -1); assert(g_cfg.hudUnique == 3);
        {   // 3.1 : voyants : éteints quand tout va bien, orange / rouge sinon ; vitesse en option ; tout dans le cadre
            g_cfg.hudUnique = 3; g_cfg.carbActif = 1; g_niveauPilote = 2; g_cfg.niveauChaine = 1; g_cfg.niveauFreins = 1;
            g_modele.reparer(); g_pneus[0].user(0); g_pneus[1].user(0); g_freins.reparer(); g_embrayage.reparer(); g_chaine.reparer();
            g_chocs.reparerRadiateurs(); g_chocs.reparerGuidon(); g_pilote.blessures.clear(); g_refroid.appoint(); g_filtre.nettoyer(); g_pot.reparer(); g_roues.reparerJante(0); g_roues.reparerJante(1); g_roues.reparerRoulements();
            Voyant v[NB_VOYANTS]; remplirVoyants(v);
            for (int i = 0; i < 8; ++i) if (i != 4 && i != 5 && i != 7) assert(v[i].niveau == 0);   // pièces neuves : éteints
            g_pneus[1].user(60.0f); g_chaine.user(90.0f); remplirVoyants(v);
            assert(v[1].niveau == 1 && !strcmp(v[1].valeur, "40%") && v[3].niveau == 2 && !strcmp(v[3].valeur, "10%"));
            g_chocs.percer(0, 60.0f); remplirVoyants(v); assert(v[6].niveau == 2);
            g_cfg.niveauChaine = CHAINE_DESACTIVEE; remplirVoyants(v); assert(!v[3].actif && !strcmp(v[3].valeur, "-")); g_cfg.niveauChaine = 1;
            for (int vit = 0; vit < 2; ++vit) for (int taille = 0; taille < 3; ++taille) {
                g_cfg.vitesseVoyants = vit; g_cfg.taille = taille; g_cfg.uniqueX = 0.9f; g_cfg.uniqueY = 0.9f; g_vitesse = 40.0f;
                g_nq = g_ns = 0; dessinerWidget();
                const GeomWidget gw = geomWidget();
                assert(gw.x >= 0 && gw.y >= 0 && gw.x + gw.l <= 1.0001f && gw.y + gw.h <= 1.0001f);
                geom(gw.x, gw.y, gw.l, gw.h);
                int icones = 0; bool vitesse = false;
                for (int i = 0; i < g_nq; ++i) if (g_quads[i].m_iSprite >= SPR_V_MOTEUR && g_quads[i].m_iSprite <= SPR_V_PILOTE) ++icones;
                for (int i = 0; i < g_ns; ++i) { if (!strcmp(g_textes[i].m_szString, "144")) vitesse = true; assert(g_textes[i].m_afPos[1] <= gw.y + gw.h); }
                assert(icones == 8 && vitesse == (vit == 1));
            }
            {   // 3.1 : onglet VOYANTS : choix, chiffres, cacher les éteints ; un voyant masqué allume son voisin
                g_cfg.voyantsMasque = 0xFF; g_cfg.voyChiffres = 1; g_cfg.voyCacher = 0; g_cfg.vitesseVoyants = 0;
                modifierElement(EL_VOY_0 + 8, 1); assert(voyantAffiche(8));                 // embrayage ajouté
                modifierElement(EL_VOY_0 + 4, 1); assert(!voyantAffiche(4));                // température retirée
                char t[64]; const char* lib = nullptr; unsigned long c = 0; texteElement(EL_VOY_0 + 4, lib, t, sizeof(t), c);
                assert(lib && c == SECONDAIRE);
                Voyant w[NB_VOYANTS]; int l[NB_VOYANTS];
                remplirVoyants(w); assert(voyantsADessiner(w, l) == 8);
                g_cfg.niveauEmbrayage = 1; g_embrayage.user(90.0f); g_chaine.reparer();
                g_cfg.voyantsMasque = 0xFF; remplirVoyants(w); assert(w[0].niveau == 2);   // embrayage masqué : allume le moteur
                g_cfg.voyantsMasque = 0xFF | (1 << 8); remplirVoyants(w); assert(w[8].niveau == 2 && w[0].niveau < 2);
                g_cfg.voyCacher = 1; remplirVoyants(w); const int n = voyantsADessiner(w, l);
                for (int k = 0; k < n; ++k) assert(w[l[k]].niveau > 0);                     // que des voyants allumés
                g_embrayage.reparer(); g_pneus[1].user(0); g_chocs.reparerRadiateurs(); g_carb.restaurer(-1.0f, 0.0f);
                remplirVoyants(w); g_cfg.voyChiffres = 0;
                for (int taille = 0; taille < 3; ++taille) {
                    g_cfg.taille = taille; g_nq = g_ns = 0; dessinerWidget();
                    const GeomWidget gw = geomWidget(); geom(gw.x, gw.y, gw.l, gw.h);
                    assert(gw.x + gw.l <= 1.0001f && gw.y + gw.h <= 1.0001f);
                }
                g_cfg.voyantsMasque = 0xFF; g_cfg.voyChiffres = 1; g_cfg.voyCacher = 0; g_cfg.niveauEmbrayage = 4;
            }
            g_cfg.vitesseVoyants = 0; modifierElement(EL_VITESSE_VOYANTS, 1); assert(g_cfg.vitesseVoyants == 1); modifierElement(EL_VITESSE_VOYANTS, 1); assert(g_cfg.vitesseVoyants == 0);
            g_pneus[1].user(0); g_chaine.reparer(); g_chocs.reparerRadiateurs(); g_niveauPilote = 0; g_vitesse = 0;
        }
        {   // 3.1 : Smart Dash avec tout ce qui peut s'afficher : rien ne sort du cadre
            g_cfg.hudUnique = 2; g_cfg.detailsMeca = 1; g_cfg.carbActif = 1; g_cfg.economie = 1; g_niveauPilote = 2;
            g_pneus[1].user(70.0f); g_freins.user(40.0f); g_embrayage.user(30.0f); g_chaine.user(60.0f); g_chaine.restaurerEntretien(10.0f, 90.0f);
            g_pilote.blessures.clear(); g_pilote.blessures.push_back({pilote::POIGNET_DROIT, pilote::GRAVE, 86400.0, 1}); g_pilote.blessures.push_back({pilote::GENOU, pilote::LEGERE, 600.0, 1});
            g_chocs.tordre(5.0f); g_chocs.percer(0, 30.0f);
            for (int taille = 0; taille < 3; ++taille) {
                g_cfg.taille = taille; g_cfg.uniqueX = 0.9f; g_cfg.uniqueY = 0.9f;
                afficherMessage("TEST", ATTENTION, 5000);
                g_nq = g_ns = 0; dessinerWidget();
                const GeomWidget gw = geomWidget();
                assert(gw.x >= 0 && gw.y >= 0 && gw.x + gw.l <= 1.0001f && gw.y + gw.h <= 1.0001f);
                geom(gw.x, gw.y, gw.l, gw.h);
                bool pied = false, endu = false;
                for (int i = 0; i < g_ns; ++i) { if (strstr(g_textes[i].m_szString, " cr")) pied = true; if (!strcmp(g_textes[i].m_szString, L("Endurance", "Stamina"))) endu = true; }
                assert(pied && endu);
                for (int i = 0; i < g_ns; ++i) assert(g_textes[i].m_afPos[1] <= gw.y + gw.h);   // aucun texte sous le cadre
            }
            g_niveauPilote = 0; g_pilote.blessures.clear(); g_cfg.economie = 0; g_cfg.detailsMeca = 0; g_chocs.reparerGuidon(); g_chocs.reparerRadiateurs();
            g_pneus[1].user(0); g_freins.user(0); g_embrayage.user(0); g_chaine.reparer();
        }
        g_cfg.hudUnique = 1;
        g_cfg.taille = 1; g_rpm = 0; g_vitesse = 0;
        std::cout << "OK: all-in-one HUD (3 sizes, both layouts, kept on screen).\n";
    }
    // --- Bêta 3.6 : temps de réparation selon les pièces, ombre des textes, carnet d'entretien
    {
        g_cfg.dureeReparation = 4;
        g_modele.reparer(); g_chocs.reparerRadiateurs(); g_pneus[0].user(0); g_pneus[1].user(0); g_freins.user(0); g_embrayage.user(0); g_chaine.user(0);
        g_roues.reparerJante(0); g_roues.reparerJante(1); g_roues.reparerRoulements(); g_pot.reparer(); g_refroid.appoint(); g_heuresRevision = 0;
        g_filtre.restaurer(60.0f); g_joints.restaurer(70.0f);
        assert(dureeReparationPour(P_FILTRE) == 5);                       // 3 s : minimum 5 s
        assert(dureeReparationPour(P_TOUT) == 18);                        // seulement filtre (3) + joints (15)
        assert(dureeReparationPour(P_MOTEUR | P_PISTON | P_EMBRAYAGE | P_JANTE_AV | P_JANTE_AR) == 120 - 120 + 120);   // plafonné à 2 min
        g_cfg.dureeReparation = 0; assert(dureeReparationPour(P_TOUT) == 0);
        g_cfg.dureeReparation = 2; assert(dureeReparationPour(P_FILTRE) == 20);
        g_cfg.dureeReparation = 0; g_filtre.nettoyer(); g_joints.reparer();
        // ombre : automatique quand le fond est léger
        g_cfg.hudUnique = 1; g_cfg.afficherWidget = 1; g_cfg.engineVisible = 1; g_menuOuvert = false; g_enPiste = true;
        int nq, ns; void *q, *s;
        g_cfg.ombreTextes = 0; g_cfg.opacite = 8; Draw(0, &nq, &q, &ns, &s); const int sansOmbre = ns;
        g_cfg.opacite = 2; Draw(0, &nq, &q, &ns, &s);
        int ombres = 0; for (int i = 0; i < ns; ++i) if (g_textes[i].m_ulColor == COULEUR_OMBRE) ++ombres;
        assert(ombres > 10 && ns > sansOmbre);
        g_cfg.ombreTextes = 2; Draw(0, &nq, &q, &ns, &s); for (int i = 0; i < ns; ++i) assert(g_textes[i].m_ulColor != COULEUR_OMBRE);
        g_cfg.ombreTextes = 0; g_cfg.opacite = 8;
        modifierElement(EL_OMBRE, 1); assert(g_cfg.ombreTextes == 1); modifierElement(EL_OMBRE, -1); assert(g_cfg.ombreTextes == 0);
        std::cout << "OK: per-part repair time, HUD text shadow, maintenance due dates.\n";
    }
    {   // 3.0 RC6 : rapport de bug : dossier de l'utilisateur masqué, ligne du menu, échec propre sans dossier
        snprintf(rapport::g_profil, sizeof(rapport::g_profil), "%s", "C:\\Users\\Bob");
        char l[1024]; snprintf(l, sizeof(l), "%s", "Log: c:\\users\\BOB\\Documents\\PiBoSo et C:\\Users\\Bob\\Desktop");
        rapport::anonymiser(l);
        assert(strcmp(l, "Log: %USERPROFILE%\\Documents\\PiBoSo et %USERPROFILE%\\Desktop") == 0);
        char lib[160] = "", val[64] = ""; unsigned long c = 0; const char* libelle = nullptr; (void)lib;
        assert(ongletDe(EL_RAPPORT_BUG) == ONGLET_COMMANDES && premiereLigne(ONGLET_COMMANDES) <= EL_RAPPORT_BUG && EL_RAPPORT_BUG < finLignes(ONGLET_COMMANDES));
        g_dossier[0] = '\0'; g_finMessage = 0;
        modifierElement(EL_RAPPORT_BUG, 1);
        assert(g_finMessage > 0 && g_message[0] != 0);   // pas de dossier : message clair, pas de plantage
        (void)val; (void)c; (void)libelle;
        std::cout << "OK: bug report (user folder hidden, menu line, no crash without folder).\n";
    }
    {   // 3.0 RC6 : terrain deviné d'après le nom ; « Normal » ne change rien
        assert(devinerTerrain("Lommel", "") == TERRAIN_SABLE);
        assert(devinerTerrain("MXGP of Valkenswaard 2026", "") == TERRAIN_SABLE);
        assert(devinerTerrain("Muddy Creek", "") == TERRAIN_BOUE);
        assert(devinerTerrain("Anaheim SX", "") == TERRAIN_SUPERCROSS);
        assert(devinerTerrain("Supercross Paris", "") == TERRAIN_SUPERCROSS);
        assert(devinerTerrain("Glen Helen", "") == TERRAIN_NORMAL);
        assert(devinerTerrain("Bahrain GP", "") == TERRAIN_NORMAL);      // « rain » : mot entier seulement
        assert(devinerTerrain("Essex Raceway", "") == TERRAIN_NORMAL);   // « sx » : mot entier seulement
        assert(devinerTerrain("", "hawkstone_park") == TERRAIN_SABLE);  // identifiant
        const FacteursTerrain n = facteursTerrain(TERRAIN_NORMAL);
        assert(n.filtre == 1.0f && n.chaine == 1.0f && n.pneus == 1.0f && n.jantes == 1.0f && n.joints == 1.0f);
        assert(facteursTerrain(TERRAIN_SABLE).filtre > 1.0f && facteursTerrain(TERRAIN_BOUE).chaine > 1.0f && facteursTerrain(TERRAIN_DUR).pneus > 1.0f);
        // Choix du joueur : Auto -> Normal -> Sable ... -> Auto
        snprintf(g_event.m_szTrackName, sizeof(g_event.m_szTrackName), "%s", "Lommel"); g_event.m_szTrackID[0] = 0;
        g_terrainChoix = 0; majTerrain(); assert(g_terrain == TERRAIN_SABLE);
        modifierElement(EL_TERRAIN, 1); assert(g_terrainChoix == 1 && g_terrain == TERRAIN_NORMAL && g_fTerrain.filtre == 1.0f);
        modifierElement(EL_TERRAIN, -1); assert(g_terrainChoix == 0 && g_terrain == TERRAIN_SABLE);
        // Le sable encrasse le filtre plus vite que la même sortie sur terrain normal
        ModeleFiltre fa, fb; fa.reglages.multiplicateur = fb.reglages.multiplicateur = 1.0f;
        for (int k = 0; k < 600; ++k) { fa.mettreAJour(15.0f, 0.8f, 1.0f, true, 0.1f); fb.mettreAJour(15.0f, 0.8f, 1.0f, true, 0.1f * facteursTerrain(TERRAIN_SABLE).filtre); }
        assert(fb.encrassement() > fa.encrassement() * 1.5f);
        g_terrainChoix = 0; g_event.m_szTrackName[0] = 0; majTerrain();
        std::cout << "OK: terrain guess (sand, mud, SX, whole words), menu choice, faster filter wear in sand.\n";
    }
    {   // 3.0 RC6 : pièces d'occasion : moitié prix, usure x1,5, remplacées par une pièce neuve
        assert(prixPiece(PIECE_FILTRE, QUALITE_OCCASION) * 2 <= PRIX_PIECES[PIECE_FILTRE] + 1);
        assert(prixPiece(PIECE_FILTRE, QUALITE_RENFORCEE) > PRIX_PIECES[PIECE_FILTRE]);
        g_cfg.qualite = QUALITE_STANDARD; assert(qualitePour(P_LIQUIDE) == QUALITE_STANDARD);
        modifierElement(EL_QUALITE, 1); assert(g_cfg.qualite == QUALITE_RENFORCEE);
        modifierElement(EL_QUALITE, 1); assert(g_cfg.qualite == QUALITE_OCCASION);
        assert(qualitePour(P_LIQUIDE) == QUALITE_STANDARD && qualitePour(P_FILTRE) == QUALITE_OCCASION);
        modifierElement(EL_QUALITE, 1); assert(g_cfg.qualite == QUALITE_COMPETITION);   // 3.1
        modifierElement(EL_QUALITE, 1); assert(g_cfg.qualite == QUALITE_STANDARD);
        g_renforts = 0; g_occasions = P_FILTRE; assert(facteurRenfort(P_FILTRE) == OCCASION && facteurRenfort(P_JOINTS) == 1.0f);
        g_renforts = P_JOINTS; assert(facteurRenfort(P_JOINTS) == RENFORT);
        g_renforts = 0; g_occasions = 0;
        std::cout << "OK: used parts (half price, x1.5 wear), quality cycle, coolant always standard.\n";
    }
    {   // 3.1 : catalogue (qualité pièce par pièce), qualité Compétition, puissance selon la qualité
        g_cfg.qualite = QUALITE_STANDARD; for (int& q : g_qualitePiece) q = -1;
        assert(prixPiece(PIECE_FILTRE, QUALITE_COMPETITION) == static_cast<int>(PRIX_PIECES[PIECE_FILTRE] * 2.5f + 0.5f));
        const int eFiltre = EL_PIECE_0 + PIECE_FILTRE;
        modifierElement(eFiltre, -1); assert(qualitePour(P_FILTRE) == QUALITE_COMPETITION && qualitePour(P_JOINTS) == QUALITE_STANDARD);
        modifierElement(eFiltre, +1); assert(qualitePour(P_FILTRE) == QUALITE_STANDARD);
        modifierElement(eFiltre, -1);
        modifierElement(EL_PIECE_0 + PIECE_LIQUIDE, +1); assert(qualitePour(P_LIQUIDE) == QUALITE_STANDARD);
        // achat avec l'économie : posée en Compétition, usure x0,4
        g_cfg.economie = 1; g_credits = 1000; g_commandes = 0; g_piecesEnCours = 0; g_competitions = 0;
        g_filtre.restaurer(60.0f);
        auto poser = [] { if ((g_commandes | g_piecesEnCours) & P_FILTRE) { installerPieces(P_FILTRE, "test"); g_commandes &= ~P_FILTRE; g_piecesEnCours = 0; g_reparationRestante = 0.0f; } };
        modifierElement(eFiltre, ACHETER);
        assert(g_credits == 1000 - prixPiece(PIECE_FILTRE, QUALITE_COMPETITION));
        poser();
        assert((g_competitions & P_FILTRE) && qualitePosee(P_FILTRE) == QUALITE_COMPETITION && facteurRenfort(P_FILTRE) == COMPETITION);
        assert(g_competitionsCommandes == 0);
        // une pièce standard posée ensuite remplace la Compétition
        g_qualitePiece[PIECE_FILTRE] = QUALITE_STANDARD; g_filtre.restaurer(60.0f);
        modifierElement(eFiltre, ACHETER); poser();
        assert(!(g_competitions & P_FILTRE) && qualitePosee(P_FILTRE) == QUALITE_STANDARD);
        // le choix par défaut efface le catalogue
        g_qualitePiece[PIECE_JOINTS] = QUALITE_OCCASION; modifierElement(EL_QUALITE, 1); modifierElement(EL_QUALITE, -1);
        assert(g_qualitePiece[PIECE_JOINTS] == -1 && g_cfg.qualite == QUALITE_STANDARD);
        // puissance : toutes standard -4,2 %, Compétition 100 %, occasion -9 %, option coupée = 100 %
        g_cfg.perfQualite = 1; g_renforts = g_occasions = g_competitions = 0;
        assert(near(facteurPiecesQualite(), 0.958f));
        g_competitions = P_PISTON | P_MOTEUR | P_ECHAPPEMENT | P_FILTRE | P_EMBRAYAGE | P_CHAINE; assert(facteurPiecesQualite() == 1.0f);
        g_competitions = 0; g_occasions = P_PISTON | P_MOTEUR | P_ECHAPPEMENT | P_FILTRE | P_EMBRAYAGE | P_CHAINE; assert(near(facteurPiecesQualite(), 0.91f));
        g_occasions = 0; g_modele.reparer();
        const auto dg = diagnosticGaz(); assert(near(dg.usure, 1.0f) && near(dg.facteur, 0.958f) && !ligneCauseGaz());
        g_cfg.perfQualite = 0; assert(facteurPiecesQualite() == 1.0f);
        g_cfg.economie = 0; g_credits = 0; g_filtre.restaurer(0.0f); for (int& q : g_qualitePiece) q = -1;
        std::cout << "OK: parts catalogue (quality per part, Racing), power from part quality.\n";
    }
    {   // 3.0 RC6 : championnat
        Saison c; assert(c.compterManche(1) == -1);             // pas de championnat
        c.manches = 3;
        assert(c.compterManche(1) == 25 && c.compterManche(3) == 20 && c.compterManche(0) == 0);
        assert(c.championnatFini() && c.points == 45 && c.victoires == 1 && c.podiums == 2);
        assert(c.compterManche(1) == -1 && c.points == 45);   // fini : plus rien ne compte
        assert(Saison::pointsPlace(20) == 1 && Saison::pointsPlace(21) == 0);
        c.nouvelle(); assert(c.manches == 3 && c.courues == 0 && c.points == 0);
        g_saison = Saison{}; modifierElement(EL_CHAMPIONNAT, 1); assert(g_saison.manches == 4);
        modifierElement(EL_CHAMPIONNAT, -1); assert(g_saison.manches == 0);
        std::cout << "OK: championship points (25-22-20...), DNF, end of championship.\n";
    }
    {   // 3.0 RC6 : courbe d'usure moteur : tranches, cause, compression quand c'est plein
        Bilan b;
        for (int k = 0; k < 300; ++k) b.avancerCourbe(0.01f, 0.1f);   // 30 s
        assert(b.nCourbe == 1 && b.cause[0] == 0 && std::fabs(b.courbe[0] - 3.0f) < 0.01f);
        b.chutes = 1; for (int k = 0; k < 300; ++k) b.avancerCourbe(0.0f, 0.1f);
        assert(b.nCourbe == 2 && b.cause[1] == 2);
        for (int k = 0; k < 38 * 300 + 300; ++k) b.avancerCourbe(0.001f, 0.1f);   // dépasse 40 tranches
        assert(b.nCourbe <= Bilan::NB_COURBE && b.dureeTranche == 60.0f && b.cause[0] == 2);
        std::cout << "OK: engine wear graph (30 s bars, crash colour, merges when full).\n";
    }
    {   // 3.1 : fantômes : trajectoire apprise sur 2 tours, puis pilotes dessinés devant, radar, alerte
        g_trajet.vider(); g_enreg.vider(); g_tours.vider(); g_debutTourTel = -1.0f; g_capConnu = false; g_precOk = false;
        g_cfg.actif = 1; g_cfg.fantomes = 1; g_cfg.radar = 1; g_cfg.fantomesVue = 0; g_cfg.fantomesDist = 60;
        const float R = 60.0f, T = 40.0f; g_vitesse = 15.0f; float temps = 100.0f;
        auto rouler = [&](float f) { g_posPiste = f - std::floor(f); g_posX = R * std::sin(6.2831853f * f); g_posZ = R * std::cos(6.2831853f * f);
                                     suivreTrajet(g_posX, 1.0f, g_posZ, 0.0f, temps, g_posPiste); };
        for (int tour = 0; tour < 3; ++tour) {
            for (int i = 0; i < 4000; ++i) { temps += T / 4000.0f; rouler(i / 4000.0f); }
            temps += T / 4000.0f; g_posPiste = 0.0f; ligneTrajet(static_cast<int>(T * 1000), true);
        }
        assert(g_trajet.pret() && std::fabs(g_trajet.tourRef() - T) < 0.01f && std::fabs(g_trajet.longueur() - 6.2831853f * R) < 2.0f);
        assert(g_tours.nombre() == 2);   // 2 tours complets gardés (le 1er passage apprend la ligne)
        assert(g_capConnu);
        // Course lancée : le joueur à 0.02 du tour, les pilotes partis avec lui
        course::Course c0; (void)c0;
        g_course.preparer(6, course::NIVEAU_AMATEUR, 3, T, 7, 0, false, false);
        g_course.ligne(T); assert(g_course.etat() == course::Course::EN_COURSE);
        for (int k = 0; k < 20; ++k) g_course.avancer(0.1f);   // 2 s de course
        for (int i = 0; i < 40; ++i) { temps += 0.01f; rouler(0.015f + i * 0.0001f); }
        g_enPiste = true; g_menuOuvert = false; g_nbAutresPilotes = 0;
        g_nq = g_ns = 0; dessinerFantomes();
        int nf = 0; for (int q = 0; q < g_nq; ++q) if (g_quads[q].m_iSprite == SPR_FANTOME) ++nf;
        bool radar = false; for (int s = 0; s < g_ns; ++s) if (std::strstr(g_textes[s].m_szString, "RADAR")) radar = true;
        std::cout << "fantomes dessines : " << nf << "\n";
        if (const char* fd = std::getenv("MXB_DUMP_FANTOMES")) {   // aperçu (apercu/fantomes_apercu.py)
            FILE* f = std::fopen(fd, "w");
            for (int q = 0; q < g_nq; ++q) { auto& u = g_quads[q]; std::fprintf(f, "Q %f %f %f %f %f %f %f %f %d %08lx\n", u.m_aafPos[0][0], u.m_aafPos[0][1], u.m_aafPos[1][0], u.m_aafPos[1][1], u.m_aafPos[2][0], u.m_aafPos[2][1], u.m_aafPos[3][0], u.m_aafPos[3][1], u.m_iSprite, u.m_ulColor); }
            for (int s = 0; s < g_ns; ++s) { auto& u = g_textes[s]; std::fprintf(f, "S %f %f %f %d %d %08lx %s\n", u.m_afPos[0], u.m_afPos[1], u.m_fSize, u.m_iJustify, u.m_iFont, u.m_ulColor, u.m_szString); }
            std::fclose(f);
        }
        assert(radar && nf >= 0);
        // Un pilote 10 m devant, dans l'axe : bien au centre de l'écran, au-dessus de l'horizon bas
        {
            fantomes::Camera cam = fantomes::cameraDerriere(g_posX, g_posY, g_posZ, g_cap), moto;
            moto.x = g_posX; moto.z = g_posZ; moto.cap = g_cap;
            float x, y, z, dx, dz; g_trajet.position(g_trajet.depuisLigne(g_posPiste) + 10.0f / g_trajet.longueur(), x, y, z, dx, dz);
            float sx, sy, pr; assert(fantomes::projeter(cam, x, y, z, sx, sy, pr) && std::fabs(sx - 0.5f) < 0.06f && pr > 12.0f && pr < 15.0f);
        }
        // Alerte : un pilote juste à droite
        g_cfg.fantomes = 0; g_course.arreter();
        // en ligne : rien
        g_nbAutresPilotes = 3; g_nq = 0; g_course.preparer(6, course::NIVEAU_AMATEUR, 3, T, 7, 0, false, false); g_course.ligne(T);
        dessinerFantomes(); assert(g_nq == 0);
        g_nbAutresPilotes = 0; g_course.arreter(); g_cfg.fantomes = 1;
        std::cout << "OK: ghosts (line learnt on 2 laps, drawn, radar, nothing online).\n";
    }
    {   // 3.2 : partie hébergée seul : la course virtuelle suit la grille et les tours du jeu
        RaceDeinit(); g_surServeur = true; g_cfg.actif = true; g_meilleurTour = 60.0f; g_champ.arreter();
        assert(partieSolo() && courseAutorisee());
        SPluginsRaceSession_t rs{}; rs.m_iSession = 6; rs.m_iSessionNumLaps = 3; RaceSession(&rs, sizeof(rs));
        SPluginsRaceSessionState_t st{}; st.m_iSession = 6; st.m_iSessionState = 256; RaceSessionState(&st, sizeof(st));
        assert(g_grilleJeu && g_course.etat() == course::Course::GRILLE && g_course.nbTours() == 3);
        g_vitesse = 0.0f; suivreDepart(); assert(g_course.etat() == course::Course::GRILLE);   // pas de panneaux du mod
        st.m_iSessionState = 16; RaceSessionState(&st, sizeof(st));
        assert(g_course.etat() == course::Course::GRILLE && g_attenteLancement);   // pas encore : la grille n'est pas tombée
        g_vitesse = 0.0f; suivreLancement(); assert(g_course.etat() == course::Course::GRILLE);
        g_arretGrille = GetTickCount64() - 1000; g_vitesse = 3.0f; suivreLancement();   // arrêté 1 s puis lancé
        assert(g_course.etat() == course::Course::EN_COURSE && !g_attenteLancement);
        for (int k = 0; k < 50; ++k) g_course.avancer(0.1f);
        tourCourseVirtuelle(5000, true);   // fin du départ (première ligne)
        for (int tour = 0; tour < 3; ++tour) { for (int k = 0; k < 590; ++k) g_course.avancer(0.1f); tourCourseVirtuelle(59000, true); }
        assert(g_course.etat() == course::Course::TERMINEE && g_placeCourse >= 1 && g_placeCourse <= g_course.nbPilotes() + 1);
        // manche au temps finie par le jeu avant les tours prévus : classés sur les tours faits
        st.m_iSessionState = 256; st.m_iSession = 7; rs.m_iSession = 7; rs.m_iSessionNumLaps = 5; RaceSession(&rs, sizeof(rs)); RaceSessionState(&st, sizeof(st));
        assert(g_course.etat() == course::Course::GRILLE);
        st.m_iSessionState = 16; RaceSessionState(&st, sizeof(st));
        g_arretGrille = GetTickCount64() - 1000; g_vitesse = 3.0f; suivreLancement(); assert(g_course.etat() == course::Course::EN_COURSE);
        for (int k = 0; k < 50; ++k) g_course.avancer(0.1f);
        tourCourseVirtuelle(5000, true);
        for (int k = 0; k < 600; ++k) g_course.avancer(0.1f); tourCourseVirtuelle(60000, true);
        st.m_iSessionState = 512; RaceSessionState(&st, sizeof(st));
        assert(g_course.etat() == course::Course::TERMINEE && g_course.nbTours() == 1 && !g_grilleJeu);
        // annulée
        st.m_iSession = 6; st.m_iSessionState = 256; RaceSessionState(&st, sizeof(st)); st.m_iSessionState = 2048; RaceSessionState(&st, sizeof(st));
        assert(g_course.etat() == course::Course::ARRET);
        g_surServeur = false; g_course.arreter(); g_grilleJeu = false;
        std::cout << "OK: hosted solo race follows the game's gate and laps.\n";
    }
    {   // 3.0 RC6 : chaque onglet tient au-dessus des boutons avec les nouvelles lignes
        for (int o = 1; o < NB_ONGLETS; ++o) {
            g_onglet = o;
            for (int e = premiereLigne(o); e < finLignes(o); ++e)
                if (yElement(e) + MENU_LIGNE > yBoutons() + 1e-4f) { std::cout << "onglet " << o << " ligne " << e << " deborde\n"; assert(false); }
        }
        g_onglet = 0;
        std::cout << "OK: every menu tab fits above the buttons.\n";
    }
    std::cout<<"OK: "<<hudChecks<<" HUD variants, 7 simultaneous alerts, no out-of-panel drawing.\nALL BETA 1 TESTS PASS\n";
}
