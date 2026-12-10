// ============================================================================
// etat_partage.h - Lien entre mxb_casse.dlo (calcule les dégâts) et
// mxb_casse.dli (manette virtuelle qui applique les dégâts).
//
// Les deux fichiers sont chargés dans le même processus (mxbikes.exe).
// Le .dli retrouve le .dlo avec GetModuleHandle("mxb_casse.dlo") puis appelle
// la fonction exportée MxbCasse_LireEtat().
// ============================================================================
#pragma once

// Axe utilisé pour l'accélérateur
enum AxeGaz
{
	AXE_GAZ_RT = 0,       // gâchette droite (réglage par défaut de MX Bikes)
	AXE_GAZ_LT = 1,       // gâchette gauche
	AXE_GAZ_RY_HAUT = 2,  // stick droit vers le haut
	AXE_GAZ_LY_HAUT = 3   // stick gauche vers le haut
};

struct EtatCasse
{
	float facteurGaz;        // 0 = plus de gaz, 1 = gaz normal
	float decalageDirection; // ajouté au stick de direction, -1 à 1 (fraction de la course)
	int   axeGaz;            // voir AxeGaz
	int   actif;             // 0 = la manette laisse tout passer sans modification
};

// Axe du frein (version 2 de l'état)
enum AxeFrein
{
	AXE_FREIN_AUCUN = 0,
	AXE_FREIN_LT = 1,       // gâchette gauche
	AXE_FREIN_RT = 2,       // gâchette droite
	AXE_FREIN_LY_BAS = 3,   // stick gauche vers le bas
	AXE_FREIN_RY_BAS = 4,   // stick droit vers le bas
	AXE_FREIN_LT_RB = 5     // LT (frein arrière, gâchette) + RB (frein avant, bouton) : réglage de MX Bikes
};

// Version 2 (mod 1.1) : freins et vibrations en plus. Fonction exportée à part,
// pour qu'une ancienne manette ne lise jamais plus d'octets qu'elle n'en attend.
struct EtatCasse2
{
	EtatCasse base;
	float facteurFrein;      // 0..1 : efficacité du freinage
	int   axeFrein;          // voir AxeFrein
	float vibrationGauche;   // 0..1 : gros moteur de vibration (ajouté à celle du jeu)
	float vibrationDroite;   // 0..1 : petit moteur
};

#define MXB_CASSE_NOM_MODULE "mxb_engine_damage.dlo"   // anciennement mxb_casse.dlo
#define MXB_CASSE_MODULE_MXBMRP3 "mxbmrp3.dlo"   // MXBMRP3 avec la casse intégrée (version perso)
#define MXB_CASSE_FONCTION   "MxbCasse_LireEtat"

// Retourne 1 si l'état est valide et récent, 0 sinon (menus, pause, plugin arrêté).
typedef int (*FnLireEtat)(EtatCasse* _psEtat);
#define MXB_CASSE_FONCTION2  "MxbCasse_LireEtat2"
typedef int (*FnLireEtat2)(EtatCasse2* _psEtat);

// 2.1 : la manette donne au .dlo ses boutons XInput (wButtons de la première
// manette). Le .dlo retourne les boutons à cacher au jeu (bouton du tear-off).
#define MXB_CASSE_FONCTION_BOUTONS "MxbCasse_Boutons"
typedef unsigned int (*FnBoutons)(unsigned int _uiBoutons);
