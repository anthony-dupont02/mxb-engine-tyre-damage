// ============================================================================
// casse.cpp - mxb_engine_damage.dlo : « MXB Engine & Tyre Damage » 1.3
// Auteur : cross6200. Libre de partage sans modification (voir LICENCE.txt).
//
// Calcule l'usure moteur et les crevaisons à partir de la télémétrie,
// affiche un widget « Moteur » et un menu de réglages dans le style de
// MXBMRP3 (mêmes polices, couleurs et proportions), et publie les effets
// (gaz, direction) pour la manette virtuelle mxb_casse.dli.
//
// Les textes de ce fichier sont en UTF-8 et compilés en CP1252 (l'encodage
// du jeu) grâce à -fexec-charset=CP1252 / /execution-charset:windows-1252.
//
// Style repris de MXBMRP3 (licence MIT, (c) thomas4f) : palette par défaut,
// polices EnterSansman / Roboto Mono, icônes Font Awesome (CC BY 4.0).
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mmsystem.h>
#include <vector>
#include <sstream>

#include "mxb_api.h"
#include "degats.h"
#include <atomic>
#include "freins.h"
#include "embrayage.h"
#include "profil_moteur.h"
#include "usure.h"
#include "chocs.h"
#include "entretien.h"   // Bêta 3.1 : filtre à air, joints de fourche, gains par place
#include "mecanique.h"   // Bêta 3.2 : roues, refroidissement, échappement, estimations HUD
#include "carburant.h"   // Bêta 3.4 : ravitaillement, huile 2T / vidange 4T
#include "terrain.h"   // 3.0 RC6 : sable, boue, sol dur, supercross
#include "pont.h"    // 2.1 : état partagé avec les autres plugins
#include "course_virtuelle.h"   // 3.1 : course contre des pilotes virtuels
#include "championnat.h"       // 3.1 : championnat contre les pilotes virtuels
#include "zone_reparation.h"    // 3.1 : zone de réparation au bord de la piste
#include "calendrier.h"         // 3.1 : calendrier du championnat virtuel
#include "depart.h"             // 3.2 : vrai chemin du départ arrêté
#include "champ_ligne.h"        // 3.2 : championnat en ligne entre joueurs, code de règles
#include "sponsors.h"          // 3.1 : contrats de sponsors
#include "fantomes.h"          // 3.1 : fantômes des pilotes virtuels
#include "coach.h"             // 3.2 : coach de pilotage
#include "../partage/mxbmrp3_outside_riders.h"   // 3.2 : pilotes virtuels montrés par MXBMRP3 (format de thomas4f, MIT)
#ifdef _WIN32
#include "rendu_fantomes_gl.h"   // 3.1 (test) : fantômes dans la 3D du jeu
#include "voix.h"                // 3.2 : voix du coach
#endif
#include "equipes.h"           // 3.1 : contrats d'équipe
#include "palmares.h"          // 3.1 : palmarès des championnats
#include "setuppilot/lab.h"   // SetupPilot MX (analyse des suspensions), intégré (2.0)
#include "traductions.h"
#include "etat_partage.h"
#include "pilote.h"   // 3.0 RC7 : fatigue et blessures du pilote
#include "secours.h"   // 3.0 RC7 : copie de secours des sauvegardes
#include "rodage.h"   // 3.1 : rodage des pièces neuves
#include "pression.h"   // 3.1 : pression des pneus
#include "ini_groupe.h"   // 3.1 : écritures d'INI groupées (l'image ne se fige plus pendant les sauvegardes)
#define WritePrivateProfileStringA ini_groupe::ecrire
#define GetPrivateProfileIntA ini_groupe::lireInt
#define GetPrivateProfileStringA ini_groupe::lireTexte
extern int g_seanceJeu;   // 3.2 (plus bas)

namespace
{
	// --- Palette (ABGR), celle de MXBMRP3 par défaut ---------------------------
	// Palette runtime : les thèmes changent sans modifier les couleurs d'état.
	unsigned long PRIMAIRE   = 0xFFFFFFFF;
	unsigned long SECONDAIRE = 0xFFBEBEBE;
	unsigned long TERTIAIRE  = 0xFF8C8C8C;
	unsigned long MUET       = 0xFF646464;
	unsigned long POSITIF    = 0xFF00D878;
	unsigned long ATTENTION  = 0xFF00A5FF;
	unsigned long NEGATIF    = 0xFF3030FF;
	unsigned long ACCENT     = 0xFF3C72FF;
	unsigned long FOND_UI    = 0xD91B1B1B;
	const char* const NOMS_THEMES[2][6] = {
		{"Racing", "Usine", "Discret", "MX Bleu", "Coucher de soleil", "Personnalisé"},
		{"Racing", "Factory", "Stealth", "MX Blue", "Sunset", "Custom"}};
	void appliquerTheme(int theme, unsigned long accentPersonnalise = 0xFF3C72FF)
	{
		// Les couleurs de diagnostic (vert/orange/rouge) restent constantes.
		switch (std::clamp(theme, 0, 5)) {
		case 1: ACCENT = 0xFF00A5FF; FOND_UI = 0xE0181D24; break; // Factory orange
		case 2: ACCENT = 0xFFB0B0B0; FOND_UI = 0xE0101010; break; // Stealth
		case 3: ACCENT = 0xFFFF9A30; FOND_UI = 0xE0161D25; break; // MX Blue
		case 4: ACCENT = 0xFF6C4CFF; FOND_UI = 0xE021171B; break; // Sunset
		case 5: ACCENT = accentPersonnalise; FOND_UI = 0xE0181818; break;
		default: ACCENT = 0xFF3C72FF; FOND_UI = 0xE0181818; break; // Racing
		}
	}

	unsigned long avecAlpha(unsigned long c, float a)
	{
		const unsigned long al = static_cast<unsigned long>(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f);
		return (c & 0x00FFFFFF) | (al << 24);
	}

	// --- Langue : 0 français, 1 anglais, 2 espagnol, 3 italien, 4 allemand, 5 portugais
	int g_langue = 0;
	inline const char* L(const char* fr, const char* en) { return traduire(g_langue, fr, en); }
	// Valeur d'un tableau de noms {{français...}, {anglais...}}
	#define N(tab, i) L((tab)[0][(i)], (tab)[1][(i)])

	// Noms des fichiers (dossier plugins et dossier de sauvegarde du jeu)
	#define NOM_PLUGIN "mxb_engine_damage"
	#define VERSION_MOD "3.1 bêta 2"

	// --- Polices et sprites (chemins relatifs au dossier plugins) ----------------
	enum { POLICE_TITRE = 1, POLICE_NORMALE = 2, POLICE_GRASSE = 3 };
	char g_polices[] =
		"mxb_engine_damage_data\\fonts\\EnterSansman-Italic.fnt\0"
		"mxb_engine_damage_data\\fonts\\RobotoMono-Regular.fnt\0"
		"mxb_engine_damage_data\\fonts\\RobotoMono-Bold.fnt\0";
	enum { SPR_JAUGE = 1, SPR_POINTEUR = 2, SPR_FERMER = 3, SPR_CLE = 4, SPR_FUMEE = 5, SPR_BOUE = 6, SPR_FISSURE = 7,
	       SPR_V_MOTEUR = 8, SPR_V_PNEUS, SPR_V_FREINS, SPR_V_CHAINE, SPR_V_TEMP, SPR_V_ESSENCE, SPR_V_LIQUIDE, SPR_V_PILOTE, SPR_V_EMBRAYAGE, SPR_V_FILTRE, SPR_V_JANTES, SPR_V_JOINTS, SPR_FANTOME, NB_SPRITES = 20 };   // 3.1 : voyants (Tabler Icons, MIT)
	char g_sprites[] =
		"mxb_engine_damage_data\\icons\\hud-gauge.tga\0"
		"mxb_engine_damage_data\\icons\\pointer.tga\0"
		"mxb_engine_damage_data\\icons\\xmark.tga\0"
		"mxb_engine_damage_data\\icons\\wrench.tga\0"
		"mxb_engine_damage_data\\icons\\smoke.tga\0"
		"mxb_engine_damage_data\\icons\\mud.tga\0"
		"mxb_engine_damage_data\\icons\\crack.tga\0"
		"mxb_engine_damage_data\\icons\\v-engine.tga\0"
		"mxb_engine_damage_data\\icons\\v-tyre.tga\0"
		"mxb_engine_damage_data\\icons\\v-brake.tga\0"
		"mxb_engine_damage_data\\icons\\v-chain.tga\0"
		"mxb_engine_damage_data\\icons\\v-temp.tga\0"
		"mxb_engine_damage_data\\icons\\v-fuel.tga\0"
		"mxb_engine_damage_data\\icons\\v-coolant.tga\0"
		"mxb_engine_damage_data\\icons\\v-rider.tga\0"
		"mxb_engine_damage_data\\icons\\v-clutch.tga\0"
		"mxb_engine_damage_data\\icons\\v-filter.tga\0"
		"mxb_engine_damage_data\\icons\\v-rim.tga\0"
		"mxb_engine_damage_data\\icons\\v-seals.tga\0"
		"mxb_engine_damage_data\\icons\\rider-ghost.tga\0";   // 3.1 : fantômes

	// Le jeu dessine dans une zone 16:9 : un carré fait h * 9/16 de large.
	constexpr float CARRE = 9.0f / 16.0f;

	// Proportions de MXBMRP3 (font.size 0.02, line-height 1.1, char-width 0.275)
	constexpr float TAILLE_POLICE = 0.0200f;
	constexpr float HAUTEUR_LIGNE = 0.0220f;
	constexpr float LARGEUR_CAR   = 0.0055f;

	// --- Réglages (mxb_casse.ini) ----------------------------------------------
	constexpr int MODIF_MAJ = 1, MODIF_CTRL = 2, MODIF_ALT = 4;
	struct Raccourci { int vk; int mod; };

	struct Reglages
	{
		int actif = 1;
		bool effetsCommandes = true, pontActif = false;
		bool courseVirtuelle = false; int coursePilotes = 12, courseNiveau = 0, courseTours = 8;   // 3.1
		int fantomes = 1, fantomesDist = 60, fantomesVue = 0, radar = 1, fantomesHaut = 0, fantomesTaille = 100, fantomes3d = 0, alerteCote = 0; bool fantomesMiroir = false;   // 3.1 : fantômes (vue 0 = derrière la moto, 1 = casque)
		int coach = 1, coachVoix = 1, coachVolume = 80, coachSeuil = 15;   // 3.2 : coach (seuil en centièmes)
		bool courseQualif = true; int courseDepart = 1;   // 3.1 : qualifications ; départ 0 = lancé, 1 = arrêté (panneaux 15 et 5)
		bool effetsEnLigne = false;   // 3.0 : avec d'autres pilotes (en ligne), la casse est seulement affichée, sauf si le joueur dit Oui
		int niveauEntretien = 1;     // Bêta 3.1 : filtre à air et joints de fourche
		int niveauRoues = 1;         // Bêta 3.2 : jantes (voile, rayons) et roulements
		int detailsMeca = 1, sonPot = 1, bipDanger = 1, qualite = 0, perfQualite = 1;   // perfQualite (3.1) : la qualité des pièces change la puissance   // Bêta 3.2 : HUD mécanique, sons, pièces renforcées
		int carbActif = 1, prixLitre = 4;   // Bêta 3.4 : gestion du carburant, prix au litre (indice dans PRIX_LITRE : 4 = 8 cr/L)
		int modeReparation = 0;      // 0 touche rapide + stand, 1 touche rapide seulement, 2 stand seulement
		int afficherWidget = 1;
		int axeGaz = AXE_GAZ_RT;
		int touchesTest = 1;
		int chutes = 1;              // 0 aucune, 1 légère, 2 forte
		int taille = 2;              // index dans TAILLES
		int opacite = 8;             // 0..10 (x10 %)
		int hudUnique = 3;            // Bêta 3.5 : tout le HUD dans un seul panneau (0 = panneaux séparés) ; 3.1 : 2 = Smart Dash, 3 = voyants
		int vitesseVoyants = 0;       // 3.1 : vitesse et rapport au-dessus des voyants (le jeu les affiche déjà)
		int voyantsMasque = 0xFF;     // 3.1 : voyants affichés (bit i = voyant i) ; par défaut les 8 de base
		int voyChiffres = 1;          // 3.1 : valeur sous chaque voyant
		int voyCacher = 0;            // 3.1 : n'afficher que les voyants allumés
		int ombreTextes = 0;          // Bêta 3.6 : ombre des textes du HUD : 0 auto (fond < 50 %), 1 oui, 2 non
		float uniqueX = 0.012f, uniqueY = 0.04f;   // position du panneau unique
		float widgetX = 0.80f;       // coin haut gauche du widget
		float widgetY = 0.60f;
		// HUD modulaire : panneaux télémétrie et alertes, positions indépendantes.
		float rideX = 0.02f, rideY = 0.04f;
		float alertX = 0.02f, alertY = 0.20f;
		int rideVisible = 1, rideRapport = 1, alertVisible = 1, engineVisible = 1;
		int rideSize = 2, alertSize = 2, rideOpacity = 8, alertOpacity = 8;
		int theme = 0;              // 0..5 : Racing, Factory, Stealth, MX Blue, Sunset, Custom
		unsigned long accentPersonnalise = 0xFF3C72FF;
		int langueAuto = 0;          // français par défaut ; Auto reste disponible
		Raccourci toucheReparation = {VK_F12, MODIF_CTRL};
		Raccourci toucheMenu = {VK_F8, MODIF_CTRL};
		// 1.1
		int niveauFreins = 1;        // 0 fragile, 1 normal, 2 solide, 3 très solide, 4 désactivés
		int axeFrein = AXE_FREIN_LT_RB;   // réglage par défaut de MX Bikes
		int vibrations = 2;          // 0 aucune, 1 faibles, 2 fortes
		int modeCourse = 0;
		int dureeReparation = 0;     // index dans DUREES_REPARATION
		// 1.2
		int sons = 2;                // 0 aucun, 1 faibles, 2 normaux
		int fumee = 1;
		int niveauMoteur = 1;        // 0 fragile, 1 normal, 2 solide, 3 très solide
		int niveauPneus = 1;
		// 1.3
		int niveauEmbrayage = 1;     // comme les freins : 0..3, 4 = désactivé
		int typeMoteur = 0;          // 0 automatique, 1 2 temps, 2 4 temps
		int usureConservee = 1;      // l'usure de chaque moto est gardée d'une session à l'autre
		int alertes = 1;             // clignotement et bip avant la casse
		// 1.4
		int economie = 0;            // atelier : les réparations s'achètent avec des crédits gagnés en roulant
		// 1.5
		int niveauChaine = 1;        // 0..3, 4 = désactivée
		// 2.1
		int lunettes = 1;            // 0 désactivées, 1 boue des chutes, 2 chutes + roulage
		Raccourci toucheLunettes = {VK_F5, MODIF_CTRL};   // tear-off
		Raccourci toucheFiche = {'5', 0};                // 3.8 : fiche de réglage SetupPilot (0 = aucune)
		Raccourci toucheSoin = {'6', 0};                 // 3.0 RC7 : médecin rapide (soigne la pire blessure ; 0 = aucune)
		Raccourci toucheCoach = {VK_F8, 0};              // 3.2 : couper / remettre la voix du coach
		int boutonLunettes = 0;      // bouton de manette du tear-off (index dans MASQUES_MANETTE)
	} g_cfg;
	const float MULT_USURE_PNEUS[4] = {6.0f, 1.0f, 0.5f, 0.25f};          // Fragile : ~50 % en 10 min
	const float MULT_CHAINE[5] = {5.0f, 1.0f, 0.5f, 0.25f, 0.0f};          // ~1 h, 5 h, 10 h, 20 h de roulage
	constexpr int CHAINE_DESACTIVEE = 4;
	const char* const NOMS_CHAINE[2][5] = {{"Fragile", "Normale", "Solide", "Très solide", "Désactivée"},
	                                       {"Fragile", "Normal", "Strong", "Very strong", "Off"}};

	// --- Atelier (1.4) : pièces achetées avec des crédits gagnés en roulant -----------
	enum { P_PNEU_AV = 1, P_PNEU_AR = 2, P_FREINS = 4, P_EMBRAYAGE = 8, P_PISTON = 16, P_MOTEUR = 32, P_CHAINE = 64,
	       P_RADIATEUR = 128, P_GUIDON = 256, P_RADIATEUR_D = 512, P_FILTRE = 1024, P_JOINTS = 2048,
	       P_JANTE_AV = 4096, P_JANTE_AR = 8192, P_ROULEMENTS = 16384, P_ECHAPPEMENT = 32768, P_LIQUIDE = 65536, P_DISQUES = 131072, P_TOUT = 262143 };   // 3.1 : disques de frein
	constexpr int NB_PIECES = 18;
	const int BITS_PIECES[NB_PIECES] = {P_PNEU_AV, P_PNEU_AR, P_FREINS, P_EMBRAYAGE, P_CHAINE, P_PISTON, P_MOTEUR, P_RADIATEUR, P_RADIATEUR_D, P_GUIDON, P_FILTRE, P_JOINTS,
	                                    P_JANTE_AV, P_JANTE_AR, P_ROULEMENTS, P_ECHAPPEMENT, P_LIQUIDE, P_DISQUES};
	const int PRIX_PIECES[NB_PIECES] = {60, 60, 80, 150, 120, 250, 800, 80, 80, 40, 30, 90, 120, 140, 60, 110, 15, 140};
	constexpr int PIECE_PISTON = 5, PIECE_MOTEUR = 6, PIECE_RADIATEUR = 7, PIECE_RADIATEUR_D = 8, PIECE_GUIDON = 9, PIECE_FILTRE = 10, PIECE_JOINTS = 11,
	              PIECE_JANTE_AV = 12, PIECE_JANTE_AR = 13, PIECE_ROULEMENTS = 14, PIECE_ECHAPPEMENT = 15, PIECE_LIQUIDE = 16, PIECE_DISQUES = 17;
	// Bêta 3.2 : pièces renforcées (60 % plus chères, s'usent et s'abîment 40 % moins)
	constexpr float RENFORT = 0.6f, SURCOUT_RENFORT = 1.6f;
	// 3.0 RC6 : pièces d'occasion (moitié prix, s'usent et s'abîment 50 % plus vite). Qualité : 0 standard, 1 renforcée, 2 occasion
	constexpr float OCCASION = 1.5f, PRIX_OCCASION = 0.5f;
	enum { QUALITE_STANDARD = 0, QUALITE_RENFORCEE = 1, QUALITE_OCCASION = 2, QUALITE_COMPETITION = 3, NB_QUALITES = 4 };
	// 3.1 : qualité Compétition (2,5 fois le prix, s'use et s'abîme 60 % moins)
	constexpr float COMPETITION = 0.4f, PRIX_COMPETITION = 2.5f;
	int g_competitions = 0;            // 3.1 : pièces Compétition posées (par moto)
	int g_competitionsCommandes = 0;   // 3.1 : achetées, pas encore posées
	int g_renforts = 0;            // pièces renforcées posées sur la moto (par moto)
	int g_occasions = 0;           // 3.0 RC6 : pièces d'occasion posées (par moto)
	int g_occasionsCommandes = 0;  // 3.0 RC6 : pièces d'occasion achetées, pas encore posées
	int g_cylindree = 0;           // Bêta 3.3 : cylindrée devinée (0 = inconnue)
	bool g_prevoirSignale = false; // Bêta 3.3 : message « à prévoir » déjà montré pour cette moto
	int g_renfortsCommandes = 0;   // pièces renforcées achetées, pas encore posées
	// 3.1 : mécanicien d'équipe (0 aucun, 1 à 3). Coût par saison avec l'économie ; il répare plus vite,
	// contrôle les pièces d'occasion (niveau 2 et plus) et prévient avant qu'une pièce lâche.
	constexpr int NB_NIVEAUX_MECANO = 4;
	constexpr int COUT_MECANO[NB_NIVEAUX_MECANO] = {0, 100, 250, 500};
	constexpr float TEMPS_MECANO[NB_NIVEAUX_MECANO] = {1.0f, 0.85f, 0.70f, 0.50f};
	constexpr float OCCASION_MECANO[NB_NIVEAUX_MECANO] = {1.5f, 1.5f, 1.3f, 1.2f};
	int g_mecano = 0, g_mecanoSaison = 0;   // niveau, saison payée
	float facteurRenfort(int bit) { return (g_renforts & bit) ? RENFORT : (g_competitions & bit) ? COMPETITION : (g_occasions & bit) ? OCCASION_MECANO[std::clamp(g_mecano, 0, 3)] : 1.0f; }
	// 3.1 : catalogue. Qualité choisie pour chaque pièce (-1 = qualité par défaut de l'atelier)
	int g_qualitePiece[NB_PIECES] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
	// 3.1 : rodage du moteur / piston et de l'embrayage ; usure = qualité x rodage
	rodage::Rodage g_rodage;
	bool g_rodageAnnonce[rodage::NB] = {true, true};
	bool exporterCarnet(char* cheminSortie = nullptr, size_t tailleSortie = 0);   // 3.1
	bool exporterPalmares();   // 3.1
	int remplirEquipe();
	int remplirPalmares();
	course::Course g_course;           // 3.1 : pilotes virtuels
	champ::Championnat g_champ;        // 3.1 : championnat virtuel (mêmes rivaux toute la saison)
	calendrier::Calendrier g_cal;      // 3.1 : une piste par manche (ou n'importe laquelle)
	std::vector<std::string> g_pistes; // 3.1 : pistes connues (dossier mods/tracks + déjà roulées)
	int g_calManche = 0;               // 3.1 : manche réglée dans le menu
	constexpr int NB_BUDGETS = 5;
	const int BUDGETS[NB_BUDGETS] = {0, 1000, 2500, 5000, 10000};   // 3.1 : budget de départ du championnat
	int g_budgetChoix = 2;
	bool g_budgetVerse = false;        // versé pour le championnat en cours : pas de nouveau budget avant d'en finir un
	bool g_courseCompte = true;        // 3.1 : la course en cours compte pour le championnat
	// 3.1 : calendrier des pistes retiré (le joueur choisit sa piste dans le jeu, chaque manche compte
	// où qu'il roule). Le code reste, coupé : les anciennes sauvegardes de calendrier sont ignorées.
	constexpr bool CALENDRIER = false;
	// 3.1 : question « Commencer la course ? » en arrivant sur la piste
	bool g_question = false;
	ULONGLONG g_finQuestion = 0;
	bool g_sortieStand = false;   // 3.1 : RunInit vu depuis le dernier RunStart
	void repondreQuestion(bool oui);
	void recommencerCourse();
	// Boutons de la question (Oui à gauche, Non à droite)
	constexpr float Q_L = 0.40f, Q_H = 0.165f, Q_X = 0.5f - Q_L / 2.0f, Q_Y = 0.24f, Q_BL = 0.15f, Q_BH = 0.040f;
	float xBoutonQuestion(bool oui) { return oui ? Q_X + 0.03f : Q_X + Q_L - 0.03f - Q_BL; }
	float yBoutonsQuestion() { return Q_Y + Q_H - Q_BH - 0.018f; }

	int g_holeshots = 0;               // 3.1 : holeshots de la carrière (départs arrêtés)
	int g_holeshotsChamp = 0;          // 3.1 : holeshots du championnat en cours
	equipes::Carriere g_equipe;        // 3.1 : réputation et contrat d'équipe
	palmares::Palmares g_palm;         // 3.1 : championnats finis
	sponsors::Suivi g_sponsor;         // 3.1 : contrat de sponsor en cours
	FacteursTerrain g_fTerrain;      // 3.0 RC6 (ici depuis 3.1 : sert à facteurUsure)
	bool g_terrainAnnonce = false;   // 3.1
	float facteurUsure(int bit)
	{
		float f = facteurRenfort(bit);
		if (bit == P_PISTON) f *= g_rodage.facteur(rodage::MOTEUR) * g_fTerrain.moteur;          // 3.1 : terrain
		if (bit == P_EMBRAYAGE) f *= g_rodage.facteur(rodage::EMBRAYAGE) * g_fTerrain.embrayage;
		return f;
	}
	int qualitePosee(int bit) { return (g_renforts & bit) ? QUALITE_RENFORCEE : (g_competitions & bit) ? QUALITE_COMPETITION : (g_occasions & bit) ? QUALITE_OCCASION : QUALITE_STANDARD; }
	// Bêta 3.1 : usure du filtre à air et des joints de fourche (Fragile ... Désactivée)
	const float MULT_ENTRETIEN[5] = {6.0f, 1.0f, 0.5f, 0.25f, 0.0f};
	const char* const NOMS_PIECES[2][NB_PIECES] = {
		{"Pneu avant", "Pneu arrière", "Plaquettes de frein", "Kit embrayage", "Kit chaîne", "Piston + segments", "Moteur reconstruit", "Radiateur gauche", "Radiateur droit", "Guidon", "Filtre à air", "Joints de fourche",
	                                              "Jante avant", "Jante arrière", "Roulements de roue", "Échappement", "Liquide de refroidissement", "Disques de frein"},
		{"Front tyre", "Rear tyre", "Brake pads", "Clutch kit", "Chain kit", "Piston + rings", "Engine rebuild", "Left radiator", "Right radiator", "Handlebar", "Air filter", "Fork seals",
	                                              "Front rim", "Rear rim", "Wheel bearings", "Exhaust", "Coolant", "Brake discs"}};
	// 2.1 : bouton de manette du tear-off (masques XInput), caché au jeu
	constexpr int NB_BOUTONS_MANETTE = 8;
	const unsigned int MASQUES_MANETTE[NB_BOUTONS_MANETTE] = {0, 0x0001, 0x0002, 0x0004, 0x0008, 0x0040, 0x0080, 0x0020};
	const char* const NOMS_BOUTONS_MANETTE[2][NB_BOUTONS_MANETTE] = {
		{"Aucun", "Croix haut", "Croix bas", "Croix gauche", "Croix droite", "Clic stick gauche", "Clic stick droit", "Bouton Vue (Back)"},
		{"None", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Left stick click", "Right stick click", "View button (Back)"}};
	std::atomic<unsigned int> g_boutonsManette{0};   // écrit par la manette (.dli), lu à l'affichage
	const char* const NOMS_LUNETTES[2][3] = {{"Désactivées", "Chutes", "Chutes + roulage"}, {"Off", "Crashes", "Crashes + riding"}};
	constexpr int NB_SUSP = 12;   // lignes de SetupPilot MX (Lab_MenuCount) ; 3.1 : + « _auto pour cette piste »
	// Bêta 3.3 : gains rééquilibrés (banc apercu/test_equilibre.cpp : entretien normal ≈ 30 % des gains)
	constexpr int CREDITS_DEPART = 500, GAIN_KM = 6, GAIN_TOUR = 12, GAIN_COURSE = 100;
	constexpr int PRIME_HOLESHOT = 50;   // 3.1 : premier à la ligne après un départ arrêté
	int   g_credits = CREDITS_DEPART;
	double g_gainDistance = 0.0;   // mètres pas encore payés (double : pas d'erreur d'arrondi)
	int   g_commandes = 0;         // pièces commandées en mode course : posées au prochain passage au stand
	bool  g_entretienChainePrevu = false;   // 3.1 : graissage + tension payé, fait au prochain passage au stand
	constexpr int PRIX_ENTRETIEN_CHAINE = 5;   // 3.1 : bombe de graisse
	int   g_piecesEnCours = 0;     // pièces en train d'être posées (durée de réparation)
	const char* const NOMS_TYPES[2][3] = {{"Auto", "2 temps", "4 temps"}, {"Auto", "2-stroke", "4-stroke"}};
	// Fragile (1.4.2) : ~50 % d'usure en 10 min de pilotage normal, ~100 % en 18 min
	const float MULT_EMBRAYAGE[5] = {15.0f, 1.0f, 0.5f, 0.25f, 0.0f};          // usure
	const float MULT_CHAUFFE_EMBRAYAGE[5] = {2.5f, 1.0f, 0.75f, 0.5f, 0.0f};   // chauffe
	constexpr int EMBRAYAGE_DESACTIVE = 4;

	// Préréglages : un choix rapide pour débuter
	struct Prereglage { int moteur, pneus, freins, embrayage, chutes, reparation, course, duree, chaine; };
	constexpr int NB_PREREGLAGES = 4;
	const Prereglage PREREGLAGES[NB_PREREGLAGES] = {
		{3, 3, 4, 4, 0, 0, 0, 0, 4},   // Arcade : presque rien ne casse
		{1, 1, 1, 1, 1, 0, 0, 0, 1},   // Simulation : réglages par défaut
		{1, 1, 1, 1, 1, 0, 1, 1, 1},   // Realiste : usure normale, reparations au stand (10 s)
		{0, 0, 0, 0, 2, 0, 1, 3, 0},   // Hardcore : tout est fragile, mode course : stand seulement (30 s)
	};
	// Comment on répare : touche rapide (Ctrl+F12) et/ou passage au stand
	const char* const NOMS_REPARATION[2][3] = {{"Touche + stand", "Touche rapide", "Au stand"}, {"Key + pits", "Quick key", "In the pits"}};
	constexpr int REPARATION_TOUCHE = 1, REPARATION_STAND = 2;
	const char* const NOMS_PREREGLAGES[2][5] = {{"Arcade", "Simulation", "Réaliste", "Hardcore", "Personnalisé"},
	                                           {"Arcade", "Simulation", "Realistic", "Hardcore", "Custom"}};
	const char* const NOMS_SONS[2][3] = {{"Aucun", "Faibles", "Normaux"}, {"Off", "Quiet", "Normal"}};
	const float VOLUME_SONS[3] = {0.0f, 0.4f, 1.0f};

	// Solidité des freins : comme le moteur et les pneus, plus « Désactivés »
	const char* const NOMS_FREINS[2][5] = {{"Fragile", "Normal", "Solide", "Très solide", "Désactivés"},
	                                       {"Fragile", "Normal", "Strong", "Very strong", "Off"}};
	// Fragile (1.4.2) : ~50 % d'usure en 10 min de pilotage normal, ~100 % en 20 min
	const float MULT_USURE_FREINS[5]   = {8.0f, 1.0f, 0.5f, 0.25f, 0.0f};
	const float MULT_CHAUFFE_FREINS[5] = {2.0f, 1.0f, 0.75f, 0.5f, 0.0f};
	constexpr int FREINS_DESACTIVES = 4;
	const char* const NOMS_AXES_FREIN[2][6] = {{"Aucun", "Gâchette LT", "Gâchette RT", "Stick gauche bas", "Stick droit bas", "LT arr. + RB av."},
	                                           {"None", "Trigger LT", "Trigger RT", "Left stick down", "Right stick down", "LT rear + RB front"}};
	const char* const NOMS_VIBRATIONS[2][3] = {{"Aucune", "Faibles", "Fortes"}, {"Off", "Light", "Strong"}};
	const float FORCE_VIBRATIONS[3] = {0.0f, 0.5f, 1.0f};
	const int DUREES_REPARATION[5] = {0, 10, 20, 30, -1};   // 3.6 : -1 = selon les pièces
	// Bêta 3.6 : temps de pose de chaque pièce (s), pour « Selon les pièces »
	const int TEMPS_PIECES[NB_PIECES] = {8, 10, 6, 15, 10, 30, 60, 10, 10, 5, 3, 15, 12, 14, 10, 8, 3, 12};

	const char* const NOMS_SOLIDITE[2][4] = {{"Fragile", "Normal", "Solide", "Très solide"}, {"Fragile", "Normal", "Strong", "Very strong"}};
	const float USURE_RUPTEUR[4] = {1.5f, 0.75f, 0.4f, 0.2f};   // anciennes valeurs (repérage du niveau)
	const float MULT_MOTEUR[4] = {6.0f, 1.0f, 0.5f, 0.25f};     // solidité moteur : toutes les usures
	const float SEUIL_PNEUS_ANCIENS[4] = {3.0f, 4.0f, 5.5f, 8.0f};   // avant 1.2.2 (repérage du niveau)
	const float SEUIL_PNEUS[4]   = {6.0f, 8.0f, 9.5f, 12.0f};    // m/s : un atterrissage normal fait 2 à 4,5 m/s (3.2 : +1 m/s, moins fragile)
	const char* const NOMS_CHUTES[2][3] = {{"Aucune", "Légère", "Forte"}, {"None", "Light", "Heavy"}};
	struct NiveauChute { float usure, chance, vitesse; };
	const NiveauChute CHUTES[3] = {{0.0f, 0.0f, 1000.0f}, {3.0f, 3.0f, 15.0f}, {10.0f, 10.0f, 10.0f}};   // 3.2 : crevaison en chute 5 -> 3 % (légère), 15 -> 10 % (forte)
	const char* const NOMS_AXES[2][4] = {{"Gâchette RT", "Gâchette LT", "Stick droit", "Stick gauche"}, {"Trigger RT", "Trigger LT", "Right stick", "Left stick"}};
	const float TAILLES[5] = {0.75f, 0.9f, 1.0f, 1.25f, 1.5f};

	// --- État ------------------------------------------------------------------
	char  g_dossier[MAX_PATH] = "";
	FILE* g_log = nullptr;

	ModeleDegats g_modele;
	SPluginsBikeEvent_t g_event{};
	bool  g_enPiste = false;
	bool  g_enMarche = false;
	float g_tempsPrecedent = -1.0f;
	float g_tempsCarriere = -1.0f;
	float g_vitesse = 0.0f;
	int g_rpm = 0, g_rapport = 0;
	float g_tempMoteur = 0.0f, g_tempEau = 0.0f;
	float g_gazTelemetry = 0.0f, g_freinAvantTelemetry = 0.0f, g_freinArriereTelemetry = 0.0f;

	char  g_message[100] = "";
	unsigned long g_couleurMessage = PRIMAIRE;
	ULONGLONG g_finMessage = 0;

	SRWLOCK   g_verrou = SRWLOCK_INIT;
	EtatCasse2 g_etatPublie{{1.0f, 0.0f, AXE_GAZ_RT, 0}, 1.0f, AXE_FREIN_LT, 0.0f, 0.0f};
	ModeleFreins g_freins;
	ModeleEmbrayage g_embrayage;
	ModelePneu g_pneus[2];           // usure : 0 avant, 1 arrière (la crevaison est dans g_modele)

	ModeleChaine g_chaine;
	ModeleChocs g_chocs;
	ModeleFiltre g_filtre;           // Bêta 3.1
	ModeleJoints g_joints;           // Bêta 3.1
	ModeleRoues g_roues;             // Bêta 3.2
	float facteurFreinAvant() { return g_freins.facteur() * g_pneus[0].adherence() * g_roues.facteurFrein(); }   // 3.2 : jante avant
	ModeleRefroidissement g_refroid; // Bêta 3.2
	ModeleEchappement g_pot;         // Bêta 3.2
	EstimationPneus g_estPneus;      // Bêta 3.2 : pression estimée (HUD)
	EstimationAmortisseur g_amort;   // Bêta 3.2 : amortisseur arrière (HUD)
	Hasard g_hasardMeca(0x5EED32u);
	Saison g_saison;                 // Bêta 3.2 : budget de saison
	// 3.1 : pression des pneus (bar), par moto ; réglée à l'arrêt dans l'ATELIER
	float g_pression[2] = {0.90f, 0.85f};
	pression::Effets effetsPression(int roue);
	// Bêta 3.4 : carburant (la conso reste celle du jeu ; le mod lit le niveau et compte les pleins)
	SuiviCarburant g_carb;
	HuileMoteur4T g_huile4T;
	float g_stockCarburant = 0.0f, g_stockHuile2T = 0.0f;   // litres, dans l'atelier (tous moto)
	int g_detteCarburant = 0;                               // pleins non payés (crédits manquants)
	float g_litresVie = 0.0f;                               // par moto
	int g_alerteCarb = 0;
	constexpr int PRIX_HUILE_2T = 20, PRIX_VIDANGE_4T = 35, LITRES_ACHAT_STOCK = 5;
	const int PRIX_LITRE[] = {0, 2, 4, 6, 8, 10, 12, 15, 20};
	float g_tempMoteurReel = 0.0f;   // température du jeu (g_tempMoteur = estimée avec le liquide)
	// Bêta 3.1 : place à l'arrivée (classement reçu du jeu)
	int monNumeroCourse();   // 3.2 (plus bas)
	int g_monNumero = -1, g_derniereSessionClassement = -1, g_dernierePlace = 0, g_derniersPartants = 0, g_gainPlace = 0;
	float g_charge = 0.0f;           // 0..1 : charge du moteur (vapeur)
	// 2.1 : pont (état partagé en lecture seule avec les autres plugins)
	HANDLE g_pontFichier = nullptr;
	MXED_Bridge* g_pont = nullptr;
	struct CompteursPont { uint32_t chutes, receptions, crevaisons, moteurs, chaines, radiateurs, guidons, reparations; } g_cpt{};
	void appliquerUsurePneus()
	{
		for (int i = 0; i < 2; ++i) {
			g_pneus[i].reglages.multiplicateur = MULT_USURE_PNEUS[g_cfg.niveauPneus] * facteurRenfort(i == 0 ? P_PNEU_AV : P_PNEU_AR) *
			                                     facteursMoto(g_cylindree).pneus;   // 3.3 : selon la cylindrée
			g_modele.reglages.facteurSeuilPneu[i] = g_pneus[i].seuilCrevaison() * effetsPression(i).crevaison;   // 3.1 : pression
		}
	}
	void appliquerNiveauEntretien()   // Bêta 3.1
	{
		const float m = MULT_ENTRETIEN[std::clamp(g_cfg.niveauEntretien, 0, 4)];
		g_filtre.reglages.multiplicateur = m * facteurRenfort(P_FILTRE);
		g_joints.reglages.multiplicateur = m * facteurRenfort(P_JOINTS);
		g_pot.renfort = facteurRenfort(P_ECHAPPEMENT);
		if (m <= 0.0f) { g_filtre.nettoyer(); g_joints.reparer(); }
		// Bêta 3.2 : roues, réglage à part (« Voile des roues »)
		const float mr = MULT_ENTRETIEN[std::clamp(g_cfg.niveauRoues, 0, 4)];
		g_roues.reglages.multiplicateur = mr;
		g_roues.renfort[0] = facteurRenfort(P_JANTE_AV); g_roues.renfort[1] = facteurRenfort(P_JANTE_AR);
		if (mr <= 0.0f) { g_roues.reparerJante(0); g_roues.reparerJante(1); g_roues.reparerRoulements(); }
	}
	void appliquerNiveauChaine()
	{
		g_chaine.reglages.multiplicateur = MULT_CHAINE[g_cfg.niveauChaine] * facteurRenfort(P_CHAINE) * facteursMoto(g_cylindree).chaine;
		if (g_cfg.niveauChaine == CHAINE_DESACTIVEE) g_chaine.reparer();
	}

	// Moto en cours (1.3) : type de moteur, heures de roulage, usure sauvegardée
	int   g_typeDetecte = MOTEUR_4T;
	double g_distanceVie = 0.0, g_surchauffeVie = 0.0; // km, minutes depuis Alpha 3
	int g_entretiensVie = 0, g_revisionsVie = 0;
	// Bêta 3.3 : statistiques mécaniques par moto (cylindrée : en haut du fichier)
	int g_chutesVie = 0, g_crevaisonsVie = 0, g_cassesMoteurVie = 0, g_depensesVie = 0;
	float g_dernierEntretien = -1.0f;
	struct EntretienA3 { int pieces = 0; float heures = 0.0f; };
	constexpr int NB_HISTORIQUE_A3 = 5;
	EntretienA3 g_historiqueA3[NB_HISTORIQUE_A3]{};
	float g_heuresTotal = 0.0f;       // heures de roulage de cette moto (compteur)
	float g_heuresRevision = 0.0f;    // heures depuis la dernière réparation du moteur
	bool  g_revisionSignalee = false;
	bool  g_motoConnue = false;       // EventInit reçu : on sait quelle moto sauvegarder
	float g_attenteSauvegarde = 0.0f;

	struct ChronologieCommande
	{
		float duree = 0.0f;
		int nombre = 0;
		float debuts[3]{}, durees[3]{};
		bool enCours = false;

		void observer(bool reduite, float temps, float dt)
		{
			if (reduite && !enCours) {
				for (int i = 2; i > 0; --i) { debuts[i] = debuts[i - 1]; durees[i] = durees[i - 1]; }
				debuts[0] = temps;
				durees[0] = 0.0f;
				++nombre;
			}
			enCours = reduite;
			if (reduite) { duree += dt; durees[0] += dt; }
		}
	};

	// Bilan de la sortie en cours (remis à zéro à chaque sortie du stand)
	struct Bilan
	{
		float temps = 0.0f, distance = 0.0f;
		float gazMinimum = 1.0f, freinMinimum = 1.0f;
		ChronologieCommande gazReduits, freinReduit;
		float usureMoteur = 0.0f, usureFreins = 0.0f, usureEmbrayage = 0.0f;
		int   receptionsDures = 0, crevaisons = 0, chutes = 0, surregimes = 0;
		float chocMax = 0.0f, tempsRupteur = 0.0f, tempsFreinsChauds = 0.0f, tempsPatinage = 0.0f;
		int   creditsGagnes = 0;
		float usurePneus[2] = {0.0f, 0.0f}, usureChaine = 0.0f;
		// 3.0 RC6 : courbe d'usure du moteur pendant la sortie, une barre par tranche de temps.
		// Cause de la tranche : 0 normale, 1 surrégime ou rupteur, 2 chute (la plus grave l'emporte).
		static constexpr int NB_COURBE = 40;
		float courbe[NB_COURBE] = {};
		unsigned char cause[NB_COURBE] = {};
		int nCourbe = 0;
		float dureeTranche = 30.0f, tTranche = 0.0f, usureTranche = 0.0f, rupteurDebut = 0.0f;
		int chutesDebut = 0, surregimesDebut = 0;
		void avancerCourbe(float usure, float dt)
		{
			if (!(dt > 0.0f)) return;
			usureTranche += std::max(0.0f, usure);
			tTranche += dt;
			if (tTranche >= dureeTranche) fermerTranche();
		}
		unsigned char causeEnCours() const
		{
			if (chutes > chutesDebut) return 2;
			if (surregimes > surregimesDebut || tempsRupteur - rupteurDebut > 0.2f * std::max(1.0f, tTranche)) return 1;
			return 0;
		}
		void fermerTranche()
		{
			if (nCourbe >= NB_COURBE) {   // plein : deux tranches deviennent une, la durée double
				for (int i = 0; i < NB_COURBE / 2; ++i) {
					courbe[i] = courbe[2 * i] + courbe[2 * i + 1];
					cause[i] = std::max(cause[2 * i], cause[2 * i + 1]);
				}
				nCourbe = NB_COURBE / 2;
				dureeTranche *= 2.0f;
			}
			courbe[nCourbe] = usureTranche;
			cause[nCourbe] = causeEnCours();
			++nCourbe;
			tTranche = 0.0f; usureTranche = 0.0f;
			rupteurDebut = tempsRupteur; chutesDebut = chutes; surregimesDebut = surregimes;
		}
	} g_bilan;
	ULONGLONG g_finPanneauBilan = 0;   // panneau affiché en fin de course
	int   g_chutePrecedente = 0;
	// 3.8 : chocs de réception mis en attente : s'ils précèdent une chute (ou la suivent), c'est la chute
	// qui compte (surChute, selon la vitesse) et la jante ou la fourche ne prennent pas le choc en plus.
	constexpr float ATTENTE_CHOC = 0.5f, DELAI_APRES_CHUTE = 1.5f;   // secondes
	float g_chocAttente[2] = {0.0f, 0.0f}, g_ageChoc[2] = {-1.0f, -1.0f}, g_depuisChute = 99.0f;

	// Dernière lecture de l'état par la manette virtuelle (.dli)
	volatile ULONGLONG g_derniereLectureManette = 0;
	// Alertes : bips déjà joués pour l'usure en cours
	bool  g_bip90 = false, g_bip95 = false;
	// Réparation qui demande de rester à l'arrêt (mode réaliste)
	float g_reparationRestante = 0.0f;
	float g_reparationTotale = 0.0f;
	bool  g_reparationBouge = false;
	// Vibrations ponctuelles (casse, crevaison)
	float g_vibImpulsion[2] = {0.0f, 0.0f};
	float g_finImpulsion = 0.0f;
	float g_tempsJeu = 0.0f;
	float g_gaz = 0.0f;
	ULONGLONG g_horodatage = 0;

	// Tableaux de Draw : doivent rester valides après le retour
	constexpr int MAX_QUADS = 480, MAX_TEXTES = 520;   // 3.6 : + ombres du HUD   // + SetupPilot (48 rectangles, 110 textes au plus)
	SPluginQuad_t   g_quads[MAX_QUADS];
	SPluginString_t g_textes[MAX_TEXTES];
	int g_nq = 0, g_ns = 0;

	// --- Outils ----------------------------------------------------------------
	void journal(const char* format, ...)
	{
		if (!g_log) return;
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(g_log, "%02d:%02d:%02d ", st.wHour, st.wMinute, st.wSecond);
		va_list args; va_start(args, format); vfprintf(g_log, format, args); va_end(args);
		fprintf(g_log, "\n");
		fflush(g_log);
	}

	// 3.1 : chronomètre de diagnostic. Une sauvegarde ou un calcul du mod de plus de 40 ms est noté
	// dans le journal (« Lent : ... »), pour savoir si un blocage de l'image vient du mod.
	// Précis à la milliseconde (QueryPerformanceCounter). Avec étapes() : détail des étapes si c'est lent.
	inline double maintenantMs()
	{
		static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
		LARGE_INTEGER t; QueryPerformanceCounter(&t);
		return f.QuadPart ? static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart) : static_cast<double>(GetTickCount64());
	}
	struct Chrono
	{
		const char* quoi; double debut, dernier;
		char detail[160] = "";
		explicit Chrono(const char* q) : quoi(q), debut(maintenantMs()), dernier(debut) {}
		void etape(const char* nom)   // note la durée depuis l'étape précédente (si elle compte)
		{
			const double t = maintenantMs(), d = t - dernier; dernier = t;
			if (d >= 5.0) { const size_t n = strlen(detail); snprintf(detail + n, sizeof(detail) - n, "%s%s %.0f", n ? ", " : "", nom, d); }
		}
		~Chrono()
		{
			const double d = maintenantMs() - debut;
			if (d >= 40.0) journal("Lent : %s %.0f ms%s%s%s", quoi, d, detail[0] ? " (" : "", detail, detail[0] ? ")" : "");
		}
		Chrono(const Chrono&) = delete; Chrono& operator=(const Chrono&) = delete;
	};
	Chrono* g_chronoTelemetrie = nullptr;   // pour noter des étapes depuis les fonctions appelées

	void afficherMessage(const char* texte, unsigned long couleur, DWORD dureeMs)
	{
		snprintf(g_message, sizeof(g_message), "%s", texte);
		g_couleurMessage = couleur;
		g_finMessage = GetTickCount64() + dureeMs;
	}

	// 3.0 : en ligne = l'épreuve a un nom de serveur (EventInit) ou d'autres pilotes (RaceAddEntry).
	// Lus aussi par le fil de la manette (MxbCasse_Boutons) : valeurs atomiques.
	std::atomic<bool> g_surServeur{false};
	std::atomic<int>  g_nbAutresPilotes{0};
	bool g_avertiEnLigne = false;
	// 3.0 RC6 : terrain de la piste. Choix par piste dans [terrains] : 0 = auto (d'après le nom), 1 + Terrain sinon.
	int g_terrainChoix = 0, g_terrain = TERRAIN_NORMAL;
	void appliquerRenforts();
	pression::Effets effetsPression(int roue) { return pression::effets(g_pression[roue & 1], pression::conseil(g_terrain, roue & 1)); }   // 3.1
	const char* const NOMS_TERRAINS[2][NB_TERRAINS] = {{"Normal", "Sable", "Boue", "Sol dur", "Supercross"},
	                                                   {"Normal", "Sand", "Mud", "Hard pack", "Supercross"}};   // message « en ligne » déjà montré pour cette épreuve
	bool enLigne() { return g_surServeur.load() || g_nbAutresPilotes.load() > 0; }
	// 3.2 : partie hébergée où tu es seul (Multijoueur > créer une partie) : la vraie grille du jeu,
	// la course virtuelle et le championnat comme hors ligne, la casse agit sur les commandes
	bool partieSolo() { return g_surServeur.load() && g_nbAutresPilotes.load() == 0; }
	bool courseAutorisee() { return !enLigne() || partieSolo(); }
	// 3.0 : la casse agit-elle sur les commandes ? Hors ligne : selon "Casse sur gaz / frein / direction".
	// En ligne : seulement si le joueur l'a autorisé ("En ligne : casse sur les commandes").
	bool effetsActifs() { return g_cfg.effetsCommandes && (g_cfg.effetsEnLigne || courseAutorisee()); }   // 3.2 : seul sur sa partie = comme hors ligne

	void publier(float facteur, float decalage, int valide, float frein = 1.0f, float vibG = 0.0f, float vibD = 0.0f)
	{
		AcquireSRWLockExclusive(&g_verrou);
		const bool effets = effetsActifs();
		g_etatPublie.base.facteurGaz = effets ? facteur : 1.0f;
		g_etatPublie.base.decalageDirection = effets ? decalage : 0.0f;
		g_etatPublie.base.axeGaz = g_cfg.axeGaz;
		g_etatPublie.base.actif = valide;
		g_etatPublie.facteurFrein = effets ? frein : 1.0f;
		g_etatPublie.axeFrein = g_cfg.axeFrein;
		g_etatPublie.vibrationGauche = vibG;
		g_etatPublie.vibrationDroite = vibD;
		g_horodatage = GetTickCount64();
		ReleaseSRWLockExclusive(&g_verrou);
	}

	// --- Fichier de réglages ---------------------------------------------------
	void cheminIni(char* buf, size_t taille) { snprintf(buf, taille, "%s\\" NOM_PLUGIN ".ini", g_dossier); }

	void ecrireIni(const char* section, const char* cle, const char* valeur)
	{
		char chemin[MAX_PATH]; cheminIni(chemin, sizeof(chemin));
		WritePrivateProfileStringA(section, cle, valeur, chemin);
	}
	void ecrireIniInt(const char* section, const char* cle, int v)
	{
		char buf[32]; snprintf(buf, sizeof(buf), "%d", v); ecrireIni(section, cle, buf);
	}
	void ecrireIniFloat(const char* section, const char* cle, float v)
	{
		char buf[32]; snprintf(buf, sizeof(buf), "%.3f", v); ecrireIni(section, cle, buf);
	}

	// 3.0 RC6 : clé de la piste dans [terrains] (identifiant, sinon nom)
	void clePiste(char* buf, size_t taille)
	{
		snprintf(buf, taille, "%s", g_event.m_szTrackID[0] ? g_event.m_szTrackID : (g_event.m_szTrackName[0] ? g_event.m_szTrackName : "?"));
		for (char* p = buf; *p; ++p)
			if (*p == '[' || *p == ']' || *p == '=' || *p == ';' || static_cast<unsigned char>(*p) < 32) *p = '_';
	}
	void majTerrain()
	{
		const int devine = devinerTerrain(g_event.m_szTrackName, g_event.m_szTrackID);
		g_terrain = g_terrainChoix > 0 ? std::clamp(g_terrainChoix - 1, 0, NB_TERRAINS - 1) : devine;
		g_fTerrain = facteursTerrain(g_terrain);
		g_terrainAnnonce = false;   // 3.1 : message au premier départ sur cette piste
		appliquerRenforts();        // 3.1 : moteur, embrayage et freins dépendent aussi du terrain
	}
	// 3.1 : au départ, ce que ce terrain use plus vite (rien sur Normal)
	const char* conseilTerrain(int t)
	{
		switch (t) {
		case TERRAIN_SABLE: return L("SABLE : FILTRE, CHAÎNE ET PISTON S'USENT PLUS VITE", "SAND: FILTER, CHAIN AND PISTON WEAR FASTER");
		case TERRAIN_BOUE: return L("BOUE : CHAÎNE, EMBRAYAGE ET FREINS S'USENT PLUS VITE", "MUD: CHAIN, CLUTCH AND BRAKES WEAR FASTER");
		case TERRAIN_DUR: return L("SOL DUR : PNEUS, FREINS ET FOURCHE S'USENT PLUS VITE", "HARD PACK: TYRES, BRAKES AND FORK WEAR FASTER");
		case TERRAIN_SUPERCROSS: return L("SUPERCROSS : FOURCHE, EMBRAYAGE ET PNEUS S'USENT PLUS VITE", "SUPERCROSS: FORK, CLUTCH AND TYRES WEAR FASTER");
		default: return nullptr;
		}
	}

	double lireDouble(const char* section, const char* cle, double defaut, const char* chemin)
	{
		char buf[64], def[64];
		snprintf(def, sizeof(def), "%g", defaut);
		GetPrivateProfileStringA(section, cle, def, buf, sizeof(buf), chemin);
		for (char* p = buf; *p; ++p) if (*p == ',') *p = '.';
		char* fin = nullptr;
		const double v = strtod(buf, &fin);
		return (fin == buf || !std::isfinite(v)) ? defaut : v;
	}

	float lireFloat(const char* section, const char* cle, float defaut, const char* chemin)
	{
		const float v=static_cast<float>(lireDouble(section, cle, defaut, chemin));
		return std::isfinite(v) ? v : defaut;
	}

	int niveauLePlusProche(const float* valeurs, float v)
	{
		int meilleur = 0;
		for (int i = 1; i < 4; ++i)
			if (std::fabs(valeurs[i] - v) < std::fabs(valeurs[meilleur] - v)) meilleur = i;
		return meilleur;
	}

	void appliquerChutes()
	{
		ReglagesDegats& r = g_modele.reglages;
		const NiveauChute& n = CHUTES[std::clamp(g_cfg.chutes, 0, 2)];
		r.usureChute = n.usure;
		r.chanceChute = n.chance;
		r.vitesseChute = n.vitesse;
		// 2.1 : radiateur et guidon suivent le même réglage
		static const float MULT_CHOCS[3] = {0.0f, 1.0f, 2.0f};
		g_chocs.reglages.multiplicateur = MULT_CHOCS[std::clamp(g_cfg.chutes, 0, 2)];
		g_chocs.reglages.vitesseChute = g_cfg.chutes > 0 ? n.vitesse : 15.0f;
	}

	// Profil 2T / 4T : réglage du menu, sinon deviné à partir du nom de la moto
	int typeMoteurEffectif() { return g_cfg.typeMoteur == 1 ? MOTEUR_2T : (g_cfg.typeMoteur == 2 ? MOTEUR_4T : g_typeDetecte); }
	void appliquerProfil()
	{
		const ProfilMoteur p = profilDe(typeMoteurEffectif());
		ReglagesDegats& r = g_modele.reglages;
		r.multRupteur = p.rupteur; r.multSurregime = p.surregime; r.multSurchauffe = p.surchauffe;
		r.multRevision = (g_heuresRevision > p.heuresRevision) ? 1.5f : 1.0f;
	}

	int prereglageActuel()
	{
		for (int i = 0; i < NB_PREREGLAGES; ++i) {
			const Prereglage& p = PREREGLAGES[i];
			if (g_cfg.niveauMoteur == p.moteur && g_cfg.niveauPneus == p.pneus && g_cfg.niveauFreins == p.freins &&
			    g_cfg.niveauEmbrayage == p.embrayage && g_cfg.chutes == p.chutes && g_cfg.modeReparation == p.reparation &&
			    g_cfg.modeCourse == p.course && g_cfg.dureeReparation == p.duree &&
			    g_cfg.niveauChaine == p.chaine && g_cfg.niveauEntretien == p.chaine && g_cfg.niveauRoues == p.chaine) return i;
		}
		return NB_PREREGLAGES;   // personnalisé
	}

	void appliquerNiveauFreins()
	{
		g_freins.reglages.multiplicateurUsure = MULT_USURE_FREINS[g_cfg.niveauFreins] * facteurRenfort(P_FREINS) * facteursMoto(g_cylindree).freins * g_fTerrain.freins;   // 3.1 : terrain
		g_freins.reglages.multiplicateurChauffe = MULT_CHAUFFE_FREINS[g_cfg.niveauFreins];
		g_freins.reglages.multiplicateurDisque = facteurRenfort(P_DISQUES) / std::max(0.01f, facteurRenfort(P_FREINS));   // 3.1 : qualité propre au disque
	}

	constexpr int NB_PALIERS = 5, NB_OBJECTIFS = 8;
	const int CIBLES_A4[NB_OBJECTIFS] = {15, 50, 150, 300, 600, 5, 1, 30};
	const int GAINS_A4[NB_OBJECTIFS] = {250, 1000, 2500, 5000, 10000, 750, 500, 1000};
	int g_ciblesA4[NB_OBJECTIFS]{}, g_gainsA4[NB_OBJECTIFS]{};
	int g_versementsA4[NB_OBJECTIFS]{}; // -1 : à obtenir, 0 : succès sans crédits
	int g_datesVersements[NB_OBJECTIFS]{}; // AAAAMMJJ, 0 pour les anciens versements
	int g_objectifA4 = 0, g_notificationA4 = 4;
	bool g_barreA4 = true, g_detailsObjectifHud = true;
	double g_kmA4 = 0.0, g_heuresA4 = 0.0, g_minutesPropresA4 = 0.0, g_recordPropreA4 = 0.0;
	int g_preventifsA4 = 0;
	ULONGLONG g_finNotificationA4 = 0;
	int g_gainNotificationA4 = 0;

	void cleObjectifA4(char (&cle)[32], const char* type, int i)
	{
		snprintf(cle, sizeof(cle), "%s_%d", type, i + 1);
	}

	void chargerReglagesA4(const char* chemin)
	{
		auto lire = [&](const char* cle, int defaut, int min, int max) {
			return std::clamp(int(GetPrivateProfileIntA("carriere", cle, defaut, chemin)), min, max);
		};
		for (int i = 0; i < NB_OBJECTIFS; ++i) {
			char cle[32];
			cleObjectifA4(cle, "cible", i);
			const int minimum = i > 0 && i < NB_PALIERS ? g_ciblesA4[i - 1] + 1 : 1;
			const int maximum = i < NB_PALIERS ? 10000 - (NB_PALIERS - 1 - i) : 10000;
			g_ciblesA4[i] = lire(cle, CIBLES_A4[i], minimum, maximum);
			cleObjectifA4(cle, "gain", i);
			g_gainsA4[i] = lire(cle, GAINS_A4[i], 0, 100000);
		}
		g_barreA4 = lire("barre", 1, 0, 1) != 0;
		g_detailsObjectifHud = lire("hud_details_objectif", 1, 0, 1) != 0;
		g_notificationA4 = lire("notification_s", 4, 0, 10);
	}

	void chargerReglages()
	{
		char chemin[MAX_PATH]; cheminIni(chemin, sizeof(chemin));

		// Ancien nom du mod : reprendre ses réglages
		char ancienIni[MAX_PATH];
		snprintf(ancienIni, sizeof(ancienIni), "%s\\mxb_casse.ini", g_dossier);
		if (GetFileAttributesA(chemin) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(ancienIni) != INVALID_FILE_ATTRIBUTES) {
			CopyFileA(ancienIni, chemin, TRUE);
			journal("Réglages repris de mxb_casse.ini");
		}
		chargerReglagesA4(chemin);
		// Langue : choix enregistré, français par défaut ; Windows uniquement en mode Auto
		const int langueWindows = langueDeWindows(GetUserDefaultUILanguage() & 0x3FF);
		g_cfg.langueAuto = GetPrivateProfileIntA("interface", "langue_auto", 0, chemin) ? 1 : 0;
		g_langue = g_cfg.langueAuto ? langueWindows : std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "langue", LANGUE_FR, chemin)), 0, NB_LANGUES - 1);
		g_cfg.theme = std::clamp(static_cast<int>(GetPrivateProfileIntA("interface", "theme", 0, chemin)), 0, 5);
		g_cfg.accentPersonnalise = static_cast<unsigned long>(GetPrivateProfileIntA("interface", "accent_abgr", 0xFF3C72FF, chemin));
		appliquerTheme(g_cfg.theme, g_cfg.accentPersonnalise);
		g_cfg.engineVisible = GetPrivateProfileIntA("interface", "engine_visible", 1, chemin) != 0;
		g_cfg.rideVisible = GetPrivateProfileIntA("interface", "ride_visible", 1, chemin) != 0;
		g_cfg.rideRapport = GetPrivateProfileIntA("interface", "ride_rapport", 1, chemin) != 0;
		g_cfg.alertVisible = GetPrivateProfileIntA("interface", "alert_visible", 1, chemin) != 0;
		g_cfg.rideSize = std::clamp(int(GetPrivateProfileIntA("interface", "ride_size", 2, chemin)), 0, 4);
		g_cfg.alertSize = std::clamp(int(GetPrivateProfileIntA("interface", "alert_size", 2, chemin)), 0, 4);
		g_cfg.rideOpacity = std::clamp(int(GetPrivateProfileIntA("interface", "ride_opacity", GetPrivateProfileIntA("widget", "opacite", 8, chemin), chemin)), 0, 10);
		g_cfg.alertOpacity = std::clamp(int(GetPrivateProfileIntA("interface", "alert_opacity", GetPrivateProfileIntA("widget", "opacite", 8, chemin), chemin)), 0, 10);
		// Les anciennes versions écrivaient des chutes trop punitives : version 3 = chutes « Légère »
		if (GetPrivateProfileIntA("version", "reglages", 1, chemin) < 3) {
			ecrireIniInt("general", "chutes", 1);
			ecrireIniInt("version", "reglages", 3);
		}
		g_cfg.actif             = GetPrivateProfileIntA("general", "actif", 1, chemin) ? 1 : 0;
		g_cfg.effetsCommandes  = GetPrivateProfileIntA("general", "effets_commandes", 1, chemin) != 0;
		g_cfg.effetsEnLigne    = GetPrivateProfileIntA("general", "effets_en_ligne", 0, chemin) != 0;
		g_cfg.pontActif        = GetPrivateProfileIntA("general", "pont", 0, chemin) != 0;
		g_cfg.courseVirtuelle  = GetPrivateProfileIntA("course", "active", 0, chemin) != 0;   // 3.1
		g_cfg.coursePilotes    = std::clamp(static_cast<int>(GetPrivateProfileIntA("course", "pilotes", 12, chemin)), 4, course::MAX_PILOTES);
		g_cfg.courseNiveau     = std::clamp(static_cast<int>(GetPrivateProfileIntA("course", "niveau", 0, chemin)), 0, course::NB_NIVEAUX - 1);
		g_cfg.courseTours      = std::clamp(static_cast<int>(GetPrivateProfileIntA("course", "tours", 8, chemin)), 2, course::MAX_TOURS);
		g_cfg.courseQualif     = GetPrivateProfileIntA("course", "qualif", 1, chemin) != 0;   // 3.1
		g_cfg.coach       = GetPrivateProfileIntA("coach", "actif", 1, chemin) != 0;   // 3.2
		g_cfg.coachVoix   = GetPrivateProfileIntA("coach", "voix", 1, chemin) != 0;
		g_cfg.coachVolume = std::clamp(static_cast<int>(GetPrivateProfileIntA("coach", "volume", 80, chemin)), 0, 100);
		g_cfg.coachSeuil  = std::clamp(static_cast<int>(GetPrivateProfileIntA("coach", "seuil", 15, chemin)), 5, 100);
		g_cfg.alerteCote     = GetPrivateProfileIntA("fantomes", "alerte_cote", 0, chemin) != 0;   // 3.2 : coupée par défaut
		g_cfg.fantomes       = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "actif", 0, chemin)), 0, 1);   // 3.1 ; 3.2 : coupés par défaut
		if (GetPrivateProfileIntA("fantomes", "version", 0, chemin) < 32) {   // 3.2 : on abandonne les fantômes (une fois ; le réglage reste)
			g_cfg.fantomes = 0;
			WritePrivateProfileStringA("fantomes", "actif", "0", chemin);
			WritePrivateProfileStringA("fantomes", "version", "32", chemin);
		}
		g_cfg.fantomesDist   = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "distance", 60, chemin)), 20, 150);
		g_cfg.fantomesVue    = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "vue", 0, chemin)), 0, 1);
		g_cfg.radar          = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "radar", 1, chemin)), 0, 1);
		g_cfg.fantomesMiroir = GetPrivateProfileIntA("fantomes", "miroir", 0, chemin) != 0;
		g_cfg.fantomesHaut   = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "hauteur", 100, chemin)) - 100, -10, 10);   // stocké + 100 (pas de négatif)
		g_cfg.fantomesTaille = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "taille", 100, chemin)), 70, 140);
		g_cfg.fantomes3d     = std::clamp(static_cast<int>(GetPrivateProfileIntA("fantomes", "3d", 0, chemin)), 0, 1);
		g_cfg.courseDepart     = GetPrivateProfileIntA("course", "depart", 1, chemin) ? 1 : 0;
		{
			// Avant 1.4.1 : « réparation au stand » oui/non (non = touche seulement)
			const int ancien = GetPrivateProfileIntA("general", "reparation_au_stand", 1, chemin) ? 0 : REPARATION_TOUCHE;
			g_cfg.modeReparation = std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "reparation", ancien, chemin)), 0, 2);
		}
		g_cfg.afficherWidget    = GetPrivateProfileIntA("general", "afficher_hud", 1, chemin) ? 1 : 0;
		g_cfg.touchesTest       = GetPrivateProfileIntA("general", "touches_test", 1, chemin) ? 1 : 0;
		g_cfg.chutes  = std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "chutes", 1, chemin)), 0, 2);
		g_cfg.taille  = std::clamp(static_cast<int>(GetPrivateProfileIntA("widget", "taille", 2, chemin)), 0, 4);
		g_cfg.opacite = std::clamp(static_cast<int>(GetPrivateProfileIntA("widget", "opacite", 8, chemin)), 0, 10);
		g_cfg.widgetX = std::clamp(lireFloat("widget", "x", 0.80f, chemin), 0.0f, 0.95f);
		g_cfg.hudUnique = std::clamp(static_cast<int>(GetPrivateProfileIntA("interface", "hud_unique", 3, chemin)), 0, 3);   // Bêta 3.5 ; 3.1 : 2 = Smart Dash, 3 = voyants
		g_cfg.vitesseVoyants = GetPrivateProfileIntA("interface", "vitesse_voyants", 0, chemin) != 0;
		g_cfg.voyantsMasque = static_cast<int>(GetPrivateProfileIntA("interface", "voyants", 0xFF, chemin)) & 0xFFF;
		g_cfg.voyChiffres = GetPrivateProfileIntA("interface", "voyants_chiffres", 1, chemin) != 0;
		g_cfg.voyCacher = GetPrivateProfileIntA("interface", "voyants_cacher", 0, chemin) != 0;
		g_cfg.ombreTextes = std::clamp(static_cast<int>(GetPrivateProfileIntA("interface", "ombre_textes", 0, chemin)), 0, 2);   // Bêta 3.6
		g_cfg.uniqueX = std::clamp(lireFloat("interface", "unique_x", 0.012f, chemin), 0.0f, 0.95f);
		g_cfg.uniqueY = std::clamp(lireFloat("interface", "unique_y", 0.04f, chemin), 0.0f, 0.95f);
		g_cfg.widgetY = std::clamp(lireFloat("widget", "y", 0.60f, chemin), 0.0f, 0.95f);

		g_cfg.toucheReparation.vk  = GetPrivateProfileIntA("touches", "reparation_touche", VK_F12, chemin) & 0xFF;
		g_cfg.toucheReparation.mod = GetPrivateProfileIntA("touches", "reparation_modif", MODIF_CTRL, chemin) & 7;
		g_cfg.toucheMenu.vk        = GetPrivateProfileIntA("touches", "menu_touche", VK_F8, chemin) & 0xFF;
		g_cfg.toucheMenu.mod       = GetPrivateProfileIntA("touches", "menu_modif", MODIF_CTRL, chemin) & 7;
		if (g_cfg.toucheMenu.vk == 0) g_cfg.toucheMenu = {VK_F8, MODIF_CTRL};
		{
			// Avant 1.2.3 : « usure » 0 non, 1 normale, 2 rapide
			const int ancien = static_cast<int>(GetPrivateProfileIntA("freins", "usure", 1, chemin));
			const int deduit = ancien == 0 ? FREINS_DESACTIVES : (ancien == 2 ? 0 : 1);
			g_cfg.niveauFreins = std::clamp(static_cast<int>(GetPrivateProfileIntA("freins", "niveau", deduit, chemin)), 0, 4);
		}
		g_cfg.axeFrein        = std::clamp(static_cast<int>(GetPrivateProfileIntA("freins", "axe", AXE_FREIN_LT_RB, chemin)), 0, 5);
		g_cfg.vibrations      = std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "vibrations", 2, chemin)), 0, 2);
		g_cfg.modeCourse      = GetPrivateProfileIntA("general", "mode_course", 0, chemin) ? 1 : 0;
		g_cfg.dureeReparation = std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "duree_reparation", 0, chemin)), 0, 4);
		g_cfg.sons            = std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "sons", 2, chemin)), 0, 2);
		g_cfg.fumee           = GetPrivateProfileIntA("general", "fumee", 1, chemin) ? 1 : 0;
		appliquerNiveauFreins();
		g_cfg.niveauEmbrayage = std::clamp(static_cast<int>(GetPrivateProfileIntA("embrayage", "niveau", 1, chemin)), 0, 4);
		g_embrayage.reglages.multiplicateur = MULT_EMBRAYAGE[g_cfg.niveauEmbrayage] * facteurUsure(P_EMBRAYAGE) * facteursMoto(g_cylindree).embrayage;
		g_embrayage.reglages.multiplicateurChauffe = MULT_CHAUFFE_EMBRAYAGE[g_cfg.niveauEmbrayage];
		g_cfg.typeMoteur      = std::clamp(static_cast<int>(GetPrivateProfileIntA("moteur", "type", 0, chemin)), 0, 2);
		g_cfg.usureConservee  = GetPrivateProfileIntA("general", "usure_conservee", 1, chemin) ? 1 : 0;
		g_cfg.alertes         = GetPrivateProfileIntA("general", "alertes", 1, chemin) ? 1 : 0;
		g_cfg.economie        = GetPrivateProfileIntA("general", "economie", 0, chemin) ? 1 : 0;
		g_cfg.niveauChaine    = std::clamp(static_cast<int>(GetPrivateProfileIntA("chaine", "niveau", 1, chemin)), 0, 4);
		g_cfg.niveauEntretien = std::clamp(static_cast<int>(GetPrivateProfileIntA("entretien", "niveau", 1, chemin)), 0, 4);
		g_cfg.niveauRoues = std::clamp(static_cast<int>(GetPrivateProfileIntA("roues", "niveau", 1, chemin)), 0, 4);
		g_cfg.detailsMeca = GetPrivateProfileIntA("hud", "details_mecanique", 1, chemin) != 0;   // Bêta 3.2
		g_cfg.sonPot = GetPrivateProfileIntA("general", "son_echappement", 1, chemin) != 0;
		g_cfg.bipDanger = GetPrivateProfileIntA("general", "bip_casse_imminente", 1, chemin) != 0;
		g_cfg.qualite = std::clamp(int(GetPrivateProfileIntA("atelier", "pieces_renforcees", 0, chemin)), 0, NB_QUALITES - 1);
		g_cfg.perfQualite = GetPrivateProfileIntA("atelier", "performances_qualite", 1, chemin) != 0;   // 3.1   // 2 = occasion, 3 = compétition (3.1)
		for (int i = 0; i < NB_PIECES; ++i) {   // 3.1 : catalogue, qualité de chaque pièce
			char k[16]; snprintf(k, sizeof(k), "qualite_p%02d", i);
			g_qualitePiece[i] = std::clamp(static_cast<int>(GetPrivateProfileIntA("atelier", k, -1, chemin)), -1, NB_QUALITES - 1);
		}
		g_cfg.carbActif = GetPrivateProfileIntA("carburant", "actif", 1, chemin) != 0;   // Bêta 3.4
		g_cfg.prixLitre = std::clamp(static_cast<int>(GetPrivateProfileIntA("carburant", "prix_niveau", 4, chemin)), 0, 8);   // 4 = 8 cr/L
		appliquerNiveauEntretien();
		g_cfg.lunettes        = std::clamp(static_cast<int>(GetPrivateProfileIntA("general", "lunettes", 1, chemin)), 0, 2);
		g_cfg.boutonLunettes  = std::clamp(static_cast<int>(GetPrivateProfileIntA("touches", "lunettes_bouton", 0, chemin)), 0, NB_BOUTONS_MANETTE - 1);
		g_chocs.reglages.lunettes = g_cfg.lunettes;
		g_cfg.toucheLunettes.vk  = GetPrivateProfileIntA("touches", "lunettes_touche", VK_F5, chemin) & 0xFF;
		g_cfg.toucheLunettes.mod = GetPrivateProfileIntA("touches", "lunettes_modif", MODIF_CTRL, chemin) & 7;
		g_cfg.toucheFiche.vk  = GetPrivateProfileIntA("touches", "fiche_touche", '5', chemin) & 0xFF;   // 3.8
		g_cfg.toucheFiche.mod = GetPrivateProfileIntA("touches", "fiche_modif", 0, chemin) & 7;
		g_cfg.toucheSoin.vk  = GetPrivateProfileIntA("touches", "soin_touche", '6', chemin) & 0xFF;   // 3.0 RC7
		g_cfg.toucheSoin.mod = GetPrivateProfileIntA("touches", "soin_modif", 0, chemin) & 7;
		g_cfg.toucheCoach.vk  = GetPrivateProfileIntA("touches", "coach_touche", VK_F8, chemin) & 0xFF;   // 3.2
		g_cfg.toucheCoach.mod = GetPrivateProfileIntA("touches", "coach_modif", 0, chemin) & 7;
		appliquerNiveauChaine();
		appliquerUsurePneus();

		char axe[32];
		GetPrivateProfileStringA("general", "axe_gaz", "RT", axe, sizeof(axe), chemin);
		if (_stricmp(axe, "LT") == 0) g_cfg.axeGaz = AXE_GAZ_LT;
		else if (_stricmp(axe, "RY_HAUT") == 0) g_cfg.axeGaz = AXE_GAZ_RY_HAUT;
		else if (_stricmp(axe, "LY_HAUT") == 0) g_cfg.axeGaz = AXE_GAZ_LY_HAUT;
		else g_cfg.axeGaz = AXE_GAZ_RT;

		ReglagesDegats& r = g_modele.reglages;
		// Solidité moteur : réglage « niveau », sinon déduite de l'ancien usure_rupteur
		{
			const int ancien = niveauLePlusProche(USURE_RUPTEUR, lireFloat("moteur", "usure_rupteur", 0.75f, chemin));
			g_cfg.niveauMoteur = std::clamp(static_cast<int>(GetPrivateProfileIntA("moteur", "niveau", ancien, chemin)), 0, 3);
			r.multiplicateurMoteur = MULT_MOTEUR[g_cfg.niveauMoteur] * facteurUsure(P_PISTON);
		}
		r.thermiqueProgressive = GetPrivateProfileIntA("moteur", "thermique_progressive", 0, chemin) != 0;
		r.usureSurchauffeParSeconde = lireFloat("moteur", "usure_surchauffe", r.usureSurchauffeParSeconde, chemin);
		r.usureSurregime            = lireFloat("moteur", "usure_surregime", r.usureSurregime, chemin);
		r.gazMoteurFatigue          = std::clamp(lireFloat("moteur", "gaz_fatigue", r.gazMoteurFatigue, chemin), 0.0f, 1.0f);
		r.gazMoteurAgonie           = std::clamp(lireFloat("moteur", "gaz_agonie", r.gazMoteurAgonie, chemin), 0.0f, 1.0f);
		{
			const int ancien = niveauLePlusProche(SEUIL_PNEUS_ANCIENS, lireFloat("pneus", "seuil_atterrissage", 4.0f, chemin));
			g_cfg.niveauPneus = std::clamp(static_cast<int>(GetPrivateProfileIntA("pneus", "niveau", ancien, chemin)), 0, 3);
			r.seuilAtterrissage = SEUIL_PNEUS[g_cfg.niveauPneus];
		}
		r.gazPneuAvant              = std::clamp(lireFloat("pneus", "gaz_pneu_avant", r.gazPneuAvant, chemin), 0.0f, 1.0f);
		r.gazPneuArriere            = std::clamp(lireFloat("pneus", "gaz_pneu_arriere", r.gazPneuArriere, chemin), 0.0f, 1.0f);
		r.tremblementAvant          = std::clamp(lireFloat("pneus", "tremblement_avant", r.tremblementAvant, chemin), 0.0f, 0.3f);
		r.tremblementArriere        = std::clamp(lireFloat("pneus", "tremblement_arriere", r.tremblementArriere, chemin), 0.0f, 0.3f);
		r.tirageAvant               = std::clamp(lireFloat("pneus", "tirage_avant", r.tirageAvant, chemin), 0.0f, 0.3f);
		appliquerChutes();

		journal("Réglages : actif=%d stand=%d chutes=%s moteur=%s pneus=%s (langue %d)",
			g_cfg.actif, g_cfg.modeReparation, N(NOMS_CHUTES, g_cfg.chutes),
			N(NOMS_SOLIDITE, g_cfg.niveauMoteur),
			N(NOMS_SOLIDITE, g_cfg.niveauPneus), g_langue);
	}

	// --- Clavier et souris -------------------------------------------------------
	bool g_precedent[256] = {};
	bool g_actuel[256] = {};

	bool jeuAuPremierPlan()
	{
		DWORD pid = 0;
		GetWindowThreadProcessId(GetForegroundWindow(), &pid);
		return pid == GetCurrentProcessId();
	}

	int modsActuels()
	{
		int m = 0;
		if (g_actuel[VK_SHIFT]) m |= MODIF_MAJ;
		if (g_actuel[VK_CONTROL]) m |= MODIF_CTRL;
		if (g_actuel[VK_MENU]) m |= MODIF_ALT;
		return m;
	}

	bool vientDetreAppuyee(int vk) { return vk > 0 && vk < 256 && g_actuel[vk] && !g_precedent[vk]; }
	bool raccourciDeclenche(const Raccourci& r) { return vientDetreAppuyee(r.vk) && modsActuels() == r.mod; }

	bool estModificateur(int vk)
	{
		return vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU ||
		       (vk >= VK_LSHIFT && vk <= VK_RMENU) || vk == VK_LWIN || vk == VK_RWIN;
	}

	void nomRaccourci(const Raccourci& r, char* buf, size_t taille)
	{
		if (r.vk == 0) { snprintf(buf, taille, "%s", L("Aucune", "None")); return; }
		char touche[64] = "";
		UINT scan = MapVirtualKeyA(static_cast<UINT>(r.vk), MAPVK_VK_TO_VSC);
		LONG lparam = static_cast<LONG>(scan << 16);
		switch (r.vk) {
		case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT:
		case VK_HOME: case VK_END: case VK_INSERT: case VK_DELETE: case VK_DIVIDE: case VK_NUMLOCK:
			lparam |= (1 << 24); break;
		default: break;
		}
		if (!scan || GetKeyNameTextA(lparam, touche, sizeof(touche)) <= 0)
			snprintf(touche, sizeof(touche), "%s %d", L("Touche", "Key"), r.vk);
		snprintf(buf, taille, "%s%s%s%s",
			(r.mod & MODIF_CTRL) ? "Ctrl+" : "", (r.mod & MODIF_MAJ) ? L("Maj+", "Shift+") : "",
			(r.mod & MODIF_ALT) ? "Alt+" : "", touche);
	}

	// Position de la souris dans la zone 16:9 du jeu (0..1)
	bool sourisNormalisee(float& x, float& y)
	{
		HWND fen = GetForegroundWindow();
		POINT p;
		RECT rc;
		if (!fen || !GetCursorPos(&p) || !ScreenToClient(fen, &p) || !GetClientRect(fen, &rc)) return false;
		const int w = rc.right - rc.left, h = rc.bottom - rc.top;
		if (w <= 0 || h <= 0) return false;
		int vx = 0, vy = 0, vw = w, vh = h;
		if (w * 9 > h * 16) { vw = h * 16 / 9; vx = (w - vw) / 2; }
		else if (w * 9 < h * 16) { vh = w * 9 / 16; vy = (h - vh) / 2; }
		x = static_cast<float>(p.x - vx) / static_cast<float>(vw);
		y = static_cast<float>(p.y - vy) / static_cast<float>(vh);
		return true;
	}

	bool dans(float px, float py, float x, float y, float l, float h)
	{
		return px >= x && px <= x + l && py >= y && py <= y + h;
	}

	// --- Dessin (primitives) -------------------------------------------------------
	void rectangle(float x, float y, float l, float h, unsigned long c, int sprite = 0)
	{
		if (g_nq >= MAX_QUADS) return;
		SPluginQuad_t& q = g_quads[g_nq++];
		q.m_aafPos[0][0] = x;     q.m_aafPos[0][1] = y;
		q.m_aafPos[1][0] = x;     q.m_aafPos[1][1] = y + h;
		q.m_aafPos[2][0] = x + l; q.m_aafPos[2][1] = y + h;
		q.m_aafPos[3][0] = x + l; q.m_aafPos[3][1] = y;
		q.m_iSprite = sprite;
		q.m_ulColor = c;
	}

	// Icône carrée de hauteur h
	void icone(int sprite, float x, float y, float h, unsigned long c)
	{
		rectangle(x, y, h * CARRE, h, c, sprite);
	}

	// Bêta 3.6 : ombre portée des textes du HUD (lisibles même sans fond sur un décor clair)
	bool g_ombreTextes = false;
	constexpr unsigned long COULEUR_OMBRE = 0xD0000000;
	void texte(const char* t, float x, float y, float taille, int just, unsigned long c, int police = POLICE_NORMALE)
	{
		if (g_ombreTextes && g_ns + 1 < MAX_TEXTES && (c >> 24) > 0x40) {
			SPluginString_t& o = g_textes[g_ns++];
			snprintf(o.m_szString, sizeof(o.m_szString), "%s", t);
			const float d = 0.0011f * std::max(0.5f, taille / TAILLE_POLICE);
			o.m_afPos[0] = x + d * CARRE; o.m_afPos[1] = y + d;
			o.m_iFont = police; o.m_fSize = taille; o.m_iJustify = just; o.m_ulColor = COULEUR_OMBRE;
		}
		if (g_ns >= MAX_TEXTES) return;
		SPluginString_t& s = g_textes[g_ns++];
		snprintf(s.m_szString, sizeof(s.m_szString), "%s", t);
		s.m_afPos[0] = x; s.m_afPos[1] = y;
		s.m_iFont = police; s.m_fSize = taille; s.m_iJustify = just; s.m_ulColor = c;
	}

	// --- Sons (fichiers .wav du dossier mxb_engine_damage_data\sounds) --------------
	// Joués par Windows par-dessus le jeu, depuis la mémoire, au volume du réglage.
	enum { SON_MOTEUR = 0, SON_CREVAISON = 1, SON_FREINS = 2, SON_ALERTE = 3, SON_EMBRAYAGE = 4, SON_POT = 5, SON_POT_PERCE = 6, NB_SONS = 7 };
	const char* const FICHIERS_SONS[NB_SONS] = {"moteur_casse.wav", "crevaison.wav", "freins_chauds.wav", "alerte.wav", "embrayage.wav", "echappement.wav", "pot_perce.wav"};
	struct Son { std::vector<char> original; std::vector<char> joue; size_t debutDonnees = 0, tailleDonnees = 0; };
	Son g_sons[NB_SONS];

	void dossierDuPlugin(char* buf, size_t taille)
	{
		buf[0] = '\0';
		HMODULE m = GetModuleHandleA(NOM_PLUGIN ".dlo");
		if (!m || !GetModuleFileNameA(m, buf, static_cast<DWORD>(taille))) return;
		char* dernier = strrchr(buf, '\\');
		if (dernier) *dernier = '\0';
	}

	// Lit un .wav PCM 16 bits et repère ses échantillons (morceau « data »)
	bool chargerSon(Son& son, const char* chemin)
	{
		FILE* f = nullptr;
		if (fopen_s(&f, chemin, "rb") != 0 || !f) return false;
		fseek(f, 0, SEEK_END);
		const long n = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (n < 44 || n > 4 * 1024 * 1024) { fclose(f); return false; }
		son.original.resize(static_cast<size_t>(n));
		const size_t lus = fread(son.original.data(), 1, son.original.size(), f);
		fclose(f);
		if (lus != son.original.size() || memcmp(son.original.data(), "RIFF", 4) != 0) return false;
		for (size_t i = 12; i + 8 <= son.original.size();) {
			uint32_t taille = 0;
			memcpy(&taille, son.original.data() + i + 4, 4);
			if (memcmp(son.original.data() + i, "data", 4) == 0) {
				son.debutDonnees = i + 8;
				son.tailleDonnees = std::min<size_t>(taille, son.original.size() - son.debutDonnees);
				son.joue = son.original;
				return true;
			}
			i += 8 + taille + (taille & 1);
		}
		return false;
	}

	// Recalcule les copies au volume choisi (les sons en cours sont arrêtés d'abord)
	void appliquerVolume()
	{
		PlaySoundA(nullptr, nullptr, 0);
		const float v = VOLUME_SONS[g_cfg.sons];
		for (Son& son : g_sons) {
			if (son.joue.empty()) continue;
			const int16_t* src = reinterpret_cast<const int16_t*>(son.original.data() + son.debutDonnees);
			int16_t* dst = reinterpret_cast<int16_t*>(son.joue.data() + son.debutDonnees);
			for (size_t i = 0; i < son.tailleDonnees / 2; ++i) dst[i] = static_cast<int16_t>(src[i] * v);
		}
	}

	void chargerSons()
	{
		char dossier[MAX_PATH];
		dossierDuPlugin(dossier, sizeof(dossier));
		int n = 0;
		for (int i = 0; i < NB_SONS; ++i) {
			char chemin[MAX_PATH];
			snprintf(chemin, sizeof(chemin), "%s\\" NOM_PLUGIN "_data\\sounds\\%s", dossier, FICHIERS_SONS[i]);
			if (chargerSon(g_sons[i], chemin)) ++n;
			else journal("Son introuvable : %s", chemin);
		}
		appliquerVolume();
		journal("Sons chargés : %d sur %d", n, NB_SONS);
	}

	void jouerSon(int i)
	{
		if (g_cfg.sons == 0 || i < 0 || i >= NB_SONS || g_sons[i].joue.empty()) return;
		PlaySoundA(g_sons[i].joue.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
	}

	// --- Fumée à l'écran (à partir de 80 % d'usure) --------------------------------
	struct Volute { float x, y, vx, vy, age, vie, taille0, taille1, alpha, gris; };
	constexpr int MAX_VOLUTES = 64;
	Volute g_volutes[MAX_VOLUTES];
	int g_nbVolutes = 0;
	float g_aEmettre = 0.0f;
	float g_aVapeur = 0.0f;
	uint32_t g_aleaFumee = 0x1234567u;
	float hasardFumee() { g_aleaFumee = g_aleaFumee * 1664525u + 1013904223u; return (g_aleaFumee >> 8) / 16777216.0f; }
	ULONGLONG g_derniereImageFumee = 0;
	float g_tempsCasse = 0.0f;   // depuis combien de temps le moteur est cassé

	void mettreAJourFumee(float dt)
	{
		// Intensité : 0 sous 80 %, monte jusqu'à 100 %, au maximum quand le moteur casse
		const float usure = g_modele.usureMoteur();
		float intensite = 0.0f;
		if (g_modele.moteurCasse()) intensite = g_tempsCasse < 20.0f ? 1.0f : 0.6f;
		else if (usure >= 80.0f) intensite = 0.15f + 0.6f * (usure - 80.0f) / 20.0f;
		if (!g_cfg.fumee || !g_cfg.actif) intensite = 0.0f;
		if (g_modele.moteurCasse()) g_tempsCasse += dt; else g_tempsCasse = 0.0f;

		g_aEmettre += intensite * 18.0f * dt;
		while (g_aEmettre >= 1.0f && g_nbVolutes < MAX_VOLUTES) {
			g_aEmettre -= 1.0f;
			Volute& v = g_volutes[g_nbVolutes++];
			v.x = 0.5f + (hasardFumee() - 0.5f) * 0.14f;
			v.y = 1.02f;
			v.vx = (hasardFumee() - 0.5f) * 0.04f;
			v.vy = -(0.09f + hasardFumee() * 0.09f);
			v.age = 0.0f;
			v.vie = 2.5f + hasardFumee() * 1.5f;
			v.taille0 = 0.05f + hasardFumee() * 0.03f;
			v.taille1 = 0.32f + hasardFumee() * 0.16f;
			v.alpha = 0.22f + 0.38f * intensite;
			// gris clair qui fonce avec l'usure ; presque noir moteur cassé
			v.gris = g_modele.moteurCasse() ? 0.13f + hasardFumee() * 0.08f : 0.62f - 0.3f * intensite + hasardFumee() * 0.1f;
		}
		if (g_aEmettre > 1.0f) g_aEmettre = 1.0f;
		// 2.1 : vapeur blanche du radiateur percé (plus légère et plus rapide que la fumée)
		const float vapeur = (g_cfg.fumee && g_cfg.actif) ? g_chocs.vapeur(g_charge) : 0.0f;
		g_aVapeur += vapeur * 14.0f * dt;
		while (g_aVapeur >= 1.0f && g_nbVolutes < MAX_VOLUTES) {
			g_aVapeur -= 1.0f;
			Volute& v = g_volutes[g_nbVolutes++];
			v.x = 0.5f + (hasardFumee() - 0.5f) * 0.22f;
			v.y = 1.02f;
			v.vx = (hasardFumee() - 0.5f) * 0.06f;
			v.vy = -(0.16f + hasardFumee() * 0.12f);
			v.age = 0.0f;
			v.vie = 1.4f + hasardFumee() * 0.8f;
			v.taille0 = 0.04f + hasardFumee() * 0.03f;
			v.taille1 = 0.22f + hasardFumee() * 0.12f;
			v.alpha = 0.12f + 0.22f * vapeur;
			v.gris = 0.92f + hasardFumee() * 0.08f;
		}
		if (g_aVapeur > 1.0f) g_aVapeur = 1.0f;
		int j = 0;
		for (int i = 0; i < g_nbVolutes; ++i) {
			Volute v = g_volutes[i];
			v.age += dt;
			if (v.age >= v.vie) continue;
			v.x += v.vx * dt;
			v.y += v.vy * dt;
			v.vy *= (1.0f - 0.15f * dt);   // ralentit en montant
			g_volutes[j++] = v;
		}
		g_nbVolutes = j;
	}

	void dessinerFumee()
	{
		for (int i = 0; i < g_nbVolutes; ++i) {
			const Volute& v = g_volutes[i];
			const float p = v.age / v.vie;
			const float h = v.taille0 + (v.taille1 - v.taille0) * p;
			const float a = v.alpha * (1.0f - p) * std::min(1.0f, v.age / 0.3f);
			const unsigned long g = static_cast<unsigned long>(std::clamp(v.gris, 0.0f, 1.0f) * 255.0f);
			const unsigned long c = (g << 16) | (g << 8) | g;
			rectangle(v.x - h * CARRE / 2.0f, v.y - h / 2.0f, h * CARRE, h, avecAlpha(0xFF000000 | c, a), SPR_FUMEE);
		}
	}

	// --- Lunettes (2.1) : boue et fissures, quads tournés -------------------------------
	void quadTourne(float cx, float cy, float h, float angle, unsigned long c, int sprite)
	{
		if (g_nq >= MAX_QUADS) return;
		const float ca = std::cos(angle), sa = std::sin(angle), r = h / 2.0f;
		static const float coins[4][2] = {{-1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}};
		SPluginQuad_t& q = g_quads[g_nq++];
		for (int i = 0; i < 4; ++i) {
			const float x = coins[i][0] * r, y = coins[i][1] * r;
			q.m_aafPos[i][0] = cx + (x * ca - y * sa) * CARRE;
			q.m_aafPos[i][1] = cy + (x * sa + y * ca);
		}
		q.m_iSprite = sprite;
		q.m_ulColor = c;
	}

	void dessinerLunettes()
	{
		if (!g_cfg.actif || g_cfg.lunettes == 0) return;
		for (int i = 0; i < g_chocs.nbFissures(); ++i) {
			const Fissure& f = g_chocs.fissure(i);
			quadTourne(f.x, f.y, f.taille, f.angle, avecAlpha(0xFFFFFFFF, 0.75f), SPR_FISSURE);
		}
		for (int i = 0; i < g_chocs.nbTaches(); ++i) {
			const Tache& t = g_chocs.tache(i);
			// brun terre, un peu plus clair sur les petites taches
			const unsigned long c = t.taille < 0.07f ? 0xFF3C5266 : 0xFF2A3A4A;
			quadTourne(t.x, t.y, t.taille, t.angle, avecAlpha(c, t.alpha), SPR_BOUE);
		}
	}

	// --- Pont (2.1) : état partagé en lecture seule avec les autres plugins ---------------
	void ouvrirPont()
	{
		if (!g_cfg.pontActif || g_pont) return;
		PSECURITY_DESCRIPTOR descripteur = nullptr;
		// Tout lecteur de la session peut ouvrir une vue en lecture. Le handle
		// retourné au créateur permet de publier sans accorder l'écriture à ces lecteurs.
		if (!ConvertStringSecurityDescriptorToSecurityDescriptorA("D:P(A;;0x00020005;;;WD)(A;;0x00020005;;;RC)(A;;0x00020005;;;AC)", SDDL_REVISION_1, &descripteur, nullptr)) {
			journal("Pont : descripteur de sécurité indisponible");
			return;
		}
		SECURITY_ATTRIBUTES droits{sizeof(droits), descripteur, FALSE};
		g_pontFichier = CreateFileMappingA(INVALID_HANDLE_VALUE, &droits, PAGE_READWRITE, 0, sizeof(MXED_Bridge), MXED_BRIDGE_NAME);
		const DWORD erreur = GetLastError();
		LocalFree(descripteur);
		if (!g_pontFichier || erreur == ERROR_ALREADY_EXISTS) {
			if (g_pontFichier) CloseHandle(g_pontFichier);
			g_pontFichier = nullptr;
			journal("Pont : non créé (erreur %lu)", erreur);
			return;
		}
		g_pont = static_cast<MXED_Bridge*>(MapViewOfFile(g_pontFichier, FILE_MAP_WRITE, 0, 0, sizeof(MXED_Bridge)));
		if (!g_pont) { CloseHandle(g_pontFichier); g_pontFichier = nullptr; journal("Pont : non ouvert"); return; }
		memset(static_cast<void*>(g_pont), 0, sizeof(MXED_Bridge));
		g_pont->magic = MXED_BRIDGE_MAGIC;
		g_pont->version = MXED_BRIDGE_VERSION;
		g_pont->size = sizeof(MXED_Bridge);
		journal("Pont ouvert : %s (%u octets, lecture seule pour les autres plugins)", MXED_BRIDGE_NAME, static_cast<unsigned>(sizeof(MXED_Bridge)));
	}
	void invaliderPont()
	{
		if (!g_pont) return;
		++g_pont->sequence;
		MemoryBarrier();
		g_pont->flags = 0;
		g_pont->magic = 0;
		MemoryBarrier();
		++g_pont->sequence;
	}

	void fermerPont()
	{
		invaliderPont();
		if (g_pont) { UnmapViewOfFile(g_pont); g_pont = nullptr; }
		if (g_pontFichier) { CloseHandle(g_pontFichier); g_pontFichier = nullptr; }
	}
	void ecrirePont(float temps, float direction)
	{
		if (!g_pont || !g_cfg.pontActif) return;
		MXED_Bridge& b = *g_pont;
		b.sequence = b.sequence + 1u;   // impair : écriture en cours
		MemoryBarrier();
		b.magic = MXED_BRIDGE_MAGIC;
		b.flags = (g_cfg.actif ? MXED_FLAG_ACTIVE : 0u) | (g_enPiste ? MXED_FLAG_ON_TRACK : 0u) |
		          (g_enMarche ? MXED_FLAG_RUNNING : 0u) | (g_cfg.economie ? MXED_FLAG_ECONOMY : 0u);
		b.gameTime = temps;
		b.engineWear = g_modele.usureMoteur();
		b.tyreWear[0] = g_pneus[0].usure(); b.tyreWear[1] = g_pneus[1].usure();
		b.brakeWear = g_freins.usure(); b.clutchWear = g_embrayage.usure(); b.chainWear = g_chaine.usure();
		b.radiatorLeak[0] = g_chocs.fuite(0); b.radiatorLeak[1] = g_chocs.fuite(1);
		b.brakeHeat = g_freins.chaleur(); b.clutchHeat = g_embrayage.chaleur();
		b.handlebarBend = g_chocs.guidon();
		b.airFilterClog = g_filtre.encrassement(); b.forkSealWear = g_joints.usure();   // Bêta 3.1
		b.lastRacePlace = g_dernierePlace; b.lastRaceEntrants = g_derniersPartants;
		b.rimBend[0] = g_roues.voile(0); b.rimBend[1] = g_roues.voile(1);   // Bêta 3.2
		b.coolantLevel = g_refroid.niveau(); b.exhaustDamage = g_pot.cabosse(); b.engineTempEstimated = g_tempMoteur;
		b.fuelRangeMinutes = g_carb.autonomie(); b.fuelPerHour = g_carb.consommation(); b.engineOilLife = 100.0f - std::min(100.0f, g_huile4T.usure());   // 3.4
		b.terrain = g_terrain; b.championshipPoints = g_saison.manches > 0 ? g_saison.points : -1; b.usedParts = g_occasions;   // 3.0 RC6
		b.goggleMud = g_chocs.couverture();
		b.engineBlown = g_modele.moteurCasse();
		b.misfiring = g_modele.enRate();
		b.flat[0] = g_modele.pneuAvantCreve(); b.flat[1] = g_modele.pneuArriereCreve();
		b.chainBroken = g_chaine.cassee();
		b.goggleCracks = g_chocs.nbFissures();
		b.serviceDue = g_heuresRevision > profilDe(typeMoteurEffectif()).heuresRevision;
		b.throttleFactor = g_modele.facteurGaz() * g_embrayage.facteurGaz() * g_chaine.facteurGaz() * g_pneus[1].adherence();
		b.brakeFactor = facteurFreinAvant();
		b.steerOffset = direction;
		b.ridingHours = g_heuresTotal;
		b.lastLandingImpact = g_modele.dernierAtterrissage();
		b.credits = g_credits;
		b.crashCount = g_cpt.chutes; b.landingCount = g_cpt.receptions; b.flatCount = g_cpt.crevaisons;
		b.engineBlowCount = g_cpt.moteurs; b.chainBreakCount = g_cpt.chaines; b.radiatorHitCount = g_cpt.radiateurs;
		b.handlebarBendCount = g_cpt.guidons; b.repairCount = g_cpt.reparations;
		snprintf(b.bikeName, sizeof(b.bikeName), "%s", g_event.m_szBikeName);
		MemoryBarrier();
		b.sequence = b.sequence + 1u;   // pair : terminé
	}

	// --- Actions ---------------------------------------------------------------------
	bool aReparer()
	{
		return g_modele.usureMoteur() > 0.0f || g_modele.pneuAvantCreve() || g_modele.pneuArriereCreve() ||
		       g_freins.usure() > 0.0f || g_freins.chaleur() > 0.05f || g_embrayage.usure() > 0.0f ||
		       g_pneus[0].usure() > 0.0f || g_pneus[1].usure() > 0.0f || g_chaine.usure() > 0.0f ||
		       g_chocs.radiateurPerce() || g_chocs.guidonTordu() || g_filtre.encrassement() > 0.0f || g_joints.usure() > 0.0f ||
		       g_roues.voile(0) + g_roues.voile(1) + g_roues.rayons(0) + g_roues.rayons(1) + g_roues.roulement(0) + g_roues.roulement(1) > 0.0f ||
		       g_pot.cabosse() > 0.0f || g_refroid.niveau() < 100.0f;
	}

	enum class CauseGaz { Moteur, Embrayage, Chaine, Pneus, Filtre, Roues, Echappement, Surchauffe };
	struct DiagnosticGaz { float facteur; CauseGaz cause; float usure; };   // usure : sans la qualité des pièces (3.1)

	// 3.1 : la qualité des pièces du moteur et de la transmission règle la puissance. Le jeu ne permet
	// pas d'en ajouter : Compétition = 100 % de la moto d'origine, les autres brident un peu les gaz.
	constexpr int PIECES_PERF[6] = {P_PISTON, P_MOTEUR, P_ECHAPPEMENT, P_FILTRE, P_EMBRAYAGE, P_CHAINE};
	float pertePieceQualite(int q)   // en fraction de puissance, par pièce
	{
		return q == QUALITE_COMPETITION ? 0.0f : q == QUALITE_RENFORCEE ? 0.004f : q == QUALITE_OCCASION ? 0.015f : 0.007f;
	}
	float facteurPiecesQualite()
	{
		if (!g_cfg.perfQualite) return 1.0f;
		float perte = 0.0f;
		for (int bit : PIECES_PERF) perte += pertePieceQualite(qualitePosee(bit));
		return 1.0f - perte;   // toutes standard : -4,2 % ; toutes d'occasion : -9 %
	}

	DiagnosticGaz diagnosticGaz()
	{
		const float moteur = g_modele.facteurGazMoteur();
		const float limite = std::min(moteur, g_modele.plafondGazCrevaison());
		const float embrayage = g_embrayage.facteurGaz();
		const float chaine = g_chaine.facteurGaz();
		const float adherence = g_pneus[1].adherence();
		// Une crevaison n'ajoute une perte que si son plafond est inférieur à celui du moteur.
		const float pneus = moteur > 0.0f ? limite / moteur * adherence : adherence;
		const float filtre = g_filtre.facteurGaz();   // Bêta 3.1
		// Bêta 3.2 : roue arrière voilée ou avec du jeu, pot cabossé, surchauffe (manque de liquide)
		const float roues = g_roues.facteurGaz(), pot = g_pot.facteurGaz();
		const float chauffe = g_refroid.facteurGaz(g_tempMoteur, g_event.m_afEngineTemperatureAlarm[1]);
		const float facteurs[] = {moteur, embrayage, chaine, pneus, filtre, roues, pot, chauffe};
		const auto cause = std::min_element(facteurs, facteurs + 8) - facteurs;
		const float usure = limite * embrayage * chaine * adherence * filtre * roues * pot * chauffe;
		return {usure * facteurPiecesQualite(), static_cast<CauseGaz>(cause), usure};
	}

	// 3.8 : cause du bridage en clair (« Liquide à 0 % ») et intervention qui le corrige
	void texteCauseGaz(CauseGaz cause, char* buf, size_t n)
	{
		switch (cause) {
		case CauseGaz::Moteur: snprintf(buf, n, L("Moteur usé à %.0f %%", "Engine worn %.0f %%"), g_modele.usureMoteur()); break;
		case CauseGaz::Embrayage: snprintf(buf, n, L("Embrayage usé à %.0f %%", "Clutch worn %.0f %%"), g_embrayage.usure()); break;
		case CauseGaz::Chaine:
			if (g_chaine.cassee()) snprintf(buf, n, "%s", L("Chaîne cassée", "Chain broken"));
			else snprintf(buf, n, L("Chaîne usée à %.0f %%", "Chain worn %.0f %%"), g_chaine.usure());
			break;
		case CauseGaz::Pneus:
			if (g_modele.pneuArriereCreve()) snprintf(buf, n, "%s", L("Pneu arrière crevé", "Rear tyre flat"));
			else if (g_modele.pneuAvantCreve()) snprintf(buf, n, "%s", L("Pneu avant crevé", "Front tyre flat"));
			else snprintf(buf, n, L("Pneu arrière usé à %.0f %%", "Rear tyre worn %.0f %%"), g_pneus[1].usure());
			break;
		case CauseGaz::Filtre: snprintf(buf, n, L("Filtre encrassé à %.0f %%", "Air filter clogged %.0f %%"), g_filtre.encrassement()); break;
		case CauseGaz::Roues:
			if (g_roues.voile(1) > 0.5f) snprintf(buf, n, L("Jante AR voilée à %.0f %%", "Rear rim bent %.0f %%"), g_roues.voile(1));
			else snprintf(buf, n, L("Roulement AR usé à %.0f %%", "Rear bearing worn %.0f %%"), g_roues.roulement(1));
			break;
		case CauseGaz::Echappement: snprintf(buf, n, L("Pot cabossé à %.0f %%", "Exhaust dented %.0f %%"), g_pot.cabosse()); break;
		case CauseGaz::Surchauffe:
			if (g_refroid.niveau() < 30.0f) snprintf(buf, n, L("Liquide à %.0f %%", "Coolant at %.0f %%"), g_refroid.niveau());
			else snprintf(buf, n, "%s", L("Moteur en surchauffe", "Engine overheating"));
			break;
		}
	}
	const char* remedeGaz(CauseGaz cause)
	{
		switch (cause) {
		case CauseGaz::Moteur: return L("Atelier : réviser le moteur", "Workshop: rebuild the engine");
		case CauseGaz::Embrayage: return L("Atelier : changer l'embrayage", "Workshop: replace the clutch");
		case CauseGaz::Chaine: return L("Atelier : changer la chaîne", "Workshop: replace the chain");
		case CauseGaz::Pneus: return L("Atelier : changer le pneu", "Workshop: replace the tyre");
		case CauseGaz::Filtre: return L("Atelier : nettoyer le filtre", "Workshop: clean the air filter");
		case CauseGaz::Roues: return L("Atelier : jante et roulements", "Workshop: rim and bearings");
		case CauseGaz::Echappement: return L("Atelier : réparer l'échappement", "Workshop: repair the exhaust");
		case CauseGaz::Surchauffe:
			return g_refroid.niveau() < 30.0f ? L("Atelier : appoint de liquide", "Workshop: top up the coolant")
			                                  : L("Lever le pied pour refroidir", "Ease off to cool down");
		}
		return "-";
	}
	// 3.8 : ligne « cause du bridage » dans le panneau quand les gaz sont limités
	bool ligneCauseGaz() { return g_cfg.actif && effetsActifs() && diagnosticGaz().usure < 0.995f; }   // 3.1 : la qualité des pièces n'est pas une panne

	const char* causeFreinAvant()
	{
		const float chaleur = g_freins.facteurChaleur(), usure = g_freins.facteurUsure();
		if (g_pneus[0].adherence() < std::min(chaleur, usure)) return L("Pneu avant", "Front tyre");
		if (g_freins.facteurDisque() < std::min(chaleur, usure)) return L("Disques de frein", "Brake discs");   // 3.1
		return chaleur < usure ? L("Freins chauds", "Brakes hot") : L("Plaquettes de frein", "Brake pads");
	}


	// --- Usure gardée pour chaque moto (mxb_engine_damage_motos.ini) ------------------
	void cheminMotos(char* buf, size_t taille) { snprintf(buf, taille, "%s\\" NOM_PLUGIN "_motos.ini", g_dossier); }
	void sectionMoto(char* buf, size_t taille)
	{
		snprintf(buf, taille, "%s", g_event.m_szBikeName[0] ? g_event.m_szBikeName : "?");
		for (char* p = buf; *p; ++p)
			if (*p == '[' || *p == ']' || *p == '=' || *p == ';' || static_cast<unsigned char>(*p) < 32) *p = '_';
	}

	void sectionCarriereA4(char (&section)[220])
	{
		const char* id = g_event.m_szBikeID;
		const size_t capacite = sizeof(g_event.m_szBikeID);
		const char* prefixe = id[0] ? "a4_id_" : "a4_nom_";
		if (!id[0]) id = g_event.m_szBikeName;
		char* p = section;
		while (*prefixe) *p++ = *prefixe++;
		constexpr char HEX[] = "0123456789abcdef";
		for (size_t i = 0; i < capacite && id[i]; ++i) {
			const auto octet = static_cast<unsigned char>(id[i]);
			*p++ = HEX[octet >> 4]; *p++ = HEX[octet & 15];
		}
		*p = 0;
	}

	bool ecrireEntierA4(const char* section, const char* cle, int valeur, const char* chemin)
	{
		char texteValeur[32];
		snprintf(texteValeur, sizeof(texteValeur), "%d", valeur);
		return WritePrivateProfileStringA(section, cle, texteValeur, chemin) != 0;
	}

	int dateVersement()
	{
		SYSTEMTIME maintenant{};
		GetLocalTime(&maintenant);
		return maintenant.wYear * 10000 + maintenant.wMonth * 100 + maintenant.wDay;
	}

	int lireDateVersement(const char* section, int objectif, const char* chemin)
	{
		char cle[32];
		cleObjectifA4(cle, "date_versement", objectif);
		const int date = int(GetPrivateProfileIntA(section, cle, 0, chemin));
		const int mois = date / 100 % 100, jour = date % 100;
		return date >= 19700101 && date <= 99991231 && mois >= 1 && mois <= 12 && jour >= 1 && jour <= 31 ? date : 0;
	}

	// Le journal contient le solde final, donc rejouer une écriture interrompue est idempotent.
	bool terminerVersementA4(const char* chemin, int* soldeEnMemoire = nullptr)
	{
		ini_groupe::Direct direct;   // 3.1 : écritures confirmées (versement)
		char transaction[300];
		if (!GetPrivateProfileStringA("portefeuille", "a4_transaction", "", transaction, sizeof(transaction), chemin))
			return true;
		int objectif = 0, gain = 0, solde = 0;
		std::string section;
		std::istringstream entree(transaction);
		if (!(entree >> section >> objectif >> gain >> solde) || section.find_first_not_of("0123456789abcdef_imno") != std::string::npos ||
		    section.compare(0, 3, "a4_") != 0 || objectif < 0 || objectif >= NB_OBJECTIFS ||
		    gain < 0 || gain > 100000 || solde < 0 || solde > 9999999) return false;
		if (soldeEnMemoire) *soldeEnMemoire = solde;
		int date = 0;
		if (entree >> date) {
			char cleDate[32];
			cleObjectifA4(cleDate, "date_versement", objectif);
			if (!ecrireEntierA4(section.c_str(), cleDate, date, chemin)) return false;
		}
		char cle[32];
		cleObjectifA4(cle, "versement", objectif);
		return ecrireEntierA4(section.c_str(), cle, gain, chemin) &&
		       ecrireEntierA4("portefeuille", "credits", solde, chemin) &&
		       WritePrivateProfileStringA("portefeuille", "a4_transaction", "", chemin);
	}

	// --- Bêta 3.2 : historique des chutes et de l'atelier (fichier des motos, toutes motos) ---
	constexpr int NB_HISTO = 10;
	struct EntreeHisto { char texte[120]; };
	EntreeHisto g_histoChutes[NB_HISTO] = {}, g_histoAtelier[NB_HISTO] = {};
	int g_nbHistoChutes = 0, g_nbHistoAtelier = 0;
	void appliquerRenforts();
	void dateCourte(char* buf, size_t taille)
	{
		SYSTEMTIME st; GetLocalTime(&st);
		snprintf(buf, taille, "%02d/%02d %02d:%02d", st.wDay, st.wMonth, st.wHour, st.wMinute);
	}
	void sauverHistorique()
	{
		if (!g_dossier[0]) return;
		Chrono chrono("historique");   // 3.1
		ini_groupe::Lot lot;   // 3.1 : une écriture par section, en arrière-plan (à chaque chute : 80 ms avant)
		char chemin[MAX_PATH], cle[16], v[16];
		cheminMotos(chemin, sizeof(chemin));
		for (int i = 0; i < NB_HISTO; ++i) {
			snprintf(cle, sizeof(cle), "c%d", i);
			WritePrivateProfileStringA("historique_chutes", cle, i < g_nbHistoChutes ? g_histoChutes[i].texte : "", chemin);
			snprintf(cle, sizeof(cle), "a%d", i);
			WritePrivateProfileStringA("historique_atelier", cle, i < g_nbHistoAtelier ? g_histoAtelier[i].texte : "", chemin);
		}
		snprintf(v, sizeof(v), "%d", g_nbHistoChutes); WritePrivateProfileStringA("historique_chutes", "n", v, chemin);
		snprintf(v, sizeof(v), "%d", g_nbHistoAtelier); WritePrivateProfileStringA("historique_atelier", "n", v, chemin);
	}
	void chargerHistorique(const char* chemin)
	{
		char cle[16];
		g_nbHistoChutes = std::clamp(static_cast<int>(GetPrivateProfileIntA("historique_chutes", "n", 0, chemin)), 0, NB_HISTO);
		g_nbHistoAtelier = std::clamp(static_cast<int>(GetPrivateProfileIntA("historique_atelier", "n", 0, chemin)), 0, NB_HISTO);
		for (int i = 0; i < NB_HISTO; ++i) {
			snprintf(cle, sizeof(cle), "c%d", i);
			GetPrivateProfileStringA("historique_chutes", cle, "", g_histoChutes[i].texte, sizeof(g_histoChutes[i].texte), chemin);
			snprintf(cle, sizeof(cle), "a%d", i);
			GetPrivateProfileStringA("historique_atelier", cle, "", g_histoAtelier[i].texte, sizeof(g_histoAtelier[i].texte), chemin);
		}
	}
	// Le plus récent en premier
	void ajouterHisto(EntreeHisto* liste, int& n, const char* texte)
	{
		for (int i = std::min(n, NB_HISTO - 1); i > 0; --i) liste[i] = liste[i - 1];
		snprintf(liste[0].texte, sizeof(liste[0].texte), "%s", texte);
		n = std::min(n + 1, NB_HISTO);
		sauverHistorique();
	}
	// Dépense de l'atelier : historique + saison (budget)
	bool g_budgetSignale = false;
	void noterDepense(const char* quoi, int cout, int qualite)
	{
		char d[24], txt[120];
		dateCourte(d, sizeof(d));
		snprintf(txt, sizeof(txt), "%s|%.40s|%.40s%s|%d", d, g_event.m_szBikeName, quoi, qualite == QUALITE_RENFORCEE ? " +" : qualite == QUALITE_OCCASION ? " (occ.)" : qualite == QUALITE_COMPETITION ? " (comp.)" : "", cout);
		ajouterHisto(g_histoAtelier, g_nbHistoAtelier, txt);
		g_saison.depenses += std::max(0, cout);
		g_depensesVie = std::min(g_depensesVie + std::max(0, cout), 1000000000);   // 3.3 : par moto
	}
	// --- Bêta 3.4 : historique des pleins et paiement ---------------------------------
	constexpr int NB_HISTO_CARB = 6;
	EntreeHisto g_histoCarb[NB_HISTO_CARB] = {};
	int g_nbHistoCarb = 0;
	void sauverHistoCarb()
	{
		if (!g_dossier[0]) return;
		char chemin[MAX_PATH], cle[16], v[16];
		cheminMotos(chemin, sizeof(chemin));
		for (int i = 0; i < NB_HISTO_CARB; ++i) {
			snprintf(cle, sizeof(cle), "p%d", i);
			WritePrivateProfileStringA("historique_carburant", cle, i < g_nbHistoCarb ? g_histoCarb[i].texte : "", chemin);
		}
		snprintf(v, sizeof(v), "%d", g_nbHistoCarb); WritePrivateProfileStringA("historique_carburant", "n", v, chemin);
	}
	void chargerHistoCarb(const char* chemin)
	{
		char cle[16];
		g_nbHistoCarb = std::clamp(static_cast<int>(GetPrivateProfileIntA("historique_carburant", "n", 0, chemin)), 0, NB_HISTO_CARB);
		for (int i = 0; i < NB_HISTO_CARB; ++i) {
			snprintf(cle, sizeof(cle), "p%d", i);
			GetPrivateProfileStringA("historique_carburant", cle, "", g_histoCarb[i].texte, sizeof(g_histoCarb[i].texte), chemin);
		}
	}
	void sauverPortefeuille();
	void ecrireResumeMenu();
	// 3.8 : niveau de référence du réservoir écrit tout de suite après un plein payé
	void sauverNiveauCarburant()
	{
		if (!g_motoConnue || !g_dossier[0]) return;
		char chemin[MAX_PATH], s[100], v[32];
		cheminMotos(chemin, sizeof(chemin)); sectionMoto(s, sizeof(s));
		snprintf(v, sizeof(v), "%.3f", g_carb.dernier()); WritePrivateProfileStringA(s, "carb_niveau", v, chemin);
	}
	// Plein constaté dans le jeu (niveau qui remonte) : stock de l'atelier, puis crédits, puis dette.
	// 2 temps : l'huile du mélange (1:40) est prise au stock d'huile, sinon achetée.
	void traiterPlein(float litres)
	{
		if (!(litres > 0.0f)) return;
		const bool deuxTemps = typeMoteurEffectif() == MOTEUR_2T;
		int cout = 0, dette = 0; float duStock = 0.0f;
		if (g_cfg.carbActif && g_cfg.economie) {
			const PaiementPlein p = payerPlein(litres, g_stockCarburant, g_credits, PRIX_LITRE[std::clamp(g_cfg.prixLitre, 0, 8)]);
			cout = p.cout; dette = p.dette; duStock = p.duStock;
			if (deuxTemps) {
				float huile = litres * RATIO_MELANGE_2T;
				const float pris = std::min(g_stockHuile2T, huile);
				g_stockHuile2T -= pris; huile -= pris;
				if (huile > 0.0f) {
					const int du = static_cast<int>(std::ceil(huile * PRIX_HUILE_2T - 0.001f));
					const int paye = std::min(std::max(0, g_credits), du);
					g_credits -= paye; cout += paye; dette += du - paye;
				}
			}
			g_detteCarburant = std::min(g_detteCarburant + dette, 1000000);
			g_saison.depenses += cout; g_saison.carburant += cout;
			g_depensesVie = std::min(g_depensesVie + cout, 1000000000);
			sauverNiveauCarburant();   // 3.8 : niveau d'abord : après un arrêt brutal, ce plein n'est jamais refacturé
			sauverPortefeuille();
		}
		g_litresVie = std::min(g_litresVie + litres, 1e7f);
		char d[24], txt[120], msg[96];
		dateCourte(d, sizeof(d));
		snprintf(txt, sizeof(txt), "%s|%.40s|%.2f|%.2f|%d|%d", d, g_event.m_szBikeName, litres, duStock, cout, dette);
		for (int i = std::min(g_nbHistoCarb, NB_HISTO_CARB - 1); i > 0; --i) g_histoCarb[i] = g_histoCarb[i - 1];
		snprintf(g_histoCarb[0].texte, sizeof(g_histoCarb[0].texte), "%s", txt);
		g_nbHistoCarb = std::min(g_nbHistoCarb + 1, NB_HISTO_CARB);
		sauverHistoCarb();
		if (g_cfg.carbActif && g_cfg.economie) {
			if (dette > 0) snprintf(msg, sizeof(msg), L("PLEIN %.1f L : %d CR, %d À CRÉDIT", "REFUEL %.1f L: %d CR, %d OWED"), litres, cout, dette);
			else snprintf(msg, sizeof(msg), L("PLEIN %.1f L : %d CR", "REFUEL %.1f L: %d CR"), litres, cout);
		} else snprintf(msg, sizeof(msg), L("PLEIN %.1f L", "REFUEL %.1f L"), litres);
		if (g_cfg.carbActif) afficherMessage(msg, dette > 0 ? ATTENTION : SECONDAIRE, 3000);
		journal("Plein : %.2f L (stock %.2f L), %d crédits, dette %d", litres, duStock, cout, dette);
		g_alerteCarb = 0;
	}

	int prixPieceBase(int i, int qualite)
	{
		if (qualite == QUALITE_RENFORCEE) return static_cast<int>(PRIX_PIECES[i] * SURCOUT_RENFORT + 0.5f);
		if (qualite == QUALITE_OCCASION) return std::max(1, static_cast<int>(PRIX_PIECES[i] * PRIX_OCCASION + 0.5f));
		if (qualite == QUALITE_COMPETITION) return static_cast<int>(PRIX_PIECES[i] * PRIX_COMPETITION + 0.5f);   // 3.1
		return PRIX_PIECES[i];
	}
	int prixPiece(int i, int qualite) { return g_equipe.prix(prixPieceBase(i, qualite)); }   // 3.1 : remise de l'équipe
	// Qualité appliquée à une pièce : celle du catalogue (3.1), sinon celle par défaut ;
	// le liquide de refroidissement est toujours standard
	int qualitePour(int bit)
	{
		if (bit == P_LIQUIDE) return QUALITE_STANDARD;
		for (int i = 0; i < NB_PIECES; ++i) if (BITS_PIECES[i] == bit) return g_qualitePiece[i] >= 0 ? g_qualitePiece[i] : g_cfg.qualite;
		return g_cfg.qualite;
	}
	// 3.1 : pièce achetée dans une qualité donnée, posée plus tard
	void noterCommandeQualite(int bits, int qualite)
	{
		bits &= ~P_LIQUIDE;
		g_renfortsCommandes &= ~bits; g_occasionsCommandes &= ~bits; g_competitionsCommandes &= ~bits;
		if (qualite == QUALITE_RENFORCEE) g_renfortsCommandes |= bits;
		if (qualite == QUALITE_OCCASION) g_occasionsCommandes |= bits;
		if (qualite == QUALITE_COMPETITION) g_competitionsCommandes |= bits;
	}
	const char* nomQualite(int q)
	{
		return q == QUALITE_RENFORCEE ? L("Renforcée", "Reinforced") : q == QUALITE_OCCASION ? L("Occasion", "Used")
		     : q == QUALITE_COMPETITION ? L("Compétition", "Racing") : L("Standard", "Standard");
	}

	void sauverPortefeuille()
	{
		ini_groupe::Lot lot;   // 3.1 : une écriture par section au lieu d'une par valeur
		if (!g_dossier[0]) return;
		char chemin[MAX_PATH], v[32];
		cheminMotos(chemin, sizeof(chemin));
		if (!terminerVersementA4(chemin)) return;
		snprintf(v, sizeof(v), "%d", g_credits);
		WritePrivateProfileStringA("portefeuille", "credits", v, chemin);
		snprintf(v, sizeof(v), "%d", g_commandes);
		WritePrivateProfileStringA("portefeuille", "commandes", v, chemin);
		WritePrivateProfileStringA("portefeuille", "entretien_chaine", g_entretienChainePrevu ? "1" : "0", chemin);   // 3.1
		snprintf(v, sizeof(v), "%d", g_renfortsCommandes);   // Bêta 3.2
		WritePrivateProfileStringA("portefeuille", "commandes_renforcees", v, chemin);
		snprintf(v, sizeof(v), "%d", g_occasionsCommandes);   // 3.0 RC6
		WritePrivateProfileStringA("portefeuille", "commandes_occasion", v, chemin);
		snprintf(v, sizeof(v), "%d", g_competitionsCommandes);   // 3.1
		WritePrivateProfileStringA("portefeuille", "commandes_competition", v, chemin);
		snprintf(v, sizeof(v), "%d", g_mecano); WritePrivateProfileStringA("portefeuille", "mecano", v, chemin);   // 3.1
		snprintf(v, sizeof(v), "%d", g_mecanoSaison); WritePrivateProfileStringA("portefeuille", "mecano_saison", v, chemin);
		snprintf(v, sizeof(v), "%d", g_sponsor.c.type); WritePrivateProfileStringA("sponsor", "type", v, chemin);   // 3.1
		snprintf(v, sizeof(v), "%.3f", g_sponsor.c.progres); WritePrivateProfileStringA("sponsor", "progres", v, chemin);
		snprintf(v, sizeof(v), "%d", g_saison.numero);  WritePrivateProfileStringA("saison", "numero", v, chemin);
		snprintf(v, sizeof(v), "%d", g_saison.depenses); WritePrivateProfileStringA("saison", "depenses", v, chemin);
		snprintf(v, sizeof(v), "%d", g_saison.gains);   WritePrivateProfileStringA("saison", "gains", v, chemin);
		snprintf(v, sizeof(v), "%d", g_saison.budget);  WritePrivateProfileStringA("saison", "budget", v, chemin);
		snprintf(v, sizeof(v), "%d", g_saison.carburant); WritePrivateProfileStringA("saison", "carburant", v, chemin);   // Bêta 3.4
		{	// 3.0 RC6 : championnat
			const int champ[5] = {g_saison.manches, g_saison.courues, g_saison.points, g_saison.victoires, g_saison.podiums};
			const char* const cles[5] = {"manches", "manches_courues", "points", "victoires", "podiums"};
			for (int k = 0; k < 5; ++k) { snprintf(v, sizeof(v), "%d", champ[k]); WritePrivateProfileStringA("saison", cles[k], v, chemin); }
		}
		{	// 3.1 : championnat virtuel
			const int val[7] = {g_champ.manches, g_champ.courue, g_champ.nb, g_champ.niveau, static_cast<int>(g_champ.graine & 0x7FFFFFFF), g_champ.victoires, g_champ.podiums};
			const char* const cles[7] = {"manches", "courue", "pilotes", "niveau", "graine", "victoires", "podiums"};
			for (int k = 0; k < 7; ++k) { snprintf(v, sizeof(v), "%d", val[k]); WritePrivateProfileStringA("championnat_virtuel", cles[k], v, chemin); }
			char pts[256] = "";
			for (int k = 0; k <= g_champ.nb; ++k) { char b[16]; snprintf(b, sizeof(b), k ? ",%d" : "%d", g_champ.points[k]); strncat(pts, b, sizeof(pts) - strlen(pts) - 1); }
			WritePrivateProfileStringA("championnat_virtuel", "points", pts, chemin);
			pts[0] = '\0';
			for (int k = 0; k < std::min(g_champ.manches, 40); ++k) { char b[16]; snprintf(b, sizeof(b), k ? ",%d" : "%d", g_champ.placeManche[k]); strncat(pts, b, sizeof(pts) - strlen(pts) - 1); }
			WritePrivateProfileStringA("championnat_virtuel", "places", pts, chemin);
			{   // 3.2 : blessures, forme et abandons des pilotes virtuels
				char bl[256] = "", fo[256] = "", ab[256] = "";
				for (int k = 0; k < g_champ.nb; ++k) {
					char b[16];
					snprintf(b, sizeof(b), k ? ",%d" : "%d", g_champ.blessure[k]); strncat(bl, b, sizeof(bl) - strlen(bl) - 1);
					snprintf(b, sizeof(b), k ? ",%d" : "%d", static_cast<int>(std::lround(g_champ.forme[k] * 100.0f))); strncat(fo, b, sizeof(fo) - strlen(fo) - 1);
					snprintf(b, sizeof(b), k ? ",%d" : "%d", g_champ.abandons[k]); strncat(ab, b, sizeof(ab) - strlen(ab) - 1);
				}
				WritePrivateProfileStringA("championnat_virtuel", "blessures", bl, chemin);
				WritePrivateProfileStringA("championnat_virtuel", "forme", fo, chemin);
				WritePrivateProfileStringA("championnat_virtuel", "abandons", ab, chemin);
			}
			WritePrivateProfileStringA("championnat_virtuel", "calendrier", g_cal.pistes ? "1" : "0", chemin);
			snprintf(v, sizeof(v), "%d", g_budgetChoix); WritePrivateProfileStringA("championnat_virtuel", "budget", v, chemin);
			WritePrivateProfileStringA("championnat_virtuel", "budget_verse", g_budgetVerse ? "1" : "0", chemin);
			snprintf(v, sizeof(v), "%d", g_holeshots); WritePrivateProfileStringA("championnat_virtuel", "holeshots", v, chemin);   // 3.1
			snprintf(v, sizeof(v), "%d", g_holeshotsChamp); WritePrivateProfileStringA("championnat_virtuel", "holeshots_champ", v, chemin);
			snprintf(v, sizeof(v), "%d", g_equipe.etoiles); WritePrivateProfileStringA("equipe", "etoiles", v, chemin);
			snprintf(v, sizeof(v), "%d", g_equipe.c.equipe); WritePrivateProfileStringA("equipe", "contrat", v, chemin);
			snprintf(v, sizeof(v), "%d", g_palm.total); WritePrivateProfileStringA("palmares", "total", v, chemin);
			snprintf(v, sizeof(v), "%d", g_palm.n); WritePrivateProfileStringA("palmares", "nombre", v, chemin);
			for (int k = 0; k < g_palm.n; ++k) {
				char cle[16], val[96]; snprintf(cle, sizeof(cle), "s%d", k + 1);
				palmares::ecrire(g_palm.s[k], val, sizeof(val));
				WritePrivateProfileStringA("palmares", cle, val, chemin);
			}
			for (int k = 0; k < calendrier::MAX_MANCHES; ++k) {
				char cle[16]; snprintf(cle, sizeof(cle), "piste%d", k + 1);
				WritePrivateProfileStringA("championnat_virtuel", cle, g_cal.piste[k], chemin);
			}
		}
		snprintf(v, sizeof(v), "%.2f", g_stockCarburant); WritePrivateProfileStringA("carburant", "stock_litres", v, chemin);
		snprintf(v, sizeof(v), "%.3f", g_stockHuile2T);  WritePrivateProfileStringA("carburant", "stock_huile_2t", v, chemin);
		snprintf(v, sizeof(v), "%d", g_detteCarburant);  WritePrivateProfileStringA("carburant", "dette", v, chemin);
		ecrireResumeMenu();   // 3.1 : panneau du plugin optionnel MXB Race Team Menu
	}

	// =================================================================================
	// 3.0 RC7 : fatigue et blessures du pilote (ex-mod de test MXB Rider Fatigue)
	// Fatigue en roulant, bras tétanisés, blessures en chute, guérison en temps réel (même jeu
	// fermé), médecin payé en crédits. Effets sur les commandes par le plugin manette, comme la
	// casse (hors ligne, sauf si « effets en ligne » est activé).
	// =================================================================================
	pilote::ModelePilote g_pilote;
	pilote::Hasard g_hasardPilote(0xC0FFEEu);
	int   g_niveauPilote = 2;            // 0 coupé, 1 doux, 2 normal, 3 dur
	constexpr float INTENSITE_PILOTE[4] = {0.0f, 0.5f, 1.0f, 1.5f};
	ULONGLONG g_tickPilote = 0, g_sauvegardePilote = 0;
	float g_depuisChocPilote = 0.0f;
	bool  g_tetanise = false;
	int   g_soinsPayes = 0;

	bool piloteActif() { return g_niveauPilote > 0 && g_cfg.actif; }
	const char* nomBlessure(int t)
	{
		switch (std::clamp(t, 0, pilote::NB_TYPES - 1)) {
		case pilote::POIGNET_DROIT: return L("Poignet droit", "Right wrist");
		case pilote::MAIN_GAUCHE: return L("Main gauche", "Left hand");
		case pilote::EPAULE: return L("Épaule", "Shoulder");
		case pilote::COTES: return L("Côtes", "Ribs");
		case pilote::GENOU: return L("Genou", "Knee");
		case pilote::CHEVILLE: return L("Cheville", "Ankle");
		default: return L("Commotion", "Concussion");
		}
	}
	const char* nomGravite(int g)
	{
		return g >= pilote::GRAVE ? L("grave", "serious") : g == pilote::MOYENNE ? L("moyenne", "moderate") : L("légère", "minor");
	}
	void dureeCourte(double s, char* b, size_t n)
	{
		if (s >= 3600.0) snprintf(b, n, "%dh%02d", static_cast<int>(s / 3600.0), static_cast<int>(std::fmod(s, 3600.0) / 60.0));
		else snprintf(b, n, "%d min", std::max(1, static_cast<int>(s / 60.0 + 0.5)));
	}
	// Blessure à soigner en premier : la plus grave, puis la plus longue
	int blessureASoigner()
	{
		int m = -1;
		for (size_t i = 0; i < g_pilote.blessures.size(); ++i) {
			const pilote::Blessure& b = g_pilote.blessures[i];
			if (m < 0 || b.gravite > g_pilote.blessures[static_cast<size_t>(m)].gravite ||
			    (b.gravite == g_pilote.blessures[static_cast<size_t>(m)].gravite && b.restant > g_pilote.blessures[static_cast<size_t>(m)].restant))
				m = static_cast<int>(i);
		}
		return m;
	}

	// 3.1 (pilote 0.3) : la condition physique suit le grade de carrière (Sans grade, Débutant... Légende MX)
	int gradePilote()
	{
		int grade = -1;
		for (int i = 0; i < NB_PALIERS; ++i) {
			if (g_versementsA4[i] < 0 && g_kmA4 < g_ciblesA4[i]) continue;
			grade = i;
		}
		return grade + 1;   // pilote::SANS_GRADE = 0
	}
	const char* nomObjectifA4(int i);   // plus bas (noms des grades)
	const char* nomGradePilote(int g) { return g <= pilote::SANS_GRADE ? L("Sans grade", "No rank") : nomObjectifA4(std::min(g, pilote::NB_GRADES - 1) - 1); }
	const char* nomModeGuerison(int m)
	{
		return m == pilote::ARCADE ? L("Arcade", "Arcade") : m == pilote::HARDCORE ? L("Hardcore", "Hardcore") : L("Réaliste", "Realistic");
	}

	void sauverPilote()
	{
		Chrono chrono("sauvegarde pilote");   // 3.1
		ini_groupe::Lot lot;   // 3.1 : une écriture par section au lieu d'une par valeur
		if (!g_dossier[0]) return;
		char b[64];
		ecrireIniInt("pilote", "niveau", g_niveauPilote);
		ecrireIniInt("pilote", "mode_guerison", g_pilote.mode());
		snprintf(b, sizeof(b), "%.2f", g_pilote.fatigue()); ecrireIni("pilote", "fatigue", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.bras(pilote::BRAS_GAUCHE)); ecrireIni("pilote", "bras_gauche", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.bras(pilote::BRAS_DROIT)); ecrireIni("pilote", "bras_droit", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.jambes()); ecrireIni("pilote", "jambes", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.dos()); ecrireIni("pilote", "dos", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.eau()); ecrireIni("pilote", "hydratation", b);
		for (int i = 0; i < pilote::MAX_HISTORIQUE; ++i) {   // historique : date,type,gravité,km/h,aggravée
			char k[16]; snprintf(k, sizeof(k), "h%d", i);
			if (i < static_cast<int>(g_pilote.historique.size())) {
				const pilote::Evenement& e = g_pilote.historique[static_cast<size_t>(i)];
				snprintf(b, sizeof(b), "%lld,%d,%d,%.0f,%d", e.date, e.type, e.gravite, e.kmh, e.aggravee ? 1 : 0);
				ecrireIni("pilote", k, b);
			} else ecrireIni("pilote", k, nullptr);
		}
		snprintf(b, sizeof(b), "%lld", static_cast<long long>(time(nullptr))); ecrireIni("pilote", "horodatage", b);
		ecrireIniInt("pilote", "soins_payes", g_soinsPayes);
		ecrireIniInt("pilote", "nb", static_cast<int>(g_pilote.blessures.size()));
		for (int i = 0; i < pilote::MAX_BLESSURES; ++i) {
			char k[16]; snprintf(k, sizeof(k), "b%d", i);
			if (i < static_cast<int>(g_pilote.blessures.size())) {
				const pilote::Blessure& x = g_pilote.blessures[static_cast<size_t>(i)];
				snprintf(b, sizeof(b), "%d,%d,%.0f,%d", x.type, x.gravite, x.restant, x.cote);
				ecrireIni("pilote", k, b);
			} else ecrireIni("pilote", k, nullptr);
		}
	}
	// Lit l'état dans « chemin » (section [pilote]) : notre .ini, ou celui de l'ancien mod de test
	bool lireEtatPilote(const char* chemin)
	{
		char b[64];
		GetPrivateProfileStringA("pilote", "fatigue", "", b, sizeof(b), chemin);
		if (!b[0]) return false;
		g_pilote.fixerFatigue(static_cast<float>(atof(b)));
		// 3.1 (pilote 0.3) : bras séparés, jambes, dos, hydratation, mode de guérison, historique
		// (absents des sauvegardes 3.0 : bras = fatigue du corps, eau pleine, mode Réaliste)
		g_pilote.fixerMode(static_cast<int>(GetPrivateProfileIntA("pilote", "mode_guerison", pilote::REALISTE, chemin)));
		{
			char g[32], d[32];
			GetPrivateProfileStringA("pilote", "bras_gauche", b, g, sizeof(g), chemin);
			GetPrivateProfileStringA("pilote", "bras_droit", b, d, sizeof(d), chemin);
			g_pilote.fixerBras(static_cast<float>(atof(g)), static_cast<float>(atof(d)));
			GetPrivateProfileStringA("pilote", "jambes", "0", g, sizeof(g), chemin);
			GetPrivateProfileStringA("pilote", "dos", "0", d, sizeof(d), chemin);
			g_pilote.fixerJambesDos(static_cast<float>(atof(g)), static_cast<float>(atof(d)));
			GetPrivateProfileStringA("pilote", "hydratation", "100", g, sizeof(g), chemin);
			g_pilote.fixerEau(static_cast<float>(atof(g)));
		}
		g_pilote.historique.clear();
		for (int i = 0; i < pilote::MAX_HISTORIQUE; ++i) {
			char k[16], h[64]; snprintf(k, sizeof(k), "h%d", i);
			GetPrivateProfileStringA("pilote", k, "", h, sizeof(h), chemin);
			if (!h[0]) GetPrivateProfileStringA("historique", k, "", h, sizeof(h), chemin);   // ini du mod de test
			pilote::Evenement e; int ag = 0;
			if (sscanf(h, "%lld,%d,%d,%f,%d", &e.date, &e.type, &e.gravite, &e.kmh, &ag) == 5 && e.type >= 0 && e.type < pilote::NB_TYPES &&
			    e.gravite >= 1 && e.gravite <= 3 && std::isfinite(e.kmh)) {
				e.kmh = std::clamp(e.kmh, 0.0f, 400.0f); e.aggravee = ag != 0;
				g_pilote.historique.push_back(e);
			}
		}
		g_pilote.blessures.clear();
		const int nb = std::clamp(static_cast<int>(GetPrivateProfileIntA("pilote", "nb", 0, chemin)), 0, pilote::MAX_BLESSURES);
		for (int i = 0; i < nb; ++i) {
			char k[16]; snprintf(k, sizeof(k), "b%d", i);
			GetPrivateProfileStringA("pilote", k, "", b, sizeof(b), chemin);
			pilote::Blessure x; double r = 0.0;
			if (sscanf(b, "%d,%d,%lf,%d", &x.type, &x.gravite, &r, &x.cote) == 4 && x.type >= 0 && x.type < pilote::NB_TYPES && x.gravite >= 1 && x.gravite <= 3) {
				x.restant = std::clamp(r, 0.0, pilote::DUREE_GUERISON[pilote::GRAVE]);
				x.cote = x.cote < 0 ? -1 : 1;
				g_pilote.blessures.push_back(x);
			}
		}
		GetPrivateProfileStringA("pilote", "horodatage", "0", b, sizeof(b), chemin);
		const long long avant = atoll(b), maintenant = static_cast<long long>(time(nullptr));
		if (avant > 0 && maintenant > avant) {   // temps passé jeu fermé : repos et guérison
			const double ecoule = static_cast<double>(std::min<long long>(maintenant - avant, 30LL * 24 * 3600));
			g_pilote.reposer(ecoule); g_pilote.tempsReel(ecoule);
		}
		return true;
	}
	void chargerPilote()
	{
		char chemin[MAX_PATH]; cheminIni(chemin, sizeof(chemin));
		g_niveauPilote = std::clamp(static_cast<int>(GetPrivateProfileIntA("pilote", "niveau", 2, chemin)), 0, 3);
		g_soinsPayes = std::max(0, static_cast<int>(GetPrivateProfileIntA("pilote", "soins_payes", 0, chemin)));
		bool lu = lireEtatPilote(chemin);
		if (!lu) {   // première fois : on reprend l'état du mod de test MXB Rider Fatigue s'il existe
			char ancien[MAX_PATH]; snprintf(ancien, sizeof(ancien), "%s\\mxb_rider_fatigue.ini", g_dossier);
			if (GetFileAttributesA(ancien) != INVALID_FILE_ATTRIBUTES && lireEtatPilote(ancien)) {
				journal("Pilote : état repris de MXB Rider Fatigue (%d blessure(s))", static_cast<int>(g_pilote.blessures.size()));
				sauverPilote();
			}
		}
		g_pilote.intensite = INTENSITE_PILOTE[g_niveauPilote];
		journal("Pilote : %s, fatigue %.0f %%, %d blessure(s)", g_niveauPilote ? "activé" : "coupé", g_pilote.fatigue(), static_cast<int>(g_pilote.blessures.size()));
	}

	// Temps réel (chaque image) : guérison, repos hors piste ou à l'arrêt, sauvegarde toutes les 30 s
	void avancerPilote(bool roule)
	{
		const ULONGLONG t = GetTickCount64();
		if (!g_tickPilote) { g_tickPilote = t; return; }
		// Draw n'est pas appelé dans les menus du jeu : un long écart = repos et guérison réels
		const double dt = std::min(30.0 * 24 * 3600, (t - g_tickPilote) / 1000.0);
		g_tickPilote = t;
		const size_t avant = g_pilote.blessures.size();
		g_pilote.grade = gradePilote();   // 3.1 : la condition physique suit la carrière
		g_pilote.tempsReel(dt);
		// On récupère à l'arrêt ; on ne boit que hors de la piste (stand, menus, jeu fermé)
		if (!roule || dt > 1.0) g_pilote.reposer(dt, !g_enPiste || dt > 1.0);
		if (g_pilote.blessures.size() < avant) afficherMessage(L("BLESSURE GUÉRIE", "INJURY HEALED"), POSITIF, 3000);
		if (t >= g_sauvegardePilote) { sauverPilote(); g_sauvegardePilote = t + 30000; }
	}

	// Chute : blessure possible selon la vitesse (m/s) juste avant
	void chutePilote(float vitesse)
	{
		if (!piloteActif()) return;
		const int i = g_pilote.chute(vitesse, g_hasardPilote);
		if (i >= 0) {
			const pilote::Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
			pilote::Evenement ev; ev.date = static_cast<long long>(time(nullptr)); ev.type = b.type; ev.gravite = b.gravite;
			ev.kmh = vitesse * 3.6f; ev.aggravee = g_pilote.derniereAggravee();
			g_pilote.noter(ev);   // 3.1 : historique des blessures
			char m[100]; snprintf(m, sizeof(m), L("BLESSURE : %s (%s)", "INJURY: %s (%s)"), nomBlessure(b.type), nomGravite(b.gravite));
			for (char* p = m; *p; ++p) {   // majuscules, accents CP1252 compris
				const unsigned char c = static_cast<unsigned char>(*p);
				*p = static_cast<char>(c >= 0xE0 && c <= 0xFE && c != 0xF7 ? c - 0x20 : toupper(c));
			}
			afficherMessage(m, b.gravite >= pilote::GRAVE ? NEGATIF : ATTENTION, 5000);
			journal("Pilote : chute à %.0f km/h, %s (%s)", vitesse * 3.6f, nomBlessure(b.type), nomGravite(b.gravite));
		}
		sauverPilote();
	}

	// En roulant : fatigue, grosses réceptions, bras tétanisés (chacun), hydratation
	// 3.1 (pilote 0.3) : bras droit = gaz et frein avant, bras gauche = embrayage ; frein arrière au pied
	bool g_deshydrate = false;
	void roulerPilote(float dt, float gaz, float freinAvant, float freinArriere, float braquage, float embrayage, float choc)
	{
		if (!piloteActif() || !(dt > 0.0f)) return;
		const pilote::Effets avant = g_pilote.effets();
		g_depuisChocPilote += dt;
		if (choc > pilote::SEUIL_RECEPTION && g_depuisChocPilote > 1.0f) { g_pilote.reception(choc); g_depuisChocPilote = 0.0f; }
		g_pilote.rouler(dt, gaz, freinAvant, freinArriere, braquage, embrayage);
		const pilote::Effets e = g_pilote.effets();
		for (int cote = 0; cote < 2; ++cote)
			if (e.bras[cote] && !avant.bras[cote]) {
				afficherMessage(e.bras[0] && e.bras[1] ? L("BRAS TÉTANISÉS", "ARM PUMP")
				                : cote == pilote::BRAS_GAUCHE ? L("BRAS GAUCHE TÉTANISÉ", "LEFT ARM PUMP") : L("BRAS DROIT TÉTANISÉ", "RIGHT ARM PUMP"), ATTENTION, 3500);
				journal("Pilote : bras %s tétanisé (bras %.0f %%, fatigue %.0f %%)", cote == pilote::BRAS_GAUCHE ? "gauche" : "droit", g_pilote.bras(cote), g_pilote.fatigue());
			}
		g_tetanise = e.brasTetanises;
		if (e.deshydrate && !g_deshydrate) {
			afficherMessage(L("DÉSHYDRATÉ : BOIS AU STAND", "DEHYDRATED: DRINK IN THE PITS"), ATTENTION, 4000);
			journal("Pilote : déshydraté (air %.0f °C)", g_pilote.tempAir());
		}
		g_deshydrate = e.deshydrate;
	}

	// Médecin : soigne la blessure la plus grave (crédits si l'économie est active)
	void soignerPilote()
	{
		const int i = blessureASoigner();
		if (i < 0) { afficherMessage(L("AUCUNE BLESSURE", "NO INJURY"), POSITIF, 2000); return; }
		const pilote::Blessure b = g_pilote.blessures[static_cast<size_t>(i)];
		const int prix = g_pilote.prixSoin(static_cast<size_t>(i));
		if (g_cfg.economie) {
			if (g_credits < prix) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); return; }
			g_credits -= prix;
			g_soinsPayes += prix;
			noterDepense(L("Médecin", "Doctor"), prix, false);
			sauverPortefeuille();
		}
		g_pilote.soigner(static_cast<size_t>(i));
		afficherMessage(b.gravite >= pilote::GRAVE ? L("BLESSURE SOIGNÉE (À SURVEILLER)", "INJURY TREATED (STILL HEALING)") : L("BLESSURE SOIGNÉE", "INJURY TREATED"), POSITIF, 2500);
		journal("Pilote : %s (%s) soignée%s", nomBlessure(b.type), nomGravite(b.gravite), g_cfg.economie ? " (payée)" : "");
		sauverPilote();
	}
	void chargerPortefeuille()
	{
		char chemin[MAX_PATH];
		cheminMotos(chemin, sizeof(chemin));
		g_credits = std::max(0, static_cast<int>(GetPrivateProfileIntA("portefeuille", "credits", CREDITS_DEPART, chemin)));
		terminerVersementA4(chemin, &g_credits);
		g_commandes = static_cast<int>(GetPrivateProfileIntA("portefeuille", "commandes", 0, chemin)) & P_TOUT;
		g_entretienChainePrevu = GetPrivateProfileIntA("portefeuille", "entretien_chaine", 0, chemin) != 0;   // 3.1
		g_renfortsCommandes = static_cast<int>(GetPrivateProfileIntA("portefeuille", "commandes_renforcees", 0, chemin)) & g_commandes;
		g_occasionsCommandes = static_cast<int>(GetPrivateProfileIntA("portefeuille", "commandes_occasion", 0, chemin)) & g_commandes & ~g_renfortsCommandes;
		g_competitionsCommandes = static_cast<int>(GetPrivateProfileIntA("portefeuille", "commandes_competition", 0, chemin)) & g_commandes & ~g_renfortsCommandes & ~g_occasionsCommandes;   // 3.1
		g_mecano = std::clamp(static_cast<int>(GetPrivateProfileIntA("portefeuille", "mecano", 0, chemin)), 0, NB_NIVEAUX_MECANO - 1);   // 3.1
		g_mecanoSaison = static_cast<int>(GetPrivateProfileIntA("portefeuille", "mecano_saison", 0, chemin));
		{   // 3.1 : contrat de sponsor
			const int t = static_cast<int>(GetPrivateProfileIntA("sponsor", "type", -1, chemin));
			g_sponsor.c.type = (t >= 0 && t < sponsors::NB_TYPES) ? t : -1;
			char b[32]; GetPrivateProfileStringA("sponsor", "progres", "0", b, sizeof(b), chemin);
			const float pr = static_cast<float>(atof(b));
			g_sponsor.c.progres = g_sponsor.c.actif() && std::isfinite(pr) ? std::max(0.0f, pr) : 0.0f;
		}
		g_saison.numero = std::max(1, static_cast<int>(GetPrivateProfileIntA("saison", "numero", 1, chemin)));
		g_saison.depenses = std::max(0, static_cast<int>(GetPrivateProfileIntA("saison", "depenses", 0, chemin)));
		g_saison.gains = std::max(0, static_cast<int>(GetPrivateProfileIntA("saison", "gains", 0, chemin)));
		g_saison.budget = std::max(0, static_cast<int>(GetPrivateProfileIntA("saison", "budget", 0, chemin)));
		g_saison.manches = std::clamp(static_cast<int>(GetPrivateProfileIntA("saison", "manches", 0, chemin)), 0, 40);   // 3.0 RC6
		g_saison.courues = std::clamp(static_cast<int>(GetPrivateProfileIntA("saison", "manches_courues", 0, chemin)), 0, 40);
		g_saison.points = std::clamp(static_cast<int>(GetPrivateProfileIntA("saison", "points", 0, chemin)), 0, 1000);
		g_saison.victoires = std::clamp(static_cast<int>(GetPrivateProfileIntA("saison", "victoires", 0, chemin)), 0, 40);
		g_saison.podiums = std::clamp(static_cast<int>(GetPrivateProfileIntA("saison", "podiums", 0, chemin)), 0, 40);
		g_saison.carburant = std::max(0, static_cast<int>(GetPrivateProfileIntA("saison", "carburant", 0, chemin)));   // Bêta 3.4
		{	// 3.1 : championnat virtuel
			const int m = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "manches", 0, chemin)), 0, 40);
			g_champ.demarrer(m, static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "pilotes", 12, chemin)),
			                 static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "niveau", 1, chemin)),
			                 static_cast<uint32_t>(GetPrivateProfileIntA("championnat_virtuel", "graine", 1, chemin)));
			g_champ.courue = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "courue", 0, chemin)), 0, m);
			g_champ.victoires = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "victoires", 0, chemin)), 0, 40);
			g_champ.podiums = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "podiums", 0, chemin)), 0, 40);
			char pts[256]; GetPrivateProfileStringA("championnat_virtuel", "points", "", pts, sizeof(pts), chemin);
			const char* q = pts;
			for (int k = 0; k <= g_champ.nb && *q; ++k) {
				g_champ.points[k] = std::clamp(atoi(q), 0, 2000);
				q = strchr(q, ',');
				if (!q) break;
				++q;
			}
			GetPrivateProfileStringA("championnat_virtuel", "places", "", pts, sizeof(pts), chemin);
			q = pts;
			for (int k = 0; k < 40 && *q; ++k) {
				g_champ.placeManche[k] = std::clamp(atoi(q), 0, 40);
				q = strchr(q, ',');
				if (!q) break;
				++q;
			}
			{   // 3.2 : blessures, forme et abandons (absents des anciennes sauvegardes : 0)
				const char* const cl[3] = {"blessures", "forme", "abandons"};
				for (int c = 0; c < 3; ++c) {
					GetPrivateProfileStringA("championnat_virtuel", cl[c], "", pts, sizeof(pts), chemin);
					q = pts;
					for (int k = 0; k < g_champ.nb && *q; ++k) {
						const int v = atoi(q);
						if (c == 0) g_champ.blessure[k] = std::clamp(v, 0, 3);
						else if (c == 1) g_champ.forme[k] = std::clamp(v, -100, 100) / 100.0f;
						else g_champ.abandons[k] = std::clamp(v, 0, 40);
						q = strchr(q, ',');
						if (!q) break;
						++q;
					}
				}
			}
			g_cal.pistes = CALENDRIER && GetPrivateProfileIntA("championnat_virtuel", "calendrier", 0, chemin) != 0;
			g_budgetChoix = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "budget", 2, chemin)), 0, NB_BUDGETS - 1);
			g_budgetVerse = GetPrivateProfileIntA("championnat_virtuel", "budget_verse", 0, chemin) != 0;
			g_holeshots = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "holeshots", 0, chemin)), 0, 100000);   // 3.1
			g_holeshotsChamp = std::clamp(static_cast<int>(GetPrivateProfileIntA("championnat_virtuel", "holeshots_champ", 0, chemin)), 0, 40);
			g_equipe.etoiles = std::clamp(static_cast<int>(GetPrivateProfileIntA("equipe", "etoiles", 0, chemin)), 0, equipes::MAX_ETOILES);
			g_equipe.c.equipe = std::clamp(static_cast<int>(GetPrivateProfileIntA("equipe", "contrat", -1, chemin)), -1, equipes::NB_EQUIPES - 1);
			g_palm = palmares::Palmares{};
			g_palm.total = std::max(0, static_cast<int>(GetPrivateProfileIntA("palmares", "total", 0, chemin)));
			const int np = std::clamp(static_cast<int>(GetPrivateProfileIntA("palmares", "nombre", 0, chemin)), 0, palmares::MAX);
			for (int k = 0; k < np; ++k) {
				char cle[16], val[96]; snprintf(cle, sizeof(cle), "s%d", k + 1);
				GetPrivateProfileStringA("palmares", cle, "", val, sizeof(val), chemin);
				if (palmares::lire(val, g_palm.s[g_palm.n])) ++g_palm.n;
			}
			g_palm.total = std::max(g_palm.total, g_palm.n);
			for (int k = 0; k < calendrier::MAX_MANCHES; ++k) {
				char cle[16]; snprintf(cle, sizeof(cle), "piste%d", k + 1);
				GetPrivateProfileStringA("championnat_virtuel", cle, "", g_cal.piste[k], calendrier::TAILLE, chemin);
			}
		}
		g_stockCarburant = std::clamp(static_cast<float>(lireDouble("carburant", "stock_litres", 0.0, chemin)), 0.0f, 10000.0f);
		g_stockHuile2T = std::clamp(static_cast<float>(lireDouble("carburant", "stock_huile_2t", 0.0, chemin)), 0.0f, 1000.0f);
		g_detteCarburant = std::clamp(static_cast<int>(GetPrivateProfileIntA("carburant", "dette", 0, chemin)), 0, 1000000);
		chargerHistorique(chemin);
		chargerHistoCarb(chemin);   // Bêta 3.4
	}
	void gagnerCredits(int n)
	{
		if (n <= 0 || !g_cfg.economie || !g_cfg.actif) return;
		g_credits = std::min(g_credits + n, 9999999);
		g_bilan.creditsGagnes += n;
		g_saison.gains += n;   // Bêta 3.2
		if (g_detteCarburant > 0) {   // Bêta 3.4 : les gains remboursent d'abord le carburant non payé
			const int p = std::min(g_detteCarburant, g_credits);
			g_detteCarburant -= p; g_credits -= p;
		}
	}

	double mesureA4(int i)
	{
		if (i < NB_PALIERS) return g_kmA4;
		if (i == NB_PALIERS) return g_heuresA4;
		if (i == NB_PALIERS + 1) return g_preventifsA4;
		return g_recordPropreA4;
	}

	void attribuerRecompensesA4()
	{
		ini_groupe::Direct direct;   // 3.1 : chaque écriture du versement doit être confirmée
		if (!g_cfg.actif || !g_motoConnue || !g_dossier[0]) return;
		for (int i = 0; i < NB_OBJECTIFS; ++i) {
			if (g_versementsA4[i] >= 0 || mesureA4(i) < g_ciblesA4[i]) continue;
			char chemin[MAX_PATH], section[220], transaction[300];
			cheminMotos(chemin, sizeof(chemin)); sectionCarriereA4(section);
			if (!terminerVersementA4(chemin)) return;
			char cle[32];
			cleObjectifA4(cle, "versement", i);
			g_versementsA4[i] = int(GetPrivateProfileIntA(section, cle, -1, chemin));
			if (g_versementsA4[i] >= 0) {
				g_datesVersements[i] = lireDateVersement(section, i, chemin);
				continue;
			}
			const int gain = g_gainsA4[i];
			if (g_credits > 9999999 - gain) continue;
			const int date = dateVersement();
			snprintf(transaction, sizeof(transaction), "%s %d %d %d %d", section, i, gain, g_credits + gain, date);
			if (!WritePrivateProfileStringA("portefeuille", "a4_transaction", transaction, chemin)) return;
			g_credits += gain;
			g_versementsA4[i] = gain;
			g_datesVersements[i] = date;
			g_bilan.creditsGagnes += gain;
			if (GetTickCount64() >= g_finNotificationA4) g_gainNotificationA4 = 0;
			g_gainNotificationA4 += gain;
			g_finNotificationA4 = GetTickCount64() + 1000ULL * g_notificationA4;
			journal("Carrière : objectif %d, +%d crédits", i + 1, gain);
			if (!terminerVersementA4(chemin)) return;
		}
	}

	void sauverDispositionHud()
	{
		if (g_dossier[0]) { ecrireIniFloat("interface", "unique_x", g_cfg.uniqueX); ecrireIniFloat("interface", "unique_y", g_cfg.uniqueY); }   // Bêta 3.5
		if (!g_motoConnue || !g_dossier[0]) return;
		char chemin[MAX_PATH], section[100], v[32];
		cheminMotos(chemin, sizeof(chemin)); sectionMoto(section, sizeof(section));
		auto ecrire = [&](const char* cle, float x) { snprintf(v, sizeof(v), "%.3f", x); WritePrivateProfileStringA(section, cle, v, chemin); };
		ecrire("hud_engine_x", g_cfg.widgetX); ecrire("hud_engine_y", g_cfg.widgetY);
		ecrire("hud_ride_x", g_cfg.rideX); ecrire("hud_ride_y", g_cfg.rideY);
		ecrire("hud_alert_x", g_cfg.alertX); ecrire("hud_alert_y", g_cfg.alertY);
		ecrire("hud_engine_visible", float(g_cfg.engineVisible)); ecrire("hud_engine_size", float(g_cfg.taille)); ecrire("hud_engine_opacity", float(g_cfg.opacite));
		ecrire("hud_ride_rapport", float(g_cfg.rideRapport));
		ecrire("hud_ride_visible", float(g_cfg.rideVisible)); ecrire("hud_ride_size", float(g_cfg.rideSize)); ecrire("hud_ride_opacity", float(g_cfg.rideOpacity));
		ecrire("hud_alert_visible", float(g_cfg.alertVisible)); ecrire("hud_alert_size", float(g_cfg.alertSize)); ecrire("hud_alert_opacity", float(g_cfg.alertOpacity));
	}

	void sauverMoto()
	{
		Chrono chrono("sauvegarde moto");   // 3.1
		ini_groupe::Lot lot;   // 3.1 : une écriture par section au lieu d'une par valeur
		sauverPortefeuille();
		if (!g_motoConnue || !g_dossier[0]) return;
		char chemin[MAX_PATH], s[100], v[32];
		cheminMotos(chemin, sizeof(chemin));
		sectionMoto(s, sizeof(s));
		auto ecrire = [&](const char* cle, float x) { snprintf(v, sizeof(v), "%.3f", x); WritePrivateProfileStringA(s, cle, v, chemin); };
		ecrire("heures", g_heuresTotal);
		ecrire("heures_revision", g_heuresRevision);
		auto ecrireDouble = [&](const char* cle, double x) { snprintf(v, sizeof(v), "%.6f", x); WritePrivateProfileStringA(s, cle, v, chemin); };
		char carriere[220];
		sectionCarriereA4(carriere);
		auto ecrireA4 = [&](const char* cle, double valeur) {
			snprintf(v, sizeof(v), "%.8f", valeur);
			WritePrivateProfileStringA(carriere, cle, v, chemin);
		};
		ecrireA4("km", g_kmA4);
		ecrireA4("heures", g_heuresA4);
		ecrireA4("record_propre", g_recordPropreA4);
		ecrireEntierA4(carriere, "preventifs", g_preventifsA4, chemin);
		ecrireDouble("a3_km", g_distanceVie); ecrireDouble("a3_surchauffe_min", g_surchauffeVie);
		ecrire("a3_entretiens", float(g_entretiensVie)); ecrire("a3_revisions", float(g_revisionsVie));
		ecrire("a3_dernier_entretien_h", g_dernierEntretien);
		ecrire("s33_chutes", float(g_chutesVie)); ecrire("s33_crevaisons", float(g_crevaisonsVie));   // Bêta 3.3
		ecrire("s33_casses_moteur", float(g_cassesMoteurVie)); ecrire("s33_depenses", float(g_depensesVie));
		for (int i=0; i<NB_HISTORIQUE_A3; ++i) {
			char cle[40]; snprintf(cle,sizeof(cle),"a3_hist_%d_pieces",i); ecrire(cle,float(g_historiqueA3[i].pieces));
			snprintf(cle,sizeof(cle),"a3_hist_%d_heures",i); ecrire(cle,g_historiqueA3[i].heures);
		}
		const bool garder = g_cfg.usureConservee != 0;
		ecrire("moteur", garder ? g_modele.usureMoteur() : 0.0f);
		ecrire("freins", garder ? g_freins.usure() : 0.0f);
		ecrire("disques", garder ? g_freins.disque() : 0.0f);   // 3.1
		ecrire("embrayage", garder ? g_embrayage.usure() : 0.0f);
		ecrire("pression_av", g_pression[0]); ecrire("pression_ar", g_pression[1]);   // 3.1 (réglage : gardé même sans « usure conservée »)
		for (int k = 0; k < rodage::NB; ++k) {   // 3.1 : rodage « restant|note|multiplicateur »
			snprintf(v, sizeof(v), "%.1f|%.3f|%.2f", g_rodage.e[k].restant, g_rodage.e[k].note, g_rodage.e[k].mult);
			WritePrivateProfileStringA(s, k == rodage::MOTEUR ? "rodage_moteur" : "rodage_embrayage", v, chemin);
		}
		ecrire("pneu_av", garder && g_modele.pneuAvantCreve() ? 1.0f : 0.0f);
		ecrire("pneu_ar", garder && g_modele.pneuArriereCreve() ? 1.0f : 0.0f);
		ecrire("usure_pneu_av", garder ? g_pneus[0].usure() : 0.0f);
		ecrire("usure_pneu_ar", garder ? g_pneus[1].usure() : 0.0f);
		ecrire("chaine", garder ? g_chaine.usure() : 0.0f);
		ecrire("chaine_graisse", garder ? g_chaine.graissage() : 100.0f);   // 3.1
		ecrire("chaine_jeu", garder ? g_chaine.jeu() : 0.0f);
		ecrire("radiateur", garder ? g_chocs.fuite(0) : 0.0f);   // gauche (nom gardé)
		ecrire("radiateur_d", garder ? g_chocs.fuite(1) : 0.0f);
		ecrire("guidon", garder ? g_chocs.guidon() : 0.0f);
		ecrire("filtre", garder ? g_filtre.encrassement() : 0.0f);   // Bêta 3.1
		ecrire("joints", garder ? g_joints.usure() : 0.0f);
		// Bêta 3.2 : roues, liquide, échappement, pièces renforcées
		ecrire("jante_av", garder ? g_roues.voile(0) : 0.0f); ecrire("rayons_av", garder ? g_roues.rayons(0) : 0.0f);
		ecrire("jante_ar", garder ? g_roues.voile(1) : 0.0f); ecrire("rayons_ar", garder ? g_roues.rayons(1) : 0.0f);
		ecrire("roulement_av", garder ? g_roues.roulement(0) : 0.0f); ecrire("roulement_ar", garder ? g_roues.roulement(1) : 0.0f);
		ecrire("liquide", garder ? g_refroid.niveau() : 100.0f);
		ecrire("echappement", garder ? g_pot.cabosse() : 0.0f);
		snprintf(v, sizeof(v), "%d", g_renforts); WritePrivateProfileStringA(s, "renforts", v, chemin);
		snprintf(v, sizeof(v), "%d", g_occasions); WritePrivateProfileStringA(s, "occasions", v, chemin);   // 3.0 RC6
		snprintf(v, sizeof(v), "%d", g_competitions); WritePrivateProfileStringA(s, "competitions", v, chemin);   // 3.1
		ecrire("carb_niveau", g_carb.dernier()); ecrire("carb_conso", g_carb.consoAMemoriser());   // Bêta 3.4
		ecrire("carb_litres_vie", g_litresVie); ecrire("huile4t_heures", g_huile4T.heures());
		sauverDispositionHud();
	}

	// Nouvelle moto : on repart de son état sauvegardé (ou d'une moto neuve)
	void chargerMoto()
	{
		g_modele.reparer(); g_freins.reparer(); g_embrayage.reparer();
		g_rodage = rodage::Rodage{}; g_rodageAnnonce[0] = g_rodageAnnonce[1] = true;   // 3.1
		g_pression[0] = pression::conseil(g_terrain, 0); g_pression[1] = pression::conseil(g_terrain, 1);   // 3.1
		g_pneus[0].reparer(); g_pneus[1].reparer(); g_chaine.reparer();
		g_chocs.reparerRadiateurs(); g_chocs.reparerGuidon(); g_chocs.nouvellesLunettes();
		g_filtre.nettoyer(); g_joints.reparer();
		g_roues.reparerJante(0); g_roues.reparerJante(1); g_roues.reparerRoulements(); g_refroid.restaurer(100.0f); g_pot.reparer(); g_amort.refroidir();
		g_revisionSignalee = false; g_bip90 = g_bip95 = false;
		char chemin[MAX_PATH], s[100];
		cheminMotos(chemin, sizeof(chemin));
		sectionMoto(s, sizeof(s));
		// Disposition HUD propre à chaque moto (repli sur les valeurs globales pour les anciennes sauvegardes).
		char global[MAX_PATH]; cheminIni(global, sizeof(global));
		g_cfg.widgetX = std::clamp(lireFloat(s, "hud_engine_x", lireFloat("widget", "x", 0.80f, global), chemin), 0.0f, 0.95f);
		g_cfg.widgetY = std::clamp(lireFloat(s, "hud_engine_y", lireFloat("widget", "y", 0.60f, global), chemin), 0.0f, 0.95f);
		auto lireHud = [&](const char* cle, const char* sec, const char* defCle, int def, int max) {
			const float base = float(int(GetPrivateProfileIntA(sec, defCle, def, global)));
			return int(std::clamp(lireFloat(s, cle, base, chemin), 0.0f, float(max)));
		};
		const int opaciteGlobale = std::clamp(int(GetPrivateProfileIntA("widget", "opacite", 8, global)), 0, 10);
		g_cfg.engineVisible = lireHud("hud_engine_visible", "interface", "engine_visible", 1, 1);
		g_cfg.taille = lireHud("hud_engine_size", "widget", "taille", 2, 4);
		g_cfg.opacite = lireHud("hud_engine_opacity", "widget", "opacite", 8, 10);
		g_cfg.rideVisible = lireHud("hud_ride_visible", "interface", "ride_visible", 1, 1);
		g_cfg.rideRapport = lireHud("hud_ride_rapport", "interface", "ride_rapport", 1, 1);
		g_cfg.rideSize = lireHud("hud_ride_size", "interface", "ride_size", 2, 4);
		g_cfg.rideOpacity = lireHud("hud_ride_opacity", "interface", "ride_opacity", opaciteGlobale, 10);
		g_cfg.alertVisible = lireHud("hud_alert_visible", "interface", "alert_visible", 1, 1);
		g_cfg.alertSize = lireHud("hud_alert_size", "interface", "alert_size", 2, 4);
		g_cfg.alertOpacity = lireHud("hud_alert_opacity", "interface", "alert_opacity", opaciteGlobale, 10);
		g_cfg.rideX = std::clamp(lireFloat(s, "hud_ride_x", 0.02f, chemin), 0.0f, 1.0f);
		g_cfg.rideY = std::clamp(lireFloat(s, "hud_ride_y", 0.04f, chemin), 0.0f, 1.0f);
		g_cfg.alertX = std::clamp(lireFloat(s, "hud_alert_x", 0.02f, chemin), 0.0f, 1.0f);
		g_cfg.alertY = std::clamp(lireFloat(s, "hud_alert_y", 0.20f, chemin), 0.0f, 1.0f);
		g_heuresTotal = std::max(0.0f, lireFloat(s, "heures", 0.0f, chemin));
		g_heuresRevision = std::max(0.0f, lireFloat(s, "heures_revision", 0.0f, chemin));
		g_distanceVie = std::clamp(lireDouble(s, "a3_km", 0.0, chemin), 0.0, 1e8);
		char carriere[220];
		sectionCarriereA4(carriere);
		terminerVersementA4(chemin);
		// Une ancienne section par nom ne peut être attribuée qu'au premier identifiant rencontré.
		char migration[220];
		GetPrivateProfileStringA(s, "a4_migration", "", migration, sizeof(migration), chemin);
		if (!migration[0]) {
			WritePrivateProfileStringA(s, "a4_migration", carriere, chemin);
			snprintf(migration, sizeof(migration), "%s", carriere);
		}
		const double kmHerites = strcmp(migration, carriere) == 0 ? g_distanceVie : 0.0;
		g_kmA4 = std::clamp(lireDouble(carriere, "km", kmHerites, chemin), 0.0, 1e8);
		g_heuresA4 = std::clamp(lireDouble(carriere, "heures", 0.0, chemin), 0.0, 1e8);
		g_recordPropreA4 = std::clamp(lireDouble(carriere, "record_propre", 0.0, chemin), 0.0, 1e8);
		g_minutesPropresA4 = 0.0;
		g_tempsCarriere = -1.0f;
		g_finNotificationA4 = 0;
		g_preventifsA4 = std::clamp(int(GetPrivateProfileIntA(carriere, "preventifs", 0, chemin)), 0, 1000000);
		for (int i = 0; i < NB_OBJECTIFS; ++i) {
			char cle[32];
			cleObjectifA4(cle, "versement", i);
			g_versementsA4[i] = std::clamp(int(GetPrivateProfileIntA(carriere, cle, -1, chemin)), -1, 100000);
			g_datesVersements[i] = g_versementsA4[i] >= 0 ? lireDateVersement(carriere, i, chemin) : 0;
		}
		g_surchauffeVie = std::clamp(lireDouble(s, "a3_surchauffe_min", 0.0, chemin), 0.0, 1e8);
		g_entretiensVie = int(std::clamp(lireFloat(s, "a3_entretiens", 0.0f, chemin), 0.0f, 1000000.0f));
		// Bêta 3.3 (absentes des anciennes sauvegardes : 0)
		g_chutesVie = int(std::clamp(lireFloat(s, "s33_chutes", 0.0f, chemin), 0.0f, 1000000.0f));
		g_crevaisonsVie = int(std::clamp(lireFloat(s, "s33_crevaisons", 0.0f, chemin), 0.0f, 1000000.0f));
		g_cassesMoteurVie = int(std::clamp(lireFloat(s, "s33_casses_moteur", 0.0f, chemin), 0.0f, 1000000.0f));
		g_depensesVie = int(std::clamp(lireFloat(s, "s33_depenses", 0.0f, chemin), 0.0f, 1e9f));
		g_revisionsVie = int(std::clamp(lireFloat(s, "a3_revisions", 0.0f, chemin), 0.0f, 1000000.0f));
		g_dernierEntretien = std::clamp(lireFloat(s, "a3_dernier_entretien_h", -1.0f, chemin), -1.0f, g_heuresTotal);
		for (int i=0; i<NB_HISTORIQUE_A3; ++i) {
			char cle[40]; snprintf(cle,sizeof(cle),"a3_hist_%d_pieces",i);
			g_historiqueA3[i].pieces=int(std::clamp(lireFloat(s,cle,0.0f,chemin),0.0f,float(P_TOUT)));
			snprintf(cle,sizeof(cle),"a3_hist_%d_heures",i);
			g_historiqueA3[i].heures=std::clamp(lireFloat(s,cle,0.0f,chemin),0.0f,g_heuresTotal);
		}
		if (g_cfg.usureConservee) {
			g_modele.restaurer(lireFloat(s, "moteur", 0.0f, chemin), lireFloat(s, "pneu_av", 0.0f, chemin) > 0.5f,
			                   lireFloat(s, "pneu_ar", 0.0f, chemin) > 0.5f);
			g_freins.user(lireFloat(s, "freins", 0.0f, chemin));
			g_freins.userDisque(lireFloat(s, "disques", 0.0f, chemin));   // 3.1 : absent des anciennes sauvegardes = neuf
			g_embrayage.user(lireFloat(s, "embrayage", 0.0f, chemin));
			for (int r = 0; r < 2; ++r)   // 3.1 : pression ; absente = conseil du terrain
				g_pression[r] = pression::arrondir(lireFloat(s, r ? "pression_ar" : "pression_av", pression::conseil(g_terrain, r), chemin));
			for (int k = 0; k < rodage::NB; ++k) {   // 3.1
				char b[64]; float rr = 0.0f, nn = 1.0f, mm = 1.0f;
				GetPrivateProfileStringA(s, k == rodage::MOTEUR ? "rodage_moteur" : "rodage_embrayage", "", b, sizeof(b), chemin);
				if (sscanf(b, "%f|%f|%f", &rr, &nn, &mm) == 3) {
					g_rodage.restaurer(static_cast<rodage::Piece>(k), rr, nn, mm);
					g_rodageAnnonce[k] = !g_rodage.e[k].actif();
				}
			}
			g_pneus[0].user(lireFloat(s, "usure_pneu_av", 0.0f, chemin));
			g_pneus[1].user(lireFloat(s, "usure_pneu_ar", 0.0f, chemin));
			if (g_cfg.niveauChaine != CHAINE_DESACTIVEE) {
				g_chaine.user(lireFloat(s, "chaine", 0.0f, chemin));
				g_chaine.restaurerEntretien(lireFloat(s, "chaine_graisse", 100.0f, chemin), lireFloat(s, "chaine_jeu", 0.0f, chemin));   // 3.1
			}
			g_chocs.restaurer(lireFloat(s, "radiateur", 0.0f, chemin), lireFloat(s, "radiateur_d", 0.0f, chemin), lireFloat(s, "guidon", 0.0f, chemin));
			if (g_cfg.niveauEntretien != 4) {
				g_filtre.restaurer(lireFloat(s, "filtre", 0.0f, chemin));
				g_joints.restaurer(lireFloat(s, "joints", 0.0f, chemin));
			}
			if (g_cfg.niveauRoues != 4) {
				for (int r = 0; r < 2; ++r)
					g_roues.restaurer(r, lireFloat(s, r ? "jante_ar" : "jante_av", 0.0f, chemin), lireFloat(s, r ? "rayons_ar" : "rayons_av", 0.0f, chemin),
					                  lireFloat(s, r ? "roulement_ar" : "roulement_av", 0.0f, chemin));
			}
			g_refroid.restaurer(lireFloat(s, "liquide", 100.0f, chemin));
			g_pot.restaurer(lireFloat(s, "echappement", 0.0f, chemin));
		}
		g_renforts = static_cast<int>(GetPrivateProfileIntA(s, "renforts", 0, chemin)) & P_TOUT;   // Bêta 3.2
		g_occasions = static_cast<int>(GetPrivateProfileIntA(s, "occasions", 0, chemin)) & P_TOUT & ~g_renforts;   // 3.0 RC6
		g_competitions = static_cast<int>(GetPrivateProfileIntA(s, "competitions", 0, chemin)) & P_TOUT & ~g_renforts & ~g_occasions;   // 3.1
		g_prevoirSignale = false;   // Bêta 3.3
		g_carb.restaurer(lireFloat(s, "carb_niveau", -1.0f, chemin), lireFloat(s, "carb_conso", 0.0f, chemin));   // Bêta 3.4
		g_litresVie = std::clamp(lireFloat(s, "carb_litres_vie", 0.0f, chemin), 0.0f, 1e7f);
		g_huile4T.restaurer(lireFloat(s, "huile4t_heures", 0.0f, chemin));
		g_alerteCarb = 0;
		appliquerRenforts();
		appliquerUsurePneus();
		g_motoConnue = true;
		appliquerProfil();
		journal("Moto %s : %s, %.1f h de roulage (%.1f h depuis la révision), usure moteur %.1f %%",
		        s, typeMoteurEffectif() == MOTEUR_2T ? "2 temps" : "4 temps", g_heuresTotal, g_heuresRevision, g_modele.usureMoteur());
	}

	// Touche rapide (Ctrl+F12) et/ou stand ; le mode course n'autorise que le stand (pas de touches de test)
	bool reparationManuelleAutorisee() { return !g_cfg.modeCourse && g_cfg.modeReparation != REPARATION_STAND; }
	bool standRepare() { return g_cfg.modeCourse || g_cfg.modeReparation != REPARATION_TOUCHE; }
	bool toucheRapide() { return reparationManuelleAutorisee() && g_cfg.toucheReparation.vk != 0; }

	// Pose les pièces demandées (P_TOUT : toute la moto)
	enum class FenetreEntretien { Indisponible, TropTot, Eligible, Depassee };

	FenetreEntretien fenetreEntretien(float intervalle)
	{
		if (!g_cfg.actif || !g_motoConnue || g_modele.moteurCasse()) return FenetreEntretien::Indisponible;
		if (g_heuresRevision < 0.5f * intervalle) return FenetreEntretien::TropTot;
		if (g_heuresRevision > intervalle) return FenetreEntretien::Depassee;
		return FenetreEntretien::Eligible;
	}

	// 3.1 : un tick de rodage : annonce, rappels si on force, note à la fin
	void suivreRodage(rodage::Piece p, float valeur, bool roule, float dt)
	{
		static double prochainRappel[rodage::NB] = {0.0, 0.0};
		const bool moteur = p == rodage::MOTEUR;
		const int tours = g_event.m_iLimiter > 0 ? static_cast<int>(g_event.m_iLimiter * rodage::SEUIL_REGIME / 100.0f + 0.5f) * 100 : 0;
		if (roule && !g_rodageAnnonce[p]) {
			g_rodageAnnonce[p] = true;
			char m[100];
			if (moteur && tours > 0) snprintf(m, sizeof(m), L("RODAGE MOTEUR : 5 MIN SOUS %d TR/MIN", "ENGINE BREAK-IN: 5 MIN BELOW %d RPM"), tours);
			else if (moteur) snprintf(m, sizeof(m), "%s", L("RODAGE MOTEUR : 5 MIN EN DOUCEUR", "ENGINE BREAK-IN: 5 MIN GENTLY"));
			else snprintf(m, sizeof(m), "%s", L("RODAGE EMBRAYAGE : 2 MIN SANS PATINER", "CLUTCH BREAK-IN: 2 MIN, NO SLIPPING"));
			afficherMessage(m, ACCENT, 5000);
			journal("Rodage %s commencé", moteur ? "moteur" : "embrayage");
		}
		if (roule && rodage::Rodage::exces(p, valeur) > 0.3f && g_tempsJeu >= prochainRappel[p]) {
			prochainRappel[p] = g_tempsJeu + 8.0;
			afficherMessage(moteur ? L("RODAGE : MOINS DE RÉGIME", "BREAK-IN: LOWER THE REVS") : L("RODAGE : NE FAIS PAS PATINER", "BREAK-IN: DON'T SLIP THE CLUTCH"), ATTENTION, 2000);
		}
		const rodage::Fin fin = g_rodage.avancer(p, valeur, roule, dt);
		if (fin == rodage::AUCUNE) return;
		const char* nom = moteur ? L("MOTEUR", "ENGINE") : L("EMBRAYAGE", "CLUTCH");
		char m[100];
		if (fin == rodage::BIEN) snprintf(m, sizeof(m), L("RODAGE %s RÉUSSI : USURE -15 %%", "%s BREAK-IN DONE: WEAR -15 %%"), nom);
		else if (fin == rodage::CORRECT) snprintf(m, sizeof(m), L("RODAGE %s TERMINÉ", "%s BREAK-IN DONE"), nom);
		else snprintf(m, sizeof(m), L("RODAGE %s RATÉ : USURE +10 %%", "%s BREAK-IN FAILED: WEAR +10 %%"), nom);
		afficherMessage(m, fin == rodage::MAL ? NEGATIF : fin == rodage::BIEN ? POSITIF : SECONDAIRE, 4000);
		journal("Rodage %s terminé : note %.2f, usure x%.2f", moteur ? "moteur" : "embrayage", g_rodage.e[p].note, g_rodage.e[p].mult);
		appliquerRenforts();
	}

	void installerPieces(int pieces, const char* origine)
	{
		// 3.1 : moteur / piston ou embrayage neufs = rodage (réparation complète : seulement s'ils étaient usés)
		const bool rodageMoteur = (pieces & (P_PISTON | P_MOTEUR)) && (pieces != P_TOUT || g_modele.usureMoteur() >= 10.0f);
		const bool rodageEmbrayage = (pieces & P_EMBRAYAGE) && g_cfg.niveauEmbrayage != EMBRAYAGE_DESACTIVE && (pieces != P_TOUT || g_embrayage.usure() >= 10.0f);
		if (rodageMoteur) { g_rodage.commencer(rodage::MOTEUR); g_rodageAnnonce[rodage::MOTEUR] = false; }
		if (rodageEmbrayage) { g_rodage.commencer(rodage::EMBRAYAGE); g_rodageAnnonce[rodage::EMBRAYAGE] = false; }
		if (pieces & P_PNEU_AV) { g_modele.reparerPneu(0); g_pneus[0].reparer(); }
		if (pieces & P_PNEU_AR) { g_modele.reparerPneu(1); g_pneus[1].reparer(); }
		if (pieces & P_CHAINE) g_chaine.reparer();
		appliquerUsurePneus();
		if ((pieces & (P_FREINS | P_DISQUES)) == (P_FREINS | P_DISQUES)) g_freins.reparer();   // 3.1 : plaquettes et disques séparés
		else if (pieces & P_FREINS) g_freins.reparerPlaquettes();
		else if (pieces & P_DISQUES) g_freins.reparerDisque();
		if (pieces & P_EMBRAYAGE) g_embrayage.reparer();
		if (pieces & P_RADIATEUR) g_chocs.reparerRadiateur(0);
		if (pieces & P_RADIATEUR_D) g_chocs.reparerRadiateur(1);
		if (pieces & P_GUIDON) g_chocs.reparerGuidon();
		if (pieces & P_FILTRE) g_filtre.nettoyer();
		if (pieces & P_JOINTS) g_joints.reparer();
		// Bêta 3.2 : roues, échappement, liquide (un radiateur neuf est rempli)
		if (pieces & P_JANTE_AV) g_roues.reparerJante(0);
		if (pieces & P_JANTE_AR) g_roues.reparerJante(1);
		if (pieces & P_ROULEMENTS) g_roues.reparerRoulements();
		if (pieces & P_ECHAPPEMENT) g_pot.reparer();
		if (pieces & (P_LIQUIDE | P_RADIATEUR | P_RADIATEUR_D)) g_refroid.appoint();
		{	// Pièces renforcées : posées renforcées si achetées ainsi (ou réglage de l'atelier sans économie).
			// Une pièce standard posée seule remplace la renforcée ; une réparation complète ne déclasse rien.
			// 3.1 : sans l'économie, chaque pièce prend la qualité choisie dans le catalogue
			int choixR = 0, choixO = 0, choixC = 0;
			if (!g_cfg.economie)
				for (int i = 0; i < NB_PIECES; ++i) {
					const int q = qualitePour(BITS_PIECES[i]);
					if (q == QUALITE_RENFORCEE) choixR |= BITS_PIECES[i];
					if (q == QUALITE_OCCASION) choixO |= BITS_PIECES[i];
					if (q == QUALITE_COMPETITION) choixC |= BITS_PIECES[i];
				}
			const int poseesRenf = (g_cfg.economie ? g_renfortsCommandes : choixR) & pieces & ~P_LIQUIDE;
			const int poseesComp = (g_cfg.economie ? g_competitionsCommandes : choixC) & pieces & ~P_LIQUIDE & ~poseesRenf;   // 3.1
			// 3.0 RC6 : une pièce d'occasion remplace la pièce posée, renforcée ou non ; toute autre pièce neuve la remplace
			const int poseesOcc = (g_cfg.economie ? g_occasionsCommandes : choixO) & pieces & ~P_LIQUIDE & ~poseesRenf & ~poseesComp;
			if (pieces != P_TOUT) { g_renforts &= ~(pieces & ~poseesRenf); g_competitions &= ~(pieces & ~poseesComp); }
			g_renforts &= ~(poseesOcc | poseesComp);
			g_renforts |= poseesRenf;
			g_competitions &= ~(poseesOcc | poseesRenf);
			g_competitions |= poseesComp;
			g_occasions &= ~(pieces & ~poseesOcc);
			g_occasions |= poseesOcc;
			g_renfortsCommandes &= ~pieces;
			g_occasionsCommandes &= ~pieces;
			g_competitionsCommandes &= ~pieces;
			appliquerRenforts();
			if (!g_cfg.economie && g_motoConnue) {
				int premier = -1, nb = 0;
				for (int i = 0; i < NB_PIECES; ++i) if (pieces & BITS_PIECES[i]) { if (premier < 0) premier = i; ++nb; }
				char quoi[64];
				if (pieces == P_TOUT || nb > 3) snprintf(quoi, sizeof(quoi), "%s", L("Réparation complète", "Full repair"));
				else if (premier >= 0) snprintf(quoi, sizeof(quoi), nb > 1 ? "%s +%d" : "%s", N(NOMS_PIECES, premier), nb - 1);
				else quoi[0] = 0;
				if (quoi[0]) noterDepense(quoi, 0, poseesRenf ? QUALITE_RENFORCEE : poseesComp ? QUALITE_COMPETITION : poseesOcc ? QUALITE_OCCASION : QUALITE_STANDARD);
			}
		}
		++g_cpt.reparations;
		if (g_motoConnue && (pieces & P_TOUT)) {
			g_entretiensVie = std::min(g_entretiensVie + 1, 1000000);
			g_dernierEntretien = g_heuresTotal;
			for (int i=NB_HISTORIQUE_A3-1; i>0; --i) g_historiqueA3[i]=g_historiqueA3[i-1];
			g_historiqueA3[0]={pieces & P_TOUT,g_heuresTotal};
			if (pieces & (P_PISTON | P_MOTEUR)) g_revisionsVie = std::min(g_revisionsVie + 1, 1000000);
		}
		if (pieces & (P_PISTON | P_MOTEUR)) {
			const float intervalle = profilDe(typeMoteurEffectif()).heuresRevision;
			if (fenetreEntretien(intervalle) == FenetreEntretien::Eligible) {
				g_preventifsA4 = std::min(g_preventifsA4 + 1, 1000000);
				attribuerRecompensesA4();
			}
			g_modele.reparerMoteur();
			g_heuresRevision = 0.0f;
			g_revisionSignalee = false;
			g_bip90 = g_bip95 = false;
			appliquerProfil();
		}
		g_piecesEnCours = 0;
		g_reparationRestante = 0.0f;
		sauverMoto();
		if (pieces == P_TOUT) afficherMessage(L("MOTO RÉPARÉE", "BIKE REPAIRED"), POSITIF, 2000);
		else afficherMessage(L("PIÈCE POSÉE", "PART FITTED"), POSITIF, 2000);
		journal("Réparation (%s), pièces %d", origine, pieces);
	}
	void terminerReparation(const char* origine) { installerPieces(P_TOUT, origine); }

	// Avec une durée de réparation, il faut rester à l'arrêt pendant ce temps.
	bool etatPiece(int i, char* txt, size_t taille);
	// Bêta 3.6 : « Selon les pièces » : somme des temps des pièces à changer (réparation complète :
	// seulement celles qui en ont besoin), de 5 s à 2 min
	int dureeReparationPour(int pieces)
	{
		const int d = DUREES_REPARATION[std::clamp(g_cfg.dureeReparation, 0, 4)];
		const float m = TEMPS_MECANO[std::clamp(g_mecano, 0, 3)];   // 3.1 : le mécanicien répare plus vite
		if (d >= 0) return static_cast<int>(d * m + 0.5f);
		int total = 0; char txt[64];
		for (int i = 0; i < NB_PIECES; ++i) {
			if (!(pieces & BITS_PIECES[i])) continue;
			if (pieces == P_TOUT && !etatPiece(i, txt, sizeof(txt))) continue;
			total += TEMPS_PIECES[i];
		}
		return std::clamp(static_cast<int>(total * m + 0.5f), 5, 120);
	}
	void lancerReparation(int pieces, const char* origine)
	{
		const int duree = dureeReparationPour(pieces);
		if (duree <= 0) { installerPieces(pieces, origine); return; }
		g_piecesEnCours |= pieces;
		if (g_reparationRestante > 0.0f) return;   // déjà en cours : la pièce sera posée avec le reste
		g_reparationTotale = g_reparationRestante = static_cast<float>(duree);
		journal("Réparation commencée (%s, %d s à l'arrêt)", origine, duree);
	}
	void reparerMaintenant(const char* origine) { lancerReparation(P_TOUT, origine); }

	int acheterPiecesAbimees(int& total, bool& manque);   // 3.1 : plus bas (atelier)
	// --- 3.1 : zone de réparation au bord de la piste (une par piste) ----------------------
	zone::Zone g_zone;
	zone::Zone g_pointDepart;   // 3.1 : point de départ arrêté choisi par le joueur (un par piste)
	float g_posPiste = -1.0f, g_posX = 0.0f, g_posZ = 0.0f;   // dernière position connue (télémétrie)
	fantomes::Trajet g_trajet;   // 3.1 : fantômes : ton meilleur tour sur la piste (référence)
	fantomes::Trajet g_enreg;    // 3.1 : le tour en cours d'enregistrement
	fantomes::Bibliotheque g_tours;   // 3.1 : tes derniers tours propres (un par niveau de pilote)
	float g_fracDepart = 0.0f;   // 3.1 : grille du départ arrêté (fraction depuis la ligne)
	float g_distDepart = 0.0f;   // 3.2 : mètres roulés depuis la chute de la grille, jusqu'à la ligne
	depart::Chemin g_chemin;      // 3.2 : chemin de la grille jusqu'au tracé (les pilotes le suivent)
	bool g_cheminEnreg = false;   // 3.2 : on enregistre ce chemin pendant ce départ
	bool g_cheminPret = false;    // 3.2 : chemin utilisable pour ce départ (lu ou en cours)
	bool g_cheminLu = false;      // 3.2 : chemin lu d'un départ précédent (complet dès la chute de la grille)
	float g_cheminCote = 0.0f;    // 3.2 : ta grille est à ce décalage (m) de celle du chemin lu
	void cheminTrajet(char* buf, size_t taille);
	void fichierDepart(char* buf, size_t taille)
	{
		char c[MAX_PATH]; cheminTrajet(c, sizeof(c));
		const size_t l = strlen(c);
		if (l > 4) c[l - 4] = '\0';
		snprintf(buf, taille, "%s_depart.txt", c);
	}
	float g_posY = 0.0f, g_cap = 0.0f, g_lacet = 0.0f;   // cap = direction de la moto (radians, d'après le mouvement)
	float g_depX = 0.0f, g_depY = 0.0f, g_depZ = 0.0f, g_depCap = 0.0f; bool g_depPose = false;   // 3.1 : où tu étais à la chute de la grille
	float capMoto();   // 3.2 : cap de la moto, juste même à l'arrêt (plus bas)
	void abandonCourseVirtuelle();   // 3.2 (plus bas)
	bool g_zoneArret = false;        // l'arrêt dans la zone a déjà été traité (on attend d'en sortir)
	bool g_reparationZone = false;   // la réparation en cours a été lancée dans la zone
	void chargerZone()
	{
		char chemin[MAX_PATH], cle[128], v[64];
		cheminIni(chemin, sizeof(chemin)); clePiste(cle, sizeof(cle));
		GetPrivateProfileStringA("zones_reparation", cle, "", v, sizeof(v), chemin);
		g_zone.lire(v);
		GetPrivateProfileStringA("departs_course", cle, "", v, sizeof(v), chemin);   // 3.1
		g_pointDepart.lire(v);
		g_zoneArret = false; g_reparationZone = false; g_posPiste = -1.0f;
	}
	// 3.1 : pistes connues = dossier mods/tracks + pistes déjà roulées (meilleur tour ou zone posée) + piste actuelle
	void nettoyerCle(char* p) { for (; *p; ++p) if (*p == '[' || *p == ']' || *p == '=' || *p == ';' || static_cast<unsigned char>(*p) < 32) *p = '_'; }
	// 3.1 : une piste = un .pkz, ou un dossier qui contient des fichiers de piste. Les dossiers sans fichier
	// de piste (catégories « motocross », « supercross »… ou packs) sont parcourus, jusqu'à 4 niveaux.
	bool fichierAnnexe(const char* nom)
	{
		static const char* const EXT[] = {".txt", ".pdf", ".jpg", ".jpeg", ".png", ".zip", ".rar", ".7z", ".url", ".md", ".ini", ".db"};
		const size_t l = strlen(nom);
		for (const char* e : EXT) { const size_t n = strlen(e); if (l > n && calendrier::memeNom(nom + l - n, e)) return true; }
		return false;
	}
	void ajouterPiste(const char* brut)
	{
		char nom[calendrier::TAILLE + 8];
		snprintf(nom, sizeof(nom), "%s", brut);
		nettoyerCle(nom);
		calendrier::ajouter(g_pistes, nom);
	}
	void parcourirPistes(const char* dossier, int profondeur, int& compte)
	{
		if (profondeur > 4 || compte > 3000) return;
		char motif[MAX_PATH]; snprintf(motif, sizeof(motif), "%s\\*", dossier);
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA(motif, &fd);
		if (h == INVALID_HANDLE_VALUE) return;
		std::vector<std::string> sous;
		do {
			if (++compte > 3000) break;
			if (fd.cFileName[0] == '.') continue;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { sous.push_back(fd.cFileName); continue; }
			const std::string base = calendrier::sansExtension(fd.cFileName);
			if (base.size() != strlen(fd.cFileName)) ajouterPiste(base.c_str());   // un .pkz
		} while (FindNextFileA(h, &fd));
		FindClose(h);
		for (const std::string& d : sous) {
			char chemin[MAX_PATH]; snprintf(chemin, sizeof(chemin), "%s\\%s", dossier, d.c_str());
			// fichiers de piste directement dedans (pas seulement des .pkz ou des textes) : c'est une piste
			bool piste = false;
			snprintf(motif, sizeof(motif), "%s\\*", chemin);
			HANDLE h2 = FindFirstFileA(motif, &fd);
			if (h2 != INVALID_HANDLE_VALUE) {
				int n = 0;
				do {
					if (fd.cFileName[0] == '.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
					const std::string base = calendrier::sansExtension(fd.cFileName);
					if (base.size() == strlen(fd.cFileName) && !fichierAnnexe(fd.cFileName)) { piste = true; break; }
				} while (++n < 400 && FindNextFileA(h2, &fd));
				FindClose(h2);
			}
			if (piste && profondeur > 0) ajouterPiste(d.c_str());   // profondeur 0 : mods\tracks lui-même n'en contient pas
			else parcourirPistes(chemin, profondeur + 1, compte);
		}
	}
	// 3.1 : pistes connues = mods\tracks (tous les sous-dossiers) + pistes de chaque profil du jeu
	// (profiles\<profil>\tracks et \setups) + pistes déjà roulées avec le mod + piste actuelle
	void listerPistes()
	{
		g_pistes.clear();
		char nom[calendrier::TAILLE + 8];
		if (g_dossier[0]) {
			char racine[MAX_PATH]; int compte = 0;
			snprintf(racine, sizeof(racine), "%s\\mods\\tracks", g_dossier);
			parcourirPistes(racine, 1, compte);
			char motif[MAX_PATH]; snprintf(motif, sizeof(motif), "%s\\profiles\\*", g_dossier);
			WIN32_FIND_DATAA fp, ft;
			HANDLE hp = FindFirstFileA(motif, &fp);
			if (hp != INVALID_HANDLE_VALUE) {
				int np = 0;
				do {
					if (fp.cFileName[0] == '.' || !(fp.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
					for (const char* sousDossier : {"tracks", "setups"}) {
						snprintf(motif, sizeof(motif), "%s\\profiles\\%s\\%s\\*", g_dossier, fp.cFileName, sousDossier);
						HANDLE ht = FindFirstFileA(motif, &ft);
						if (ht == INVALID_HANDLE_VALUE) continue;
						int nt = 0;
						do {
							if (ft.cFileName[0] == '.' || !(ft.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
							if (calendrier::memeNom(ft.cFileName, "common")) continue;   // réglages « toutes pistes »
							ajouterPiste(ft.cFileName);
						} while (++nt < 2000 && FindNextFileA(ht, &ft));
						FindClose(ht);
					}
				} while (++np < 50 && FindNextFileA(hp, &fp));
				FindClose(hp);
			}
		}
		char chemin[MAX_PATH]; cheminIni(chemin, sizeof(chemin));
		static char sec[16384];
		for (const char* section : {"meilleurs_tours", "zones_reparation"}) {
			if (!GetPrivateProfileSectionA(section, sec, sizeof(sec), chemin)) continue;
			for (const char* l = sec; *l; l += strlen(l) + 1) {
				const char* e = strchr(l, '=');
				if (!e || e == l || e - l >= static_cast<long>(sizeof(nom))) continue;
				snprintf(nom, sizeof(nom), "%.*s", static_cast<int>(e - l), l);
				calendrier::ajouter(g_pistes, nom);
			}
		}
		if (g_event.m_szTrackID[0] || g_event.m_szTrackName[0]) { clePiste(nom, sizeof(nom)); calendrier::ajouter(g_pistes, nom); }
	}
	void poserZone()
	{
		if (!g_enPiste || g_posPiste < 0.0f) { afficherMessage(L("VA EN PISTE POUR POSER LA ZONE", "GO ON TRACK TO PLACE THE ZONE"), ATTENTION, 2500); return; }
		if (g_vitesse > 1.0f) { afficherMessage(L("ARRÊTE-TOI D'ABORD", "STOP FIRST"), ATTENTION, 2000); return; }
		g_zone.poser(g_posPiste, g_posX, g_posZ);
		char cle[128], v[64]; clePiste(cle, sizeof(cle)); g_zone.ecrire(v, sizeof(v));
		ecrireIni("zones_reparation", cle, v);
		g_zoneArret = true;   // pas de réparation tout de suite : il faut repartir et revenir
		afficherMessage(L("ZONE DE RÉPARATION POSÉE ICI", "REPAIR ZONE PLACED HERE"), POSITIF, 3000);
		journal("Zone de réparation posée (%s, %.3f)", cle, g_zone.pos);
	}
	// 3.1 : point de départ (comme la zone de réparation) : arrêté à l'endroit voulu, droite = poser
	void poserPointDepart()
	{
		if (!g_enPiste || g_posPiste < 0.0f) { afficherMessage(L("VA EN PISTE POUR POSER LE DÉPART", "GO ON TRACK TO PLACE THE START"), ATTENTION, 2500); return; }
		if (g_vitesse > 1.0f) { afficherMessage(L("ARRÊTE-TOI D'ABORD", "STOP FIRST"), ATTENTION, 2000); return; }
		g_pointDepart.poser(g_posPiste, g_posX, g_posZ);
		char cle[128], v[64]; clePiste(cle, sizeof(cle)); g_pointDepart.ecrire(v, sizeof(v));
		ecrireIni("departs_course", cle, v);
		afficherMessage(L("POINT DE DÉPART POSÉ ICI", "START POINT PLACED HERE"), POSITIF, 3000);
		journal("Point de départ posé (%s, %.3f)", cle, g_pointDepart.pos);
	}
	void retirerPointDepart()
	{
		if (!g_pointDepart.posee) return;
		g_pointDepart.retirer();
		char cle[128]; clePiste(cle, sizeof(cle));
		ecrireIni("departs_course", cle, "");
		afficherMessage(L("POINT DE DÉPART RETIRÉ : DÉPART OÙ TU T'ARRÊTES", "START POINT REMOVED: START WHERE YOU STOP"), SECONDAIRE, 3000);
	}
	void retirerZone()
	{
		if (!g_zone.posee) return;
		g_zone.retirer();
		char cle[128]; clePiste(cle, sizeof(cle));
		ecrireIni("zones_reparation", cle, "");
		afficherMessage(L("ZONE DE RÉPARATION RETIRÉE", "REPAIR ZONE REMOVED"), SECONDAIRE, 2500);
	}
	// À chaque télémétrie : s'arrêter dans la zone = passer au stand
	void suivreZone()
	{
		if (!g_zone.posee || !g_enPiste || g_posPiste < 0.0f) return;
		if (g_zone.sortie(g_posX, g_posZ)) {
			g_zoneArret = false;
			if (g_reparationZone && g_reparationRestante > 0.0f) {   // reparti avant la fin : rien n'est posé
				if (g_cfg.economie) g_commandes |= g_piecesEnCours;   // pièces payées : gardées pour le prochain arrêt
				g_piecesEnCours = 0; g_reparationRestante = 0.0f;
				afficherMessage(L("RÉPARATION INTERROMPUE", "REPAIR INTERRUPTED"), ATTENTION, 3000);
				journal("Réparation dans la zone interrompue");
			}
			g_reparationZone = false;
			return;
		}
		if (g_zoneArret || !g_cfg.actif || !standRepare() || g_vitesse > 0.6f || !g_zone.dedans(g_posX, g_posZ)) return;
		g_zoneArret = true;
		if (g_cfg.economie) {
			if (!g_commandes) {   // 3.1 : rien de commandé : on achète les pièces abîmées (si les crédits suffisent)
				int total = 0; bool manque = false;
				const int achat = acheterPiecesAbimees(total, manque);
				if (!achat) {
					if (manque) afficherMessage(L("ZONE : PAS ASSEZ DE CRÉDITS", "ZONE: NOT ENOUGH CREDITS"), NEGATIF, 3000);
					return;
				}
				g_commandes = achat;
				char msg[64]; snprintf(msg, sizeof(msg), L("ZONE : PIÈCES ACHETÉES -%d CR", "ZONE: PARTS BOUGHT -%d CR"), total);
				afficherMessage(msg, manque ? ATTENTION : ACCENT, 3000);
			}
			const int pieces = g_commandes;
			g_commandes = 0;
			sauverPortefeuille();
			g_reparationZone = true;
			lancerReparation(pieces, "zone de réparation (commande)");
		} else if (aReparer()) {
			if (dureeReparationPour(P_TOUT) == 0) { terminerReparation("zone de réparation"); return; }
			g_reparationZone = true;
			reparerMaintenant("zone de réparation");
		} else return;
		if (g_reparationRestante > 0.0f && !g_cfg.economie) afficherMessage(L("RÉPARATION : NE BOUGE PAS", "REPAIRING: DON'T MOVE"), ACCENT, 2500);
	}

	// 2.1 : début d'une chute à la vitesse v (m/s) : radiateur, guidon, lunettes
	void surChute(float v)
	{
		// Bêta 3.2 : gravité selon la vitesse ; pièces renforcées : dégâts réduits
		const GraviteChute grav = graviteChute(v);
		const float mult = g_chocs.reglages.multiplicateur;
		const float fuiteAvant[2] = {g_chocs.fuite(0), g_chocs.fuite(1)}, guidonAvant = g_chocs.guidon();
		const int r = g_chocs.surChute(v);
		for (int c = 0; c < 2; ++c)
			if (g_chocs.fuite(c) > fuiteAvant[c] && (g_renforts & (c ? P_RADIATEUR_D : P_RADIATEUR)))
				g_chocs.percer(c, fuiteAvant[c] + (g_chocs.fuite(c) - fuiteAvant[c]) * RENFORT);
		if ((r & 2) && (g_renforts & P_GUIDON)) g_chocs.tordre(guidonAvant + (g_chocs.guidon() - guidonAvant) * RENFORT);
		// 3.0 RC6 : pièces d'occasion : dégâts de chute +50 %
		for (int c = 0; c < 2; ++c)
			if (g_chocs.fuite(c) > fuiteAvant[c] && (g_occasions & (c ? P_RADIATEUR_D : P_RADIATEUR)))
				g_chocs.percer(c, fuiteAvant[c] + (g_chocs.fuite(c) - fuiteAvant[c]) * OCCASION);
		if ((r & 2) && (g_occasions & P_GUIDON)) g_chocs.tordre(guidonAvant + (g_chocs.guidon() - guidonAvant) * OCCASION);
		int touchees = r & 3;   // 1 radiateur, 2 guidon, 16 jante av, 32 jante ar, 64 pot
		if (mult > 0.0f && grav == CHUTE_LEGERE && !(r & 2) && g_hasardMeca() < 0.4f * mult) {
			// Chute légère : guidon un peu tordu
			const float sens = g_chocs.guidon() != 0.0f ? (g_chocs.guidon() > 0.0f ? 1.0f : -1.0f) : (g_hasardMeca() < 0.5f ? -1.0f : 1.0f);
			g_chocs.tordre(g_chocs.guidon() + sens * (0.006f + 0.006f * g_hasardMeca()) * facteurRenfort(P_GUIDON));
			touchees |= 2;
			afficherMessage(L("GUIDON LÉGÈREMENT TORDU", "HANDLEBAR SLIGHTLY BENT"), ATTENTION, 2500);
		}
		if (mult > 0.0f && grav >= CHUTE_GROSSE) {
			const float force = std::clamp((v - 12.0f) / 16.0f, 0.0f, 1.0f);
			// Réglage « Voile des roues » : Fragile x1,6 ... Très solide x0,3, Désactivé : jamais
			static const float CHANCE_ROUES[5] = {1.6f, 1.0f, 0.6f, 0.3f, 0.0f};
			const float cr = CHANCE_ROUES[std::clamp(g_cfg.niveauRoues, 0, 4)];
			// 3.1 : jante avant en chute 30 % -> 14 % de chances, arrière 45 -> 30 % (elles se voilaient trop souvent)
			if (cr > 0.0f && g_hasardMeca() < std::min(0.9f, 0.14f * mult * cr * (grav == CHUTE_TRES_GROSSE ? 2.0f : 1.0f))) { g_roues.chute(0, force * std::min(1.0f, cr)); touchees |= 16; }
			if (cr > 0.0f && grav == CHUTE_TRES_GROSSE && g_hasardMeca() < std::min(0.9f, 0.30f * mult * cr)) { g_roues.chute(1, force * std::min(1.0f, cr)); touchees |= 32; }
			if (g_hasardMeca() < std::min(0.95f, 0.35f * mult * (grav == CHUTE_TRES_GROSSE ? 2.0f : 1.0f))) { g_pot.chute(force); touchees |= 64; }
			if ((touchees & 16) && g_roues.voilee(0)) afficherMessage(L("JANTE AVANT VOILÉE", "FRONT RIM BENT"), NEGATIF, 3000);   // 3.8 : seulement si vraiment voilée
			else if (touchees & 64) afficherMessage(L("ÉCHAPPEMENT CABOSSÉ", "EXHAUST DENTED"), ATTENTION, 3000);
		}
		if (grav != CHUTE_AUCUNE) g_chutesVie = std::min(g_chutesVie + 1, 1000000);   // 3.3
		if (grav != CHUTE_AUCUNE && g_motoConnue) {   // historique des chutes
			char d[24], txt[120];
			dateCourte(d, sizeof(d));
			snprintf(txt, sizeof(txt), "%s|%.40s|%.0f|%d|%d", d, g_event.m_szBikeName, v * 3.6f, static_cast<int>(grav), touchees);
			ajouterHisto(g_histoChutes, g_nbHistoChutes, txt);
		}
		if (r & 1) {
			++g_cpt.radiateurs;
			afficherMessage(L("RADIATEUR PERCÉ !", "RADIATOR DAMAGED!"), NEGATIF, 3500);
			journal("Radiateur percé (chute à %.0f km/h) : fuite %.0f %%", v * 3.6f, g_chocs.fuite());
		}
		if (r & 2) {
			++g_cpt.guidons;
			if (!(r & 1)) afficherMessage(L("GUIDON TORDU", "HANDLEBAR BENT"), ATTENTION, 3000);
			journal("Guidon tordu (chute à %.0f km/h) : décalage %.3f", v * 3.6f, g_chocs.guidon());
		}
		if (r & 8) journal("Lunettes fissurées");
	}

	// État d'une pièce : texte court et s'il est utile de la changer
	bool etatPiece(int i, char* txt, size_t taille)
	{
		const int bit = BITS_PIECES[i];
		auto pourcent = [&](float u) { snprintf(txt, taille, "%.0f %%", u); return u >= 1.0f; };
		txt[0] = '\0';
		switch (bit) {
		case P_PNEU_AV:
			if (g_modele.pneuAvantCreve()) { snprintf(txt, taille, "%s", L("crevé", "flat")); return true; }
			return pourcent(g_pneus[0].usure());
		case P_PNEU_AR:
			if (g_modele.pneuArriereCreve()) { snprintf(txt, taille, "%s", L("crevé", "flat")); return true; }
			return pourcent(g_pneus[1].usure());
		case P_CHAINE:
			if (g_chaine.cassee()) { snprintf(txt, taille, "%s", L("cassée", "broken")); return true; }
			return pourcent(g_chaine.usure());
		case P_FREINS: return pourcent(g_freins.usure());
		case P_DISQUES: return pourcent(g_freins.disque());   // 3.1
		case P_EMBRAYAGE: return pourcent(g_embrayage.usure());
		case P_PISTON: {
			if (g_modele.moteurCasse()) { snprintf(txt, taille, "%s", L("moteur cassé", "engine blown")); return false; }
			const bool revision = g_heuresRevision > profilDe(typeMoteurEffectif()).heuresRevision;
			const bool use = pourcent(g_modele.usureMoteur());
			if (revision) snprintf(txt, taille, "%s", L("révision", "service"));
			return use || revision || fenetreEntretien(profilDe(typeMoteurEffectif()).heuresRevision) == FenetreEntretien::Eligible;
		}
		case P_MOTEUR:
			if (g_modele.moteurCasse()) { snprintf(txt, taille, "%s", L("cassé", "blown")); return true; }
			return pourcent(g_modele.usureMoteur());
		case P_RADIATEUR:
		case P_RADIATEUR_D: {
			const int cote = bit == P_RADIATEUR ? 0 : 1;
			if (!g_chocs.radiateurPerce(cote)) { snprintf(txt, taille, "OK"); return false; }
			snprintf(txt, taille, L("fuit %.0f %%", "leaks %.0f %%"), g_chocs.fuite(cote));
			return true;
		}
		case P_GUIDON:
			snprintf(txt, taille, "%s", g_chocs.guidonTordu() ? L("tordu", "bent") : L("droit", "straight"));
			return g_chocs.guidonTordu();
		case P_FILTRE: return pourcent(g_filtre.encrassement());
		case P_JOINTS:
			if (g_joints.fuient()) { snprintf(txt, taille, L("fuient %.0f %%", "leaking %.0f %%"), g_joints.usure()); return true; }
			return pourcent(g_joints.usure());
		case P_JANTE_AV: case P_JANTE_AR: {   // Bêta 3.2
			const int r = bit == P_JANTE_AV ? 0 : 1;
			if (g_roues.voilee(r)) { snprintf(txt, taille, L("voilée %.0f %%", "bent %.0f %%"), g_roues.voile(r)); return true; }
			if (g_roues.rayons(r) >= 1.0f) { snprintf(txt, taille, L("rayons %.0f %%", "spokes %.0f %%"), g_roues.rayons(r)); return true; }
			snprintf(txt, taille, "OK"); return false;
		}
		case P_ROULEMENTS: {
			const float u = std::max(g_roues.roulement(0), g_roues.roulement(1));
			if (g_roues.jeu(0) || g_roues.jeu(1)) { snprintf(txt, taille, L("jeu %.0f %%", "play %.0f %%"), u); return true; }
			return pourcent(u);
		}
		case P_ECHAPPEMENT:
			if (g_pot.abime()) { snprintf(txt, taille, L("cabossé %.0f %%", "dented %.0f %%"), g_pot.cabosse()); return true; }
			return pourcent(g_pot.cabosse());
		case P_LIQUIDE:
			snprintf(txt, taille, L("niveau %.0f %%", "level %.0f %%"), g_refroid.niveau());
			return g_refroid.niveau() < 99.0f;
		default: return false;
		}
	}

	void acheterPiece(int i)
	{
		if (i < 0 || i >= NB_PIECES) return;
		const int bit = BITS_PIECES[i];
		const int qualite = qualitePour(bit);   // Bêta 3.2 ; occasion : 3.0 RC6
		const int prix = prixPiece(i, qualite);
		char etat[32];
		const bool utile = etatPiece(i, etat, sizeof(etat));
		if (bit == P_CHAINE && g_cfg.niveauChaine == CHAINE_DESACTIVEE) { afficherMessage(L("CHAÎNE DÉSACTIVÉE", "CHAIN DAMAGE OFF"), SECONDAIRE, 2000); return; }
		if (bit == P_PISTON && g_modele.moteurCasse()) { afficherMessage(L("MOTEUR À RECONSTRUIRE", "ENGINE NEEDS A REBUILD"), ATTENTION, 2500); return; }
		if ((g_commandes | g_piecesEnCours) & bit) { afficherMessage(L("DÉJÀ COMMANDÉE", "ALREADY ORDERED"), SECONDAIRE, 2000); return; }
		if (!utile) { afficherMessage(L("PIÈCE EN BON ÉTAT", "PART IS FINE"), SECONDAIRE, 2000); return; }
		// Sans l'économie : la pièce choisie est réparée gratuitement, seule
		if (!g_cfg.economie) {
			if (!reparationManuelleAutorisee()) {
				afficherMessage(g_cfg.modeCourse ? L("MODE COURSE : AU STAND", "RACE MODE: PITS ONLY")
				                                 : L("RÉPARATION AU STAND", "REPAIR IN THE PITS"), ATTENTION, 2500);
				return;
			}
			journal("Réparation d'une pièce (gratuite) : %s", NOMS_PIECES[0][i]);
			lancerReparation(bit, "atelier");
			return;
		}
		if (g_credits < prix) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); return; }
		g_credits -= prix;
		noterCommandeQualite(bit, qualite);
		noterDepense(N(NOMS_PIECES, i), prix, qualite);
		journal("Achat : %s (%s, %d crédits), reste %d", NOMS_PIECES[0][i], qualite == QUALITE_RENFORCEE ? "renforcée" : qualite == QUALITE_OCCASION ? "occasion" : qualite == QUALITE_COMPETITION ? "compétition" : "standard", prix, g_credits);
		if (g_saison.depasse() && !g_budgetSignale) { afficherMessage(L("BUDGET DE SAISON DÉPASSÉ", "SEASON BUDGET EXCEEDED"), ATTENTION, 3000); g_budgetSignale = true; }
		if (!reparationManuelleAutorisee()) {
			g_commandes |= bit;
			sauverPortefeuille();
			afficherMessage(L("COMMANDÉE : POSÉE AU STAND", "ORDERED: FITTED IN PITS"), ACCENT, 3000);
		} else {
			sauverPortefeuille();
			lancerReparation(bit, "atelier");
		}
	}

	// --- 3.1 : graisser et retendre la chaîne (menu ATELIER) -------------------------------
	// À l'arrêt hors mode course : tout de suite. En piste en mode course (ou réparation au stand
	// seulement) : payé maintenant, fait au prochain passage au stand.
	// 3.1 : pression des pneus, réglée à l'arrêt (au stand, ou arrêté si la réparation en piste est permise)
	void reglerPression(int roue, int sens)
	{
		if (g_enPiste && !(reparationManuelleAutorisee() && g_vitesse < 1.0f)) { afficherMessage(L("ARRÊTE-TOI D'ABORD", "STOP FIRST"), ATTENTION, 2000); return; }
		g_pression[roue] = pression::arrondir(g_pression[roue] + sens * pression::PAS);
		appliquerUsurePneus();
		sauverMoto();
	}
	// 3.1 : mécanicien. Monter de niveau coûte la différence (avec l'économie) ; descendre est gratuit.
	void changerMecano(int sens)
	{
		const int nouveau = std::clamp(g_mecano + (sens > 0 ? 1 : -1), 0, NB_NIVEAUX_MECANO - 1);
		if (nouveau == g_mecano) return;
		if (nouveau > g_mecano && g_cfg.economie) {
			const int deja = g_mecanoSaison == g_saison.numero ? COUT_MECANO[g_mecano] : 0;
			const int prix = std::max(0, COUT_MECANO[nouveau] - deja);
			if (g_credits < prix) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); return; }
			g_credits -= prix;
			noterDepense(L("Mécanicien", "Mechanic"), prix, QUALITE_STANDARD);
			g_mecanoSaison = g_saison.numero;
		}
		g_mecano = nouveau;
		appliquerRenforts();   // pièces d'occasion contrôlées
		sauverPortefeuille();
		journal("Mécanicien : niveau %d", g_mecano);
	}
	// 3.1 : nouvelle saison : le mécanicien est payé pour la saison, sinon il part
	void payerMecanoSaison()
	{
		if (g_mecano <= 0 || !g_cfg.economie || g_mecanoSaison == g_saison.numero) return;
		const int prix = COUT_MECANO[g_mecano];
		if (g_credits < prix) {
			g_mecano = 0;
			appliquerRenforts();
			afficherMessage(L("MÉCANICIEN PARTI : PAS ASSEZ DE CRÉDITS", "MECHANIC LEFT: NOT ENOUGH CREDITS"), ATTENTION, 3500);
			journal("Mécanicien parti (saison %d, %d crédits)", g_saison.numero, g_credits);
		} else {
			g_credits -= prix;
			noterDepense(L("Mécanicien", "Mechanic"), prix, QUALITE_STANDARD);
			g_mecanoSaison = g_saison.numero;
		}
	}
	// 3.1 : le mécanicien prévient avant qu'une pièce lâche (70 %), une fois par pièce
	void conseilsMecano()
	{
		static double prochain = 0.0;
		static bool dit[5] = {};
		if (g_mecano <= 0 || g_tempsJeu < prochain) return;
		prochain = g_tempsJeu + 2.0;
		struct P { int niveau; float usure; const char* fr; const char* en; };
		const P liste[5] = {
			{1, g_modele.usureMoteur(), "MOTEUR", "ENGINE"},
			{2, g_cfg.niveauEmbrayage == EMBRAYAGE_DESACTIVE ? 0.0f : g_embrayage.usure(), "EMBRAYAGE", "CLUTCH"},
			{2, g_cfg.niveauChaine == CHAINE_DESACTIVEE ? 0.0f : g_chaine.usure(), "CHAÎNE", "CHAIN"},
			{3, g_freins.pire(), "FREINS", "BRAKES"},
			{3, std::max(g_pneus[0].usure(), g_pneus[1].usure()), "PNEUS", "TYRES"}};
		for (int i = 0; i < 5; ++i) {
			if (liste[i].usure < 50.0f) dit[i] = false;
			if (g_mecano < liste[i].niveau || dit[i] || liste[i].usure < 70.0f || g_modele.moteurCasse()) continue;
			dit[i] = true;
			char m[100];
			snprintf(m, sizeof(m), L("MÉCANO : %s À CHANGER BIENTÔT", "MECHANIC: %s DUE SOON"), L(liste[i].fr, liste[i].en));
			afficherMessage(m, ATTENTION, 3500);
			journal("Mécanicien : %s à %.0f %%", liste[i].fr, liste[i].usure);
			return;
		}
	}
	// 3.1 : nombre décimal avec la virgule (sauf en anglais)
	void decimal(char* b, size_t n, const char* format, float x)
	{
		snprintf(b, n, format, x);
		if (g_langue != LANGUE_EN) for (char* p = b; *p; ++p) if (*p == '.') *p = ',';
	}

	void entretenirChaine()
	{
		if (g_cfg.niveauChaine == CHAINE_DESACTIVEE) { afficherMessage(L("USURE DE LA CHAÎNE DÉSACTIVÉE", "CHAIN WEAR OFF"), SECONDAIRE, 2000); return; }
		if (g_chaine.cassee()) { afficherMessage(L("CHAÎNE CASSÉE : À CHANGER", "CHAIN BROKEN: REPLACE IT"), ATTENTION, 2500); return; }
		if (g_entretienChainePrevu) { afficherMessage(L("DÉJÀ PRÉVU AU STAND", "ALREADY PLANNED IN PITS"), SECONDAIRE, 2000); return; }
		if (g_chaine.graissage() >= 95.0f && g_chaine.jeu() <= 5.0f) { afficherMessage(L("CHAÎNE DÉJÀ GRAISSÉE ET TENDUE", "CHAIN ALREADY OILED AND ADJUSTED"), SECONDAIRE, 2000); return; }
		const bool auStand = !g_enPiste;
		const bool maintenant = auStand || (reparationManuelleAutorisee() && g_vitesse < 1.0f);
		if (!maintenant && reparationManuelleAutorisee()) { afficherMessage(L("ARRÊTE-TOI D'ABORD", "STOP FIRST"), ATTENTION, 2000); return; }
		if (g_cfg.economie) {
			if (g_credits < PRIX_ENTRETIEN_CHAINE) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); return; }
			g_credits -= PRIX_ENTRETIEN_CHAINE;
			noterDepense(L("Graissage chaîne", "Chain lube"), PRIX_ENTRETIEN_CHAINE, QUALITE_STANDARD);
		}
		if (maintenant) {
			g_chaine.entretenir();
			afficherMessage(L("CHAÎNE GRAISSÉE ET RETENDUE", "CHAIN OILED AND ADJUSTED"), POSITIF, 2500);
			journal("Chaîne graissée et retendue%s", g_cfg.economie ? " (payé)" : "");
		} else {
			g_entretienChainePrevu = true;
			afficherMessage(L("CHAÎNE : FAIT AU STAND", "CHAIN: DONE IN PITS"), ACCENT, 3000);
			journal("Entretien de la chaîne prévu au stand");
		}
		sauverPortefeuille();
	}

	// --- 3.0 RC7 : échange avec le Garage du jeu (mod de test MXB Garage Info) --------------
	// mxb_engine_damage_garage.ini : [etat] écrit ici (état de chaque pièce, prix, crédits),
	// [demande] écrit par le Garage (pièces cochées), [resultat] écrit ici après la commande.
	void cheminGarage(char* buf, size_t taille) { snprintf(buf, taille, "%s\\" NOM_PLUGIN "_garage.ini", g_dossier); }

	// 3.0 RC7 : au lancement, réglages et sauvegarde des motos vérifiés ; abîmés -> dernière copie saine
	bool g_sauvegardeReparee = false;   // message montré à la 1re épreuve (langue connue)
	void protegerSauvegardes()
	{
		if (!g_dossier[0]) return;
		char chemins[2][MAX_PATH];
		cheminIni(chemins[0], MAX_PATH);
		cheminMotos(chemins[1], MAX_PATH);
		for (const char* c : chemins) {
			const secours::Resultat r = secours::proteger(c);
			const char* nom = strrchr(c, '\\') ? strrchr(c, '\\') + 1 : c;
			if (r.restaure) {
				journal("ATTENTION : %s abîmé, remis depuis la copie de secours %d (l'abîmé est gardé en .corrompu)", nom, r.copie);
				g_sauvegardeReparee = true;
			} else if (r.etat == secours::CORROMPU) {
				journal("ATTENTION : %s semble abîmé et aucune copie de secours saine n'existe", nom);
			} else if (r.sauvegarde) {
				journal("Copie de secours : %s", nom);
			}
		}
	}

	void ecrireEtatGarage()
	{
		Chrono chrono("état garage");   // 3.1
		ini_groupe::Lot lot;   // 3.1 : une écriture par section au lieu d'une par valeur
		if (!g_dossier[0] || !g_motoConnue) return;
		char f[MAX_PATH], cle[16], v[160], etat[32];
		cheminGarage(f, sizeof(f));
		WritePrivateProfileStringA("etat", "moto", g_event.m_szBikeName, f);
		snprintf(v, sizeof(v), "%d", g_cfg.economie ? 1 : 0); WritePrivateProfileStringA("etat", "economie", v, f);
		snprintf(v, sizeof(v), "%d", g_credits); WritePrivateProfileStringA("etat", "credits", v, f);
		snprintf(v, sizeof(v), "%d", g_commandes | g_piecesEnCours); WritePrivateProfileStringA("etat", "commandees", v, f);
		snprintf(v, sizeof(v), "%.1f", g_heuresTotal); WritePrivateProfileStringA("etat", "heures", v, f);
		for (int i = 0; i < NB_PIECES; ++i) {
			const bool utile = etatPiece(i, etat, sizeof(etat));
			snprintf(cle, sizeof(cle), "p%02d", i);
			snprintf(v, sizeof(v), "%d|%d|%s", utile ? 1 : 0, prixPiece(i, qualitePour(BITS_PIECES[i])), etat);
			WritePrivateProfileStringA("etat", cle, v, f);
			snprintf(cle, sizeof(cle), "q%02d", i);   // 3.1 : qualité posée | qualité choisie (catalogue), pour Garage Info 0.5
			snprintf(v, sizeof(v), "%d|%d", qualitePosee(BITS_PIECES[i]), qualitePour(BITS_PIECES[i]));
			WritePrivateProfileStringA("etat", cle, v, f);
		}
		snprintf(v, sizeof(v), "%lld", static_cast<long long>(time(nullptr))); WritePrivateProfileStringA("etat", "horodatage", v, f);
	}

	// Au début de la sortie en piste : pièces cochées dans le Garage = achetées et posées
	void traiterDemandeGarage()
	{
		if (!g_dossier[0]) return;
		char f[MAX_PATH], moto[100], res[200];
		cheminGarage(f, sizeof(f));
		const int demande = static_cast<int>(GetPrivateProfileIntA("demande", "pieces", 0, f)) & P_TOUT;
		if (!demande) return;
		GetPrivateProfileStringA("demande", "moto", "", moto, sizeof(moto), f);
		WritePrivateProfileStringA("demande", "pieces", "0", f);
		if (!g_cfg.actif || !g_motoConnue || strcmp(moto, g_event.m_szBikeName) != 0) {
			snprintf(res, sizeof(res), "%s", !g_cfg.actif ? L("Commande ignorée : casse coupée", "Order ignored: damage off")
			                                                : L("Commande ignorée : autre moto", "Order ignored: other bike"));
			WritePrivateProfileStringA("resultat", "texte", res, f);
			journal("Garage : %s", res);
			return;
		}
		int posees = 0, total = 0, manque = 0, gratuites = 0;
		for (int i = 0; i < NB_PIECES; ++i) {
			const int bit = BITS_PIECES[i];
			if (!(demande & bit)) continue;
			char etat[32];
			if (!etatPiece(i, etat, sizeof(etat)) || ((g_commandes | g_piecesEnCours) & bit)) continue;
			if (bit == P_CHAINE && g_cfg.niveauChaine == CHAINE_DESACTIVEE) continue;
			if (bit == P_PISTON && g_modele.moteurCasse()) continue;
			if (g_cfg.economie) {
				const int qualite = qualitePour(bit), prix = prixPiece(i, qualite);
				if (g_credits < prix) { ++manque; continue; }
				g_credits -= prix; total += prix;
				noterCommandeQualite(bit, qualite);
				noterDepense(N(NOMS_PIECES, i), prix, qualite);
				g_commandes |= bit;   // posée juste après, au stand (RunInit)
			} else gratuites |= bit;
			++posees;
			journal("Garage : %s commandée", NOMS_PIECES[0][i]);
		}
		if (g_cfg.economie) sauverPortefeuille();
		else if (gratuites) lancerReparation(gratuites, "garage");
		if (g_cfg.economie) snprintf(res, sizeof(res), L("Dernière commande : %d pièce(s) posée(s), %d cr%s", "Last order: %d part(s) fitted, %d cr%s"), posees, total,
		                             manque ? L(" (crédits insuffisants pour certaines)", " (not enough credits for some)") : "");
		else snprintf(res, sizeof(res), L("Dernière commande : %d pièce(s) posée(s) (gratuit)", "Last order: %d part(s) fitted (free)"), posees);
		WritePrivateProfileStringA("resultat", "texte", res, f);
		journal("Garage : %s", res);
	}

	struct Besoin { int i; bool utile; };

	std::array<Besoin, NB_PIECES> besoinsAtelier()
	{
		const bool casse = g_modele.moteurCasse();
		const bool revision = g_heuresRevision > profilDe(typeMoteurEffectif()).heuresRevision;
		return {{
			{0, g_modele.pneuAvantCreve() || g_pneus[0].usure() >= 30.0f}, {1, g_modele.pneuArriereCreve() || g_pneus[1].usure() >= 30.0f},
			{PIECE_RADIATEUR, g_chocs.fuite(0) >= 10.0f}, {PIECE_RADIATEUR_D, g_chocs.fuite(1) >= 10.0f}, {PIECE_GUIDON, g_chocs.guidonTordu()},
			{4, g_chaine.cassee() || g_chaine.usure() >= 50.0f},
			{PIECE_MOTEUR, casse}, {PIECE_PISTON, !casse && (g_modele.usureMoteur() >= 20.0f || revision)},
			{3, g_embrayage.usure() >= 30.0f}, {2, g_freins.usure() >= 30.0f},
			{PIECE_FILTRE, g_filtre.encrassement() >= 50.0f}, {PIECE_JOINTS, g_joints.usure() >= 60.0f},
			{PIECE_JANTE_AV, g_roues.abimee(0)}, {PIECE_JANTE_AR, g_roues.abimee(1)},
			{PIECE_ROULEMENTS, g_roues.jeu(0) || g_roues.jeu(1)}, {PIECE_ECHAPPEMENT, g_pot.abime()},
			{PIECE_LIQUIDE, g_refroid.bas() && !g_chocs.radiateurPerce()},
			{PIECE_DISQUES, g_freins.disque() >= 50.0f},   // 3.1
		}};
	}

	// Bêta 3.3 : entretien préventif. Pièces qui approchent du seuil de l'atelier
	// (pas encore à faire) : le mod prévient avant la casse.
	int piecesAPrevoir(int* liste, int max)
	{
		if (!g_cfg.actif) return 0;
		const float intervalle = profilDe(typeMoteurEffectif()).heuresRevision;
		struct P { int i; bool v; };
		const P p[] = {
			{0, !g_modele.pneuAvantCreve() && aPrevoir(g_pneus[0].usure(), {20.0f, 30.0f})},
			{1, !g_modele.pneuArriereCreve() && aPrevoir(g_pneus[1].usure(), {20.0f, 30.0f})},
			{2, aPrevoir(g_freins.usure(), {20.0f, 30.0f})}, {3, aPrevoir(g_embrayage.usure(), {20.0f, 30.0f})},
			{4, g_cfg.niveauChaine != CHAINE_DESACTIVEE && !g_chaine.cassee() && aPrevoir(g_chaine.usure(), {35.0f, 50.0f})},
			{PIECE_PISTON, !g_modele.moteurCasse() && intervalle > 0.0f && aPrevoir(100.0f * g_heuresRevision / intervalle, {80.0f, 100.0001f})},
			{PIECE_FILTRE, g_cfg.niveauEntretien != 4 && aPrevoir(g_filtre.encrassement(), {35.0f, 50.0f})},
			{PIECE_JOINTS, g_cfg.niveauEntretien != 4 && aPrevoir(g_joints.usure(), {45.0f, 60.0f})},
			{PIECE_ROULEMENTS, g_cfg.niveauRoues != 4 && aPrevoir(std::max(g_roues.roulement(0), g_roues.roulement(1)), {55.0f, 70.0f})},
			{PIECE_DISQUES, aPrevoir(g_freins.disque(), {35.0f, 50.0f})},   // 3.1
		};
		int n = 0;
		for (const P& x : p) if (x.v && n < max) liste[n++] = x.i;
		return n;
	}

	bool pieceACommander(const Besoin& b)
	{
		return b.utile && !((g_commandes | g_piecesEnCours) & BITS_PIECES[b.i]);
	}

	int planAtelier()
	{
		if (!g_cfg.actif) return 0;
		int pieces = 0;
		for (const Besoin& b : besoinsAtelier()) {
			if (b.i == 4 && g_cfg.niveauChaine == CHAINE_DESACTIVEE) continue;
			if ((b.i == PIECE_FILTRE || b.i == PIECE_JOINTS) && g_cfg.niveauEntretien == 4) continue;
			if ((b.i == PIECE_JANTE_AV || b.i == PIECE_JANTE_AR || b.i == PIECE_ROULEMENTS) && g_cfg.niveauRoues == 4) continue;
			if (pieceACommander(b)) pieces |= BITS_PIECES[b.i];
		}
		const auto fenetre = fenetreEntretien(profilDe(typeMoteurEffectif()).heuresRevision);
		if (pieceACommander({PIECE_PISTON, fenetre == FenetreEntretien::Eligible})) pieces |= P_PISTON;
		return pieces;
	}

	int prioriteAtelier()
	{
		if (!g_cfg.actif) return -1;
		const Besoin immobilisants[] = {
			{PIECE_MOTEUR, g_modele.moteurCasse()},
			{4, g_cfg.niveauChaine != CHAINE_DESACTIVEE && g_chaine.cassee()},
			{0, g_modele.pneuAvantCreve()},
			{1, g_modele.pneuArriereCreve()}
		};
		for (const Besoin& b : immobilisants)
			if (pieceACommander(b)) return b.i;
		const int plan = planAtelier();
		for (const Besoin& b : besoinsAtelier())
			if (plan & BITS_PIECES[b.i]) return b.i;
		return -1;
	}

	// Touche de réparation avec l'économie : achète les pièces nécessaires
	// dans l'ordre de priorité, tant qu'il reste des crédits.
	// Achète les pièces abîmées tant que les crédits suffisent ; retourne les pièces achetées (0 = rien)
	int acheterPiecesAbimees(int& total, bool& manque)
	{
		int pieces = 0;
		total = 0; manque = false;
		for (const Besoin& b : besoinsAtelier()) {
			if (!pieceACommander(b)) continue;
			const int bit = BITS_PIECES[b.i];
			const int prix = prixPiece(b.i, qualitePour(bit));
			if (g_credits - total >= prix) { pieces |= bit; total += prix; }
			else manque = true;
		}
		if (!pieces) return 0;
		g_credits -= total;
		for (int i = 0; i < NB_PIECES; ++i) if (pieces & BITS_PIECES[i]) noterCommandeQualite(BITS_PIECES[i], qualitePour(BITS_PIECES[i]));   // 3.1 : chacune sa qualité
		noterDepense(L("Réparation (touche)", "Repair (key)"), total, g_cfg.qualite);
		journal("Achat rapide : pièces %d (%d crédits), reste %d", pieces, total, g_credits);
		return pieces;
	}
	void achatRapide()
	{
		int total = 0;
		bool manque = false;
		const int pieces = acheterPiecesAbimees(total, manque);
		if (!pieces) {
			if (manque) afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500);
			else afficherMessage(L("RIEN À RÉPARER", "NOTHING TO REPAIR"), SECONDAIRE, 2000);
			return;
		}
		char msg[64];
		if (!reparationManuelleAutorisee()) {
			g_commandes |= pieces;
			sauverPortefeuille();
			afficherMessage(L("COMMANDÉE : POSÉE AU STAND", "ORDERED: FITTED IN PITS"), ACCENT, 3000);
			return;
		}
		sauverPortefeuille();
		lancerReparation(pieces, "touche");
		if (g_reparationRestante <= 0.0f) {   // posé tout de suite
			snprintf(msg, sizeof(msg), manque ? L("RÉPARÉ EN PARTIE -%d CR", "PART REPAIRED -%d CR") : L("RÉPARÉ -%d CR", "REPAIRED -%d CR"), total);
			afficherMessage(msg, manque ? ATTENTION : POSITIF, 3000);
		}
	}


	// 3.2 : coach (défini plus bas, près des fantômes)
	coach::Enregistreur g_coachEnreg;
	coach::Tour g_coachRef;
	coach::Virage g_virages[coach::MAX_VIRAGES];
	int g_nbVirages = 0;
	bool g_viragesProvisoires = false;   // 3.2 : repérés sur moins de 3 tours (numéros pas encore figés)
	void bandeauCoach(const char* l1, const char* l2, unsigned long couleur);
	bool reperesVirages(int minimum = 3);
	void sauverCoach();
	void chargerCoach();
	void direCoach(const char* phrase);

	// --- Menu MXB Engine & Tyre Damage -------------------------------------------
	// Navigation latérale ; tableau de bord et bilan sans ligne réglable
	// 3.1 : menu rangé en trois familles. MOTO : tableau de bord, atelier, carburant, pilote, suspensions ;
	// CARRIÈRE : bilan, objectifs, carrière, trophées, saison ; RÉGLAGES : difficulté, affichage, voyants,
	// commandes, effets. L'ordre des lignes suit celui des onglets.
	constexpr int NB_VOYANTS = 12;   // 3.1 : 8 voyants de base + embrayage, filtre, jantes, joints de fourche
	enum Element
	{
		// Onglet ATELIER : qualité des pièces (3.2), entretien chaîne (3.1), puis une ligne par pièce
		EL_QUALITE, EL_ENTRETIEN_CHAINE, EL_PIECE_0, EL_PIECE_DERNIERE = EL_PIECE_0 + NB_PIECES - 1,
		// Onglet CARBURANT (3.4)
		EL_CARB_ACTIF, EL_CARB_PRIX, EL_CARB_ACHAT, EL_HUILE_ACHAT, EL_VIDANGE,
		// Onglet PILOTE (3.1) : fatigue et blessures, séparées de la mécanique
		EL_PILOTE, EL_CONDITION, EL_MEDECIN, EL_GUERISON,   // + pilote 0.3 : guérison, condition physique ; 3.1 : SOINS = médecin, guérison
		// Onglet COACH (3.2) : coach de pilotage vocal
		EL_COACH, EL_COACH_VOIX, EL_COACH_VOLUME, EL_COACH_SEUIL, EL_COACH_TOUCHE, EL_COACH_TEST, EL_COACH_VIRAGES,
		// Onglet SUSPENSIONS : les lignes de SetupPilot MX (son ancien menu F2)
		EL_SUSP_0, EL_SUSP_DERNIERE = EL_SUSP_0 + NB_SUSP - 1, EL_PRESSION_AV, EL_PRESSION_AR,   /* 3.1 : pression des pneus */
		// Onglet OBJECTIFS
		EL_A4_OBJECTIF, EL_A4_CIBLE, EL_A4_GAIN, EL_A4_BARRE, EL_A4_DETAILS, EL_A4_NOTIF,
		// Onglet CHAMPIONNAT (3.1) : championnat virtuel, pilotes virtuels, manches en ligne
		EL_CHAMP_VIRTUEL, EL_CHAMP_BUDGET, EL_CAL_MODE, EL_CAL_MANCHE, EL_CAL_PISTE, EL_CAL_HASARD, EL_COURSE_ACTIVE, EL_COURSE_PILOTES, EL_COURSE_NIVEAU, EL_COURSE_TOURS, EL_COURSE_QUALIF, EL_COURSE_DEPART, EL_POINT_DEPART, EL_RECOMMENCER, EL_FANTOMES, EL_FANTOMES_DIST, EL_FANTOMES_VUE, EL_FANTOMES_HAUT, EL_FANTOMES_TAILLE, EL_FANTOMES_3D, EL_RADAR, EL_ALERTE_COTE, EL_CHAMPIONNAT,
		// Onglet EN LIGNE (3.2) : championnat entre vrais joueurs, mêmes règles pour tous
		EL_LIGNE_ACTIF, EL_LIGNE_MANCHES, EL_LIGNE_NOUVEAU, EL_CODE_COPIER, EL_CODE_COLLER,
		// Onglet SAISON (ex-HISTORIQUE, 3.2)
		EL_BUDGET, EL_MECANO, EL_CARNET, EL_SPONSOR_0, EL_SPONSOR_DERNIER = EL_SPONSOR_0 + sponsors::NB_OFFRES - 1, EL_NOUVELLE_SAISON,   /* 3.1 : mécanicien d'équipe */
		// Onglets ÉQUIPE et PALMARÈS (3.1)
		EL_EQUIPE_0, EL_EQUIPE_DERNIERE = EL_EQUIPE_0 + equipes::NB_EQUIPES - 1, EL_PALM_EXPORT,
		// Onglet FAVORIS (3.1) : profil de jeu, puis les réglages épinglés avec la touche F
		EL_PROFIL, EL_FAV_0, EL_FAV_DERNIER = EL_FAV_0 + 7,
		// Onglet CASSE (ex-DIFFICULTÉ) ; 3.1 : les six pièces en tuiles, de EL_MOTEUR à EL_CHUTES
		EL_PRESET, EL_ACTIF, EL_STAND, EL_ZONE, EL_MOTEUR, EL_PNEUS, EL_FREINS, EL_EMBRAYAGE, EL_CHAINE, EL_CHUTES, EL_TYPE, EL_THERMIQUE, EL_ENTRETIEN, EL_ROUES, EL_TERRAIN,
		EL_COURSE, EL_DUREE, EL_CONSERVER, EL_ECONOMIE, EL_PERF_QUALITE,
		// Onglet AFFICHAGE (ex-HUD + STYLE)
		EL_WIDGET, EL_HUD_UNIQUE, EL_ENGINE_VISIBLE, EL_OMBRE, EL_TAILLE, EL_OPACITE, EL_DETAILS_MECA, EL_RIDE_VISIBLE, EL_RIDE_RAPPORT, EL_RIDE_SIZE, EL_RIDE_OPACITY, EL_ALERT_VISIBLE, EL_ALERT_SIZE, EL_ALERT_OPACITY,
		EL_LANGUE, EL_THEME, EL_ACCENT_R, EL_ACCENT_G, EL_ACCENT_B,
		// Onglet VOYANTS (3.1)
		EL_VITESSE_VOYANTS, EL_VOY_CHIFFRES, EL_VOY_CACHER, EL_VOY_0, EL_VOY_DERNIER = EL_VOY_0 + NB_VOYANTS - 1,
		// Onglet COMMANDES
		EL_TOUCHE_REPARATION, EL_TOUCHE_MENU, EL_TOUCHE_LUNETTES, EL_TOUCHE_FICHE, EL_TOUCHE_SOIN, EL_BOUTON_LUNETTES, EL_AXE, EL_AXE_FREIN, EL_TEST, EL_RAPPORT_BUG,
		// Onglet EFFETS
		EL_VIBRATIONS, EL_SONS, EL_SON_POT, EL_BIP_DANGER, EL_FUMEE, EL_LUNETTES, EL_ALERTES, EL_EFFETS_COMMANDES, EL_EFFETS_EN_LIGNE, EL_PONT,
		EL_REPARER, EL_FERMER, NB_ELEMENTS
	};
	constexpr int NB_LIGNES = EL_REPARER;   // les deux derniers sont des boutons
	// 3.1 : menu v2. Quatre familles en haut (MOTO, COURSE, CARRIÈRE, RÉGLAGES) et leurs sous-onglets.
	// Les onglets sont numérotés dans l'ordre d'affichage ; Tab passe au suivant.
	// 3.1 : cinq familles par thème : MOTO, PILOTE, CHAMPIONNAT, CARRIÈRE, RÉGLAGES
	// 3.2 : menu en 5 rubriques (ACCUEIL, MOTO, COURSE, CARRIÈRE, RÉGLAGES)
	constexpr int NB_ONGLETS = 23,
		ONGLET_DASH = 0, ONGLET_PROCHAINE = 1, ONGLET_BILAN = 2, ONGLET_ATELIER = 3, ONGLET_DIFFICULTE = 4, ONGLET_CARB = 5, ONGLET_SUSP = 6, ONGLET_CHAMP = 7, ONGLET_LIGNE = 8, ONGLET_EQUIPE = 9, ONGLET_PILOTE = 10, ONGLET_SOINS = 11, ONGLET_COACH = 12, ONGLET_CARRIERE = 13, ONGLET_HISTO = 14, ONGLET_OBJECTIFS = 15, ONGLET_TROPHEES = 16, ONGLET_PALMARES = 17, ONGLET_FAVORIS = 18, ONGLET_AFFICHAGE = 19, ONGLET_VOYANTS = 20, ONGLET_COMMANDES = 21, ONGLET_EFFETS = 22;
	constexpr int NB_FAMILLES = 5;
	struct FamilleOnglets { int premier; const char* fr; const char* en; };
	const FamilleOnglets FAMILLES[NB_FAMILLES] = {{ONGLET_DASH, "ACCUEIL", "HOME"}, {ONGLET_ATELIER, "MOTO", "BIKE"}, {ONGLET_CHAMP, "COURSE", "RACE"}, {ONGLET_CARRIERE, "CARRIÈRE", "CAREER"}, {ONGLET_FAVORIS, "RÉGLAGES", "SETTINGS"}};
	struct PageMenu { int premier, fin; };   // lignes réglables [premier, fin) ; EL_REPARER = aucune
	const PageMenu PAGES[NB_ONGLETS] = {
		{EL_REPARER, EL_REPARER}, {EL_REPARER, EL_REPARER}, {EL_REPARER, EL_REPARER}, {EL_QUALITE, EL_CARB_ACTIF}, {EL_PRESET, EL_WIDGET}, {EL_CARB_ACTIF, EL_PILOTE}, {EL_SUSP_0, EL_A4_OBJECTIF}, {EL_CHAMP_VIRTUEL, EL_LIGNE_ACTIF}, {EL_LIGNE_ACTIF, EL_BUDGET}, {EL_EQUIPE_0, EL_PALM_EXPORT}, {EL_PILOTE, EL_MEDECIN}, {EL_MEDECIN, EL_COACH}, {EL_COACH, EL_SUSP_0}, {EL_REPARER, EL_REPARER}, {EL_BUDGET, EL_EQUIPE_0}, {EL_A4_OBJECTIF, EL_CHAMP_VIRTUEL}, {EL_REPARER, EL_REPARER}, {EL_PALM_EXPORT, EL_PROFIL}, {EL_PROFIL, EL_PRESET}, {EL_WIDGET, EL_VITESSE_VOYANTS}, {EL_VITESSE_VOYANTS, EL_TOUCHE_REPARATION}, {EL_TOUCHE_REPARATION, EL_VIBRATIONS}, {EL_VIBRATIONS, EL_REPARER}
	};
	int familleDe(int onglet)
	{
		int f = 0;
		for (int i = 0; i < NB_FAMILLES; ++i) if (onglet >= FAMILLES[i].premier) f = i;
		return f;
	}
	int finFamille(int f) { return f + 1 < NB_FAMILLES ? FAMILLES[f + 1].premier : NB_ONGLETS; }
	int ongletDe(int e)
	{
		for (int o = 0; o < NB_ONGLETS; ++o) if (e >= PAGES[o].premier && e < PAGES[o].fin) return o;
		return ONGLET_DASH;
	}
	int premiereLigne(int onglet) { return PAGES[std::clamp(onglet, 0, NB_ONGLETS - 1)].premier; }
	int finLignes(int onglet) { return PAGES[std::clamp(onglet, 0, NB_ONGLETS - 1)].fin; }
	// 3.1 : favoris (touche F sur un réglage) ; ils s'affichent dans RÉGLAGES > FAVORIS
	constexpr int NB_FAVORIS = EL_FAV_DERNIER - EL_FAV_0 + 1;
	int g_favoris[NB_FAVORIS] = {};
	int g_nbFavoris = 0;
	bool estFavoriLigne(int e) { return e >= EL_FAV_0 && e <= EL_FAV_DERNIER; }
	int cibleFavori(int e) { return estFavoriLigne(e) && e - EL_FAV_0 < g_nbFavoris ? g_favoris[e - EL_FAV_0] : e; }
	bool estFavori(int e) { for (int i = 0; i < g_nbFavoris; ++i) if (g_favoris[i] == e) return true; return false; }
	// 3.1 : les six pièces de l'onglet CASSE en tuiles (3 colonnes)
	bool estTuile(int e) { return e >= EL_MOTEUR && e <= EL_CHUTES; }
	constexpr int COLONNES_TUILES = 3;
	const char* const NOMS_VOYANTS[2][NB_VOYANTS] = {
		{"Moteur", "Pneus", "Freins", "Chaîne", "Température", "Essence", "Liquide", "Pilote", "Embrayage", "Filtre à air", "Jantes", "Joints fourche"},
		{"Engine", "Tyres", "Brakes", "Chain", "Temperature", "Fuel", "Coolant", "Rider", "Clutch", "Air filter", "Rims", "Fork seals"}};
	bool voyantAffiche(int i) { return (g_cfg.voyantsMasque >> i) & 1; }
	// 3.1 : lignes sans objet selon la disposition du HUD (les réglages des panneaux séparés, par exemple)
	bool ligneVisible(int e)
	{
		if (estFavoriLigne(e)) return e - EL_FAV_0 < g_nbFavoris;   // 3.1
		if (e == EL_CAL_MODE) return CALENDRIER && g_champ.actif();   // 3.1 : calendrier du championnat (retiré)
		if (e == EL_CAL_MANCHE || e == EL_CAL_PISTE || e == EL_CAL_HASARD) return CALENDRIER && g_champ.actif() && g_cal.pistes;
		if (e >= EL_RIDE_VISIBLE && e <= EL_ALERT_OPACITY) return g_cfg.hudUnique == 0;
		if (e == EL_DETAILS_MECA) return g_cfg.hudUnique != 3;
		return true;
	}
	bool estPiece(int e) { return e >= EL_PIECE_0 && e <= EL_PIECE_DERNIERE; }
	constexpr int ACHETER = 2;   // 3.1 : sens « acheter » d'une ligne de pièce (les flèches changent sa qualité)
	bool estSusp(int e) { return e >= EL_SUSP_0 && e <= EL_SUSP_DERNIERE; }
	// Ligne de SetupPilot présentée comme un bouton (Voir, Terminer, Entrer) : pas de flèches
	bool suspBouton(int e)
	{
		char v[64]; unsigned long c = 0; int bouton = 0;
		Lab_MenuValue(e - EL_SUSP_0, v, sizeof(v), &c, &bouton);
		return bouton != 0;
	}

	struct SectionNom { int premier; const char* fr; const char* en; };
	// Sections de SetupPilot : ses lignes 0 (fiche), 3 (ressenti avant) et 7 (réglages _auto)
	const SectionNom SECTIONS[] = {{EL_FANTOMES, "FANTÔMES ET RADAR", "GHOSTS AND RADAR"}, {EL_EQUIPE_0, "OFFRES D'ÉQUIPES", "TEAM OFFERS"}, {EL_PALM_EXPORT, "PALMARÈS", "HONOURS"},{EL_CHAMP_VIRTUEL, "CHAMPIONNAT VIRTUEL", "VIRTUAL CHAMPIONSHIP"}, {EL_CHAMPIONNAT, "COURSES EN LIGNE", "ONLINE RACES"}, {EL_LIGNE_ACTIF, "CHAMPIONNAT ENTRE JOUEURS", "PLAYERS' CHAMPIONSHIP"}, {EL_CODE_COPIER, "MÊMES RÈGLES POUR TOUS", "SAME RULES FOR EVERYONE"}, {EL_PROFIL, "PROFIL DE JEU", "GAME PROFILE"}, {EL_FAV_0, "MES FAVORIS", "MY FAVOURITES"}, {EL_MOTEUR, "CASSE PAR PIÈCE", "DAMAGE BY PART"}, {EL_TYPE, "MOTEUR ET PISTE", "ENGINE AND TRACK"},
	                                {EL_SPONSOR_0, "SPONSORS (CONTRATS)", "SPONSORS (CONTRACTS)"}, {EL_COURSE_ACTIVE, "PILOTES VIRTUELS (HORS LIGNE)", "VIRTUAL RIDERS (OFFLINE)"}, {EL_PILOTE, "PILOTE", "RIDER"}, {EL_RAPPORT_BUG, "AIDE", "HELP"}, {EL_CARB_ACTIF, "RAVITAILLEMENT", "REFUELLING"}, {EL_BUDGET, "SAISON", "SEASON"},{EL_PRESET, "CASSE", "DAMAGE"}, {EL_COURSE, "MODE RÉALISTE", "REALISM"},
	                                {EL_TOUCHE_REPARATION, "COMMANDES", "CONTROLS"}, {EL_VIBRATIONS, "EFFETS", "EFFECTS"},
	                                {EL_WIDGET, "DISPOSITION", "LAYOUT"}, {EL_RIDE_VISIBLE, "PILOTAGE", "RIDE DATA"}, {EL_ALERT_VISIBLE, "ALERTES", "ALERTS"},
	                                {EL_LANGUE, "APPARENCE", "APPEARANCE"}, {EL_PIECE_0, "PIÈCES", "PARTS"},
	                                {EL_SUSP_0, "TEST DE SUSPENSIONS", "SUSPENSION TEST"},
	                                {EL_SUSP_0 + 3, "RESSENTI DU TEST EN COURS", "RIDER FEEL (CURRENT TEST)"},
	                                {EL_SUSP_0 + 7, "OPTIONS DE SETUPPILOT", "SETUPPILOT OPTIONS"}, {EL_PRESSION_AV, "PRESSION DES PNEUS", "TYRE PRESSURE"},
	                                {EL_VITESSE_VOYANTS, "AFFICHAGE DES VOYANTS", "LIGHTS DISPLAY"}, {EL_VOY_0, "VOYANTS AFFICHÉS", "LIGHTS SHOWN"}};
	const char* const NOMS_ONGLETS[2][NB_ONGLETS] = {{"TABLEAU DE BORD", "PROCHAINE MANCHE", "DERNIÈRE COURSE", "ATELIER", "CASSE", "CARBURANT", "SUSPENSIONS", "CHAMPIONNAT", "EN LIGNE", "ÉQUIPE", "PILOTE", "SOINS", "COACH", "CARRIÈRE", "SAISON", "OBJECTIFS", "TROPHÉES", "PALMARÈS", "FAVORIS", "AFFICHAGE", "VOYANTS", "TOUCHES", "EFFETS"},
	                                                {"DASHBOARD", "NEXT ROUND", "LAST RACE", "WORKSHOP", "DAMAGE", "FUEL", "SUSPENSION", "CHAMPIONSHIP", "ONLINE", "TEAM", "RIDER", "CARE", "COACH", "CAREER", "SEASON", "GOALS", "TROPHIES", "HONOURS", "FAVOURITES", "DISPLAY", "LIGHTS", "CONTROLS", "EFFECTS"}};
	const char* const NOMS_EMBRAYAGE[2][5] = {{"Fragile", "Normal", "Solide", "Très solide", "Désactivé"},
	                                          {"Fragile", "Normal", "Strong", "Very strong", "Off"}};

	const char* const NOMS_OBJECTIFS_A4[NB_OBJECTIFS][NB_LANGUES] = {
		{"Débutant", "Beginner", "Principiante", "Principiante", "Anfänger", "Iniciante"},
		{"Amateur", "Amateur", "Aficionado", "Amatore", "Amateur", "Amador"},
		{"Confirmé", "Experienced", "Avanzado", "Esperto", "Fortgeschritten", "Experiente"},
		{"Professionnel", "Professional", "Profesional", "Professionista", "Profi", "Profissional"},
		{"Légende MX", "MX Legend", "Leyenda MX", "Leggenda MX", "MX-Legende", "Lenda MX"},
		{"Endurance", "Endurance", "Resistencia", "Resistenza", "Ausdauer", "Resistência"},
		{"Entretien préventif", "Preventive service", "Servicio preventivo", "Manutenzione preventiva", "Vorbeugende Wartung", "Manutenção preventiva"},
		{"Roulage sans incident", "Incident-free ride", "Rodaje sin incidentes", "Guida senza incidenti", "Fahrt ohne Vorfall", "Pilotagem sem incidentes"}
	};
	const char* nomObjectifA4(int i) { return NOMS_OBJECTIFS_A4[i][g_langue]; }
	const char* uniteA4(int i) { return i < NB_PALIERS ? "km" : i == NB_PALIERS ? "h" : i == NB_OBJECTIFS - 1 ? "min" : ""; }
	int prochainPalierA4()
	{
		for (int i = 0; i < NB_PALIERS; ++i)
			if (g_versementsA4[i] < 0 && g_kmA4 < g_ciblesA4[i]) return i;
		return NB_PALIERS;
	}
	float progressionA4()
	{
		const int i = prochainPalierA4();
		return i == NB_PALIERS ? 1.0f : float(std::clamp(g_kmA4 / std::max(1, g_ciblesA4[i]), 0.0, 1.0));
	}

	bool  g_menuOuvert = false;
	int   g_onglet = 0;
	int   g_selection = EL_FERMER;
	int   g_capture = -1;                   // EL_TOUCHE_* en attente d'une touche, sinon -1
	bool  g_glisse = false;                 // panneau état mécanique déplacé
	int   g_glisseModule = -1;              // 1 = ride data, 2 = alertes
	float g_glisseModuleDx = 0.0f, g_glisseModuleDy = 0.0f;
	float g_glisseDx = 0.0f, g_glisseDy = 0.0f;

	// Géométrie du menu
	constexpr float MENU_L = 0.60f;   // 3.1 : plus de colonne d'onglets
	constexpr float MENU_NAV = 0.0f;
	float MENU_X = 0.5f - MENU_L / 2.0f;   // la fenêtre se déplace en glissant son bandeau
	float MENU_Y = 0.06f;
	bool  g_glisseMenu = false;
	ULONGLONG g_dernierMouvement = 0;      // dernier mouvement de la souris (affichage du pointeur)
	constexpr float MENU_PAD = 2.0f * LARGEUR_CAR;
	constexpr float MENU_TITRE = 2.2f * HAUTEUR_LIGNE;   // 3.1 : 2,6 -> 2,2 (familles en dessous)        // bandeau de titre
	constexpr float MENU_FAMILLE = 1.45f * HAUTEUR_LIGNE;     // 3.1 : bouton de famille (MOTO, COURSE, CARRIÈRE, RÉGLAGES)
	constexpr float MENU_SOUS_ONGLET = 1.2f * HAUTEUR_LIGNE;  // 3.1 : sous-onglet
	constexpr float MENU_TUILE = 3.1f * HAUTEUR_LIGNE;        // 3.1 : tuile de pièce (onglet CASSE)
	constexpr float MENU_LIGNE = 1.3f * HAUTEUR_LIGNE;       // une ligne de réglage
	constexpr float MENU_SECTION = 1.25f * HAUTEUR_LIGNE;      // un titre de section
	constexpr float MENU_CONTROLE = 0.16f;                    // largeur du « <  valeur  > »
	constexpr float MENU_BOUTON = 1.55f * HAUTEUR_LIGNE;

	float xContenu() { return MENU_X + MENU_PAD; }
	float largeurContenu() { return MENU_L - 2.0f * MENU_PAD; }
	// 3.1 : bandeau des familles puis rangée des sous-onglets, sous le titre
	float yFamilles() { return MENU_Y + MENU_TITRE + 0.005f; }
	float ySousOnglets() { return yFamilles() + MENU_FAMILLE + 0.004f; }
	float yPremiereLigne() { return ySousOnglets() + MENU_SOUS_ONGLET + 0.009f; }
	float xFamille(int f) { return xContenu() + f * (largeurContenu() + 0.006f) / NB_FAMILLES; }
	float lFamille() { return (largeurContenu() + 0.006f) / NB_FAMILLES - 0.006f; }
	// Sous-onglets de la famille ouverte : largeur selon le nom, réduite si la rangée déborde
	float echelleSousOnglets(int f)
	{
		float total = 0.0f;
		for (int o = FAMILLES[f].premier; o < finFamille(f); ++o) total += strlen(N(NOMS_ONGLETS, o)) * LARGEUR_CAR * 0.82f + 0.020f + 0.005f;
		return std::min(1.0f, largeurContenu() / std::max(0.001f, total));
	}
	float xSousOnglet(int o)
	{
		const int f = familleDe(o);
		const float k = echelleSousOnglets(f);
		float x = xContenu();
		for (int i = FAMILLES[f].premier; i < o; ++i) x += (strlen(N(NOMS_ONGLETS, i)) * LARGEUR_CAR * 0.82f + 0.020f) * k + 0.005f * k;
		return x;
	}
	float lSousOnglet(int o) { return (strlen(N(NOMS_ONGLETS, o)) * LARGEUR_CAR * 0.82f + 0.020f) * echelleSousOnglets(familleDe(o)); }
	float hauteurElement(int e) { return e == EL_PROFIL ? 2.0f * MENU_LIGNE : MENU_LIGNE; }
	int colonneTuile(int e) { return (e - EL_MOTEUR) % COLONNES_TUILES; }
	float lTuile() { return (largeurContenu() - (COLONNES_TUILES - 1) * 0.007f) / COLONNES_TUILES; }
	float xTuile(int e) { return xContenu() + colonneTuile(e) * (lTuile() + 0.007f); }
	float yElement(int e)
	{
		float y = yPremiereLigne();
		int tuiles = 0;
		for (int i = premiereLigne(ongletDe(e)); i < e; ++i) {
			if (!ligneVisible(i)) continue;   // 3.1
			for (const SectionNom& s : SECTIONS) if (s.premier == i) y += MENU_SECTION;
			if (estTuile(i)) { if (tuiles++ % COLONNES_TUILES == 0) y += MENU_TUILE; continue; }
			y += hauteurElement(i);
		}
		for (const SectionNom& s : SECTIONS) if (s.premier == e) y += MENU_SECTION;
		if (estTuile(e) && tuiles % COLONNES_TUILES != 0) y -= MENU_TUILE;   // même rangée que la tuile d'avant
		return y;
	}
	float basElement(int e) { return yElement(e) + (estTuile(e) ? MENU_TUILE : hauteurElement(e)); }
	float yBoutons()
	{
		// L'atelier a jusqu'à quatre lignes d'information sous les pièces
		const float atelier = yElement(EL_PIECE_DERNIERE) + MENU_LIGNE + MENU_SECTION + 4.0f * HAUTEUR_LIGNE;
		const float suspensions = yElement(EL_SUSP_DERNIERE) + MENU_LIGNE + 0.4f * MENU_SECTION + 1.2f * HAUTEUR_LIGNE;
		float fin = std::max({atelier, suspensions, yPremiereLigne() + 0.585f});   // 3.1 : 0,585 = tableau de bord
		for (int o = 0; o < NB_ONGLETS; ++o)
			for (int e = premiereLigne(o); e < finLignes(o); ++e) if (ligneVisible(e)) fin = std::max(fin, basElement(e));
		return fin + 0.014f;
	}
	float hauteurMenu() { return yBoutons() + MENU_BOUTON + 0.008f + 1.35f * HAUTEUR_LIGNE - MENU_Y; }
	constexpr float BOUTON_REPARER_L = 0.17f;
	constexpr float BOUTON_FERMER_L = 0.10f;
	float xBouton(int e) { return e == EL_REPARER ? xContenu() : MENU_X + MENU_L - MENU_PAD - BOUTON_FERMER_L; }
	float lBouton(int e) { return e == EL_REPARER ? BOUTON_REPARER_L : BOUTON_FERMER_L; }
	// Croix de fermeture du bandeau
	float xFermer() { return MENU_X + MENU_L - MENU_PAD - HAUTEUR_LIGNE * CARRE; }
	float yFermer() { return MENU_Y + (MENU_TITRE - HAUTEUR_LIGNE) / 2.0f; }

	int g_dernierOnglet[NB_FAMILLES] = {ONGLET_DASH, ONGLET_ATELIER, ONGLET_CHAMP, ONGLET_CARRIERE, ONGLET_FAVORIS};   // 3.1 : dernier sous-onglet ouvert
	void changerOnglet(int onglet)
	{
		g_onglet = (onglet + NB_ONGLETS) % NB_ONGLETS;
		g_dernierOnglet[familleDe(g_onglet)] = g_onglet;
		if (g_onglet == ONGLET_CHAMP) listerPistes();   // 3.1 : nouvelles pistes installées
		g_selection = EL_FERMER;
		for (int e = premiereLigne(g_onglet); e < finLignes(g_onglet); ++e) if (ligneVisible(e)) { g_selection = e; break; }
		g_capture = -1;
	}

	// Ligne suivante (sens +1) ou précédente (-1) dans l'onglet ouvert, boutons compris
	int elementVoisin(int e, int sens)
	{
		std::vector<int> liste;
		for (int i = premiereLigne(g_onglet); i < finLignes(g_onglet); ++i) if (ligneVisible(i)) liste.push_back(i);
		liste.push_back(EL_REPARER);
		liste.push_back(EL_FERMER);
		int pos = 0;
		for (size_t i = 0; i < liste.size(); ++i) if (liste[i] == e) pos = static_cast<int>(i);
		const int n = static_cast<int>(liste.size());
		return liste[static_cast<size_t>((pos + sens + n) % n)];
	}

	void creerRapportBug();   // 3.0 RC6 : défini après remplirBilan

	void changerAxe(int sens)
	{
		static const char* const ini[4] = {"RT", "LT", "RY_HAUT", "LY_HAUT"};
		g_cfg.axeGaz = (g_cfg.axeGaz + sens + 4) % 4;
		ecrireIni("general", "axe_gaz", ini[g_cfg.axeGaz]);
	}

	void appliquerNiveauEmbrayage()
	{
		g_embrayage.reglages.multiplicateur = MULT_EMBRAYAGE[g_cfg.niveauEmbrayage] * facteurUsure(P_EMBRAYAGE) * facteursMoto(g_cylindree).embrayage;
		g_embrayage.reglages.multiplicateurChauffe = MULT_CHAUFFE_EMBRAYAGE[g_cfg.niveauEmbrayage];
		if (g_cfg.niveauEmbrayage == EMBRAYAGE_DESACTIVE) g_embrayage.reparer();
	}
	// Bêta 3.2 : recalcule les usures avec les pièces renforcées posées
	void appliquerRenforts()
	{
		appliquerUsurePneus(); appliquerNiveauFreins(); appliquerNiveauEmbrayage(); appliquerNiveauChaine(); appliquerNiveauEntretien();
		g_modele.reglages.multiplicateurMoteur = MULT_MOTEUR[std::clamp(g_cfg.niveauMoteur, 0, 3)] * facteurUsure(P_PISTON);
	}

	void appliquerPrereglage(int i)
	{
		i = std::clamp(i, 0, NB_PREREGLAGES - 1);
		const Prereglage& p = PREREGLAGES[i];
		ReglagesDegats& r = g_modele.reglages;
		g_cfg.niveauMoteur = p.moteur;       r.multiplicateurMoteur = MULT_MOTEUR[p.moteur] * facteurUsure(P_PISTON);
		g_cfg.niveauPneus = p.pneus;         r.seuilAtterrissage = SEUIL_PNEUS[p.pneus]; appliquerUsurePneus();
		g_cfg.niveauChaine = p.chaine;       appliquerNiveauChaine();
		ecrireIniInt("chaine", "niveau", p.chaine);
		g_cfg.niveauEntretien = p.chaine;    // Bêta 3.1 : même niveau que la chaîne
		g_cfg.niveauRoues = p.chaine;        appliquerNiveauEntretien();   // Bêta 3.2
		ecrireIniInt("roues", "niveau", p.chaine);
		ecrireIniInt("entretien", "niveau", p.chaine);
		g_cfg.niveauFreins = p.freins;       appliquerNiveauFreins();
		if (p.freins == FREINS_DESACTIVES) g_freins.reparer();
		g_cfg.niveauEmbrayage = p.embrayage; appliquerNiveauEmbrayage();
		g_cfg.chutes = p.chutes;             appliquerChutes();
		g_cfg.modeReparation = p.reparation;
		g_cfg.modeCourse = p.course;
		g_cfg.dureeReparation = p.duree;
		ecrireIniInt("moteur", "niveau", p.moteur);
		ecrireIniInt("pneus", "niveau", p.pneus);
		ecrireIniInt("freins", "niveau", p.freins);
		ecrireIniInt("embrayage", "niveau", p.embrayage);
		ecrireIniInt("general", "chutes", p.chutes);
		ecrireIniInt("general", "reparation", p.reparation);
		ecrireIniInt("general", "mode_course", p.course);
		ecrireIniInt("general", "duree_reparation", p.duree);
		journal("Préréglage %s", NOMS_PREREGLAGES[0][i]);
	}

	// --- 3.2 : championnat en ligne entre joueurs, et code de règles à partager -----------------
	ligne::Championnat g_chLigne;
	bool g_chLigneLu = false;
	ULONGLONG g_confirmeNouveauLigne = 0;
	void fichierLigne(char* buf, size_t taille) { snprintf(buf, taille, "%s\\mxb_race_team_championnat_en_ligne.txt", g_dossier); }
	void chargerLigne() { if (g_chLigneLu) return; g_chLigneLu = true; char c[MAX_PATH]; fichierLigne(c, sizeof(c)); g_chLigne.lire(c); }
	void sauverLigne() { char c[MAX_PATH]; fichierLigne(c, sizeof(c)); if (!g_chLigne.ecrire(c)) journal("Championnat en ligne : fichier non écrit"); }
	void reglesActuelles(int* v)
	{
		const int t[ligne::NB_REGLES] = {g_cfg.actif, g_cfg.niveauMoteur, g_cfg.niveauPneus, g_cfg.niveauFreins, g_cfg.niveauEmbrayage,
			g_cfg.niveauChaine, g_cfg.niveauEntretien, g_cfg.niveauRoues, g_cfg.chutes, g_cfg.modeReparation, g_cfg.modeCourse,
			g_cfg.dureeReparation, g_cfg.carbActif, g_cfg.prixLitre, g_cfg.economie, g_cfg.effetsEnLigne ? 1 : 0};
		for (int i = 0; i < ligne::NB_REGLES; ++i) v[i] = t[i];
	}
	void appliquerRegles(const int* v)
	{
		ReglagesDegats& r = g_modele.reglages;
		g_cfg.actif = v[0];                  ecrireIniInt("general", "actif", v[0]);
		g_cfg.niveauMoteur = v[1];           r.multiplicateurMoteur = MULT_MOTEUR[v[1]] * facteurUsure(P_PISTON); ecrireIniInt("moteur", "niveau", v[1]);
		g_cfg.niveauPneus = v[2];            r.seuilAtterrissage = SEUIL_PNEUS[v[2]]; appliquerUsurePneus(); ecrireIniInt("pneus", "niveau", v[2]);
		g_cfg.niveauFreins = v[3];           appliquerNiveauFreins(); if (v[3] == FREINS_DESACTIVES) g_freins.reparer(); ecrireIniInt("freins", "niveau", v[3]);
		g_cfg.niveauEmbrayage = v[4];        appliquerNiveauEmbrayage(); ecrireIniInt("embrayage", "niveau", v[4]);
		g_cfg.niveauChaine = v[5];           appliquerNiveauChaine(); ecrireIniInt("chaine", "niveau", v[5]);
		g_cfg.niveauEntretien = v[6];        g_cfg.niveauRoues = v[7]; appliquerNiveauEntretien();
		ecrireIniInt("entretien", "niveau", v[6]); ecrireIniInt("roues", "niveau", v[7]);
		g_cfg.chutes = v[8];                 appliquerChutes(); ecrireIniInt("general", "chutes", v[8]);
		g_cfg.modeReparation = v[9];         ecrireIniInt("general", "reparation", v[9]);
		g_cfg.modeCourse = v[10];            ecrireIniInt("general", "mode_course", v[10]);
		g_cfg.dureeReparation = v[11];       ecrireIniInt("general", "duree_reparation", v[11]);
		g_cfg.carbActif = v[12];             ecrireIniInt("carburant", "actif", v[12]); g_alerteCarb = 0;
		g_cfg.prixLitre = v[13];             ecrireIniInt("carburant", "prix_niveau", v[13]);
		g_cfg.economie = v[14];              ecrireIniInt("general", "economie", v[14]);
		g_cfg.effetsEnLigne = v[15] != 0;    ecrireIniInt("general", "effets_en_ligne", v[15]);
		if (!g_cfg.actif) publier(1.0f, 0.0f, 0);
	}
	bool copierPressePapiers(const char* t)
	{
		if (!OpenClipboard(nullptr)) return false;
		EmptyClipboard();
		const size_t n = strlen(t) + 1;
		HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
		bool ok = false;
		if (h) { void* p = GlobalLock(h); if (p) { memcpy(p, t, n); GlobalUnlock(h); ok = SetClipboardData(CF_TEXT, h) != nullptr; } if (!ok) GlobalFree(h); }
		CloseClipboard();
		return ok;
	}
	bool lirePressePapiers(char* out, size_t taille)
	{
		out[0] = '\0';
		if (!OpenClipboard(nullptr)) return false;
		bool ok = false;
		HANDLE h = GetClipboardData(CF_TEXT);
		if (h) { const char* p = static_cast<const char*>(GlobalLock(h)); if (p) { snprintf(out, taille, "%s", p); GlobalUnlock(h); ok = true; } }
		CloseClipboard();
		return ok;
	}

	// 3.1 : profils de jeu (RÉGLAGES > FAVORIS). Loisir et Réaliste laissent l'économie comme elle est ; Pro l'active.
	constexpr int NB_PROFILS = 3;
	const char* const NOMS_PROFILS[2][NB_PROFILS] = {{"Loisir", "Réaliste", "Pro"}, {"Casual", "Realistic", "Pro"}};
	const char* const DESC_PROFILS[2][NB_PROFILS] = {{"Usure lente, presque rien ne casse", "Usure et pannes normales, stand", "Tout casse, pièces payantes"},
	                                                 {"Slow wear, almost nothing breaks", "Normal wear and failures, pits", "Everything breaks, paid parts"}};
	const int PRESET_PROFIL[NB_PROFILS] = {0, 2, 3};
	int profilActuel()
	{
		const int p = prereglageActuel();
		if (p == PRESET_PROFIL[2]) return g_cfg.economie ? 2 : -1;
		for (int i = 0; i < 2; ++i) if (p == PRESET_PROFIL[i]) return i;
		return -1;
	}
	void appliquerProfil(int i)
	{
		i = std::clamp(i, 0, NB_PROFILS - 1);
		appliquerPrereglage(PRESET_PROFIL[i]);
		if (i == 2 && !g_cfg.economie) { g_cfg.economie = 1; ecrireIniInt("general", "economie", 1); }
		char msg[64]; snprintf(msg, sizeof(msg), L("PROFIL : %s", "PROFILE: %s"), N(NOMS_PROFILS, i));
		afficherMessage(msg, ACCENT, 2500);
		journal("Profil %s", NOMS_PROFILS[0][i]);
	}

	// 3.1 : la grille du championnat suit le nombre de pilotes et le niveau ; les changer recommence le championnat
	void recommencerChampionnat()
	{
		if (!g_champ.actif()) return;
		g_holeshotsChamp = 0;
		const bool entame = g_champ.courue > 0;
		g_champ.demarrer(g_champ.manches, g_cfg.coursePilotes, g_cfg.courseNiveau, static_cast<uint32_t>(GetTickCount64() & 0x7FFFFFFF));
		sauverPortefeuille();
		if (entame) afficherMessage(L("CHAMPIONNAT RECOMMENCÉ (NOUVELLE GRILLE)", "CHAMPIONSHIP RESTARTED (NEW GRID)"), ATTENTION, 3000);
	}

	void modifierElement(int e, int sens)
	{
		if (estFavoriLigne(e)) { if (e - EL_FAV_0 < g_nbFavoris) modifierElement(g_favoris[e - EL_FAV_0], sens); return; }   // 3.1
		if (e == EL_PROFIL) {
			const int a = profilActuel();
			appliquerProfil(a < 0 ? (sens < 0 ? NB_PROFILS - 1 : 0) : (a + (sens < 0 ? NB_PROFILS - 1 : 1)) % NB_PROFILS);
			return;
		}
		ReglagesDegats& r = g_modele.reglages;
		if (e >= EL_VOY_0 && e <= EL_VOY_DERNIER) {   // 3.1 : voyant affiché ou non
			g_cfg.voyantsMasque ^= 1 << (e - EL_VOY_0);
			ecrireIniInt("interface", "voyants", g_cfg.voyantsMasque);
			return;
		}
		switch (e) {
		case EL_A4_OBJECTIF:
			g_objectifA4 = (g_objectifA4 + sens + NB_OBJECTIFS) % NB_OBJECTIFS;
			break;
		case EL_A4_CIBLE:
		case EL_A4_GAIN: {
			const int i = g_objectifA4;
			const bool cible = e == EL_A4_CIBLE;
			const int min = cible ? (i > 0 && i < NB_PALIERS ? g_ciblesA4[i - 1] + 1 : 1) : 0;
			const int max = cible ? (i < NB_PALIERS - 1 ? g_ciblesA4[i + 1] - 1 : 10000) : 100000;
			int& valeur = cible ? g_ciblesA4[i] : g_gainsA4[i];
			const int pas = cible ? ((modsActuels() & MODIF_MAJ) ? 10 : 1) : ((modsActuels() & MODIF_MAJ) ? 250 : 25);
			valeur = std::clamp(valeur + sens * pas, min, max);
			char cle[32]; cleObjectifA4(cle, cible ? "cible" : "gain", i);
			ecrireIniInt("carriere", cle, valeur);
			break;
		}
		case EL_A4_BARRE:
			g_barreA4 = !g_barreA4;
			ecrireIniInt("carriere", "barre", g_barreA4);
			break;
		case EL_A4_DETAILS:
			g_detailsObjectifHud = !g_detailsObjectifHud;
			ecrireIniInt("carriere", "hud_details_objectif", g_detailsObjectifHud);
			break;
		case EL_A4_NOTIF:
			g_notificationA4 = std::clamp(g_notificationA4 + sens, 0, 10);
			if (!g_notificationA4) g_finNotificationA4 = 0;
			ecrireIniInt("carriere", "notification_s", g_notificationA4);
			break;
		case EL_CHAMP_BUDGET:   // 3.1
			g_budgetChoix = (g_budgetChoix + (sens < 0 ? NB_BUDGETS - 1 : 1)) % NB_BUDGETS;
			sauverPortefeuille();
			break;
		case EL_CAL_MODE:   // 3.1 : calendrier libre / mes pistes
			g_cal.pistes = !g_cal.pistes;
			if (g_cal.pistes) {
				bool vide = true;
				for (int k = 0; k < g_champ.manches && k < calendrier::MAX_MANCHES; ++k) if (g_cal.piste[k][0]) vide = false;
				if (vide) g_cal.hasard(g_pistes, g_champ.manches, static_cast<uint32_t>(GetTickCount64()));
			}
			sauverPortefeuille();
			break;
		case EL_CAL_MANCHE:
			g_calManche = (g_calManche + (sens < 0 ? -1 : 1) + std::max(1, g_champ.manches)) % std::max(1, g_champ.manches);
			break;
		case EL_CAL_PISTE:
			if (g_calManche < g_champ.courue) { afficherMessage(L("MANCHE DÉJÀ COURUE", "ROUND ALREADY RACED"), SECONDAIRE, 2000); break; }
			g_cal.changer(g_calManche, g_pistes, sens);
			sauverPortefeuille();
			break;
		case EL_CAL_HASARD: {   // garde les manches déjà courues
			calendrier::Calendrier c; c.hasard(g_pistes, g_champ.manches, static_cast<uint32_t>(GetTickCount64()));
			if (g_pistes.empty()) { afficherMessage(L("AUCUNE PISTE TROUVÉE", "NO TRACK FOUND"), ATTENTION, 2500); break; }
			for (int k = g_champ.courue; k < std::min(g_champ.manches, calendrier::MAX_MANCHES); ++k) g_cal.fixer(k, c.pour(k));
			sauverPortefeuille();
			afficherMessage(L("CALENDRIER TIRÉ AU HASARD", "RANDOM CALENDAR"), POSITIF, 2000);
			break;
		}
		case EL_ZONE:   // 3.1 : à droite on pose la zone ici, à gauche on la retire
			if (sens < 0) retirerZone(); else poserZone();
			break;
		case EL_POINT_DEPART:   // 3.1 : pareil pour le point de départ arrêté
			if (sens < 0) retirerPointDepart(); else poserPointDepart();
			break;
		case EL_RECOMMENCER:   // 3.1 : recommencer (ou lancer) la course contre les pilotes virtuels
			recommencerCourse();
			break;
		case EL_FANTOMES:   // 3.1 : fantômes
			g_cfg.fantomes = !g_cfg.fantomes; ecrireIniInt("fantomes", "actif", g_cfg.fantomes);
			break;
		case EL_FANTOMES_DIST: {
			static const int D[5] = {30, 45, 60, 90, 120};
			int k = 0; while (k < 4 && D[k] < g_cfg.fantomesDist) ++k;
			k = std::clamp(k + (sens < 0 ? -1 : 1), 0, 4);
			g_cfg.fantomesDist = D[k]; ecrireIniInt("fantomes", "distance", g_cfg.fantomesDist);
			break;
		}
		case EL_FANTOMES_VUE:
			g_cfg.fantomesVue = !g_cfg.fantomesVue; ecrireIniInt("fantomes", "vue", g_cfg.fantomesVue);
			break;
		case EL_RADAR:
			g_cfg.radar = !g_cfg.radar; ecrireIniInt("fantomes", "radar", g_cfg.radar);
			break;
		case EL_ALERTE_COTE:   // 3.2
			g_cfg.alerteCote = !g_cfg.alerteCote; ecrireIniInt("fantomes", "alerte_cote", g_cfg.alerteCote);
			break;
		case EL_FANTOMES_HAUT:
			g_cfg.fantomesHaut = std::clamp(g_cfg.fantomesHaut + (sens < 0 ? -1 : 1), -10, 10); ecrireIniInt("fantomes", "hauteur", g_cfg.fantomesHaut + 100);
			break;
		case EL_FANTOMES_3D:
			g_cfg.fantomes3d = !g_cfg.fantomes3d; ecrireIniInt("fantomes", "3d", g_cfg.fantomes3d);
			break;
		case EL_FANTOMES_TAILLE:
			g_cfg.fantomesTaille = std::clamp(g_cfg.fantomesTaille + (sens < 0 ? -5 : 5), 70, 140); ecrireIniInt("fantomes", "taille", g_cfg.fantomesTaille);
			break;
		case EL_CHAMP_VIRTUEL: {   // 3.1 : nombre de manches ; le changer recommence le championnat
			int i = 0; while (i < champ::NB_CHOIX - 1 && champ::MANCHES[i] != g_champ.manches) ++i;
			if (champ::MANCHES[i] != g_champ.manches) i = 0;
			const int m = champ::MANCHES[(i + (sens < 0 ? champ::NB_CHOIX - 1 : 1)) % champ::NB_CHOIX];
			if (m > 0) {
				g_champ.demarrer(m, g_cfg.coursePilotes, g_cfg.courseNiveau, static_cast<uint32_t>(GetTickCount64() & 0x7FFFFFFF));
				g_calManche = 0; g_holeshotsChamp = 0;
				if (g_cfg.economie && !g_budgetVerse && BUDGETS[g_budgetChoix] > 0) {   // 3.1 : budget de départ, une fois par championnat
					gagnerCredits(BUDGETS[g_budgetChoix]);
					g_budgetVerse = true;
					char msg[64]; snprintf(msg, sizeof(msg), L("BUDGET DE CHAMPIONNAT : +%d CR", "CHAMPIONSHIP BUDGET: +%d CR"), BUDGETS[g_budgetChoix]);
					afficherMessage(msg, POSITIF, 3500);
				}
				if (!g_cfg.courseVirtuelle) { g_cfg.courseVirtuelle = 1; ecrireIniInt("course", "active", 1); }
				journal("Championnat virtuel : %d manches", m);
			} else g_champ.arreter();
			sauverPortefeuille();
			break;
		}
		case EL_COURSE_ACTIVE:   // 3.1 : pilotes virtuels
			g_cfg.courseVirtuelle = !g_cfg.courseVirtuelle;
			ecrireIniInt("course", "active", g_cfg.courseVirtuelle);
			if (!g_cfg.courseVirtuelle) g_course.arreter();
			break;
		case EL_COURSE_PILOTES:
			g_cfg.coursePilotes = std::clamp(g_cfg.coursePilotes + 2 * (sens >= 0 ? 1 : -1), 4, course::MAX_PILOTES);
			ecrireIniInt("course", "pilotes", g_cfg.coursePilotes);
			recommencerChampionnat(); break;
		case EL_COURSE_NIVEAU:
			g_cfg.courseNiveau = (g_cfg.courseNiveau + (sens >= 0 ? 1 : course::NB_NIVEAUX - 1)) % course::NB_NIVEAUX;
			ecrireIniInt("course", "niveau", g_cfg.courseNiveau);
			recommencerChampionnat(); break;
		case EL_COURSE_TOURS:
			g_cfg.courseTours = std::clamp(g_cfg.courseTours + (sens >= 0 ? 1 : -1), 2, course::MAX_TOURS);
			ecrireIniInt("course", "tours", g_cfg.courseTours); break;
		case EL_COURSE_QUALIF:   // 3.1
			g_cfg.courseQualif = !g_cfg.courseQualif;
			ecrireIniInt("course", "qualif", g_cfg.courseQualif);
			if (g_course.etat() != course::Course::EN_COURSE) g_course.arreter();
			break;
		case EL_COURSE_DEPART:
			g_cfg.courseDepart = !g_cfg.courseDepart;
			ecrireIniInt("course", "depart", g_cfg.courseDepart);
			if (g_course.etat() != course::Course::EN_COURSE) g_course.arreter();
			break;
		case EL_PRESET: {
			const int actuel = prereglageActuel();
			const int suivant = (actuel == NB_PREREGLAGES) ? (sens > 0 ? 0 : NB_PREREGLAGES - 1) : (actuel + sens + NB_PREREGLAGES) % NB_PREREGLAGES;
			appliquerPrereglage(suivant);
			break;
		}
		case EL_ACTIF:
			g_cfg.actif = !g_cfg.actif;
			ecrireIniInt("general", "actif", g_cfg.actif);
			if (!g_cfg.actif) publier(1.0f, 0.0f, 0);
			journal("Mod %s", g_cfg.actif ? "activé" : "désactivé");
			break;
		case EL_THERMIQUE:
			r.thermiqueProgressive = !r.thermiqueProgressive;
			ecrireIniInt("moteur", "thermique_progressive", r.thermiqueProgressive);
			break;
		case EL_STAND:
			g_cfg.modeReparation = (g_cfg.modeReparation + sens + 3) % 3;
			ecrireIniInt("general", "reparation", g_cfg.modeReparation);
			break;
		case EL_MOTEUR: {
			g_cfg.niveauMoteur = (g_cfg.niveauMoteur + sens + 4) % 4;
			r.multiplicateurMoteur = MULT_MOTEUR[g_cfg.niveauMoteur] * facteurUsure(P_PISTON);
			ecrireIniInt("moteur", "niveau", g_cfg.niveauMoteur);
			break;
		}
		case EL_TYPE:
			g_cfg.typeMoteur = (g_cfg.typeMoteur + sens + 3) % 3;
			ecrireIniInt("moteur", "type", g_cfg.typeMoteur);
			appliquerProfil();
			break;
		case EL_PNEUS: {
			g_cfg.niveauPneus = (g_cfg.niveauPneus + sens + 4) % 4;
			r.seuilAtterrissage = SEUIL_PNEUS[g_cfg.niveauPneus];
			appliquerUsurePneus();
			ecrireIniInt("pneus", "niveau", g_cfg.niveauPneus);
			break;
		}
		case EL_FREINS:
			g_cfg.niveauFreins = (g_cfg.niveauFreins + sens + 5) % 5;
			appliquerNiveauFreins();
			if (g_cfg.niveauFreins == FREINS_DESACTIVES) g_freins.reparer();
			ecrireIniInt("freins", "niveau", g_cfg.niveauFreins);
			break;
		case EL_ROUES:   // Bêta 3.2
			g_cfg.niveauRoues = (g_cfg.niveauRoues + sens + 5) % 5;
			appliquerNiveauEntretien();
			ecrireIniInt("roues", "niveau", g_cfg.niveauRoues);
			break;
		case EL_ENTRETIEN:   // Bêta 3.1
			g_cfg.niveauEntretien = (g_cfg.niveauEntretien + sens + 5) % 5;
			appliquerNiveauEntretien();
			ecrireIniInt("entretien", "niveau", g_cfg.niveauEntretien);
			break;
		case EL_CHAINE:
			g_cfg.niveauChaine = (g_cfg.niveauChaine + sens + 5) % 5;
			appliquerNiveauChaine();
			ecrireIniInt("chaine", "niveau", g_cfg.niveauChaine);
			break;
		case EL_EMBRAYAGE:
			g_cfg.niveauEmbrayage = (g_cfg.niveauEmbrayage + sens + 5) % 5;
			appliquerNiveauEmbrayage();
			ecrireIniInt("embrayage", "niveau", g_cfg.niveauEmbrayage);
			break;
		case EL_COURSE:
			g_cfg.modeCourse = !g_cfg.modeCourse;
			ecrireIniInt("general", "mode_course", g_cfg.modeCourse);
			break;
		case EL_DUREE:
			g_cfg.dureeReparation = (g_cfg.dureeReparation + sens + 5) % 5;
			ecrireIniInt("general", "duree_reparation", g_cfg.dureeReparation);
			break;
		case EL_PILOTE:   // 3.0 RC7
			g_niveauPilote = (g_niveauPilote + sens + 4) % 4;
			g_pilote.intensite = INTENSITE_PILOTE[g_niveauPilote];
			sauverPilote();
			journal("Pilote : niveau %d", g_niveauPilote);
			break;
		case EL_MEDECIN:   // 3.0 RC7
			if (sens < 0) break;
			soignerPilote();
			break;
		case EL_COACH:   // 3.2 : coach
			g_cfg.coach = !g_cfg.coach; ecrireIniInt("coach", "actif", g_cfg.coach);
#ifdef _WIN32
			if (!g_cfg.coach) voix::taire();
#endif
			break;
		case EL_COACH_VOIX:
			g_cfg.coachVoix = !g_cfg.coachVoix; ecrireIniInt("coach", "voix", g_cfg.coachVoix);
#ifdef _WIN32
			if (!g_cfg.coachVoix) voix::taire();
#endif
			break;
		case EL_COACH_VOLUME:
			g_cfg.coachVolume = std::clamp(g_cfg.coachVolume + (sens < 0 ? -10 : 10), 0, 100); ecrireIniInt("coach", "volume", g_cfg.coachVolume);
			break;
		case EL_COACH_SEUIL: {
			static const int S[6] = {5, 10, 15, 20, 30, 50};
			int k = 0; while (k < 5 && S[k] < g_cfg.coachSeuil) ++k;
			k = std::clamp(k + (sens < 0 ? -1 : 1), 0, 5);
			g_cfg.coachSeuil = S[k]; ecrireIniInt("coach", "seuil", g_cfg.coachSeuil);
			break;
		}
		case EL_COACH_TOUCHE:
			g_capture = e;
			break;
		case EL_COACH_TEST: {
			const bool voixAvant = g_cfg.coachVoix; g_cfg.coachVoix = 1;
			direCoach(L("Bonjour, je suis ton coach. Virage 4, tu freines trop tôt, 3 dixièmes.", "Hello, I am your coach. Turn 4, you brake too early, 3 tenths."));
			g_cfg.coachVoix = voixAvant;
			bandeauCoach(L("Virage 4 : tu freines trop tôt", "Turn 4: you brake too early"), L("3 dixièmes perdus · freine 12 m plus tard (essai)", "3 tenths lost · brake 12 m later (test)"), ACCENT);
			break;
		}
		case EL_COACH_VIRAGES:
			if (reperesVirages()) { sauverCoach(); afficherMessage(L("VIRAGES REPÉRÉS", "TURNS FOUND"), POSITIF, 2500); }
			else afficherMessage(L("IL FAUT 3 TOURS GARDÉS SUR CETTE PISTE", "3 KEPT LAPS NEEDED ON THIS TRACK"), ATTENTION, 3000);
			break;
		case EL_GUERISON:   // 3.1 : Arcade / Réaliste / Hardcore ; le temps restant des blessures suit
			g_pilote.changerMode((g_pilote.mode() + sens + pilote::NB_MODES) % pilote::NB_MODES);
			sauverPilote();
			journal("Pilote : guérison %d", g_pilote.mode());
			break;
		case EL_CONDITION: break;   // suit la carrière : rien à changer
		case EL_ECONOMIE:
			g_cfg.economie = !g_cfg.economie;
			ecrireIniInt("general", "economie", g_cfg.economie);
			journal("Économie %s (%d crédits)", g_cfg.economie ? "activée" : "désactivée", g_credits);
			break;
		case EL_PERF_QUALITE:   // 3.1
			g_cfg.perfQualite = !g_cfg.perfQualite;
			ecrireIniInt("atelier", "performances_qualite", g_cfg.perfQualite);
			break;
		case EL_CONSERVER:
			g_cfg.usureConservee = !g_cfg.usureConservee;
			ecrireIniInt("general", "usure_conservee", g_cfg.usureConservee);
			sauverMoto();
			break;
		case EL_AXE_FREIN:
			g_cfg.axeFrein = (g_cfg.axeFrein + sens + 6) % 6;
			ecrireIniInt("freins", "axe", g_cfg.axeFrein);
			break;
		case EL_EFFETS_COMMANDES:
			g_cfg.effetsCommandes = !g_cfg.effetsCommandes;
			ecrireIniInt("general", "effets_commandes", g_cfg.effetsCommandes);
			if (!g_cfg.effetsCommandes) {
				AcquireSRWLockExclusive(&g_verrou);
				g_etatPublie.base.facteurGaz = g_etatPublie.facteurFrein = 1.0f;
				g_etatPublie.base.decalageDirection = 0.0f;
				ReleaseSRWLockExclusive(&g_verrou);
			}
			break;
		case EL_EFFETS_EN_LIGNE:   // 3.0
			g_cfg.effetsEnLigne = !g_cfg.effetsEnLigne;
			ecrireIniInt("general", "effets_en_ligne", g_cfg.effetsEnLigne);
			journal("Casse sur les commandes en ligne : %s", g_cfg.effetsEnLigne ? "oui" : "non");
			break;
		case EL_PONT:
			g_cfg.pontActif = !g_cfg.pontActif;
			ecrireIniInt("general", "pont", g_cfg.pontActif);
			if (g_cfg.pontActif) {
				ouvrirPont();
				ecrirePont(g_tempsJeu, 0.0f);
			} else invaliderPont();
			break;
		case EL_VIBRATIONS:
			g_cfg.vibrations = (g_cfg.vibrations + sens + 3) % 3;
			ecrireIniInt("general", "vibrations", g_cfg.vibrations);
			break;
		case EL_SONS:
			g_cfg.sons = (g_cfg.sons + sens + 3) % 3;
			ecrireIniInt("general", "sons", g_cfg.sons);
			appliquerVolume();
			jouerSon(SON_CREVAISON);   // pour entendre le volume choisi
			break;
		case EL_FUMEE:
			g_cfg.fumee = !g_cfg.fumee;
			ecrireIniInt("general", "fumee", g_cfg.fumee);
			break;
		case EL_ALERTES:
			g_cfg.alertes = !g_cfg.alertes;
			ecrireIniInt("general", "alertes", g_cfg.alertes);
			if (g_cfg.alertes) jouerSon(SON_ALERTE);
			break;
		case EL_CHUTES:
			g_cfg.chutes = (g_cfg.chutes + sens + 3) % 3;
			appliquerChutes();
			ecrireIniInt("general", "chutes", g_cfg.chutes);
			break;
		case EL_TERRAIN: {   // 3.0 RC6 : Auto, puis chaque terrain ; retenu pour cette piste
			g_terrainChoix = (g_terrainChoix + sens + NB_TERRAINS + 1) % (NB_TERRAINS + 1);
			majTerrain();
			char cle[128]; clePiste(cle, sizeof(cle));
			ecrireIniInt("terrains", cle, g_terrainChoix);
			break;
		}
		case EL_TOUCHE_REPARATION:
		case EL_TOUCHE_MENU:
		case EL_TOUCHE_LUNETTES:
		case EL_TOUCHE_FICHE:   // 3.8
		case EL_TOUCHE_SOIN:    // 3.0 RC7
			g_capture = e;
			break;
		case EL_BOUTON_LUNETTES:
			g_cfg.boutonLunettes = (g_cfg.boutonLunettes + sens + NB_BOUTONS_MANETTE) % NB_BOUTONS_MANETTE;
			ecrireIniInt("touches", "lunettes_bouton", g_cfg.boutonLunettes);
			break;
		case EL_LUNETTES:
			g_cfg.lunettes = (g_cfg.lunettes + sens + 3) % 3;
			g_chocs.reglages.lunettes = g_cfg.lunettes;
			if (g_cfg.lunettes == 0) g_chocs.nouvellesLunettes();
			ecrireIniInt("general", "lunettes", g_cfg.lunettes);
			break;
		case EL_AXE: changerAxe(sens); break;
		case EL_TEST:
			g_cfg.touchesTest = !g_cfg.touchesTest;
			ecrireIniInt("general", "touches_test", g_cfg.touchesTest);
			break;
		case EL_VITESSE_VOYANTS: g_cfg.vitesseVoyants = !g_cfg.vitesseVoyants; ecrireIniInt("interface", "vitesse_voyants", g_cfg.vitesseVoyants); break;   // 3.1
		case EL_VOY_CHIFFRES: g_cfg.voyChiffres = !g_cfg.voyChiffres; ecrireIniInt("interface", "voyants_chiffres", g_cfg.voyChiffres); break;
		case EL_VOY_CACHER: g_cfg.voyCacher = !g_cfg.voyCacher; ecrireIniInt("interface", "voyants_cacher", g_cfg.voyCacher); break;
		case EL_HUD_UNIQUE: g_cfg.hudUnique = (g_cfg.hudUnique + (sens < 0 ? 3 : 1)) % 4; ecrireIniInt("interface", "hud_unique", g_cfg.hudUnique); break;   // Bêta 3.5
		case EL_OMBRE: g_cfg.ombreTextes = (g_cfg.ombreTextes + sens + 3) % 3; ecrireIniInt("interface", "ombre_textes", g_cfg.ombreTextes); break;   // Bêta 3.6
		case EL_WIDGET:
			g_cfg.afficherWidget = !g_cfg.afficherWidget;
			ecrireIniInt("general", "afficher_hud", g_cfg.afficherWidget);
			break;
		case EL_TAILLE:
			g_cfg.taille = std::clamp(g_cfg.taille + sens, 0, 4);
			sauverDispositionHud();
			break;
		case EL_OPACITE:
			g_cfg.opacite = std::clamp(g_cfg.opacite + sens, 0, 10);
			sauverDispositionHud();
			break;
		// Bêta 3.2
		case EL_DETAILS_MECA: g_cfg.detailsMeca = !g_cfg.detailsMeca; ecrireIniInt("hud", "details_mecanique", g_cfg.detailsMeca); break;
		case EL_SON_POT: g_cfg.sonPot = !g_cfg.sonPot; ecrireIniInt("general", "son_echappement", g_cfg.sonPot); if (g_cfg.sonPot) jouerSon(SON_POT); break;
		case EL_BIP_DANGER: g_cfg.bipDanger = !g_cfg.bipDanger; ecrireIniInt("general", "bip_casse_imminente", g_cfg.bipDanger); if (g_cfg.bipDanger) jouerSon(SON_ALERTE); break;
		case EL_ENTRETIEN_CHAINE: if (sens >= 0) entretenirChaine(); break;   // 3.1
		case EL_PRESSION_AV: reglerPression(0, sens); break;   // 3.1
		case EL_PRESSION_AR: reglerPression(1, sens); break;
		case EL_MECANO: changerMecano(sens); break;
		case EL_CARNET: if (sens >= 0) exporterCarnet(); break;   // 3.1
		case EL_SPONSOR_0: case EL_SPONSOR_0 + 1: case EL_SPONSOR_0 + 2: {   // 3.1 : accepter / abandonner un contrat
			int o[sponsors::NB_OFFRES]; sponsors::offres(g_saison.numero, o);
			const int t = o[e - EL_SPONSOR_0];
			if (g_sponsor.c.type == t) {
				if (sens < 0) { g_sponsor.abandonner(); afficherMessage(L("CONTRAT ABANDONNÉ", "CONTRACT DROPPED"), ATTENTION, 3000); journal("Sponsor : contrat abandonné"); }
				else afficherMessage(L("CONTRAT EN COURS (FLÈCHE GAUCHE = ABANDONNER)", "CONTRACT RUNNING (LEFT ARROW = DROP)"), SECONDAIRE, 3000);
			} else if (g_sponsor.c.actif()) afficherMessage(L("UN SEUL CONTRAT À LA FOIS", "ONE CONTRACT AT A TIME"), ATTENTION, 3000);
			else if (sens >= 0 && g_sponsor.accepter(t)) { afficherMessage(L("CONTRAT SIGNÉ", "CONTRACT SIGNED"), POSITIF, 3000); journal("Sponsor : contrat %s signé", sponsors::MODELES[t].marque); }
			sauverPortefeuille();
			break;
		}
		case EL_EQUIPE_0: case EL_EQUIPE_0 + 1: case EL_EQUIPE_0 + 2: case EL_EQUIPE_0 + 3: case EL_EQUIPE_0 + 4: {   // 3.1 : contrat d'équipe
			const int i = e - EL_EQUIPE_0;
			const equipes::Equipe& q = equipes::EQUIPES[i];
			if (g_equipe.c.equipe == i) {
				if (sens < 0 && !(g_champ.enCours() && g_champ.courue > 0)) { g_equipe.quitter(); afficherMessage(L("CONTRAT D'ÉQUIPE RÉSILIÉ", "TEAM CONTRACT ENDED"), ATTENTION, 3000); journal("Équipe : contrat %s résilié", q.nom); }
				else if (sens < 0) afficherMessage(L("PAS EN PLEIN CHAMPIONNAT", "NOT IN THE MIDDLE OF A CHAMPIONSHIP"), ATTENTION, 3000);
				else afficherMessage(L("C'EST TON ÉQUIPE (FLÈCHE GAUCHE = RÉSILIER)", "THIS IS YOUR TEAM (LEFT ARROW = LEAVE)"), SECONDAIRE, 3000);
			} else if (sens < 0) break;
			else if (g_champ.enCours() && g_champ.courue > 0) afficherMessage(L("ON CHANGE D'ÉQUIPE ENTRE DEUX CHAMPIONNATS", "TEAMS CHANGE BETWEEN CHAMPIONSHIPS"), ATTENTION, 3500);
			else if (!g_equipe.accessible(i)) {
				char m[80]; snprintf(m, sizeof(m), L("RÉPUTATION %d / 5 REQUISE", "REPUTATION %d / 5 NEEDED"), q.etoiles);
				afficherMessage(m, ATTENTION, 3000);
			} else if (g_equipe.signer(i)) {
				char m[80]; snprintf(m, sizeof(m), L("SIGNÉ CHEZ %s !", "SIGNED WITH %s!"), q.nom);
				afficherMessage(m, POSITIF, 3500); journal("Équipe : contrat signé avec %s", q.nom);
			}
			sauverPortefeuille();
			break;
		}
		case EL_PALM_EXPORT: if (sens >= 0) exporterPalmares(); break;   // 3.1
		case EL_LIGNE_ACTIF:   // 3.2
			chargerLigne();
			g_chLigne.actif = !g_chLigne.actif; sauverLigne();
			journal("Championnat en ligne %s", g_chLigne.actif ? "activé" : "coupé");
			break;
		case EL_LIGNE_MANCHES: {   // 3.2 : 0 = sans fin, sinon 2 à 20 (jamais moins que les manches déjà courues)
			chargerLigne();
			int m = g_chLigne.prevues;
			m = m == 0 ? (sens > 0 ? 2 : 20) : m + sens;
			if (m < 2 || m > 20) m = 0;
			if (m != 0 && m < g_chLigne.courues) m = sens > 0 ? g_chLigne.courues : 0;
			g_chLigne.prevues = m; sauverLigne();
			break;
		}
		case EL_LIGNE_NOUVEAU: {   // 3.2 : deux appuis pour effacer
			if (sens < 0) break;
			chargerLigne();
			const ULONGLONG mt = GetTickCount64();
			if (g_confirmeNouveauLigne == 0 || mt > g_confirmeNouveauLigne) {
				g_confirmeNouveauLigne = mt + 4000;
				afficherMessage(L("APPUIE ENCORE : LES POINTS SERONT EFFACÉS", "PRESS AGAIN: POINTS WILL BE ERASED"), ATTENTION, 4000);
				break;
			}
			g_confirmeNouveauLigne = 0;
			g_chLigne.nouveau(g_chLigne.prevues); sauverLigne();
			afficherMessage(L("NOUVEAU CHAMPIONNAT EN LIGNE", "NEW ONLINE CHAMPIONSHIP"), POSITIF, 2500);
			journal("Championnat en ligne : nouveau (%d manches)", g_chLigne.prevues);
			break;
		}
		case EL_CODE_COPIER: {   // 3.2
			if (sens < 0) break;
			int v[ligne::NB_REGLES]; reglesActuelles(v);
			char code[32]; ligne::ecrireCode(v, code, sizeof(code));
			const bool ok = copierPressePapiers(code);
			char m[80]; snprintf(m, sizeof(m), ok ? L("CODE COPIÉ : %s", "CODE COPIED: %s") : L("CODE : %s", "CODE: %s"), code);
			afficherMessage(m, ok ? POSITIF : ATTENTION, 5000);
			journal("Code de règles : %s%s", code, ok ? " (copié)" : " (presse-papiers indisponible)");
			break;
		}
		case EL_CODE_COLLER: {   // 3.2
			if (sens < 0) break;
			char t[256]; int v[ligne::NB_REGLES];
			if (!lirePressePapiers(t, sizeof(t)) || !ligne::lireCode(t, v)) {
				afficherMessage(L("PAS DE CODE VALABLE (COPIE LE CODE RT1-...)", "NO VALID CODE (COPY THE RT1-... CODE)"), NEGATIF, 3500);
				break;
			}
			appliquerRegles(v);
			char code[32]; ligne::ecrireCode(v, code, sizeof(code));
			afficherMessage(L("RÈGLES DE TON AMI APPLIQUÉES", "YOUR FRIEND'S RULES APPLIED"), POSITIF, 3000);
			journal("Code de règles appliqué : %s", code);
			break;
		}
		case EL_QUALITE:   // 3.0 RC6 : + occasion ; 3.1 : + compétition, et toutes les pièces du catalogue reprennent ce choix
			g_cfg.qualite = (g_cfg.qualite + sens + NB_QUALITES) % NB_QUALITES; ecrireIniInt("atelier", "pieces_renforcees", g_cfg.qualite);
			for (int i = 0; i < NB_PIECES; ++i) {
				if (g_qualitePiece[i] < 0) continue;
				g_qualitePiece[i] = -1;
				char k[16]; snprintf(k, sizeof(k), "qualite_p%02d", i); ecrireIni("atelier", k, nullptr);
			}
			break;
		case EL_BUDGET: {
			static const int BUDGETS[] = {0, 500, 1000, 2000, 3000, 5000, 10000, 20000};
			int i = 0; while (i < 7 && BUDGETS[i] != g_saison.budget) ++i;
			if (BUDGETS[i] != g_saison.budget) i = 0;
			g_saison.budget = BUDGETS[(i + sens + 8) % 8];
			g_budgetSignale = false;
			sauverPortefeuille();
			break;
		}
		case EL_CHAMPIONNAT: {   // 3.0 RC6 : nombre de manches ; changer le nombre recommence le championnat
			static const int MANCHES[] = {0, 4, 6, 8, 10, 12, 20};
			int i = 0; while (i < 6 && MANCHES[i] != g_saison.manches) ++i;
			if (MANCHES[i] != g_saison.manches) i = 0;
			g_saison.manches = MANCHES[(i + sens + 7) % 7];
			g_saison.courues = g_saison.points = g_saison.victoires = g_saison.podiums = 0;
			sauverPortefeuille();
			if (g_saison.manches > 0) journal("Championnat : %d manches", g_saison.manches);
			break;
		}
		// Bêta 3.4 : carburant
		case EL_CARB_ACTIF: g_cfg.carbActif = !g_cfg.carbActif; ecrireIniInt("carburant", "actif", g_cfg.carbActif); g_alerteCarb = 0; break;
		case EL_CARB_PRIX:
			g_cfg.prixLitre = (g_cfg.prixLitre + sens + 9) % 9;
			ecrireIniInt("carburant", "prix_niveau", g_cfg.prixLitre);
			break;
		case EL_CARB_ACHAT: {
			if (sens < 0) break;
			const int prix = LITRES_ACHAT_STOCK * PRIX_LITRE[std::clamp(g_cfg.prixLitre, 0, 8)];
			if (!g_cfg.economie) { afficherMessage(L("ÉCONOMIE DÉSACTIVÉE (ONGLET CASSE)", "ECONOMY OFF (DAMAGE TAB)"), SECONDAIRE, 2500); break; }
			if (g_credits < prix) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); break; }
			g_credits -= prix; g_stockCarburant += LITRES_ACHAT_STOCK;
			g_saison.depenses += prix; g_saison.carburant += prix;
			sauverPortefeuille();
			journal("Achat carburant : %d L en stock (%d crédits)", LITRES_ACHAT_STOCK, prix);
			break;
		}
		case EL_HUILE_ACHAT:
			if (sens < 0 || typeMoteurEffectif() != MOTEUR_2T) break;
			if (!g_cfg.economie) { afficherMessage(L("ÉCONOMIE DÉSACTIVÉE (ONGLET CASSE)", "ECONOMY OFF (DAMAGE TAB)"), SECONDAIRE, 2500); break; }
			if (g_credits < PRIX_HUILE_2T) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); break; }
			g_credits -= PRIX_HUILE_2T; g_stockHuile2T += 1.0f;
			g_saison.depenses += PRIX_HUILE_2T; g_saison.carburant += PRIX_HUILE_2T;
			sauverPortefeuille();
			break;
		case EL_VIDANGE:
			if (sens < 0 || typeMoteurEffectif() != MOTEUR_4T) break;
			if (g_cfg.economie) {
				if (g_credits < PRIX_VIDANGE_4T) { afficherMessage(L("PAS ASSEZ DE CRÉDITS", "NOT ENOUGH CREDITS"), NEGATIF, 2500); break; }
				g_credits -= PRIX_VIDANGE_4T;
				noterDepense(L("Vidange moteur", "Engine oil change"), PRIX_VIDANGE_4T, false);
				sauverPortefeuille();
			} else noterDepense(L("Vidange moteur", "Engine oil change"), 0, false);
			g_huile4T.vidanger();
			afficherMessage(L("VIDANGE FAITE", "OIL CHANGED"), POSITIF, 2000);
			journal("Vidange 4T faite");
			break;
		case EL_RAPPORT_BUG:   // 3.0 RC6
			if (sens < 0) break;
			creerRapportBug();
			break;
		case EL_NOUVELLE_SAISON:
			if (sens < 0) break;
			g_saison.nouvelle(); g_budgetSignale = false;
			payerMecanoSaison();   // 3.1
			sauverPortefeuille();
			afficherMessage(L("NOUVELLE SAISON", "NEW SEASON"), POSITIF, 2000);
			journal("Saison %d commencée", g_saison.numero);
			break;
		case EL_LANGUE: {
			// Cycle : Auto -> FR -> EN -> ES -> IT -> DE -> PT -> Auto.
			const int courant = g_cfg.langueAuto ? NB_LANGUES : g_langue;
			const int suivant = (courant + sens + NB_LANGUES + 1) % (NB_LANGUES + 1);
			g_cfg.langueAuto = (suivant == NB_LANGUES);
			if (g_cfg.langueAuto) g_langue = langueDeWindows(GetUserDefaultUILanguage() & 0x3FF);
			else g_langue = suivant;
			ecrireIniInt("interface", "langue_auto", g_cfg.langueAuto);
			ecrireIniInt("general", "langue", g_langue);
			Lab_SetLangue(g_langue);
			break;
		}
		case EL_ENGINE_VISIBLE: g_cfg.engineVisible = !g_cfg.engineVisible; sauverDispositionHud(); break;
		case EL_RIDE_VISIBLE: g_cfg.rideVisible = !g_cfg.rideVisible; sauverDispositionHud(); break;
		case EL_ALERT_VISIBLE: g_cfg.alertVisible = !g_cfg.alertVisible; sauverDispositionHud(); break;
		case EL_RIDE_RAPPORT: g_cfg.rideRapport = !g_cfg.rideRapport; sauverDispositionHud(); break;
		case EL_RIDE_SIZE: g_cfg.rideSize = std::clamp(g_cfg.rideSize + sens, 0, 4); sauverDispositionHud(); break;
		case EL_ALERT_SIZE: g_cfg.alertSize = std::clamp(g_cfg.alertSize + sens, 0, 4); sauverDispositionHud(); break;
		case EL_RIDE_OPACITY: g_cfg.rideOpacity = std::clamp(g_cfg.rideOpacity + sens, 0, 10); sauverDispositionHud(); break;
		case EL_ALERT_OPACITY: g_cfg.alertOpacity = std::clamp(g_cfg.alertOpacity + sens, 0, 10); sauverDispositionHud(); break;
		case EL_ACCENT_R: case EL_ACCENT_G: case EL_ACCENT_B: {
			const int shift = 8 * (e - EL_ACCENT_R);
			const int old = int((g_cfg.accentPersonnalise >> shift) & 255UL);
			const unsigned long v = static_cast<unsigned long>(std::clamp(old + sens * 15, 0, 255));
			g_cfg.accentPersonnalise = 0xFF000000UL | (g_cfg.accentPersonnalise & (0x00FFFFFFUL & ~(255UL << shift))) | (v << shift);
			g_cfg.theme = 5; appliquerTheme(5, g_cfg.accentPersonnalise);
			char hex[16]; snprintf(hex, sizeof(hex), "0x%08lX", g_cfg.accentPersonnalise);
			ecrireIni("interface", "accent_abgr", hex); ecrireIniInt("interface", "theme", 5);
			break;
		}
		case EL_THEME:
			g_cfg.theme = (g_cfg.theme + sens + 6) % 6;
			appliquerTheme(g_cfg.theme, g_cfg.accentPersonnalise);
			ecrireIniInt("interface", "theme", g_cfg.theme);
			break;
		case EL_REPARER:
			if (g_cfg.economie) achatRapide();   // les réparations s'achètent
			else if (reparationManuelleAutorisee()) reparerMaintenant("menu");
			else afficherMessage(g_cfg.modeCourse ? L("MODE COURSE : AU STAND", "RACE MODE: PITS ONLY")
			                                      : L("RÉPARATION AU STAND", "REPAIR IN THE PITS"), ATTENTION, 2500);
			break;
		case EL_FERMER: g_menuOuvert = false; g_capture = -1; break;
		default:
			if (estPiece(e)) {   // 3.1 : catalogue. Entrée / clic au centre = acheter ; flèches / bords = qualité
				const int i = e - EL_PIECE_0;
				if (sens == ACHETER) acheterPiece(i);
				else if (BITS_PIECES[i] == P_LIQUIDE) afficherMessage(L("QUALITÉ UNIQUE", "ONE QUALITY ONLY"), SECONDAIRE, 1500);
				else {
					g_qualitePiece[i] = (qualitePour(BITS_PIECES[i]) + sens + NB_QUALITES) % NB_QUALITES;
					char k[16]; snprintf(k, sizeof(k), "qualite_p%02d", i); ecrireIniInt("atelier", k, g_qualitePiece[i]);
				}
			}
			// SetupPilot : si sa fiche ou sa page de valeurs s'ouvre, le menu se ferme pour la laisser voir
			if (estSusp(e) && Lab_MenuAct(e - EL_SUSP_0, sens)) { g_menuOuvert = false; g_capture = -1; }
			break;
		}
	}

	const char* ouiNon(bool v) { return v ? L("Oui", "Yes") : L("Non", "No"); }

	// Libellé, valeur et couleur de la valeur d'une ligne
	void texteElement(int e, const char*& libelle, char* valeur, size_t taille, unsigned long& couleur)
	{
		couleur = PRIMAIRE;
		valeur[0] = '\0';
		if (estFavoriLigne(e) && e - EL_FAV_0 < g_nbFavoris) { texteElement(g_favoris[e - EL_FAV_0], libelle, valeur, taille, couleur); return; }   // 3.1
		if (e == EL_PROFIL) {
			const int p = profilActuel();
			libelle = L("Profil de jeu", "Game profile");
			snprintf(valeur, taille, "%s", p < 0 ? L("Personnalisé", "Custom") : N(NOMS_PROFILS, p));
			return;
		}
		if (e >= EL_VOY_0 && e <= EL_VOY_DERNIER) {   // 3.1
			libelle = N(NOMS_VOYANTS, e - EL_VOY_0);
			snprintf(valeur, taille, "%s", ouiNon(voyantAffiche(e - EL_VOY_0)));
			if (!voyantAffiche(e - EL_VOY_0)) couleur = SECONDAIRE;
			return;
		}
		switch (e) {
		case EL_A4_OBJECTIF:
			libelle = L("Objectif", "Goal");
			snprintf(valeur, taille, "%s", nomObjectifA4(g_objectifA4)); break;
		case EL_A4_CIBLE:
			libelle = L("Cible", "Target");
			snprintf(valeur, taille, "%d %s", g_ciblesA4[g_objectifA4], uniteA4(g_objectifA4)); break;
		case EL_A4_GAIN:
			libelle = L("Récompense (crédits)", "Reward (credits)");
			snprintf(valeur, taille, "%d", g_gainsA4[g_objectifA4]); break;
		case EL_A4_BARRE:
			libelle = L("Barre de carrière", "Career progress bar");
			snprintf(valeur, taille, "%s", ouiNon(g_barreA4)); break;
		case EL_A4_DETAILS:
			libelle = L("Détails objectif HUD", "HUD goal details");
			snprintf(valeur, taille, "%s", ouiNon(g_detailsObjectifHud)); break;
		case EL_A4_NOTIF:
			libelle = L("Durée des notifications", "Notification duration");
			if (g_notificationA4) snprintf(valeur, taille, "%d s", g_notificationA4);
			else snprintf(valeur, taille, "%s", L("Désactivé", "Off"));
			break;
		case EL_CHAMP_BUDGET:   // 3.1
			libelle = L("Budget de départ", "Starting budget");
			if (!BUDGETS[g_budgetChoix]) { snprintf(valeur, taille, "%s", L("Aucun", "None")); couleur = MUET; }
			else { snprintf(valeur, taille, "%d cr", BUDGETS[g_budgetChoix]); couleur = g_cfg.economie ? (g_budgetVerse ? SECONDAIRE : POSITIF) : MUET; }
			break;
		case EL_CAL_MODE:   // 3.1
			libelle = L("Calendrier", "Calendar");
			snprintf(valeur, taille, "%s", g_cal.pistes ? L("Mes pistes", "My tracks") : L("Libre (toute piste)", "Free (any track)"));
			couleur = g_cal.pistes ? ACCENT : PRIMAIRE;
			break;
		case EL_CAL_MANCHE:
			libelle = L("Manche à régler", "Round to set");
			g_calManche = std::clamp(g_calManche, 0, std::max(0, std::min(g_champ.manches, calendrier::MAX_MANCHES) - 1));
			snprintf(valeur, taille, "%d / %d", g_calManche + 1, g_champ.manches);
			break;
		case EL_CAL_PISTE:
			libelle = L("Piste de cette manche", "Track for this round");
			snprintf(valeur, taille, "%.40s", g_cal.pour(g_calManche)[0] ? g_cal.pour(g_calManche) : L("N'importe laquelle", "Any track"));
			couleur = g_calManche < g_champ.courue ? MUET : g_cal.pour(g_calManche)[0] ? PRIMAIRE : SECONDAIRE;
			break;
		case EL_CAL_HASARD:
			libelle = L("Remplir au hasard", "Fill at random");
			snprintf(valeur, taille, L("%d piste(s)", "%d track(s)"), static_cast<int>(g_pistes.size()));
			break;
		case EL_POINT_DEPART: {   // 3.1
			libelle = L("Point de départ (piste)", "Start point (track)");
			if (!g_pointDepart.posee) { snprintf(valeur, taille, "%s", L("Poser ici", "Place here")); couleur = SECONDAIRE; }
			else if (g_enPiste && g_posPiste >= 0.0f) {
				if (g_pointDepart.dedans(g_posX, g_posZ)) { snprintf(valeur, taille, "%s", L("Tu es dessus", "You are on it")); couleur = POSITIF; }
				else { snprintf(valeur, taille, L("Posé (%.0f m)", "Placed (%.0f m)"), g_pointDepart.devant(g_posPiste, g_event.m_fTrackLength)); couleur = POSITIF; }
			} else { snprintf(valeur, taille, "%s", L("Posé", "Placed")); couleur = POSITIF; }
			break;
		}
		case EL_FANTOMES:   // 3.1
			libelle = L("Fantômes des pilotes", "Rider ghosts");
			if (!g_trajet.pret()) { snprintf(valeur, taille, "%s", g_cfg.fantomes ? L("Oui (1 tour à faire)", "Yes (ride 1 lap)") : L("Non", "No")); couleur = g_cfg.fantomes ? ATTENTION : MUET; }
			else if (!g_cfg.fantomes) snprintf(valeur, taille, "%s", ouiNon(false));
			else { snprintf(valeur, taille, L("Oui (%d tour(s) sur %d)", "Yes (%d lap(s) of %d)"), g_tours.nombre(), fantomes::Bibliotheque::MAX); couleur = POSITIF; }
			break;
		case EL_FANTOMES_DIST:
			libelle = L("Distance d'affichage", "View distance");
			snprintf(valeur, taille, "%d m", g_cfg.fantomesDist);
			break;
		case EL_FANTOMES_VUE:
			libelle = L("Ta caméra", "Your camera");
			snprintf(valeur, taille, "%s", g_cfg.fantomesVue ? L("Casque", "Helmet") : L("Derrière la moto", "Behind the bike"));
			break;
		case EL_FANTOMES_HAUT:
			libelle = L("Hauteur à l'écran", "Height on screen");
			snprintf(valeur, taille, "%+d", g_cfg.fantomesHaut);
			break;
		case EL_FANTOMES_3D: {
			libelle = L("Fantômes en 3D (test)", "3D ghosts (test)");
			bool vu = false;
#ifdef _WIN32
			float V[16], P[16]; int var = 0; unsigned long long age = 0;
			vu = rgl::installe() && rgl::camera(V, P, var, age) && age < 1000;
#endif
			snprintf(valeur, taille, "%s", !g_cfg.fantomes3d ? L("Non", "No") : vu ? L("Oui (caméra trouvée)", "Yes (camera found)") : L("Oui", "Yes"));
			if (g_cfg.fantomes3d) couleur = vu ? POSITIF : ATTENTION;
			break;
		}
		case EL_FANTOMES_TAILLE:
			libelle = L("Taille des pilotes", "Rider size");
			snprintf(valeur, taille, "%d %%", g_cfg.fantomesTaille);
			break;
		case EL_RADAR:
			libelle = L("Radar", "Radar");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.radar)); if (g_cfg.radar) couleur = POSITIF;
			break;
		case EL_ALERTE_COTE:   // 3.2
			libelle = L("Alerte pilote à côté", "Rider-beside alert");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.alerteCote)); if (g_cfg.alerteCote) couleur = POSITIF;
			break;
		case EL_RECOMMENCER: {   // 3.1
			const course::Course::Etat e = g_course.etat();
			const bool enCours = e == course::Course::QUALIF || e == course::Course::GRILLE || e == course::Course::EN_COURSE || e == course::Course::REFERENCE;
			libelle = enCours ? L("Recommencer la course", "Restart the race") : L("Lancer la course", "Start the race");
			snprintf(valeur, taille, "%s", !g_enPiste ? L("En piste", "On track") : enCours ? L("Recommencer", "Restart") : L("Lancer", "Start"));
			couleur = g_enPiste && !enLigne() ? ACCENT : MUET;
			break;
		}
		case EL_ZONE: {   // 3.1
			libelle = L("Zone de réparation (piste)", "Repair zone (track)");
			if (!g_zone.posee) { snprintf(valeur, taille, "%s", L("Poser ici", "Place here")); couleur = SECONDAIRE; }
			else if (g_enPiste && g_posPiste >= 0.0f) {
				const float e = g_zone.ecart(g_posX, g_posZ);
				if (e <= zone::RAYON) { snprintf(valeur, taille, "%s", L("Tu es dedans", "You are in it")); couleur = POSITIF; }
				else { snprintf(valeur, taille, L("Posée (%.0f m)", "Placed (%.0f m)"), g_zone.devant(g_posPiste, g_event.m_fTrackLength)); couleur = POSITIF; }
			} else { snprintf(valeur, taille, "%s", L("Posée", "Placed")); couleur = POSITIF; }
			break;
		}
		case EL_CHAMP_VIRTUEL:   // 3.1
			libelle = L("Championnat (manches)", "Championship (rounds)");
			if (!g_champ.actif()) { snprintf(valeur, taille, "%s", L("Non", "No")); couleur = MUET; }
			else if (g_champ.fini()) { snprintf(valeur, taille, L("Fini : %de", "Done: P%d"), g_champ.rangJoueur()); couleur = POSITIF; }
			else { snprintf(valeur, taille, L("Manche %d / %d", "Round %d / %d"), g_champ.courue + 1, g_champ.manches); couleur = ACCENT; }
			break;
		case EL_COURSE_ACTIVE:   // 3.1
			libelle = L("Course contre des pilotes virtuels", "Race against virtual riders");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.courseVirtuelle));
			if (g_cfg.courseVirtuelle) couleur = POSITIF;
			break;
		case EL_COURSE_PILOTES: libelle = L("Nombre de pilotes", "Number of riders"); snprintf(valeur, taille, "%d", g_cfg.coursePilotes); break;
		case EL_COURSE_NIVEAU: {
			static const char* const NIV[2][course::NB_NIVEAUX] = {{"Amateur", "Pro", "Élite"}, {"Amateur", "Pro", "Elite"}};
			libelle = L("Niveau", "Level"); snprintf(valeur, taille, "%s", N(NIV, g_cfg.courseNiveau)); break;
		}
		case EL_COURSE_TOURS: libelle = L("Tours de course", "Race laps"); snprintf(valeur, taille, "%d", g_cfg.courseTours); break;
		case EL_COURSE_QUALIF: libelle = L("Qualifications (1 tour chrono)", "Qualifying (1 timed lap)"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.courseQualif)); if (g_cfg.courseQualif) couleur = POSITIF; break;   // 3.1
		case EL_COURSE_DEPART: libelle = L("Départ", "Start"); snprintf(valeur, taille, "%s", g_cfg.courseDepart ? L("Arrêté (15 / 5)", "Standing (15 / 5)") : L("Lancé", "Rolling")); break;
		case EL_PRESET: {
			libelle = L("Préréglage", "Preset");
			const int p = prereglageActuel();
			snprintf(valeur, taille, "%s", N(NOMS_PREREGLAGES, p));
			couleur = p == 3 ? SECONDAIRE : ACCENT;
			break;
		}
		case EL_ACTIF:
			libelle = L("Casse activée", "Damage enabled");
			snprintf(valeur, taille, "%s", g_cfg.actif ? L("Activée", "On") : L("Désactivée", "Off"));
			couleur = g_cfg.actif ? POSITIF : NEGATIF;
			break;
		case EL_THERMIQUE: libelle = L("Surchauffe progressive", "Progressive overheating"); snprintf(valeur, taille, "%s", ouiNon(g_modele.reglages.thermiqueProgressive)); break;
		case EL_STAND: libelle = L("Réparation", "Repair"); snprintf(valeur, taille, "%s", N(NOMS_REPARATION, g_cfg.modeReparation)); break;
		case EL_MOTEUR: libelle = L("Solidité moteur", "Engine strength");
			snprintf(valeur, taille, "%s", N(NOMS_SOLIDITE, g_cfg.niveauMoteur)); break;
		case EL_TYPE:
			libelle = L("Type de moteur", "Engine type");
			if (g_cfg.typeMoteur == 0)
				snprintf(valeur, taille, "%s (%s)", N(NOMS_TYPES, 0), N(NOMS_TYPES, g_typeDetecte == MOTEUR_2T ? 1 : 2));
			else snprintf(valeur, taille, "%s", N(NOMS_TYPES, g_cfg.typeMoteur));
			break;
		case EL_PNEUS: libelle = L("Solidité pneus", "Tyre strength");
			snprintf(valeur, taille, "%s", N(NOMS_SOLIDITE, g_cfg.niveauPneus)); break;
		case EL_FREINS: libelle = L("Solidité freins", "Brake strength"); snprintf(valeur, taille, "%s", N(NOMS_FREINS, g_cfg.niveauFreins)); break;
		case EL_CHAINE: libelle = L("Solidité chaîne", "Chain strength"); snprintf(valeur, taille, "%s", N(NOMS_CHAINE, g_cfg.niveauChaine)); break;
		case EL_ENTRETIEN: libelle = L("Filtre et joints fourche", "Air filter & fork seals"); snprintf(valeur, taille, "%s", N(NOMS_CHAINE, g_cfg.niveauEntretien)); break;
		case EL_ROUES: libelle = L("Voile des roues", "Wheel damage"); snprintf(valeur, taille, "%s", N(NOMS_CHAINE, g_cfg.niveauRoues)); break;
		case EL_EMBRAYAGE: libelle = L("Solidité embrayage", "Clutch strength"); snprintf(valeur, taille, "%s", N(NOMS_EMBRAYAGE, g_cfg.niveauEmbrayage)); break;
		case EL_COURSE:
			libelle = L("Mode course", "Race mode");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.modeCourse));
			if (g_cfg.modeCourse) couleur = ACCENT;
			break;
		case EL_DUREE:
			libelle = L("Durée de réparation", "Repair time");
			if (DUREES_REPARATION[g_cfg.dureeReparation] == 0) snprintf(valeur, taille, "%s", L("Instantanée", "Instant"));
			else if (DUREES_REPARATION[g_cfg.dureeReparation] < 0) snprintf(valeur, taille, "%s", L("Selon les pièces", "Per part"));
			else snprintf(valeur, taille, L("%d s à l'arrêt", "%d s stopped"), DUREES_REPARATION[g_cfg.dureeReparation]);
			break;
		case EL_CONSERVER: libelle = L("Garder l'usure (par moto)", "Keep wear (per bike)"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.usureConservee)); break;
		case EL_PILOTE: {   // 3.0 RC7
			libelle = L("Fatigue et blessures du pilote", "Rider fatigue and injuries");
			const char* const n[4] = {L("Désactivé", "Off"), L("Douce", "Soft"), L("Normale", "Normal"), L("Dure", "Hard")};
			if (g_niveauPilote) snprintf(valeur, taille, "%s  %.0f %%", n[g_niveauPilote], g_pilote.fatigue());
			else snprintf(valeur, taille, "%s", n[0]);
			couleur = !g_niveauPilote ? MUET : g_pilote.effets().brasTetanises ? ATTENTION : ACCENT;
			break;
		}
		case EL_COACH:   // 3.2
			libelle = L("Coach de pilotage", "Riding coach");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.coach)); if (g_cfg.coach) couleur = POSITIF;
			break;
		case EL_COACH_VOIX: {
			libelle = L("Voix", "Voice");
			const char* n = "";
#ifdef _WIN32
			n = voix::nom();
#endif
			if (!g_cfg.coachVoix) snprintf(valeur, taille, "%s", L("Non", "No"));
			else if (n[0]) snprintf(valeur, taille, "%s (%.24s)", L("Oui", "Yes"), n);
			else snprintf(valeur, taille, "%s", L("Oui", "Yes"));
			if (g_cfg.coachVoix) couleur = POSITIF;
			break;
		}
		case EL_COACH_VOLUME:
			libelle = L("Volume de la voix", "Voice volume");
			snprintf(valeur, taille, "%d %%", g_cfg.coachVolume);
			break;
		case EL_COACH_SEUIL:
			libelle = L("Seuil d'annonce", "Announce threshold");
			snprintf(valeur, taille, L("%.2f s", "%.2f s"), g_cfg.coachSeuil / 100.0f);
			if (g_langue == 0) for (char* q = valeur; *q; ++q) if (*q == '.') *q = ',';
			break;
		case EL_COACH_TOUCHE:
			libelle = L("Touche couper la voix", "Mute voice key");
			if (g_capture == e) { snprintf(valeur, taille, "%s", L("Appuie... (Suppr : aucune)", "Press... (Del: none)")); couleur = ACCENT; }
			else nomRaccourci(g_cfg.toucheCoach, valeur, taille);
			break;
		case EL_COACH_TEST:
			libelle = L("Tester la voix", "Test the voice");
			snprintf(valeur, taille, "%s", L("Écouter", "Listen")); couleur = ACCENT;
			break;
		case EL_COACH_VIRAGES:
			libelle = L("Virages de la piste", "Track turns");
			if (g_nbVirages > 0 && !g_viragesProvisoires) snprintf(valeur, taille, L("%d repérés", "%d found"), g_nbVirages);
			else if (g_nbVirages > 0) snprintf(valeur, taille, L("%d (provisoire, %d / 3 tours)", "%d (provisional, %d / 3 laps)"), g_nbVirages, std::min(3, g_tours.nombre()));
			else snprintf(valeur, taille, L("Tours de référence %d / 3", "Reference laps %d / 3"), std::min(3, g_tours.nombre()));
			couleur = g_nbVirages > 0 ? POSITIF : SECONDAIRE;
			break;
		case EL_GUERISON:   // 3.1
			libelle = L("Guérison des blessures", "Injury healing");
			snprintf(valeur, taille, "%s", nomModeGuerison(g_pilote.mode()));
			couleur = piloteActif() ? ACCENT : MUET;
			break;
		case EL_CONDITION: {   // 3.1 : suit le grade de carrière
			libelle = L("Condition physique (carrière)", "Fitness (career)");
			const int g = gradePilote();
			if (g <= pilote::SANS_GRADE) snprintf(valeur, taille, "%s", nomGradePilote(g));   // pas de « -0 % »
			else snprintf(valeur, taille, L("%s  fatigue -%.0f %%", "%s  fatigue -%.0f %%"), nomGradePilote(g), (1.0f - pilote::CONDITION_FATIGUE[g]) * 100.0f);
			couleur = piloteActif() ? (g ? POSITIF : SECONDAIRE) : MUET;
			break;
		}
		case EL_MEDECIN: {   // 3.0 RC7
			const int i = blessureASoigner();
			if (i < 0) { libelle = L("Médecin", "Doctor"); snprintf(valeur, taille, "%s", L("Aucune blessure", "No injury")); couleur = MUET; break; }
			const pilote::Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
			static char lib[96];
			char d[24]; dureeCourte(b.restant, d, sizeof(d));
			snprintf(lib, sizeof(lib), L("Médecin : %s (%s, %s)", "Doctor: %s (%s, %s)"), nomBlessure(b.type), nomGravite(b.gravite), d);
			libelle = lib;
			if (g_cfg.economie) snprintf(valeur, taille, L("Soigner %d cr", "Treat %d cr"), g_pilote.prixSoin(static_cast<size_t>(i)));
			else snprintf(valeur, taille, "%s", L("Soigner", "Treat"));
			couleur = b.gravite >= pilote::GRAVE ? NEGATIF : ATTENTION;
			break;
		}
		case EL_PERF_QUALITE:   // 3.1
			libelle = L("Puissance selon la qualité des pièces", "Power from part quality");
			if (g_cfg.perfQualite) snprintf(valeur, taille, L("Oui (puissance %.0f %%)", "Yes (power %.0f %%)"), 100.0f * facteurPiecesQualite());
			else snprintf(valeur, taille, "%s", ouiNon(0));
			if (g_cfg.perfQualite) couleur = ACCENT;
			break;
		case EL_ECONOMIE:
			libelle = L("Économie (pièces payantes)", "Economy (paid parts)");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.economie));
			if (g_cfg.economie) couleur = ACCENT;
			break;
		case EL_AXE_FREIN: libelle = L("Frein manette", "Controller brake"); snprintf(valeur, taille, "%s", N(NOMS_AXES_FREIN, g_cfg.axeFrein)); break;
		case EL_EFFETS_COMMANDES: libelle = L("Casse sur gaz / frein / direction", "Damage on throttle / brake / steering"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.effetsCommandes)); break;
		case EL_EFFETS_EN_LIGNE:   // 3.0 : avec d'autres pilotes
			libelle = L("En ligne : casse sur les commandes", "Online: damage on controls");
			snprintf(valeur, taille, "%s", g_cfg.effetsEnLigne ? L("Oui", "Yes") : L("Non (affichée)", "No (shown only)"));
			if (!g_cfg.effetsCommandes) couleur = MUET;
			break;
		case EL_PONT: libelle = L("Partage avec d'autres plugins", "Share with other plugins"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.pontActif)); break;
		case EL_VIBRATIONS: libelle = L("Vibrations", "Rumble"); snprintf(valeur, taille, "%s", N(NOMS_VIBRATIONS, g_cfg.vibrations)); break;
		case EL_SONS: libelle = L("Sons", "Sounds"); snprintf(valeur, taille, "%s", N(NOMS_SONS, g_cfg.sons)); break;
		case EL_FUMEE: libelle = L("Fumée moteur", "Engine smoke"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.fumee)); break;
		case EL_ALERTES: libelle = L("Alertes avant la casse", "Warnings before failure"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.alertes)); break;
		case EL_CHUTES: libelle = L("Casse en chute", "Crash damage"); snprintf(valeur, taille, "%s", N(NOMS_CHUTES, g_cfg.chutes)); break;
		case EL_TERRAIN:   // 3.0 RC6
			libelle = L("Terrain de cette piste", "Terrain of this track");
			if (g_terrainChoix == 0) snprintf(valeur, taille, "%s (%s)", L("Auto", "Auto"), N(NOMS_TERRAINS, g_terrain));
			else snprintf(valeur, taille, "%s", N(NOMS_TERRAINS, g_terrain));
			break;
		case EL_TOUCHE_REPARATION:
			libelle = L("Touche de réparation", "Repair key");
			if (g_capture == e) { snprintf(valeur, taille, "%s", L("Appuie...", "Press...")); couleur = ACCENT; }
			else nomRaccourci(g_cfg.toucheReparation, valeur, taille);
			break;
		case EL_TOUCHE_MENU:
			libelle = L("Touche de ce menu", "This menu's key");
			if (g_capture == e) { snprintf(valeur, taille, "%s", L("Appuie...", "Press...")); couleur = ACCENT; }
			else nomRaccourci(g_cfg.toucheMenu, valeur, taille);
			break;
		case EL_TOUCHE_LUNETTES:
			libelle = L("Touche tear-off (lunettes)", "Tear-off key (goggles)");
			if (g_capture == e) { snprintf(valeur, taille, "%s", L("Appuie...", "Press...")); couleur = ACCENT; }
			else nomRaccourci(g_cfg.toucheLunettes, valeur, taille);
			break;
		case EL_TOUCHE_FICHE:   // 3.8 : afficher / cacher la fiche de réglage SetupPilot en piste
			libelle = L("Touche fiche de réglage", "Setup sheet key");
			if (g_capture == e) { snprintf(valeur, taille, "%s", L("Appuie... (Suppr : aucune)", "Press... (Del: none)")); couleur = ACCENT; }
			else nomRaccourci(g_cfg.toucheFiche, valeur, taille);
			break;
		case EL_TOUCHE_SOIN:   // 3.0 RC7 : médecin rapide, sans ouvrir le menu
			libelle = L("Touche médecin rapide", "Quick doctor key");
			if (g_capture == e) { snprintf(valeur, taille, "%s", L("Appuie... (Suppr : aucune)", "Press... (Del: none)")); couleur = ACCENT; }
			else nomRaccourci(g_cfg.toucheSoin, valeur, taille);
			break;
		case EL_BOUTON_LUNETTES:
			libelle = L("Bouton manette tear-off", "Controller tear-off button");
			snprintf(valeur, taille, "%s", N(NOMS_BOUTONS_MANETTE, g_cfg.boutonLunettes));
			if (g_cfg.boutonLunettes) couleur = ACCENT;
			break;
		case EL_LUNETTES: libelle = L("Boue sur les lunettes", "Mud on goggles"); snprintf(valeur, taille, "%s", N(NOMS_LUNETTES, g_cfg.lunettes)); break;
		case EL_AXE: libelle = L("Accélérateur manette", "Controller throttle"); snprintf(valeur, taille, "%s", N(NOMS_AXES, g_cfg.axeGaz)); break;
		case EL_TEST: libelle = L("Touches de test", "Test keys"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.touchesTest)); break;
		case EL_OMBRE: libelle = L("Ombre des textes", "Text shadow");
			snprintf(valeur, taille, "%s", g_cfg.ombreTextes == 0 ? L("Auto (fond léger)", "Auto (light background)") : g_cfg.ombreTextes == 1 ? L("Oui", "Yes") : L("Non", "No")); break;
		case EL_HUD_UNIQUE: libelle = L("Disposition du HUD", "HUD layout");
			snprintf(valeur, taille, "%s", g_cfg.hudUnique == 3 ? L("Voyants", "Warning lights") : g_cfg.hudUnique == 2 ? "Smart Dash" : g_cfg.hudUnique ? L("Tout-en-un", "All-in-one") : L("Panneaux séparés", "Separate panels")); break;
		case EL_VITESSE_VOYANTS: libelle = L("Vitesse et rapport", "Speed and gear");   // 3.1
			snprintf(valeur, taille, "%s", g_cfg.vitesseVoyants ? L("Affichés", "Shown") : L("Masqués", "Hidden")); break;
		case EL_VOY_CHIFFRES: libelle = L("Chiffres sous les voyants", "Values under the lights");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.voyChiffres)); break;
		case EL_VOY_CACHER: libelle = L("Cacher les voyants éteints", "Hide lights that are off");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.voyCacher)); break;
		case EL_WIDGET: libelle = L("HUD global", "All HUD"); snprintf(valeur, taille, "%s", g_cfg.afficherWidget ? L("Affiché", "Shown") : L("Masqué", "Hidden")); break;
		case EL_TAILLE: libelle = L("Taille", "Size"); snprintf(valeur, taille, "%.0f%%", TAILLES[g_cfg.taille] * 100.0f); break;
		case EL_OPACITE: libelle = L("Opacité du fond", "Background opacity"); snprintf(valeur, taille, "%d%%", g_cfg.opacite * 10); break;
		case EL_DETAILS_MECA: libelle = L("Liquide et essence", "Coolant & fuel"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.detailsMeca)); break;
		case EL_SON_POT: libelle = L("Son du pot abîmé", "Damaged exhaust sound"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.sonPot)); break;
		case EL_BIP_DANGER: libelle = L("Bip casse imminente", "Imminent failure beep"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.bipDanger)); break;
		case EL_QUALITE:
			libelle = L("Qualité par défaut (toutes les pièces)", "Default quality (all parts)");   // 3.1
			snprintf(valeur, taille, "%s", nomQualite(g_cfg.qualite));
			if (g_cfg.qualite == QUALITE_RENFORCEE || g_cfg.qualite == QUALITE_COMPETITION) couleur = ACCENT;
			if (g_cfg.qualite == QUALITE_OCCASION) couleur = ATTENTION;
			break;
		case EL_ENTRETIEN_CHAINE:   // 3.1
			libelle = L("Entretien chaîne (graisse / jeu)", "Chain care (oil / slack)");
			if (g_cfg.niveauChaine == CHAINE_DESACTIVEE) { snprintf(valeur, taille, "%s", L("Désactivée", "Off")); couleur = SECONDAIRE; break; }
			if (g_entretienChainePrevu) { snprintf(valeur, taille, "%s", L("Prévu au stand", "Planned in pits")); couleur = ACCENT; break; }
			snprintf(valeur, taille, "%.0f %% / %.0f %%", g_chaine.graissage(), g_chaine.jeuTotal());
			if (g_cfg.economie && g_chaine.aEntretenir()) {
				const size_t n = strlen(valeur);
				snprintf(valeur + n, taille - n, " · %d cr", PRIX_ENTRETIEN_CHAINE);
			}
			couleur = g_chaine.jeuTotal() >= 80.0f ? NEGATIF : g_chaine.aEntretenir() ? ATTENTION : PRIMAIRE;
			break;
		case EL_PRESSION_AV:   // 3.1
		case EL_PRESSION_AR: {
			const int r = e == EL_PRESSION_AR ? 1 : 0;
			libelle = r ? L("Pression pneu AR (bar)", "Rear tyre pressure (bar)") : L("Pression pneu AV (bar)", "Front tyre pressure (bar)");
			const float c = pression::conseil(g_terrain, r);
			char a[16], b[16];
			decimal(a, sizeof(a), "%.2f", g_pression[r]); decimal(b, sizeof(b), "%.2f", c);
			snprintf(valeur, taille, L("%s (conseil %s)", "%s (advice %s)"), a, b);
			const float ecart = std::fabs(g_pression[r] - c);
			couleur = ecart < 0.026f ? POSITIF : ecart >= 0.2f ? ATTENTION : PRIMAIRE;
			break;
		}
		case EL_EQUIPE_0: case EL_EQUIPE_0 + 1: case EL_EQUIPE_0 + 2: case EL_EQUIPE_0 + 3: case EL_EQUIPE_0 + 4: {   // 3.1
			const int i = e - EL_EQUIPE_0;
			const equipes::Equipe& q = equipes::EQUIPES[i];
			libelle = q.nom;
			if (g_equipe.c.equipe == i) { snprintf(valeur, taille, "%s", L("Ton équipe", "Your team")); couleur = ACCENT; }
			else if (!g_equipe.accessible(i)) { snprintf(valeur, taille, L("Réputation %d / 5", "Reputation %d / 5"), q.etoiles); couleur = MUET; }
			else { snprintf(valeur, taille, L("%d cr / manche", "%d cr / round"), q.salaire); couleur = g_equipe.c.actif() ? SECONDAIRE : POSITIF; }
			break;
		}
		case EL_PALM_EXPORT: libelle = L("Exporter le palmarès (fichier texte)", "Export the honours (text file)"); snprintf(valeur, taille, "%s", L("Exporter", "Export")); couleur = ACCENT; break;   // 3.1
		case EL_LIGNE_ACTIF: chargerLigne(); libelle = L("Compter les manches en ligne", "Count the online races"); snprintf(valeur, taille, "%s", ouiNon(g_chLigne.actif)); if (g_chLigne.actif) couleur = POSITIF; break;   // 3.2
		case EL_LIGNE_MANCHES: chargerLigne(); libelle = L("Manches prévues", "Planned races");
			if (g_chLigne.prevues > 0) snprintf(valeur, taille, "%d", g_chLigne.prevues); else snprintf(valeur, taille, "%s", L("Sans fin", "No limit"));
			break;
		case EL_LIGNE_NOUVEAU: libelle = L("Nouveau championnat (efface les points)", "New championship (erases the points)"); snprintf(valeur, taille, "%s", L("Commencer", "Start")); couleur = ACCENT; break;
		case EL_CODE_COPIER: {
			static char lib[64]; int v[ligne::NB_REGLES]; reglesActuelles(v); char code[32]; ligne::ecrireCode(v, code, sizeof(code));
			snprintf(lib, sizeof(lib), L("Mon code de règles : %s", "My rules code: %s"), code); libelle = lib;
			snprintf(valeur, taille, "%s", L("Copier", "Copy")); couleur = ACCENT; break;
		}
		case EL_CODE_COLLER: libelle = L("Prendre le code de mon ami (copié)", "Use my friend's code (copied)"); snprintf(valeur, taille, "%s", L("Coller", "Paste")); couleur = ACCENT; break;
		case EL_SPONSOR_0: case EL_SPONSOR_0 + 1: case EL_SPONSOR_0 + 2: {   // 3.1
			int o[sponsors::NB_OFFRES]; sponsors::offres(g_saison.numero, o);
			const int t = o[e - EL_SPONSOR_0];
			static char lib[sponsors::NB_OFFRES][80];
			static const char* const QUOI[2][sponsors::NB_TYPES] = {
				{"5 sorties sans casse moteur", "30 km sans crevaison", "3 courses virtuelles top 5", "3 sorties sans chute", "15 km sable ou boue"},
				{"5 rides without engine failure", "30 km without a flat", "3 virtual races in the top 5", "3 rides without a crash", "15 km in sand or mud"}};
			snprintf(lib[e - EL_SPONSOR_0], sizeof(lib[0]), "%s : %s", sponsors::MODELES[t].marque, N(QUOI, t));
			libelle = lib[e - EL_SPONSOR_0];
			if (g_sponsor.c.type == t) {
				if (t == sponsors::SANS_CREVAISON || t == sponsors::TERRAIN_DIFFICILE) snprintf(valeur, taille, "%.1f / %.0f km", g_sponsor.c.progres, g_sponsor.c.objectif());
				else snprintf(valeur, taille, "%.0f / %.0f", g_sponsor.c.progres, g_sponsor.c.objectif());
				couleur = ACCENT;
			} else {
				snprintf(valeur, taille, "%d cr", sponsors::MODELES[t].prime);
				couleur = g_sponsor.c.actif() ? SECONDAIRE : POSITIF;
			}
			break;
		}
		case EL_CARNET:   // 3.1
			libelle = L("Carnet d'entretien (fichier texte)", "Service book (text file)");
			snprintf(valeur, taille, "%s", L("Exporter", "Export")); couleur = ACCENT;
			break;
		case EL_MECANO:   // 3.1
			libelle = L("Mécanicien d'équipe", "Team mechanic");
			if (g_mecano == 0) { snprintf(valeur, taille, "%s", L("Aucun", "None")); couleur = SECONDAIRE; break; }
			if (g_cfg.economie) snprintf(valeur, taille, L("Niveau %d · %d cr/saison", "Level %d · %d cr/season"), g_mecano, COUT_MECANO[g_mecano]);
			else snprintf(valeur, taille, L("Niveau %d", "Level %d"), g_mecano);
			couleur = ACCENT;
			break;
		case EL_BUDGET:
			libelle = L("Budget de la saison", "Season budget");
			if (g_saison.budget <= 0) snprintf(valeur, taille, "%s", L("Sans limite", "No limit"));
			else snprintf(valeur, taille, "%d cr", g_saison.budget);
			break;
		case EL_CHAMPIONNAT:   // 3.0 RC6
			libelle = L("Manches réelles (courses du jeu)", "Real rounds (game races)");
			if (g_saison.manches <= 0) { snprintf(valeur, taille, "%s", L("Non", "No")); couleur = MUET; }
			else if (g_saison.championnatFini()) { snprintf(valeur, taille, L("Fini : %d pts", "Done: %d pts"), g_saison.points); couleur = POSITIF; }
			else snprintf(valeur, taille, L("%d / %d : %d pts", "%d / %d: %d pts"), g_saison.courues, g_saison.manches, g_saison.points);
			break;
		case EL_CARB_ACTIF: libelle = L("Gestion du carburant", "Fuel management"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.carbActif)); break;
		case EL_CARB_PRIX: libelle = L("Prix du carburant", "Fuel price"); snprintf(valeur, taille, L("%d cr / L", "%d cr / L"), PRIX_LITRE[std::clamp(g_cfg.prixLitre, 0, 8)]); break;
		case EL_CARB_ACHAT:
			libelle = L("Acheter du carburant pour le stock", "Buy fuel for the stock");
			snprintf(valeur, taille, "%d L : %d cr", LITRES_ACHAT_STOCK, LITRES_ACHAT_STOCK * PRIX_LITRE[std::clamp(g_cfg.prixLitre, 0, 8)]);
			couleur = g_cfg.economie ? ACCENT : MUET;
			break;
		case EL_HUILE_ACHAT:
			libelle = L("Acheter de l'huile 2 temps (mélange 1:40)", "Buy 2-stroke oil (1:40 mix)");
			if (typeMoteurEffectif() == MOTEUR_2T) { snprintf(valeur, taille, "1 L : %d cr", PRIX_HUILE_2T); couleur = g_cfg.economie ? ACCENT : MUET; }
			else { snprintf(valeur, taille, "%s", L("4 temps : -", "4-stroke: -")); couleur = MUET; }
			break;
		case EL_VIDANGE:
			libelle = L("Vidange moteur (4 temps)", "Engine oil change (4-stroke)");
			if (typeMoteurEffectif() == MOTEUR_4T) {
				if (g_cfg.economie) snprintf(valeur, taille, "%d cr", PRIX_VIDANGE_4T); else snprintf(valeur, taille, "%s", L("Faire", "Do it"));
				couleur = g_huile4T.aFaire() ? ATTENTION : ACCENT;
			} else { snprintf(valeur, taille, "%s", L("2 temps : -", "2-stroke: -")); couleur = MUET; }
			break;
		case EL_RAPPORT_BUG:   // 3.0 RC6
			libelle = L("Rapport de bug (fichier à joindre)", "Bug report (file to attach)");
			snprintf(valeur, taille, "%s", L("Créer", "Create"));
			couleur = ACCENT;
			break;
		case EL_NOUVELLE_SAISON:
			libelle = L("Nouvelle saison (remet les compteurs à zéro)", "New season (resets the totals)");
			snprintf(valeur, taille, "%s", L("Commencer", "Start"));
			couleur = ACCENT;
			break;
		case EL_LANGUE: libelle = "Langue / Language"; snprintf(valeur, taille, "%s", g_cfg.langueAuto ? L("Auto", "Auto") : NOMS_LANGUES[g_langue]); break;
		case EL_ENGINE_VISIBLE: libelle = L("HUD mécanique", "Mechanical HUD"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.engineVisible)); break;
		case EL_RIDE_VISIBLE: libelle = L("HUD pilotage", "Ride HUD"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.rideVisible)); break;
		case EL_ALERT_VISIBLE: libelle = L("HUD alertes", "Alerts HUD"); snprintf(valeur, taille, "%s", ouiNon(g_cfg.alertVisible)); break;
		case EL_RIDE_RAPPORT:
			libelle = L("Rapport dans Pilotage", "Gear in Ride HUD");
			snprintf(valeur, taille, "%s", ouiNon(g_cfg.rideRapport)); break;
		case EL_RIDE_SIZE: libelle = L("Taille pilotage", "Ride size"); snprintf(valeur, taille, "%.0f%%", TAILLES[g_cfg.rideSize]*100); break;
		case EL_ALERT_SIZE: libelle = L("Taille alertes", "Alerts size"); snprintf(valeur, taille, "%.0f%%", TAILLES[g_cfg.alertSize]*100); break;
		case EL_RIDE_OPACITY: libelle = L("Opacité pilotage", "Ride opacity"); snprintf(valeur, taille, "%d%%", g_cfg.rideOpacity*10); break;
		case EL_ALERT_OPACITY: libelle = L("Opacité alertes", "Alerts opacity"); snprintf(valeur, taille, "%d%%", g_cfg.alertOpacity*10); break;
		case EL_ACCENT_R: case EL_ACCENT_G: case EL_ACCENT_B:
			libelle = e == EL_ACCENT_R ? L("Accent rouge", "Red accent") : e == EL_ACCENT_G ? L("Accent vert", "Green accent") : L("Accent bleu", "Blue accent");
			snprintf(valeur, taille, "%lu", (g_cfg.accentPersonnalise >> (8*(e-EL_ACCENT_R))) & 255UL); couleur = ACCENT; break;
		case EL_THEME: libelle = L("Thème de l'interface", "Interface theme"); snprintf(valeur, taille, "%s", N(NOMS_THEMES, g_cfg.theme)); break;
		default:
			libelle = "";
			if (estSusp(e)) {
				int bouton = 0;
				libelle = Lab_MenuLabel(e - EL_SUSP_0);
				Lab_MenuValue(e - EL_SUSP_0, valeur, static_cast<int>(taille), &couleur, &bouton);
			}
			if (estPiece(e)) {
				// « Kit embrayage (63 %) »  ·  prix, ou « Commandée », « Pose... »
				static char libelles[NB_PIECES][64];
				const int i = e - EL_PIECE_0;
				char etat[32];
				const bool utile = etatPiece(i, etat, sizeof(etat));
				const bool aPrevoir = (planAtelier() & BITS_PIECES[i]) != 0;
				const int posee = qualitePosee(BITS_PIECES[i]);   // 3.1 : qualité posée sur la moto
				if (posee != QUALITE_STANDARD && BITS_PIECES[i] != P_LIQUIDE)
					snprintf(libelles[i], sizeof(libelles[i]), "%s%s [%s] (%s)", aPrevoir ? "* " : "", N(NOMS_PIECES, i), nomQualite(posee), etat);
				else snprintf(libelles[i], sizeof(libelles[i]), "%s%s (%s)", aPrevoir ? "* " : "", N(NOMS_PIECES, i), etat);
				libelle = libelles[i];
				const int q = qualitePour(BITS_PIECES[i]);
				if (g_commandes & BITS_PIECES[i]) { snprintf(valeur, taille, "%s", L("Commandée", "Ordered")); couleur = ACCENT; }
				else if (g_piecesEnCours & BITS_PIECES[i]) { snprintf(valeur, taille, "%s", L("Pose...", "Fitting...")); couleur = ACCENT; }
				else if (!g_cfg.economie) {   // réparation gratuite, pièce par pièce
					snprintf(valeur, taille, "%s", nomQualite(q));   // 3.1 : qualité posée à la prochaine réparation
					couleur = utile ? POSITIF : MUET;
				} else {
					const int prix = prixPiece(i, q);
					snprintf(valeur, taille, "%s %d cr", nomQualite(q), prix);   // 3.1 : catalogue
					couleur = !utile ? MUET : (g_credits >= prix ? POSITIF : NEGATIF);
				}
			}
			break;
		}
	}

	// --- Widget « Moteur » ---------------------------------------------------------
	struct GeomWidget { float x, y, l, h, s; };

	bool lignesFreins() { return g_cfg.niveauFreins != FREINS_DESACTIVES || g_freins.chauds(); }
	// L'embrayage n'apparaît que quand on s'en sert (patinage) ou qu'il est abîmé
	bool lignesEmbrayage()
	{
		return (g_cfg.niveauEmbrayage != EMBRAYAGE_DESACTIVE && (g_embrayage.chaleur() > 0.02f || g_embrayage.usure() >= 1.0f)) ||
		       g_embrayage.chaud();
	}
	bool aAlerter()
	{
		return g_modele.moteurCasse() || g_modele.pneuAvantCreve() || g_modele.pneuArriereCreve() ||
		       g_freins.pire() >= 50.0f || g_embrayage.usure() >= 50.0f || g_chaine.usure() >= 80.0f ||
		       g_pneus[0].usure() >= 80.0f || g_pneus[1].usure() >= 80.0f || g_chocs.fuite() >= 10.0f || g_chocs.guidonTordu() ||
		       g_filtre.encrassement() >= 70.0f || g_joints.fuient() ||
		       g_roues.voilee(0) || g_roues.voilee(1) || g_roues.jeu(0) || g_roues.jeu(1) || g_pot.cabosse() >= 60.0f || g_refroid.bas();
	}
	bool ligneFiltre() { return g_cfg.niveauEntretien != 4 && g_filtre.encrassement() >= 40.0f; }   // Bêta 3.1
	bool ligneJoints() { return g_cfg.niveauEntretien != 4 && g_joints.fuient(); }
	// Bêta 3.2
	bool ligneJantes() { return g_roues.voilee(0) || g_roues.voilee(1); }
	bool ligneRoulements() { return g_roues.jeu(0) || g_roues.jeu(1); }
	bool lignePot() { return g_pot.abime(); }
	bool ligneLiquide() { return g_refroid.niveau() < 95.0f; }
	constexpr int LIGNES_DETAILS = 1;   // LIQUIDE (+ ESSENCE) ; 3.5.1 : estimations freins/embrayage/pneus/amortisseur retirées
	// La chaîne n'apparaît qu'à partir de 50 % d'usure
	bool ligneChaine() { return g_cfg.niveauChaine != CHAINE_DESACTIVEE && g_chaine.usure() >= 50.0f; }
	// Danger imminent : le widget clignote (réglage « Alertes avant la casse »)
	bool dangerImminent()
	{
		if (!g_cfg.alertes || !g_cfg.actif) return false;
		return (g_modele.usureMoteur() >= 90.0f && !g_modele.moteurCasse()) || g_freins.chaleur() > 0.5f || g_embrayage.chaud() ||
		       (g_chaine.usure() >= 90.0f && !g_chaine.cassee()) ||
		       (g_rpm > 0 && !g_modele.moteurCasse() && g_refroid.niveau() < 30.0f) ||   // Bêta 3.2 : presque plus de liquide
		       (g_cfg.carbActif && g_carb.alerte() >= 3);                                 // Bêta 3.4 : panne sèche imminente
	}
	bool clignote() { return (GetTickCount64() / 250) % 2 == 0; }

	bool smartDash() { return g_cfg.hudUnique == 2; }   // 3.1 : compteur « MXB SMART DASH »
	bool ligneChaineDash() { return g_cfg.niveauChaine != CHAINE_DESACTIVEE; }
	// 3.1 : lignes à barre du Smart Dash (moteur, pneus, freins, embrayage, chaîne, endurance)
	int barresDash() { return 2 + lignesFreins() + lignesEmbrayage() + ligneChaineDash() + piloteActif(); }
	int nbLignesDash()
	{
		int n = barresDash();
		if (piloteActif() && blessureASoigner() >= 0) ++n;
		n += g_chocs.radiateurPerce() + g_chocs.guidonTordu() + ligneFiltre() + ligneJoints() + ligneJantes() + ligneRoulements() + lignePot();
		if (ligneLiquide() && !g_cfg.detailsMeca) ++n;
		if (g_cfg.detailsMeca) n += LIGNES_DETAILS;
		if (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && g_huile4T.aFaire()) ++n;
		if (ligneCauseGaz()) ++n;
		if ((g_message[0] && GetTickCount64() < g_finMessage) || aAlerter() || g_reparationRestante > 0.0f) ++n;
		return n + 1;   // + pied (heures, km, crédits)
	}
	int nbLignesWidget()
	{
		if (smartDash()) return nbLignesDash();
		int n = 3;   // MOTEUR, PNEU AV, PNEU AR
		if (lignesFreins()) ++n;      // FREINS
		if (lignesEmbrayage()) ++n;   // EMBRAYAGE
		if (ligneChaine()) ++n;       // CHAÎNE
		if (g_chocs.radiateurPerce()) ++n;   // RADIATEUR (2.1)
		if (g_chocs.guidonTordu()) ++n;      // GUIDON (2.1)
		if (ligneFiltre()) ++n;              // FILTRE (Bêta 3.1)
		if (ligneJoints()) ++n;              // FOURCHE (Bêta 3.1)
		if (ligneJantes()) ++n;              // JANTE (Bêta 3.2)
		if (ligneRoulements()) ++n;          // ROUES (jeu)
		if (lignePot()) ++n;                 // POT
		if (ligneLiquide() && !g_cfg.detailsMeca) ++n;   // LIQUIDE (dans les détails sinon)
		if (g_cfg.detailsMeca) n += LIGNES_DETAILS + (g_cfg.carbActif ? 1 : 0);   // 3.4 : + ESSENCE
		else if (g_cfg.carbActif && g_carb.alerte() >= 1) ++n;
		if (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && g_huile4T.aFaire()) ++n;   // VIDANGE
		if (ligneCauseGaz()) ++n;            // 3.8 : cause du bridage des gaz
		if (piloteActif()) n += (g_pilote.blessures.empty() ? 1 : 2) + (g_pilote.effets().deshydrate ? 1 : 0);   // PILOTE (+ blessure, + eau)
		if ((g_message[0] && GetTickCount64() < g_finMessage) || aAlerter() || g_reparationRestante > 0.0f) ++n;
		return n;
	}

	// Bêta 3.5 : panneau unique (pilotage + état mécanique) ; position propre
	float& posHudX() { return g_cfg.hudUnique ? g_cfg.uniqueX : g_cfg.widgetX; }
	float& posHudY() { return g_cfg.hudUnique ? g_cfg.uniqueY : g_cfg.widgetY; }
	bool barreCarriereHud() { return g_barreA4 && g_motoConnue; }
	// En-tête du panneau unique, en lignes : barre de régime, graduations, vitesse/rapport/températures, carrière
	float lignesEntete() { return 0.75f + 0.8f + 3.1f + (barreCarriereHud() ? 1.35f : 0.0f) + (smartDash() && g_cfg.carbActif ? 1.0f : 0.0f) + 0.2f; }
	// 3.1 : panneau « Voyants » : 8 voyants (4 x 2) avec leur valeur ; vitesse et rapport en option
	bool voyants() { return g_cfg.hudUnique == 3; }
	int rangeesVoyants();
	float celluleVoyant();
	float lignesVoyants()
	{
		if (!g_cfg.actif) return 2.6f;
		const int r = rangeesVoyants();
		return 0.55f + (g_cfg.vitesseVoyants ? 3.0f : 0.0f) + (r ? r * celluleVoyant() : 1.2f) + (g_reparationRestante > 0.0f ? 1.1f : 0.0f) + 0.15f;
	}
	GeomWidget geomWidget()
	{
		GeomWidget g;
		g.s = TAILLES[g_cfg.taille];
		if (voyants()) {   // 3.1
			g.l = 24.0f * LARGEUR_CAR * g.s;
			g.h = lignesVoyants() * HAUTEUR_LIGNE * g.s;
			g.x = std::clamp(posHudX(), 0.0f, 1.0f - g.l);
			g.y = std::clamp(posHudY(), 0.0f, 1.0f - g.h);
			return g;
		}
		g.l = (2.0f + (g_cfg.hudUnique ? 28.0f : 22.0f)) * LARGEUR_CAR * g.s;
		const float titre = (g_cfg.hudUnique ? lignesEntete() : 2.0f) * HAUTEUR_LIGNE * g.s;
		float barres = 1.5f;   // moteur + les deux pneus
		if (g_cfg.actif && lignesFreins()) barres += 0.5f;
		if (g_cfg.actif && lignesEmbrayage()) barres += 0.5f;
		if (g_cfg.actif && g_cfg.detailsMeca) barres += 0.3f;   // Bêta 3.2 : séparateur des détails
		if (smartDash()) barres = g_cfg.actif ? 0.45f * barresDash() + (g_cfg.detailsMeca ? 0.3f : 0.0f) + 0.3f : 0.0f;   // 3.1
		const float lignes = (nbLignesWidget() + barres) * HAUTEUR_LIGNE * g.s;   // + les barres
		g.h = titre + lignes + 0.5f * HAUTEUR_LIGNE * g.s;
		g.x = std::clamp(posHudX(), 0.0f, 1.0f - g.l);
		g.y = std::clamp(posHudY(), 0.0f, 1.0f - g.h);
		return g;
	}

	int prochainObjectifHud()
	{
		for (int i = 0; i < NB_OBJECTIFS; ++i)
			if (g_versementsA4[i] < 0) return i;
		return NB_OBJECTIFS;
	}

	struct AlertesChaleur { bool moteur, freins, embrayage; };

	AlertesChaleur alertesChaleur()
	{
		if (!g_cfg.actif || !g_cfg.alertes) return {};
		const float seuil = g_event.m_afEngineTemperatureAlarm[1];
		return {
			g_rpm > 0 && !g_modele.moteurCasse() && std::isfinite(seuil) && seuil > 0.0f &&
			    std::isfinite(g_tempMoteur) && g_tempMoteur > seuil,
			g_cfg.niveauFreins != FREINS_DESACTIVES && g_freins.chauds(),
			g_cfg.niveauEmbrayage != EMBRAYAGE_DESACTIVE && g_embrayage.chaud()
		};
	}

	// Geometrie HUD commune au dessin et au deplacement.
	struct GeomModule { float x, y, w, h, k; };
	GeomModule geomModule(bool ride) {
		const float k = TAILLES[ride ? g_cfg.rideSize : g_cfg.alertSize];
		const float supplement = g_barreA4 && g_motoConnue ? (g_detailsObjectifHud ? 0.060f : 0.038f) : 0.0f;
		const float notification = GetTickCount64() < g_finNotificationA4 ? 0.022f : 0.0f;
		const auto chaleur = alertesChaleur();
		// Bêta 3.1 : hauteur selon le nombre réel de lignes d'alerte
		const int lignes = g_modele.moteurCasse() + g_modele.pneuAvantCreve() + g_modele.pneuArriereCreve() +
		                   g_chocs.radiateurPerce() + g_chocs.guidonTordu() +
		                   (g_cfg.niveauEntretien != 4 && g_filtre.encrassement() >= 70.0f) + ligneJoints() + g_refroid.bas() + ligneJantes() +
		                   (g_cfg.carbActif && g_carb.alerte() >= 2) + (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && g_huile4T.aFaire()) +
		                   chaleur.moteur + chaleur.freins + chaleur.embrayage;
		const float alertes = std::max(0.150f, 0.045f + 0.022f * lignes);
		const float w = 0.205f*k, h = (ride ? 0.145f + supplement + notification : alertes)*k;
		const float x = std::clamp(ride ? g_cfg.rideX : g_cfg.alertX, 0.0f, 1.0f-w);
		float y = std::clamp(ride ? g_cfg.rideY : g_cfg.alertY, 0.0f, 1.0f-h);
		// Bêta 3.1 : la carte Alertes ne passe plus sous Pilotage quand Pilotage grandit (carrière, notification)
		if (!ride && g_cfg.rideVisible) {
			const GeomModule r = geomModule(true);
			if (x < r.x + r.w && r.x < x + w && y < r.y + r.h && r.y < y + h) {
				const float dessous = r.y + r.h + 0.008f;
				y = dessous + h <= 1.0f ? dessous : std::max(0.0f, r.y - h - 0.008f);
			}
		}
		return {x, y, w, h, k};
	}
	void dessinerCarteRide()
	{
		const auto g = geomModule(true); const float fs = TAILLE_POLICE * g.k;
		auto t = [&](const char* v, float x, float y, float size, int just, unsigned long c, int font = POLICE_NORMALE) { texte(v,g.x+x*g.k,g.y+y*g.k,fs*size,just,c,font); };
		rectangle(g.x,g.y,g.w,g.h,avecAlpha(FOND_UI,g_cfg.rideOpacity/10.0f));
		rectangle(g.x,g.y,g.w,0.0025f*g.k,ACCENT);
		t(L("PILOTAGE", "RIDE DATA"),0.008f,0.004f,1.0f,0,PRIMAIRE,POLICE_TITRE);
		char v[40];
		snprintf(v,sizeof(v),"%.0f km/h",std::max(0.0f,g_vitesse)*3.6f); t(v,0.008f,0.028f,1.4f,0,PRIMAIRE,POLICE_GRASSE);
		if (g_cfg.rideRapport) {
			rectangle(g.x+0.151f*g.k,g.y+0.028f*g.k,0.046f*g.k,0.034f*g.k,avecAlpha(PRIMAIRE,0.12f));
			if(g_rapport==0) snprintf(v,sizeof(v),"N"); else snprintf(v,sizeof(v),"%d",g_rapport);
			t(v,0.174f,0.031f,1.4f,1,ACCENT,POLICE_GRASSE);
		}
		snprintf(v,sizeof(v),L("%d tr/min", "%d RPM"),std::max(0,g_rpm)); t(v,0.008f,0.069f,0.85f,0,SECONDAIRE);
		AcquireSRWLockShared(&g_verrou);
		const EtatCasse etat = g_etatPublie.base;
		ReleaseSRWLockShared(&g_verrou);
		if (etat.actif && etat.facteurGaz < 0.995f) {
			snprintf(v, sizeof(v), L("Gaz %.0f%%", "Gas %.0f%%"), 100.0f * etat.facteurGaz);
			t(v, 0.197f, 0.069f, 0.72f, 2, ATTENTION, POLICE_GRASSE);
		}
		// 3.2 : « ~ » quand le manque de liquide fait monter la température (estimation du mod)
		if (g_refroid.estimee())
			snprintf(v,sizeof(v),L("MOT ~%.0f°  EAU ~%.0f°", "ENG ~%.0f°  WTR ~%.0f°"),g_tempMoteur,g_refroid.temperature(g_tempEau));
		else
			snprintf(v,sizeof(v),L("MOT %.0f°  EAU %.0f°", "ENG %.0f°  WTR %.0f°"),g_tempMoteur,g_tempEau);
		const float seuil = g_event.m_afEngineTemperatureAlarm[1];
		t(v,0.008f,0.096f,0.78f,0,seuil>0&&(g_tempEau>seuil||g_tempMoteur>seuil)?NEGATIF:SECONDAIRE);
		const float bx=g.x+0.008f*g.k, by=g.y+0.128f*g.k, bw=g.w-0.016f*g.k;
		rectangle(bx,by,bw,0.004f*g.k,avecAlpha(MUET,0.7f));
		rectangle(bx,by,bw*std::clamp(g_gazTelemetry,0.0f,1.0f),0.004f*g.k,ACCENT);
		const bool barre = g_barreA4 && g_motoConnue;
		float yFin = 0.145f;
		if (barre) {
			const int i = prochainObjectifHud();
			float progression = 1.0f;
			if (i < NB_OBJECTIFS) {
				const double valeur = mesureA4(i);
				const int cible = std::max(1, g_ciblesA4[i]);
				progression = float(std::clamp(valeur / cible, 0.0, 1.0));
				if (g_detailsObjectifHud) {
					const char* nom = nomObjectifA4(i);
					snprintf(v, sizeof(v), L("+%d CRÉDITS", "+%d CREDITS"), g_gainsA4[i]);
					const float taille = std::min(0.75f, 0.175f / ((strlen(nom) + strlen(v)) * LARGEUR_CAR));
					t(nom, 0.008f, yFin, taille, 0, PRIMAIRE, POLICE_GRASSE);
					t(v, 0.197f, yFin, taille, 2, POSITIF);
					yFin += 0.022f;
				}
				snprintf(v, sizeof(v), "%.1f / %d %s", valeur, cible, uniteA4(i));
				t(v, 0.008f, yFin, 0.75f, 0, SECONDAIRE);
			} else {
				if (g_detailsObjectifHud) {
					t(L("Objectifs atteints", "Goals completed"), 0.008f, yFin, 0.75f, 0, POSITIF);
					yFin += 0.022f;
				}
				snprintf(v, sizeof(v), "%d / %d", NB_OBJECTIFS, NB_OBJECTIFS);
				t(v, 0.008f, yFin, 0.75f, 0, POSITIF);
			}
			rectangle(bx, g.y + (yFin + 0.027f)*g.k, bw, 0.004f*g.k, MUET);
			rectangle(bx, g.y + (yFin + 0.027f)*g.k, bw * progression, 0.004f*g.k, POSITIF);
			yFin += 0.038f;
		}
		if (GetTickCount64() < g_finNotificationA4) {
			snprintf(v, sizeof(v), L("+%d CRÉDITS", "+%d CREDITS"), g_gainNotificationA4);
			t(g_gainNotificationA4 ? v : L("Succès obtenu", "Achievement unlocked"), 0.008f,
			  yFin, 0.7f, 0, POSITIF);
		}
	}
	void dessinerCarteAlertes()
	{
		const auto g=geomModule(false); const float fs=TAILLE_POLICE*0.88f*g.k;
		const bool danger=g_modele.moteurCasse()||g_modele.pneuAvantCreve()||g_modele.pneuArriereCreve()||g_chocs.radiateurPerce()||g_chocs.guidonTordu();
		rectangle(g.x,g.y,g.w,g.h,avecAlpha(FOND_UI,g_cfg.alertOpacity/10.0f));
		const auto chaleur = alertesChaleur();
		const bool chaud = chaleur.moteur || chaleur.freins || chaleur.embrayage;
		rectangle(g.x,g.y,g.w,0.0025f*g.k,danger ? NEGATIF : chaud ? ATTENTION : ACCENT);
		texte(L("ALERTES", "DAMAGE ALERTS"),g.x+0.008f*g.k,g.y+0.004f*g.k,fs,0,PRIMAIRE,POLICE_TITRE);
		int n=0;
		auto ligne=[&](const char* t, unsigned long couleur = NEGATIF){
			const float ft=std::min(fs*0.82f, TAILLE_POLICE*(g.w-0.016f*g.k)/(std::max<size_t>(1,strlen(t))*LARGEUR_CAR));
			texte(t,g.x+0.008f*g.k,g.y+(0.029f+n++*0.022f)*g.k,ft,0,couleur,POLICE_GRASSE);
		};
		if(g_modele.moteurCasse()) ligne(L("MOTEUR CASSÉ", "ENGINE FAILURE"));
		if(g_modele.pneuAvantCreve()) ligne(L("PNEU AVANT CREVÉ", "FRONT TYRE FLAT"));
		if(g_modele.pneuArriereCreve()) ligne(L("PNEU ARRIÈRE CREVÉ", "REAR TYRE FLAT"));
		if(g_chocs.radiateurPerce()) ligne(L("RADIATEUR ENDOMMAGÉ", "RADIATOR DAMAGED"));
		if(g_chocs.guidonTordu()) ligne(L("GUIDON TORDU", "BENT HANDLEBAR"));
		if(g_cfg.niveauEntretien != 4 && g_filtre.encrassement() >= 70.0f) ligne(L("FILTRE À AIR ENCRASSÉ", "AIR FILTER CLOGGED"), ATTENTION);
		if(ligneJoints()) ligne(L("JOINTS DE FOURCHE QUI FUIENT", "FORK SEALS LEAKING"), ATTENTION);
		if(g_refroid.bas()) ligne(L("LIQUIDE DE REFROIDISSEMENT BAS", "COOLANT LOW"), g_refroid.niveau() < 40.0f ? NEGATIF : ATTENTION);
		if(ligneJantes()) ligne(L("JANTE VOILÉE", "RIM BENT"), ATTENTION);
		if(g_cfg.carbActif && g_carb.alerte() >= 2) ligne(g_carb.alerte() >= 3 ? L("PANNE SÈCHE IMMINENTE", "ABOUT TO RUN DRY") : L("CARBURANT : RÉSERVE", "FUEL: RESERVE"), g_carb.alerte() >= 3 ? NEGATIF : ATTENTION);
		if(typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && g_huile4T.aFaire()) ligne(L("VIDANGE MOTEUR À FAIRE", "ENGINE OIL CHANGE DUE"), ATTENTION);
		if (chaleur.moteur) ligne(L("MOTEUR EN SURCHAUFFE", "ENGINE OVERHEATING"), ATTENTION);
		if (chaleur.freins) ligne(L("FREINS CHAUDS", "BRAKES OVERHEATING"), ATTENTION);
		if (chaleur.embrayage) ligne(L("EMBRAYAGE CHAUD", "CLUTCH OVERHEATING"), ATTENTION);
		if(!n) texte(L("AUCUNE ALERTE", "NO ACTIVE ALERTS"),g.x+0.008f*g.k,g.y+0.04f*g.k,fs,0,POSITIF);
	}

	// Bêta 3.5 : en-tête du panneau unique (d'après la maquette : barre de régime segmentée,
	// vitesse, rapport encadré, MOTEUR / EAU). Retourne le y sous l'en-tête.
	float dessinerEnteteUnique(const GeomWidget& g, float x0, float x1, float y)
	{
		const float s = g.s, fs = TAILLE_POLICE * s, lh = HAUTEUR_LIGNE * s;
		static const unsigned long ETEINT = 0xFF423A36, ZONE_ROUGE = 0xFF2B2B65, JAUNE = 0xFF38BDFF, VERT_T = 0xFF58DFA2, BLEU_T = 0xFFEEB953;
		const int maxi = std::max(g_event.m_iMaxRPM, g_event.m_iLimiter > 0 ? g_event.m_iLimiter + 500 : 12000);
		const int limite = g_event.m_iLimiter > 0 ? g_event.m_iLimiter : maxi;
		const int passage = g_event.m_iShiftRPM > 0 && g_event.m_iShiftRPM < limite ? g_event.m_iShiftRPM : static_cast<int>(limite * 0.85f);
		// Barre de régime : 30 segments
		constexpr int N = 30;
		const float esp = 0.12f * (x1 - x0) / N, larg = ((x1 - x0) - esp * (N - 1)) / N, hb = 0.62f * lh;
		y += 0.12f * lh;
		for (int i = 0; i < N; ++i) {
			const int tr = static_cast<int>((i + 0.5f) * maxi / N);
			const bool allume = g_rpm >= tr;
			unsigned long c = tr > limite ? ZONE_ROUGE : ETEINT;
			if (allume) c = tr > limite ? NEGATIF : tr > passage ? JAUNE : ACCENT;
			rectangle(x0 + i * (larg + esp), y, larg, hb, c);
		}
		y += hb + 0.08f * lh;
		char v[40];
		texte("0", x0, y, fs * 0.62f, 0, TERTIAIRE);
		snprintf(v, sizeof(v), L("%d tr/min", "%d RPM"), std::max(0, g_rpm));
		texte(v, (x0 + x1) / 2.0f, y, fs * 0.7f, 1, SECONDAIRE);
		snprintf(v, sizeof(v), "%d", maxi);
		texte(v, x1, y, fs * 0.62f, 2, TERTIAIRE);
		y += 0.8f * lh;
		// Vitesse (grande), rapport encadré, températures
		const float bloc = 3.1f * lh, l = x1 - x0;
		snprintf(v, sizeof(v), "%.0f", std::max(0.0f, g_vitesse) * 3.6f);
		texte(v, x0 + 0.27f * l, y + 0.05f * lh, fs * 2.55f, 1, PRIMAIRE, POLICE_GRASSE);
		AcquireSRWLockShared(&g_verrou);
		const EtatCasse etat = g_etatPublie.base;
		ReleaseSRWLockShared(&g_verrou);
		if (etat.actif && etat.facteurGaz < 0.995f && diagnosticGaz().usure < 0.995f)   // 3.1 : pas pour la seule qualité des pièces
			 snprintf(v, sizeof(v), L("KM/H  GAZ %.0f%%", "KM/H  GAS %.0f%%"), 100.0f * etat.facteurGaz);
		else snprintf(v, sizeof(v), "KM/H");
		texte(v, x0 + 0.27f * l, y + 2.35f * lh, fs * 0.62f, 1, etat.facteurGaz < 0.995f && etat.actif && diagnosticGaz().usure < 0.995f ? ATTENTION : TERTIAIRE);
		const float bx = x0 + 0.555f * l, bw = 0.2f * l, by = y + 0.1f * lh, bh = bloc - 0.2f * lh;
		rectangle(bx, by, bw, bh, avecAlpha(0xFF322925, 0.95f));
		const float e = 0.0018f * s;
		rectangle(bx, by, bw, e, ACCENT); rectangle(bx, by + bh - e, bw, e, ACCENT);
		rectangle(bx, by, e * CARRE, bh, ACCENT); rectangle(bx + bw - e * CARRE, by, e * CARRE, bh, ACCENT);
		if (g_rapport == 0) snprintf(v, sizeof(v), "N"); else snprintf(v, sizeof(v), "%d", g_rapport);
		texte(v, bx + bw / 2.0f, by + 0.15f * lh, fs * 2.0f, 1, ACCENT, POLICE_GRASSE);
		texte(L("RAPPORT", "GEAR"), bx + bw / 2.0f, by + bh - 0.68f * lh, fs * 0.5f, 1, TERTIAIRE);
		const float xt = x0 + 0.885f * l;
		const float alarme = g_event.m_afEngineTemperatureAlarm[1];
		const bool est = g_refroid.estimee();
		const float tm = g_tempMoteur, te = est ? g_refroid.temperature(g_tempEau) : g_tempEau;
		texte(L("MOTEUR", "ENGINE"), xt, y + 0.15f * lh, fs * 0.6f, 1, TERTIAIRE);
		snprintf(v, sizeof(v), "%s%.0f°", est ? "~" : "", tm);
		texte(v, xt, y + 0.72f * lh, fs * 0.95f, 1, alarme > 0.0f && tm > alarme ? NEGATIF : (alarme > 0.0f && tm > alarme - 10.0f ? ATTENTION : VERT_T), POLICE_GRASSE);
		texte(L("EAU", "WATER"), xt, y + 1.62f * lh, fs * 0.6f, 1, TERTIAIRE);
		snprintf(v, sizeof(v), "%s%.0f°", est ? "~" : "", te);
		texte(v, xt, y + 2.19f * lh, fs * 0.95f, 1, alarme > 0.0f && te > alarme ? NEGATIF : BLEU_T, POLICE_GRASSE);
		y += bloc;
		// Carrière (barre de progression)
		if (barreCarriereHud()) {
			const int i = prochainObjectifHud();
			float progression = 1.0f;
			if (i < NB_OBJECTIFS) {
				const double valeur = mesureA4(i);
				const int cible = std::max(1, g_ciblesA4[i]);
				progression = float(std::clamp(valeur / cible, 0.0, 1.0));
				snprintf(v, sizeof(v), "%.1f / %d %s", valeur, cible, uniteA4(i));
				texte(nomObjectifA4(i), x0, y + 0.1f * lh, fs * 0.66f, 0, SECONDAIRE, POLICE_GRASSE);
				texte(v, x1, y + 0.1f * lh, fs * 0.66f, 2, SECONDAIRE);
			} else texte(L("Objectifs atteints", "Goals completed"), x0, y + 0.1f * lh, fs * 0.66f, 0, POSITIF);
			rectangle(x0, y + 0.95f * lh, x1 - x0, 0.14f * lh, MUET);
			rectangle(x0, y + 0.95f * lh, (x1 - x0) * progression, 0.14f * lh, POSITIF);
			y += 1.35f * lh;
		}
		if (smartDash() && g_cfg.carbActif) {   // 3.1 : essence et autonomie sous les températures
			const float aut = g_carb.autonomie();
			const int a = g_carb.alerte();
			texte(L("ESSENCE", "FUEL"), x0, y + 0.12f * lh, fs * 0.72f, 0, TERTIAIRE);
			if (g_carb.dernier() < 0.0f) snprintf(v, sizeof(v), "-");
			else snprintf(v, sizeof(v), "%.1f L", g_carb.niveau());
			texte(v, x0 + 0.43f * l, y + 0.05f * lh, fs * 0.85f, 2, a >= 3 ? NEGATIF : a >= 1 ? ATTENTION : PRIMAIRE, POLICE_GRASSE);
			texte(L("AUT.", "RANGE"), x0 + 0.56f * l, y + 0.12f * lh, fs * 0.72f, 0, TERTIAIRE);
			if (aut >= 0.0f && g_carb.dernier() >= 0.0f) snprintf(v, sizeof(v), "%.0f min", std::min(aut, 999.0f));
			else snprintf(v, sizeof(v), "-");
			texte(v, x1, y + 0.05f * lh, fs * 0.85f, 2, a >= 2 ? ATTENTION : PRIMAIRE, POLICE_GRASSE);
			y += 1.0f * lh;
		}
		rectangle(x0, y + 0.05f * lh, x1 - x0, 0.0012f, avecAlpha(MUET, 0.8f));
		return y + 0.2f * lh;
	}

	// 3.1 : corps du Smart Dash : une ligne + une barre par grande pièce, puis la blessure du pilote
	float dessinerBarresDash(const GeomWidget& g, float x0, float x1, float y)
	{
		const float s = g.s, fs = TAILLE_POLICE * s, lh = HAUTEUR_LIGNE * s, hb = 0.2f * lh;
		char buf[48];
		auto couleur = [](float reste) { return reste <= 0.2f ? NEGATIF : reste <= 0.5f ? ATTENTION : POSITIF; };
		auto barre = [&](float yb, float xa, float xb, float frac, unsigned long c) {
			rectangle(xa, yb, xb - xa, hb, avecAlpha(MUET, 0.6f));
			rectangle(xa, yb, (xb - xa) * std::clamp(frac, 0.0f, 1.0f), hb, c);
		};
		// Le nom rétrécit s'il touche la valeur (langues aux mots longs)
		auto nomAjuste = [&](const char* nom, const char* val, unsigned long c) {
			const float place = (x1 - x0) - (strlen(val) + 1.5f) * LARGEUR_CAR * s * 0.92f;
			const float f = std::min(fs * 0.92f, fs * place / (std::max<size_t>(1, strlen(nom)) * LARGEUR_CAR * s));
			texte(nom, x0, y + (fs * 0.92f - f) / 2.0f, std::max(f, fs * 0.6f), 0, c);
		};
		auto ligne = [&](const char* nom, unsigned long cNom, const char* val, unsigned long cVal, float frac, unsigned long cBarre) {
			nomAjuste(nom, val, cNom);
			texte(val, x1, y, fs * 0.92f, 2, cVal, POLICE_GRASSE);
			y += 0.95f * lh;
			barre(y, x0, x1, frac, cBarre);
			y += 0.5f * lh;
		};
		// Moteur
		{
			const float sante = 1.0f - g_modele.usureMoteur() / 100.0f;
			const unsigned long c = g_modele.moteurCasse() ? NEGATIF : couleur(sante);
			const bool cl = g_cfg.alertes && sante <= 0.1f && !g_modele.moteurCasse() && !clignote();
			if (g_modele.moteurCasse()) snprintf(buf, sizeof(buf), "%s", L("CASSÉ", "BLOWN"));
			else snprintf(buf, sizeof(buf), "%.0f %%", sante * 100.0f);
			ligne(L("Moteur", "Engine"), SECONDAIRE, buf, cl ? PRIMAIRE : c, g_modele.moteurCasse() ? 0.0f : sante, c);
		}
		// Pneus AV / AR sur une ligne, deux demi-barres
		{
			float reste[2]; unsigned long c[2]; char t[2][16];
			for (int i = 0; i < 2; ++i) {
				const bool creve = i == 0 ? g_modele.pneuAvantCreve() : g_modele.pneuArriereCreve();
				reste[i] = creve ? 0.0f : 1.0f - g_pneus[i].usure() / 100.0f;
				c[i] = creve ? NEGATIF : couleur(reste[i]);
				if (creve) snprintf(t[i], sizeof(t[i]), "%s", L("CREVÉ", "FLAT"));
				else snprintf(t[i], sizeof(t[i]), "%.0f %%", reste[i] * 100.0f);
			}
			if (reste[0] <= 0.0f && reste[1] <= 0.0f && g_modele.pneuAvantCreve() && g_modele.pneuArriereCreve())
				snprintf(buf, sizeof(buf), "%s", L("CREVÉS", "FLAT"));
			else snprintf(buf, sizeof(buf), "%s / %s", t[0], t[1]);
			nomAjuste(L("Pneus AV / AR", "Tyres F / R"), buf, SECONDAIRE);
			texte(buf, x1, y, fs * 0.92f, 2, reste[0] < reste[1] ? c[0] : c[1], POLICE_GRASSE);
			y += 0.95f * lh;
			const float mi = (x0 + x1) / 2.0f, e = 0.006f * s;
			barre(y, x0, mi - e, reste[0], c[0]);
			barre(y, mi + e, x1, reste[1], c[1]);
			y += 0.5f * lh;
		}
		// Freins : ce qu'il reste ; CHAUDS en orange
		if (lignesFreins()) {
			const float reste = 1.0f - g_freins.pire() / 100.0f;   // 3.1 : plaquettes ou disque, le pire
			const bool chauds = g_freins.chauds();
			if (chauds) snprintf(buf, sizeof(buf), "%s %.0f %%", L("CHAUDS", "HOT"), reste * 100.0f);
			else snprintf(buf, sizeof(buf), "%.0f %%", reste * 100.0f);
			ligne(L("Freins", "Brakes"), SECONDAIRE, buf, chauds ? ATTENTION : couleur(reste), reste, chauds ? ATTENTION : couleur(reste));
		}
		if (lignesEmbrayage()) {
			const float reste = 1.0f - g_embrayage.usure() / 100.0f;
			const bool chaud = g_embrayage.chaud();
			if (chaud) snprintf(buf, sizeof(buf), "%s %.0f %%", L("CHAUD", "HOT"), reste * 100.0f);
			else snprintf(buf, sizeof(buf), "%.0f %%", reste * 100.0f);
			ligne(L("Embrayage", "Clutch"), SECONDAIRE, buf, chaud ? ATTENTION : couleur(reste), reste, chaud ? ATTENTION : couleur(reste));
		}
		// Chaîne : ce qu'il reste ; « à graisser / retendre » dans le nom
		if (ligneChaineDash()) {
			const float reste = 1.0f - g_chaine.usure() / 100.0f;
			const bool entretien = g_chaine.aEntretenir();
			if (g_chaine.cassee()) snprintf(buf, sizeof(buf), "%s", L("CASSÉE", "BROKEN"));
			else snprintf(buf, sizeof(buf), "%.0f %%", reste * 100.0f);
			const char* nom = !g_chaine.cassee() && g_chaine.jeuTotal() >= 80.0f ? L("Chaîne : SAUTE", "Chain: JUMPS")
			                : entretien ? L("Chaîne : entretien", "Chain: service") : L("Chaîne", "Chain");
			ligne(nom, entretien || g_chaine.jeuTotal() >= 80.0f ? ATTENTION : SECONDAIRE, buf, g_chaine.cassee() ? NEGATIF : couleur(reste),
			      g_chaine.cassee() ? 0.0f : reste, couleur(reste));
		}
		// Pilote : endurance (100 - fatigue), puis la blessure la plus grave
		if (piloteActif()) {
			const float endu = 1.0f - g_pilote.fatigue() / 100.0f;
			const bool tet = g_pilote.effets().brasTetanises;
			if (tet) snprintf(buf, sizeof(buf), "%s %.0f %%", L("TÉTANISÉ", "ARM PUMP"), endu * 100.0f);
			else snprintf(buf, sizeof(buf), "%.0f %%", endu * 100.0f);
			ligne(L("Endurance", "Stamina"), SECONDAIRE, buf, tet ? NEGATIF : couleur(endu), endu, tet ? NEGATIF : couleur(endu));
			const int i = blessureASoigner();
			if (i >= 0) {
				const pilote::Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
				char d[24]; dureeCourte(b.restant, d, sizeof(d));
				snprintf(buf, sizeof(buf), "%s %s", nomBlessure(b.type), d);
				texte(buf, x0, y, fs * 0.88f, 0, b.gravite >= pilote::GRAVE ? NEGATIF : ATTENTION);
				if (g_pilote.blessures.size() > 1) { snprintf(buf, sizeof(buf), "+%d", static_cast<int>(g_pilote.blessures.size()) - 1); texte(buf, x1, y, fs * 0.88f, 2, ATTENTION, POLICE_GRASSE); }
				y += lh;
			}
		}
		return y;
	}

	// 3.1 : pied du Smart Dash : heures de la moto, km parcourus, crédits
	void dessinerPiedDash(const GeomWidget& g, float x0, float x1)
	{
		const float s = g.s, fs = TAILLE_POLICE * s, lh = HAUTEUR_LIGNE * s;
		const float y = g.y + g.h - 1.25f * lh;
		rectangle(x0, y - 0.12f * lh, x1 - x0, 0.0012f, avecAlpha(MUET, 0.8f));
		char v[64];
		snprintf(v, sizeof(v), "%.1f h", g_heuresTotal);
		texte(v, x0, y + 0.08f * lh, fs * 0.8f, 0, SECONDAIRE);
		snprintf(v, sizeof(v), "%.0f km", g_kmA4);
		texte(v, (x0 + x1) / 2.0f, y + 0.08f * lh, fs * 0.8f, 1, SECONDAIRE);
		if (g_cfg.economie) { snprintf(v, sizeof(v), "%d cr", g_credits); texte(v, x1, y + 0.08f * lh, fs * 0.8f, 2, ACCENT, POLICE_GRASSE); }
		else texte(VERSION_MOD, x1, y + 0.08f * lh, fs * 0.7f, 2, TERTIAIRE);
	}

	// 3.1 : un voyant : éteint (gris) si tout va bien, orange à surveiller, rouge urgent ; valeur dessous
	struct Voyant { int sprite; char valeur[16]; int niveau; bool actif; };   // niveau : 0 OK, 1 orange, 2 rouge

	void remplirVoyants(Voyant v[NB_VOYANTS])
	{
		auto niv = [](float reste) { return reste <= 0.2f ? 2 : reste <= 0.5f ? 1 : 0; };
		auto pct = [](char* b, float reste) { snprintf(b, 16, "%.0f%%", std::clamp(reste, 0.0f, 1.0f) * 100.0f); };
		for (int i = 0; i < NB_VOYANTS; ++i) { v[i].sprite = SPR_V_MOTEUR + i; v[i].valeur[0] = '\0'; v[i].niveau = 0; v[i].actif = true; }
		// Les voyants en plus (embrayage, filtre, jantes, joints) : calculés d'abord ; masqués, ils allument
		// le voyant de base le plus proche (moteur, pneus, freins) pour qu'aucun problème ne passe inaperçu.
		if (g_cfg.niveauEmbrayage == EMBRAYAGE_DESACTIVE) { v[8].actif = false; snprintf(v[8].valeur, 16, "-"); }
		else {
			const float r = 1.0f - g_embrayage.usure() / 100.0f;
			pct(v[8].valeur, r); v[8].niveau = std::max(niv(r), g_embrayage.chaud() ? 1 : 0);
		}
		if (g_cfg.niveauEntretien == 4) { v[9].actif = false; snprintf(v[9].valeur, 16, "-"); }
		else {
			const float r = 1.0f - g_filtre.encrassement() / 100.0f;
			pct(v[9].valeur, r); v[9].niveau = g_filtre.encrassement() >= 90.0f ? 2 : g_filtre.encrassement() >= 70.0f ? 1 : 0;
		}
		if (g_cfg.niveauRoues == 4) { v[10].actif = false; snprintf(v[10].valeur, 16, "-"); }
		else {
			const float voile = std::max(g_roues.voile(0), g_roues.voile(1));
			if (ligneJantes()) snprintf(v[10].valeur, 16, "%.0f%%", voile); else snprintf(v[10].valeur, 16, "OK");
			v[10].niveau = voile >= 50.0f ? 2 : ligneJantes() || ligneRoulements() ? 1 : 0;
			if (g_chocs.guidonTordu()) v[10].niveau = std::max(v[10].niveau, 1);   // guidon : avec les roues
		}
		if (g_cfg.niveauEntretien == 4) { v[11].actif = false; snprintf(v[11].valeur, 16, "-"); }
		else {
			if (g_joints.fuient()) snprintf(v[11].valeur, 16, "%s", L("FUITE", "LEAK")); else snprintf(v[11].valeur, 16, "OK");
			v[11].niveau = g_joints.fuient() ? (g_joints.usure() >= 80.0f ? 2 : 1) : 0;
		}
		{	// Moteur (+ pot, vidange ; + embrayage et filtre s'ils n'ont pas leur voyant)
			const float r = 1.0f - g_modele.usureMoteur() / 100.0f;
			if (g_modele.moteurCasse()) { snprintf(v[0].valeur, 16, "%s", L("CASSÉ", "BLOWN")); v[0].niveau = 2; }
			else { pct(v[0].valeur, r); v[0].niveau = niv(r); }
			int autre = 0;
			if (lignePot()) autre = std::max(autre, g_pot.cabosse() >= 60.0f ? 2 : 1);
			if (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && g_huile4T.aFaire()) autre = std::max(autre, 1);
			if (!voyantAffiche(8) && v[8].actif) autre = std::max(autre, v[8].niveau);
			if (!voyantAffiche(9) && v[9].actif) autre = std::max(autre, std::min(1, v[9].niveau));
			v[0].niveau = std::max(v[0].niveau, autre);
			// 3.1 : rodage en cours : le temps restant à la place du pourcentage
			const rodage::Etat& rm = g_rodage.e[rodage::MOTEUR];
			if (rm.actif() && !g_modele.moteurCasse())
				snprintf(v[0].valeur, 16, "%s %d:%02d", L("ROD", "RUN"), static_cast<int>(rm.restant) / 60, static_cast<int>(rm.restant) % 60);
		}
		if (v[8].actif && g_rodage.e[rodage::EMBRAYAGE].actif()) {   // 3.1 : rodage de l'embrayage
			const float t = g_rodage.e[rodage::EMBRAYAGE].restant;
			snprintf(v[8].valeur, 16, "%s %d:%02d", L("ROD", "RUN"), static_cast<int>(t) / 60, static_cast<int>(t) % 60);
		}
		{	// Pneus : le plus usé des deux (+ jantes, roulements et guidon s'ils n'ont pas leur voyant)
			const bool cav = g_modele.pneuAvantCreve(), car = g_modele.pneuArriereCreve();
			const float r = std::min(cav ? 0.0f : 1.0f - g_pneus[0].usure() / 100.0f, car ? 0.0f : 1.0f - g_pneus[1].usure() / 100.0f);
			if (cav || car) { snprintf(v[1].valeur, 16, "%s", cav && car ? L("CREVÉS", "FLAT") : cav ? L("AV CREVÉ", "F FLAT") : L("AR CREVÉ", "R FLAT")); v[1].niveau = 2; }
			else { pct(v[1].valeur, r); v[1].niveau = niv(r); }
			if (!voyantAffiche(10) && v[10].actif) v[1].niveau = std::max(v[1].niveau, v[10].niveau);
			else if (!voyantAffiche(10) && g_chocs.guidonTordu()) v[1].niveau = std::max(v[1].niveau, 1);
		}
		if (g_cfg.niveauFreins == FREINS_DESACTIVES) { v[2].actif = false; snprintf(v[2].valeur, 16, "-"); }
		else {
			const float r = 1.0f - g_freins.pire() / 100.0f;   // 3.1 : plaquettes ou disque
			pct(v[2].valeur, r); v[2].niveau = std::max(niv(r), g_freins.chauds() ? 1 : 0);
		}
		// Joints de fourche qui fuient : l'huile salit le frein avant (voyant freins s'ils n'ont pas le leur)
		if (!voyantAffiche(11) && v[11].actif && v[11].niveau) v[2].niveau = std::max(v[2].niveau, 1);
		if (g_cfg.niveauChaine == CHAINE_DESACTIVEE) { v[3].actif = false; snprintf(v[3].valeur, 16, "-"); }
		else if (g_chaine.cassee()) { snprintf(v[3].valeur, 16, "%s", L("CASSÉE", "BROKEN")); v[3].niveau = 2; }
		else {
			const float r = 1.0f - g_chaine.usure() / 100.0f;
			pct(v[3].valeur, r);
			v[3].niveau = std::max(niv(r), g_chaine.jeuTotal() >= 80.0f ? 2 : g_chaine.aEntretenir() ? 1 : 0);
		}
		{	// Température du moteur (alarme du jeu)
			const float alarme = g_event.m_afEngineTemperatureAlarm[1];
			const bool est = g_refroid.estimee();
			snprintf(v[4].valeur, 16, "%s%.0f°", est ? "~" : "", g_tempMoteur);
			if (alarme > 0.0f && std::isfinite(g_tempMoteur)) v[4].niveau = g_tempMoteur > alarme ? 2 : g_tempMoteur > alarme - 10.0f ? 1 : 0;
		}
		if (!g_cfg.carbActif) { v[5].actif = false; snprintf(v[5].valeur, 16, "-"); }
		else {
			if (g_carb.dernier() < 0.0f) snprintf(v[5].valeur, 16, "-");
			else snprintf(v[5].valeur, 16, "%.1fL", g_carb.niveau());
			const int a = g_carb.alerte();
			v[5].niveau = a >= 3 ? 2 : a >= 1 ? 1 : 0;
		}
		{	// Liquide de refroidissement (+ radiateur percé)
			snprintf(v[6].valeur, 16, "%.0f%%", g_refroid.niveau());
			v[6].niveau = g_refroid.niveau() < 40.0f ? 2 : g_refroid.bas() ? 1 : 0;
			if (g_chocs.radiateurPerce()) v[6].niveau = std::max(v[6].niveau, g_chocs.fuite() >= 50.0f ? 2 : 1);
		}
		if (!piloteActif()) { v[7].actif = false; snprintf(v[7].valeur, 16, "-"); }
		else {	// Pilote : endurance ; blessure grave ou bras tétanisés = rouge
			const float r = 1.0f - g_pilote.fatigue() / 100.0f;
			snprintf(v[7].valeur, 16, "%.0f%%", r * 100.0f);
			v[7].niveau = niv(r);
			const int i = blessureASoigner();
			if (i >= 0) v[7].niveau = std::max(v[7].niveau, g_pilote.blessures[static_cast<size_t>(i)].gravite >= pilote::GRAVE ? 2 : 1);
			const pilote::Effets ep = g_pilote.effets();
			if (ep.brasTetanises) v[7].niveau = 2;
			if (ep.deshydrate) {   // pilote 0.3 : déshydraté = orange (rouge sous 25 %), « EAU » à la place de l'endurance
				v[7].niveau = std::max(v[7].niveau, g_pilote.eau() < 25.0f ? 2 : 1);
				if (!ep.brasTetanises) snprintf(v[7].valeur, 16, "%s", L("EAU", "WATER"));
			}
		}
	}
	// 3.1 : voyants à dessiner (choisis dans l'onglet VOYANTS ; « cacher les éteints » ne garde que les allumés)
	int voyantsADessiner(const Voyant v[NB_VOYANTS], int liste[NB_VOYANTS])
	{
		int n = 0;
		for (int i = 0; i < NB_VOYANTS; ++i)
			if (voyantAffiche(i) && (!g_cfg.voyCacher || (v[i].actif && v[i].niveau > 0))) liste[n++] = i;
		return n;
	}
	int rangeesVoyants()
	{
		Voyant v[NB_VOYANTS]; int l[NB_VOYANTS];
		remplirVoyants(v);
		const int n = voyantsADessiner(v, l);
		return n ? (n + 3) / 4 : 0;
	}
	float celluleVoyant() { return g_cfg.voyChiffres ? 2.75f : 1.95f; }

	void dessinerVoyants(const GeomWidget& g)
	{
		const float s = g.s, fs = TAILLE_POLICE * s, lh = HAUTEUR_LIGNE * s, cw = LARGEUR_CAR * s;
		const float x0 = g.x + cw, x1 = g.x + g.l - cw;
		float y = g.y + 0.45f * lh;
		if (!g_cfg.actif) {
			texte(L("CASSE", "DAMAGE"), x0, y + 0.5f * lh, fs, 0, SECONDAIRE);
			texte(L("DÉSACTIVÉE", "OFF"), x1, y + 0.5f * lh, fs, 2, ATTENTION);
			return;
		}
		char b[32];
		if (g_cfg.vitesseVoyants) {   // vitesse (grande) et rapport encadré
			const float l = x1 - x0;
			snprintf(b, sizeof(b), "%.0f", std::max(0.0f, g_vitesse) * 3.6f);
			texte(b, x0 + 0.3f * l, y, fs * 2.3f, 1, PRIMAIRE, POLICE_GRASSE);
			texte("KM/H", x0 + 0.3f * l, y + 2.15f * lh, fs * 0.6f, 1, TERTIAIRE);
			const float bx = x0 + 0.62f * l, bw = 0.24f * l, by = y + 0.05f * lh, bh = 2.6f * lh, e = 0.0018f * s;
			rectangle(bx, by, bw, e, ACCENT); rectangle(bx, by + bh - e, bw, e, ACCENT);
			rectangle(bx, by, e * CARRE, bh, ACCENT); rectangle(bx + bw - e * CARRE, by, e * CARRE, bh, ACCENT);
			if (g_rapport == 0) snprintf(b, sizeof(b), "N"); else snprintf(b, sizeof(b), "%d", g_rapport);
			texte(b, bx + bw / 2.0f, by + 0.25f * lh, fs * 1.9f, 1, ACCENT, POLICE_GRASSE);
			y += 3.0f * lh;
		}
		static const unsigned long ETEINT = 0xFF4A4A4A;
		Voyant v[NB_VOYANTS]; int liste[NB_VOYANTS];
		remplirVoyants(v);
		const int nv = voyantsADessiner(v, liste);
		const float cl = (x1 - x0) / 4.0f, hi = 1.45f * lh, ce = celluleVoyant();
		if (!nv) texte(L("TOUT VA BIEN", "ALL GOOD"), (x0 + x1) / 2.0f, y + 0.15f * lh, fs * 0.85f, 1, POSITIF, POLICE_GRASSE);
		for (int k = 0; k < nv; ++k) {
			const int i = liste[k];
			const float cx = x0 + cl * (static_cast<float>(k % 4) + 0.5f);
			const float cy = y + ce * lh * static_cast<float>(k / 4);
			const bool clign = v[i].niveau == 2 && g_cfg.alertes && !clignote();
			const unsigned long ci = !v[i].actif ? avecAlpha(ETEINT, 0.5f) : v[i].niveau == 2 ? (clign ? avecAlpha(NEGATIF, 0.55f) : NEGATIF)
			                       : v[i].niveau == 1 ? ATTENTION : ETEINT;
			icone(v[i].sprite, cx - hi * CARRE / 2.0f, cy, hi, ci);
			if (!g_cfg.voyChiffres) continue;
			const unsigned long cv = !v[i].actif ? MUET : v[i].niveau == 2 ? NEGATIF : v[i].niveau == 1 ? ATTENTION : TERTIAIRE;
			const float fv = std::min(fs * 0.78f, fs * 0.78f * (cl * 0.95f) / (std::max<size_t>(1, strlen(v[i].valeur)) * cw * 0.78f));
			texte(v[i].valeur, cx, cy + hi + 0.12f * lh + (fs * 0.78f - fv) / 2.0f, fv, 1, cv, v[i].niveau ? POLICE_GRASSE : POLICE_NORMALE);
		}
		y += (nv ? ((nv + 3) / 4) * ce : 1.2f) * lh;
		if (g_reparationRestante > 0.0f) {   // réparation en cours : temps et barre
			if (g_reparationBouge) texte(L("ARRÊTE-TOI POUR RÉPARER", "STOP TO REPAIR"), (x0 + x1) / 2.0f, y, fs * 0.85f, 1, ATTENTION, POLICE_GRASSE);
			else {
				snprintf(b, sizeof(b), "%.0f s", std::ceil(g_reparationRestante));
				icone(SPR_CLE, x0, y + 0.05f * lh, 0.8f * lh, ACCENT);
				texte(b, x1, y, fs * 0.9f, 2, ACCENT, POLICE_GRASSE);
				const float p = 1.0f - g_reparationRestante / std::max(1.0f, g_reparationTotale);
				rectangle(x0 + 0.9f * lh * CARRE, y + 0.45f * lh, (x1 - x0 - 6.0f * cw) * p, 0.14f * lh, ACCENT);
			}
		}
	}

	void dessinerWidget()
	{
		const GeomWidget g = geomWidget();
		const float s = g.s, fs = TAILLE_POLICE * s, lh = HAUTEUR_LIGNE * s, cw = LARGEUR_CAR * s;
		const float x0 = g.x + cw, x1 = g.x + g.l - cw;

		if (g_cfg.opacite > 0) rectangle(g.x, g.y, g.l, g.h, avecAlpha(FOND_UI, g_cfg.opacite / 10.0f));
		rectangle(g.x, g.y, g.l, 0.0025f * s, ACCENT);
		// Danger imminent : cadre rouge qui clignote
		if (dangerImminent() && clignote()) {
			const float e = 0.0025f;
			rectangle(g.x, g.y, g.l, e, NEGATIF);
			rectangle(g.x, g.y + g.h - e, g.l, e, NEGATIF);
			rectangle(g.x, g.y, e * CARRE, g.h, NEGATIF);
			rectangle(g.x + g.l - e * CARRE, g.y, e * CARRE, g.h, NEGATIF);
		}

		if (voyants()) { dessinerVoyants(g); return; }   // 3.1
		float y = g.y;
		if (g_cfg.hudUnique) {
			y = dessinerEnteteUnique(g, x0, x1, y);   // Bêta 3.5 : régime, vitesse, rapport, températures, carrière
		} else {
			// Titre : icône + « Moteur » en EnterSansman
			const float ti = fs * 1.1f;
			icone(SPR_JAUGE, x0, y + (2.0f * lh - ti) / 2.0f, ti, PRIMAIRE);
			texte(L("Moteur", "Engine"), x0 + ti * CARRE + cw, y + (2.0f * lh - 1.5f * fs) / 2.0f, 1.5f * fs, 0, PRIMAIRE, POLICE_TITRE);
			y += 2.0f * lh;
		}

		if (!g_cfg.actif) {
			texte(L("CASSE", "DAMAGE"), x0, y, fs, 0, SECONDAIRE);
			texte(L("DÉSACTIVÉE", "OFF"), x1, y, fs, 2, ATTENTION);
			return;
		}
		const bool dash = smartDash();   // 3.1
		const float hb = 0.25f * lh;
		char buf[32];
		if (dash) { y = dessinerBarresDash(g, x0, x1, y); dessinerPiedDash(g, x0, x1); }
		else {
		// Moteur : valeur + barre
		const float usure = g_modele.usureMoteur();
		const float sante = 1.0f - usure / 100.0f;
		const unsigned long cMoteur = usure >= 80.0f ? NEGATIF : (usure >= 50.0f ? ATTENTION : POSITIF);
		const bool moteurClignote = g_cfg.alertes && usure >= 90.0f && !g_modele.moteurCasse() && !clignote();
		if (g_modele.moteurCasse()) snprintf(buf, sizeof(buf), "%s", L("CASSÉ", "BLOWN"));
		else snprintf(buf, sizeof(buf), "%.0f%%", sante * 100.0f);
		texte(L("MOTEUR", "ENGINE"), x0, y, fs, 0, SECONDAIRE);
		texte(buf, x1, y, fs, 2, moteurClignote ? PRIMAIRE : cMoteur, POLICE_GRASSE);
		y += lh;
		rectangle(x0, y + 0.1f * lh, x1 - x0, hb, avecAlpha(MUET, 0.6f));
		rectangle(x0, y + 0.1f * lh, (x1 - x0) * std::clamp(sante, 0.0f, 1.0f), hb, cMoteur);
		y += 0.5f * lh;

		// Pneus : comme le moteur, ce qu'il reste + une barre ; CREVÉ prend le dessus
		for (int i = 0; i < 2; ++i) {
			const bool creve = i == 0 ? g_modele.pneuAvantCreve() : g_modele.pneuArriereCreve();
			const float u = g_pneus[i].usure(), reste = 1.0f - u / 100.0f;
			const unsigned long c = creve || u >= 80.0f ? NEGATIF : (u >= 50.0f ? ATTENTION : POSITIF);
			texte(i == 0 ? L("PNEU AV", "FRONT TYRE") : L("PNEU AR", "REAR TYRE"), x0, y, fs, 0, SECONDAIRE);
			if (creve) texte(L("CREVÉ", "FLAT"), x1, y, fs, 2, NEGATIF, POLICE_GRASSE);
			else { snprintf(buf, sizeof(buf), "%.0f%%", reste * 100.0f); texte(buf, x1, y, fs, 2, c, POLICE_GRASSE); }
			y += lh;
			rectangle(x0, y + 0.1f * lh, x1 - x0, hb, avecAlpha(MUET, 0.6f));
			rectangle(x0, y + 0.1f * lh, (x1 - x0) * (creve ? 0.0f : std::clamp(reste, 0.0f, 1.0f)), hb, c);
			y += 0.5f * lh;
		}

		// Chaîne (à partir de 50 % d'usure)
		if (ligneChaine()) {
			texte(L("CHAÎNE", "CHAIN"), x0, y, fs, 0, SECONDAIRE);
			if (g_chaine.cassee()) texte(L("CASSÉE", "BROKEN"), x1, y, fs, 2, NEGATIF, POLICE_GRASSE);
			else {
				snprintf(buf, sizeof(buf), "%.0f%%", 100.0f - g_chaine.usure());
				const bool cl = g_cfg.alertes && g_chaine.usure() >= 90.0f && !clignote();
				texte(buf, x1, y, fs, 2, cl ? PRIMAIRE : (g_chaine.usure() >= 80.0f ? NEGATIF : ATTENTION), POLICE_GRASSE);
			}
			y += lh;
		}
		}   // fin du corps classique (3.1)

		// 2.1 : radiateur percé et guidon tordu
		if (g_chocs.radiateurPerce()) {
			texte(L("RADIATEUR", "RADIATOR"), x0, y, fs, 0, SECONDAIRE);
			const float fuiteGauche = g_chocs.fuite(0), dr = g_chocs.fuite(1);
			if (fuiteGauche >= 1.0f && dr >= 1.0f) snprintf(buf, sizeof(buf), L("G+D %.0f%%", "L+R %.0f%%"), g_chocs.fuite());
			else if (fuiteGauche >= 1.0f) snprintf(buf, sizeof(buf), L("FUIT G %.0f%%", "LEAK L %.0f%%"), fuiteGauche);
			else snprintf(buf, sizeof(buf), L("FUIT D %.0f%%", "LEAK R %.0f%%"), dr);
			texte(buf, x1, y, fs, 2, g_chocs.fuite() >= 50.0f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (g_chocs.guidonTordu()) {
			texte(L("GUIDON", "HANDLEBAR"), x0, y, fs, 0, SECONDAIRE);
			texte(L("TORDU", "BENT"), x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		// Bêta 3.1 : filtre à air (à partir de 40 %) et joints de fourche qui fuient
		if (ligneFiltre()) {
			texte(L("FILTRE", "FILTER"), x0, y, fs, 0, SECONDAIRE);
			snprintf(buf, sizeof(buf), "%.0f%%", g_filtre.encrassement());
			texte(buf, x1, y, fs, 2, g_filtre.encrassement() >= 70.0f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (ligneJoints()) {
			texte(L("FOURCHE", "FORK"), x0, y, fs, 0, SECONDAIRE);
			texte(L("FUIT", "LEAKS"), x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		// Bêta 3.2 : jantes voilées, roulements avec du jeu, pot cabossé, liquide
		if (ligneJantes()) {
			texte(L("JANTE", "RIM"), x0, y, fs, 0, SECONDAIRE);
			if (g_roues.voilee(0) && g_roues.voilee(1)) snprintf(buf, sizeof(buf), "%s", L("AV+AR VOILÉES", "F+R BENT"));
			else snprintf(buf, sizeof(buf), "%s", g_roues.voilee(0) ? L("AV VOILÉE", "FRONT BENT") : L("AR VOILÉE", "REAR BENT"));
			texte(buf, x1, y, fs, 2, std::max(g_roues.voile(0), g_roues.voile(1)) >= 50.0f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (ligneRoulements()) {
			texte(L("ROULEMENT", "BEARING"), x0, y, fs, 0, SECONDAIRE);
			texte(L("JEU", "PLAY"), x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (lignePot()) {
			texte(L("ÉCHAPPEMENT", "EXHAUST"), x0, y, fs, 0, SECONDAIRE);
			snprintf(buf, sizeof(buf), "%.0f%%", g_pot.cabosse());
			texte(buf, x1, y, fs, 2, g_pot.cabosse() >= 60.0f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (!dash && !g_cfg.detailsMeca && g_cfg.carbActif && g_carb.alerte() >= 1) {   // Bêta 3.4 (Smart Dash : dans l'en-tête)
			texte(L("ESSENCE", "FUEL"), x0, y, fs, 0, SECONDAIRE);
			snprintf(buf, sizeof(buf), "%.1f L", g_carb.niveau());
			texte(buf, x1, y, fs, 2, g_carb.alerte() >= 3 ? NEGATIF : ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && g_huile4T.aFaire()) {
			texte(L("VIDANGE", "OIL CHANGE"), x0, y, fs, 0, SECONDAIRE);
			texte(L("À FAIRE", "DUE"), x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
			y += lh;
		}
		if (ligneLiquide() && !g_cfg.detailsMeca) {
			texte(L("LIQUIDE", "COOLANT"), x0, y, fs, 0, SECONDAIRE);
			snprintf(buf, sizeof(buf), "%.0f%%", g_refroid.niveau());
			texte(buf, x1, y, fs, 2, g_refroid.niveau() < 40.0f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			y += lh;
		}

		// Freins : efficacité, ou CHAUDS (Smart Dash : déjà en barre)
		if (!dash && lignesFreins()) {
			const float ff = g_freins.facteur();
			texte(L("FREINS", "BRAKES"), x0, y, fs, 0, SECONDAIRE);
			if (g_freins.chauds()) texte(L("CHAUDS", "HOT"), x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
			else if (ff >= 0.999f) texte("OK", x1, y, fs, 2, PRIMAIRE);
			else {
				snprintf(buf, sizeof(buf), "%.0f%%", ff * 100.0f);
				texte(buf, x1, y, fs, 2, ff <= 0.7f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			}
			y += lh;
			// Jauge de chauffe, comme celle du moteur : verte, orange, puis rouge (freinage affaibli)
			const float ch = g_freins.chaleur();
			const unsigned long cChauffe = ch > 0.5f ? NEGATIF : (ch > 0.35f ? ATTENTION : POSITIF);
			rectangle(x0, y + 0.1f * lh, x1 - x0, hb, avecAlpha(MUET, 0.6f));
			rectangle(x0, y + 0.1f * lh, (x1 - x0) * std::clamp(ch, 0.0f, 1.0f), hb, cChauffe);
			// Repère du seuil où les freins commencent à faiblir
			rectangle(x0 + (x1 - x0) * 0.5f - 0.0006f, y, 0.0012f, hb + 0.2f * lh, avecAlpha(PRIMAIRE, 0.7f));
			y += 0.5f * lh;
		}

		// Embrayage : comme les freins, jauge de chauffe (il chauffe quand il patine)
		if (!dash && lignesEmbrayage()) {
			const float fe = g_embrayage.facteurGaz();
			texte(L("EMBRAYAGE", "CLUTCH"), x0, y, fs, 0, SECONDAIRE);
			if (g_embrayage.chaud()) texte(L("CHAUD", "HOT"), x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
			else if (fe >= 0.999f) texte("OK", x1, y, fs, 2, PRIMAIRE);
			else {
				snprintf(buf, sizeof(buf), "%.0f%%", fe * 100.0f);
				texte(buf, x1, y, fs, 2, fe <= 0.7f ? NEGATIF : ATTENTION, POLICE_GRASSE);
			}
			y += lh;
			const float ch = g_embrayage.chaleur();
			const unsigned long cChauffe = ch > 0.6f ? NEGATIF : (ch > 0.4f ? ATTENTION : POSITIF);
			rectangle(x0, y + 0.1f * lh, x1 - x0, hb, avecAlpha(MUET, 0.6f));
			rectangle(x0, y + 0.1f * lh, (x1 - x0) * std::clamp(ch, 0.0f, 1.0f), hb, cChauffe);
			rectangle(x0 + (x1 - x0) * 0.6f - 0.0006f, y, 0.0012f, hb + 0.2f * lh, avecAlpha(PRIMAIRE, 0.7f));
			y += 0.5f * lh;
		}

		// Bêta 3.2 : détails mécaniques. « ~ » = estimation du mod ; sans « ~ » = valeur du jeu
		if (g_cfg.detailsMeca) {
			rectangle(x0, y + 0.1f * lh, x1 - x0, 0.0012f, avecAlpha(MUET, 0.8f));
			y += 0.3f * lh;
			const float alarme = g_event.m_afEngineTemperatureAlarm[1];
			auto ligneD = [&](const char* nom, const char* val, unsigned long c) {
				texte(nom, x0, y, fs * 0.9f, 0, TERTIAIRE);
				texte(val, x1, y, fs * 0.9f, 2, c, POLICE_GRASSE);
				y += lh;
			};
			(void)alarme;
			// 3.5.1 : températures estimées des freins, de l'embrayage, de l'amortisseur et pression des pneus
			// retirées (peu utiles en roulant). Les freins et l'embrayage chauds restent signalés sur leur ligne.
			snprintf(buf, sizeof(buf), "%.0f%%", g_refroid.niveau());
			ligneD(L("LIQUIDE", "COOLANT"), buf, g_refroid.niveau() < 40.0f ? NEGATIF : (g_refroid.bas() ? ATTENTION : PRIMAIRE));
			if (g_cfg.carbActif && !dash) {   // Bêta 3.4 : niveau du jeu, autonomie estimée (Smart Dash : en-tête)
				const float aut = g_carb.autonomie();
				if (g_carb.dernier() < 0.0f) snprintf(buf, sizeof(buf), "-");
				else if (aut >= 0.0f) snprintf(buf, sizeof(buf), "%.1fL %.0fmin", g_carb.niveau(), std::min(aut, 999.0f));
				else snprintf(buf, sizeof(buf), "%.1f L", g_carb.niveau());
				const int a = g_carb.alerte();
				ligneD(L("ESSENCE", "FUEL"), buf, a >= 3 ? NEGATIF : a >= 1 ? ATTENTION : PRIMAIRE);
			}
		}

		// 3.0 RC7 : pilote (fatigue) et sa blessure la plus grave (Smart Dash : endurance en barre)
		if (!dash && piloteActif()) {
			const float f = g_pilote.fatigue();
			const pilote::Effets ep = g_pilote.effets();
			const bool tet = ep.brasTetanises;
			texte(L("PILOTE", "RIDER"), x0, y, fs, 0, SECONDAIRE);
			// 3.1 : quel bras est tétanisé
			const char* quel = ep.bras[0] && ep.bras[1] ? L("TÉTANISÉ", "ARM PUMP") : ep.bras[0] ? L("BRAS G", "L ARM") : L("BRAS D", "R ARM");
			if (tet) snprintf(buf, sizeof(buf), "%s %.0f%%", quel, f);
			else snprintf(buf, sizeof(buf), "%.0f%%", f);
			texte(buf, x1, y, fs, 2, tet ? NEGATIF : f >= 50.0f ? ATTENTION : PRIMAIRE, POLICE_GRASSE);
			y += lh;
			if (ep.deshydrate) {   // 3.1 : hydratation, seulement quand elle compte
				texte(L("EAU", "WATER"), x0, y, fs * 0.9f, 0, SECONDAIRE);
				snprintf(buf, sizeof(buf), "%.0f%%", g_pilote.eau());
				texte(buf, x1, y, fs * 0.9f, 2, g_pilote.eau() < 25.0f ? NEGATIF : ATTENTION, POLICE_GRASSE);
				y += lh;
			}
			const int i = blessureASoigner();
			if (i >= 0) {
				const pilote::Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
				char d[24]; dureeCourte(b.restant, d, sizeof(d));
				snprintf(buf, sizeof(buf), "%s %s", nomBlessure(b.type), d);
				texte(buf, x0, y, fs * 0.9f, 0, b.gravite >= pilote::GRAVE ? NEGATIF : ATTENTION);
				if (g_pilote.blessures.size() > 1) { snprintf(buf, sizeof(buf), "+%d", static_cast<int>(g_pilote.blessures.size()) - 1); texte(buf, x1, y, fs * 0.9f, 2, ATTENTION, POLICE_GRASSE); }
				y += lh;
			}
		}

		// 3.8 : pourquoi les gaz sont limités (le pourcentage « GAZ » est déjà affiché près de la vitesse)
		if (ligneCauseGaz()) {
			const auto gaz = diagnosticGaz();
			char cause[64];
			texteCauseGaz(gaz.cause, cause, sizeof(cause));
			texte(cause, x0, y, fs * 0.9f, 0, ATTENTION, POLICE_GRASSE);
			y += lh;
		}

		// Réparation en cours : temps restant et barre, ou « ARRÊTE-TOI »
		if (g_reparationRestante > 0.0f) {
			if (g_reparationBouge) {
				texte(L("ARRÊTE-TOI POUR RÉPARER", "STOP TO REPAIR"), (x0 + x1) / 2.0f, y, fs * 0.9f, 1, ATTENTION, POLICE_GRASSE);
			} else {
				snprintf(buf, sizeof(buf), "%.0f s", std::ceil(g_reparationRestante));
				icone(SPR_CLE, x0, y + 0.1f * lh, 0.8f * lh, ACCENT);
				texte(L("RÉPARATION", "REPAIRING"), x0 + 0.8f * lh * CARRE + cw * 0.6f, y, fs, 0, ACCENT);
				texte(buf, x1, y, fs, 2, ACCENT, POLICE_GRASSE);
				const float p = 1.0f - g_reparationRestante / std::max(1.0f, g_reparationTotale);
				rectangle(x0, y + 0.92f * lh, (x1 - x0) * p, 0.12f * lh, ACCENT);
			}
			return;
		}

		// Ligne d'alerte : message récent, sinon comment réparer
		if (g_message[0] && GetTickCount64() < g_finMessage) {
			texte(g_message, (x0 + x1) / 2.0f, y, fs * 0.9f, 1, g_couleurMessage, POLICE_GRASSE);
		} else if (aAlerter()) {
			char nom[48];
			nomRaccourci(g_cfg.toucheReparation, nom, sizeof(nom));
			const bool touche = toucheRapide();
			snprintf(buf, sizeof(buf), "%.31s", touche ? nom : L("AU STAND", "IN PITS"));
			icone(SPR_CLE, x0, y + 0.1f * lh, 0.8f * lh, ATTENTION);
			// Touche au nom long (« Ctrl+Maj+0 (PAVÉ NUM.) ») : pas la place pour « RÉPARER »,
			// et au-delà de la place à droite de la clé, le nom est raccourci
			const char* mot = L("RÉPARER", "REPAIR");
			constexpr size_t PLACE = 18;   // caractères entre l'icône et le bord (avec une marge)
			if (strlen(buf) + 1 + strlen(mot) <= PLACE) texte(mot, x0 + 0.8f * lh * CARRE + cw * 0.6f, y, fs, 0, ATTENTION);
			else if (strlen(buf) > PLACE - 1) snprintf(buf + PLACE - 4, sizeof(buf) - (PLACE - 4), "...");
			texte(buf, x1, y, fs, 2, ATTENTION, POLICE_GRASSE);
		}
	}

	// --- Bilan (onglet du menu et panneau de fin de course) -----------------------------
	struct LigneBilan { const char* libelle; char valeur[64]; unsigned long couleur; bool section; };
	constexpr int MAX_LIGNES_BILAN = 40;
	LigneBilan g_lignesBilan[MAX_LIGNES_BILAN];

	bool manetteDetectee() { return g_derniereLectureManette && GetTickCount64() - g_derniereLectureManette < 3000; }

	int remplirBilan(bool infosMoto)
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		const Bilan& b = g_bilan;
		constexpr size_t T = sizeof(LigneBilan::valeur);
		section(L("CETTE SORTIE", "THIS RUN"));
		snprintf(ligne(L("Temps et distance", "Time and distance"), PRIMAIRE), T, "%d:%02d  -  %.1f km",
		         static_cast<int>(b.temps) / 60, static_cast<int>(b.temps) % 60, b.distance / 1000.0f);
		auto usure = [&](const char* t, float u) { snprintf(ligne(t, u >= 20.0f ? NEGATIF : (u >= 5.0f ? ATTENTION : PRIMAIRE)), T, "+%.1f %%", u); };
		usure(L("Usure moteur", "Engine wear"), b.usureMoteur);
		auto deux = [&](const char* t, float a, float c) {
			const float m = std::max(a, c);
			snprintf(ligne(t, m >= 20.0f ? NEGATIF : (m >= 5.0f ? ATTENTION : PRIMAIRE)), T, "+%.1f %% / +%.1f %%", a, c);
		};
		deux(L("Usure pneus av. / arr.", "Tyre wear front / rear"), b.usurePneus[0], b.usurePneus[1]);
		deux(L("Usure freins / embrayage", "Brake / clutch wear"), b.usureFreins, b.usureEmbrayage);
		if (g_cfg.niveauChaine != CHAINE_DESACTIVEE) usure(L("Usure chaîne", "Chain wear"), b.usureChaine);
		snprintf(ligne(L("Réceptions dures", "Hard landings"), PRIMAIRE), T, "%d  (max %.1f m/s)", b.receptionsDures, b.chocMax);
		snprintf(ligne(L("Crevaisons / chutes", "Flats / crashes"), b.crevaisons ? NEGATIF : PRIMAIRE), T, "%d / %d", b.crevaisons, b.chutes);
		snprintf(ligne(L("Temps au rupteur", "Time on the limiter"), b.tempsRupteur >= 30.0f ? ATTENTION : PRIMAIRE), T, "%.0f s", b.tempsRupteur);
		snprintf(ligne(L("Surrégimes", "Over-revs"), b.surregimes ? ATTENTION : PRIMAIRE), T, "%d", b.surregimes);
		snprintf(ligne(L("Freins chauds", "Brakes hot"), b.tempsFreinsChauds >= 10.0f ? ATTENTION : PRIMAIRE), T, "%.0f s", b.tempsFreinsChauds);
		snprintf(ligne(L("Embrayage patiné", "Clutch slipping"), b.tempsPatinage >= 20.0f ? ATTENTION : PRIMAIRE), T, "%.0f s", b.tempsPatinage);
		{	// Bêta 3.3 : style mécanique de la sortie (rupteur, surrégimes, freins, embrayage, réceptions)
			const int sc = scoreStyle({b.temps, b.tempsRupteur, b.tempsFreinsChauds, b.tempsPatinage, b.surregimes, b.receptionsDures, b.distance / 1000.0f});
			if (sc >= 0) {
				const char* style = sc < 25 ? L("doux", "smooth") : sc < 55 ? L("normal", "normal") : L("dur pour la moto", "hard on the bike");
				snprintf(ligne(L("Style mécanique", "Mechanical style"), sc < 25 ? POSITIF : sc < 55 ? PRIMAIRE : ATTENTION), T, "%d/100  %s", sc, style);
			}
		}
		if (std::min(b.gazMinimum, b.freinMinimum) < 0.995f)
			snprintf(ligne(L("Gaz / frein avant (min.)", "Throttle / front brake (min.)"), ATTENTION), T,
			         "%.0f %% / %.0f %%", 100.0f * b.gazMinimum, 100.0f * b.freinMinimum);
		if (g_cfg.economie) snprintf(ligne(L("Crédits gagnés", "Credits earned"), ACCENT), T, "+%d", b.creditsGagnes);
		if (!infosMoto) return n;

		auto pertes = [&](const char* libelle, const ChronologieCommande& c) {
			if (c.nombre == 0) return;
			char* valeur = ligne(libelle, ATTENTION);
			int taille = snprintf(valeur, T, "%.1f s (%d)  |", c.duree, c.nombre);
			for (int i = std::min(c.nombre, 3) - 1; i >= 0 && taille >= 0 && taille < int(T); --i) {
				const int t = int(c.debuts[i]);
				taille += snprintf(valeur + taille, T - taille, " %d:%02d/%.1fs", t / 60, t % 60, c.durees[i]);
			}
		};
		pertes(L("Gaz sous 80 %", "Throttle below 80%"), b.gazReduits);
		pertes(L("Frein AV sous 80 %", "Front brake below 80%"), b.freinReduit);
		section(L("MOTO", "BIKE"));
		snprintf(ligne(L("Moto", "Bike"), SECONDAIRE), T, "%.34s", g_event.m_szBikeName[0] ? g_event.m_szBikeName : "-");
		{
			char* v = ligne(L("Moteur", "Engine"), PRIMAIRE);
			const char* type = N(NOMS_TYPES, typeMoteurEffectif() == MOTEUR_2T ? 1 : 2);
			char cc[24] = "";
			if (g_cylindree > 0) snprintf(cc, sizeof(cc), "  %d cm3", g_cylindree);   // Bêta 3.3
			if (g_cfg.typeMoteur == 0) snprintf(v, T, "%s (%s)%s", type, N(NOMS_TYPES, 0), cc);
			else snprintf(v, T, "%s%s", type, cc);
		}
		const auto gaz = diagnosticGaz();
		if (g_cfg.actif && gaz.usure < 0.995f) {   // 3.8 : cause en clair et intervention qui corrige
			char cause[64];
			texteCauseGaz(gaz.cause, cause, sizeof(cause));
			snprintf(ligne(L("Cause principale du bridage", "Main throttle limit"), ATTENTION), T,
			         L("%s · gaz %.0f %%", "%s · gas %.0f %%"), cause, 100.0f * gaz.facteur);
			snprintf(ligne(L("Pour corriger", "To fix"), ATTENTION), T, "%s", remedeGaz(gaz.cause));
		}
		const float frein = facteurFreinAvant();
		if (g_cfg.actif && frein < 0.995f)
			snprintf(ligne(L("Efficacité frein avant", "Front brake effectiveness"), ATTENTION), T,
			         "%.0f %%  /  %s", 100.0f * frein, causeFreinAvant());
		snprintf(ligne(L("Heures de roulage", "Riding hours"), PRIMAIRE), T, "%.1f h", g_heuresTotal);
		if (g_cfg.niveauChaine != CHAINE_DESACTIVEE) {
			const float u = g_chaine.usure();
			if (g_chaine.cassee()) snprintf(ligne(L("Chaîne", "Chain"), NEGATIF), T, "%s", L("Cassée", "Broken"));
			else snprintf(ligne(L("Chaîne", "Chain"), u >= 80.0f ? NEGATIF : (u >= 50.0f ? ATTENTION : PRIMAIRE)), T,
			              L("%.0f %% (env. %.1f h)", "%.0f %% (about %.1f h)"), u,
			              (100.0f - u) / 100.0f * g_chaine.reglages.dureeHeures / std::max(0.01f, g_chaine.reglages.multiplicateur));
		}
		{
			const float reste = profilDe(typeMoteurEffectif()).heuresRevision - g_heuresRevision;
			if (reste <= 0.0f) snprintf(ligne(L("Révision moteur", "Engine service"), NEGATIF), T, "%s",
			                            g_cfg.economie ? L("Piston à changer", "Piston due") : L("À faire !", "Due!"));
			else snprintf(ligne(L("Révision moteur", "Engine service"), PRIMAIRE), T, L("dans %.1f h", "in %.1f h"), reste);
		}
		{
			char r[2][16];
			for (int c = 0; c < 2; ++c) {
				if (g_chocs.radiateurPerce(c)) snprintf(r[c], sizeof(r[c]), "%.0f %%", g_chocs.fuite(c));
				else snprintf(r[c], sizeof(r[c]), "OK");
			}
			snprintf(ligne(L("Radiateurs gauche / droit", "Radiators left / right"), g_chocs.radiateurPerce() ? ATTENTION : PRIMAIRE), T, "%s / %s", r[0], r[1]);
			snprintf(ligne(L("Guidon", "Handlebar"), g_chocs.guidonTordu() ? ATTENTION : PRIMAIRE), T, "%s",
			         g_chocs.guidonTordu() ? L("tordu", "bent") : "OK");
		}
		if (g_cfg.niveauChaine != CHAINE_DESACTIVEE && !g_chaine.cassee())   // 3.1
			snprintf(ligne(L("Graisse / jeu de chaîne", "Chain oil / slack"), g_chaine.aEntretenir() ? ATTENTION : PRIMAIRE), T,
			         "%.0f %% / %.0f %%", g_chaine.graissage(), g_chaine.jeuTotal());
		if (g_cfg.niveauEntretien != 4) {   // Bêta 3.1
			snprintf(ligne(L("Filtre à air", "Air filter"), g_filtre.encrassement() >= 50.0f ? ATTENTION : PRIMAIRE), T,
			         L("encrassé à %.0f %%", "%.0f %% dirty"), g_filtre.encrassement());
			snprintf(ligne(L("Joints de fourche", "Fork seals"), g_joints.fuient() ? ATTENTION : PRIMAIRE), T, "%s",
			         g_joints.fuient() ? L("fuient", "leaking") : "OK");
		}
		{	// Bêta 3.2 : roues, échappement, liquide
			char r[2][24];
			for (int c = 0; c < 2; ++c) {
				if (g_roues.voilee(c)) snprintf(r[c], sizeof(r[c]), L("voilée %.0f %%", "bent %.0f %%"), g_roues.voile(c));
				else if (g_roues.rayons(c) >= 40.0f) snprintf(r[c], sizeof(r[c]), L("rayons %.0f %%", "spokes %.0f %%"), g_roues.rayons(c));
				else snprintf(r[c], sizeof(r[c]), "OK");
			}
			snprintf(ligne(L("Jantes avant / arrière", "Rims front / rear"), g_roues.abimee(0) || g_roues.abimee(1) ? ATTENTION : PRIMAIRE), T, "%s / %s", r[0], r[1]);
			snprintf(ligne(L("Roulements / échappement", "Bearings / exhaust"), ligneRoulements() || g_pot.abime() ? ATTENTION : PRIMAIRE), T,
			         "%.0f %% / %.0f %%", std::max(g_roues.roulement(0), g_roues.roulement(1)), g_pot.cabosse());
			snprintf(ligne(L("Liquide de refroidissement", "Coolant level"), g_refroid.bas() ? NEGATIF : PRIMAIRE), T, "%.0f %%", g_refroid.niveau());
		}
		{	// Bêta 3.3 : entretien préventif
			int liste[NB_PIECES];
			const int n2 = piecesAPrevoir(liste, NB_PIECES);
			if (n2 > 0) {
				char* v = ligne(L("Entretien à prévoir", "Maintenance due soon"), ATTENTION);
				int k = 0;
				for (int i = 0; i < n2 && i < 2 && k >= 0 && k < int(T); ++i)
					k += snprintf(v + k, T - k, "%s%s", i ? ", " : "", N(NOMS_PIECES, liste[i]));
				if (n2 > 2 && k >= 0 && k < int(T)) snprintf(v + k, T - k, " (+%d)", n2 - 2);
			}
		}
		if (g_dernierePlace > 0) {
			if (g_gainPlace > 0)
				snprintf(ligne(L("Dernière course", "Last race"), POSITIF), T, L("%de / %d  (+%d cr.)", "P%d / %d  (+%d cr.)"), g_dernierePlace, g_derniersPartants, g_gainPlace);
			else
				snprintf(ligne(L("Dernière course", "Last race"), PRIMAIRE), T, L("%de / %d", "P%d / %d"), g_dernierePlace, g_derniersPartants);
		}
		const bool ok = manetteDetectee();
		snprintf(ligne(L("Manette (effets)", "Controller (effects)"), ok ? POSITIF : MUET), T, "%s",
		         ok ? L("Détectée", "Detected") : L("Non détectée (optionnelle)", "Not detected (optional)"));
		return n;
	}

	// 3.0 RC6 : rapport de bug en un clic. Un seul fichier texte dans le dossier du jeu
	// (Documents\PiBoSo\MX Bikes\mxb_engine_damage_rapport.txt) : version, épreuve, réglages,
	// état de la moto, fin des journaux. Le dossier de l'utilisateur est remplacé par %USERPROFILE%.
	// Rien n'est envoyé : le joueur joint le fichier lui-même à son message.
	namespace rapport
	{
		char g_profil[MAX_PATH] = "";
		void anonymiser(char* ligne)
		{
			const size_t n = strlen(g_profil);
			if (n < 4) return;
			for (char* p = ligne; *p; ++p) {
				if (_strnicmp(p, g_profil, n) == 0) {
					char reste[1024]; snprintf(reste, sizeof(reste), "%s", p + n);
					snprintf(p, 1024 - (p - ligne), "%%USERPROFILE%%%s", reste);
					p += 13;
				}
			}
		}
		// Copie un fichier texte (lecture partagée : le journal est encore ouvert) ; dernières lignes seulement
		void copier(FILE* f, const char* titre, const char* chemin, int maxLignes)
		{
			fprintf(f, "\n===== %s =====\n", titre);
			HANDLE h = CreateFileA(chemin, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (h == INVALID_HANDLE_VALUE) { fprintf(f, "(absent)\n"); return; }
			std::vector<char> data;
			char tampon[8192]; DWORD lu = 0;
			while (ReadFile(h, tampon, sizeof(tampon), &lu, nullptr) && lu > 0 && data.size() < 4u * 1024u * 1024u) data.insert(data.end(), tampon, tampon + lu);
			CloseHandle(h);
			std::vector<std::string> lignes; std::string cur;
			for (char c : data) { if (c == '\n') { lignes.push_back(cur); cur.clear(); } else if (c != '\r') cur += c; }
			if (!cur.empty()) lignes.push_back(cur);
			const size_t debut = lignes.size() > static_cast<size_t>(maxLignes) ? lignes.size() - maxLignes : 0;
			if (debut) fprintf(f, "(... %u lignes plus haut non copiées)\n", static_cast<unsigned>(debut));
			for (size_t k = debut; k < lignes.size(); ++k) {
				char l[1024]; snprintf(l, sizeof(l), "%s", lignes[k].c_str()); anonymiser(l); fprintf(f, "%s\n", l);
			}
		}
	}

	void creerRapportBug()
	{
		if (!g_dossier[0]) { afficherMessage(L("RAPPORT IMPOSSIBLE : DOSSIER INCONNU", "REPORT FAILED: UNKNOWN FOLDER"), NEGATIF, 3000); return; }
		const char* profil = getenv("USERPROFILE");
		snprintf(rapport::g_profil, sizeof(rapport::g_profil), "%s", profil ? profil : "");
		if (g_log) fflush(g_log);
		char chemin[MAX_PATH]; snprintf(chemin, sizeof(chemin), "%s\\" NOM_PLUGIN "_rapport.txt", g_dossier);
		FILE* f = nullptr;
		if (fopen_s(&f, chemin, "w") != 0 || !f) { afficherMessage(L("RAPPORT IMPOSSIBLE À ÉCRIRE", "COULD NOT WRITE THE REPORT"), NEGATIF, 3000); return; }
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(f, "MXB Race Team (ex Engine & Tyre Damage) %s - bug report / rapport de bug\n", VERSION_MOD);
		fprintf(f, "Date: %04d-%02d-%02d %02d:%02d\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
		fprintf(f, "Attach this file to your message on MXB-Mods or GitHub. / Joins ce fichier a ton message.\n");
		fprintf(f, "Nothing was sent: this file stays on your PC. / Rien n'a ete envoye.\n");
		fprintf(f, "\n===== Session =====\n");
		fprintf(f, "Bike / moto: %s (id %s)\n", g_event.m_szBikeName[0] ? g_event.m_szBikeName : "-", g_event.m_szBikeID[0] ? g_event.m_szBikeID : "-");
		fprintf(f, "Track / piste: %s\n", g_event.m_szTrackName[0] ? g_event.m_szTrackName : "-");
		fprintf(f, "Online / en ligne: %s (server name: %s, other riders: %d)\n", enLigne() ? "yes" : "no", g_surServeur.load() ? "yes" : "no", g_nbAutresPilotes.load());
		fprintf(f, "Effects on controls / effets sur les commandes: %s\n", effetsActifs() ? "active" : "off");
		fprintf(f, "Controller plugin (.dli) / plugin manette: %s\n", manetteDetectee() ? "detected" : "not detected (optional)");
		fprintf(f, "Language / langue: %d\n", g_langue);
		fprintf(f, "Terrain: %s (%s)\n", NOMS_TERRAINS[1][g_terrain], g_terrainChoix ? "chosen" : "auto");
		fprintf(f, "\n===== Bike condition / etat de la moto =====\n");
		const int n = remplirBilan(true);
		for (int k = 0; k < n; ++k) {
			const LigneBilan& l = g_lignesBilan[k];
			if (l.section) fprintf(f, "-- %s\n", l.libelle); else fprintf(f, "%s: %s\n", l.libelle, l.valeur);
		}
		char ini[MAX_PATH];
		ini_groupe::attendre();   // 3.1 : réglages à jour sur le disque
		cheminIni(ini, sizeof(ini)); rapport::copier(f, NOM_PLUGIN ".ini (settings / reglages)", ini, 400);
		char log[MAX_PATH];
		snprintf(log, sizeof(log), "%s\\" NOM_PLUGIN ".log", g_dossier); rapport::copier(f, NOM_PLUGIN ".log", log, 300);
		snprintf(log, sizeof(log), "%s\\" NOM_PLUGIN "_manette.log", g_dossier); rapport::copier(f, NOM_PLUGIN "_manette.log", log, 100);
		fclose(f);
		journal("Rapport de bug écrit : %s", chemin);
		afficherMessage(L("RAPPORT CRÉÉ : Documents > PiBoSo > MX Bikes > mxb_engine_damage_rapport.txt",
		                  "REPORT CREATED: Documents > PiBoSo > MX Bikes > mxb_engine_damage_rapport.txt"), POSITIF, 6000);
	}

	int remplirCarriere()
	{
		int n=0;
		auto section = [&](const char* t) { LigneBilan& l=g_lignesBilan[n++]; l.libelle=t; l.valeur[0]=0; l.couleur=MUET; l.section=true; };
		auto ligne = [&](const char* t,unsigned long c) -> char* { LigneBilan& l=g_lignesBilan[n++]; l.libelle=t; l.valeur[0]=0; l.couleur=c; l.section=false; return l.valeur; };
		constexpr size_t T=sizeof(LigneBilan::valeur);
		section(L("PROGRESSION", "PROGRESS"));
		snprintf(ligne(L("Moto", "Bike"), SECONDAIRE), T, "%.34s", g_event.m_szBikeName[0]?g_event.m_szBikeName:"-");
		const int suivant = prochainPalierA4();
		int grade = -1, atteints = 0;
		for (int i = 0; i < NB_PALIERS; ++i) {
			if (g_versementsA4[i] < 0 && g_kmA4 < g_ciblesA4[i]) continue;
			grade = i;
			++atteints;
		}
		snprintf(ligne(L("Grade", "Rank"), ACCENT), T, "%s", grade >= 0 ? nomObjectifA4(grade) : "-");
		snprintf(ligne(L("Paliers atteints", "Milestones reached"), ACCENT), T, "%d / %d", atteints, NB_PALIERS);
		if (suivant < NB_PALIERS)
			snprintf(ligne(L("Objectif distance", "Distance goal"), PRIMAIRE), T, "%.1f / %d km", g_kmA4, g_ciblesA4[suivant]);
		snprintf(ligne(L("Heures de roulage", "Riding hours"), PRIMAIRE), T,"%.1f h",g_heuresTotal);
		snprintf(ligne(L("Pilotage chronométré", "Timed riding"), PRIMAIRE), T, "%.2f h", g_heuresA4);
		section(L("Entretien", "Maintenance"));
		snprintf(ligne(L("Distance cumulée", "Total distance"), PRIMAIRE), T, "%.1f km", g_kmA4);
		snprintf(ligne(L("Surchauffe cumulée", "Total overheating"), PRIMAIRE), T, "%.1f min", g_surchauffeVie);
		snprintf(ligne(L("Entretiens / révisions", "Repairs / services"), PRIMAIRE), T, "%d / %d", g_entretiensVie, g_revisionsVie);
		if (g_dernierEntretien >= 0.0f) snprintf(ligne(L("Dernier entretien", "Last repair"), PRIMAIRE), T, "%.1f h", g_dernierEntretien);
		const float intervalle = profilDe(typeMoteurEffectif()).heuresRevision;
		const float reste = intervalle - g_heuresRevision;
		const char* preventif = nomObjectifA4(NB_PALIERS + 1);
		switch (fenetreEntretien(intervalle)) {
		case FenetreEntretien::TropTot:
			snprintf(ligne(preventif, SECONDAIRE), T, L("dans %.1f h", "in %.1f h"), 0.5f * intervalle - g_heuresRevision);
			break;
		case FenetreEntretien::Eligible:
			snprintf(ligne(preventif, POSITIF), T, L("Éligible (reste %.1f h)", "Eligible (%.1f h left)"), reste);
			break;
		case FenetreEntretien::Depassee:
			snprintf(ligne(preventif, ATTENTION), T, "%s", L("Fenêtre dépassée", "Window expired"));
			break;
		case FenetreEntretien::Indisponible:
			snprintf(ligne(preventif, SECONDAIRE), T, "-");
			break;
		}
		if(reste<=0) snprintf(ligne(L("Révision moteur", "Engine service"), NEGATIF), T,"%s",L("À faire !", "Due!"));
		else snprintf(ligne(L("Révision moteur", "Engine service"), PRIMAIRE), T,L("dans %.1f h", "in %.1f h"),reste);
		section(L("DERNIÈRES INTERVENTIONS", "RECENT REPAIRS"));
		for(int i=0;i<NB_HISTORIQUE_A3;++i) {
			const auto& h=g_historiqueA3[i]; if(!h.pieces) continue;
			const char* nom=L("Plusieurs pièces", "Multiple parts");
			if(h.pieces==P_TOUT) nom=L("Réparer la moto", "Repair the bike");
			else for(int j=0;j<NB_PIECES;++j) if(h.pieces==BITS_PIECES[j]) {nom=N(NOMS_PIECES,j);break;}
			snprintf(ligne(nom,PRIMAIRE), T,"%.1f h",h.heures);
		}
		if(!g_historiqueA3[0].pieces) snprintf(ligne(L("Aucune intervention", "No repairs recorded"), SECONDAIRE), T,"-");
		return n;
	}

	int remplirTropheesA4()
	{
		int n = 0;
		auto progression = [&](int debut, int fin, const char* titre) {
			const int debutSection = n;
			g_lignesBilan[n++] = {titre, "", MUET, true};
			for (int i = debut; i < fin; ++i) {
				if (g_versementsA4[i] >= 0) continue;
				LigneBilan& l = g_lignesBilan[n++];
				l = {nomObjectifA4(i), "", SECONDAIRE, false};
				snprintf(l.valeur, sizeof(l.valeur), "%.1f / %d %s   +%d", mesureA4(i), g_ciblesA4[i], uniteA4(i), g_gainsA4[i]);
			}
			if (n == debutSection + 1) n = debutSection;
		};
		progression(0, NB_PALIERS, L("Paliers de distance", "Distance milestones"));
		progression(NB_PALIERS, NB_OBJECTIFS, L("Succès et défis mécaniques", "Achievements and mechanical challenges"));

		int verses[NB_OBJECTIFS], nbVerses = 0;
		for (int i = 0; i < NB_OBJECTIFS; ++i)
			if (g_versementsA4[i] >= 0) verses[nbVerses++] = i;
		if (nbVerses == 0) return n;
		std::stable_sort(verses, verses + nbVerses, [](int a, int b) {
			return g_datesVersements[a] > g_datesVersements[b];
		});
		g_lignesBilan[n++] = {L("Historique des gains", "Reward history"), "", MUET, true};
		for (int j = 0; j < nbVerses; ++j) {
			const int i = verses[j], date = g_datesVersements[i];
			LigneBilan& l = g_lignesBilan[n++];
			l = {nomObjectifA4(i), "", POSITIF, false};
			char gain[32];
			snprintf(gain, sizeof(gain), L("+%d CRÉDITS", "+%d CREDITS"), g_versementsA4[i]);
			if (date) snprintf(l.valeur, sizeof(l.valeur), "%04d-%02d-%02d   %s", date / 10000, date / 100 % 100, date % 100, gain);
			else snprintf(l.valeur, sizeof(l.valeur), "%s", gain);
		}
		return n;
	}

	// 3.1 : carnet d'entretien de la moto, en fichier texte dans Documents (pour comparer, revendre, garder)
	bool exporterCarnet(char* cheminSortie, size_t tailleSortie)
	{
		if (!g_dossier[0] || !g_motoConnue) { afficherMessage(L("AUCUNE MOTO CHARGÉE", "NO BIKE LOADED"), ATTENTION, 3000); return false; }
		char nom[80];
		snprintf(nom, sizeof(nom), "%s", g_event.m_szBikeName[0] ? g_event.m_szBikeName : "moto");
		for (char* c = nom; *c; ++c) if (strchr("\\/:*?\"<>|", *c) || static_cast<unsigned char>(*c) < 32) *c = '_';
		char chemin[MAX_PATH];
		snprintf(chemin, sizeof(chemin), "%s\\%s%s.txt", g_dossier, L("carnet_", "service_book_"), nom);
		FILE* f = fopen(chemin, "w");
		if (!f) { afficherMessage(L("CARNET : ÉCRITURE IMPOSSIBLE", "SERVICE BOOK: CANNOT WRITE"), NEGATIF, 3000); return false; }
		char date[32]; dateCourte(date, sizeof(date));
		fprintf(f, "%s - %s\n", L("CARNET D'ENTRETIEN", "SERVICE BOOK"), g_event.m_szBikeName);
		fprintf(f, "MXB Race Team %s - %s %s\n\n", VERSION_MOD, L("exporté le", "exported on"), date);
		fprintf(f, "%s : %s\n", L("Moteur", "Engine"), typeMoteurEffectif() == MOTEUR_4T ? L("4 temps", "4-stroke") : L("2 temps", "2-stroke"));
		fprintf(f, "%s : %.1f h / %.0f km\n", L("Heures / km", "Hours / km"), g_heuresTotal, g_distanceVie);
		const float intervalle = profilDe(typeMoteurEffectif()).heuresRevision;
		fprintf(f, "%s : %.1f h (%s %.1f h)\n", L("Depuis la révision", "Since service"), g_heuresRevision, L("révision toutes les", "service every"), intervalle);
		fprintf(f, "%s : %d / %d / %d\n", L("Chutes / crevaisons / casses moteur", "Crashes / flats / engine failures"), g_chutesVie, g_crevaisonsVie, g_cassesMoteurVie);
		fprintf(f, "%s : %d / %d cr\n\n", L("Entretiens / dépenses", "Services / spending"), g_entretiensVie, g_depensesVie);
		fprintf(f, "%s\n", L("ÉTAT DES PIÈCES", "PARTS"));
		for (int i = 0; i < NB_PIECES; ++i) {
			char etat[32] = "";
			etatPiece(i, etat, sizeof(etat));
			fprintf(f, "  %-28s %-14s %s\n", N(NOMS_PIECES, i), etat, nomQualite(qualitePosee(BITS_PIECES[i])));
		}
		fprintf(f, "\n%s\n", L("TRAVAUX (CETTE MOTO)", "WORK (THIS BIKE)"));
		int nb = 0;
		for (int i = 0; i < g_nbHistoAtelier; ++i) {
			char d[24] = "", moto[48] = "", quoi[48] = ""; int cout = 0;
			sscanf(g_histoAtelier[i].texte, "%23[^|]|%47[^|]|%47[^|]|%d", d, moto, quoi, &cout);
			if (strncmp(moto, g_event.m_szBikeName, 40)) continue;
			fprintf(f, "  %-12s %-40s %d cr\n", d, quoi, cout); ++nb;
		}
		if (!nb) fprintf(f, "  -\n");
		fprintf(f, "\n%s\n", L("CHUTES (CETTE MOTO)", "CRASHES (THIS BIKE)"));
		nb = 0;
		for (int i = 0; i < g_nbHistoChutes; ++i) {
			char d[24] = "", moto[48] = ""; float kmh = 0.0f; int grav = 0, masque = 0;
			sscanf(g_histoChutes[i].texte, "%23[^|]|%47[^|]|%f|%d|%d", d, moto, &kmh, &grav, &masque);
			if (strncmp(moto, g_event.m_szBikeName, 40)) continue;
			fprintf(f, "  %-12s %3.0f km/h\n", d, kmh); ++nb;
		}
		if (!nb) fprintf(f, "  -\n");
		const bool ok = fclose(f) == 0;
		journal("Carnet exporté : %s", chemin);
		char msg[160];
		snprintf(msg, sizeof(msg), L("CARNET EXPORTÉ DANS DOCUMENTS : %.60s", "SERVICE BOOK EXPORTED TO DOCUMENTS: %.60s"), strrchr(chemin, '\\') + 1);
		afficherMessage(msg, ok ? POSITIF : NEGATIF, 5000);
		if (cheminSortie && tailleSortie) snprintf(cheminSortie, tailleSortie, "%s", chemin);
		return ok;
	}

	// Dessine les lignes du bilan entre x0 et x1, à partir de y ; retourne le bas
	// Bêta 3.2 : onglet HISTORIQUE (saison, chutes, atelier)
	char g_libellesHisto[MAX_LIGNES_BILAN][72];
	// 3.1 : classement général du championnat virtuel (onglet CHAMPIONNAT)
	// 3.1 : rival au championnat = le pilote juste devant toi au général (le 2e si tu mènes).
	// ecart > 0 : il a ce nombre de points de plus que toi.
	// 3.2 : pilotes virtuels blessés (absents à la prochaine manche) : « W. Janssen (blessé, 2 manches), ... »
	int texteAbsents(char* out, size_t taille, int menu = 0)   // menu : 0 = écran (traduit), 1 = menu du jeu fr, 2 = en
	{
		if (!out || !taille) return 0;
		out[0] = '\0';
		if (!g_champ.enCours()) return 0;
		int n = 0;
		for (int k = 0; k < g_champ.nb; ++k) {
			if (!g_champ.absent(k)) continue;
			char b[64];
			const int m = g_champ.blessure[k];
			if (menu) snprintf(b, sizeof(b), m > 1 ? (menu == 2 ? "%s%s (injured, %d rounds)" : "%s%s (blesse, %d manches)") : (menu == 2 ? "%s%s (injured, %d round)" : "%s%s (blesse, %d manche)"), n ? ", " : "", g_champ.nom(k), m);
			else snprintf(b, sizeof(b), m > 1 ? L("%s%s (blessé, %d manches)", "%s%s (injured, %d rounds)") : L("%s%s (blessé, %d manche)", "%s%s (injured, %d round)"), n ? ", " : "", g_champ.nom(k), m);
			strncat(out, b, taille - strlen(out) - 1);
			++n;
		}
		return n;
	}
	int rivalChampionnat(int* ecart)
	{
		if (!g_champ.actif() || g_champ.courue == 0) return -1;
		champ::Rang r[champ::MAX]; const int n = g_champ.classement(r);
		int j = -1; for (int i = 0; i < n; ++i) if (r[i].indice == g_champ.nb) j = i;
		if (j < 0 || n < 2) return -1;
		const int k = j == 0 ? 1 : j - 1;
		if (ecart) *ecart = r[k].points - r[j].points;
		return r[k].indice;
	}
	// 3.1 : résumé pour le plugin optionnel MXB Race Team Menu (panneau dans l'écran SINGLEPLAYER du
	// jeu) : 7 lignes en français et en anglais, sans accents (les menus du jeu n'en ont pas).
	void ecrireResumeMenu()
	{
		if (!g_dossier[0]) return;
		char chemin[MAX_PATH]; snprintf(chemin, sizeof(chemin), "%s\\mxb_race_team_menu.ini", g_dossier);
		static const char* const NIV[course::NB_NIVEAUX] = {"Amateur", "Pro", "Elite"};
		for (int lg = 0; lg < 2; ++lg) {
			const bool fr = lg == 0;
			char l[4][160] = {};
			if (g_champ.enCours()) {
				snprintf(l[0], sizeof(l[0]), fr ? "Manche %d / %d  -  %s, %d pilotes, %d tours" : "Round %d / %d  -  %s, %d riders, %d laps",
				         g_champ.courue + 1, g_champ.manches, NIV[std::clamp(g_champ.niveau, 0, course::NB_NIVEAUX - 1)], g_champ.nb + 1, g_cfg.courseTours);
				if (g_champ.courue > 0) {
					int ec = 0; const int rv = rivalChampionnat(&ec);
					const int rang = g_champ.rangJoueur();
					if (rv >= 0) snprintf(l[1], sizeof(l[1]), fr ? "Au general : %de (%d pts)  -  Rival : %s (%+d pts)" : "Standings: P%d (%d pts)  -  Rival: %s (%+d pts)",
					                      rang, g_champ.points[g_champ.nb], g_champ.nom(rv), ec);
					else snprintf(l[1], sizeof(l[1]), fr ? "Au general : %de (%d pts)" : "Standings: P%d (%d pts)", rang, g_champ.points[g_champ.nb]);
				} else snprintf(l[1], sizeof(l[1]), "%s", fr ? "Au general : premiere manche a courir" : "Standings: first round to race");
			} else if (g_champ.fini()) {
				snprintf(l[0], sizeof(l[0]), fr ? "Championnat fini : %de" : "Championship over: P%d", g_champ.rangJoueur());
				snprintf(l[1], sizeof(l[1]), "%s", fr ? "Nouveau championnat : en piste, Ctrl+F8 > COURSE" : "New championship: on track, Ctrl+F8 > RACING");
			} else {
				snprintf(l[0], sizeof(l[0]), "%s", fr ? "Pas de championnat en cours" : "No championship in progress");
				snprintf(l[1], sizeof(l[1]), "%s", fr ? "Pour en lancer un : en piste, Ctrl+F8 > COURSE" : "To start one: on track, Ctrl+F8 > RACING");
			}
			const char* eq = g_equipe.c.actif() ? g_equipe.c.e()->nom : (fr ? "pilote prive" : "privateer");
			if (g_cfg.economie) snprintf(l[2], sizeof(l[2]), fr ? "Equipe : %s  -  Credits : %d" : "Team: %s  -  Credits: %d", eq, g_credits);
			else snprintf(l[2], sizeof(l[2]), fr ? "Equipe : %s" : "Team: %s", eq);
			snprintf(l[3], sizeof(l[3]), "%s", fr ? "Choisis ta piste et Lancer : la course te sera proposee en arrivant" : "Pick your track and Start: the race will be offered when you arrive");
			{   // 3.2 : pilotes blessés
				char ab[120];
				if (texteAbsents(ab, sizeof(ab), fr ? 1 : 2)) snprintf(l[3], sizeof(l[3]), fr ? "Absents : %s" : "Out: %s", ab);
			}
			for (int i = 0; i < 4; ++i) {
				char cle[8]; snprintf(cle, sizeof(cle), "l%d", i);
				WritePrivateProfileStringA(fr ? "fr" : "en", cle, l[i], chemin);
			}
		}
	}
	int remplirChampionnat()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		if (!g_champ.actif()) {
			section(L("COMMENT ÇA MARCHE", "HOW IT WORKS"));
			snprintf(ligne(L("Choisis un nombre de manches ci-dessus", "Pick a number of rounds above"), SECONDAIRE), T, "-");
			snprintf(ligne(L("Chaque course virtuelle = une manche", "Each virtual race = one round"), SECONDAIRE), T, "25, 22, 20...");
			snprintf(ligne(L("Prime de fin pour le podium", "End bonus for the podium"), g_cfg.economie ? POSITIF : SECONDAIRE), T, "%d / %d / %d cr", champ::PRIME_FIN[0], champ::PRIME_FIN[1], champ::PRIME_FIN[2]);
			return n;
		}
		static char titre[64];
		if (g_champ.fini()) snprintf(titre, sizeof(titre), "%s", L("CLASSEMENT FINAL", "FINAL STANDINGS"));
		else snprintf(titre, sizeof(titre), L("CLASSEMENT GÉNÉRAL (%d / %d MANCHES)", "STANDINGS (%d / %d ROUNDS)"), g_champ.courue, g_champ.manches);
		section(titre);
		champ::Rang r[champ::MAX];
		const int nr = g_champ.classement(r);
		const int rangJ = g_champ.rangJoueur();
		static char noms[10][40];
		const int lignes = g_cal.pistes ? 5 : 8;   // 3.1 : place pour le calendrier
		int k = 0;
		for (int i = 0; i < nr && k < 10; ++i) {
			const bool joueur = r[i].indice == g_champ.nb;
			if (k >= lignes - 1 && !joueur && rangJ > lignes - 1) continue;   // la dernière ligne reste pour toi
			if (k >= lignes) break;
			const int ki = r[i].indice;
			if (joueur) snprintf(noms[k], sizeof(noms[k]), "%d. %s", i + 1, L("Toi", "You"));
			else if (g_champ.absent(ki)) snprintf(noms[k], sizeof(noms[k]), L("%d. %s (blessé)", "%d. %s (injured)"), i + 1, g_champ.nom(ki));   // 3.2
			else snprintf(noms[k], sizeof(noms[k]), "%d. %s", i + 1, g_champ.nom(ki));
			char* v = ligne(noms[k], joueur ? ACCENT : g_champ.absent(ki) ? MUET : i < 3 ? PRIMAIRE : SECONDAIRE);
			// 3.2 : forme du pilote : ▲ en forme, ▼ en crise
			const float fo = joueur ? 0.0f : g_champ.forme[ki];
			snprintf(v, T, "%d pts%s", r[i].points, fo >= 0.3f ? L("  en forme", "  on form") : fo <= -0.3f ? L("  en crise", "  struggling") : "");
			++k;
		}
		snprintf(ligne(L("Victoires / podiums", "Wins / podiums"), PRIMAIRE), T, "%d / %d", g_champ.victoires, g_champ.podiums);
		{   // 3.1 : rival
			int ec = 0; const int rv = rivalChampionnat(&ec);
			if (rv >= 0) {
				static char lr[48]; snprintf(lr, sizeof(lr), L("Rival : %s", "Rival: %s"), g_champ.nom(rv));
				char* v = ligne(lr, ec > 0 ? ATTENTION : POSITIF);
				if (ec > 0) snprintf(v, T, L("%d pts devant toi", "%d pts ahead"), ec);
				else snprintf(v, T, L("%d pts derrière toi", "%d pts behind"), -ec);
			}
		}
		if (g_cal.pistes) {   // 3.1 : calendrier, autour de la prochaine manche
			section(L("CALENDRIER", "CALENDAR"));
			static char manches[4][56];
			const int nm = std::min(g_champ.manches, calendrier::MAX_MANCHES);
			const int debut = std::clamp(g_champ.courue - 1, 0, std::max(0, nm - 4));
			for (int m = debut, j = 0; m < nm && j < 4; ++m, ++j) {
				const char* p = g_cal.pour(m);
				snprintf(manches[j], sizeof(manches[j]), "%d. %.40s", m + 1, p[0] ? p : L("N'importe laquelle", "Any track"));
				const bool prochaine = m == g_champ.courue;
				char* v = ligne(manches[j], prochaine ? ACCENT : m < g_champ.courue ? SECONDAIRE : PRIMAIRE);
				if (m < g_champ.courue) snprintf(v, T, L("%de", "P%d"), g_champ.placeManche[m]);
				else if (prochaine) snprintf(v, T, "%s", L("prochaine", "next"));
				else snprintf(v, T, "-");
			}
		}
		if (g_cfg.economie)
			snprintf(ligne(L("Prime de fin pour le podium", "End bonus for the podium"), POSITIF), T, "%d / %d / %d cr", champ::PRIME_FIN[0], champ::PRIME_FIN[1], champ::PRIME_FIN[2]);
		else snprintf(ligne(L("Primes : active l'économie", "Bonuses: turn on the economy"), SECONDAIRE), T, "-");
		return n;
	}

	// 3.1 : onglet ÉQUIPE (contrat en cours, réputation, détail de l'offre sélectionnée)
	int remplirEquipe()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		section(L("TA SITUATION", "YOUR STATUS"));
		snprintf(ligne(L("Équipe", "Team"), g_equipe.c.actif() ? ACCENT : SECONDAIRE), T, "%s", g_equipe.c.actif() ? g_equipe.c.e()->nom : L("Pilote privé", "Privateer"));
		snprintf(ligne(L("Réputation", "Reputation"), PRIMAIRE), T, "%d / %d", g_equipe.etoiles, equipes::MAX_ETOILES);
		int i = g_selection - EL_EQUIPE_0;
		if (i < 0 || i >= equipes::NB_EQUIPES) i = g_equipe.c.actif() ? g_equipe.c.equipe : 0;
		const equipes::Equipe& q = equipes::EQUIPES[i];
		static char titre[64]; snprintf(titre, sizeof(titre), "%s", q.nom);
		for (char* c = titre; *c; ++c) *c = static_cast<char>(toupper(static_cast<unsigned char>(*c)));
		section(titre);
		snprintf(ligne(L("Salaire à chaque manche", "Salary each round"), g_cfg.economie ? POSITIF : SECONDAIRE), T, "%d cr", q.salaire);
		if (q.objectif == 1) snprintf(ligne(L("Objectif au général", "Championship goal"), PRIMAIRE), T, "%s", L("le titre", "the title"));
		else snprintf(ligne(L("Objectif au général", "Championship goal"), PRIMAIRE), T, L("top %d", "top %d"), q.objectif);
		snprintf(ligne(L("Prime si l'objectif est atteint", "Bonus if the goal is reached"), g_cfg.economie ? POSITIF : SECONDAIRE), T, "%d cr", q.prime);
		snprintf(ligne(L("Remise sur les pièces", "Parts discount"), PRIMAIRE), T, "-%d %%", q.remise);
		snprintf(ligne(L("Réputation requise", "Reputation needed"), g_equipe.accessible(i) ? POSITIF : ATTENTION), T, "%d / %d", q.etoiles, equipes::MAX_ETOILES);
		section(L("COMMENT ÇA MARCHE", "HOW IT WORKS"));
		snprintf(ligne(L("Signe avant la 1re manche, un contrat par championnat", "Sign before round 1, one contract per championship"), SECONDAIRE), T, "-");
		snprintf(ligne(L("Bons résultats : plus de réputation", "Good results: more reputation"), SECONDAIRE), T, "-");
		if (!g_cfg.economie) snprintf(ligne(L("Salaire et primes : active l'économie", "Salary and bonuses: turn on the economy"), ATTENTION), T, "-");
		return n;
	}
	void enteteManche(char* b, size_t n);
	// 3.2 : onglet PROCHAINE MANCHE (ACCUEIL) : ce qu'il faut savoir avant de repartir
	const char* quoiSponsor(int t)
	{
		static const char* const QUOI[2][sponsors::NB_TYPES] = {
			{"5 sorties sans casse moteur", "30 km sans crevaison", "3 courses virtuelles top 5", "3 sorties sans chute", "15 km sable ou boue"},
			{"5 rides without engine failure", "30 km without a flat", "3 virtual races in the top 5", "3 rides without a crash", "15 km in sand or mud"}};
		return N(QUOI, std::clamp(t, 0, sponsors::NB_TYPES - 1));
	}
	int remplirProchaine()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		static char titre[80];
		enteteManche(titre, sizeof(titre));
		section(titre);
		if (g_champ.actif() && !g_champ.fini()) {
			const int rang = g_champ.rangJoueur();
			champ::Rang r[champ::MAX]; const int nr = g_champ.classement(r);
			int pts = 0; for (int i = 0; i < nr; ++i) if (r[i].indice == g_champ.nb) pts = r[i].points;
			snprintf(ligne(L("Ta place au général", "Your championship place"), ACCENT), T, L("%de  ·  %d pts", "P%d  ·  %d pts"), rang + 1, pts);
			int ec = 0; const int rv = rivalChampionnat(&ec);
			if (rv >= 0) {
				static char lr[48]; snprintf(lr, sizeof(lr), L("Rival : %s", "Rival: %s"), g_champ.nom(rv));
				char* v = ligne(lr, ec > 0 ? ATTENTION : POSITIF);
				if (ec > 0) snprintf(v, T, L("%d pts devant toi", "%d pts ahead"), ec);
				else snprintf(v, T, L("%d pts derrière toi", "%d pts behind"), -ec);
			}
			if (g_equipe.c.actif()) {
				const int obj = g_equipe.c.e()->objectif;
				const bool tenu = rang + 1 <= obj;
				char* v = ligne(L("Objectif de l'équipe", "Team goal"), tenu ? POSITIF : ATTENTION);
				if (obj == 1) snprintf(v, T, "%s  ·  %s", L("le titre", "the title"), tenu ? L("tenu", "on track") : L("à aller chercher", "to chase"));
				else snprintf(v, T, L("top %d  ·  %s", "top %d  ·  %s"), obj, tenu ? L("tenu", "on track") : L("à aller chercher", "to chase"));
			}
		} else snprintf(ligne(L("Aucun championnat en cours (onglet COURSE)", "No championship running (RACE tab)"), SECONDAIRE), T, "-");
		if (g_sponsor.c.actif()) {
			const int t = g_sponsor.c.type;
			static char ls[80]; snprintf(ls, sizeof(ls), L("Sponsor : %s", "Sponsor: %s"), quoiSponsor(t));
			char* v = ligne(ls, g_sponsor.c.rempli() ? POSITIF : ACCENT);
			if (t == sponsors::SANS_CREVAISON || t == sponsors::TERRAIN_DIFFICILE) snprintf(v, T, "%.1f / %.0f km", g_sponsor.c.progres, g_sponsor.c.objectif());
			else snprintf(v, T, "%.0f / %.0f", g_sponsor.c.progres, g_sponsor.c.objectif());
		}
		section(L("PRÊT À ROULER ?", "READY TO RIDE?"));
		if (g_cfg.actif) {
			struct P { const char* nom; float u; bool on; };
			const P ps[] = {{L("Moteur", "Engine"), g_modele.usureMoteur(), true},
				{L("Pneu avant", "Front tyre"), g_modele.pneuAvantCreve() ? 100.0f : g_pneus[0].usure(), true},
				{L("Pneu arrière", "Rear tyre"), g_modele.pneuArriereCreve() ? 100.0f : g_pneus[1].usure(), true},
				{L("Chaîne", "Chain"), g_chaine.cassee() ? 100.0f : g_chaine.usure(), g_cfg.niveauChaine != CHAINE_DESACTIVEE},
				{L("Freins", "Brakes"), g_freins.pire(), g_cfg.niveauFreins != FREINS_DESACTIVES},
				{L("Embrayage", "Clutch"), g_embrayage.usure(), g_cfg.niveauEmbrayage != EMBRAYAGE_DESACTIVE}};
			const P* pire = nullptr;
			for (const P& q : ps) if (q.on && (!pire || q.u > pire->u)) pire = &q;
			if (pire) {
				static char lp[48]; snprintf(lp, sizeof(lp), L("Pièce la plus usée : %s", "Most worn part: %s"), pire->nom);
				const unsigned long c = pire->u >= 80.0f ? NEGATIF : pire->u >= 50.0f ? ATTENTION : POSITIF;
				char* v = ligne(lp, c);
				snprintf(v, T, "%.0f%%  ·  %s", 100.0f - std::clamp(pire->u, 0.0f, 100.0f),
				         pire->u >= 80.0f ? L("à changer", "replace it") : pire->u >= 50.0f ? L("à surveiller", "watch it") : L("OK", "OK"));
			}
		} else snprintf(ligne(L("Casse de la moto", "Bike damage"), SECONDAIRE), T, "%s", L("désactivée", "off"));
		if (g_cfg.carbActif) {
			const float aut = g_carb.autonomie();
			const int a = g_carb.alerte();
			char* v = ligne(L("Essence", "Fuel"), a >= 3 ? NEGATIF : a >= 1 ? ATTENTION : PRIMAIRE);
			if (g_carb.dernier() < 0.0f) snprintf(v, T, "-");
			else if (aut >= 0.0f) snprintf(v, T, L("%.1f L  ·  %.0f min d'autonomie", "%.1f L  ·  %.0f min range"), g_carb.niveau(), std::min(aut, 999.0f));
			else snprintf(v, T, "%.1f L", g_carb.niveau());
		}
		{
			const int i = blessureASoigner();
			char* v = ligne(L("Pilote", "Rider"), i >= 0 ? (g_pilote.blessures[static_cast<size_t>(i)].gravite >= pilote::GRAVE ? NEGATIF : ATTENTION) : POSITIF);
			if (i >= 0) {
				const pilote::Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
				char d[24]; dureeCourte(b.restant, d, sizeof(d));
				snprintf(v, T, "%s %s", nomBlessure(b.type), d);
			} else snprintf(v, T, "%s", L("en forme", "fit"));
		}
		return n;
	}
	// 3.2 : onglet EN LIGNE : classement du championnat entre joueurs
	int remplirLigne()
	{
		chargerLigne();
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		static char titre[80];
		if (g_chLigne.prevues > 0) snprintf(titre, sizeof(titre), L("CLASSEMENT  ·  %d / %d MANCHES%s", "STANDINGS  ·  %d / %d RACES%s"), g_chLigne.courues, g_chLigne.prevues, g_chLigne.fini() ? L("  ·  TERMINÉ", "  ·  OVER") : "");
		else snprintf(titre, sizeof(titre), L("CLASSEMENT  ·  %d MANCHE(S)", "STANDINGS  ·  %d RACE(S)"), g_chLigne.courues);
		section(titre);
		if (g_chLigne.nb == 0) {
			LigneBilan& l = g_lignesBilan[n++]; l.section = false; l.couleur = SECONDAIRE;
			l.libelle = g_chLigne.actif ? L("Courez la Course 1 ou 2 du jeu ensemble : chaque arrivée compte", "Ride the game's Race 1 or 2 together: every finish counts")
			                            : L("Active « Compter les manches en ligne » avant la course", "Turn on \"Count the online races\" before the race");
			snprintf(l.valeur, T, "-");
			return n;
		}
		static char noms[ligne::MAX_PILOTES][ligne::TAILLE_NOM + 8];
		int o[ligne::MAX_PILOTES]; const int nb = g_chLigne.classement(o);
		const int chef = nb > 0 ? g_chLigne.p[o[0]].points : 0;
		for (int k = 0; k < nb && n < MAX_LIGNES_BILAN - 1; ++k) {
			const ligne::Pilote& q = g_chLigne.p[o[k]];
			const bool moi = strcmp(q.nom, g_event.m_szRiderName) == 0;
			snprintf(noms[k], sizeof(noms[k]), "%d. %s", k + 1, q.nom);
			LigneBilan& l = g_lignesBilan[n++]; l.libelle = noms[k]; l.section = false;
			l.couleur = moi ? ACCENT : k == 0 ? POSITIF : PRIMAIRE;
			if (k == 0) snprintf(l.valeur, T, L("%d pts  ·  %d V  ·  %d pod.", "%d pts  ·  %d W  ·  %d pod."), q.points, q.victoires, q.podiums);
			else snprintf(l.valeur, T, L("%d pts (-%d)  ·  %d V  ·  %d ab.", "%d pts (-%d)  ·  %d W  ·  %d DNF"), q.points, chef - q.points, q.victoires, q.abandons);
		}
		return n;
	}
	// 3.1 : onglet PALMARÈS
	const char* nomNiveau(int n)
	{
		static const char* const NIV[2][course::NB_NIVEAUX] = {{"Amateur", "Pro", "Élite"}, {"Amateur", "Pro", "Elite"}};
		return N(NIV, std::clamp(n, 0, course::NB_NIVEAUX - 1));
	}
	int remplirPalmares()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		section(L("CARRIÈRE", "CAREER"));
		snprintf(ligne(L("Titres / podiums finaux", "Titles / final podiums"), g_palm.titres() ? ATTENTION : PRIMAIRE), T, "%d / %d", g_palm.titres(), g_palm.podiumsFinaux());
		snprintf(ligne(L("Victoires de manche / holeshots", "Round wins / holeshots"), PRIMAIRE), T, "%d / %d", g_palm.victoires(), g_holeshots);
		snprintf(ligne(L("Championnats finis", "Championships finished"), PRIMAIRE), T, "%d", g_palm.total);
		section(L("SAISONS", "SEASONS"));
		if (!g_palm.n) { snprintf(ligne(L("Finis un championnat virtuel (COURSE > CHAMPIONNAT)", "Finish a virtual championship (RACING > CHAMPIONSHIP)"), SECONDAIRE), T, "-"); return n; }
		static char lib[10][72];
		for (int k = 0; k < std::min(g_palm.n, 10); ++k) {
			const palmares::Saison& x = g_palm.s[k];
			const char* eq = x.equipe >= 0 && x.equipe < equipes::NB_EQUIPES ? equipes::EQUIPES[x.equipe].nom : L("Privé", "Privateer");
			snprintf(lib[k], sizeof(lib[k]), L("S%d  %s %dm  %s", "S%d  %s %dr  %s"), x.numero, nomNiveau(x.niveau), x.manches, eq);
			char* v = ligne(lib[k], x.rang == 1 ? ATTENTION : x.rang <= 3 ? POSITIF : PRIMAIRE);
			if (x.rang == 1) snprintf(v, T, L("CHAMPION  %d pts", "CHAMPION  %d pts"), x.points);
			else snprintf(v, T, L("%de  %d pts", "P%d  %d pts"), x.rang, x.points);
		}
		return n;
	}
	bool exporterPalmares()
	{
		if (!g_dossier[0]) return false;
		char chemin[MAX_PATH];
		snprintf(chemin, sizeof(chemin), "%s\\%s", g_dossier, L("MXB_Race_Team_palmares.txt", "MXB_Race_Team_honours.txt"));
		FILE* f = fopen(chemin, "w");
		if (!f) { afficherMessage(L("PALMARÈS : ÉCRITURE IMPOSSIBLE", "HONOURS: CANNOT WRITE"), NEGATIF, 3000); return false; }
		char date[32]; dateCourte(date, sizeof(date));
		fprintf(f, "%s - MXB Race Team %s - %s\n\n", L("PALMARÈS", "HONOURS"), VERSION_MOD, date);
		fprintf(f, "%s : %d   %s : %d   %s : %d   %s : %d\n", L("Titres", "Titles"), g_palm.titres(), L("Podiums finaux", "Final podiums"), g_palm.podiumsFinaux(),
		        L("Victoires", "Wins"), g_palm.victoires(), L("Holeshots", "Holeshots"), g_holeshots);
		fprintf(f, "%s : %d / %d\n\n", L("Réputation", "Reputation"), g_equipe.etoiles, equipes::MAX_ETOILES);
		for (int k = 0; k < g_palm.n; ++k) {
			const palmares::Saison& x = g_palm.s[k];
			const char* eq = x.equipe >= 0 && x.equipe < equipes::NB_EQUIPES ? equipes::EQUIPES[x.equipe].nom : L("Pilote privé", "Privateer");
			if (x.rang == 1) fprintf(f, L("Saison %d : CHAMPION (%s, %d manches, %d pilotes) - %d pts, %d victoires, %d podiums, %d holeshots - %s\n",
			                             "Season %d: CHAMPION (%s, %d rounds, %d riders) - %d pts, %d wins, %d podiums, %d holeshots - %s\n"),
			                     x.numero, nomNiveau(x.niveau), x.manches, x.pilotes, x.points, x.victoires, x.podiums, x.holeshots, eq);
			else fprintf(f, L("Saison %d : %de (%s, %d manches, %d pilotes) - %d pts, %d victoires, %d podiums, %d holeshots - %s\n",
			                  "Season %d: P%d (%s, %d rounds, %d riders) - %d pts, %d wins, %d podiums, %d holeshots - %s\n"),
			             x.numero, x.rang, nomNiveau(x.niveau), x.manches, x.pilotes, x.points, x.victoires, x.podiums, x.holeshots, eq);
		}
		fclose(f);
		afficherMessage(L("PALMARÈS EXPORTÉ (DOSSIER MX BIKES)", "HONOURS EXPORTED (MX BIKES FOLDER)"), POSITIF, 3500);
		journal("Palmarès exporté : %s", chemin);
		return true;
	}
	int remplirHistorique()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		static char titreSaison[48];
		snprintf(titreSaison, sizeof(titreSaison), L("SAISON %d", "SEASON %d"), g_saison.numero);
		section(titreSaison);
		if (g_saison.budget > 0)
			snprintf(ligne(L("Dépensé / budget", "Spent / budget"), g_saison.depasse() ? NEGATIF : PRIMAIRE), T, "%d / %d cr", g_saison.depenses, g_saison.budget);
		else
			snprintf(ligne(L("Dépensé", "Spent"), PRIMAIRE), T, "%d cr", g_saison.depenses);
		snprintf(ligne(L("Gagné (km, tours, courses)", "Earned (km, laps, races)"), POSITIF), T, "%d cr", g_saison.gains);
		const int solde = g_saison.gains - g_saison.depenses;
		snprintf(ligne(L("Solde de la saison", "Season balance"), solde < 0 ? ATTENTION : POSITIF), T, "%+d cr", solde);
		// Bêta 3.3 : fiche de la moto
		section(L("CETTE MOTO", "THIS BIKE"));
		snprintf(ligne(L("Heures / km", "Hours / km"), PRIMAIRE), T, "%.1f h  /  %.0f km", g_heuresTotal, g_distanceVie);
		snprintf(ligne(L("Chutes / crevaisons / casses moteur", "Crashes / flats / engine failures"), g_cassesMoteurVie ? ATTENTION : PRIMAIRE), T,
		         "%d / %d / %d", g_chutesVie, g_crevaisonsVie, g_cassesMoteurVie);
		snprintf(ligne(L("Entretiens / dépenses", "Services / spending"), PRIMAIRE), T, "%d  /  %d cr", g_entretiensVie, g_depensesVie);
		{	// Bêta 3.6 : carnet d'entretien (échéances)
			const float intervalle = profilDe(typeMoteurEffectif()).heuresRevision;
			const float reste = intervalle - g_heuresRevision;
			char* v = ligne(L("Révision moteur", "Engine service"), reste <= 0.0f ? NEGATIF : reste < 0.2f * intervalle ? ATTENTION : PRIMAIRE);
			if (reste <= 0.0f) snprintf(v, T, "%s", L("à faire maintenant", "due now"));
			else snprintf(v, T, L("dans %.1f h", "in %.1f h"), reste);
			if (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4) {
				const float r = g_huile4T.heuresVidange * (1.0f - std::min(100.0f, g_huile4T.usure()) / 100.0f);
				char* w = ligne(L("Vidange", "Oil change"), g_huile4T.aFaire() ? NEGATIF : r < 1.0f ? ATTENTION : PRIMAIRE);
				if (g_huile4T.aFaire()) snprintf(w, T, "%s", L("à faire maintenant", "due now"));
				else snprintf(w, T, L("dans %.1f h environ", "in about %.1f h"), r);
			}
		}
		int k = 0;
		section(L("DERNIÈRES CHUTES", "LATEST CRASHES"));
		if (!g_nbHistoChutes) snprintf(ligne(L("Aucune chute enregistrée", "No crash recorded"), SECONDAIRE), T, "-");
		for (int i = 0; i < std::min(g_nbHistoChutes, 4); ++i, ++k) {
			char date[24] = "", moto[48] = ""; float kmh = 0.0f; int grav = 0, masque = 0;
			sscanf(g_histoChutes[i].texte, "%23[^|]|%47[^|]|%f|%d|%d", date, moto, &kmh, &grav, &masque);
			snprintf(g_libellesHisto[k], sizeof(g_libellesHisto[k]), "%s  %.22s", date, moto);
			char pieces[48] = "";
			auto ajouter = [&](int bit, const char* nom) { if (masque & bit) { const size_t len = strlen(pieces); snprintf(pieces + len, sizeof(pieces) - len, "%s%s", len ? ", " : "", nom); } };
			ajouter(1, L("radiateur", "radiator")); ajouter(2, L("guidon", "bar")); ajouter(16, L("jante av", "front rim"));
			ajouter(32, L("jante ar", "rear rim")); ajouter(64, L("pot", "exhaust"));
			snprintf(ligne(g_libellesHisto[k], grav >= 3 ? NEGATIF : grav == 2 ? ATTENTION : PRIMAIRE), T, "%.0f km/h  %s", kmh,
			         pieces[0] ? pieces : L("sans dégât", "no damage"));
		}
		section(L("ATELIER (DÉPENSES)", "WORKSHOP (SPENDING)"));
		if (!g_nbHistoAtelier) snprintf(ligne(L("Aucune réparation enregistrée", "No repair recorded"), SECONDAIRE), T, "-");
		for (int i = 0; i < std::min(g_nbHistoAtelier, 4); ++i, ++k) {
			char date[24] = "", moto[48] = "", quoi[48] = ""; int cout = 0;
			sscanf(g_histoAtelier[i].texte, "%23[^|]|%47[^|]|%47[^|]|%d", date, moto, quoi, &cout);
			snprintf(g_libellesHisto[k], sizeof(g_libellesHisto[k]), "%s  %.30s", date, quoi);
			if (cout > 0) snprintf(ligne(g_libellesHisto[k], PRIMAIRE), T, "%d cr", cout);
			else snprintf(ligne(g_libellesHisto[k], SECONDAIRE), T, "%s", L("gratuit", "free"));
		}
		return n;
	}

	// 3.1 : onglet PILOTE : état du pilote, blessures une par une, ce qu'elles font aux commandes
	int remplirPilote()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		if (!piloteActif()) {
			snprintf(ligne(L("Fatigue et blessures désactivées", "Fatigue and injuries off"), SECONDAIRE), T, "%s", L("choisis un niveau ci-dessus", "pick a level above"));
			return n;
		}
		section(L("ÉTAT DU PILOTE", "RIDER CONDITION"));
		const float endu = 100.0f - g_pilote.fatigue();
		const pilote::Effets ef = g_pilote.effets();
		snprintf(ligne(L("Endurance", "Stamina"), endu <= 20.0f ? NEGATIF : endu <= 50.0f ? ATTENTION : POSITIF), T, "%.0f %%", endu);
		// pilote 0.3 : chaque bras, jambes, dos, hydratation
		snprintf(ligne(L("Bras gauche / droit", "Left / right arm"), ef.brasTetanises ? NEGATIF : PRIMAIRE), T, "%s / %s",
		         ef.bras[0] ? L("TÉTANISÉ", "PUMPED") : L("OK", "OK"), ef.bras[1] ? L("TÉTANISÉ", "PUMPED") : L("OK", "OK"));
		snprintf(ligne(L("Jambes / dos", "Legs / back"), std::max(g_pilote.jambes(), g_pilote.dos()) >= 60.0f ? ATTENTION : PRIMAIRE), T,
		         "%.0f %% / %.0f %%", g_pilote.jambes(), g_pilote.dos());
		snprintf(ligne(L("Hydratation", "Hydration"), ef.deshydrate ? (g_pilote.eau() < 25.0f ? NEGATIF : ATTENTION) : PRIMAIRE), T,
		         ef.deshydrate ? L("%.0f %% · bois au stand", "%.0f %% · drink in the pits") : "%.0f %%", g_pilote.eau());
		if (ef.gazMax < 0.999f || ef.freinMax < 0.999f)
			snprintf(ligne(L("Gaz / frein maximum", "Max throttle / brake"), ATTENTION), T, "%.0f %% / %.0f %%", ef.gazMax * 100.0f, ef.freinMax * 100.0f);
		if (std::fabs(ef.direction) > 0.001f)
			snprintf(ligne(L("La direction tire", "Steering pulls"), ATTENTION), T, "%s", ef.direction < 0.0f ? L("à gauche", "left") : L("à droite", "right"));
		section(L("BLESSURES", "INJURIES"));
		if (g_pilote.blessures.empty()) snprintf(ligne(L("Aucune blessure", "No injury"), POSITIF), T, "-");
		static char noms[pilote::MAX_BLESSURES][64];
		for (size_t i = 0; i < g_pilote.blessures.size() && i < static_cast<size_t>(pilote::MAX_BLESSURES); ++i) {
			const pilote::Blessure& b = g_pilote.blessures[i];
			snprintf(noms[i], sizeof(noms[i]), "%s (%s)", nomBlessure(b.type), nomGravite(b.gravite));
			char d[24]; dureeCourte(b.restant, d, sizeof(d));
			char* v = ligne(noms[i], b.gravite >= pilote::GRAVE ? NEGATIF : ATTENTION);
			if (g_cfg.economie) snprintf(v, T, L("guérit dans %s · soin %d cr", "heals in %s · care %d cr"), d, pilote::PRIX_SOIN[b.gravite]);
			else snprintf(v, T, L("guérit dans %s", "heals in %s"), d);
		}
		if (!g_pilote.historique.empty()) {   // pilote 0.3 : les 3 dernières blessures (10 sont gardées)
			section(L("DERNIÈRES BLESSURES", "RECENT INJURIES"));
			static char hist[3][64];
			for (size_t i = 0; i < g_pilote.historique.size() && i < 3; ++i) {
				const pilote::Evenement& e = g_pilote.historique[i];
				snprintf(hist[i], sizeof(hist[i]), "%s (%s)", nomBlessure(e.type), nomGravite(e.gravite));
				snprintf(ligne(hist[i], SECONDAIRE), T, "%.0f km/h", e.kmh);
			}
		}
		char touche[48]; nomRaccourci(g_cfg.toucheSoin, touche, sizeof(touche));
		static char aide[96];
		if (g_onglet == ONGLET_SOINS) snprintf(aide, sizeof(aide), L("Médecin : le bouton ci-dessus ou la touche %s (pire blessure d'abord)", "Doctor: the button above or key %s (worst injury first)"), touche);
		else snprintf(aide, sizeof(aide), L("Médecin : onglet SOINS ou la touche %s (pire blessure d'abord)", "Doctor: CARE tab or key %s (worst injury first)"), touche);
		snprintf(ligne(aide, TERTIAIRE), T, " ");
		return n;
	}

	// Bêta 3.4 : onglet CARBURANT
	int remplirCarburant()
	{
		int n = 0;
		auto section = [&](const char* t) { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = MUET; l.section = true; };
		auto ligne = [&](const char* t, unsigned long c) -> char* { LigneBilan& l = g_lignesBilan[n++]; l.libelle = t; l.valeur[0] = '\0'; l.couleur = c; l.section = false; return l.valeur; };
		constexpr size_t T = sizeof(LigneBilan::valeur);
		section(L("RÉSERVOIR (VALEURS DU JEU)", "TANK (GAME VALUES)"));
		if (g_carb.dernier() < 0.0f) snprintf(ligne(L("Réservoir actuel", "Fuel in tank"), SECONDAIRE), T, "%s", L("inconnu (roule un peu)", "unknown (ride a bit)"));
		else if (g_carb.capacite() > 0.0f)
			snprintf(ligne(L("Réservoir actuel", "Fuel in tank"), g_carb.alerte() >= 2 ? NEGATIF : g_carb.alerte() ? ATTENTION : PRIMAIRE), T,
			         "%.1f / %.1f L  (%.0f %%)", g_carb.niveau(), g_carb.capacite(), g_carb.pourcent());
		else snprintf(ligne(L("Réservoir actuel", "Fuel in tank"), PRIMAIRE), T, "%.1f L", g_carb.niveau());
		const float conso = g_carb.consommation(), aut = g_carb.autonomie();
		if (!g_carb.jeuConsomme()) snprintf(ligne(L("Consommation", "Consumption"), SECONDAIRE), T, "%s", L("le jeu ne consomme pas", "the game uses no fuel"));
		else if (conso > 0.0f) snprintf(ligne(L("Consommation / autonomie (estimées)", "Consumption / range (estimated)"), PRIMAIRE), T, "%.1f L/h  /  %.0f min", conso, std::max(0.0f, aut));
		else snprintf(ligne(L("Consommation / autonomie (estimées)", "Consumption / range (estimated)"), SECONDAIRE), T, "%s", L("mesure en cours", "measuring"));
		section(L("ATELIER", "WORKSHOP"));
		snprintf(ligne(L("Stock de carburant", "Fuel stock"), PRIMAIRE), T, "%.1f L", g_stockCarburant);
		if (typeMoteurEffectif() == MOTEUR_2T)
			snprintf(ligne(L("Stock d'huile 2 temps", "2-stroke oil stock"), g_stockHuile2T < 0.1f ? ATTENTION : PRIMAIRE), T, L("%.2f L (pour %.0f L d'essence)", "%.2f L (for %.0f L of fuel)"),
			         g_stockHuile2T, g_stockHuile2T / RATIO_MELANGE_2T);
		else if (g_cfg.niveauEntretien != 4)
			snprintf(ligne(L("Huile moteur (vidange)", "Engine oil (change)"), g_huile4T.aFaire() ? ATTENTION : PRIMAIRE), T, L("%.0f %% usée  (%.1f / %.0f h)", "%.0f %% used  (%.1f / %.0f h)"),
			         std::min(100.0f, g_huile4T.usure()), g_huile4T.heures(), g_huile4T.heuresVidange);
		if (g_detteCarburant > 0) snprintf(ligne(L("Carburant à crédit (remboursé sur les gains)", "Fuel owed (paid from earnings)"), NEGATIF), T, "%d cr", g_detteCarburant);
		snprintf(ligne(L("Carburant et huile cette saison", "Fuel and oil this season"), PRIMAIRE), T, "%d cr", g_saison.carburant);
		snprintf(ligne(L("Litres pour cette moto", "Liters for this bike"), PRIMAIRE), T, "%.1f L", g_litresVie);
		section(L("DERNIERS PLEINS", "LATEST REFUELS"));
		if (!g_nbHistoCarb) snprintf(ligne(L("Aucun plein enregistré", "No refuel recorded"), SECONDAIRE), T, "-");
		static char libelles[NB_HISTO_CARB][72];
		for (int i = 0; i < std::min(g_nbHistoCarb, 4); ++i) {
			char date[24] = "", moto[48] = ""; float litres = 0.0f, stock = 0.0f; int cout = 0, dette = 0;
			sscanf(g_histoCarb[i].texte, "%23[^|]|%47[^|]|%f|%f|%d|%d", date, moto, &litres, &stock, &cout, &dette);
			snprintf(libelles[i], sizeof(libelles[i]), "%s  %.26s", date, moto);
			char* v = ligne(libelles[i], dette > 0 ? ATTENTION : PRIMAIRE);
			if (dette > 0) snprintf(v, T, L("%.1f L  %d cr (+%d à crédit)", "%.1f L  %d cr (+%d owed)"), litres, cout, dette);
			else if (stock > 0.0f) snprintf(v, T, L("%.1f L  (%.1f du stock)  %d cr", "%.1f L  (%.1f from stock)  %d cr"), litres, stock, cout);
			else snprintf(v, T, "%.1f L  %d cr", litres, cout);
		}
		snprintf(ligne(L("Le plein se fait dans le jeu ; le mod le compte et le paie.", "Refuel in the game; the mod counts and pays it."), TERTIAIRE), T, " ");
		return n;
	}

	float dessinerLignesBilan(int n, float x0, float x1, float y, float hLigne, float fs)
	{
		for (int i = 0; i < n; ++i) {
			const LigneBilan& l = g_lignesBilan[i];
			if (l.section) {
				texte(l.libelle, x0, y + (MENU_SECTION - fs * 0.75f) / 2.0f + 0.003f, fs * 0.75f, 0, MUET, POLICE_GRASSE);
				y += MENU_SECTION;
				continue;
			}
			const float ft = std::min({fs, hLigne*0.85f, TAILLE_POLICE*(x1-x0-0.012f)/(std::max<size_t>(1, strlen(l.libelle)+strlen(l.valeur))*LARGEUR_CAR)});
			const float yt = y + (hLigne - ft) / 2.0f;
			texte(l.libelle, x0, yt, ft, 0, SECONDAIRE);
			texte(l.valeur, x1, yt, ft, 2, l.couleur, POLICE_GRASSE);
			y += hLigne;
		}
		return y;
	}

	// --- Menu ---------------------------------------------------------------------------
	// Bande oblique façon plaque de course, dans le même lot de quads que le menu.
	void bandeCourse(float x, float y, float w, float h, float pente, unsigned long couleur)
	{
		if (g_nq >= MAX_QUADS) return;
		rectangle(x, y, w, h, couleur);
		auto& q = g_quads[g_nq-1];
		q.m_aafPos[0][0] += pente;
		q.m_aafPos[3][0] += pente;
	}

	void dessinerTableauBord()
	{
		const float x=xContenu(), y=yPremiereLigne(), droite=MENU_X+MENU_L-MENU_PAD;
		const float fs = TAILLE_POLICE, esp = 0.008f;
		const float largeur = droite-x, w = (largeur-2*esp)/3.0f;
		const float h = 0.116f;
		struct Carte { const char* nom; float usure; bool active; int sprite; };
		const Carte cartes[] = {
			{L("MOTEUR", "ENGINE"), g_modele.usureMoteur(), g_cfg.actif!=0, SPR_V_MOTEUR},
			{L("PNEU AV", "FRONT TYRE"), g_modele.pneuAvantCreve()?100.0f:g_pneus[0].usure(), g_cfg.actif!=0, SPR_V_PNEUS},
			{L("PNEU AR", "REAR TYRE"), g_modele.pneuArriereCreve()?100.0f:g_pneus[1].usure(), g_cfg.actif!=0, SPR_V_PNEUS},
			{L("CHAÎNE", "CHAIN"), g_chaine.cassee()?100.0f:g_chaine.usure(), g_cfg.actif && g_cfg.niveauChaine!=CHAINE_DESACTIVEE, SPR_V_CHAINE},
			{L("FREINS", "BRAKES"), g_freins.pire(), g_cfg.actif && g_cfg.niveauFreins!=FREINS_DESACTIVES, SPR_V_FREINS},
			{L("EMBRAYAGE", "CLUTCH"), g_embrayage.usure(), g_cfg.actif && g_cfg.niveauEmbrayage!=EMBRAYAGE_DESACTIVE, SPR_V_EMBRAYAGE}
		};
		int critiques = 0, aSurveiller = 0;
		const Carte* priorite = nullptr;
		for (const Carte& c : cartes) {
			if (!c.active) continue;
			if (!priorite || c.usure > priorite->usure) priorite = &c;
			if (c.usure >= 80.0f) ++critiques;
			else if (c.usure >= 50.0f) ++aSurveiller;
		}
		const unsigned long etat = critiques ? NEGATIF : aSurveiller ? ATTENTION : priorite ? POSITIF : SECONDAIRE;
		char valeur[96];
		// Grande plaque : la pièce la plus usée en un coup d'œil, sans calculer une moyenne trompeuse.
		rectangle(x, y, largeur, 0.199f, 0xFF211A18);
		rectangle(x, y, 0.005f, 0.199f, ACCENT);
		for (int i=0; i<5; ++i)
			bandeCourse(droite-0.202f+i*0.030f, y, 0.016f, 0.199f, 0.046f, avecAlpha(ACCENT,0.12f+0.035f*i));
		{   // 3.2 : le tableau de bord suit la séance
			const bool apres = !g_enMarche && g_course.etat() == course::Course::TERMINEE;
			const char* phase = g_enMarche ? L("EN PISTE", "ON TRACK") : apres ? L("APRÈS LA MANCHE", "AFTER THE RACE") : L("AU STAND", "IN THE PITS");
			char t[96]; snprintf(t, sizeof(t), "%s  ·  %s", phase, L("État de la moto", "Bike condition"));
			texte(t, x+0.017f, y+0.020f, fs*1.12f, 0, SECONDAIRE, POLICE_GRASSE);
		}
		const char* titre = priorite ? priorite->nom : L("Désactivé", "Off");
		const float tailleTitre = std::min(fs*2.85f, fs*0.275f/(std::max<size_t>(1,strlen(titre))*LARGEUR_CAR));
		texte(titre, x+0.017f, y+0.061f, tailleTitre, 0, PRIMAIRE, POLICE_TITRE);
		if (priorite) {
			snprintf(valeur, sizeof(valeur), "%.0f%%", 100.0f-std::clamp(priorite->usure,0.0f,100.0f));
			texte(valeur, droite-0.021f, y+0.029f, fs*4.6f, 2, PRIMAIRE, POLICE_TITRE);
			snprintf(valeur, sizeof(valeur), L("Critiques : %d  /  À surveiller : %d", "Critical: %d  /  Watch: %d"), critiques, aSurveiller);
			rectangle(x+0.017f, y+0.147f, 0.006f, 0.012f, etat);
			texte(valeur, x+0.030f, y+0.143f, fs*0.89f, 0, PRIMAIRE, POLICE_GRASSE);
			// 3.2 : l'alerte du moment (pièce, essence ou blessure), sinon « prêt »
			const int alerteCarb = g_cfg.carbActif ? g_carb.alerte() : 0;
			const int bl = blessureASoigner();
			const char* alerte = critiques ? L("Priorité atelier", "Workshop priority") :
			                     alerteCarb >= 1 ? L("Essence basse", "Low fuel") :
			                     bl >= 0 ? L("Blessure à soigner", "Injury to treat") :
			                     aSurveiller ? L("À surveiller", "Keep an eye on it") : L("Prêt à rouler", "Ready to ride");
			const unsigned long ca = critiques || alerteCarb >= 3 ? NEGATIF : (alerteCarb >= 1 || bl >= 0 || aSurveiller) ? ATTENTION : POSITIF;
			texte(alerte, droite-0.021f, y+0.138f, fs*0.92f, 2, ca, POLICE_GRASSE);
		}
		rectangle(x, y+0.218f, largeur, 0.002f, avecAlpha(ACCENT,0.65f));

		for (int i=0; i<6; ++i) {
			const Carte& c=cartes[i];
			const float xx=x+(i%3)*(w+esp), yy=y+0.232f+(i/3)*(h+esp);
			const float u=std::clamp(c.usure,0.0f,100.0f);
			const unsigned long col=!c.active?MUET:u>=80?NEGATIF:u>=50?ATTENTION:POSITIF;
			rectangle(xx,yy,w,h,0xFF211C1A);
			rectangle(xx,yy,w,0.003f,avecAlpha(col,c.active && u>=50?0.95f:0.36f));
			icone(c.sprite,xx+w-0.012f-0.037f*CARRE,yy+0.015f,0.037f,avecAlpha(col,c.active?0.90f:0.48f));
			texte(c.nom,xx+0.011f,yy+0.016f,fs*0.87f,0,SECONDAIRE,POLICE_GRASSE);
			if (c.active) snprintf(valeur,sizeof(valeur),"%.0f%%",100.0f-u);
			else snprintf(valeur,sizeof(valeur),"%s",L("Désactivé","Off"));
			const float tv = c.active ? fs*2.04f : fs*1.13f;
			texte(valeur,xx+0.011f,yy+0.042f,tv,0,c.active && u>=50?col:c.active?PRIMAIRE:SECONDAIRE,POLICE_GRASSE);
			const float pas=(w-0.022f)/10.0f;
			for (int j=0; j<10; ++j) {
				const float niveau = c.active ? std::clamp((1.0f-u/100.0f)*10.0f-j,0.0f,1.0f) : 0.0f;
				rectangle(xx+0.011f+j*pas, yy+0.095f, pas-0.0015f, 0.007f, avecAlpha(MUET,0.45f));
				if (niveau > 0) rectangle(xx+0.011f+j*pas, yy+0.095f, (pas-0.0015f)*niveau, 0.007f, col);
			}
		}

		const char* titres[] = {L("Temp. moteur", "Engine temp."), L("Temp. eau", "Coolant temp."), L("Heures de roulage", "Riding hours")};
		const float mesures[] = {g_tempMoteur, g_tempEau, g_heuresTotal};
		const int icones[] = {SPR_V_TEMP, SPR_V_LIQUIDE, SPR_JAUGE};
		for (int i=0; i<3; ++i) {
			const float xx=x+i*(w+esp), yy=y+0.491f;
			rectangle(xx,yy,w,0.081f,0xFF211C1A);
			icone(icones[i],xx+w-0.010f-0.029f*CARRE,yy+0.040f,0.029f,ACCENT);
			const float ft=std::min(fs*0.87f, fs*(w-0.022f)/(std::max<size_t>(1,strlen(titres[i]))*LARGEUR_CAR));
			texte(titres[i],xx+0.011f,yy+0.011f,ft,0,SECONDAIRE);
			if (i == 2) snprintf(valeur,sizeof(valeur),"%.1f h",mesures[i]);
			else if (!std::isfinite(mesures[i]) || mesures[i]<=0.0f) snprintf(valeur,sizeof(valeur),"--");
			else snprintf(valeur,sizeof(valeur),"%.0f °C",mesures[i]);
			texte(valeur,xx+0.011f,yy+0.041f,fs*1.4f,0,PRIMAIRE,POLICE_GRASSE);
		}
	}

	// 3.1 : une phrase d'aide pour les réglages les plus utilisés (nullptr = aucune)
	const char* aideElement(int e)
	{
		if (estTuile(e)) return L("Solidité de la pièce : de Fragile à Désactivé", "Part strength: from Fragile to Off");
		switch (e) {
		case EL_PROFIL: return L("Un clic règle la casse, la réparation et l'économie d'un coup", "One click sets damage, repairs and economy at once");
		case EL_PRESET: return L("Niveau de casse rapide (Personnalisé dès qu'une pièce change)", "Quick damage level (Custom as soon as a part changes)");
		case EL_ACTIF: return L("Coupe ou remet toute la casse du mod", "Turns all of the mod's damage off or on");
		case EL_STAND: return L("Comment on répare : touche rapide, stand, ou les deux", "How you repair: quick key, pits, or both");
		case EL_POINT_DEPART: return L("Arrêté où tu veux partir : droite = poser ici, gauche = retirer (départ arrêté)", "Stopped where you want to start: right = place here, left = remove (standing start)");
		case EL_FANTOMES: return L("Les pilotes virtuels dessinés sur la piste. Ils rejouent tes 5 derniers tours propres : les plus rapides ton meilleur, les plus lents tes tours plus lents", "Virtual riders drawn on the track. They replay your last 5 clean laps: the fastest your best one, the slowest your slower ones");
		case EL_FANTOMES_DIST: return L("Au-delà, les fantômes ne sont pas dessinés (le jeu ne peut pas les cacher derrière les bosses)", "Beyond this, ghosts are not drawn (the game cannot hide them behind jumps)");
		case EL_FANTOMES_VUE: return L("Choisis la caméra que tu utilises en roulant, pour que les fantômes soient à la bonne place", "Pick the camera you ride with, so the ghosts are in the right place");
		case EL_FANTOMES_HAUT: return L("Si les pilotes flottent ou s'enfoncent dans la piste : monte (+) ou descends (-)", "If riders float or sink into the track: move them up (+) or down (-)");
		case EL_FANTOMES_3D: return L("Dessine les pilotes dans la 3D du jeu avec la vraie caméra : ils sont cachés par les bosses. Sort de l'API PiBoSo (hors ligne seulement)", "Draws riders inside the game's 3D with the real camera: jumps hide them. Goes beyond the PiBoSo API (offline only)");
		case EL_FANTOMES_TAILLE: return L("Si les pilotes paraissent trop gros ou trop petits par rapport à toi", "If riders look too big or too small next to you");
		case EL_RADAR: return L("Radar des pilotes autour de toi (50 m)", "Radar of the riders around you (50 m)");
		case EL_ALERTE_COTE: return L("Message et bip « pilote à gauche / à droite » quand un pilote est à côté de toi", "Message and beep \"rider on your left / right\" when a rider is beside you");
		case EL_COACH: return L("Après chaque tour, le coach te dit le virage où tu perds le plus de temps. Marche aussi en ligne", "After each lap the coach tells you the turn where you lose the most time. Works online too");
		case EL_COACH_VOIX: return L("La voix de Windows lit le conseil. Sans voix, le conseil reste affiché à l'écran", "The Windows voice reads the tip. Without a voice the tip stays on screen");
		case EL_COACH_VOLUME: return L("Volume de la voix du coach", "Coach voice volume");
		case EL_COACH_SEUIL: return L("Le coach ne parle que si tu perds au moins ce temps dans un virage", "The coach only speaks if you lose at least this much time in one turn");
		case EL_COACH_TOUCHE: return L("Coupe ou remet la voix pendant que tu roules", "Mutes or unmutes the voice while you ride");
		case EL_COACH_TEST: return L("Dit une phrase d'essai pour vérifier la voix", "Says a test sentence to check the voice");
		case EL_COACH_VIRAGES: return L("Repérés après 3 tours gardés. Entrée : les repérer à nouveau (piste changée)", "Found after 3 kept laps. Enter: find them again (track changed)");
		case EL_RECOMMENCER: return L("En piste : abandonne la course en cours (non comptée) et la reprend depuis le début", "On track: drops the current race (not counted) and starts it again from the beginning");
		case EL_ZONE: return L("Arrêté au bord de la piste : droite = poser ici, gauche = retirer. Compte comme le stand", "Stopped by the track: right = place here, left = remove. Counts as the pits");
		case EL_COURSE: return L("Mode course : réparation au stand seulement, avec un temps d'arrêt", "Race mode: repairs in the pits only, with a stop time");
		case EL_DUREE: return L("Temps d'arrêt au stand pour poser les pièces", "Pit stop time to fit the parts");
		case EL_CONSERVER: return L("Garde l'usure de chaque moto d'une piste à l'autre", "Keeps each bike's wear from one track to the next");
		case EL_ECONOMIE: return L("Les pièces coûtent des crédits, gagnés en roulant et en course", "Parts cost credits, earned by riding and racing");
		case EL_PERF_QUALITE: return L("Les pièces d'occasion ou de compétition changent la puissance", "Used or race parts change the power");
		case EL_TERRAIN: return L("Le terrain change l'usure (sable, boue, dur) ; Auto le devine", "The ground changes wear (sand, mud, hard); Auto guesses it");
		case EL_HUD_UNIQUE: return L("Un seul panneau ou des panneaux séparés à l'écran", "One panel or separate panels on screen");
		case EL_VIBRATIONS: return L("Vibrations de la manette quand une pièce est abîmée", "Controller rumble when a part is damaged");
		case EL_CHAMP_VIRTUEL: return L("Chaque course virtuelle compte, avec les mêmes rivaux toute la saison", "Each virtual race counts, same rivals all season");
		case EL_CHAMP_BUDGET: return g_budgetVerse && g_champ.enCours() ? L("Budget déjà versé pour ce championnat : le prochain à la fin de celui-ci", "Budget already paid for this championship: the next one when it ends")
		                                                     : L("Crédits donnés au lancement du championnat (avec l'économie)", "Credits given when the championship starts (with the economy)");
		case EL_CAL_MODE: return L("Mes pistes : une piste par manche, à charger toi-même dans le jeu", "My tracks: one track per round, load it yourself in the game");
		case EL_CAL_PISTE: return L("Pistes de ton dossier mods/tracks et celles où tu as déjà roulé", "Tracks in your mods/tracks folder and those you already rode");
		case EL_CAL_HASARD: return L("Tire au hasard les pistes des manches pas encore courues", "Picks random tracks for the rounds not raced yet");
		case EL_COURSE_ACTIVE: return L("Hors ligne : qualifs, départ et course contre les pilotes virtuels", "Offline: qualifying, start and race against the virtual riders");
		case EL_COURSE_QUALIF: return L("Ton 1er tour chrono après le tour de sortie fixe ta place sur la grille", "Your 1st timed lap after the out-lap sets your grid slot");
		case EL_COURSE_DEPART: return L("Arrêté : arrête-toi, panneau 15, panneau 5, puis la grille tombe", "Standing: stop, 15 board, 5 board, then the gate drops");
		case EL_CHAMPIONNAT: return L("Compte tes vraies courses du jeu (hors ligne ou en ligne)", "Counts your real game races (offline or online)");
		case EL_LIGNE_ACTIF: return L("Points de chaque joueur aux Courses 1 et 2 du jeu en ligne (barème 25, 22, 20...)", "Each player's points in the game's online Race 1 and 2 (25, 22, 20...)");
		case EL_LIGNE_MANCHES: return L("Le championnat s'arrête après ce nombre de manches", "The championship ends after this many races");
		case EL_LIGNE_NOUVEAU: return L("Remet tous les points à zéro (appuie deux fois)", "Resets all points (press twice)");
		case EL_CODE_COPIER: return L("Envoie ce code à ton ami : même casse, même essence, même économie", "Send this code to your friend: same damage, fuel and economy");
		case EL_CODE_COLLER: return L("Copie le code RT1-... de ton ami, puis appuie ici", "Copy your friend's RT1-... code, then press here");
		default: return nullptr;
		}
	}

	// --- 3.1 : favoris -------------------------------------------------------------------
	// Enregistrés par leur libellé français (stable d'une version à l'autre), séparés par « | ».
	void cleFavori(int e, char* out, size_t n)
	{
		const int langue = g_langue; g_langue = 0;
		const char* lib = ""; char v[96]; unsigned long c = 0;
		texteElement(e, lib, v, sizeof(v), c);
		g_langue = langue;
		snprintf(out, n, "%s", lib ? lib : "");
	}
	bool epinglable(int e)
	{
		return e >= 0 && e < NB_LIGNES && e != EL_PROFIL && !estFavoriLigne(e) && !estPiece(e) && !estSusp(e) &&
		       !(e >= EL_SPONSOR_0 && e <= EL_SPONSOR_DERNIER) && !(e >= EL_EQUIPE_0 && e <= EL_EQUIPE_DERNIERE) && e != EL_PALM_EXPORT && e != EL_NOUVELLE_SAISON && e != EL_RAPPORT_BUG && e != EL_TEST && e != EL_LIGNE_NOUVEAU && e != EL_CODE_COPIER && e != EL_CODE_COLLER;
	}
	void sauverFavoris()
	{
		char tout[1024] = "", cle[96];
		for (int i = 0; i < g_nbFavoris; ++i) {
			cleFavori(g_favoris[i], cle, sizeof(cle));
			if (i) strncat(tout, "|", sizeof(tout) - strlen(tout) - 1);
			strncat(tout, cle, sizeof(tout) - strlen(tout) - 1);
		}
		ecrireIni("menu", "favoris", tout);
	}
	void chargerFavoris(const char* chemin)
	{
		char tout[1024];
		GetPrivateProfileStringA("menu", "favoris", "\x01", tout, sizeof(tout), chemin);
		g_nbFavoris = 0;
		if (tout[0] == '\x01') {   // premier lancement : les réglages qu'on change le plus
			static const int DEFAUT[] = {EL_STAND, EL_CONSERVER, EL_ECONOMIE, EL_HUD_UNIQUE, EL_VIBRATIONS, EL_LANGUE};
			for (int e : DEFAUT) g_favoris[g_nbFavoris++] = e;
			return;
		}
		char* reste = tout;
		while (reste && *reste && g_nbFavoris < NB_FAVORIS) {
			char* fin = strchr(reste, '|');
			if (fin) *fin = '\0';
			char cle[96];
			for (int e = 0; e < NB_LIGNES; ++e) {
				if (!epinglable(e) || estFavori(e)) continue;
				cleFavori(e, cle, sizeof(cle));
				if (cle[0] && strcmp(cle, reste) == 0) { g_favoris[g_nbFavoris++] = e; break; }
			}
			reste = fin ? fin + 1 : nullptr;
		}
	}
	void basculerFavori(int e)
	{
		e = cibleFavori(e);
		if (!epinglable(e)) { afficherMessage(L("CETTE LIGNE NE PEUT PAS ÊTRE EN FAVORI", "THIS LINE CANNOT BE A FAVOURITE"), SECONDAIRE, 2000); return; }
		for (int i = 0; i < g_nbFavoris; ++i)
			if (g_favoris[i] == e) {
				for (int j = i; j + 1 < g_nbFavoris; ++j) g_favoris[j] = g_favoris[j + 1];
				--g_nbFavoris;
				sauverFavoris();
				afficherMessage(L("RETIRÉ DES FAVORIS", "REMOVED FROM FAVOURITES"), SECONDAIRE, 2000);
				if (g_onglet == ONGLET_FAVORIS && !ligneVisible(g_selection)) g_selection = g_nbFavoris ? EL_FAV_0 + std::min(i, g_nbFavoris - 1) : EL_PROFIL;
				return;
			}
		if (g_nbFavoris >= NB_FAVORIS) { afficherMessage(L("FAVORIS PLEINS (8 AU MAXIMUM)", "FAVOURITES FULL (8 AT MOST)"), ATTENTION, 2500); return; }
		g_favoris[g_nbFavoris++] = e;
		sauverFavoris();
		afficherMessage(L("AJOUTÉ AUX FAVORIS (RÉGLAGES > FAVORIS)", "ADDED TO FAVOURITES (SETTINGS > FAVOURITES)"), POSITIF, 2500);
	}

	// 3.1 : profils de jeu en trois cartes
	void dessinerProfils(float y, bool choisi, float mx, float my, bool sourisOk)
	{
		const float fs = TAILLE_POLICE, esp = 0.007f;
		const float w = (largeurContenu() - 2.0f * esp) / NB_PROFILS, h = hauteurElement(EL_PROFIL) - 0.006f;
		const int actuel = profilActuel();
		for (int i = 0; i < NB_PROFILS; ++i) {
			const float x = xContenu() + i * (w + esp);
			const bool on = i == actuel, survol = sourisOk && dans(mx, my, x, y, w, h);
			rectangle(x, y, w, h, on ? avecAlpha(ACCENT, 0.32f) : avecAlpha(PRIMAIRE, survol ? 0.11f : 0.05f));
			if (on) { rectangle(x, y, 0.004f, h, ACCENT); bandeCourse(x + w - 0.016f, y, 0.006f, h, 0.008f, ACCENT); }
			else if (choisi) rectangle(x, y + h - 0.002f, w, 0.002f, avecAlpha(ACCENT, 0.6f));
			texte(N(NOMS_PROFILS, i), x + 0.012f, y + 0.008f, fs * 1.15f, 0, on ? PRIMAIRE : SECONDAIRE, POLICE_TITRE);
			const char* d = N(DESC_PROFILS, i);
			const float fd = std::min(fs * 0.74f, fs * (w - 0.020f) / (std::max<size_t>(1, strlen(d)) * LARGEUR_CAR));
			texte(d, x + 0.012f, y + h - 0.008f - fd, fd, 0, on ? PRIMAIRE : TERTIAIRE);
		}
	}
	// 3.1 : tuile d'une pièce (onglet CASSE)
	void dessinerTuile(int e, float y, bool choisi)
	{
		static const int SPR[6] = {SPR_V_MOTEUR, SPR_V_PNEUS, SPR_V_FREINS, SPR_V_EMBRAYAGE, SPR_V_CHAINE, SPR_V_PILOTE};
		const float fs = TAILLE_POLICE, x = xTuile(e), w = lTuile(), h = MENU_TUILE - 0.007f;
		const char* lib = ""; char val[64]; unsigned long cv = PRIMAIRE;
		texteElement(e, lib, val, sizeof(val), cv);
		rectangle(x, y, w, h, choisi ? avecAlpha(ACCENT, 0.16f) : avecAlpha(PRIMAIRE, 0.055f));
		rectangle(x, y, w, 0.003f, choisi ? ACCENT : avecAlpha(PRIMAIRE, 0.14f));
		const float ic = 0.024f;
		icone(SPR[e - EL_MOTEUR], x + 0.008f, y + 0.010f, ic, choisi ? ACCENT : SECONDAIRE);
		const float xl = x + 0.014f + ic * CARRE, fl = std::min(fs * 0.86f, fs * (x + w - 0.008f - xl) / (std::max<size_t>(1, strlen(lib)) * LARGEUR_CAR));
		texte(lib, xl, y + 0.010f + (ic - fl) / 2.0f, fl, 0, choisi ? PRIMAIRE : SECONDAIRE, POLICE_GRASSE);
		const float yv = y + h - 0.010f - fs * 1.05f;
		const unsigned long cf = choisi ? ACCENT : TERTIAIRE;
		texte("<", x + 0.010f, yv, fs * 1.05f, 0, cf, POLICE_GRASSE);
		texte(">", x + w - 0.010f, yv, fs * 1.05f, 2, cf, POLICE_GRASSE);
		const float fv = std::min(fs * 1.05f, fs * (w - 0.040f) / (std::max<size_t>(1, strlen(val)) * LARGEUR_CAR));
		texte(val, x + w / 2.0f, yv + (fs * 1.05f - fv) / 2.0f, fv, 1, cv, POLICE_GRASSE);
		if (estFavori(e)) rectangle(x + w - 0.007f, y + 0.008f, 0.003f, 0.012f, ACCENT);
	}

	void dessinerMenu(float mx, float my, bool sourisOk)
	{
		const float h = hauteurMenu();
		const float fs = TAILLE_POLICE, lh = HAUTEUR_LIGNE;
		rectangle(MENU_X, MENU_Y, MENU_L, h, 0xFB151210);

		// Numéro de course et rail de navigation contrasté.
		rectangle(MENU_X,MENU_Y,MENU_L,MENU_TITRE,0xFF27201C);
		rectangle(MENU_X,MENU_Y,MENU_L,0.003f,ACCENT);
		rectangle(MENU_X,MENU_Y+MENU_TITRE-0.002f,MENU_L,0.002f,avecAlpha(ACCENT,0.53f));
		const float nx=MENU_X+0.011f, ny=MENU_Y+0.008f;
		bandeCourse(nx,ny,0.060f,MENU_TITRE-0.016f,0.012f,ACCENT);
		rectangle(nx+0.012f,ny+0.003f,0.041f,MENU_TITRE-0.022f,0xFF1E1814);
		texte("MXB",nx+0.032f,ny+0.005f,fs*1.37f,1,PRIMAIRE,POLICE_TITRE);
		texte("RACE TEAM",nx+0.080f,MENU_Y+0.006f,fs*1.3f,0,PRIMAIRE,POLICE_TITRE);   // 3.1 : nouveau nom
		texte(VERSION_MOD "  /  cross6200  /  ex Engine & Tyre Damage",nx+0.081f,MENU_Y+0.032f,fs*0.66f,0,SECONDAIRE);
		const char* ecran=N(NOMS_ONGLETS,g_onglet);
		const float tag=xFermer()-0.023f;
		for(int j=0;j<3;++j) bandeCourse(tag-0.181f+j*0.012f,ny,0.006f,MENU_TITRE-0.016f,0.010f,avecAlpha(ACCENT,0.44f));
		const float fe=std::min(fs*1.05f,fs*0.137f/(std::max<size_t>(1,strlen(ecran))*LARGEUR_CAR));
		texte(ecran,tag,MENU_Y+(MENU_TITRE-fe)*0.5f,fe,2,PRIMAIRE,POLICE_GRASSE);
		const bool surFermer = sourisOk && dans(mx,my,xFermer(),yFermer(),lh*CARRE,lh);
		icone(SPR_FERMER,xFermer(),yFermer(),lh,surFermer?NEGATIF:SECONDAIRE);
		// 3.1 : familles (grandes plaques) puis sous-onglets de la famille ouverte
		const int famille = familleDe(g_onglet);
		for (int f = 0; f < NB_FAMILLES; ++f) {
			const float xx = xFamille(f), yy = yFamilles(), ww = lFamille();
			const bool actif = f == famille, survol = sourisOk && dans(mx, my, xx, yy, ww, MENU_FAMILLE);
			rectangle(xx, yy, ww, MENU_FAMILLE, actif ? avecAlpha(ACCENT, 0.50f) : avecAlpha(PRIMAIRE, survol ? 0.13f : 0.05f));
			if (actif) {
				rectangle(xx, yy + MENU_FAMILLE - 0.003f, ww, 0.003f, ACCENT);
				bandeCourse(xx + ww - 0.020f, yy, 0.007f, MENU_FAMILLE, 0.008f, avecAlpha(PRIMAIRE, 0.35f));
			}
			const char* nom = L(FAMILLES[f].fr, FAMILLES[f].en);
			const float ft = std::min(fs * 1.05f, fs * (ww - 0.030f) / (std::max<size_t>(1, strlen(nom)) * LARGEUR_CAR));
			texte(nom, xx + ww / 2.0f, yy + (MENU_FAMILLE - ft) / 2.0f, ft, 1, actif ? PRIMAIRE : SECONDAIRE, POLICE_TITRE);
		}
		for (int o = FAMILLES[famille].premier; o < finFamille(famille); ++o) {
			const float xx = xSousOnglet(o), yy = ySousOnglets(), ww = lSousOnglet(o);
			const bool actif = o == g_onglet, survol = sourisOk && dans(mx, my, xx, yy, ww, MENU_SOUS_ONGLET);
			rectangle(xx, yy, ww, MENU_SOUS_ONGLET, actif ? avecAlpha(PRIMAIRE, 0.88f) : avecAlpha(PRIMAIRE, survol ? 0.14f : 0.06f));
			const char* nom = N(NOMS_ONGLETS, o);
			const float ft = std::min(fs * 0.82f, fs * (ww - 0.012f) / (std::max<size_t>(1, strlen(nom)) * LARGEUR_CAR));
			texte(nom, xx + ww / 2.0f, yy + (MENU_SOUS_ONGLET - ft) / 2.0f, ft, 1, actif ? (FOND_UI | 0xFF000000) : SECONDAIRE, POLICE_GRASSE);
		}

		char valeur[64];
		const char* libelle = "";
		if (g_onglet == ONGLET_DASH) {
			dessinerTableauBord();
		} else if (g_onglet == ONGLET_BILAN || g_onglet == ONGLET_CARRIERE || g_onglet == ONGLET_TROPHEES || g_onglet == ONGLET_PROCHAINE) {
			const int n = g_onglet == ONGLET_CARRIERE ? remplirCarriere() :
			              g_onglet == ONGLET_TROPHEES ? remplirTropheesA4() :
			              g_onglet == ONGLET_PROCHAINE ? remplirProchaine() : remplirBilan(true);
			// Hauteur des lignes : tout doit tenir au-dessus des boutons
			int sections = 0;
			for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
			// 3.0 RC6 : place pour la courbe d'usure du moteur sous le bilan
			const bool graphe = g_onglet == ONGLET_BILAN && g_bilan.nCourbe > 0;
			const float hGraphe = graphe ? 0.090f : 0.0f;
			const float place = yBoutons() - 0.012f - yPremiereLigne() - sections * MENU_SECTION - hGraphe;
			const float hl = std::min(0.92f * MENU_LIGNE, place / std::max(1, n - sections));
			const float droite = MENU_X + MENU_L - MENU_PAD;
			const float bas = dessinerLignesBilan(n, xContenu(), droite, yPremiereLigne(), hl, fs);
			if (graphe) {   // 3.0 RC6 : barres d'usure moteur, couleur = cause
				const float largeur = droite - xContenu();
				const float yt = bas + 0.008f, h = 0.040f, yb = yt + 0.018f;
				char t[96];
				const int secondes = static_cast<int>(g_bilan.dureeTranche + 0.5f);
				snprintf(t, sizeof(t), L("USURE MOTEUR PENDANT LA SORTIE (1 barre = %d s)", "ENGINE WEAR DURING THE RUN (1 bar = %d s)"), secondes);
				texte(t, xContenu(), yt, fs * 0.72f, 0, MUET, POLICE_GRASSE);
				float maxi = 0.0f;
				for (int i = 0; i < g_bilan.nCourbe; ++i) maxi = std::max(maxi, g_bilan.courbe[i]);
				const float lb = largeur / Bilan::NB_COURBE;
				rectangle(xContenu(), yb + h, largeur, 0.0015f, avecAlpha(PRIMAIRE, 0.15f));
				for (int i = 0; i < g_bilan.nCourbe; ++i) {
					const float v = maxi > 0.0f ? g_bilan.courbe[i] / maxi : 0.0f;
					const float hb = std::max(0.002f, h * v);
					const unsigned long c = g_bilan.cause[i] == 2 ? NEGATIF : g_bilan.cause[i] == 1 ? ATTENTION : SECONDAIRE;
					rectangle(xContenu() + i * lb + lb * 0.15f, yb + h - hb, lb * 0.7f, hb, c);
				}
				texte(L("rouge : chute   orange : rupteur ou surrégime", "red: crash   orange: rev limiter or over-rev"),
				      xContenu(), yb + h + 0.005f, fs * 0.62f, 0, TERTIAIRE);
			}
			if (g_onglet == ONGLET_CARRIERE && g_barreA4) {
				const float largeur = droite - xContenu();
				rectangle(xContenu(), bas + 0.003f, largeur, 0.004f, MUET);
				rectangle(xContenu(), bas + 0.003f, largeur * progressionA4(), 0.004f, POSITIF);
			}
		} else {
			// Sections et lignes de l'onglet ouvert
			for (const SectionNom& s : SECTIONS) {
				if (ongletDe(s.premier) != g_onglet || !ligneVisible(s.premier)) continue;
				const float ys = yElement(s.premier) - MENU_SECTION;
				rectangle(xContenu()-0.004f, ys+0.002f, largeurContenu()+0.008f, MENU_SECTION-0.004f, avecAlpha(PRIMAIRE,0.055f));
				texte(L(s.fr, s.en), xContenu()+0.004f, ys + (MENU_SECTION - fs * 0.75f) / 2.0f + 0.003f, fs * 0.75f, 0, SECONDAIRE, POLICE_GRASSE);
			}
			const float xc = MENU_X + MENU_L - MENU_PAD - MENU_CONTROLE;
			for (int e = premiereLigne(g_onglet); e < finLignes(g_onglet); ++e) {
				if (!ligneVisible(e)) continue;   // 3.1
				const float y = yElement(e);
				const bool choisi = (e == g_selection);
				if (e == EL_PROFIL) { dessinerProfils(y, choisi, mx, my, sourisOk); continue; }   // 3.1
				if (estTuile(e)) { dessinerTuile(e, y, choisi); continue; }
				const int ec = cibleFavori(e);
				if (choisi) {
					rectangle(xContenu()-0.004f, y, largeurContenu() + 0.008f, MENU_LIGNE, avecAlpha(ACCENT, 0.13f));
					rectangle(xContenu()-0.004f, y+0.002f, 0.002f, MENU_LIGNE-0.004f, ACCENT);
				}
				unsigned long cv;
				texteElement(e, libelle, valeur, sizeof(valeur), cv);
				const float yt = y + (MENU_LIGNE - fs) / 2.0f;
				const float fl = std::min(fs, fs*(xc-xContenu()-0.010f)/(std::max<size_t>(1,strlen(libelle))*LARGEUR_CAR));
				texte(libelle, xContenu(), y+(MENU_LIGNE-fl)/2.0f, fl, 0, choisi ? PRIMAIRE : SECONDAIRE);
				// Contrôle « <  valeur  > » (les touches s'ouvrent en capture, sans flèches)
				const bool capture = (ec == EL_TOUCHE_REPARATION || ec == EL_TOUCHE_MENU || ec == EL_TOUCHE_LUNETTES || ec == EL_TOUCHE_FICHE || ec == EL_TOUCHE_SOIN || ec == EL_NOUVELLE_SAISON || ec == EL_RAPPORT_BUG || ec == EL_PALM_EXPORT || ec == EL_LIGNE_NOUVEAU || ec == EL_CODE_COPIER || ec == EL_CODE_COLLER ||
				                       e == EL_CARB_ACHAT || ec == EL_HUILE_ACHAT || ec == EL_VIDANGE || ec == EL_MEDECIN || ec == EL_ENTRETIEN_CHAINE || ec == EL_CONDITION || (estSusp(ec) && suspBouton(ec)) ||   // CONDITION : lecture seule
				                       (estPiece(ec) && (BITS_PIECES[ec - EL_PIECE_0] == P_LIQUIDE || ((g_commandes | g_piecesEnCours) & BITS_PIECES[ec - EL_PIECE_0]))));   // 3.1 : pas de choix de qualité
				rectangle(xc, y + 0.004f, MENU_CONTROLE, MENU_LIGNE - 0.008f, avecAlpha(PRIMAIRE, choisi ? 0.10f : 0.05f));
				if (!capture) {
					const unsigned long cf = choisi ? ACCENT : TERTIAIRE;
					texte("<", xc + LARGEUR_CAR, yt, fs, 0, cf, POLICE_GRASSE);
					texte(">", xc + MENU_CONTROLE - LARGEUR_CAR, yt, fs, 2, cf, POLICE_GRASSE);
				}
				const float fv=std::min(fs, fs*(MENU_CONTROLE-(capture?0.010f:0.028f))/(std::max<size_t>(1,strlen(valeur))*LARGEUR_CAR));
				texte(valeur, xc + MENU_CONTROLE / 2.0f, y+(MENU_LIGNE-fv)/2.0f, fv, 1, cv, estPiece(e) ? POLICE_GRASSE : POLICE_NORMALE);
				if (estFavori(ec)) rectangle(MENU_X + MENU_L - MENU_PAD + 0.004f, y + 0.006f, 0.003f, MENU_LIGNE - 0.012f, ACCENT);   // 3.1 : favori
			}
			if (g_onglet == ONGLET_FAVORIS && !g_nbFavoris)
				texte(L("Aucun favori : sélectionne un réglage dans un autre onglet et appuie sur F", "No favourites: select a setting in another tab and press F"),
				      xContenu(), yElement(EL_PROFIL) + hauteurElement(EL_PROFIL) + 0.6f * MENU_SECTION, fs * 0.8f, 0, SECONDAIRE);
			if (g_onglet == ONGLET_CARB) {   // Bêta 3.4
				const int n = remplirCarburant();
				int sections = 0;
				for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
				const float y0 = yElement(EL_VIDANGE) + MENU_LIGNE + 0.006f;
				const float place = yBoutons() - 0.012f - y0 - sections * MENU_SECTION;
				const float hl = std::min(0.85f * MENU_LIGNE, place / std::max(1, n - sections));
				dessinerLignesBilan(n, xContenu(), MENU_X + MENU_L - MENU_PAD, y0, hl, fs * 0.92f);
			}
			if (g_onglet == ONGLET_PILOTE || g_onglet == ONGLET_SOINS) {   // 3.1
				const int n = remplirPilote();
				int sections = 0;
				for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
				const float y0 = yElement(g_onglet == ONGLET_PILOTE ? EL_CONDITION : EL_GUERISON) + MENU_LIGNE + 0.006f;
				const float place = yBoutons() - 0.012f - y0 - sections * MENU_SECTION;
				const float hl = std::min(0.85f * MENU_LIGNE, place / std::max(1, n - sections));
				dessinerLignesBilan(n, xContenu(), MENU_X + MENU_L - MENU_PAD, y0, hl, fs * 0.92f);
			}
			if (g_onglet == ONGLET_CHAMP) {   // 3.1
				const int n = remplirChampionnat();
				int sections = 0;
				for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
				const float y0 = basElement(EL_CHAMPIONNAT) + 0.006f;
				const float place = yBoutons() - 0.012f - y0 - sections * MENU_SECTION;
				const float hl = std::min(0.85f * MENU_LIGNE, place / std::max(1, n - sections));
				dessinerLignesBilan(n, xContenu(), MENU_X + MENU_L - MENU_PAD, y0, hl, fs * 0.92f);
			}
			if (g_onglet == ONGLET_LIGNE) {   // 3.2
				const int n = remplirLigne();
				int sections = 0;
				for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
				const float y0 = basElement(EL_CODE_COLLER) + 0.006f;
				const float place = yBoutons() - 0.012f - y0 - sections * MENU_SECTION;
				const float hl = std::min(0.85f * MENU_LIGNE, place / std::max(1, n - sections));
				dessinerLignesBilan(n, xContenu(), MENU_X + MENU_L - MENU_PAD, y0, hl, fs * 0.92f);
			}
			if (g_onglet == ONGLET_EQUIPE || g_onglet == ONGLET_PALMARES) {   // 3.1
				const int n = g_onglet == ONGLET_EQUIPE ? remplirEquipe() : remplirPalmares();
				int sections = 0;
				for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
				const float y0 = yElement(g_onglet == ONGLET_EQUIPE ? EL_EQUIPE_DERNIERE : EL_PALM_EXPORT) + MENU_LIGNE + 0.006f;
				const float place = yBoutons() - 0.012f - y0 - sections * MENU_SECTION;
				const float hl = std::min(0.85f * MENU_LIGNE, place / std::max(1, n - sections));
				dessinerLignesBilan(n, xContenu(), MENU_X + MENU_L - MENU_PAD, y0, hl, fs * 0.92f);
			}
			if (g_onglet == ONGLET_HISTO) {   // Bêta 3.2
				const int n = remplirHistorique();
				int sections = 0;
				for (int i = 0; i < n; ++i) if (g_lignesBilan[i].section) ++sections;
				const float y0 = yElement(EL_NOUVELLE_SAISON) + MENU_LIGNE + 0.006f;
				const float place = yBoutons() - 0.012f - y0 - sections * MENU_SECTION;
				const float hl = std::min(0.85f * MENU_LIGNE, place / std::max(1, n - sections));
				dessinerLignesBilan(n, xContenu(), MENU_X + MENU_L - MENU_PAD, y0, hl, fs * 0.92f);
			}
			if (g_onglet == ONGLET_SUSP) {
				// État du test de suspensions (dernier verdict, réglage _auto prêt...)
				char etat[200]; unsigned long ce = SECONDAIRE;
				Lab_StatusText(etat, sizeof(etat), &ce);
				if (strlen(etat) > 84) { memcpy(etat + 81, "...", 4); }
				texte(etat, xContenu(), yElement(EL_PRESSION_AR) + MENU_LIGNE + 0.4f * MENU_SECTION, fs * 0.8f, 0, ce);   // 3.1 : sous la pression des pneus
			}
			if (g_onglet == ONGLET_ATELIER) {
				// Crédits à droite du titre « PIÈCES », puis comment en gagner
				char ligne2[100];
				const float ys = yElement(EL_PIECE_0) - MENU_SECTION;
				snprintf(ligne2, sizeof(ligne2), L("Crédits : %d", "Credits: %d"), g_credits);
				if (g_cfg.economie) texte(ligne2, MENU_X + MENU_L - MENU_PAD, ys + (MENU_SECTION - fs) / 2.0f + 0.002f, fs, 2, ACCENT, POLICE_GRASSE);
				float yi = yElement(EL_PIECE_DERNIERE) + MENU_LIGNE + 0.4f * MENU_SECTION;
				if (g_cfg.economie)
					snprintf(ligne2, sizeof(ligne2), L("Gains : +%d par km, +%d par tour, +%d en fin de course",
					                                   "Earnings: +%d per km, +%d per lap, +%d at race end"), GAIN_KM, GAIN_TOUR, GAIN_COURSE);
				else
					snprintf(ligne2, sizeof(ligne2), "%s", L("Clic sur une pièce : elle seule est réparée (gratuit)",
					                                          "Click a part: only that part is repaired (free)"));
				texte(ligne2, xContenu(), yi, fs * 0.8f, 0, g_cfg.economie ? SECONDAIRE : POSITIF);
				yi += HAUTEUR_LIGNE;
				if (!g_cfg.economie)
					texte(L("Pièces payantes : active « Économie » dans l'onglet CASSE",
					        "Paid parts: turn on \"Economy\" in the DAMAGE tab"), xContenu(), yi, fs * 0.8f, 0, SECONDAIRE);
				else if (!reparationManuelleAutorisee())
					texte(L("Les pièces achetées sont posées au stand",
					        "Parts you buy are fitted in the pits"), xContenu(), yi, fs * 0.8f, 0, SECONDAIRE);
				else {
					char nom[48]; nomRaccourci(g_cfg.toucheReparation, nom, sizeof(nom));
					snprintf(ligne2, sizeof(ligne2), L("Centre / Entrée : acheter · < > : qualité · %.20s : tout", "Centre / Enter: buy · < >: quality · %.20s: all"), nom);
					texte(ligne2, xContenu(), yi, fs * 0.8f, 0, SECONDAIRE);
				}
				const int priorite = prioriteAtelier();
				if (priorite >= 0) {
					const char* nom = N(NOMS_PIECES, priorite);
					if (g_cfg.economie)
						snprintf(ligne2, sizeof(ligne2), L("Priorité : %s (%d cr)", "Priority: %s (%d cr)"), nom, prixPiece(priorite, qualitePour(BITS_PIECES[priorite])));
					else
						snprintf(ligne2, sizeof(ligne2), L("Priorité : %s", "Priority: %s"), nom);
					const float largeur = MENU_X + MENU_L - MENU_PAD - xContenu();
					const float taille = fs * std::min(0.8f, largeur / (strlen(ligne2) * LARGEUR_CAR));
					texte(ligne2, xContenu(), yi + HAUTEUR_LIGNE, taille, 0, ATTENTION, POLICE_GRASSE);
				}
				const int plan = planAtelier();
				if (plan) {
					int nombre = 0, budget = 0;
					for (int i = 0; i < NB_PIECES; ++i) {
						if (!(plan & BITS_PIECES[i])) continue;
						++nombre;
						budget += prixPiece(i, qualitePour(BITS_PIECES[i]));
					}
					if (g_cfg.economie)
						snprintf(ligne2, sizeof(ligne2), L("Entretien prévu : %d pièce(s), %d cr", "Planned service: %d part(s), %d cr"), nombre, budget);
					else
						snprintf(ligne2, sizeof(ligne2), L("Entretien prévu : %d pièce(s)", "Planned service: %d part(s)"), nombre);
					const float largeur = MENU_X + MENU_L - MENU_PAD - xContenu();
					const float taille = fs * std::min(0.8f, largeur / (strlen(ligne2) * LARGEUR_CAR));
					texte(ligne2, xContenu(), yi + 2.0f * HAUTEUR_LIGNE, taille, 0, budget > g_credits && g_cfg.economie ? ATTENTION : SECONDAIRE);
				}
			}
		}

		// Boutons
		const float yb = yBoutons();
		rectangle(xContenu(), yb-0.007f, MENU_X+MENU_L-MENU_PAD-xContenu(), 0.0015f, avecAlpha(SECONDAIRE,0.35f));
		const bool reparationEnAvant = g_onglet == ONGLET_DASH || g_onglet == ONGLET_ATELIER;
		for (int e = EL_REPARER; e <= EL_FERMER; ++e) {
			const bool survol = (g_selection == e) || (sourisOk && dans(mx, my, xBouton(e), yb, lBouton(e), MENU_BOUTON));
			const bool principal = (e == EL_REPARER) == reparationEnAvant;
			const unsigned long fond = principal ? avecAlpha(ACCENT, survol ? 0.65f : 0.42f)
			                                     : avecAlpha(PRIMAIRE, survol ? 0.25f : 0.10f);
			rectangle(xBouton(e), yb, lBouton(e), MENU_BOUTON, fond);
			if (principal) {
				rectangle(xBouton(e),yb,0.004f,MENU_BOUTON,ACCENT);
				bandeCourse(xBouton(e)+lBouton(e)-0.011f,yb,0.005f,MENU_BOUTON,0.006f,ACCENT);
			}
			const float yt = yb + (MENU_BOUTON - fs) / 2.0f;
			if (e == EL_REPARER) {
				const char* t = g_cfg.economie ? L("Tout réparer", "Repair all") : L("Réparer la moto", "Repair the bike");
				const float ic = 0.9f * fs;
				const float largeurTexte = static_cast<float>(strlen(t)) * LARGEUR_CAR;
				const float xi = xBouton(e) + std::max(LARGEUR_CAR, (lBouton(e) - ic * CARRE - LARGEUR_CAR - largeurTexte) / 2.0f);
				icone(SPR_CLE, xi, yb + (MENU_BOUTON - ic) / 2.0f, ic, PRIMAIRE);
				texte(t, xi + ic * CARRE + LARGEUR_CAR, yt, fs, 0, PRIMAIRE, POLICE_GRASSE);
			} else {
				texte(L("Fermer", "Close"), xBouton(e) + lBouton(e) / 2.0f, yt, fs, 1, PRIMAIRE, POLICE_GRASSE);
			}
		}

		// Aide
		const float yp = yb + MENU_BOUTON + 0.008f;
		char nomMenu[48]; nomRaccourci(g_cfg.toucheMenu, nomMenu, sizeof(nomMenu));
		char ligne[100];
		if (g_capture >= 0) {
			texte(L("Appuie sur la nouvelle touche (Ctrl/Maj/Alt possibles) - Échap : annuler",
			        "Press the new key (Ctrl/Shift/Alt allowed) - Esc: cancel"),
				(xContenu()+MENU_X+MENU_L-MENU_PAD)/2.0f, yp, fs * 0.75f, 1, ACCENT);
		} else if (const char* aide = aideElement(cibleFavori(g_selection))) {   // 3.1 : ligne d'aide du réglage choisi
			const float fa = std::min(fs * 0.74f, fs * largeurContenu() / (std::max<size_t>(1, strlen(aide)) * LARGEUR_CAR));
			texte(aide, (xContenu()+MENU_X+MENU_L-MENU_PAD)/2.0f, yp, fa, 1, SECONDAIRE);
		} else {
			snprintf(ligne, sizeof(ligne), L("Clic ou flèches : changer · F : favori · Tab : onglet · %.20s : fermer",
			                                  "Click or arrows: change · F: favourite · Tab: next tab · %.20s: close"), nomMenu);
			texte(ligne, (xContenu()+MENU_X+MENU_L-MENU_PAD)/2.0f, yp, fs * 0.7f, 1, MUET);
		}
	}

	// Élément du menu sous la souris (ligne, bouton ou -1), et côté gauche du contrôle
	int elementSous(float mx, float my, bool& gauche)
	{
		gauche = false;
		if (!dans(mx, my, MENU_X, MENU_Y, MENU_L, hauteurMenu())) return -1;
		for (int e = premiereLigne(g_onglet); e < finLignes(g_onglet); ++e) {
			if (!ligneVisible(e)) continue;   // 3.1
			const float y = yElement(e);
			if (estTuile(e)) {   // 3.1 : tiers gauche de la tuile = valeur précédente
				const float xt = xTuile(e), wt = lTuile();
				if (dans(mx, my, xt, y, wt, MENU_TUILE - 0.007f)) { gauche = mx < xt + 0.3f * wt; return e; }
				continue;
			}
			if (mx >= xContenu()-0.004f && mx <= MENU_X+MENU_L-MENU_PAD && my >= y && my < y + hauteurElement(e)) {
				const float xc = MENU_X + MENU_L - MENU_PAD - MENU_CONTROLE;
				gauche = (mx >= xc && mx < xc + MENU_CONTROLE * 0.3f);
				return e;
			}
		}
		const float yb = yBoutons();
		for (int e = EL_REPARER; e <= EL_FERMER; ++e)
			if (dans(mx, my, xBouton(e), yb, lBouton(e), MENU_BOUTON)) return e;
		return -1;
	}

	void gererEntrees()
	{
		const bool premierPlan = jeuAuPremierPlan();
		for (int vk = 1; vk < 256; ++vk) {
			g_precedent[vk] = g_actuel[vk];
			g_actuel[vk] = premierPlan && (GetAsyncKeyState(vk) & 0x8000) != 0;
		}
		if (!premierPlan) { g_glisse = false; g_glisseMenu = false; g_glisseModule = -1; return; }

		// Choix d'une nouvelle touche
		if (g_capture >= 0) {
			for (int vk = 8; vk < 256; ++vk) {
				if (estModificateur(vk) || vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON ||
				    vk == VK_XBUTTON1 || vk == VK_XBUTTON2 || !vientDetreAppuyee(vk)) continue;
				if (vk == VK_ESCAPE) { g_capture = -1; return; }
				Raccourci nouveau{vk, modsActuels()};
				Raccourci* touches[6] = {&g_cfg.toucheReparation, &g_cfg.toucheMenu, &g_cfg.toucheLunettes, &g_cfg.toucheFiche, &g_cfg.toucheSoin, &g_cfg.toucheCoach};
				static const char* const cles[6] = {"reparation", "menu", "lunettes", "fiche", "soin", "coach"};
				static const int elements[6] = {EL_TOUCHE_REPARATION, EL_TOUCHE_MENU, EL_TOUCHE_LUNETTES, EL_TOUCHE_FICHE, EL_TOUCHE_SOIN, EL_COACH_TOUCHE};
				int k = 0;
				for (int j = 0; j < 6; ++j) if (g_capture == elements[j]) k = j;
				if ((k == 3 || k == 4 || k == 5) && vk == VK_DELETE && nouveau.mod == 0) nouveau = {0, 0};   // 3.8 / RC7 / 3.2 : Suppr = pas de touche
				for (int j = 0; j < 6 && nouveau.vk; ++j)   // doublons vérifiés sur les 6 raccourcis
					if (j != k && touches[j]->vk == nouveau.vk && touches[j]->mod == nouveau.mod) {
						const char* autre = ""; char v[64]; unsigned long c = 0;
						texteElement(elements[j], autre, v, sizeof(v), c);
						char msg[96]; snprintf(msg, sizeof(msg), L("DÉJÀ PRISE : %s", "ALREADY USED: %s"), autre);
						afficherMessage(msg, ATTENTION, 2500);
						return;
					}
				*touches[k] = nouveau;
				char cle[32];
				snprintf(cle, sizeof(cle), "%s_touche", cles[k]); ecrireIniInt("touches", cle, nouveau.vk);
				snprintf(cle, sizeof(cle), "%s_modif", cles[k]);  ecrireIniInt("touches", cle, nouveau.mod);
				char nom[64]; nomRaccourci(nouveau, nom, sizeof(nom));
				journal("Nouvelle touche (%s) : %s", cles[k], nom);
				g_capture = -1;
				return;
			}
			return;
		}

		// 3.2 : couper / remettre la voix du coach
		if (g_cfg.toucheCoach.vk && raccourciDeclenche(g_cfg.toucheCoach)) {
			g_cfg.coachVoix = !g_cfg.coachVoix; ecrireIniInt("coach", "voix", g_cfg.coachVoix);
#ifdef _WIN32
			if (!g_cfg.coachVoix) voix::taire();
#endif
			afficherMessage(g_cfg.coachVoix ? L("VOIX DU COACH : OUI", "COACH VOICE: ON") : L("VOIX DU COACH : NON", "COACH VOICE: OFF"), SECONDAIRE, 2000);
			return;
		}
		// 3.8 : fiche de réglage SetupPilot (5 par défaut ; le 5 du pavé numérique marche aussi)
		if (g_cfg.toucheFiche.vk && (raccourciDeclenche(g_cfg.toucheFiche) ||
		    (g_cfg.toucheFiche.vk == '5' && g_cfg.toucheFiche.mod == 0 && modsActuels() == 0 && vientDetreAppuyee(VK_NUMPAD5)))) {
			Lab_BasculerFiche();
			return;
		}
		// 3.0 RC7 : médecin rapide (6 par défaut, le 6 du pavé numérique aussi) : soigne la pire blessure, comme le bouton du menu
		if (g_cfg.toucheSoin.vk && (raccourciDeclenche(g_cfg.toucheSoin) ||
		    (g_cfg.toucheSoin.vk == '6' && g_cfg.toucheSoin.mod == 0 && modsActuels() == 0 && vientDetreAppuyee(VK_NUMPAD6)))) {
			if (piloteActif()) soignerPilote();
			else afficherMessage(L("FATIGUE PILOTE DÉSACTIVÉE", "RIDER FATIGUE OFF"), ATTENTION, 2000);
			return;
		}
		if (g_question) {   // 3.1 : « Commencer la course ? »
			if (GetTickCount64() >= g_finQuestion) { repondreQuestion(false); return; }
			if (vientDetreAppuyee(VK_RETURN) || vientDetreAppuyee('O') || vientDetreAppuyee('Y')) { repondreQuestion(true); return; }
			if (vientDetreAppuyee(VK_BACK) || vientDetreAppuyee('N')) { repondreQuestion(false); return; }
			float mx = 0.0f, my = 0.0f;
			if (vientDetreAppuyee(VK_LBUTTON) && sourisNormalisee(mx, my)) {
				const float yb = yBoutonsQuestion();
				for (int k = 0; k < 2; ++k) {
					const float xb = xBoutonQuestion(k == 0);
					if (mx >= xb && mx <= xb + Q_BL && my >= yb && my <= yb + Q_BH) { repondreQuestion(k == 0); return; }
				}
			}
		}
		if (raccourciDeclenche(g_cfg.toucheMenu)) {
			g_menuOuvert = !g_menuOuvert;
			g_finPanneauBilan = 0;
			g_glisse = false;
			return;
		}
		if (g_cfg.actif && raccourciDeclenche(g_cfg.toucheReparation)) {
			if (g_cfg.economie) achatRapide();   // achète et pose tout ce qu'il faut (ou commande pour le stand)
			else if (reparationManuelleAutorisee()) reparerMaintenant("touche");
			else afficherMessage(g_cfg.modeCourse ? L("MODE COURSE : AU STAND", "RACE MODE: PITS ONLY")
			                                      : L("RÉPARATION AU STAND", "REPAIR IN THE PITS"), ATTENTION, 2500);
		}
		// 2.1 : tear-off (aussi en mode course, comme un vrai pilote)
		// ... ou avec le bouton de manette choisi (il est caché au jeu)
		static unsigned int boutonsAvant = 0;
		const unsigned int boutons = g_boutonsManette.load(), masque = MASQUES_MANETTE[g_cfg.boutonLunettes];
		const bool boutonTearOff = masque && (boutons & masque) && !(boutonsAvant & masque);
		boutonsAvant = boutons;
		if ((raccourciDeclenche(g_cfg.toucheLunettes) || boutonTearOff) && g_chocs.nbTaches() > 0) {
			g_chocs.tearOff();
			afficherMessage("TEAR-OFF", SECONDAIRE, 1200);
		}
		if (g_cfg.actif && g_cfg.touchesTest && !g_cfg.modeCourse && modsActuels() == MODIF_CTRL) {
			// 2.1 : Ctrl+F4 simule une grosse chute (radiateur, guidon, lunettes)
			if (vientDetreAppuyee(VK_F4)) { surChute(25.0f); journal("Test : chute à 90 km/h"); }
			// Bêta 3.1 : Ctrl+F3 salit le filtre à air et use les joints de fourche (+40 %)
			if (vientDetreAppuyee(VK_F3)) {
				g_filtre.restaurer(std::min(100.0f, g_filtre.encrassement() + 40.0f));
				g_joints.restaurer(std::min(100.0f, g_joints.usure() + 40.0f));
				// Bêta 3.2 : jante avant voilée, pot cabossé, liquide à 40 %
				g_roues.restaurer(0, std::min(100.0f, g_roues.voile(0) + 40.0f), g_roues.rayons(0), g_roues.roulement(0));
				g_pot.restaurer(std::min(100.0f, g_pot.cabosse() + 50.0f));
				g_refroid.restaurer(std::min(g_refroid.niveau(), 40.0f));
				journal("Test : filtre %.0f %%, joints %.0f %%, jante av %.0f %%, pot %.0f %%, liquide %.0f %%", g_filtre.encrassement(), g_joints.usure(),
				        g_roues.voile(0), g_pot.cabosse(), g_refroid.niveau());
			}
			if (vientDetreAppuyee(VK_F9))  { g_modele.casserMoteur(); journal("Test : moteur cassé"); }
			if (vientDetreAppuyee(VK_F10)) { g_modele.creverPneu(0); afficherMessage(L("PNEU AV CREVÉ (TEST)", "FRONT FLAT (TEST)"), ATTENTION, 3000); }
			if (vientDetreAppuyee(VK_F11)) { g_modele.creverPneu(1); afficherMessage(L("PNEU AR CREVÉ (TEST)", "REAR FLAT (TEST)"), ATTENTION, 3000); }
			// 1.5 : Ctrl+F6 use les deux pneus de 40 %, Ctrl+F7 la chaîne de 40 %
			if (vientDetreAppuyee(VK_F6)) {
				for (ModelePneu& p : g_pneus) p.user(std::min(100.0f, p.usure() + 40.0f));
				appliquerUsurePneus();
				afficherMessage(L("PNEUS USÉS (TEST)", "TYRES WORN (TEST)"), ATTENTION, 2500);
			}
			if (vientDetreAppuyee(VK_F7) && g_cfg.niveauChaine != CHAINE_DESACTIVEE) {
				g_chaine.user(std::min(100.0f, g_chaine.usure() + 40.0f));
				afficherMessage(g_chaine.cassee() ? L("CHAÎNE CASSÉE !", "CHAIN SNAPPED!") : L("CHAÎNE USÉE (TEST)", "CHAIN WORN (TEST)"), ATTENTION, 2500);
			}
		}

		if (g_menuOuvert) {
			if (vientDetreAppuyee(VK_ESCAPE)) { g_menuOuvert = false; return; }
			if (vientDetreAppuyee(VK_TAB)) changerOnglet(g_onglet + ((modsActuels() & MODIF_MAJ) ? -1 : 1));
			if (vientDetreAppuyee(VK_NEXT)) changerOnglet(g_dernierOnglet[(familleDe(g_onglet) + 1) % NB_FAMILLES]);   // 3.1 : famille suivante
			if (vientDetreAppuyee(VK_PRIOR)) changerOnglet(g_dernierOnglet[(familleDe(g_onglet) + NB_FAMILLES - 1) % NB_FAMILLES]);
			if (vientDetreAppuyee('F') && g_selection >= 0 && g_selection < NB_LIGNES) basculerFavori(g_selection);   // 3.1 : favori
			if (vientDetreAppuyee(VK_UP))   g_selection = elementVoisin(g_selection, -1);
			if (vientDetreAppuyee(VK_DOWN)) g_selection = elementVoisin(g_selection, +1);
			if (vientDetreAppuyee(VK_RETURN)) modifierElement(g_selection, estPiece(g_selection) ? ACHETER : +1);   // 3.1 : Entrée achète
			else if (vientDetreAppuyee(VK_RIGHT)) modifierElement(g_selection, +1);
			else if (vientDetreAppuyee(VK_LEFT)) modifierElement(g_selection, -1);
		}

		// Souris : comme les widgets de MXBMRP3, on glisse le widget où on veut,
		// menu ouvert ou non. Menu ouvert, son bandeau de titre le déplace aussi.
		float mx, my;
		if (!sourisNormalisee(mx, my)) return;
		static float ancienX = -1.0f, ancienY = -1.0f;
		const bool bouge = (mx != ancienX || my != ancienY);
		if (bouge && ancienX >= 0.0f) g_dernierMouvement = GetTickCount64();
		const float dxSouris = mx - ancienX, dySouris = my - ancienY;
		ancienX = mx; ancienY = my;

		if (g_glisse || g_glisseMenu || g_glisseModule >= 0) {
			if (g_actuel[VK_LBUTTON]) {
				if (g_glisse) {
					posHudX() = std::clamp(mx - g_glisseDx, 0.0f, 0.99f);
					posHudY() = std::clamp(my - g_glisseDy, 0.0f, 0.99f);
				} else if (g_glisseModule == 1) {
					const auto g = geomModule(true);
					g_cfg.rideX = std::clamp(mx - g_glisseModuleDx, 0.0f, 1.0f-g.w);
					g_cfg.rideY = std::clamp(my - g_glisseModuleDy, 0.0f, 1.0f-g.h);
				} else if (g_glisseModule == 2) {
					const auto g = geomModule(false);
					g_cfg.alertX = std::clamp(mx - g_glisseModuleDx, 0.0f, 1.0f-g.w);
					g_cfg.alertY = std::clamp(my - g_glisseModuleDy, 0.0f, 1.0f-g.h);
				} else {
					MENU_X = std::clamp(MENU_X + dxSouris, 0.0f, 1.0f - MENU_L);
					MENU_Y = std::clamp(MENU_Y + dySouris, 0.0f, std::max(0.0f, 1.0f - hauteurMenu() + MENU_Y));
				}
			} else if (g_glisse) {
				g_glisse = false;
				const GeomWidget g = geomWidget();
				posHudX() = g.x; posHudY() = g.y;
				sauverDispositionHud();
			} else if (g_glisseModule >= 0) {
				g_glisseModule = -1;
				sauverDispositionHud();
			} else {
				g_glisseMenu = false;
				ecrireIniFloat("menu", "x", MENU_X);
				ecrireIniFloat("menu", "y", MENU_Y);
			}
			return;
		}

		bool gauche = false;
		const int e = g_menuOuvert ? elementSous(mx, my, gauche) : -1;
		if (e >= 0 && bouge) g_selection = e;
		if (vientDetreAppuyee(VK_LBUTTON)) {
			if (g_menuOuvert) {
				if (dans(mx, my, xFermer(), yFermer(), HAUTEUR_LIGNE * CARRE, HAUTEUR_LIGNE)) { g_menuOuvert = false; return; }
				for (int f = 0; f < NB_FAMILLES; ++f)   // 3.1 : familles puis sous-onglets
					if (dans(mx, my, xFamille(f), yFamilles(), lFamille(), MENU_FAMILLE)) { changerOnglet(g_dernierOnglet[f]); return; }
				for (int o = FAMILLES[familleDe(g_onglet)].premier; o < finFamille(familleDe(g_onglet)); ++o)
					if (dans(mx, my, xSousOnglet(o), ySousOnglets(), lSousOnglet(o), MENU_SOUS_ONGLET)) { changerOnglet(o); return; }
				if (e == EL_PROFIL) {
					g_selection = e;
					appliquerProfil(static_cast<int>((mx - xContenu()) / ((largeurContenu() + 0.007f) / NB_PROFILS)));
					return;
				}
				if (e >= 0) {
					g_selection = e;
					if (estPiece(e)) {   // 3.1 : bords du contrôle = qualité, centre = acheter
						const float xc = MENU_X + MENU_L - MENU_PAD - MENU_CONTROLE;
						modifierElement(e, mx < xc + 0.2f * MENU_CONTROLE ? -1 : mx > xc + 0.8f * MENU_CONTROLE ? +1 : ACHETER);
					} else modifierElement(e, gauche ? -1 : +1);
					return;
				}
				if (dans(mx, my, MENU_X, MENU_Y, MENU_L, MENU_TITRE)) { g_glisseMenu = true; return; }
				if (dans(mx, my, MENU_X, MENU_Y, MENU_L, hauteurMenu())) return;   // clic dans la fenêtre
			}
			if (g_cfg.afficherWidget || g_menuOuvert) {
				// Les bandeaux de titre servent de poignées de déplacement indépendantes.
				const auto ride = geomModule(true), alert = geomModule(false);
				if (!g_cfg.hudUnique && g_cfg.rideVisible && dans(mx, my, ride.x, ride.y, ride.w, 0.026f*ride.k)) {
					g_glisseModule = 1; g_glisseModuleDx = mx - ride.x; g_glisseModuleDy = my - ride.y; return;
				}
				if (!g_cfg.hudUnique && g_cfg.alertVisible && dans(mx, my, alert.x, alert.y, alert.w, 0.026f*alert.k)) {
					g_glisseModule = 2; g_glisseModuleDx = mx - alert.x; g_glisseModuleDy = my - alert.y; return;
				}
				const GeomWidget g = geomWidget();
				if (g_cfg.engineVisible && dans(mx, my, g.x, g.y, g.l, g.h)) { g_glisse = true; g_glisseDx = mx - g.x; g_glisseDy = my - g.y; }
			}
		}
		if (g_menuOuvert && vientDetreAppuyee(VK_RBUTTON) && e >= 0 && e < NB_LIGNES) modifierElement(e, -1);
	}

	// Grand panneau « MOTEUR CASSÉ » au centre
	void dessinerAlerteCentre()
	{
		const float fs = TAILLE_POLICE;
		const float l = 0.36f, h = 2.0f * HAUTEUR_LIGNE + 2.2f * HAUTEUR_LIGNE;
		const float x = 0.5f - l / 2.0f, y = 0.26f;
		rectangle(x, y, l, h, avecAlpha(FOND_UI, 0.92f));
		rectangle(x, y, l, 0.003f, NEGATIF);
		texte(L("MOTEUR CASSÉ", "ENGINE BLOWN"), 0.5f, y + 0.014f, 2.0f * fs, 1, NEGATIF, POLICE_TITRE);
		char nom[48], buf[100];
		nomRaccourci(g_cfg.toucheReparation, nom, sizeof(nom));
		char nomMenu[48];
		nomRaccourci(g_cfg.toucheMenu, nomMenu, sizeof(nomMenu));
		if (g_cfg.economie && toucheRapide())
			snprintf(buf, sizeof(buf), L("Appuie sur %s : moteur reconstruit (%d cr)", "Press %s: engine rebuild (%d cr)"), nom, PRIX_PIECES[PIECE_MOTEUR]);
		else if (g_cfg.economie) snprintf(buf, sizeof(buf), L("Atelier (%s) puis stand", "Workshop (%s), then pits"), nomMenu);
		else if (!toucheRapide()) snprintf(buf, sizeof(buf), "%s", L("Rentre au stand pour réparer", "Go back to the pits to repair"));
		else if (standRepare()) snprintf(buf, sizeof(buf), L("Rentre au stand ou appuie sur %s", "Go to the pits or press %s"), nom);
		else snprintf(buf, sizeof(buf), L("Appuie sur %s pour réparer", "Press %s to repair"), nom);
		texte(buf, 0.5f, y + 0.014f + 2.4f * fs, fs, 1, SECONDAIRE);
	}

	// Bilan affiché 20 s à la fin d'une course
	void dessinerPanneauBilan()
	{
		const int n = remplirBilan(false);
		const float fs = TAILLE_POLICE, hl = 0.92f * MENU_LIGNE;
		const float l = 0.34f, haut = 2.0f * HAUTEUR_LIGNE + MENU_SECTION + (n - 1) * hl + 0.012f;
		const float x = 0.5f - l / 2.0f, y = 0.14f;
		rectangle(x, y, l, haut, avecAlpha(FOND_UI, 0.92f));
		rectangle(x, y, l, 0.003f, ACCENT);
		texte(L("Bilan de la manche", "Race summary"), 0.5f, y + (2.0f * HAUTEUR_LIGNE - 1.5f * fs) / 2.0f, 1.5f * fs, 1, PRIMAIRE, POLICE_TITRE);
		dessinerLignesBilan(n, x + MENU_PAD, x + l - MENU_PAD, y + 2.0f * HAUTEUR_LIGNE, hl, fs);
	}

	// 3.1 : contrat rempli -> prime (avec l'économie), message, sauvegarde
	void primeSponsor(int prime)
	{
		if (prime <= 0) { sauverPortefeuille(); return; }
		if (g_cfg.economie) gagnerCredits(prime);
		char msg[96];
		snprintf(msg, sizeof(msg), L("CONTRAT RÉUSSI : +%d CR", "CONTRACT DONE: +%d CR"), g_cfg.economie ? prime : 0);
		afficherMessage(msg, POSITIF, 6000);
		journal("Sponsor : contrat réussi, prime %d cr", g_cfg.economie ? prime : 0);
		sauverPortefeuille();
	}
	// --- 3.1 : course contre des pilotes virtuels ----------------------------------------
	float g_meilleurTour = 0.0f;          // meilleur tour du joueur sur cette piste (s), 0 = aucun
	int g_toursDepuisDepart = 0;          // tours bouclés depuis la sortie du stand (le 1er est le tour de sortie)
	ULONGLONG g_finClassementCourse = 0;
	course::Ligne g_classementCourse[course::MAX_PILOTES + 1];
	int g_nbClassementCourse = 0, g_primeCourse = 0, g_placeCourse = 0;

	void chargerMeilleurTour()
	{
		char chemin[MAX_PATH], cle[128];
		cheminIni(chemin, sizeof(chemin)); clePiste(cle, sizeof(cle));
		g_meilleurTour = static_cast<float>(GetPrivateProfileIntA("meilleurs_tours", cle, 0, chemin)) / 1000.0f;
		g_course.arreter(); g_finClassementCourse = 0;
	}
	void noterTour(int ms, bool valide)
	{
		if (!valide || ms < 5000) return;
		const float t = ms / 1000.0f;
		if (g_meilleurTour > 0.0f && t >= g_meilleurTour) return;
		g_meilleurTour = t;
		char cle[128]; clePiste(cle, sizeof(cle));
		ecrireIniInt("meilleurs_tours", cle, ms);
	}
	// Bandeau d'approche : à 300 m, seulement s'il y a quelque chose à réparer
	void dessinerZone()
	{
		if (!g_zone.posee || g_posPiste < 0.0f || !standRepare() || g_zoneArret) return;
		if (!(g_commandes != 0 || aReparer())) return;
		const float d = g_zone.devant(g_posPiste, g_event.m_fTrackLength);
		if (d > zone::ANNONCE || g_zone.dedans(g_posX, g_posZ)) return;
		const float fs = TAILLE_POLICE, l = 0.22f, h = 0.052f;
		const float x = 0.5f - l / 2.0f, y = g_course.etat() == course::Course::EN_COURSE ? 0.150f : 0.012f;
		rectangle(x, y, l, h, avecAlpha(FOND_UI, 0.85f));
		rectangle(x, y, 0.004f, h, ATTENTION);
		icone(SPR_CLE, x + 0.010f, y + 0.008f, 0.024f, ATTENTION);
		texte(L("Zone de réparation", "Repair zone"), x + 0.016f + 0.024f * CARRE, y + 0.010f, fs, 0, PRIMAIRE, POLICE_GRASSE);
		char b[24]; snprintf(b, sizeof(b), "%.0f m", d);
		texte(b, x + l - 0.010f, y + 0.010f, fs * 1.1f, 2, PRIMAIRE, POLICE_GRASSE);
		const float lb = l - 0.020f;
		rectangle(x + 0.010f, y + h - 0.014f, lb, 0.006f, avecAlpha(MUET, 0.5f));
		rectangle(x + 0.010f, y + h - 0.014f, lb * std::clamp(1.0f - d / zone::ANNONCE, 0.0f, 1.0f), 0.006f, ATTENTION);
	}

	// À la sortie du stand : nouvelle grille si la course est activée (hors ligne seulement)
	void tempsCourse(float s, char* buf, size_t n);
	bool g_titreFinChamp = false;
	// 3.1 : écran titre au centre (week-end de course : qualifications, grille, arrivée)
	char g_titre[48] = "", g_sousTitre[112] = "", g_ligneTitre[160] = "";   // 3.2 : 3e ligne (absents, blessés)
	unsigned long g_couleurTitre = 0;
	ULONGLONG g_finTitre = 0;
	void afficherTitre(const char* titre, const char* sous, unsigned long couleur, DWORD ms)
	{
		snprintf(g_titre, sizeof(g_titre), "%s", titre);
		snprintf(g_sousTitre, sizeof(g_sousTitre), "%s", sous ? sous : "");
		g_couleurTitre = couleur; g_finTitre = GetTickCount64() + ms;
		g_ligneTitre[0] = '\0';
	}
	void ligneTitre(const char* t) { snprintf(g_ligneTitre, sizeof(g_ligneTitre), "%s", t ? t : ""); }   // 3.2 : après afficherTitre
	// 3.2 : au début d'une manche du championnat, les pilotes blessés (remplacés, sans points)
	void annoncerAbsents()
	{
		char ab[140];
		if (!texteAbsents(ab, sizeof(ab))) return;
		char t[160]; snprintf(t, sizeof(t), L("Absents : %s", "Out: %s"), ab);
		ligneTitre(t);
		journal("Championnat virtuel : absents : %s", ab);
	}
	// 3.2 : un pilote virtuel abandonne pendant la course (grosse chute)
	bool g_abandonAnnonce[course::MAX_PILOTES] = {};
	void suivreAbandons()
	{
		const course::Course::Etat e = g_course.etat();
		if (e != course::Course::EN_COURSE) { if (e != course::Course::TERMINEE) for (bool& b : g_abandonAnnonce) b = false; return; }
		for (int i = 0; i < g_course.nbPilotes(); ++i) {
			if (g_abandonAnnonce[i] || !g_course.aAbandonne(i)) continue;
			g_abandonAnnonce[i] = true;
			char m[80]; snprintf(m, sizeof(m), L("%s A CHUTÉ : ABANDON", "%s CRASHED: OUT OF THE RACE"), g_course.pilote(i).nom);
			afficherMessage(m, ATTENTION, 4000);
			journal("Course virtuelle : %s abandonne (chute)", g_course.pilote(i).nom);
		}
	}
	// « MANCHE 2 / 8 · Calatayud » ou « COURSE · piste »
	void enteteManche(char* b, size_t n)
	{
		char cle[64]; clePiste(cle, sizeof(cle));
		if (g_champ.enCours() && g_courseCompte) snprintf(b, n, L("MANCHE %d / %d  ·  %.40s", "ROUND %d / %d  ·  %.40s"), g_champ.courue + 1, g_champ.manches, cle);
		else snprintf(b, n, L("COURSE  ·  %.40s", "RACE  ·  %.40s"), cle);
	}
	void annoncerEtapeTitre();
	void annoncerEtape()
	{
		annoncerEtapeTitre();
		if (g_champ.enCours() && g_courseCompte && (g_course.etat() == course::Course::QUALIF || g_course.etat() == course::Course::REFERENCE || g_course.etat() == course::Course::GRILLE)) annoncerAbsents();   // 3.2
	}
	void annoncerEtapeTitre()
	{
		char sous[112], ent[80]; enteteManche(ent, sizeof(ent));
		const course::Course::Etat e = g_course.etat();
		if (e == course::Course::QUALIF || (e == course::Course::REFERENCE && g_cfg.courseQualif)) {
			snprintf(sous, sizeof(sous), L("%s  ·  1 tour chrono après le tour de sortie", "%s  ·  1 timed lap after the out-lap"), ent);
			afficherTitre(L("QUALIFICATIONS", "QUALIFYING"), sous, ACCENT, 6000);
		} else if (e == course::Course::REFERENCE) {
			snprintf(sous, sizeof(sous), L("%s  ·  fais un tour chrono", "%s  ·  do one timed lap"), ent);
			afficherTitre(L("TOUR CHRONO", "TIMED LAP"), sous, ACCENT, 6000);
		} else if (e == course::Course::GRILLE) {
			snprintf(sous, sizeof(sous), L("%s  ·  P%d  ·  arrête-toi pour le départ", "%s  ·  P%d  ·  stop for the start"), ent, g_course.grilleJoueur());
			afficherTitre(L("GRILLE DE DÉPART", "STARTING GRID"), sous, ACCENT, 6000);
		}
	}
	// 3.1 : force = le joueur a répondu Oui à « Commencer la course ? »
	void preparerCourseVirtuelle(bool force = false)
	{
		g_toursDepuisDepart = 0;
		if ((!g_cfg.courseVirtuelle && !force) || !g_cfg.actif || !courseAutorisee()) { g_course.arreter(); return; }
		if (g_course.etat() == course::Course::EN_COURSE) return;
		if (g_course.etat() == course::Course::QUALIF || g_course.etat() == course::Course::GRILLE) { annoncerEtape(); return; }   // 3.1 : on reprend où on en était
		g_courseCompte = true;
		char cleP[128]; clePiste(cleP, sizeof(cleP));
		if (CALENDRIER && g_champ.enCours() && !g_cal.accepte(g_champ.courue, cleP)) g_courseCompte = false;   // 3.1 : pas la piste de la manche
		if (g_champ.enCours() && g_courseCompte)   // 3.1 : mêmes rivaux à chaque manche
			g_course.preparer(g_champ.nb, g_champ.niveau, g_cfg.courseTours, g_meilleurTour, static_cast<uint32_t>(GetTickCount64()), g_champ.graine, g_cfg.courseQualif, g_cfg.courseDepart != 0, g_champ.blessure, g_champ.forme);
		else g_course.preparer(g_cfg.coursePilotes, g_cfg.courseNiveau, g_cfg.courseTours, g_meilleurTour, static_cast<uint32_t>(GetTickCount64()), 0, g_cfg.courseQualif, g_cfg.courseDepart != 0);
		char msg[128];
		if (g_course.etat() == course::Course::REFERENCE)
			snprintf(msg, sizeof(msg), "%s", L("COURSE : FAIS UN TOUR CHRONO, LE DÉPART SERA LANCÉ À LA LIGNE", "RACE: DO ONE TIMED LAP, THE RACE STARTS AT THE LINE"));
		else snprintf(msg, sizeof(msg), L("COURSE : %d PILOTES, %d TOURS - DÉPART LANCÉ À LA LIGNE", "RACE: %d RIDERS, %d LAPS - ROLLING START AT THE LINE"), g_course.nbPilotes() + 1, g_course.nbTours());
		if (!g_courseCompte) {
			snprintf(msg, sizeof(msg), L("HORS CHAMPIONNAT : LA MANCHE %d SE COURT À %.40s", "NOT COUNTED: ROUND %d IS AT %.40s"), g_champ.courue + 1, g_cal.pour(g_champ.courue));
			afficherMessage(msg, ATTENTION, 8000);
		} else if (g_course.etat() == course::Course::ATTENTE) afficherMessage(msg, ACCENT, 6000);
		else annoncerEtape();   // 3.1 : qualifs, tour chrono ou grille
		journal("Course virtuelle préparée : %d pilotes, niveau %d, %d tours, référence %.2f s", g_course.nbPilotes(), g_cfg.courseNiveau, g_course.nbTours(), g_course.reference());
	}
	// 3.1 : en arrivant sur la piste (chaque sortie du stand), le mod demande s'il faut commencer la course
	// contre les pilotes virtuels (manche du championnat si un championnat est en cours). Oui : qualifs,
	// départ, course. Non : roulage libre, la question revient à la prochaine sortie du stand.
	bool courseProposee()
	{
		return g_cfg.actif && !enLigne() && (g_cfg.courseVirtuelle || g_champ.enCours());
	}
	void poserQuestionCourse()
	{
		g_toursDepuisDepart = 0;
		const course::Course::Etat e = g_course.etat();
		if (e == course::Course::QUALIF || e == course::Course::GRILLE) { preparerCourseVirtuelle(true); return; }   // déjà commencée
		g_course.arreter();
		if (!courseProposee()) { g_question = false; return; }
		g_question = true; g_finQuestion = GetTickCount64() + 30000;
		journal("Question : commencer la course ?");
	}
	void repondreQuestion(bool oui)
	{
		if (!g_question) return;
		g_question = false;
		if (oui) { journal("Question : oui"); preparerCourseVirtuelle(true); }
		else {
			journal("Question : non (roulage libre)");
			afficherMessage(L("ROULAGE LIBRE : LA COURSE SERA PROPOSÉE À TA PROCHAINE SORTIE DU STAND", "FREE RIDING: THE RACE WILL BE OFFERED AT YOUR NEXT PIT EXIT"), SECONDAIRE, 5000);
		}
	}
	void dessinerQuestion(float mx, float my, bool souris)
	{
		const float fs = TAILLE_POLICE;
		rectangle(Q_X, Q_Y, Q_L, Q_H, avecAlpha(FOND_UI, 0.94f));
		rectangle(Q_X, Q_Y, Q_L, 0.004f, ACCENT);
		char ent[80];
		if (g_champ.enCours()) enteteManche(ent, sizeof(ent));
		else snprintf(ent, sizeof(ent), "%s", L("COURSE CONTRE LES PILOTES VIRTUELS", "RACE AGAINST THE VIRTUAL RIDERS"));
		texte(ent, 0.5f, Q_Y + 0.014f, 0.9f * fs, 1, SECONDAIRE, POLICE_GRASSE);
		texte(L("Commencer la course ?", "Start the race?"), 0.5f, Q_Y + 0.014f + 1.3f * fs, 2.0f * fs, 1, PRIMAIRE, POLICE_TITRE);
		char d[112];
		const int pilotes = (g_champ.enCours() ? g_champ.nb : g_cfg.coursePilotes) + 1;
		snprintf(d, sizeof(d), L("%s  ·  départ %s  ·  %d tours  ·  %d pilotes", "%s  ·  %s start  ·  %d laps  ·  %d riders"),
		         g_cfg.courseQualif ? L("Qualifs", "Qualifying") : L("Sans qualifs", "No qualifying"),
		         g_cfg.courseDepart ? L("arrêté", "standing") : L("lancé", "rolling"), g_cfg.courseTours, pilotes);
		texte(d, 0.5f, Q_Y + 0.014f + 3.6f * fs, 0.85f * fs, 1, SECONDAIRE);
		const float yb = yBoutonsQuestion();
		for (int k = 0; k < 2; ++k) {
			const bool oui = k == 0;
			const float xb = xBoutonQuestion(oui);
			const bool survol = souris && mx >= xb && mx <= xb + Q_BL && my >= yb && my <= yb + Q_BH;
			rectangle(xb, yb, Q_BL, Q_BH, oui ? avecAlpha(ACCENT, survol ? 0.95f : 0.75f) : avecAlpha(PRIMAIRE, survol ? 0.25f : 0.12f));
			texte(oui ? L("OUI  (Entrée)", "YES  (Enter)") : L("NON  (Retour)", "NO  (Backspace)"), xb + Q_BL / 2.0f, yb + (Q_BH - fs) / 2.0f, fs, 1, PRIMAIRE, POLICE_GRASSE);
		}
	}
	void finCourseVirtuelle()
	{
		char entArrivee[80]; enteteManche(entArrivee, sizeof(entArrivee));   // 3.1 : avant de compter la manche
		g_nbClassementCourse = g_course.classement(g_classementCourse, course::MAX_PILOTES + 1);
		g_placeCourse = g_course.place();
		for (int i = 0; i < g_nbClassementCourse; ++i) if (g_classementCourse[i].joueur) g_placeCourse = g_classementCourse[i].place;
		g_primeCourse = g_cfg.economie && courseAutorisee() ? g_course.prime(g_placeCourse) : 0;
		if (g_primeCourse > 0) { gagnerCredits(g_primeCourse); sauverPortefeuille(); }
		g_finClassementCourse = GetTickCount64() + 25000;
		primeSponsor(g_sponsor.finCourse(g_placeCourse));   // 3.1
		char msg[96];
		snprintf(msg, sizeof(msg), L("ARRIVÉE : %de SUR %d", "FINISH: P%d OF %d"), g_placeCourse, g_course.nbPilotes() + 1);
		if (g_champ.enCours() && courseAutorisee() && g_courseCompte) {   // 3.1 : la course compte comme une manche
			const int pts = g_champ.compter(g_classementCourse, g_nbClassementCourse);
			if (g_equipe.c.actif() && g_cfg.economie) {   // 3.1 : salaire de l'équipe à chaque manche
				gagnerCredits(g_equipe.c.salaire());
				journal("Équipe %s : salaire %d cr", g_equipe.c.e()->nom, g_equipe.c.salaire());
			}
			char suite[64]; snprintf(suite, sizeof(suite), L(" - +%d PTS (%de AU GÉNÉRAL)", " - +%d PTS (P%d OVERALL)"), pts, g_champ.rangJoueur());
			strncat(msg, suite, sizeof(msg) - strlen(msg) - 1);
			journal("Championnat virtuel : manche %d / %d, +%d pts, %de au général", g_champ.courue, g_champ.manches, pts, g_champ.rangJoueur());
			{ int ec = 0; const int rv = rivalChampionnat(&ec); if (rv >= 0) journal("Championnat virtuel : rival %s (%+d pts)", g_champ.nom(rv), ec); }
			if (g_champ.fini()) {
				const int rang = g_champ.rangJoueur(), prime = g_cfg.economie ? g_champ.primeFin() : 0;
				if (prime > 0) gagnerCredits(prime);
				if (rang == 1) snprintf(msg, sizeof(msg), L("CHAMPION ! +%d CR", "CHAMPION! +%d CR"), prime);
				else snprintf(msg, sizeof(msg), L("CHAMPIONNAT FINI : %de - +%d CR", "CHAMPIONSHIP OVER: P%d - +%d CR"), rang, prime);
				journal("Championnat virtuel fini : %de, prime %d cr", rang, prime);
				{   // 3.1 : palmarès, puis bilan de l'équipe (réputation)
					palmares::Saison ps; ps.niveau = g_champ.niveau; ps.manches = g_champ.manches; ps.pilotes = g_champ.nb + 1;
					ps.rang = rang; ps.points = g_champ.points[g_champ.nb]; ps.victoires = g_champ.victoires; ps.podiums = g_champ.podiums;
					ps.holeshots = g_holeshotsChamp; ps.equipe = g_equipe.c.equipe;
					g_palm.ajouter(ps);
					const bool avecEquipe = g_equipe.c.actif();
					const char* nomEq = avecEquipe ? g_equipe.c.e()->nom : "";
					bool ok = false;
					const int avant = g_equipe.etoiles;
					const int primeEq = g_equipe.finChampionnat(rang, g_champ.niveau, &ok);
					if (primeEq > 0 && g_cfg.economie) gagnerCredits(primeEq);
					char sous[112];
					if (avecEquipe && ok) snprintf(sous, sizeof(sous), L("%s : objectif atteint, +%d cr  ·  réputation %d / 5", "%s: goal reached, +%d cr  ·  reputation %d / 5"), nomEq, g_cfg.economie ? primeEq : 0, g_equipe.etoiles);
					else if (avecEquipe) snprintf(sous, sizeof(sous), L("%s : objectif raté  ·  réputation %d / 5", "%s: goal missed  ·  reputation %d / 5"), nomEq, g_equipe.etoiles);
					else snprintf(sous, sizeof(sous), L("Réputation %d / 5 : de nouvelles équipes peuvent te recruter", "Reputation %d / 5: new teams may hire you"), g_equipe.etoiles);
					char t[48];
					if (rang == 1) snprintf(t, sizeof(t), "%s", L("CHAMPION !", "CHAMPION!"));
					else snprintf(t, sizeof(t), L("CHAMPIONNAT : %de", "CHAMPIONSHIP: P%d"), rang);
					afficherTitre(t, sous, rang <= 3 ? POSITIF : ACCENT, 9000);
					g_titreFinChamp = true;
					journal("Équipe : %s, objectif %s, prime %d cr, réputation %d -> %d", avecEquipe ? nomEq : "privé", ok ? "atteint" : "raté", primeEq, avant, g_equipe.etoiles);
				}
				g_budgetVerse = false;   // 3.1 : le prochain championnat aura son budget
			}
			sauverPortefeuille();
		}
		afficherMessage(msg, g_placeCourse <= 3 ? POSITIF : ACCENT, 6000);
		if (g_titreFinChamp) g_titreFinChamp = false;   // 3.1 : l'écran de fin de championnat reste
		else {   // 3.1 : écran d'arrivée
			char t[48]; const char* ent = entArrivee;
			if (g_placeCourse == 1) snprintf(t, sizeof(t), "%s", L("VICTOIRE !", "WIN!"));
			else if (g_placeCourse <= 3) snprintf(t, sizeof(t), L("PODIUM : %de", "PODIUM: P%d"), g_placeCourse);
			else snprintf(t, sizeof(t), L("ARRIVÉE : %de", "FINISH: P%d"), g_placeCourse);
			afficherTitre(t, ent, g_placeCourse <= 3 ? POSITIF : ACCENT, 5000);
		}
		{   // 3.2 : abandons et blessures à l'arrivée
			char bl[150] = ""; int nb = 0;
			for (int i = 0; i < g_nbClassementCourse; ++i) {
				const course::Ligne& c = g_classementCourse[i];
				if (!c.abandon || c.blessure <= 0 || c.remplacant) continue;
				char b[64]; snprintf(b, sizeof(b), c.blessure > 1 ? L("%s%s blessé : absent %d manches", "%s%s injured: out %d rounds") : L("%s%s blessé : absent %d manche", "%s%s injured: out %d round"), nb ? "  ·  " : "", c.nom, c.blessure);
				strncat(bl, b, sizeof(bl) - strlen(bl) - 1); ++nb;
				journal("Course virtuelle : %s blessé, %d manche(s)", c.nom, c.blessure);
			}
			const int ab = g_course.nbAbandons();
			if (ab > 0 || nb > 0) {
				char t[160];
				if (nb && g_champ.actif()) snprintf(t, sizeof(t), "%s", bl);
				else snprintf(t, sizeof(t), ab > 1 ? L("%d abandons", "%d DNFs") : L("%d abandon", "%d DNF"), ab);
				ligneTitre(t);
				journal("Course virtuelle : %d abandon(s)", ab);
			}
		}
		journal("Course virtuelle : %de sur %d en %.1f s, prime %d cr", g_placeCourse, g_course.nbPilotes() + 1, g_course.horloge(), g_primeCourse);
	}
	// Ligne passée (RunLap)
	void tourCourseVirtuelle(int ms, bool valide)
	{
		++g_toursDepuisDepart;
		const course::Course::Etat avant = g_course.etat();
		if (avant == course::Course::ARRET || avant == course::Course::TERMINEE) return;
		// Tour de référence ou de qualif : pas le tour de sortie du stand, et un tour valide
		if ((avant == course::Course::REFERENCE || avant == course::Course::QUALIF) && (g_toursDepuisDepart < 2 || !valide)) {
			if (avant == course::Course::QUALIF && g_toursDepuisDepart >= 2) afficherMessage(L("TOUR NON VALABLE : QUALIF AU TOUR SUIVANT", "LAP NOT VALID: QUALIFYING ON THE NEXT LAP"), ATTENTION, 3000);
			return;
		}
		// 3.2 : la grille est souvent à côté du tracé : on prend la vraie distance roulée jusqu'à la ligne.
		// Sans tour enregistré sur cette piste, la longueur du tour vient du jeu (axe de la piste).
		const float longTour = g_trajet.pret() && g_trajet.longueur() > 100.0f ? g_trajet.longueur() : g_event.m_fTrackLength;
		if (avant == course::Course::EN_COURSE && g_course.premierPassage() && longTour > 100.0f && g_distDepart > 5.0f) {
			const float fr = std::min(1.0f, g_distDepart / longTour), ancien = g_course.fracDepart();
			if (g_course.recalerDepart(fr)) journal("Course virtuelle : départ recalé, %.0f m jusqu'à la ligne sur %.0f m (%.0f %% du tour au lieu de %.0f %%)", g_distDepart, longTour, fr * 100.0f, ancien * 100.0f);
			else journal("Course virtuelle : départ juste, %.0f m jusqu'à la ligne sur %.0f m (%.0f %% du tour)", g_distDepart, longTour, ancien * 100.0f);
		}
		const bool change = g_course.ligne(ms / 1000.0f);
		if (g_course.prendreHoleshot()) {   // 3.1 : premier à la ligne après un départ arrêté
			++g_holeshots;
			if (g_champ.enCours() && g_courseCompte) ++g_holeshotsChamp;
			const int prime = g_cfg.economie ? PRIME_HOLESHOT : 0;
			if (prime) gagnerCredits(prime);
			char m[64];
			if (prime) snprintf(m, sizeof(m), L("HOLESHOT ! +%d CR", "HOLESHOT! +%d CR"), prime);
			else snprintf(m, sizeof(m), "%s", L("HOLESHOT !", "HOLESHOT!"));
			afficherMessage(m, POSITIF, 3500);
			journal("Course virtuelle : holeshot (%d dans la carrière)", g_holeshots);
			sauverPortefeuille();
		}
		if (!change) return;
		if (avant != course::Course::EN_COURSE && g_course.etat() == course::Course::GRILLE) {   // 3.1 : qualif faite, départ arrêté
			char t[48], sous[112], tq[24], tp[24];
			tempsCourse(g_course.qualifJoueur(), tq, sizeof(tq)); tempsCourse(g_course.pole(), tp, sizeof(tp));
			snprintf(t, sizeof(t), L("QUALIF : P%d", "QUALIFYING: P%d"), g_course.grilleJoueur());
			if (g_course.grilleJoueur() == 1) snprintf(sous, sizeof(sous), L("%s  ·  POLE !  ·  arrête-toi pour le départ", "%s  ·  POLE!  ·  stop for the start"), tq);
			else snprintf(sous, sizeof(sous), L("%s (pole %s)  ·  arrête-toi pour le départ", "%s (pole %s)  ·  stop for the start"), tq, tp);
			afficherTitre(t, sous, g_course.grilleJoueur() <= 3 ? POSITIF : ACCENT, 7000);
			journal("Course virtuelle : qualif %.2f s, grille P%d", g_course.qualifJoueur(), g_course.grilleJoueur());
		} else if (g_course.etat() == course::Course::EN_COURSE) {
			char m[64];
			if (g_course.grilleJoueur() > 0) snprintf(m, sizeof(m), L("COURSE LANCÉE ! (QUALIF P%d)", "RACE STARTED! (QUALIFIED P%d)"), g_course.grilleJoueur());
			else snprintf(m, sizeof(m), "%s", L("COURSE LANCÉE !", "RACE STARTED!"));
			afficherMessage(m, POSITIF, 3000);
			journal("Course virtuelle lancée (référence %.2f s, grille P%d)", g_course.reference(), g_course.grilleJoueur());
		} else if (g_course.etat() == course::Course::TERMINEE) finCourseVirtuelle();
	}
	// 3.1 : départ arrêté. Arrêté 1 s : panneau 15 (10 s), puis panneau 5 ; la grille tombe 1 à 4 s après.
	// Bouger pendant le 15 : on recommence ; bouger pendant le 5 avant la chute : départ anticipé (+5 s).
	int g_depPhase = 0;
	ULONGLONG g_depT = 0, g_depChute = 0, g_depArret = 0, g_finGo = 0;
	void lancerDepartArrete(float penalite)
	{
		float fraction = 0.5f;   // _fPos de la télémétrie : position sur le tour (0 à 1, la ligne à 0)
		if (g_pointDepart.posee) fraction = 1.0f - g_pointDepart.pos;   // 3.1 : point de départ choisi
		else if (g_posPiste >= 0.0f && std::isfinite(g_posPiste)) fraction = 1.0f - (g_posPiste - std::floor(g_posPiste));
		g_course.demarrerArrete(fraction, penalite);
		g_distDepart = 0.0f;   // 3.2 : distance roulée depuis la grille
		g_fracDepart = g_trajet.depuisLigne(g_pointDepart.posee ? g_pointDepart.pos : g_posPiste);   // 3.1 : fantômes
		g_depX = g_posX; g_depY = g_posY; g_depZ = g_posZ; g_depCap = capMoto(); g_depPose = true;   // la grille réelle (souvent hors du tracé du tour)
		// 3.2 : la position du jeu sur le tour est fausse sur une grille à côté du tracé : on prend le point du
		// tracé le plus proche de la grille (dans ton sens). Sinon les pilotes sautent ailleurs après le départ.
		if (!g_pointDepart.posee && g_trajet.pret()) {
			const float fg = g_trajet.plusProche(g_depX, g_depZ, std::sin(g_depCap), std::cos(g_depCap), 40.0f);
			if (fg >= 0.0f) {
				const float ancien = g_fracDepart;
				g_fracDepart = fg;
				g_course.recalerDepart(1.0f - fg);
				journal("Course virtuelle : grille calée sur le tracé (%.0f %% du tour au lieu de %.0f %%)", fg * 100.0f, ancien * 100.0f);
			}
		}
		{   // 3.2 : le chemin du départ (lu pour cette piste, sinon enregistré pendant ce départ)
			g_cheminEnreg = false; g_cheminCote = 0.0f; g_cheminPret = false; g_cheminLu = false;
			char c[MAX_PATH]; fichierDepart(c, sizeof(c));
			bool ok = !g_pointDepart.posee && g_chemin.lire(c);
			if (ok) {
				float av = 0.0f, co = 0.0f; g_chemin.ecartGrille(g_depX, g_depZ, av, co);
				float da = g_chemin.cap() - g_depCap; while (da > 3.14159265f) da -= 6.2831853f; while (da < -3.14159265f) da += 6.2831853f;
				ok = std::fabs(av) < 8.0f && std::fabs(co) < 16.0f && std::fabs(da) < 0.6f;
				if (ok) { g_cheminCote = co; journal("Départ : chemin de la grille lu (%.0f m jusqu'au tracé, ta place à %.1f m)", g_chemin.longueur(), co); }
				else journal("Départ : chemin enregistré pour une autre grille (%.0f m, %.0f m, %.2f rad) : nouveau chemin", av, co, da);
			}
			if (!ok) { g_chemin.debut(g_depX, g_depY, g_depZ, g_depCap); g_cheminEnreg = true; }
			g_cheminPret = true; g_cheminLu = ok;
		}
		g_depPhase = 0; g_finGo = GetTickCount64() + 1500;
		if (penalite > 0.0f) afficherMessage(L("DÉPART ANTICIPÉ : +5 S", "JUMP START: +5 S"), NEGATIF, 3500);
		journal("Course virtuelle : départ arrêté (%.0f %% du tour avant la ligne, pénalité %.0f s)", fraction * 100.0f, penalite);
	}
	// --- 3.2 : course hébergée seul : la vraie grille du jeu -------------------------------------
	// Multijoueur > créer une partie, seul : le jeu fait les essais, la grille, le départ et les tours.
	// La course virtuelle (et la manche du championnat) se cale dessus : préparée au tour de
	// reconnaissance / avant le départ, lancée quand la grille du jeu tombe, finie quand le jeu finit.
	int g_sessionTours = 0, g_sessionDuree = 0;   // RaceSession : tours et durée de la manche du jeu
	int g_sessionCourse = -1;                       // manche du jeu (6 ou 7) préparée
	bool g_grilleJeu = false;                       // la course virtuelle suit la grille du jeu
	bool g_attenteLancement = false;                // 3.2 : la manche du jeu a commencé, on attend que tu partes de la grille
	bool g_lignesMaison = false;                    // 3.2 : passages de la ligne vus par le mod (le jeu ne compte pas le départ)
	float g_fracAvant = -1.0f; int g_reculs = 0;
	ULONGLONG g_debutAttente = 0, g_arretGrille = 0;
	void preparerCourseHebergee(int session)
	{
		if (!g_cfg.actif || !partieSolo()) return;
		const course::Course::Etat e = g_course.etat();
		if (g_sessionCourse == session && g_grilleJeu && (e == course::Course::GRILLE || e == course::Course::EN_COURSE)) return;
		const float ref = g_meilleurTour > 5.0f ? g_meilleurTour : (g_trajet.pret() ? g_trajet.tourRef() : 0.0f);
		if (ref <= 5.0f) {
			afficherTitre(L("COURSE HÉBERGÉE", "HOSTED RACE"), L("Fais d'abord un tour en essais : les pilotes virtuels ont besoin de ton temps", "Do one practice lap first: the virtual riders need your lap time"), ATTENTION, 9000);
			journal("Course hébergée : pas de temps de référence sur cette piste, course virtuelle impossible");
			return;
		}
		// 3.2 : manche « temps + tours » (ex. 6 min + 2 tours) : les tours faits pendant le temps, puis les tours en plus
		int tours = g_sessionTours;
		if (g_sessionDuree > 0) tours += static_cast<int>(std::floor(g_sessionDuree / 1000.0f / (ref * 1.05f)));   // 3.2 : comme le jeu (5 min + 1 tour à 97 s = 4 tours)
		if (tours <= 0) tours = g_cfg.courseTours;
		tours = std::clamp(tours, 1, course::MAX_TOURS);
		journal("Course hébergée : manche du jeu %d tour(s) + %d s -> %d tours virtuels (tour de référence %.1f s)", g_sessionTours, g_sessionDuree / 1000, tours, ref);
		g_courseCompte = true;
		char cleP[128]; clePiste(cleP, sizeof(cleP));
		if (CALENDRIER && g_champ.enCours() && !g_cal.accepte(g_champ.courue, cleP)) g_courseCompte = false;
		const uint32_t graine = static_cast<uint32_t>(GetTickCount64());
		if (g_champ.enCours() && g_courseCompte) g_course.preparer(g_champ.nb, g_champ.niveau, tours, ref, graine, g_champ.graine, true, true, g_champ.blessure, g_champ.forme);
		else g_course.preparer(g_cfg.coursePilotes, g_cfg.courseNiveau, tours, ref, graine, 0, true, true);
		g_toursDepuisDepart = 5;
		g_course.ligne(ref);   // qualif = ton meilleur tour de l'épreuve ; la grille des pilotes virtuels suit
		g_sessionCourse = session; g_grilleJeu = true; g_question = false;
		char ent[80], sous[128];
		if (g_champ.enCours() && g_courseCompte) enteteManche(ent, sizeof(ent));
		else snprintf(ent, sizeof(ent), "%s", L("COURSE CONTRE LES PILOTES VIRTUELS", "RACE AGAINST THE VIRTUAL RIDERS"));
		snprintf(sous, sizeof(sous), L("%s  ·  P%d sur %d  ·  %d tours  ·  départ par la grille du jeu", "%s  ·  P%d of %d  ·  %d laps  ·  start from the game's gate"),
		         ent, g_course.grilleJoueur(), g_course.nbPilotes() + 1, g_course.nbTours());
		afficherTitre(session == 7 ? L("MANCHE 2", "RACE 2") : L("MANCHE 1", "RACE 1"), sous, ACCENT, 8000);
		if (g_champ.enCours() && g_courseCompte) annoncerAbsents();   // 3.2
		journal("Course hébergée : manche %d du jeu, %d pilotes virtuels, %d tours, référence %.2f s, grille P%d%s", session - 5, g_course.nbPilotes(), g_course.nbTours(), ref, g_course.grilleJoueur(), g_courseCompte ? "" : " (hors championnat)");
	}
	// 3.2 : le jeu dit « manche en cours » un peu avant la chute de la grille : le vrai départ, c'est
	// quand ta moto part de la grille (arrêtée puis lancée). Les pilotes virtuels partent avec toi
	// (0,3 s de réaction). Sans départ franc dans la minute, la course part quand même.
	void departJeu()
	{
		if (!g_grilleJeu || g_course.etat() != course::Course::GRILLE || g_attenteLancement) return;
		g_attenteLancement = true; g_debutAttente = GetTickCount64(); g_arretGrille = 0;
		journal("Course hébergée : manche en cours, départ à la chute de la grille");
	}
	void suivreLancement()
	{
		if (!g_attenteLancement) return;
		if (!g_grilleJeu || g_course.etat() != course::Course::GRILLE) { g_attenteLancement = false; return; }
		const ULONGLONG t = GetTickCount64();
		if (g_vitesse < 0.5f) { if (!g_arretGrille) g_arretGrille = t; }
		else if (g_vitesse > 1.5f && g_arretGrille && t - g_arretGrille >= 500) {   // arrêté au moins 0,5 s puis lancé : la grille est tombée
			g_attenteLancement = false;
			lancerDepartArrete(0.0f); g_course.avancer(0.3f);
			g_lignesMaison = g_enreg.ligne() >= 0.0f; g_fracAvant = -1.0f; g_reculs = 0;
			journal("Course hébergée : départ (ta moto part de la grille)");
			return;
		} else if (g_vitesse > 1.5f) g_arretGrille = 0;   // en mouvement (va vers la grille)
		if (t - g_debutAttente > 60000) { g_attenteLancement = false; lancerDepartArrete(0.0f); g_lignesMaison = g_enreg.ligne() >= 0.0f; g_fracAvant = -1.0f; g_reculs = 0; journal("Course hébergée : départ sans arrêt sur la grille (1 min)"); }
	}
	// 3.2 : en course hébergée, le mod voit lui-même tes passages de la ligne (fin du départ compris) :
	// les tours de la course virtuelle suivent ceux du jeu. Une marche arrière sur la ligne ne compte pas.
	void suivreLigneMaison()
	{
		if (!g_lignesMaison || g_course.etat() != course::Course::EN_COURSE || g_posPiste < 0.0f) return;
		const float f = g_enreg.depuisLigne(g_posPiste);
		if (g_fracAvant >= 0.0f) {
			if (g_fracAvant > 0.8f && f < 0.2f && g_vitesse > 1.0f) {
				if (g_reculs > 0) --g_reculs;
				else { tourCourseVirtuelle(0, true); journal("Course hébergée : ligne passée (tour %d / %d)", g_course.tourJoueur(), g_course.nbTours()); }
			} else if (g_fracAvant < 0.2f && f > 0.8f) ++g_reculs;
		}
		g_fracAvant = f;
	}
	void finJeu(bool annulee)
	{
		if (!g_grilleJeu) return;
		g_grilleJeu = false;
		g_attenteLancement = false; g_lignesMaison = false;
		if (annulee) { g_course.arreter(); journal("Course hébergée : manche annulée"); return; }
		if (g_course.etat() == course::Course::EN_COURSE) {
			// 3.2 : fin bien trop tôt (retour au stand, sortie de la course) : ce n'est pas une arrivée
			const float duree = g_sessionDuree > 0 ? g_sessionDuree / 1000.0f : 0.0f;
			const bool tropTot = duree > 0.0f ? g_course.horloge() < 0.9f * duree : g_course.tourJoueur() + 1 < std::max(1, g_sessionTours);
			if (tropTot) {
				journal("Course hébergée : manche quittée au bout de %.0f s (durée %.0f s) : abandon, pas d'arrivée", g_course.horloge(), duree);
				abandonCourseVirtuelle();
				return;
			}
			// 3.2 : le jeu finit la manche quand tu passes la ligne : ce dernier passage arrive souvent avant
			// que le mod l'ait vu. On le compte ici (sauf s'il vient d'être compté), puis on classe tout le monde.
			if (!g_course.premierPassage() && g_course.depuisLigne() > 10.0f) {
				g_course.ligne(0.0f);
				journal("Course hébergée : dernier passage de la ligne compté à l'arrivée du jeu");
			}
			if (g_course.etat() == course::Course::EN_COURSE) g_course.terminer();
			finCourseVirtuelle();
		}
	}
	void suivreDepart()
	{
		if (g_grilleJeu) return;   // 3.2 : c'est la grille du jeu qui donne le départ
		if (g_course.etat() != course::Course::GRILLE || !g_enPiste) { g_depPhase = 0; g_depArret = 0; return; }
		const ULONGLONG t = GetTickCount64();
		const bool arrete = g_vitesse < 0.3f, bouge = g_vitesse > 1.0f;
		switch (g_depPhase) {
		case 0:
			if (g_pointDepart.posee && g_posPiste >= 0.0f && !g_pointDepart.dedans(g_posX, g_posZ)) { g_depArret = 0; break; }   // 3.1 : pas encore sur la grille
			if (!arrete) { g_depArret = 0; break; }
			if (!g_depArret) g_depArret = t;
			if (t - g_depArret >= 1000) { g_depPhase = 1; g_depT = t; }
			break;
		case 1:
			if (bouge) { g_depPhase = 0; g_depArret = 0; afficherMessage(L("RESTE ARRÊTÉ : LE PANNEAU 15 REPART", "STAY STILL: THE 15 BOARD RESTARTS"), ATTENTION, 2500); break; }
			if (t - g_depT >= 10000) { g_depPhase = 2; g_depT = t; g_depChute = t + 1000 + (t * 2654435761u >> 7) % 3000; }
			break;
		case 2:
			if (t >= g_depChute) lancerDepartArrete(0.0f);
			else if (bouge) lancerDepartArrete(5.0f);
			break;
		default: g_depPhase = 0;
		}
	}
	void dessinerDepart()
	{
		const ULONGLONG t = GetTickCount64();
		const float fs = TAILLE_POLICE;
		if (t < g_finGo) {   // la grille vient de tomber
			texte(L("GO !", "GO!"), 0.5f, 0.13f, 4.0f * fs, 1, POSITIF, POLICE_TITRE);
			return;
		}
		if (g_course.etat() != course::Course::GRILLE || g_grilleJeu) return;   // 3.2 : pas de panneaux 15 / 5 sur la grille du jeu
		char b[64];
		if (g_depPhase == 0) {
			const float l = 0.30f, h = 0.050f, x = 0.5f - l / 2.0f, y = 0.012f;
			rectangle(x, y, l, h, avecAlpha(FOND_UI, 0.88f));
			rectangle(x, y, l, 0.003f, ACCENT);
			snprintf(b, sizeof(b), L("GRILLE  ·  P%d / %d", "GRID  ·  P%d / %d"), g_course.grilleJoueur(), g_course.nbPilotes() + 1);
			texte(b, 0.5f, y + 0.008f, fs, 1, ACCENT, POLICE_GRASSE);
			if (g_pointDepart.posee && g_posPiste >= 0.0f && !g_pointDepart.dedans(g_posX, g_posZ)) {   // 3.1
				char d[64]; snprintf(d, sizeof(d), L("Rejoins le point de départ : %.0f m", "Go to the start point: %.0f m"), g_pointDepart.devant(g_posPiste, g_event.m_fTrackLength));
				texte(d, 0.5f, y + 0.008f + 1.2f * fs, 0.85f * fs, 1, ATTENTION);
			} else texte(L("Arrête-toi pour le départ", "Stop for the start"), 0.5f, y + 0.008f + 1.2f * fs, 0.85f * fs, 1, SECONDAIRE);
			return;
		}
		// Panneau tenu par le starter : blanc, chiffre noir
		const float h = 0.15f, l = h * CARRE * 1.1f, x = 0.5f - l / 2.0f, y = 0.03f;
		rectangle(x - 0.004f, y - 0.006f, l + 0.008f, h + 0.012f, 0xFF202020);
		rectangle(x, y, l, h, 0xFFF4F4F4);
		const char* n = g_depPhase == 1 ? "15" : "5";
		texte(n, 0.5f, y + h * 0.16f, h * 0.62f, 1, 0xFF101010, POLICE_TITRE);
		rectangle(0.5f - 0.0025f, y + h + 0.006f, 0.005f, 0.05f, 0xFF606060);   // manche du panneau
		snprintf(b, sizeof(b), L("GRILLE P%d", "GRID P%d"), g_course.grilleJoueur());
		texte(b, 0.5f, y + h + 0.060f, fs, 1, PRIMAIRE, POLICE_GRASSE);
	}
	void dessinerTitre()
	{
		if (GetTickCount64() >= g_finTitre || !g_titre[0]) return;
		const float fs = TAILLE_POLICE, l = 0.52f, h = g_ligneTitre[0] ? 0.105f + 1.3f * fs : 0.105f, x = 0.5f - l / 2.0f, y = 0.27f;
		rectangle(x, y, l, h, avecAlpha(FOND_UI, 0.90f));
		rectangle(x, y, 0.005f, h, g_couleurTitre);
		rectangle(x, y + h - 0.003f, l, 0.003f, g_couleurTitre);
		texte(g_titre, 0.5f, y + 0.012f, 2.4f * fs, 1, PRIMAIRE, POLICE_TITRE);
		const float fsous = std::min(fs, fs * (l - 0.03f) / (std::max<size_t>(1, strlen(g_sousTitre)) * LARGEUR_CAR));
		texte(g_sousTitre, 0.5f, y + 0.012f + 2.6f * fs, fsous, 1, SECONDAIRE);
		if (g_ligneTitre[0]) {   // 3.2
			const float f3 = std::min(fs, fs * (l - 0.03f) / (std::max<size_t>(1, strlen(g_ligneTitre)) * LARGEUR_CAR));
			texte(g_ligneTitre, 0.5f, y + 0.012f + 3.9f * fs, f3, 1, ATTENTION);
		}
	}
	// 3.1 : retour au stand pendant la course : elle continue sans toi (le chrono tourne), reprise à la sortie
	bool g_coursePause = false;
	unsigned long long g_debutPause = 0;
	void pauseCourseVirtuelle()
	{
		g_question = false;   // 3.1 : la question reviendra à la sortie du stand
		if (g_course.etat() == course::Course::EN_COURSE) {
			g_coursePause = true;
			g_debutPause = GetTickCount64();
			journal("Course virtuelle : passage au stand au tour %d (le chrono tourne)", g_course.tourJoueur());
		} else if (g_course.etat() == course::Course::QUALIF || g_course.etat() == course::Course::GRILLE) {
			g_depPhase = 0;   // 3.1 : qualif ou grille gardées : on reprend à la sortie du stand
		} else if (g_course.etat() != course::Course::TERMINEE) g_course.arreter();
	}
	// 3.1 : recommencer la course (menu CHAMPIONNAT) : l'essai en cours n'est pas compté, on repart
	// des qualifs (ou du départ). Sans course en cours, la lance comme un « Oui » à la question.
	void recommencerCourse()
	{
		if (enLigne()) { afficherMessage(L("PAS EN LIGNE", "NOT ONLINE"), ATTENTION, 2500); return; }
		if (!g_enPiste) { afficherMessage(L("VA EN PISTE : LA COURSE TE SERA PROPOSÉE", "GO ON TRACK: THE RACE WILL BE OFFERED"), SECONDAIRE, 3000); return; }
		const course::Course::Etat e = g_course.etat();
		const bool enCours = e == course::Course::QUALIF || e == course::Course::GRILLE || e == course::Course::EN_COURSE || e == course::Course::REFERENCE;
		g_question = false; g_coursePause = false; g_depPhase = 0;
		g_course.arreter();
		preparerCourseVirtuelle(true);
		journal(enCours ? "Course recommencée (essai non compté)" : "Course lancée depuis le menu");
		if (enCours) afficherMessage(L("COURSE RECOMMENCÉE", "RACE RESTARTED"), ACCENT, 2500);
		g_menuOuvert = false;
	}
	bool reprendreCourseVirtuelle()
	{
		if (!g_coursePause) return false;
		g_coursePause = false;
		if (g_course.etat() != course::Course::EN_COURSE) return false;
		const float s = static_cast<float>(GetTickCount64() - g_debutPause) / 1000.0f;
		g_course.retard(s);
		char msg[96]; snprintf(msg, sizeof(msg), L("COURSE REPRISE : %.0f S PERDUES AU STAND", "RACE RESUMED: %.0f S LOST IN THE PITS"), std::min(s, 600.0f));
		afficherMessage(msg, ATTENTION, 4000);
		journal("Course virtuelle reprise après %.0f s au stand", s);
		return true;
	}
	void abandonCourseVirtuelle()
	{
		g_coursePause = false;
		if (g_course.etat() == course::Course::EN_COURSE) {
			afficherMessage(L("COURSE ABANDONNÉE", "RACE ABANDONED"), ATTENTION, 4000);
			journal("Course virtuelle abandonnée au tour %d", g_course.tourJoueur());
		}
		if (g_course.etat() != course::Course::TERMINEE) g_course.arreter();
	}
	void tempsCourse(float s, char* buf, size_t n)
	{
		const int m = static_cast<int>(s / 60.0f);
		snprintf(buf, n, "%d:%04.1f", m, s - 60.0f * m);
	}
	// Panneau en course, en haut au centre
	// --- 3.1 : fantômes des pilotes virtuels, radar et alertes ----------------------------------
	// Le jeu ne permet pas d'ajouter des motos : on dessine une image de pilote là où il serait,
	// d'après la trajectoire enregistrée du joueur (fantomes.h) et une caméra estimée.
	bool g_capConnu = false;
	constexpr float ECART_GRILLE = 1.25f;   // 3.2 : écart entre deux places de la grille (m)
	float g_lacetErr[8] = {3, 3, 3, 3, 3, 3, 3, 3}; int g_lacetN = 0;   // 3.2 : lacet du jeu -> cap (pour la grille, moto arrêtée)
	// 8 façons possibles de lire le lacet du jeu (sens, quart de tour) : on garde celle qui suit le mouvement
	float lacetVersCap(float lacetDeg, int k)
	{
		const float yr = lacetDeg * 0.01745329f;
		return (k & 1 ? -yr : yr) + 1.5707963f * static_cast<float>(k >> 1);
	}
	// Cap de la moto, juste même à l'arrêt : le lacet du jeu une fois son sens appris, sinon le cap du mouvement
	float capMoto()
	{
		if (g_lacetN > 40) {
			int b = 0; for (int k = 1; k < 8; ++k) if (g_lacetErr[k] < g_lacetErr[b]) b = k;
			if (g_lacetErr[b] < 0.30f) return lacetVersCap(g_lacet, b);
		}
		// 3.2 : pas encore appris (placé sur la grille par le jeu, sans rouler) : MX Bikes donne le lacet
		// dans le même sens que le cap (façon 0, vérifiée en jeu). Le cap du mouvement, lui, peut dater
		// d'avant la téléportation sur la grille.
		return lacetVersCap(g_lacet, 0);
	}
	float g_xPrec = 0.0f, g_zPrec = 0.0f; bool g_precOk = false;
	float g_tempsTel = 0.0f, g_debutTourTel = -1.0f;      // temps de la télémétrie, et au dernier passage de la ligne
	bool g_alerteGauche = false, g_alerteDroite = false;
	void cheminTrajet(char* buf, size_t taille)
	{
		char cle[128]; clePiste(cle, sizeof(cle));
		for (char* q = cle; *q; ++q) if (*q == '\\' || *q == '/' || *q == ':' || *q == '*' || *q == '?' || *q == '"' || *q == '<' || *q == '>' || *q == '|') *q = '_';
		snprintf(buf, taille, "%s\\mxb_race_team_trajets\\%s.txt", g_dossier, cle);
	}
	void cheminTour(char* buf, size_t taille, int k)
	{
		char c[MAX_PATH]; cheminTrajet(c, sizeof(c));
		if (k == 0) { snprintf(buf, taille, "%s", c); return; }
		const size_t n = strlen(c);
		snprintf(buf, taille, "%.*s_%d.txt", static_cast<int>(n > 4 ? n - 4 : n), c, k + 1);
	}
	void choisirReference()   // la référence = ton meilleur tour gardé
	{
		const int b = g_tours.meilleur();
		if (b >= 0) g_trajet = g_tours.tour(b); else g_trajet.vider();
	}
	void chargerTrajet()
	{
		g_tours.vider(); g_trajet.vider(); g_enreg.vider();
		if (!g_dossier[0]) return;
		for (int k = 0; k < fantomes::Bibliotheque::MAX; ++k) {
			char c[MAX_PATH]; cheminTour(c, sizeof(c), k);
			fantomes::Trajet* tr = g_tours.place();
			if (!tr || !tr->lire(c)) { g_tours.retirerDernier(); continue; }
			if (g_tours.nombre() > 1 && std::fabs(tr->ligne() - g_tours.tour(0).ligne()) > 0.03f) g_tours.retirerDernier();   // autre tracé
		}
		choisirReference();
		if (g_trajet.pret()) {
			g_enreg.fixerLigne(g_trajet.ligne());
			journal("Fantômes : %d tour(s) chargé(s), meilleur %.1f s (%.0f m)", g_tours.nombre(), g_trajet.tourRef(), g_trajet.longueur());
		}
		chargerCoach();   // 3.2
	}
	void sauverTrajet()
	{
		if (!g_dossier[0]) return;
		bool dossier = false; int n = 0;
		for (int k = 0; k < g_tours.nombre(); ++k) {
			fantomes::Trajet& tr = g_tours.tour(k);
			if (!tr.modifie()) continue;
			if (!dossier) { char d[MAX_PATH]; snprintf(d, sizeof(d), "%s\\mxb_race_team_trajets", g_dossier); CreateDirectoryA(d, nullptr); dossier = true; }
			char c[MAX_PATH]; cheminTour(c, sizeof(c), k);
			if (tr.ecrire(c)) { tr.sauve(); ++n; }
		}
		if (n) journal("Fantômes : %d tour(s) enregistré(s) sur %d", n, g_tours.nombre());
	}
	// --- 3.2 : coach de pilotage ------------------------------------------------------------------
	// Après 3 tours gardés, les virages de la piste sont repérés une fois (moyenne des tours) et numérotés.
	// Après chaque tour, il compare le tour à ton meilleur, virage par virage, et donne UNE correction.
	char g_coachL1[128] = "", g_coachL2[128] = "";
	unsigned long long g_coachFin = 0;
	unsigned long g_coachCouleur = 0;
	void cheminCoach(char* buf, size_t taille)
	{
		char c[MAX_PATH]; cheminTrajet(c, sizeof(c));
		const size_t n = strlen(c);
		snprintf(buf, taille, "%.*s_coach.txt", static_cast<int>(n > 4 ? n - 4 : n), c);
	}
	int langueVoix() { static const int C[6] = {0x40C, 0x409, 0xC0A, 0x410, 0x407, 0x416}; return C[std::clamp(g_langue, 0, 5)]; }
	void direCoach(const char* phrase)
	{
#ifdef _WIN32
		if (!g_cfg.coach || !g_cfg.coachVoix) return;
		voix::demarrer(langueVoix());
		voix::volume(g_cfg.coachVolume);
		voix::dire(phrase);
#else
		(void)phrase;
#endif
	}
	void sauverCoach()
	{
		if (!g_dossier[0]) return;
		char d[MAX_PATH]; snprintf(d, sizeof(d), "%s\\mxb_race_team_trajets", g_dossier); CreateDirectoryA(d, nullptr);
		char c[MAX_PATH]; cheminCoach(c, sizeof(c));
		coach::ecrire(c, g_virages, g_nbVirages, g_coachRef);
	}
	void chargerCoach()
	{
		g_nbVirages = 0; g_viragesProvisoires = false; g_coachRef.pret = false; g_coachEnreg.vider(); g_coachFin = 0;
		if (!g_dossier[0] || g_tours.nombre() == 0) return;   // pas de tours gardés : tout est à refaire
		char c[MAX_PATH]; cheminCoach(c, sizeof(c));
		if (coach::lire(c, g_virages, g_nbVirages, coach::MAX_VIRAGES, g_coachRef))
			journal("Coach : %d virage(s), référence %.1f s", g_nbVirages, g_coachRef.pret ? g_coachRef.temps : 0.0f);
	}
	void oublierCoach() { g_nbVirages = 0; g_viragesProvisoires = false; g_coachRef.pret = false; g_coachEnreg.vider(); }
	// Repère (ou repère à nouveau) les virages d'après les tours gardés. 3.2 : dès 1 tour, en provisoire ;
	// à 3 tours, les numéros sont figés et sauvegardés. Faux s'il n'y a aucun tour.
	bool reperesVirages(int minimum)
	{
		const fantomes::Trajet* p[fantomes::Bibliotheque::MAX]; int n = 0;
		for (int k = 0; k < g_tours.nombre() && n < fantomes::Bibliotheque::MAX; ++k) if (g_tours.tour(k).pret()) p[n++] = &g_tours.tour(k);
		if (n < minimum || n < 1) return false;
		g_nbVirages = coach::detecter(p, n, g_virages, coach::MAX_VIRAGES);
		g_viragesProvisoires = n < 3;
		journal("Coach : %d virage(s) repéré(s) d'après %d tour(s)%s", g_nbVirages, n, g_viragesProvisoires ? " (provisoire)" : "");
		return g_nbVirages > 0;
	}
	void bandeauCoach(const char* l1, const char* l2, unsigned long couleur)
	{
		snprintf(g_coachL1, sizeof(g_coachL1), "%s", l1); snprintf(g_coachL2, sizeof(g_coachL2), "%s", l2 ? l2 : "");
		g_coachCouleur = couleur; g_coachFin = GetTickCount64() + 7000;
	}
	const char* phraseCause(coach::Cause c)
	{
		switch (c) {
		case coach::FREINE_TOT: return L("tu freines trop tôt", "you brake too early");
		case coach::TROP_VITE: return L("tu rentres trop vite", "you go in too fast");
		case coach::LENT_MILIEU: return L("trop lent au milieu", "too slow mid-corner");
		case coach::GAZ_TARD: return L("tu remets les gaz trop tard", "you get on the throttle too late");
		default: return L("tu perds du temps dans ce virage", "you lose time in this turn");
		}
	}
	// Temps perdu dit à voix haute : « 3 dixièmes », « 1,2 seconde »
	void dureeParlee(float s, char* buf, size_t n)
	{
		if (s < 0.95f) { const int d = std::max(1, static_cast<int>(s * 10.0f + 0.5f)); snprintf(buf, n, d > 1 ? L("%d dixièmes", "%d tenths") : L("%d dixième", "%d tenth"), d); }
		else snprintf(buf, n, L("%.1f seconde", "%.1f second"), s);
		if (g_langue == 0) for (char* q = buf; *q; ++q) if (*q == '.') *q = ',';
	}
	void annoncerCoach(const coach::Conseil& c, bool meilleur, float temps, float ecart)
	{
		char t[32]; tempsCourse(temps, t, sizeof(t));
		if (c.virage < 0) {
			if (!meilleur) {   // 3.2 : tour propre, rien à corriger
				char l2[96]; snprintf(l2, sizeof(l2), L("Tour en %s, aucune perte de plus de %.2f s", "Lap in %s, no loss over %.2f s"), t, g_cfg.coachSeuil / 100.0f);
				bandeauCoach(L("Coach : tour propre", "Coach: clean lap"), l2, SECONDAIRE);
				direCoach(L("Tour propre, continue comme ça.", "Clean lap, keep it up."));
				return;
			}
			char l2[96]; snprintf(l2, sizeof(l2), L("Meilleur tour : %s", "Best lap: %s"), t);
			bandeauCoach(L("Bon tour !", "Good lap!"), l2, POSITIF);
			direCoach(L("Meilleur tour, bravo.", "Best lap, well done."));
			return;
		}
		char l1[128], l2[128], dit[64], voix[200];
		snprintf(l1, sizeof(l1), L("Virage %d : %s", "Turn %d: %s"), c.virage + 1, phraseCause(c.cause));
		dureeParlee(c.perte, dit, sizeof(dit));
		if (c.cause == coach::FREINE_TOT && c.metres >= 5.0f)
			snprintf(l2, sizeof(l2), L("%s perdu(s) · freine %d m plus tard", "%s lost · brake %d m later"), dit, static_cast<int>(c.metres + 0.5f));
		else if (c.cause == coach::TROP_VITE && c.metres >= 5.0f)
			snprintf(l2, sizeof(l2), L("%s perdu(s) · freine %d m plus tôt", "%s lost · brake %d m earlier"), dit, static_cast<int>(c.metres + 0.5f));
		else snprintf(l2, sizeof(l2), L("%s perdu(s)", "%s lost"), dit);
		if (meilleur) { const size_t k = strlen(l2); snprintf(l2 + k, sizeof(l2) - k, "%s", L(" · meilleur tour !", " · best lap!")); }
		bandeauCoach(l1, l2, meilleur ? POSITIF : ACCENT);
		snprintf(voix, sizeof(voix), L("Virage %d. %s, %s.", "Turn %d. %s, %s."), c.virage + 1, phraseCause(c.cause), dit);
		direCoach(voix);
		(void)ecart;
	}
	// Fin d'un tour (passage de la ligne)
	void coachFinTour(int tempsMs, bool valide, bool premiere)
	{
		static coach::Tour tour;
		const bool ok = g_cfg.coach && valide && !premiere && g_coachEnreg.finir(tempsMs / 1000.0f, tour);
		g_coachEnreg.vider();
		if (!ok) return;
		if (g_nbVirages == 0 || g_viragesProvisoires) reperesVirages(1);   // 3.2 : conseils dès le 2e tour
		const bool meilleur = !g_coachRef.pret || tour.temps < g_coachRef.temps;
		if (g_nbVirages == 0) {
			bandeauCoach(L("Coach : j'apprends la piste", "Coach: learning the track"), L("Tour de référence enregistré", "Reference lap saved"), SECONDAIRE);
			direCoach(L("Tour de référence enregistré.", "Reference lap saved."));
		} else if (!g_coachRef.pret) {
			char l2[64]; snprintf(l2, sizeof(l2), L("%d virages repérés", "%d turns found"), g_nbVirages);
			bandeauCoach(L("Coach : tour de référence enregistré", "Coach: reference lap saved"), l2, POSITIF);
			direCoach(L("Tour de référence enregistré. Je te donne un conseil au prochain tour.", "Reference lap saved. I will give you a tip next lap."));
		} else if (g_coachRef.pret) {
			const float mpc = g_trajet.pret() ? g_trajet.longueur() / coach::NB : 1.0f;
			const coach::Conseil c = coach::analyser(g_coachRef, tour, g_virages, g_nbVirages, mpc, g_cfg.coachSeuil / 100.0f);
			if (c.virage >= 0) journal("Coach : virage %d, cause %d, %.2f s perdue(s), %.0f m", c.virage + 1, c.cause, c.perte, c.metres);
			annoncerCoach(c, meilleur, tour.temps, tour.temps - g_coachRef.temps);
		}
		if (meilleur) g_coachRef = tour;
		if (!g_viragesProvisoires) sauverCoach();
	}
	void dessinerCoach()
	{
#ifdef _WIN32
		{ char m[160]; while (voix::message(m, sizeof(m))) journal("%s", m); }   // messages du fil de la voix
#endif
		if (!g_cfg.coach || GetTickCount64() >= g_coachFin || !g_coachL1[0]) return;
		const float reste = static_cast<float>(g_coachFin - GetTickCount64()) / 1000.0f;
		const float a = std::clamp(reste / 0.6f, 0.0f, 1.0f);
		const float l = 0.36f, x = 0.5f - l / 2.0f, y = 0.17f, h = 0.072f;
		rectangle(x, y, l, h, avecAlpha(0xFF181412, 0.86f * a));
		rectangle(x, y, 0.004f, h, avecAlpha(g_coachCouleur, a));
		texte(g_coachL1, x + 0.014f, y + 0.012f, 0.024f, 0, avecAlpha(0xFFFFFFFF, a), POLICE_GRASSE);
		if (g_coachL2[0]) texte(g_coachL2, x + 0.014f, y + 0.043f, 0.018f, 0, avecAlpha(0xFFCCCCCC, a));
	}

	// Télémétrie : direction de la moto et échantillon de trajectoire
	void suivreTrajet(float x, float y, float z, float lacet, float temps, float posBrute)
	{
		g_posY = y; g_lacet = lacet; g_tempsTel = temps;
		if (g_precOk) {
			const float dx = x - g_xPrec, dz = z - g_zPrec, d2 = dx * dx + dz * dz;
			if (d2 > 0.04f) {   // 20 cm parcourus : nouveau cap, lissé
				const float c = std::atan2(dx, dz);
				if (!g_capConnu) { g_cap = c; g_capConnu = true; }
				else { float e = c - g_cap; while (e > 3.14159265f) e -= 6.2831853f; while (e < -3.14159265f) e += 6.2831853f; g_cap += 0.35f * e; }
				if (g_vitesse > 6.0f) {   // 3.2 : on apprend comment le lacet du jeu se lit (même sens ou sens inverse que le cap)
					auto ecart = [](float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return std::fabs(a); };
					for (int k = 0; k < 8; ++k) g_lacetErr[k] += 0.05f * (ecart(c - lacetVersCap(lacet, k)) - g_lacetErr[k]);
					if (++g_lacetN == 200) {
						int b = 0; for (int k = 1; k < 8; ++k) if (g_lacetErr[k] < g_lacetErr[b]) b = k;
						journal("Cap de la moto : lacet du jeu lu de la façon %d (écart %.2f rad)", b, g_lacetErr[b]);
					}
				}
				g_xPrec = x; g_zPrec = z;
				if (g_course.etat() == course::Course::EN_COURSE && g_course.premierPassage()) {
					g_distDepart += std::sqrt(d2);   // 3.2
					if (g_cheminEnreg && !g_chemin.joint()) {   // 3.2 : chemin du départ, jusqu'au tracé du tour
						g_chemin.ajouter(x, y, z);
						if (g_chemin.longueur() > 8.0f && g_trajet.pret()) {
							const float fn = g_trajet.plusProche(x, z, std::sin(g_cap), std::cos(g_cap), 3.0f);
							float av = fn - g_fracDepart; av -= std::floor(av);
							if (fn >= 0.0f && av < 0.5f) {
								g_chemin.joindre(fn); g_cheminEnreg = false;
								char c[MAX_PATH]; fichierDepart(c, sizeof(c));
								const bool ec = g_chemin.ecrire(c);
								journal("Départ : chemin de %.0f m de la grille au tracé (%.0f %% du tour)%s", g_chemin.longueur(), fn * 100.0f, ec ? ", enregistré" : "");
							}
						}
						if (g_chemin.longueur() >= 1400.0f || g_chemin.nombre() >= depart::MAX) g_cheminEnreg = false;
					}
				}
			}
		} else { g_xPrec = x; g_zPrec = z; g_precOk = true; }
		if (g_debutTourTel >= 0.0f && g_vitesse > 2.0f) g_enreg.enregistrer(posBrute, x, y, z, temps - g_debutTourTel);
		if (g_cfg.coach && g_debutTourTel >= 0.0f && g_enreg.ligne() >= 0.0f && posBrute >= 0.0f) {   // 3.2 : coach
			const int c = std::min(coach::NB - 1, static_cast<int>(g_enreg.depuisLigne(posBrute) * coach::NB));
			g_coachEnreg.enregistrer(c, temps - g_debutTourTel, g_vitesse, std::max(g_freinAvantTelemetry, g_freinArriereTelemetry * 0.7f), g_gazTelemetry);
		}
	}
	void ligneTrajet(int tempsMs, bool valide)
	{
		if (g_posPiste < 0.0f) return;
		const bool premiere = g_debutTourTel < 0.0f;
		const float ligneAvant = g_enreg.ligne();
		const float tempsMax = g_trajet.pret() ? g_trajet.tourRef() * 1.3f : 0.0f;   // un tour 30 % plus lent (chute) n'est pas gardé
		if (g_enreg.ligneFranchie(g_posPiste, tempsMs / 1000.0f, valide && !premiere, tempsMax > 0.0f ? tempsMax : 1800.0f)) {
			const int k = g_tours.ajouter(g_enreg);
			choisirReference();
			journal("Fantômes : tour %.1f s gardé (n°%d, %d tour(s), meilleur %.1f s)", g_enreg.tourRef(), k + 1, g_tours.nombre(), g_trajet.tourRef());
		} else if (ligneAvant >= 0.0f && g_enreg.ligne() != ligneAvant && g_tours.nombre() > 0) {
			g_tours.vider(); g_trajet.vider();   // la ligne d'arrivée a changé : autre tracé
			oublierCoach();
			journal("Fantômes : la ligne a changé, tours oubliés");
		}
		coachFinTour(tempsMs, valide, premiere);   // 3.2
		g_debutTourTel = g_tempsTel;
	}
	unsigned long couleurPilote(int i)   // couleurs d'équipe inventées (ABGR)
	{
		static const unsigned long C[10] = {0xFF2828D8, 0xFFD06028, 0xFF1890F0, 0xFF40B040, 0xFF20D0E8, 0xFFB04898, 0xFFF0F0F0, 0xFF808080, 0xFF9090FF, 0xFFE0C060};
		return C[i % 10];
	}
	// 3.2 : les pilotes virtuels dans MXBMRP3 (classement, carte, radar, journal), au format « outside riders »
	// de thomas4f (partage/mxbmrp3_outside_riders.h, docs/outside-riders.md de MXBMRP3). Les structures
	// PiBoSo que le jeu envoie pour les autres pilotes, dans un bloc que nous créons ; MXBMRP3 le lit seul.
#ifdef _WIN32
	namespace mrp3 {
		constexpr int CAP = course::MAX_PILOTES, RING = 256;
		struct Bloc {
			MRP3_OutsideHeader h;
			SPluginsRaceAddEntry_t entrees[CAP];
			SPluginsRaceClassificationEntry_t classement[CAP + 1];
			SPluginsRaceTrackPosition_t positions[CAP];
			MRP3_OutsideRecord anneau[RING];
		};
		static_assert(sizeof(Bloc) <= MRP3_OUTSIDE_MAX_BLOCK, "bloc MXBMRP3 trop grand");
		HANDLE g_h = nullptr; Bloc* g_b = nullptr; bool g_renonce = false;
		int g_toursVus[CAP] = {}; float g_meilleur[CAP] = {}; bool g_abandonVu[CAP] = {};
		int g_etatPrec = -1;
		void pousser(uint32_t type, const void* p, uint32_t taille)
		{
			MRP3_OutsideHeader& h = g_b->h;
			const uint64_t n = h.ringWritten;
			MRP3_OutsideRecord& r = g_b->anneau[n % RING];
			r.type = type; r.size = taille;
			memset(r.payload, 0, sizeof(r.payload)); memcpy(r.payload, p, std::min<uint32_t>(taille, sizeof(r.payload)));
			MemoryBarrier(); r.number = n; MemoryBarrier(); h.ringWritten = n + 1;
		}
		void bump(uint32_t& c) { InterlockedIncrement(reinterpret_cast<volatile LONG*>(&c)); }
		bool ouvrir()
		{
			if (g_b) return true;
			if (g_renonce) return false;
			char nom[64]; snprintf(nom, sizeof(nom), MRP3_OUTSIDE_NAME_FMT, static_cast<unsigned long>(GetCurrentProcessId()));
			g_h = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Bloc), nom);
			if (!g_h || GetLastError() == ERROR_ALREADY_EXISTS) {   // un autre plugin écrit déjà : on n'écrit pas
				if (g_h) CloseHandle(g_h);
				g_h = nullptr; g_renonce = true;
				journal("MXBMRP3 : un autre plugin montre déjà ses pilotes, les nôtres ne seront pas montrés");
				return false;
			}
			g_b = static_cast<Bloc*>(MapViewOfFile(g_h, FILE_MAP_WRITE, 0, 0, sizeof(Bloc)));
			if (!g_b) { CloseHandle(g_h); g_h = nullptr; g_renonce = true; return false; }
			memset(g_b, 0, sizeof(Bloc));
			MRP3_OutsideHeader& h = g_b->h;
			h.magic = MRP3_OUTSIDE_MAGIC; h.version = MRP3_OUTSIDE_VERSION; h.headerSize = sizeof(MRP3_OutsideHeader); h.blockSize = sizeof(Bloc);
			h.game = MRP3_GAME_MXBIKES; h.interfaceVersion = MRP3_MXBIKES_INTERFACE;
			snprintf(h.writerName, sizeof(h.writerName), "%s", "MXB Race Team");
			h.generation = static_cast<uint32_t>(GetTickCount64());
			auto section = [&](int k, size_t off, size_t taille, uint32_t cap) { h.sections[k].offset = static_cast<uint32_t>(off); h.sections[k].elemSize = static_cast<uint32_t>(taille); h.sections[k].capacity = cap; h.sections[k].count = 0; };
			section(MRP3_SECTION_ENTRIES, offsetof(Bloc, entrees), sizeof(SPluginsRaceAddEntry_t), CAP);
			section(MRP3_SECTION_CLASSIFICATION, offsetof(Bloc, classement), sizeof(SPluginsRaceClassificationEntry_t), CAP + 1);
			section(MRP3_SECTION_TRACK_POSITIONS, offsetof(Bloc, positions), sizeof(SPluginsRaceTrackPosition_t), CAP);
			section(MRP3_SECTION_VEHICLE_DATA, 0, sizeof(SPluginsRaceVehicleData_t), 0);   // pas envoyé
			h.ringOffset = static_cast<uint32_t>(offsetof(Bloc, anneau)); h.ringCapacity = RING;
			journal("MXBMRP3 : pilotes virtuels publiés (%s)", nom);
			return true;
		}
		void fermer() { if (g_b) UnmapViewOfFile(g_b); if (g_h) CloseHandle(g_h); g_b = nullptr; g_h = nullptr; }
		void nouvelleGeneration() { if (g_b) ++g_b->h.generation; for (int i = 0; i < CAP; ++i) { g_toursVus[i] = 0; g_meilleur[i] = 0.0f; g_abandonVu[i] = false; } }
	}
#endif
	int numeroPilote(int i)
	{
		const int n = 2 + (i * 37 + 11) % 97;
		return n == monNumeroCourse() ? n + 100 : n;   // jamais ton numéro
	}
	bool trouverFantome(int i, float& x, float& y, float& z, float& dx, float& dz, float& fr);   // plus bas
	// Appelée à chaque télémétrie (100 fois par seconde)
	void publierRivaux()
	{
#ifdef _WIN32
		using namespace mrp3;
		if (!ouvrir()) return;
		MRP3_OutsideHeader& h = g_b->h;
		const course::Course::Etat e = g_course.etat();
		if (static_cast<int>(e) != g_etatPrec) {   // une nouvelle course : MXBMRP3 repart de zéro
			if (e == course::Course::GRILLE || e == course::Course::QUALIF || e == course::Course::REFERENCE || (e == course::Course::EN_COURSE && g_etatPrec != course::Course::GRILLE)) nouvelleGeneration();
			g_etatPrec = static_cast<int>(e);
		}
		const int moi = monNumeroCourse();
		const bool course = g_cfg.actif && moi > 0 && (!enLigne() || partieSolo()) && (e == course::Course::EN_COURSE || e == course::Course::TERMINEE);
		const bool parTours = g_grilleJeu && (g_sessionCourse == 6 || g_sessionCourse == 7);   // une vraie manche du jeu ; sinon, par meilleur tour
		const int nb = std::min(g_course.nbPilotes(), CAP);
		// meilleurs tours et tours bouclés, d'après la course virtuelle
		const float t = g_course.horloge();
		int tours[CAP] = {};
		for (int i = 0; i < nb; ++i) {
			const course::Pilote& p = g_course.pilote(i);
			for (int k = 1; k <= g_course.nbTours(); ++k) if (p.debut + p.cumul[k] <= t && !(p.abandonTour > 0 && k >= p.abandonTour)) tours[i] = k;
		}
		// --- entrées et classement ---
		bump(h.fieldSeq);
		int ne = 0, nc = 0;
		if (course) {
			for (int i = 0; i < nb; ++i) {
				SPluginsRaceAddEntry_t& en = g_b->entrees[ne++];
				memset(&en, 0, sizeof(en));
				en.m_iRaceNum = numeroPilote(i);
				snprintf(en.m_szName, sizeof(en.m_szName), "%s", g_course.pilote(i).nom);
				snprintf(en.m_szBikeName, sizeof(en.m_szBikeName), "%s", g_event.m_szBikeName);
				snprintf(en.m_szBikeShortName, sizeof(en.m_szBikeShortName), "%s", g_event.m_szBikeName);
				snprintf(en.m_szCategory, sizeof(en.m_szCategory), "%s", g_event.m_szCategory);
				en.m_iNumberOfGears = 5; en.m_iMaxRPM = 13000;
			}
			static course::Course::Direct d[course::MAX_PILOTES + 1];
			const int n = g_course.enDirect(d, course::MAX_PILOTES + 1);
			if (parTours) {
				// ordre de la course, écart au premier (le classement en direct de la course virtuelle)
				const float e0 = n > 0 ? d[0].ecart : 0.0f;
				int bas = n;   // les abandons tout en bas
				for (int pass = 0; pass < 2; ++pass)
					for (int k = 0; k < n; ++k) {
						const bool ab = d[k].indice >= 0 && g_course.aAbandonne(d[k].indice);
						if (ab != (pass == 1)) continue;
						SPluginsRaceClassificationEntry_t& c = g_b->classement[nc++];
						memset(&c, 0, sizeof(c));
						c.m_iRaceNum = d[k].indice < 0 ? moi : numeroPilote(d[k].indice);
						c.m_iState = ab ? 3 : 0;
						c.m_iNumLaps = d[k].indice < 0 ? 0 : tours[d[k].indice];
						c.m_iGap = ab || nc == 1 ? 0 : std::max(0, static_cast<int>((d[k].ecart - e0) * 1000.0f));
						c.m_iGapLaps = 0;
						const float mb = d[k].indice >= 0 ? g_meilleur[d[k].indice] : 0.0f;
						c.m_iBestLap = mb > 0.0f ? static_cast<int>(mb * 1000.0f) : -1; c.m_iBestLapNum = -1;
					}
				(void)bas;
			} else {
				// hors manche du jeu (essais) : la règle de MXBMRP3, par meilleur tour
				int ordre[CAP + 1]; int m = 0;
				for (int i = 0; i < nb; ++i) ordre[m++] = i;
				ordre[m++] = -1;
				auto meilleur = [&](int i) { return i < 0 ? (g_meilleurTour > 0.0f ? static_cast<int>(g_meilleurTour * 1000.0f) : -1) : (g_meilleur[i] > 0.0f ? static_cast<int>(g_meilleur[i] * 1000.0f) : -1); };
				auto num = [&](int i) { return i < 0 ? moi : numeroPilote(i); };
				std::sort(ordre, ordre + m, [&](int a, int b) { const int ma = meilleur(a), mb = meilleur(b); if ((ma > 0) != (mb > 0)) return ma > 0; if (ma > 0 && ma != mb) return ma < mb; return num(a) < num(b); });
				const int vite = meilleur(ordre[0]);
				for (int k = 0; k < m; ++k) {
					const int i = ordre[k];
					SPluginsRaceClassificationEntry_t& c = g_b->classement[nc++];
					memset(&c, 0, sizeof(c));
					c.m_iRaceNum = num(i);
					c.m_iState = i >= 0 && g_course.aAbandonne(i) ? 3 : 0;
					c.m_iNumLaps = i >= 0 ? tours[i] : 0;
					const int mb = meilleur(i);
					c.m_iGap = vite <= 0 ? 0 : mb > 0 ? mb - vite : -vite;
					c.m_iBestLap = i >= 0 ? mb : -1; c.m_iBestLapNum = -1;
				}
			}
		}
		h.sections[MRP3_SECTION_ENTRIES].count = static_cast<uint32_t>(ne);
		h.sections[MRP3_SECTION_CLASSIFICATION].count = static_cast<uint32_t>(nc);   // 0 = pas de course
		bump(h.fieldSeq);
		// --- positions sur la piste (carte, radar) ---
		bump(h.motionSeq);
		int np = 0;
		for (int i = 0; course && i < nb; ++i) {
			if (g_course.aAbandonne(i)) continue;
			float x, y, z, dx, dz, fr;
			if (!trouverFantome(i, x, y, z, dx, dz, fr)) continue;
			SPluginsRaceTrackPosition_t& p = g_b->positions[np++];
			p.m_iRaceNum = numeroPilote(i);
			p.m_fPosX = x; p.m_fPosY = y; p.m_fPosZ = z;
			p.m_fYaw = std::atan2(dx, dz) * 57.2957795f;
			float tp = fr + std::max(0.0f, g_trajet.ligne()); tp -= std::floor(tp);   // compté depuis la ligne du jeu
			p.m_fTrackPos = tp;
			p.m_iCrashed = 0;
		}
		h.sections[MRP3_SECTION_TRACK_POSITIONS].count = static_cast<uint32_t>(np);
		bump(h.motionSeq);
		// --- tours bouclés, abandons (anneau d'événements) ---
		for (int i = 0; course && i < nb; ++i) {
			const course::Pilote& p = g_course.pilote(i);
			while (g_toursVus[i] < tours[i]) {
				const int k = g_toursVus[i]++;
				const float lt = p.tours[k];
				const bool record = g_meilleur[i] <= 0.0f || lt < g_meilleur[i];
				if (record) g_meilleur[i] = lt;
				SPluginsRaceLap_t l = {};
				l.m_iSession = std::max(0, g_grilleJeu ? g_sessionCourse : g_seanceJeu); l.m_iRaceNum = numeroPilote(i); l.m_iLapNum = k + 1;
				l.m_iInvalid = 0; l.m_iLapTime = static_cast<int>(lt * 1000.0f); l.m_aiSplit[0] = -1; l.m_aiSplit[1] = -1;
				l.m_iBest = record ? 1 : 0;
				pousser(MRP3_RECORD_LAP, &l, sizeof(l));
			}
			if (!g_abandonVu[i] && g_course.aAbandonne(i)) {
				g_abandonVu[i] = true;
				SPluginsRaceCommunication_t c = {};
				c.m_iSession = std::max(0, g_grilleJeu ? g_sessionCourse : g_seanceJeu); c.m_iRaceNum = numeroPilote(i);
				c.m_iCommunication = 1; c.m_iState = 3;   // abandon
				pousser(MRP3_RECORD_COMMUNICATION, &c, sizeof(c));
			}
		}
		++h.heartbeat;
#endif
	}

	struct Fantome { float prof, sx, sy, h, lean, alpha; int i, etat; float lat, profMoto, ecart, vitesse, face, wx, wy, wz, hm, dx, dz; bool grilleOuDepart; };
	void quadFantome(float bx, float by, float h, float lean, unsigned long c)
	{
		if (g_nq >= MAX_QUADS) return;
		const float a = 16.0f / 9.0f, w = 0.5f * h;   // l'image fait 1 de large pour 2 de haut
		const float ux = std::sin(lean) * h, uy = -std::cos(lean) * h, rx = std::cos(lean) * w / 2.0f, ry = std::sin(lean) * w / 2.0f;
		SPluginQuad_t& q = g_quads[g_nq++];
		const float px[4] = {bx * a - rx + ux, bx * a - rx, bx * a + rx, bx * a + rx + ux};
		const float py[4] = {by - ry + uy, by - ry, by + ry, by + ry + uy};
		for (int k = 0; k < 4; ++k) { q.m_aafPos[k][0] = px[k] / a; q.m_aafPos[k][1] = py[k]; }
		q.m_iSprite = SPR_FANTOME; q.m_ulColor = c;
	}
	bool fantomesActifs()
	{
		if (!g_cfg.actif || (enLigne() && !partieSolo()) || !g_enPiste || !g_trajet.pret() || !g_capConnu) return false;   // 3.2 : aussi en course hébergée seul
		const course::Course::Etat e = g_course.etat();
		return e == course::Course::EN_COURSE || e == course::Course::GRILLE;
	}
	// Positions des pilotes virtuels (monde), écart en temps avec le joueur (s, > 0 = devant)
	// 3.2 : couleur du pilote mélangée à du blanc (le dessin du pilote reste visible, pas une silhouette unie)
	unsigned long teinteLegere(unsigned long c)
	{
		const unsigned long r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF;
		auto m = [](unsigned long v) { return (v * 35 + 255 * 65) / 100; };
		return (c & 0xFF000000UL) | m(r) | (m(g) << 8) | (m(b) << 16);
	}
	// 3.2 : où est le pilote virtuel i (monde, direction, fraction depuis la ligne), pour MXBMRP3. Faux si on ne sait pas.
	bool trouverFantome(int i, float& x, float& y, float& z, float& dx, float& dz, float& fr)
	{
		if (!g_trajet.pret() || i < 0 || i >= g_course.nbPilotes()) return false;
		const course::Course::Etat e = g_course.etat();
		if (e != course::Course::EN_COURSE && e != course::Course::TERMINEE) return false;
		const course::Pilote& p = g_course.pilote(i);
		float rmin = 1e9f, rmax = 0.0f;
		for (int k = 0; k < g_course.nbPilotes(); ++k) { rmin = std::min(rmin, g_course.pilote(k).rythme); rmax = std::max(rmax, g_course.pilote(k).rythme); }
		const int nt = g_tours.pourNiveau(rmax > rmin ? (p.rythme - rmin) / (rmax - rmin) : 0.0f);
		const fantomes::Trajet& tr = nt >= 0 && g_tours.tour(nt).pret() ? g_tours.tour(nt) : g_trajet;
		const float attente = course::DECALAGE_PLACE * std::max(0, p.grille - 1) + course::LANCEMENT;
		float prog = 0.0f;
		if (!fantomes::localiser(tr, g_course.horloge(), p.debut, attente, p.cumul, p.tours, g_course.nbTours(), g_course.arrete(), g_fracDepart, fr, prog, p.rythme, i, nullptr)) return false;
		if (g_course.arrete() && g_course.horloge() <= attente && g_depPose) {   // encore sur la grille
			x = g_depX; y = g_depY; z = g_depZ; dx = std::sin(g_depCap); dz = std::cos(g_depCap);
			return true;
		}
		tr.position(fr, x, y, z, dx, dz);
		return std::isfinite(x) && std::isfinite(z);
	}
	int placerFantomes(Fantome* f, int max, const fantomes::Camera& cam, const fantomes::Camera& moto)
	{
		const course::Course::Etat e = g_course.etat();
		const float t = g_course.horloge();
		const int gj = std::max(1, g_course.grilleJoueur());
		// Progression du joueur (tours) d'après sa position réelle sur la piste
		const float fj = g_trajet.depuisLigne(g_posPiste);
		const float progJ = e == course::Course::GRILLE || g_course.premierPassage() ? fj - 1.0f : static_cast<float>(g_course.tourJoueur() - 1) + fj;
		int n = 0;
		float rmin = 1e9f, rmax = 0.0f;
		for (int i = 0; i < g_course.nbPilotes(); ++i) { rmin = std::min(rmin, g_course.pilote(i).rythme); rmax = std::max(rmax, g_course.pilote(i).rythme); }
		for (int i = 0; i < g_course.nbPilotes() && n < max; ++i) {
			const course::Pilote& p = g_course.pilote(i);
			// Le tour qu'il rejoue : les plus rapides ton meilleur, les plus lents tes tours plus lents
			const int nt = g_tours.pourNiveau(rmax > rmin ? (p.rythme - rmin) / (rmax - rmin) : 0.0f);
			const fantomes::Trajet& tr = nt >= 0 && g_tours.tour(nt).pret() ? g_tours.tour(nt) : g_trajet;
			float fr = 0.0f, prog = 0.0f;
			bool grille = false; int etat = 0;
			if (e == course::Course::GRILLE) { fr = g_trajet.depuisLigne(g_pointDepart.posee ? g_pointDepart.pos : g_posPiste); prog = fr - 1.0f; grille = true; }
			else {
				const float attente = course::DECALAGE_PLACE * std::max(0, p.grille - 1) + course::LANCEMENT;
				if (!fantomes::localiser(tr, t, p.debut, attente, p.cumul, p.tours, g_course.nbTours(), g_course.arrete(), g_fracDepart, fr, prog, p.rythme, i, &etat)) continue;
				grille = g_course.arrete() && t <= attente;
			}
			float x, y, z, dx, dz; tr.position(fr, x, y, z, dx, dz);
			float dxGrille = 0.0f, dzGrille = 0.0f;   // 3.2 : sur la grille, tournés comme ta moto
			// Sur la grille : côte à côte ; en course : chacun son couloir
			// Sur la grille : côte à côte. En course : chacun sa trajectoire ; arrêté (faute, chute) : sur le côté
			float off = grille || (prog < -0.02f && !g_course.arrete()) ? 1.1f * static_cast<float>((p.grille > 0 ? p.grille : i + 1) - gj) : 0.3f * fantomes::couloir(i) + (g_tours.nombre() > 2 ? 0.35f : 0.6f) * fantomes::ecartLigne(i, fr);
			if (etat != 0) off = (i % 2 ? 2.8f : -2.8f);
			x += dz * off; z -= dx * off;
			if (grille && e == course::Course::GRILLE) {   // la grille : alignée sur la moto du joueur
				// 3.2 : une place de grille fait ~2 m ; les pilotes se rangent des deux côtés de toi
				const int rang = std::abs((p.grille > 0 ? p.grille : i + 1) - gj);
				const int cote = (p.grille > 0 ? p.grille : i + 1) < gj ? -1 : 1;
				const float og = ECART_GRILLE * static_cast<float>((rang + 1) / 2) * (rang % 2 ? cote : -cote);
				const float cg = capMoto(), s = std::sin(cg), c = std::cos(cg);   // 3.2 : une seule rangée, perpendiculaire à ta moto
				x = g_posX + c * og; z = g_posZ - s * og; y = g_posY;
				dxGrille = s; dzGrille = c;
			}
			// Départ arrêté : la grille est souvent à côté du tracé du tour. 3.2 : chacun part de sa place à côté
			// de toi et suit le vrai chemin du départ (celui que tu as roulé de la grille au tracé), puis le tracé.
			bool depart = false; float ddx = 0.0f, ddz = 0.0f;
			if (e == course::Course::EN_COURSE && g_course.arrete() && g_depPose && g_cheminPret && etat == 0 && prog < 0.0f && tr.pret()) {
				const float attente = course::DECALAGE_PLACE * std::max(0, p.grille - 1) + course::LANCEMENT;
				const float sec = std::max(0.0f, t - attente);
				const float fs = std::clamp(g_fracDepart, 0.0f, 1.0f);
				const float k = std::clamp(sec / 3.0f, 0.0f, 1.0f), g = k * (2.0f - k);   // il démarre en 3 s
				float dfr = fr - fs; if (dfr < 0.0f) dfr += 1.0f;
				const float sP = (dfr > 0.9f ? 0.0f : tr.distanceEntre(fs, fr)) * g;     // mètres faits depuis la grille
				// Chemin lu : complet, ramené à la distance du tracé (aucun saut). Chemin en cours (1re fois sur
				// cette grille) : suivi aussi loin que tu l'as roulé, puis le tracé.
				const bool joint = g_chemin.joint(), lu = g_cheminLu && joint;
				const float LJ = g_chemin.longueur(), Dt = lu ? tr.distanceEntre(fs, g_chemin.fJ()) : 0.0f;
				const float echelle = lu && LJ > 1.0f && Dt > 1.0f ? std::clamp(LJ / Dt, 0.5f, 2.0f) : 1.0f;
				const float lim = lu && Dt > 1.0f ? Dt : joint ? LJ : std::max(45.0f, LJ);   // jusqu'où le chemin sert
				const float d = std::min(sP, lim) * echelle;
				const int rang = std::abs((p.grille > 0 ? p.grille : i + 1) - gj), cote = (p.grille > 0 ? p.grille : i + 1) < gj ? -1 : 1;
				const float og = ECART_GRILLE * static_cast<float>((rang + 1) / 2) * (rang % 2 ? cote : -cote) + g_cheminCote;   // même rangement que sur la grille
				const float u0 = std::clamp(d / std::max(1.0f, lim * echelle), 0.0f, 1.0f), u = u0 * u0 * (3.0f - 2.0f * u0);
				const float offT = 0.3f * fantomes::couloir(i) + (g_tours.nombre() > 2 ? 0.35f : 0.6f) * fantomes::ecartLigne(i, fr);
				const float lat = og * (1.0f - u) + (joint ? offT : og) * u;
				float px, py, pz, pdx, pdz; g_chemin.position(d, px, py, pz, pdx, pdz);
				px += pdz * lat; pz -= pdx * lat;
				// au-delà du chemin : le tracé, rejoint en douceur
				const float apres = sP - lim, fond = lu ? 10.0f : 25.0f;
				float w = std::clamp(apres / fond, 0.0f, 1.0f); w = w * w * (3.0f - 2.0f * w);
				if (w < 1.0f) {
					float tx = x, ty = y, tz = z, tdx = dx, tdz = dz;
					if (apres > 0.0f) {
						const float f2 = tr.avancer(fs, sP);
						tr.position(f2, tx, ty, tz, tdx, tdz); tx += tdz * offT; tz -= tdx * offT;
					}
					x = px + (tx - px) * w; y = py + (ty - py) * w; z = pz + (tz - pz) * w;
					ddx = pdx + (tdx - pdx) * w; ddz = pdz + (tdz - pdz) * w;
					const float nd = std::sqrt(ddx * ddx + ddz * ddz); if (nd > 1e-3f) { ddx /= nd; ddz /= nd; } else { ddx = pdx; ddz = pdz; }
					depart = true;
				}
			}
			Fantome& o = f[n];
			o.i = i; o.etat = etat; o.vitesse = etat ? 0.0f : 1.0f;
			o.face = grille || depart ? 1.0f : std::cos(std::atan2(dx, dz) - g_cap);   // 1 = il roule dans le même sens que toi, -1 = il vient vers toi
			if (etat == 0 && !grille && g_capConnu) {   // 3.1 : il ne te traverse pas : tout près de toi, il s'écarte (1,4 m)
				const float s = std::sin(g_cap), c = std::cos(g_cap), rx = x - g_posX, rz = z - g_posZ;
				const float av = rx * s + rz * c, lw = rx * c - rz * s;
				if (std::fabs(av) < 3.5f && std::fabs(lw) < 1.4f) {
					const float pousse = ((lw < 0.0f ? -1.4f : 1.4f) - lw) * (1.0f - std::fabs(av) / 3.5f);
					x += c * pousse; z -= s * pousse;
				}
			}
			{   // penché dans les virages, sens de la piste, taille réelle (aussi pour la 3D)
				float x1, y1, z1, dx1, dz1, x2, y2, z2, dx2, dz2;
				tr.position(fr - 0.004f, x1, y1, z1, dx1, dz1); tr.position(fr + 0.004f, x2, y2, z2, dx2, dz2);
				float vire = dx2 * dz1 - dz2 * dx1; if (g_cfg.fantomesMiroir) vire = -vire;
				o.lean = etat || grille || depart ? 0.0f : std::clamp(vire * 2.5f, -0.45f, 0.45f);   // 3.2 : droit sur la grille
				o.hm = 1.75f * g_cfg.fantomesTaille / 100.0f * (0.96f + 0.02f * static_cast<float>(i % 5));   // hauteur en mètres (3D)
				o.dx = depart ? ddx : (dxGrille != 0.0f || dzGrille != 0.0f) ? dxGrille : dx; o.dz = depart ? ddz : (dxGrille != 0.0f || dzGrille != 0.0f) ? dzGrille : dz;
			}
			o.wx = x; o.wy = y; o.wz = z;
			// écart en temps : progression (tours) convertie avec le tour de référence
			const float dp = (std::floor(prog) + g_trajet.tempsA(prog - std::floor(prog))) - (std::floor(progJ) + g_trajet.tempsA(progJ - std::floor(progJ)));
			o.ecart = dp * g_trajet.tourRef();
			o.grilleOuDepart = grille || depart;
			++n;
		}
		// 3.2 : deux pilotes au même endroit s'écartent (pas sur la grille ni au départ : ils y sont déjà alignés)
		{
			static float sx[course::MAX_PILOTES], sz[course::MAX_PILOTES], sdx[course::MAX_PILOTES], sdz[course::MAX_PILOTES]; static int sa[course::MAX_PILOTES];
			const int m = std::min(n, course::MAX_PILOTES);
			for (int k = 0; k < m; ++k) { sx[k] = f[k].wx; sz[k] = f[k].wz; sdx[k] = f[k].dx; sdz[k] = f[k].dz; sa[k] = f[k].etat == 0 && !f[k].grilleOuDepart; }
			fantomes::separer(sx, sz, sdx, sdz, sa, m);
			for (int k = 0; k < m; ++k) { f[k].wx = sx[k]; f[k].wz = sz[k]; }
		}
		for (int k = 0; k < n; ++k) {   // vue : place sur l'écran et par rapport à ta moto
			Fantome& o = f[k];
			const float x = o.wx, y = o.wy, z = o.wz;
			float sxb, syb, pr, sxt, syt, pr2;
			float latM, profM, hM; fantomes::versCamera(moto, x, y, z, latM, profM, hM);
			o.lat = latM; o.profMoto = profM;
			o.prof = -1.0f;
			if (fantomes::projeter(cam, x, y - 0.55f, z, sxb, syb, pr) && fantomes::projeter(cam, x, y + 1.2f, z, sxt, syt, pr2)) {
				o.prof = pr; o.sx = sxb; o.sy = syb - 0.008f * g_cfg.fantomesHaut; o.h = (syb - syt) * g_cfg.fantomesTaille / 100.0f * (0.96f + 0.02f * static_cast<float>(o.i % 5));
			}
		}
		return n;
	}
	void dessinerFantomes()
	{
		g_alerteGauche = g_alerteDroite = false;
		if (!fantomesActifs()) {
#ifdef _WIN32
			if (rgl::installe()) rgl::publier(false, g_posX, g_posY, g_posZ, nullptr, 0);
#endif
			return;
		}
		const bool casque = g_cfg.fantomesVue == 1;
		fantomes::Camera cam = casque ? fantomes::cameraCasque(g_posX, g_posY, g_posZ, g_cap) : fantomes::cameraDerriere(g_posX, g_posY, g_posZ, g_cap);
		fantomes::Camera moto; moto.x = g_posX; moto.y = g_posY; moto.z = g_posZ; moto.cap = g_cap;
		cam.miroir = moto.miroir = g_cfg.fantomesMiroir;
		static Fantome f[course::MAX_PILOTES];
		const int n = placerFantomes(f, course::MAX_PILOTES, cam, moto);
		// Alertes : un pilote à moins de 3 m devant / derrière et sur le côté
		for (int k = 0; k < n; ++k)
			if (f[k].etat == 0 && std::fabs(f[k].profMoto) < 3.0f && std::fabs(f[k].lat) < 4.0f && std::fabs(f[k].lat) > 0.3f) (f[k].lat < 0.0f ? g_alerteGauche : g_alerteDroite) = true;
		// 3.1 (test) : vraie caméra du jeu et dessin dans la 3D (caché par le décor)
		bool en3d = false;
#ifdef _WIN32
		static bool s_essai3d = false;
		if (g_cfg.fantomes && g_cfg.fantomes3d && !s_essai3d) {
			s_essai3d = true;
			char img[MAX_PATH]; dossierDuPlugin(img, sizeof(img));
			strncat_s(img, sizeof(img), "\\mxb_engine_damage_data\\icons\\rider-ghost.tga", _TRUNCATE);
			if (rgl::installer(img, [](const char* m) { journal("%s", m); })) {   // 3.2 : modèle 3D (moto du joueur si elle est là)
				char mo[MAX_PATH]; dossierDuPlugin(mo, sizeof(mo));
				strncat_s(mo, sizeof(mo), "\\mxb_engine_damage_data\\fantome\\moto.txt", _TRUNCATE);
				rgl::chargerModele(mo);
			}
		}
		if (rgl::installe()) {
			float V[16], P[16]; int var = 0; unsigned long long age = 0;
			const bool cam = g_cfg.fantomes3d && rgl::camera(V, P, var, age) && age < 400;
			rgl::Fantome g3[rgl::MAX]; int n3 = 0;
			if (cam && g_cfg.fantomes) {
				en3d = true;
				// 3.2 : le modèle 3D est caché par le décor comme une vraie moto : on le voit de bien plus loin que l'image
				const float dmax = rgl::modele3d() ? std::max(static_cast<float>(g_cfg.fantomesDist), 150.0f) : static_cast<float>(g_cfg.fantomesDist);
				const float dEtiquette = static_cast<float>(g_cfg.fantomesDist) * 0.7f;
				for (int k = 0; k < n && n3 < rgl::MAX; ++k) {
					Fantome& o = f[k];
					float sx, sy, pr;
					if (!fantomes::projeterGl(V, P, var, o.wx, o.wy, o.wz, sx, sy, pr) || pr > dmax || pr < 0.5f || (!rgl::modele3d() && o.face <= 0.26f && o.etat != 2)) { o.prof = -1.0f; continue; }   // 3.2 : le modèle 3D se voit sous tous les angles
					const float a = 0.92f * std::clamp((dmax - pr) / 12.0f, 0.0f, 1.0f);
					rgl::Fantome& g = g3[n3++];
					g.x = o.wx; g.y = o.wy - 0.55f + 0.08f * g_cfg.fantomesHaut; g.z = o.wz; g.h = o.hm;
					g.dx = o.dx; g.dz = o.dz; g.vitesse = o.vitesse; g.graine = o.i;   // 3.1 : ombre au sol et terre projetée
					g.lean = o.etat == 2 ? (o.i % 2 ? 1.35f : -1.35f) : o.lean; g.couleur = avecAlpha(rgl::modele3d() ? couleurPilote(o.i) : teinteLegere(couleurPilote(o.i)), a);   // 3.2 : les couleurs de l'image restent visibles ; vraie couleur sur le modèle 3D
					// numéro dans le dos (de près)
					float nx, ny, np;
					if (o.etat != 2 && pr < 22.0f && fantomes::projeterGl(V, P, var, o.wx, o.wy - 0.55f + o.hm * 0.62f, o.wz, nx, ny, np)) {
						char nb[8]; snprintf(nb, sizeof(nb), "%d", numeroPilote(o.i));
						texte(nb, nx, ny, std::clamp(0.55f / std::max(pr, 1.0f), 0.010f, 0.045f), 1, avecAlpha(0xFF181818, a), POLICE_GRASSE);
					}
					// étiquette au-dessus de la tête, à la vraie place
					float tx, ty, tp;
					if (pr < std::max(dEtiquette, 20.0f) && fantomes::projeterGl(V, P, var, o.wx, o.wy - 0.55f + o.hm * 1.12f, o.wz, tx, ty, tp)) {
						char b[64];
						if (o.etat == 2) snprintf(b, sizeof(b), "#%d %s  %s", numeroPilote(o.i), g_course.pilote(o.i).nom, L("CHUTE", "CRASH"));
						else snprintf(b, sizeof(b), "#%d %s  %+.1f s", numeroPilote(o.i), g_course.pilote(o.i).nom, o.ecart);
						const float fs = std::clamp(0.30f / std::max(pr, 1.0f), 0.011f, 0.018f);
						texte(b, tx, ty - fs, fs, 1, avecAlpha(0xFFFFFFFF, std::min(1.0f, a + 0.1f)), POLICE_GRASSE);
					}
				}
			}
			rgl::publier(g_cfg.fantomes != 0 && g_cfg.fantomes3d != 0, g_posX, g_posY, g_posZ, g3, en3d ? n3 : 0);
			static ULONGLONG s_diag = 0; static int s_nDiag = 0;
			if (!cam && g_cfg.fantomes3d && s_nDiag < 8 && GetTickCount64() > s_diag) {   // caméra pas trouvée : ce que le jeu appelle
				if (s_diag) { char d[400]; rgl::diagnostic(d, sizeof(d)); journal("%s (joueur %.1f %.1f %.1f)", d, g_posX, g_posY, g_posZ); ++s_nDiag; }
				s_diag = GetTickCount64() + 10000;
			}
		}
#endif
		if (g_cfg.fantomes && !en3d) {
			const float dmax = static_cast<float>(g_cfg.fantomesDist), dmin = casque ? 1.5f : 4.6f;
			int ordre[course::MAX_PILOTES], m = 0;
			// L'image montre un pilote de dos : on ne le dessine que s'il roule à peu près dans ton sens (± 75°)
			for (int k = 0; k < n; ++k) if (f[k].prof > dmin && f[k].prof < dmax && f[k].h > 0.004f && f[k].sx > -0.2f && f[k].sx < 1.2f && (f[k].face > 0.26f || f[k].etat == 2)) ordre[m++] = k;
			std::sort(ordre, ordre + m, [&](int a, int b) { return f[a].prof > f[b].prof; });   // du plus loin au plus près
			float etiq[course::MAX_PILOTES][4]; int ne = 0;   // étiquettes déjà placées (pas de chevauchement)
			for (int j = m - 1; j >= 0; --j) {   // du plus près au plus loin : les plus proches gardent leur étiquette
				Fantome& o = f[ordre[j]];
				o.alpha = 0.0f;
				if (o.h <= 0.03f || o.prof >= dmax * 0.8f) continue;
				const float fs = std::clamp(0.35f * o.h, 0.012f, 0.018f), l = 0.0105f * fs / TAILLE_POLICE * 14.0f, y0 = o.sy - o.h * 1.04f - 1.3f * fs;
				bool libre = true;
				for (int k = 0; k < ne && libre; ++k) libre = o.sx + l / 2 < etiq[k][0] || o.sx - l / 2 > etiq[k][1] || y0 + fs < etiq[k][2] || y0 > etiq[k][3];
				if (libre && ne < course::MAX_PILOTES) { etiq[ne][0] = o.sx - l / 2; etiq[ne][1] = o.sx + l / 2; etiq[ne][2] = y0; etiq[ne][3] = y0 + fs; ++ne; o.alpha = 1.0f; }
			}
			for (int j = 0; j < m; ++j) {
				const Fantome& o = f[ordre[j]];
				float a = 0.85f * std::clamp((dmax - o.prof) / 12.0f, 0.0f, 1.0f);
				// Derrière ton pilote (vue derrière la moto) : presque effacé, il serait caché
				if (!casque && std::fabs(o.sx - 0.5f) < 0.045f && o.sy > 0.47f) a *= 0.35f;
				if (a < 0.02f) continue;
				// ombre au sol
				const float lo = (o.etat == 2 ? 0.9f : 0.32f) * o.h, ho = 0.05f * o.h;
				rectangle(o.sx - lo / 2.0f * 9.0f / 16.0f, o.sy - ho / 2.0f, lo * 9.0f / 16.0f, ho, avecAlpha(0xFF000000, 0.35f * a), SPR_FUMEE);
				if (o.etat == 2) {   // chute : le pilote et la moto au sol
					quadFantome(o.sx - 0.22f * o.h * 9.0f / 16.0f, o.sy, o.h * 0.9f, (o.i % 2 ? 1.35f : -1.35f), avecAlpha(couleurPilote(o.i), a));
					continue;
				}
				if (o.vitesse > 0.5f && o.h > 0.02f) {   // terre projetée par la roue arrière
					const float tt = static_cast<float>(GetTickCount64() % 100000ULL) / 1000.0f;
					for (int k = 0; k < 3; ++k) {
						const float ph = std::fmod(tt * 2.2f + k * 0.33f + o.i * 0.17f, 1.0f);
						const float s = o.h * (0.12f + 0.22f * ph);
						const float dx = (k - 1) * 0.10f * o.h * 9.0f / 16.0f * (0.5f + ph);
						rectangle(o.sx + dx - s * 9.0f / 32.0f, o.sy - 0.05f * o.h - 0.12f * o.h * ph - s / 2.0f, s * 9.0f / 16.0f, s, avecAlpha(0xFF4A6A8A, 0.32f * a * (1.0f - ph)), SPR_FUMEE);
					}
				}
				quadFantome(o.sx, o.sy + 0.02f * o.h, o.h * 1.04f, o.lean, avecAlpha(couleurPilote(o.i), a));
				if (o.h > 0.09f) {   // numéro dans le dos
					char nb[8]; snprintf(nb, sizeof(nb), "%d", numeroPilote(o.i));
					texte(nb, o.sx + std::sin(o.lean) * 0.66f * o.h * 9.0f / 16.0f, o.sy - 0.70f * o.h, 0.13f * o.h, 1, avecAlpha(0xFF181818, a), POLICE_GRASSE);
				}
				if (o.alpha > 0.5f) {   // étiquette gardée (pas de chevauchement)
					char b[64];
					if (o.etat == 2) snprintf(b, sizeof(b), "#%d %s  %s", numeroPilote(o.i), g_course.pilote(o.i).nom, L("CHUTE", "CRASH"));
					else snprintf(b, sizeof(b), "#%d %s  %+.1f s", numeroPilote(o.i), g_course.pilote(o.i).nom, o.ecart);
					const float fs = std::clamp(0.35f * o.h, 0.012f, 0.018f);
					texte(b, o.sx, o.sy - o.h * 1.04f - 1.3f * fs, fs, 1, avecAlpha(0xFFFFFFFF, std::min(1.0f, a + 0.1f)), POLICE_GRASSE);
				}
			}
		}
		if (g_cfg.radar && !g_menuOuvert) {   // radar : vu de dessus, devant = en haut
			const float r = 0.085f, cx = 0.012f + r * 9.0f / 16.0f + 0.006f, cy = 0.33f, portee = 50.0f;
			rectangle(cx - (r + 0.008f) * 9.0f / 16.0f, cy - r - 0.032f, 2.0f * (r + 0.008f) * 9.0f / 16.0f, 2.0f * r + 0.06f, avecAlpha(FOND_UI, 0.78f));
			rectangle(cx - (r + 0.008f) * 9.0f / 16.0f, cy - r - 0.032f, 2.0f * (r + 0.008f) * 9.0f / 16.0f, 0.003f, ACCENT);
			char b[48]; snprintf(b, sizeof(b), "RADAR  P%d / %d", g_course.place(), g_course.nbPilotes() + 1);
			texte(b, cx, cy - r - 0.026f, TAILLE_POLICE * 0.8f, 1, PRIMAIRE, POLICE_GRASSE);
			rectangle(cx - 0.0005f, cy - r, 0.001f, 2.0f * r, avecAlpha(0xFFFFFFFF, 0.15f));
			rectangle(cx - r * 9.0f / 16.0f, cy - 0.0005f, 2.0f * r * 9.0f / 16.0f, 0.001f, avecAlpha(0xFFFFFFFF, 0.15f));
			int devant = 0, derriere = 0;
			for (int k = 0; k < n; ++k) {
				(f[k].ecart > 0.0f ? devant : derriere)++;
				const float d = std::sqrt(f[k].lat * f[k].lat + f[k].profMoto * f[k].profMoto);
				if (d > portee) continue;
				const float px = cx + f[k].lat / portee * r * 9.0f / 16.0f, py = cy - f[k].profMoto / portee * r, s = 0.011f;
				rectangle(px - s * 9.0f / 32.0f, py - s / 2.0f, s * 9.0f / 16.0f, s, f[k].etat == 2 ? NEGATIF : f[k].profMoto > 0.0f ? 0xFFFFD080 : 0xFFE0E0E0, SPR_FUMEE);
				char nb[8]; snprintf(nb, sizeof(nb), "%d", numeroPilote(f[k].i));
				texte(nb, px + 0.006f, py - 0.008f, TAILLE_POLICE * 0.6f, 0, avecAlpha(0xFFFFFFFF, 0.8f));
			}
			rectangle(cx - 0.007f * 9.0f / 16.0f, cy - 0.007f, 0.014f * 9.0f / 16.0f, 0.014f, ACCENT, SPR_FUMEE);
			snprintf(b, sizeof(b), L("devant %d  derrière %d", "ahead %d  behind %d"), devant, derriere);
			texte(b, cx, cy + r + 0.006f, TAILLE_POLICE * 0.7f, 1, SECONDAIRE);
		}
		static ULONGLONG s_sonAlerte = 0; static bool s_avant = false;
		const bool alerte = g_alerteGauche || g_alerteDroite;
		if (alerte && !s_avant && g_cfg.alerteCote && GetTickCount64() > s_sonAlerte) { jouerSon(SON_ALERTE); s_sonAlerte = GetTickCount64() + 4000; }
		s_avant = alerte;
		if ((g_alerteGauche || g_alerteDroite) && !g_menuOuvert && g_cfg.alerteCote) {
			const char* m = g_alerteGauche && g_alerteDroite ? L("PILOTES DES DEUX CÔTÉS", "RIDERS ON BOTH SIDES") : g_alerteGauche ? L("PILOTE À GAUCHE", "RIDER ON YOUR LEFT") : L("PILOTE À DROITE", "RIDER ON YOUR RIGHT");
			const float l = 0.16f, x = g_alerteGauche && !g_alerteDroite ? 0.30f - l / 2.0f : g_alerteDroite && !g_alerteGauche ? 0.70f - l / 2.0f : 0.5f - l / 2.0f;
			rectangle(x, 0.20f, l, 0.034f, avecAlpha(FOND_UI, 0.85f));
			rectangle(x, 0.231f, l, 0.003f, ATTENTION);
			texte(m, x + l / 2.0f, 0.206f, TAILLE_POLICE, 1, ATTENTION, POLICE_GRASSE);
		}
	}
	void dessinerCourseVirtuelle()
	{
		const float fs = TAILLE_POLICE, hl = 0.92f * MENU_LIGNE, l = 0.25f;
		const float x = 0.5f - l / 2.0f, y = 0.012f, h = 4.0f * hl + 0.012f;
		rectangle(x, y, l, h, avecAlpha(FOND_UI, 0.85f));
		rectangle(x, y, l, 0.003f, ACCENT);
		char a[64], b[32];
		float yy = y + 0.006f;
		snprintf(a, sizeof(a), L("Tour %d/%d", "Lap %d/%d"), g_course.tourJoueur(), g_course.nbTours());
		texte(a, x + MENU_PAD, yy, fs, 0, SECONDAIRE);
		snprintf(b, sizeof(b), "P%d / %d", g_course.place(), g_course.nbPilotes() + 1);
		texte(b, x + l - MENU_PAD, yy, 1.15f * fs, 2, ACCENT, POLICE_GRASSE);
		yy += hl;
		float e = 0.0f;
		const int d = g_course.devant(&e);
		if (d >= 0) { texte(g_course.pilote(d).nom, x + MENU_PAD, yy, fs, 0, PRIMAIRE); snprintf(b, sizeof(b), "+%.1f s", e); texte(b, x + l - MENU_PAD, yy, fs, 2, ATTENTION); }
		else texte(L("En tête", "Leading"), x + MENU_PAD, yy, fs, 0, POSITIF);
		yy += hl;
		tempsCourse(g_course.horloge(), b, sizeof(b));
		texte(L("Toi", "You"), x + MENU_PAD, yy, fs, 0, ACCENT, POLICE_GRASSE); texte(b, x + l - MENU_PAD, yy, fs, 2, ACCENT);
		yy += hl;
		const int r = g_course.derriere(&e);
		if (r >= 0) { texte(g_course.pilote(r).nom, x + MENU_PAD, yy, fs, 0, PRIMAIRE); snprintf(b, sizeof(b), "-%.1f s", e); texte(b, x + l - MENU_PAD, yy, fs, 2, POSITIF); }
	}
	// Classement à l'arrivée (25 s)
	void dessinerClassementCourse()
	{
		const int montres = std::min(g_nbClassementCourse, 12);
		const float fs = TAILLE_POLICE, hl = 0.92f * MENU_LIGNE, l = 0.30f;
		const bool suite = g_champ.enCours() && g_cal.pistes;   // 3.1 : où se court la manche suivante
		const float x = 0.5f - l / 2.0f, y = 0.12f, h = 2.0f * HAUTEUR_LIGNE + (montres + (suite ? 3 : 2)) * hl + 0.012f;
		rectangle(x, y, l, h, avecAlpha(FOND_UI, 0.92f));
		rectangle(x, y, l, 0.003f, ACCENT);
		texte(L("Classement de la course", "Race results"), 0.5f, y + (2.0f * HAUTEUR_LIGNE - 1.5f * fs) / 2.0f, 1.5f * fs, 1, PRIMAIRE, POLICE_TITRE);
		float yy = y + 2.0f * HAUTEUR_LIGNE;
		char a[48], b[24];
		bool joueurMontre = false;
		for (int i = 0; i < g_nbClassementCourse; ++i) {
			const course::Ligne& c = g_classementCourse[i];
			if (i >= montres - 1 && !c.joueur && !(i < montres && joueurMontre)) continue;
			if (i >= montres && !c.joueur) continue;
			joueurMontre = joueurMontre || c.joueur;
			snprintf(a, sizeof(a), c.remplacant ? L("%2d. %s (remplaçant)", "%2d. %s (fill-in)") : "%2d. %s", c.place, c.joueur ? L("Toi", "You") : c.nom);
			if (c.abandon) snprintf(b, sizeof(b), "%s", c.blessure > 0 ? L("Abandon, blessé", "DNF, injured") : L("Abandon", "DNF"));   // 3.2
			else tempsCourse(c.temps, b, sizeof(b));
			const unsigned long col = c.joueur ? ACCENT : c.abandon ? MUET : PRIMAIRE;
			texte(a, x + MENU_PAD, yy, fs, 0, col, c.joueur ? POLICE_GRASSE : POLICE_NORMALE);
			texte(b, x + l - MENU_PAD, yy, fs, 2, col);
			yy += hl;
		}
		yy += 0.5f * hl;
		if (g_primeCourse > 0) snprintf(a, sizeof(a), L("Prime : +%d cr", "Prize: +%d cr"), g_primeCourse);
		else snprintf(a, sizeof(a), "%s", g_cfg.economie ? L("Pas de prime", "No prize") : L("Économie désactivée", "Economy off"));
		texte(a, 0.5f, yy, fs, 1, g_primeCourse > 0 ? POSITIF : SECONDAIRE);
		if (suite) {
			yy += hl;
			const char* p = g_cal.pour(g_champ.courue);
			char c[96]; snprintf(c, sizeof(c), L("Manche %d : %.40s", "Round %d: %.40s"), g_champ.courue + 1, p[0] ? p : L("N'importe laquelle", "Any track"));
			const float fc = std::min(fs, fs * (l - 2 * MENU_PAD) / (std::max<size_t>(1, strlen(c)) * LARGEUR_CAR));
			texte(c, 0.5f, yy, fc, 1, ACCENT, POLICE_GRASSE);
		}
	}

	void journalBilan(const char* titre)
	{
		const Bilan& b = g_bilan;
		journal("%s : %.0f s, %.1f km | usure moteur +%.1f %%, freins +%.1f %%, embrayage +%.1f %% | "
		        "réceptions dures %d (max %.2f m/s), crevaisons %d, chutes %d | rupteur %.0f s, surrégimes %d, "
		        "freins chauds %.0f s, patinage %.0f s | minima gaz %.0f %%, frein avant %.0f %%",
		        titre, b.temps, b.distance / 1000.0f, b.usureMoteur, b.usureFreins, b.usureEmbrayage, b.receptionsDures,
		        b.chocMax, b.crevaisons, b.chutes, b.tempsRupteur, b.surregimes, b.tempsFreinsChauds, b.tempsPatinage,
		        100.0f * b.gazMinimum, 100.0f * b.freinMinimum);
	}
}

// ============================================================================
// Fonction lue par la manette virtuelle (mxb_casse.dli)
// ============================================================================
// 2.1 : boutons de la manette (wButtons XInput), envoyés par mxb_engine_damage.dli.
// Retourne les boutons à cacher au jeu : celui du tear-off, s'il est choisi.
extern "C" __declspec(dllexport) unsigned int MxbCasse_Boutons(unsigned int _uiBoutons)
{
	g_boutonsManette.store(_uiBoutons);
	if (!g_cfg.actif || g_cfg.lunettes == 0) return 0;
	if (!effetsActifs()) return 0;   // 3.0 : en ligne (par défaut), le bouton tear-off n'est pas caché au jeu
	return MASQUES_MANETTE[std::clamp(g_cfg.boutonLunettes, 0, NB_BOUTONS_MANETTE - 1)];
}

extern "C" __declspec(dllexport) int MxbCasse_LireEtat2(EtatCasse2* _psEtat)
{
	if (!_psEtat) return 0;
	g_derniereLectureManette = GetTickCount64();
	AcquireSRWLockShared(&g_verrou);
	*_psEtat = g_etatPublie;
	const ULONGLONG age = GetTickCount64() - g_horodatage;
	ReleaseSRWLockShared(&g_verrou);
	if (age > 300) {   // pause, menus : rien ne s'applique, rien ne vibre
		_psEtat->base.actif = 0;
		_psEtat->vibrationGauche = _psEtat->vibrationDroite = 0.0f;
		return 0;
	}
	return _psEtat->base.actif ? 1 : 0;
}

// Version 1, pour une ancienne manette (mxb_casse.dli)
extern "C" __declspec(dllexport) int MxbCasse_LireEtat(EtatCasse* _psEtat)
{
	if (!_psEtat) return 0;
	EtatCasse2 e{};
	const int r = MxbCasse_LireEtat2(&e);
	*_psEtat = e.base;
	return r;
}

// ============================================================================
// Fonctions obligatoires
// ============================================================================
char* GetModID()
{
	static char id[] = "mxbikes";
	return id;
}

int GetModDataVersion() { return 8; }
int GetInterfaceVersion() { return 9; }

int Startup(char* _szSavePath)
{
	try {
		if (_szSavePath) snprintf(g_dossier, sizeof(g_dossier), "%s", _szSavePath);
		char chemin[MAX_PATH];
		snprintf(chemin, sizeof(chemin), "%s\\" NOM_PLUGIN ".log", g_dossier);
		fopen_s(&g_log, chemin, "w");
		journal("MXB Race Team (ex Engine & Tyre Damage) " VERSION_MOD " (cross6200) démarré");
		protegerSauvegardes();   // 3.0 RC7 : avant toute lecture
		g_modele = ModeleDegats(static_cast<uint32_t>(GetTickCount64()));
		chargerReglages();
		chargerPortefeuille();
		ecrireResumeMenu();   // 3.1 : le panneau de l'écran SINGLEPLAYER est à jour dès le lancement
		journal("Économie %s : %d crédits", g_cfg.economie ? "activée" : "désactivée", g_credits);
		chargerPilote();   // 3.0 RC7
		chargerSons();
		ouvrirPont();
		cheminIni(chemin, sizeof(chemin));
		MENU_X = std::clamp(lireFloat("menu", "x", MENU_X, chemin), 0.0f, 1.0f - MENU_L);
		chargerFavoris(chemin);   // 3.1
		MENU_Y = std::clamp(lireFloat("menu", "y", MENU_Y, chemin), 0.0f, std::max(0.0f, 1.0f - hauteurMenu()));
		// SetupPilot MX : son propre dossier de données (suspension_lab), comme avant la fusion
		Lab_Startup(_szSavePath);
		Lab_SetLangue(g_langue);
		journal("SetupPilot MX intégré (%d lignes de menu)", Lab_MenuCount());
#ifdef _WIN32
		if (g_cfg.coach && g_cfg.coachVoix) { voix::demarrer(langueVoix()); voix::volume(g_cfg.coachVolume); }   // 3.2 : voix prête tout de suite
#endif
		if (Lab_MenuCount() != NB_SUSP) journal("ATTENTION : SetupPilot a %d lignes, le menu en attend %d", Lab_MenuCount(), NB_SUSP);
		return 0;   // télémétrie à 100 Hz
	} catch (...) {
		return -1;
	}
}

void Shutdown()
{
	try {
		publier(1.0f, 0.0f, 0);
		PlaySoundA(nullptr, nullptr, 0);
		sauverMoto();
		sauverPilote();   // 3.0 RC7
		Lab_Shutdown();
#ifdef _WIN32
		voix::arreter();   // 3.2
		mrp3::fermer();    // 3.2 : bloc des pilotes pour MXBMRP3
#endif
		fermerPont();
		ini_groupe::arreter();   // 3.1 : finir les écritures en arrière-plan avant de quitter
		journal("Arrêt");
		if (g_log) { fclose(g_log); g_log = nullptr; }
	} catch (...) {}
}

// ============================================================================
// Événements
// ============================================================================
int g_seanceJeu = -1, g_seanceAnnoncee = -1;   // 3.2 : séance du jeu hors course (essais, qualif…)
void EventInit(void* _pData, int _iDataSize)
{
	Lab_EventInit(_pData, _iDataSize);
	try {
		if (g_motoConnue) sauverMoto();
		g_event = SPluginsBikeEvent_t{};
		if (_pData && _iDataSize > 0)
			memcpy(&g_event, _pData, std::min(static_cast<size_t>(_iDataSize), sizeof(g_event)));
#ifdef _WIN32
			mrp3::nouvelleGeneration();   // 3.2 : nouvelle épreuve, MXBMRP3 repart de zéro
#endif
		g_event.m_szServerName[sizeof(g_event.m_szServerName) - 1] = 0;
		// 3.0 : un nom de serveur = session en ligne (même seul sur le serveur)
		g_surServeur = _pData && _iDataSize >= static_cast<int>(sizeof(g_event)) && g_event.m_szServerName[0] != 0;
		journal("Épreuve %s%s", g_surServeur.load() ? "en ligne : " : "hors ligne", g_surServeur.load() ? g_event.m_szServerName : "");
		if (g_surServeur.load() && g_cfg.effetsCommandes && !g_cfg.effetsEnLigne) {
			g_avertiEnLigne = true;
			afficherMessage(L("EN LIGNE : CASSE AFFICHÉE SEULEMENT", "ONLINE: DAMAGE SHOWN ONLY"), ATTENTION, 4000);
		}
		g_event.m_szBikeID[sizeof(g_event.m_szBikeID) - 1] = 0;
		g_event.m_szBikeName[sizeof(g_event.m_szBikeName) - 1] = 0;
		g_event.m_szCategory[sizeof(g_event.m_szCategory) - 1] = 0;
		g_event.m_szTrackName[sizeof(g_event.m_szTrackName) - 1] = 0;
		journal("Moto : %s (%s) | piste : %s | rupteur %d tr/min | alarme temp. %.0f °C",
			g_event.m_szBikeName, g_event.m_szCategory, g_event.m_szTrackName, g_event.m_iLimiter, g_event.m_afEngineTemperatureAlarm[1]);
		g_typeDetecte = devinerTypeMoteur(g_event.m_szCategory, g_event.m_szBikeName);
		g_cylindree = devinerCylindree(g_event.m_szCategory, g_event.m_szBikeName);   // Bêta 3.3
		journal("Cylindrée devinée : %d cm3 (0 = inconnue)", g_cylindree);
		{	// 3.0 RC6 : terrain de la piste
			g_event.m_szTrackID[sizeof(g_event.m_szTrackID) - 1] = 0;
			char chemin[MAX_PATH], cle[128]; cheminIni(chemin, sizeof(chemin)); clePiste(cle, sizeof(cle));
			g_terrainChoix = std::clamp(int(GetPrivateProfileIntA("terrains", cle, 0, chemin)), 0, int(NB_TERRAINS));
			majTerrain();
			journal("Terrain : %s (%s)", NOMS_TERRAINS[0][g_terrain], g_terrainChoix ? "choisi" : "deviné d'après le nom");
			if (g_coursePause) abandonCourseVirtuelle();   // 3.1 : autre épreuve : la course en pause est perdue
			{   // 3.1 : options de course, que le panneau du jeu (MXB Race Team Menu) peut changer
				char ci[MAX_PATH]; cheminIni(ci, sizeof(ci));
				g_cfg.courseVirtuelle = GetPrivateProfileIntA("course", "active", g_cfg.courseVirtuelle, ci) != 0;
				g_cfg.courseQualif = GetPrivateProfileIntA("course", "qualif", g_cfg.courseQualif, ci) != 0;
				g_cfg.courseDepart = GetPrivateProfileIntA("course", "depart", g_cfg.courseDepart, ci) ? 1 : 0;
			}
			chargerMeilleurTour();   // 3.1 : pilotes virtuels
			chargerZone();           // 3.1 : zone de réparation
			chargerTrajet();         // 3.1 : fantômes
			listerPistes();          // 3.1 : calendrier du championnat
			g_grilleJeu = false; g_sessionCourse = -1; g_sessionTours = 0; g_sessionDuree = 0; g_lignesMaison = false;   // 3.2
			if (g_surServeur.load() && g_nbAutresPilotes.load() == 0 && g_cfg.actif) {   // 3.2 : partie hébergée seul
				char ent[80], sous[160]; g_courseCompte = true;
				char cleP[128]; clePiste(cleP, sizeof(cleP));
				if (CALENDRIER && g_champ.enCours() && !g_cal.accepte(g_champ.courue, cleP)) g_courseCompte = false;
				enteteManche(ent, sizeof(ent));
				const float ref = g_meilleurTour > 5.0f ? g_meilleurTour : (g_trajet.pret() ? g_trajet.tourRef() : 0.0f);
				if (ref > 5.0f && g_seanceJeu >= 1 && g_seanceJeu <= 5) {   // 3.2 : on arrive en essais
					g_seanceAnnoncee = g_seanceJeu;
					snprintf(sous, sizeof(sous), L("%s  ·  ESSAIS : les pilotes virtuels arrivent à la Course 1 du jeu", "%s  ·  PRACTICE: the virtual riders join at the game's Race 1"), ent);
				} else if (ref > 5.0f) snprintf(sous, sizeof(sous), L("%s  ·  les pilotes virtuels courent avec toi dès la grille du jeu", "%s  ·  the virtual riders race with you from the game's gate"), ent);
				else snprintf(sous, sizeof(sous), L("%s  ·  fais un tour en essais, puis la course", "%s  ·  do one practice lap, then the race"), ent);
				afficherTitre(g_champ.enCours() && g_courseCompte ? L("CHAMPIONNAT", "CHAMPIONSHIP") : L("COURSE HÉBERGÉE", "HOSTED RACE"), sous, ACCENT, 9000);
				journal("Partie hébergée seul : course virtuelle sur la grille du jeu (référence %.2f s)", ref);
			}
		}
		chargerMoto();
		ecrireEtatGarage();   // 3.0 RC7 : état des pièces pour le Garage du jeu
		if (g_sauvegardeReparee) {   // 3.0 RC7
			afficherMessage(L("SAUVEGARDE RÉPARÉE (COPIE DE SECOURS)", "SAVE REPAIRED (BACKUP COPY)"), ATTENTION, 6000);
			g_sauvegardeReparee = false;
		}
	} catch (...) {}
}

void EventDeinit()
{
	Lab_EventDeinit();
	try { sauverMoto(); ecrireEtatGarage(); sauverPilote(); sauverTrajet(); g_motoConnue = false; } catch (...) {}
}

void RunInit(void* _pData, int _iDataSize)
{
	g_sortieStand = true;   // 3.1 : le prochain RunStart est une sortie du stand, pas une reprise de pause
	g_debutTourTel = -1.0f; g_enreg.oublierTour(); g_precOk = false;   // 3.1 : fantômes, tour de sortie non enregistré
	Lab_RunInit(_pData, _iDataSize);   // nom du réglage, nouveau test de suspensions
	try {
		// 3.1 (pilote 0.3) : température de l'air de la session -> hydratation
		if (_pData && _iDataSize >= static_cast<int>(sizeof(SPluginsBikeSession_t))) {
			SPluginsBikeSession_t sess; memcpy(&sess, _pData, sizeof(sess));
			g_pilote.fixerTempAir(sess.m_fAirTemperature);
		}
		g_minutesPropresA4 = 0.0;
		g_enPiste = true;
		g_tempsPrecedent = -1.0f;
		g_ageChoc[0] = g_ageChoc[1] = -1.0f; g_chocAttente[0] = g_chocAttente[1] = 0.0f; g_depuisChute = 99.0f;   // 3.8
		g_tempsCarriere = -1.0f;
		{   // 3.0 RC7 : la case du Garage (MXB Garage Info) peut avoir changé « actif » dans le .ini
			char ini[MAX_PATH]; cheminIni(ini, sizeof(ini));
			const int actif = GetPrivateProfileIntA("general", "actif", g_cfg.actif, ini) ? 1 : 0;
			if (actif != g_cfg.actif) {
				g_cfg.actif = actif;
				if (!actif) publier(1.0f, 0.0f, 0);
				journal("Mod %s depuis le Garage", actif ? "activé" : "désactivé");
			}
		}
		// Nouvelle sortie : nouveau bilan
		g_bilan = Bilan{};
		g_modele.remettreCompteurs();
		g_embrayage.remettreCompteurs();
		g_finPanneauBilan = 0;
		g_chocs.nouvellesLunettes();   // 2.1 : lunettes propres à chaque sortie du stand
		traiterDemandeGarage();   // 3.0 RC7 : pièces cochées dans le Garage du jeu
		if (g_entretienChainePrevu) {   // 3.1 : graissage + tension payé en piste
			g_entretienChainePrevu = false;
			if (!g_chaine.cassee()) { g_chaine.entretenir(); afficherMessage(L("CHAÎNE GRAISSÉE ET RETENDUE", "CHAIN OILED AND ADJUSTED"), POSITIF, 2500); }
			journal("Chaîne graissée et retendue au stand");
			sauverPortefeuille();
		} else if (g_cfg.actif && g_cfg.niveauChaine != CHAINE_DESACTIVEE && g_chaine.aEntretenir()) {
			afficherMessage(L("CHAÎNE À GRAISSER / RETENDRE (ATELIER)", "CHAIN NEEDS OIL / ADJUSTING (WORKSHOP)"), ATTENTION, 4000);
		}
		// Économie : au stand, on pose seulement les pièces commandées (achetées)
		if (g_cfg.economie && g_cfg.actif) {
			if (g_commandes) {
				const int pieces = g_commandes;
				g_commandes = 0;
				sauverPortefeuille();
				lancerReparation(pieces, "stand (commande)");
			}
		}
		// Au stand (le mode course y autorise toujours la réparation)
		else if (standRepare() && aReparer()) {
			if (dureeReparationPour(P_TOUT) == 0) {
				terminerReparation("stand");
				afficherMessage(L("RÉPARÉE AU STAND", "REPAIRED IN PITS"), POSITIF, 2500);
			} else {
				reparerMaintenant("stand");
			}
		} else {
			static bool astuceMontree = false;
			if (!astuceMontree) {
				char nom[48], msg[100];
				nomRaccourci(g_cfg.toucheMenu, nom, sizeof(nom));
				snprintf(msg, sizeof(msg), "MENU : %s", nom);  // identique en anglais
				afficherMessage(msg, SECONDAIRE, 6000);
				astuceMontree = true;
			}
		}
	} catch (...) {}
}

void RunDeinit()
{
	Lab_RunDeinit();   // termine le test de suspensions : rapport écrit
	try {
		if (g_bilan.temps > 5.0f) journalBilan("Bilan de la sortie");
		pauseCourseVirtuelle();   // 3.1 : le stand ne fait plus abandonner la course
		sauverTrajet();           // 3.1 : fantômes
		if (g_cfg.actif && g_bilan.temps >= 120.0f && courseAutorisee())   // 3.1 : contrat de sponsor
			primeSponsor(g_sponsor.finSortie(g_bilan.distance / 1000.0f, g_modele.moteurCasse(), g_bilan.crevaisons, g_bilan.chutes,
			                                  g_terrain == TERRAIN_SABLE || g_terrain == TERRAIN_BOUE));
		sauverMoto();
		ecrireEtatGarage();   // 3.0 RC7
		sauverPilote();
		g_enPiste = false; g_enMarche = false; g_menuOuvert = false; g_nbVolutes = 0; g_finPanneauBilan = 0;
		publier(1.0f, 0.0f, 0);
		ecrirePont(g_tempsJeu, 0.0f);
	} catch (...) {}
}

void RunStart()
{
	g_enMarche = true;
	try {	// Bêta 3.3 : entretien préventif au départ, une fois par moto
		int liste[NB_PIECES];
		const int n = piecesAPrevoir(liste, NB_PIECES);
		if (n > 0 && !g_prevoirSignale && g_cfg.alertes) {
			char msg[128];
			if (n == 1) snprintf(msg, sizeof(msg), L("ENTRETIEN À PRÉVOIR : %s", "MAINTENANCE DUE SOON: %s"), N(NOMS_PIECES, liste[0]));
			else snprintf(msg, sizeof(msg), L("ENTRETIEN À PRÉVOIR : %s (+%d)", "MAINTENANCE DUE SOON: %s (+%d)"), N(NOMS_PIECES, liste[0]), n - 1);
			afficherMessage(msg, ATTENTION, 4000);
			journal("Entretien à prévoir : %d pièce(s)", n);
			g_prevoirSignale = true;
		} else if (!g_terrainAnnonce && g_cfg.alertes) {   // 3.1 : usure selon la piste
			g_terrainAnnonce = true;
			if (const char* c = conseilTerrain(g_terrain)) { afficherMessage(c, SECONDAIRE, 5000); journal("Terrain : %s", c); }
		}
	} catch (...) {}
	try {	// 3.1 : « Commencer la course ? » seulement à une sortie du stand (RunInit). Un RunStart sans
		// RunInit est une reprise après la pause (Échap) : la course continue telle quelle.
		if (g_sortieStand) { g_sortieStand = false; if (!reprendreCourseVirtuelle()) poserQuestionCourse(); }
		else { if (g_question) g_finQuestion = GetTickCount64() + 30000; journal("Reprise après pause : course conservée"); }
	} catch (...) {}
	g_tempsPrecedent = -1.0f;
	g_tempsCarriere = -1.0f;
}

void RunStop()
{
	try {
		g_enMarche = false;
		g_bilan.gazReduits.enCours = g_bilan.freinReduit.enCours = false;
		publier(1.0f, 0.0f, 0);
		ecrirePont(g_tempsJeu, 0.0f);
	} catch (...) {}
}

// Chaque tour valide rapporte des crédits (économie)
void RunLap(void* _pData, int _iDataSize)
{
	Lab_RunLap(_pData, _iDataSize);
	try {
		if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsBikeLap_t))) return;
		SPluginsBikeLap_t t;
		memcpy(&t, _pData, sizeof(t));
		if (g_cfg.actif) {   // 3.1 : meilleur tour de la piste et course virtuelle
			ligneTrajet(t.m_iLapTime, !t.m_iInvalid);   // 3.1 : fantômes
			if (courseAutorisee()) noterTour(t.m_iLapTime, !t.m_iInvalid);
			if (!g_lignesMaison) tourCourseVirtuelle(t.m_iLapTime, !t.m_iInvalid);   // 3.2 : en course hébergée, le mod voit lui-même la ligne
		}
		if (!g_cfg.economie || !g_cfg.actif) return;
		if (t.m_iInvalid) return;
		gagnerCredits(GAIN_TOUR);
		if (!(g_message[0] && GetTickCount64() < g_finMessage)) {
			char msg[64];
			snprintf(msg, sizeof(msg), L("+%d CRÉDITS", "+%d CREDITS"), GAIN_TOUR);
			afficherMessage(msg, ACCENT, 1500);
		}
	} catch (...) {}
}

// Fin de course : le bilan de la manche s'affiche 20 s
// 3.2 : tours et durée de la manche (pour caler la course virtuelle sur la partie hébergée)
void RaceSession(void* _pData, int _iDataSize)
{
	try {
		if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsRaceSession_t))) return;
		SPluginsRaceSession_t s; memcpy(&s, _pData, sizeof(s));
		g_sessionTours = std::max(0, s.m_iSessionNumLaps); g_sessionDuree = std::max(0, s.m_iSessionLength);
		g_seanceJeu = s.m_iSession;
		if (s.m_iSession == 6 || s.m_iSession == 7) journal("Séance du jeu : manche %d, %d tour(s), %d min", s.m_iSession - 5, g_sessionTours, g_sessionDuree / 60000);
		else {
			journal("Séance du jeu : %d (hors course), %d tour(s), %d min", s.m_iSession, g_sessionTours, g_sessionDuree / 60000);
			// 3.2 : en essais seul, on dit quand la course virtuelle partira
			if (s.m_iSession > 0 && s.m_iSession != g_seanceAnnoncee && partieSolo() && g_cfg.actif) {   // (à l'ouverture, EventInit le dit)
				g_seanceAnnoncee = s.m_iSession;
				afficherTitre(L("ESSAIS", "PRACTICE"), L("les pilotes virtuels arrivent à la Course 1 du jeu : passe à la course quand tu es prêt",
					"the virtual riders join at the game's Race 1: go to the race when you are ready"), SECONDAIRE, 8000);
			}
		}
	} catch (...) {}
}
void RaceSessionState(void* _pData, int _iDataSize)
{
	try {
		if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsRaceSessionState_t))) return;
		SPluginsRaceSessionState_t s;
		memcpy(&s, _pData, sizeof(s));
		if ((s.m_iSession == 6 || s.m_iSession == 7) && partieSolo()) {   // 3.2 : course hébergée seul
			if (s.m_iSessionLength > 0 && g_sessionDuree <= 0) g_sessionDuree = s.m_iSessionLength;   // 3.2 : la durée vient de RaceSession ; ici, valeur de secours
			if (s.m_iSessionState & 2048) finJeu(true);
			else if (s.m_iSessionState & (512 | 32)) finJeu(false);
			else if (s.m_iSessionState & (64 | 256)) preparerCourseHebergee(s.m_iSession);
			else if (s.m_iSessionState & 16) { preparerCourseHebergee(s.m_iSession); departJeu(); }
		}
		if ((s.m_iSessionState & (16 | 256)) && s.m_iSession == g_derniereSessionClassement) g_derniereSessionClassement = -1;   // Bêta 3.1 : la manche recommence
		if ((s.m_iSessionState & 512) && g_cfg.actif && g_enPiste && g_bilan.temps > 30.0f && !g_finPanneauBilan) {
			gagnerCredits(GAIN_COURSE);
			sauverPortefeuille();
			g_finPanneauBilan = GetTickCount64() + 20000;
			journalBilan("Bilan de la manche");
		}
	} catch (...) {}
}
void RunSplit(void* /*_pData*/, int /*_iDataSize*/) {}

// --- Bêta 3.1 : place à l'arrivée d'une manche ------------------------------
// Le jeu annonce les pilotes (RaceAddEntry) puis envoie le classement (RaceClassification).
// On retrouve notre numéro par le nom du pilote de la moto (EventInit), comme MXBMRP3.
namespace {
	struct EntreeCourse { int numero; char nom[100]; bool parti; };
	EntreeCourse g_entrees[128];
	int g_nbEntrees = 0;
	int monNumeroCourse()
	{
		if (!g_event.m_szRiderName[0]) return -1;
		for (int i = 0; i < g_nbEntrees; ++i)
			if (strcmp(g_entrees[i].nom, g_event.m_szRiderName) == 0) return g_entrees[i].numero;
		return -1;
	}
}
namespace {
	// 3.0 : autres pilotes encore dans l'épreuve (pas moi, pas ceux qui sont partis)
	int autresPilotes()
	{
		int n = 0;
		for (int i = 0; i < g_nbEntrees; ++i)
			if (!g_entrees[i].parti && strcmp(g_entrees[i].nom, g_event.m_szRiderName) != 0) ++n;
		g_nbAutresPilotes = n;
		return n;
	}
}
void RaceEvent(void* /*_pData*/, int /*_iDataSize*/)
{
	g_nbEntrees = 0; g_monNumero = -1; g_derniereSessionClassement = -1; g_avertiEnLigne = false; g_nbAutresPilotes = 0;
}
void RaceDeinit()
{
	g_nbEntrees = 0; g_avertiEnLigne = false; g_nbAutresPilotes = 0;   // 3.0 : fin de l'épreuve : plus d'autres pilotes
}
void RaceRemoveEntry(void* _pData, int _iDataSize)
{
	try {   // 3.0 : un pilote quitte l'épreuve
		if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsRaceRemoveEntry_t))) return;
		SPluginsRaceRemoveEntry_t e; memcpy(&e, _pData, sizeof(e));
		for (int i = 0; i < g_nbEntrees; ++i) if (g_entrees[i].numero == e.m_iRaceNum) g_entrees[i].parti = true;
		autresPilotes();
	} catch (...) {}
}
void RaceAddEntry(void* _pData, int _iDataSize)
{
	try {
		if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsRaceAddEntry_t))) return;
		SPluginsRaceAddEntry_t e;
		memcpy(&e, _pData, sizeof(e));
		e.m_szName[sizeof(e.m_szName) - 1] = 0;
		for (int i = 0; i < g_nbEntrees; ++i)
			if (g_entrees[i].numero == e.m_iRaceNum) { memcpy(g_entrees[i].nom, e.m_szName, sizeof(e.m_szName)); g_entrees[i].parti = e.m_iUnactive != 0; autresPilotes(); return; }
		if (g_nbEntrees < 128) {
			if (g_nbEntrees < 40) {   // 3.1 (diag) : qui le jeu annonce (pilotes en ligne, Trainers des Essais ?)
				e.m_szBikeName[sizeof(e.m_szBikeName) - 1] = 0; e.m_szCategory[sizeof(e.m_szCategory) - 1] = 0;
				journal("Entrée de course : n°%d « %s » (%s, %s)%s", e.m_iRaceNum, e.m_szName, e.m_szBikeName, e.m_szCategory, e.m_iUnactive ? " inactif" : "");
			}
			g_entrees[g_nbEntrees].numero = e.m_iRaceNum;
			memcpy(g_entrees[g_nbEntrees].nom, e.m_szName, sizeof(e.m_szName));
			g_entrees[g_nbEntrees].parti = e.m_iUnactive != 0;
			++g_nbEntrees;
		}
		autresPilotes();
		if (enLigne() && g_cfg.effetsCommandes && !g_cfg.effetsEnLigne && !g_avertiEnLigne) {   // 3.0
			g_avertiEnLigne = true;
			afficherMessage(L("EN LIGNE : CASSE AFFICHÉE SEULEMENT", "ONLINE: DAMAGE SHOWN ONLY"), ATTENTION, 4000);
			journal("Autres pilotes présents : la casse n'agit plus sur les commandes (réglage En ligne = Non)");
		}
	} catch (...) {}
}
// 3.1 (diag) : positions des autres motos sur la piste (en ligne, et peut-être les Trainers)
void RaceTrackPosition(int _iNumVehicles, void* _pArray, int _iElemSize)
{
	try {
		static ULONGLONG s_suivant = 0; static int s_n = 0;
		if (!_pArray || _iNumVehicles <= 0 || _iElemSize < static_cast<int>(sizeof(SPluginsRaceTrackPosition_t)) || s_n >= 12) return;
		const ULONGLONG m = GetTickCount64();
		if (m < s_suivant) return;
		s_suivant = m + 10000; ++s_n;
		const auto* base = static_cast<const unsigned char*>(_pArray);
		char b[400]; int l = snprintf(b, sizeof(b), "Positions sur la piste : %d moto(s)", _iNumVehicles);
		for (int i = 0; i < std::min(_iNumVehicles, 4) && l < 340; ++i) {
			SPluginsRaceTrackPosition_t p; memcpy(&p, base + static_cast<size_t>(i) * static_cast<size_t>(_iElemSize), sizeof(p));
			l += snprintf(b + l, sizeof(b) - static_cast<size_t>(l), " | n°%d %.1f %.1f %.1f cap %.0f piste %.3f", p.m_iRaceNum, p.m_fPosX, p.m_fPosY, p.m_fPosZ, p.m_fYaw, p.m_fTrackPos);
		}
		journal("%s", b);
	} catch (...) {}
}
void RaceClassification(void* _pData, int _iDataSize, void* _pArray, int _iElemSize)
{
	try {
		if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsRaceClassification_t)) || !_pArray ||
		    _iElemSize < static_cast<int>(sizeof(SPluginsRaceClassificationEntry_t))) return;
		SPluginsRaceClassification_t c;
		memcpy(&c, _pData, sizeof(c));
		if ((c.m_iSession != 6 && c.m_iSession != 7) || !(c.m_iSessionState & 512)) return;   // manche 1 ou 2, terminée
		if (g_derniereSessionClassement == c.m_iSession) return;                                 // déjà compté
		if (partieSolo()) { finJeu(false); g_derniereSessionClassement = c.m_iSession; return; }   // 3.2 : seul : c'est la course virtuelle qui classe
		const int moi = monNumeroCourse();
		if (moi < 0) return;
		const auto* base = static_cast<const unsigned char*>(_pArray);
		int place = 0, classes = 0; bool abandon = false;
		for (int i = 0; i < std::min(c.m_iNumEntries, 128); ++i) {
			SPluginsRaceClassificationEntry_t e;
			memcpy(&e, base + static_cast<size_t>(i) * static_cast<size_t>(_iElemSize), sizeof(e));
			if (e.m_iState == 1) continue;   // non partant
			++classes;
			if (e.m_iRaceNum == moi) { place = classes; abandon = e.m_iState == 3 || e.m_iState == 4; }
		}
		if (place == 0) return;
		g_derniereSessionClassement = c.m_iSession;
		chargerLigne();
		if (g_chLigne.actif && !g_chLigne.fini()) {   // 3.2 : championnat en ligne entre joueurs (ordre du serveur)
			static ligne::Resultat res[128]; int nr = 0, pl = 0;
			for (int i = 0; i < std::min(c.m_iNumEntries, 128); ++i) {
				SPluginsRaceClassificationEntry_t e;
				memcpy(&e, base + static_cast<size_t>(i) * static_cast<size_t>(_iElemSize), sizeof(e));
				if (e.m_iState == 1) continue;
				const char* nom = nullptr;
				for (int k = 0; k < g_nbEntrees; ++k) if (g_entrees[k].numero == e.m_iRaceNum) nom = g_entrees[k].nom;
				const bool dehors = e.m_iState == 3 || e.m_iState == 4;
				if (!dehors) ++pl;
				if (nom && nom[0]) res[nr++] = {nom, dehors ? 0 : pl};
			}
			if (g_chLigne.compter(res, nr)) {
				sauverLigne();
				int o[ligne::MAX_PILOTES]; const int nb = g_chLigne.classement(o);
				int rang = 0; for (int k = 0; k < nb; ++k) if (strcmp(g_chLigne.p[o[k]].nom, g_event.m_szRiderName) == 0) rang = k + 1;
				const int im = g_chLigne.trouver(g_event.m_szRiderName);
				char m[96]; snprintf(m, sizeof(m), L("EN LIGNE : +%d PTS  ·  %de AU GÉNÉRAL", "ONLINE: +%d PTS  ·  P%d OVERALL"), [&] { for (int k = 0; k < nr; ++k) if (strcmp(res[k].nom, g_event.m_szRiderName) == 0) return ligne::pointsPlace(res[k].place); return 0; }(), rang);
				afficherMessage(m, rang == 1 ? POSITIF : ACCENT, 6000);
				journal("Championnat en ligne : manche %d comptée (%d pilotes), toi %s, %d pts, %de au général", g_chLigne.courues, nr,
				        abandon ? "abandon" : "classé", im >= 0 ? g_chLigne.p[im].points : 0, rang);
			}
		}
		g_monNumero = moi;
		g_dernierePlace = abandon ? 0 : place;
		g_derniersPartants = classes;
		g_gainPlace = 0;
		auto championnat = [&](int placeComptee) {   // 3.0 RC6
			if (!g_cfg.actif) return;
			const int pts = g_saison.compterManche(placeComptee);
			if (pts < 0) return;
			sauverPortefeuille();
			char m[96];
			if (g_saison.championnatFini())
				snprintf(m, sizeof(m), L("CHAMPIONNAT TERMINÉ : %d PTS, %d VICTOIRE(S)", "CHAMPIONSHIP OVER: %d PTS, %d WIN(S)"), g_saison.points, g_saison.victoires);
			else if (placeComptee > 0)   // la place reste affichée avec les points
				snprintf(m, sizeof(m), L("%de - CHAMPIONNAT %d/%d : +%d PTS (%d)", "P%d - CHAMPIONSHIP %d/%d: +%d PTS (%d)"), placeComptee, g_saison.courues, g_saison.manches, pts, g_saison.points);
			else snprintf(m, sizeof(m), L("ABANDON - CHAMPIONNAT %d/%d : 0 PT (%d)", "DNF - CHAMPIONSHIP %d/%d: 0 PTS (%d)"), g_saison.courues, g_saison.manches, g_saison.points);
			afficherMessage(m, POSITIF, 5000);
			journal("Championnat : manche %d/%d, %d points (total %d)", g_saison.courues, g_saison.manches, pts, g_saison.points);
		};
		if (abandon) { journal("Manche %d : abandon ou disqualification, pas de prime", c.m_iSession - 5); championnat(0); return; }
		const int gain = gainPlace(place, classes);
		if (gain > 0 && g_cfg.economie && g_cfg.actif) {
			gagnerCredits(gain);
			sauverPortefeuille();
			g_gainPlace = gain;
		}
		char msg[96];
		if (g_gainPlace > 0) snprintf(msg, sizeof(msg), L("%de SUR %d : +%d CRÉDITS", "P%d OF %d: +%d CREDITS"), place, classes, g_gainPlace);
		else snprintf(msg, sizeof(msg), L("%de SUR %d", "P%d OF %d"), place, classes);
		afficherMessage(msg, g_gainPlace > 0 ? POSITIF : SECONDAIRE, 4000);
		journal("Manche %d : %de sur %d, prime %d crédits", c.m_iSession - 5, place, classes, g_gainPlace);
		championnat(place);
	} catch (...) {}
}

void RunTelemetry(void* _pData, int _iDataSize, float _fTime, float _fPos)
{
	Chrono chrono("télémétrie");   // 3.1 : diagnostic des blocages
	g_chronoTelemetrie = &chrono;
	struct Fin { ~Fin() { g_chronoTelemetrie = nullptr; } } fin;
	// La télémétrie reçue reflète les commandes déjà envoyées au jeu.
	AcquireSRWLockShared(&g_verrou);
	const EtatCasse2 commandes = g_etatPublie;
	ReleaseSRWLockShared(&g_verrou);
	Lab_ContexteCommandes(commandes.base.actif ? commandes.base.facteurGaz : 1.0f,
	                      commandes.base.actif ? commandes.facteurFrein : 1.0f);
	Lab_RunTelemetry(_pData, _iDataSize, _fTime, _fPos);
	chrono.etape("SetupPilot");
	try {
		if (!_pData || _iDataSize <= 0) return;
		SPluginsBikeData_t d{};
		memcpy(&d, _pData, std::min(static_cast<size_t>(_iDataSize), sizeof(d)));

		float dt = 0.01f;
		if (g_tempsPrecedent >= 0.0f && _fTime > g_tempsPrecedent) dt = std::min(_fTime - g_tempsPrecedent, 0.1f);
		const float dtCommandes = std::isfinite(_fTime) && g_tempsPrecedent >= 0.0f && _fTime > g_tempsPrecedent ? dt : 0.0f;
		g_tempsPrecedent = _fTime;

		EntreeDegats e{};
		e.dt = dt;
		if (g_enMarche) g_course.avancer(dtCommandes);   // 3.1 : horloge de la course virtuelle (pas en pause)
		g_vitesse = d.m_fSpeedometer;
		if (g_enMarche) suivreDepart();   // 3.1 : départ arrêté (panneaux 15 et 5)
		if (g_enMarche) suivreLancement();   // 3.2 : départ de la grille du jeu
		if (g_enMarche) suivreLigneMaison();   // 3.2 : passages de la ligne en course hébergée
		suivreAbandons();                      // 3.2 : abandons des pilotes virtuels
		publierRivaux();                       // 3.2 : classement en direct pour les autres plugins
		e.rpm = d.m_iRPM;
		e.limiteur = g_event.m_iLimiter;
		e.tempMoteur = d.m_fEngineTemperature;
		e.tempAlarmeHaute = g_event.m_afEngineTemperatureAlarm[1];
		e.vitesse = d.m_fSpeedometer;
		e.chute = d.m_iCrashed;
		for (int i = 0; i < 2; ++i) {
			e.roueAuSol[i] = d.m_aiWheelMaterial[i] != 0;
			e.vitesseSuspension[i] = d.m_afSuspVelocity[i];
		}
		g_vitesse = d.m_fSpeedometer;
		g_posPiste = std::isfinite(_fPos) ? _fPos : -1.0f; g_posX = d.m_fPosX; g_posZ = d.m_fPosZ;   // 3.1 : zone de réparation
		suivreTrajet(d.m_fPosX, d.m_fPosY, d.m_fPosZ, d.m_fYaw, _fTime, g_posPiste);   // 3.1 : fantômes
		g_course.fixerFraction(g_posPiste >= 0.0f && g_enreg.ligne() >= 0.0f ? g_enreg.depuisLigne(g_posPiste) : -1.0f);   // 3.1 : place d'après ta vraie position
		g_rpm = d.m_iRPM; g_rapport = d.m_iGear;
		g_tempMoteur = g_tempMoteurReel = d.m_fEngineTemperature; g_tempEau = d.m_fWaterTemperature;
		g_gazTelemetry = d.m_fThrottle; g_freinAvantTelemetry = d.m_fFrontBrake; g_freinArriereTelemetry = d.m_fRearBrake;

		g_tempsJeu = _fTime;
		g_gaz = d.m_fThrottle;
		if (!g_cfg.actif) { publier(1.0f, 0.0f, 0); ecrirePont(_fTime, 0.0f); return; }

		const bool avantCasse = g_modele.moteurCasse(), avantAV = g_modele.pneuAvantCreve(), avantAR = g_modele.pneuArriereCreve();
		const float usureMoteurAvant = g_modele.usureMoteur();
		// 2.1 : radiateur percé, le moteur chauffe et s'use quand il tourne
		{
			const float regime = g_event.m_iLimiter > 0 ? std::clamp(static_cast<float>(d.m_iRPM) / g_event.m_iLimiter, 0.0f, 1.0f) : 0.5f;
			g_charge = d.m_iRPM > 0 && !d.m_iCrashed ? std::clamp(0.5f * d.m_fThrottle + 0.5f * regime, 0.0f, 1.0f) : 0.0f;
			const ReglagesDegats& rd = g_modele.reglages;
			if (d.m_iRPM > 0 && !d.m_iCrashed)
				e.usureExterne = g_filtre.usureMoteur(g_charge, rd.multiplicateurMoteur, dt) +   // Bêta 3.1 : poussière d'un filtre très sale
				                 g_refroid.usureMoteur(true, g_charge, rd.multiplicateurMoteur, dt) +  // 3.3.1 : presque plus de liquide
				                 (typeMoteurEffectif() == MOTEUR_4T ? g_huile4T.usureMoteur(g_charge, rd.multiplicateurMoteur, dt) : 0.0f);   // 3.4 : vidange en retard
			// 3.1 : rodage du moteur
			if (g_rodage.e[rodage::MOTEUR].actif()) {
				const bool roule = d.m_iRPM > 0 && !d.m_iCrashed && g_vitesse > 2.0f;
				if (roule && regime >= 0.97f && d.m_afWheelSpeed[1] > 1.0f)   // rupteur pendant le rodage : usure x2
					e.usureExterne += rd.usureRupteurParSeconde * rd.multiplicateurMoteur * rd.multRupteur * dt;
				suivreRodage(rodage::MOTEUR, regime, roule, dt);
			}
			// Bêta 3.2 : le radiateur percé vide le liquide ; sans liquide, le moteur chauffe (température estimée)
			// et l'usure de surchauffe du jeu s'applique (remplace l'usure directe de la 2.1)
			const float niveauAvant = g_refroid.niveau();
			g_refroid.mettreAJour(g_chocs.fuite(), d.m_iRPM > 0 && !d.m_iCrashed, g_charge, dt);
			g_tempMoteurReel = d.m_fEngineTemperature;
			g_tempMoteur = g_refroid.temperature(d.m_fEngineTemperature);
			if (d.m_iRPM > 0) g_refroid.ebullition(g_tempMoteur, g_event.m_afEngineTemperatureAlarm[1], dt);   // 3.3 : le liquide bout
			e.tempMoteur = g_tempMoteur;
			if (niveauAvant >= 70.0f && g_refroid.bas()) {
				afficherMessage(L("LIQUIDE DE REFROIDISSEMENT BAS", "COOLANT LOW"), NEGATIF, 3500);
				journal("Liquide de refroidissement sous 70 %%");
				if (g_cfg.alertes) jouerSon(SON_ALERTE);
			}
		}
		chrono.etape("début");
		if (d.m_iCrashed && !g_chutePrecedente) {
			++g_cpt.chutes;
			surChute(g_vitesse); chrono.etape("chute moto");
			chutePilote(g_vitesse); chrono.etape("chute pilote");
		}
		if (!d.m_iCrashed) g_chocs.rouler(g_vitesse, e.roueAuSol[0] || e.roueAuSol[1], dt);
		if (!d.m_iCrashed && g_vitesse > 1.0f)   // 3.0 RC7 : fatigue du pilote
			roulerPilote(dt, d.m_fThrottle, d.m_fFrontBrake, d.m_fRearBrake, std::fabs(d.m_fSteer) / 30.0f, d.m_fClutch,
			             std::max(std::fabs(d.m_afSuspVelocity[0]), std::fabs(d.m_afSuspVelocity[1])));
		const int evts = g_modele.mettreAJour(e);
		chrono.etape("moteur");
		if (evts & EVT_ATTERRISSAGE) ++g_cpt.receptions;
		if (evts & (EVT_CREVAISON_AV | EVT_CREVAISON_AR)) ++g_cpt.crevaisons;
		if (evts & EVT_MOTEUR_CASSE) ++g_cpt.moteurs;
		g_depuisChute = d.m_iCrashed ? 0.0f : std::min(g_depuisChute + dt, 99.0f);
		auto appliquerChoc = [&](int roue, float choc) {
			{	// Bêta 3.2 : gros choc, la jante encaisse
				const bool avant = g_roues.voilee(roue);
				g_roues.reception(roue, choc * g_fTerrain.jantes * effetsPression(roue).jante);   // 3.0 RC6 : sol dur, supercross ; 3.1 : pression
				if (!avant && g_roues.voilee(roue)) {
					afficherMessage(roue == 0 ? L("JANTE AVANT VOILÉE", "FRONT RIM BENT") : L("JANTE ARRIÈRE VOILÉE", "REAR RIM BENT"), NEGATIF, 3000);
					journal("Jante %s voilée (choc %.1f m/s)", roue == 0 ? "avant" : "arrière", choc);
				}
			}
			if (roue == 0) {   // Bêta 3.1 : les réceptions dures usent les joints de fourche
				const bool fuyaient = g_joints.fuient();
				g_joints.reception(choc);
				if (!fuyaient && g_joints.fuient()) {
					afficherMessage(L("JOINTS DE FOURCHE : FUITE", "FORK SEALS LEAKING"), ATTENTION, 3000);
					journal("Joints de fourche usés (%.0f %%) : la fourche fuit", g_joints.usure());
				}
			}
		};
		for (int roue = 0; roue < 2; ++roue) {
			// 3.8 : choc en attente appliqué 0,5 s plus tard, sauf si une chute est arrivée entre-temps
			if (g_ageChoc[roue] >= 0.0f) {
				if (d.m_iCrashed) { g_ageChoc[roue] = -1.0f; g_chocAttente[roue] = 0.0f; journal("Choc %s ignoré : suivi d'une chute", roue ? "AR" : "AV"); }
				else if ((g_ageChoc[roue] += dt) >= ATTENTE_CHOC) { appliquerChoc(roue, g_chocAttente[roue]); g_ageChoc[roue] = -1.0f; g_chocAttente[roue] = 0.0f; }
			}
			float choc = 0.0f;
			if (!g_modele.prendreChoc(roue, choc)) continue;
			if (!d.m_iCrashed && g_depuisChute >= DELAI_APRES_CHUTE) {
				g_chocAttente[roue] = std::max(g_chocAttente[roue], choc);
				if (g_ageChoc[roue] < 0.0f) g_ageChoc[roue] = 0.0f;
			}
			if (choc >= 0.6f * g_modele.reglages.seuilAtterrissage)
				journal("Atterrissage %s : choc suspension %.2f m/s (seuil %.2f)", roue ? "AR" : "AV", choc, g_modele.reglages.seuilAtterrissage);
			if (choc >= 0.75f * g_modele.reglages.seuilAtterrissage) ++g_bilan.receptionsDures;
			g_bilan.chocMax = std::max(g_bilan.chocMax, choc);
		}

		// --- Bilan de la sortie
		g_bilan.temps += dt;
		g_bilan.distance += std::max(0.0f, g_vitesse) * dt;
		if (g_motoConnue && !d.m_iCrashed) {
			if (std::isfinite(g_vitesse)) g_distanceVie += std::max(0.0f, g_vitesse) * double(dt) / 1000.0;
			if (d.m_iRPM > 0 && std::isfinite(e.tempMoteur) && e.tempAlarmeHaute > 0 && e.tempMoteur > e.tempAlarmeHaute) g_surchauffeVie += double(dt) / 60.0;
		}
		// Les paquets répétés, invalides ou reçus en retard ne déplacent pas l'horloge de carrière.
		if (g_motoConnue && g_enPiste && g_enMarche && std::isfinite(_fTime) && _fTime >= 0.0f &&
		    _fTime > g_tempsCarriere) {
			const double dtCarriere = g_tempsCarriere >= 0.0f ? std::min(double(_fTime) - g_tempsCarriere, 0.1) : 0.0;
			g_tempsCarriere = _fTime;
			const bool roule = std::isfinite(g_vitesse) && g_vitesse > 0.6f && !d.m_iCrashed && d.m_iRPM > 0;
			if (roule) {
				g_heuresA4 += dtCarriere / 3600.0;
				g_kmA4 += g_vitesse * dtCarriere / 1000.0;
			}
			const bool mesureThermique = std::isfinite(e.tempMoteur) && std::isfinite(e.tempAlarmeHaute) && e.tempAlarmeHaute > 0.0f;
			if (d.m_iCrashed || g_modele.moteurCasse() || g_modele.pneuAvantCreve() ||
			    g_modele.pneuArriereCreve() || g_chaine.cassee() ||
			    !mesureThermique || e.tempMoteur > e.tempAlarmeHaute) {
				g_minutesPropresA4 = 0.0;
			} else if (roule) {
				g_minutesPropresA4 += dtCarriere / 60.0;
				g_recordPropreA4 = std::max(g_recordPropreA4, g_minutesPropresA4);
			}
			attribuerRecompensesA4();
		}
		if (g_cfg.economie && !d.m_iCrashed) {
			g_gainDistance += static_cast<double>(std::max(0.0f, g_vitesse)) * static_cast<double>(dt);
			const double metresParCredit = 1000.0 / GAIN_KM;
			if (g_gainDistance >= metresParCredit - 1e-6) {
				const int n = static_cast<int>((g_gainDistance + 1e-6) / metresParCredit);
				g_gainDistance -= n * metresParCredit;
				gagnerCredits(n);
			}
		}
		g_bilan.usureMoteur += std::max(0.0f, g_modele.usureMoteur() - usureMoteurAvant);
		if (evts & EVT_CREVAISON_AV) { ++g_bilan.crevaisons; ++g_crevaisonsVie; }
		if (evts & EVT_CREVAISON_AR) { ++g_bilan.crevaisons; ++g_crevaisonsVie; }
		if (d.m_iCrashed && !g_chutePrecedente) ++g_bilan.chutes;
		g_chutePrecedente = d.m_iCrashed;
		g_bilan.tempsRupteur = g_modele.tempsRupteur();
		g_bilan.surregimes = g_modele.nbSurregimes();
		if (g_vitesse > 1.0f || d.m_iRPM > 0) g_bilan.avancerCourbe(g_modele.usureMoteur() - usureMoteurAvant, dt);   // 3.0 RC6

		// --- Heures de roulage et révision
		if (d.m_iRPM > 0) {
			g_heuresTotal += dt / 3600.0f;
			g_heuresRevision += dt / 3600.0f;
		}
		if (!g_revisionSignalee && g_heuresRevision > profilDe(typeMoteurEffectif()).heuresRevision) {
			g_revisionSignalee = true;
			appliquerProfil();   // révision dépassée : le moteur s'use plus vite
			afficherMessage(g_cfg.economie ? L("PISTON À CHANGER", "PISTON DUE") : L("RÉVISION MOTEUR À FAIRE", "ENGINE SERVICE DUE"), ATTENTION, 5000);
			journal("Révision moteur dépassée (%.1f h)", g_heuresRevision);
		}
		g_attenteSauvegarde += dt;
		if (g_attenteSauvegarde >= 60.0f) { g_attenteSauvegarde = 0.0f; sauverMoto(); }

		// --- Alertes avant la casse : bip à 90 % et à 95 %
		if (g_cfg.alertes && !g_modele.moteurCasse()) {
			if (g_modele.usureMoteur() >= 90.0f && !g_bip90) {
				g_bip90 = true; jouerSon(SON_ALERTE);
				afficherMessage(L("LÈVE LE PIED !", "EASE OFF!"), NEGATIF, 3000);
			}
			if (g_modele.usureMoteur() >= 95.0f && !g_bip95) {
				g_bip95 = true; jouerSon(SON_ALERTE);
				afficherMessage(L("MOTEUR EN DANGER !", "ENGINE ABOUT TO BLOW!"), NEGATIF, 3000);
			}
		}
		if (evts & EVT_MOTEUR_FATIGUE) { afficherMessage(L("MOTEUR FATIGUÉ", "ENGINE WORN"), ATTENTION, 3000); journal("Moteur fatigué (50 %%)"); }
		if (evts & EVT_MOTEUR_AGONIE)  { afficherMessage(L("RATÉS MOTEUR", "ENGINE MISFIRING"), NEGATIF, 3000); journal("Moteur à l'agonie (80 %%)"); }
		if (evts & EVT_MOTEUR_CASSE)   journal("MOTEUR CASSÉ");
		if (evts & EVT_CREVAISON_AV)   { afficherMessage(L("PNEU AV CREVÉ !", "FRONT TYRE FLAT!"), NEGATIF, 4000); journal("Crevaison avant"); }
		if (evts & EVT_CREVAISON_AR)   { afficherMessage(L("PNEU AR CREVÉ !", "REAR TYRE FLAT!"), NEGATIF, 4000); journal("Crevaison arrière"); }

		// Journal : usure moteur chaque minute (pour régler la solidité)
		{
			static float minute = 0.0f, usureMinute = -1.0f;
			minute += dt;
			if (usureMinute < 0.0f) usureMinute = g_modele.usureMoteur();
			if (minute >= 60.0f) {
				const float delta = g_modele.usureMoteur() - usureMinute;
				if (delta < 0.0f)   // 3.1 : réparé pendant la minute (avant : « +-6.57 % »)
					journal("Usure moteur %.1f %% (réparé cette minute), freins %.1f %%", g_modele.usureMoteur(), g_freins.usure());
				else
					journal("Usure moteur %.1f %% (+%.2f %% cette minute), freins %.1f %%", g_modele.usureMoteur(), delta, g_freins.usure());
				minute = 0.0f;
				usureMinute = g_modele.usureMoteur();
			}
		}

		// --- Freins : chauffent quand on freine fort, s'usent à la longue
		const bool etaientChauds = g_freins.chauds();
		const float usureAvant = g_freins.usure(), disqueAvant = g_freins.disque();
		const bool metalAvant = g_freins.metalContreMetal();
		chrono.etape("chocs, sauvegarde");
		g_freins.mettreAJour(std::max(d.m_fFrontBrake, d.m_fRearBrake * 0.7f), g_vitesse, dt);
		g_bilan.usureFreins += std::max(0.0f, g_freins.usure() - usureAvant);
		if (g_freins.chauds()) g_bilan.tempsFreinsChauds += dt;
		if (g_freins.chauds() && !etaientChauds) { afficherMessage(L("FREINS CHAUDS", "BRAKES OVERHEATING"), ATTENTION, 2500); journal("Freins chauds"); jouerSon(SON_FREINS); }
		for (float seuil : {50.0f, 80.0f, 100.0f})
			if (usureAvant < seuil && g_freins.usure() >= seuil) {
				afficherMessage(L("PLAQUETTES USÉES", "BRAKE PADS WORN"), seuil >= 80.0f ? NEGATIF : ATTENTION, 3000);
				journal("Plaquettes usées à %.0f %%", seuil);
			}
		// 3.1 : plaquettes finies = métal contre métal, le disque s'abîme vite
		if (g_freins.metalContreMetal() && !metalAvant) {
			afficherMessage(L("PLAQUETTES FINIES : LE DISQUE S'ABÎME", "PADS GONE: DISC DAMAGE"), NEGATIF, 4000);
			journal("Plaquettes finies (%.0f %%) : métal contre métal", g_freins.usure());
		}
		for (float seuil : {50.0f, 80.0f})
			if (disqueAvant < seuil && g_freins.disque() >= seuil) {
				afficherMessage(L("DISQUES DE FREIN USÉS", "BRAKE DISCS WORN"), seuil >= 80.0f ? NEGATIF : ATTENTION, 3000);
				journal("Disques usés à %.0f %%", seuil);
			}

		// --- Embrayage : chauffe quand on le fait patiner en charge
		if (g_cfg.niveauEmbrayage != EMBRAYAGE_DESACTIVE) {
			const bool etaitChaud = g_embrayage.chaud();
			const float usureEmb = g_embrayage.usure();
			const float regime = g_event.m_iLimiter > 0 ? static_cast<float>(d.m_iRPM) / static_cast<float>(g_event.m_iLimiter) : 0.0f;
			const bool enCharge = d.m_iGear > 0 && e.roueAuSol[1] && !d.m_iCrashed;
			g_embrayage.mettreAJour(d.m_fClutch, d.m_fThrottle, regime, enCharge, dt);
			if (g_rodage.e[rodage::EMBRAYAGE].actif())   // 3.1 : rodage de l'embrayage
				suivreRodage(rodage::EMBRAYAGE, g_embrayage.patinage(), d.m_iRPM > 0 && !d.m_iCrashed && g_vitesse > 2.0f, dt);
			g_bilan.usureEmbrayage += std::max(0.0f, g_embrayage.usure() - usureEmb);
			g_bilan.tempsPatinage = g_embrayage.tempsPatinage();
			if (g_embrayage.chaud() && !etaitChaud) {
				afficherMessage(L("EMBRAYAGE CHAUD", "CLUTCH OVERHEATING"), ATTENTION, 2500);
				journal("Embrayage chaud");
				jouerSon(SON_EMBRAYAGE);
			}
			for (float seuil : {50.0f, 80.0f, 100.0f})
				if (usureEmb < seuil && g_embrayage.usure() >= seuil) {
					afficherMessage(L("EMBRAYAGE USÉ", "CLUTCH WORN"), seuil >= 80.0f ? NEGATIF : ATTENTION, 3000);
					journal("Embrayage usé à %.0f %%", seuil);
				}
		}

		// --- Bêta 3.1 : filtre à air et joints de fourche
		if (!d.m_iCrashed) {
			const float avantFiltre = g_filtre.encrassement(), avantJoints = g_joints.usure();
			g_filtre.mettreAJour(g_vitesse, d.m_fThrottle, g_pneus[1].glissement(), e.roueAuSol[1] != 0, dt * g_fTerrain.filtre);
			g_joints.mettreAJour(g_vitesse > 1.0f && d.m_iRPM > 0, dt * g_fTerrain.joints);
			// Bêta 3.4 : carburant (lecture du niveau du jeu, pleins, alertes) et huile 4T
			{
				const float ajout = g_carb.lire(d.m_fFuel, g_event.m_fMaxFuel, g_vitesse > 1.0f && d.m_iRPM > 0, dt);
				if (ajout > 0.0f) traiterPlein(ajout);
				const int niveauAlerte = g_cfg.carbActif ? g_carb.alerte() : 0;
				if (niveauAlerte > g_alerteCarb) {
					const char* m = niveauAlerte >= 3 ? L("PANNE SÈCHE IMMINENTE", "ABOUT TO RUN DRY")
					              : niveauAlerte == 2 ? L("CARBURANT : RÉSERVE", "FUEL: RESERVE")
					              : L("CARBURANT : PRÉVOIR UN RAVITAILLEMENT", "FUEL: PLAN A REFUEL");
					afficherMessage(m, niveauAlerte >= 3 ? NEGATIF : ATTENTION, 3500);
					journal("Carburant : alerte %d (%.1f L)", niveauAlerte, g_carb.niveau());
					if (niveauAlerte >= 3 && g_cfg.bipDanger) jouerSon(SON_ALERTE);
				}
				g_alerteCarb = niveauAlerte;
				if (typeMoteurEffectif() == MOTEUR_4T && g_cfg.niveauEntretien != 4 && d.m_iRPM > 0) {
					const bool avant = g_huile4T.aFaire();
					g_huile4T.rouler(dt / 3600.0f, g_charge);
					if (!avant && g_huile4T.aFaire()) {
						afficherMessage(L("VIDANGE MOTEUR À FAIRE", "ENGINE OIL CHANGE DUE"), ATTENTION, 3500);
						journal("Vidange 4T à faire (%.1f h)", g_huile4T.heures());
					}
				}
			}
			// Bêta 3.2 : roulements, estimations du HUD, échappement
			const bool jeuAvant = g_roues.jeu(0) || g_roues.jeu(1);
			g_roues.rouler(g_vitesse, dt);
			if (!jeuAvant && (g_roues.jeu(0) || g_roues.jeu(1))) {
				afficherMessage(L("ROULEMENT DE ROUE : JEU", "WHEEL BEARING PLAY"), ATTENTION, 3000);
				journal("Roulement de roue usé : la roue a du jeu");
			}
			for (int r = 0; r < 2; ++r) g_estPneus.mettreAJour(r, g_vitesse, g_pneus[r].glissement(), dt);
			g_amort.mettreAJour(d.m_afSuspVelocity[1], dt);
			static float gazPrecedent = 0.0f;
			static double prochainePetarade = 0.0;
			const float regime = g_event.m_iLimiter > 0 ? static_cast<float>(d.m_iRPM) / g_event.m_iLimiter : 0.0f;
			if (g_pot.petarade(gazPrecedent, d.m_fThrottle, regime, g_hasardMeca()) && _fTime >= prochainePetarade && g_cfg.sonPot) {
				jouerSon(SON_POT);
				prochainePetarade = _fTime + 2.5;   // 3.1 : 1,5 -> 2,5 s
			} else if (g_pot.rale(d.m_fThrottle, regime) && _fTime >= prochainePetarade && g_cfg.sonPot) {
				jouerSon(SON_POT_PERCE);   // 3.3.1 : pot crevé à l'accélération
				prochainePetarade = _fTime + 4.0;   // 3.1 : 2,2 -> 4 s
			}
			gazPrecedent = d.m_fThrottle;
			if (avantFiltre < 50.0f && g_filtre.encrassement() >= 50.0f) {
				afficherMessage(L("FILTRE À AIR ENCRASSÉ", "AIR FILTER DIRTY"), ATTENTION, 3000);
				journal("Filtre à air encrassé à 50 %%");
			}
			if (avantJoints < 60.0f && g_joints.fuient()) {
				afficherMessage(L("JOINTS DE FOURCHE : FUITE", "FORK SEALS LEAKING"), ATTENTION, 3000);
				journal("Joints de fourche usés à 60 %% : la fourche fuit");
			}
		}
		// Seuil de crevaison à jour : pneu usé (depuis 1.5) et, pour l'avant, joints de fourche qui fuient
		for (int i = 0; i < 2; ++i)
			g_modele.reglages.facteurSeuilPneu[i] = g_pneus[i].seuilCrevaison() * (i == 0 ? g_joints.facteurSeuilAvant() : 1.0f) * effetsPression(i).crevaison;   // 3.1 : pression

		// --- Pneus : s'usent avec la distance et le glissement (patinage, roue bloquée)
		if (!d.m_iCrashed) {
			for (int i = 0; i < 2; ++i) {
				const float avant = g_pneus[i].usure();
				g_pneus[i].mettreAJour(g_vitesse, d.m_afWheelSpeed[i], e.roueAuSol[i] != 0, dt * g_fTerrain.pneus * effetsPression(i).usure);   // 3.1 : pression
				g_bilan.usurePneus[i] += std::max(0.0f, g_pneus[i].usure() - avant);
				for (float seuil : {50.0f, 80.0f})
					if (avant < seuil && g_pneus[i].usure() >= seuil) {
						afficherMessage(i == 0 ? L("PNEU AV USÉ", "FRONT TYRE WORN") : L("PNEU AR USÉ", "REAR TYRE WORN"), seuil >= 80.0f ? NEGATIF : ATTENTION, 3000);
						journal("Pneu %s usé à %.0f %%", i ? "AR" : "AV", seuil);
					}
			}
			appliquerUsurePneus();   // un pneu usé crève plus facilement
		}

		// --- Chaîne : s'use avec les heures de roulage, saute puis casse
		if (g_cfg.niveauChaine != CHAINE_DESACTIVEE) {
			const float avant = g_chaine.usure();
			const float graisseAvant = g_chaine.graissage(), jeuAvant = g_chaine.jeu();   // 3.1
			const bool enPrise = d.m_iGear > 0 && g_vitesse > 1.0f && !d.m_iCrashed;
			g_chaine.mettreAJour(enPrise, d.m_fThrottle, e.roueAuSol[1] ? g_pneus[1].glissement() : 0.0f, dt * g_fTerrain.chaine);
			g_bilan.usureChaine += std::max(0.0f, g_chaine.usure() - avant);
			if (graisseAvant >= 25.0f && g_chaine.graissage() < 25.0f && !g_chaine.cassee())   // 3.1
				afficherMessage(L("CHAÎNE SÈCHE : ELLE S'USE PLUS VITE", "DRY CHAIN: IT WEARS FASTER"), ATTENTION, 3500);
			if (jeuAvant < 60.0f && g_chaine.jeu() >= 60.0f && g_chaine.usure() < 80.0f && !g_chaine.cassee())
				afficherMessage(L("CHAÎNE DÉTENDUE : À RETENDRE", "CHAIN SLACK: ADJUST IT"), ATTENTION, 3500);
			if (avant < 80.0f && g_chaine.usure() >= 80.0f && !g_chaine.cassee()) {
				afficherMessage(L("CHAÎNE DÉTENDUE", "CHAIN STRETCHED"), ATTENTION, 3000);
				journal("Chaîne détendue (80 %%)");
			}
			if (g_cfg.alertes && avant < 90.0f && g_chaine.usure() >= 90.0f && !g_chaine.cassee()) jouerSon(SON_ALERTE);
			if (avant < 100.0f && g_chaine.cassee()) {
				++g_cpt.chaines;
				afficherMessage(L("CHAÎNE CASSÉE !", "CHAIN SNAPPED!"), NEGATIF, 5000);
				journal("Chaîne cassée");
				jouerSon(SON_CREVAISON);
				g_vibImpulsion[0] = 1.0f; g_vibImpulsion[1] = 0.6f; g_finImpulsion = _fTime + 0.4f;
			}
		}

		suivreZone();   // 3.1 : arrêt dans la zone de réparation = passage au stand
		// --- Réparation en cours : il faut rester à l'arrêt
		if (g_reparationRestante > 0.0f) {
			g_reparationBouge = g_vitesse > 0.6f;
			if (!g_reparationBouge) {
				g_reparationRestante -= dt;
				if (g_reparationRestante <= 0.0f) installerPieces(g_piecesEnCours ? g_piecesEnCours : P_TOUT, "fin du temps de réparation");
			}
		}

		// --- Vibrations
		{	// Bêta 3.2 : bip quand une casse devient imminente (réglable)
			static bool dangerAvant = false;
			static float prochainBip = 0.0f;
			const bool danger = dangerImminent();
			if (danger && !dangerAvant && g_cfg.bipDanger && _fTime >= prochainBip) { jouerSon(SON_ALERTE); prochainBip = _fTime + 10.0f; }
			dangerAvant = danger;
		}
		float vibG = 0.0f, vibD = 0.0f;
		if (g_modele.moteurCasse() && !avantCasse) { jouerSon(SON_MOTEUR); ++g_cassesMoteurVie; }
		else if ((g_modele.pneuAvantCreve() && !avantAV) || (g_modele.pneuArriereCreve() && !avantAR)) jouerSon(SON_CREVAISON);
		if (g_modele.moteurCasse() && !avantCasse) { g_vibImpulsion[0] = 1.0f; g_vibImpulsion[1] = 1.0f; g_finImpulsion = _fTime + 0.7f; }
		if ((g_modele.pneuAvantCreve() && !avantAV) || (g_modele.pneuArriereCreve() && !avantAR)) {
			g_vibImpulsion[0] = std::max(g_vibImpulsion[0], 0.7f); g_vibImpulsion[1] = std::max(g_vibImpulsion[1], 0.5f);
			g_finImpulsion = std::max(g_finImpulsion, _fTime + 0.35f);
		}
		if (_fTime < g_finImpulsion) { vibG = g_vibImpulsion[0]; vibD = g_vibImpulsion[1]; }
		else g_vibImpulsion[0] = g_vibImpulsion[1] = 0.0f;
		// Ratés : un à-coup à chaque coupure, quand on accélère
		if (g_modele.enRate() && !g_modele.moteurCasse() && g_gaz > 0.15f) vibG = std::max(vibG, 0.55f);
		// Pneu crevé : tremblement qui grandit avec la vitesse
		if ((g_modele.pneuAvantCreve() || g_modele.pneuArriereCreve()) && g_vitesse > 1.0f) {
			const float t = std::min(1.0f, g_vitesse / 20.0f);
			vibD = std::max(vibD, (g_modele.pneuAvantCreve() ? 0.22f : 0.15f) + 0.25f * t);
		}
		// Bêta 3.2 : jante voilée ou roulement avec du jeu : la roue tremble
		vibD = std::max(vibD, 0.225f * std::max(g_roues.vibration(0, g_vitesse), g_roues.vibration(1, g_vitesse)));   // 3.1 : moitié moins fort (demande du joueur)
		const float force = FORCE_VIBRATIONS[g_cfg.vibrations];

		// Pneu arrière usé : moins de motricité ; pneu avant usé : moins de freinage
		// 2.1 : guidon tordu, la moto tire d'un côté (plein effet à partir de 18 km/h)
		const float guidon = g_chocs.guidon() * std::clamp(g_vitesse / 5.0f, 0.0f, 1.0f) + g_roues.battementDirection(g_vitesse);   // 3.2 : jante avant voilée
		float gaz = diagnosticGaz().facteur, frein = facteurFreinAvant();
		if (g_enPiste && g_enMarche) {
			g_bilan.gazMinimum = std::min(g_bilan.gazMinimum, gaz);
			g_bilan.freinMinimum = std::min(g_bilan.freinMinimum, frein);
			const bool mesures = effetsActifs() && _iDataSize >= static_cast<int>(sizeof(d)) &&
			                     std::isfinite(_fTime) && _fTime >= 0.0f && !d.m_iCrashed && g_vitesse > 0.6f;
			if (dtCommandes > 0.0f) {
				g_bilan.gazReduits.observer(mesures && gaz < 0.8f, g_bilan.temps, dtCommandes);
				g_bilan.freinReduit.observer(mesures && frein < 0.8f, g_bilan.temps, dtCommandes);
			}
			if (mesures) Lab_Commandes(gaz, frein, dtCommandes);
			// Bêta 3.1 : seul un incident exclut l'essai de l'auto-réglage (pas l'usure régulière)
			const bool incident = g_modele.enRate() || g_modele.moteurCasse() || g_modele.pneuAvantCreve() ||
			                      g_modele.pneuArriereCreve() || g_chaine.cassee() || g_chaine.facteurGaz() < 1.0f;
			if (mesures && incident && dtCommandes > 0.0f) Lab_Incident(dtCommandes);
			// Bêta 3.3 : SetupPilot prévient quand la fourche, une jante ou l'amortisseur faussent ses mesures
			Lab_EtatMeca((g_joints.fuient() ? 1 : 0) | (g_roues.voilee(0) ? 2 : 0) | (g_roues.voilee(1) ? 4 : 0) |
			             (g_amort.chaud() ? 8 : 0) | (g_roues.jeu(0) || g_roues.jeu(1) ? 16 : 0));
		}
		conseilsMecano();   // 3.1
		chrono.etape("usure");
		float decalagePilote = 0.0f;
		if (piloteActif()) {   // 3.0 RC7 : blessures et bras tétanisés sur les commandes
			const pilote::Effets ep = g_pilote.effets();
			gaz *= ep.gazMax; frein *= ep.freinMax; decalagePilote = ep.direction;
		}
		publier(gaz, std::clamp(g_modele.decalageDirection(g_vitesse) + guidon + decalagePilote, -0.35f, 0.35f), g_enMarche ? 1 : 0,
		        frein, g_enMarche ? vibG * force : 0.0f, g_enMarche ? vibD * force : 0.0f);
		ecrirePont(_fTime, g_modele.decalageDirection(g_vitesse) + guidon);
		chrono.etape("commandes, pont");
	} catch (...) {}
}

// ============================================================================
// Affichage
// ============================================================================
int DrawInit(int* _piNumSprites, char** _pszSpriteName, int* _piNumFonts, char** _pszFontName)
{
	if (_piNumSprites) *_piNumSprites = NB_SPRITES;
	if (_pszSpriteName) *_pszSpriteName = g_sprites;
	if (_piNumFonts) *_piNumFonts = 3;
	if (_pszFontName) *_pszFontName = g_polices;
	return 0;
}

void Draw(int _iState, int* _piNumQuads, void** _ppQuad, int* _piNumString, void** _ppString)
{
	Chrono chrono("affichage");   // 3.1 : diagnostic des blocages
	if (_piNumQuads) *_piNumQuads = 0;
	if (_ppQuad) *_ppQuad = nullptr;
	if (_piNumString) *_piNumString = 0;
	if (_ppString) *_ppString = nullptr;

	try {
		if (!_piNumQuads || !_ppQuad || !_piNumString || !_ppString) return;
		avancerPilote(g_enPiste && g_enMarche && g_vitesse > 1.0f);   // 3.0 RC7 : guérison, repos
		// SetupPilot MX d'abord (dessous) : son panneau et sa fiche ; il gère aussi les flèches de sa fiche
		Lab_SetLangue(g_langue);
		Lab_SetTheme(FOND_UI, ACCENT, POSITIF, ATTENTION, NEGATIF, SECONDAIRE);   // 3.1 : fiche aux couleurs du style
		nomRaccourci(g_cfg.toucheMenu, Lab_NomToucheMenu, sizeof(Lab_NomToucheMenu));
		if (g_cfg.toucheFiche.vk) nomRaccourci(g_cfg.toucheFiche, Lab_NomToucheFiche, sizeof(Lab_NomToucheFiche));   // 3.8
		else Lab_NomToucheFiche[0] = '\0';
		int nqLab = 0, nsLab = 0;
		void* qLab = nullptr;
		void* sLab = nullptr;
		Lab_Draw(_iState, &nqLab, &qLab, &nsLab, &sLab);
		if (_iState != 0 || !g_enPiste) return;

		gererEntrees();
		g_nq = 0; g_ns = 0;
		// Du plus loin au plus près : fumée et vapeur, boue des lunettes (2.1), puis les panneaux
		const ULONGLONG maintenant = GetTickCount64();
		const float dtImage = g_derniereImageFumee ? std::min(0.1f, (maintenant - g_derniereImageFumee) / 1000.0f) : 0.0f;
		g_derniereImageFumee = maintenant;
		if (g_enMarche) mettreAJourFumee(dtImage);
		dessinerFumee();
		dessinerLunettes();
		// Bêta 3.1 : menu ouvert, le panneau SetupPilot MX n'est pas dessiné (ses textes passaient à travers le menu ;
		// l'onglet SUSPENSIONS donne les mêmes informations)
		if (g_menuOuvert) { nqLab = 0; nsLab = 0; }
		if (qLab && nqLab > 0) {
			nqLab = std::min(nqLab, MAX_QUADS / 4);
			nqLab = std::min(nqLab, MAX_QUADS - g_nq);
			memcpy(g_quads + g_nq, qLab, sizeof(SPluginQuad_t) * static_cast<size_t>(nqLab));
			g_nq += nqLab;
		}
		if (sLab && nsLab > 0) {
			nsLab = std::min(nsLab, MAX_TEXTES / 3);
			memcpy(g_textes, sLab, sizeof(SPluginString_t) * static_cast<size_t>(nsLab));
			g_ns = nsLab;
		}
		dessinerFantomes();   // 3.1 : fantômes, radar, alertes (sous les panneaux du HUD)
		dessinerCoach();      // 3.2 : conseil du coach

		if (g_cfg.afficherWidget || g_menuOuvert) {
			// Bêta 3.1 : menu ouvert, un panneau qui chevauche le menu n'est pas dessiné (ses textes passaient au-dessus du menu)
			auto sousMenu = [&](float x, float y, float w, float h) {
				return g_menuOuvert && x < MENU_X + MENU_L && MENU_X < x + w && y < MENU_Y + hauteurMenu() && MENU_Y < y + h;
			};
			const GeomWidget gw = geomWidget();
			const GeomModule gr = geomModule(true), ga = geomModule(false);
			// Bêta 3.6 : ombre des textes du HUD (auto : quand le fond est à moins de 50 %)
			g_ombreTextes = g_cfg.ombreTextes == 1 || (g_cfg.ombreTextes == 0 && g_cfg.opacite < 5);
			if (g_cfg.engineVisible && !sousMenu(gw.x, gw.y, gw.l, gw.h)) dessinerWidget();
			g_ombreTextes = false;
			// Bêta 3.5 : en mode « tout-en-un », pilotage et alertes sont dans le panneau unique
			// (le cadre clignote en rouge sur une casse imminente, chaque problème a sa ligne)
			if (!g_cfg.hudUnique && g_cfg.rideVisible && !sousMenu(gr.x, gr.y, gr.w, gr.h)) dessinerCarteRide();
			if (!g_cfg.hudUnique && g_cfg.alertVisible && !sousMenu(ga.x, ga.y, ga.w, ga.h)) dessinerCarteAlertes();
		}
		const bool panneauBilan = GetTickCount64() < g_finPanneauBilan && !g_menuOuvert;
		if (!g_menuOuvert && g_enPiste && g_course.etat() == course::Course::EN_COURSE && GetTickCount64() >= g_finGo) dessinerCourseVirtuelle();   // 3.1
		if (!g_menuOuvert && g_enPiste) dessinerDepart();   // 3.1 : grille, panneaux 15 / 5, GO
		if (!g_menuOuvert && !(GetTickCount64() < g_finClassementCourse)) dessinerTitre();   // 3.1 : écrans du week-end de course
		if (!g_menuOuvert && g_enPiste && g_cfg.actif) dessinerZone();   // 3.1
		if (!g_menuOuvert && !panneauBilan && GetTickCount64() < g_finClassementCourse) dessinerClassementCourse();
		if (panneauBilan) dessinerPanneauBilan();
		else if (g_cfg.actif && g_modele.moteurCasse() && !g_menuOuvert) dessinerAlerteCentre();
		float mx = 0.0f, my = 0.0f;
		const bool ok = sourisNormalisee(mx, my);
		if (g_question && !g_menuOuvert && g_enPiste) dessinerQuestion(mx, my, ok);   // 3.1
		if (g_menuOuvert) dessinerMenu(mx, my, ok);
		// Pointeur : menu ouvert ou souris qui vient de bouger. Si MXBMRP3 est chargé, il dessine le sien
		// hors de notre menu ; menu ouvert, on dessine toujours le nôtre (3.1 : son pointeur peut être caché).
		const bool souris = g_menuOuvert || g_question || g_glisse || g_glisseModule >= 0 || GetTickCount64() - g_dernierMouvement < 2000;
		if (ok && souris && (g_menuOuvert || g_question || !GetModuleHandleA("mxbmrp3.dlo")) && mx >= 0.0f && mx <= 1.0f && my >= 0.0f && my <= 1.0f)
			icone(SPR_POINTEUR, mx, my, 0.032f, PRIMAIRE);

		*_piNumQuads = g_nq;
		*_ppQuad = g_quads;
		*_piNumString = g_ns;
		*_ppString = g_textes;
	} catch (...) {
		if (_piNumQuads) *_piNumQuads = 0;
		if (_piNumString) *_piNumString = 0;
	}
}
