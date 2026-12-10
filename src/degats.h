// ============================================================================
// degats.h - Modèle de dégâts (moteur + pneus), indépendant du jeu.
// Toute la logique est ici pour pouvoir la tester sans MX Bikes.
// ============================================================================
#pragma once

#include <cstdint>

struct ReglagesDegats
{
	// Moteur : pourcentage d'usure ajouté
	float usureRupteurParSeconde   = 0.75f; // au rupteur, roue arrière au sol
	float usureHautRegimeParSeconde = 0.05f; // pleine charge à haut régime (80 à 99 % du rupteur), croît au carré
	float multiplicateurMoteur     = 1.0f;  // solidité moteur : 6 fragile, 1 normal, 0,5 solide, 0,25 très solide
	bool thermiqueProgressive = false; // option Alpha 3, conserve le comportement historique par défaut
	float usureSurchauffeParSeconde = 2.0f; // au-dessus de l'alarme de température
	float usureChute               = 3.0f;  // chute plus rapide que vitesseChute
	float vitesseChute             = 15.0f; // m/s (54 km/h) : en dessous, une chute ne casse rien
	float calmeApresChute          = 3.0f;  // s : pendant et après une chute, ni surrégime ni atterrissage
	float usureSurregime           = 8.0f;  // régime au-delà du rupteur (mauvais rétrogradage)
	// Profil du moteur (1.3) : 2 temps ou 4 temps
	float multRupteur    = 1.0f;   // rupteur et haut régime
	float multSurregime  = 1.0f;
	float multSurchauffe = 1.0f;
	float multRevision   = 1.0f;   // révision dépassée : le moteur s'use plus vite

	// Pneus
	float seuilAtterrissage = 4.0f;  // vitesse de compression (m/s) d'un atterrissage violent
	float facteurSeuilPneu[2] = {1.0f, 1.0f};   // pneu usé (1.5) : crève plus facilement (0,6 à 1)
	float chanceChute       = 5.0f;  // % de chance de crever un pneu lors d'une chute rapide

	// Effets
	float gazMoteurFatigue = 0.75f;  // gaz disponibles à 80 % d'usure
	float gazMoteurAgonie  = 0.60f;  // usure 80 à 99 %
	float gazPneuAvant     = 0.70f;
	float gazPneuArriere   = 0.55f;
	float tremblementAvant = 0.07f;  // amplitude du tremblement de direction (fraction du stick)
	float tremblementArriere = 0.03f;
	float tirageAvant      = 0.04f;  // la moto tire d'un côté
};

// Données d'entrée, extraites de la télémétrie
struct EntreeDegats
{
	float dt;               // secondes depuis le tick précédent
	int   rpm;
	int   limiteur;         // m_iLimiter (0 si inconnu)
	float tempMoteur;
	float tempAlarmeHaute;  // m_afEngineTemperatureAlarm[1] (0 si inconnu)
	float vitesse;          // m/s
	int   chute;            // m_iCrashed
	int   roueAuSol[2];     // 0 = avant, 1 = arrière
	float vitesseSuspension[2];
	float usureExterne = 0.0f; // 2.1 : usure ajoutée ce tick (radiateur percé), en %
};

enum EvenementDegats
{
	EVT_AUCUN = 0,
	EVT_MOTEUR_FATIGUE = 1 << 0,
	EVT_MOTEUR_AGONIE  = 1 << 1,
	EVT_MOTEUR_CASSE   = 1 << 2,
	EVT_CREVAISON_AV   = 1 << 3,
	EVT_CREVAISON_AR   = 1 << 4,
	EVT_ATTERRISSAGE   = 1 << 5,  // atterrissage détecté (voir dernierAtterrissage)
};

class ModeleDegats
{
public:
	explicit ModeleDegats(uint32_t graine = 12345) : m_alea(graine ? graine : 1) {}

	ReglagesDegats reglages;

	// Fait avancer le modèle d'un tick. Retourne une combinaison d'EvenementDegats.
	int mettreAJour(const EntreeDegats& e);

	// Effets à appliquer à la manette (calculés au dernier tick)
	float facteurGaz() const;
	float facteurGazMoteur() const;
	float plafondGazCrevaison() const;
	float decalageDirection(float vitesse) const;

	void reparer();
	// Réparations séparées (atelier, 1.4)
	void reparerMoteur() { m_usure = 0.0f; m_finRate = 0.0f; }
	void reparerPneu(int roue) { if (roue == 0) m_creveAvant = false; else m_creveArriere = false; }
	// Reprise d'une usure sauvegardée (1.3)
	void restaurer(float usure, bool creveAvant, bool creveArriere)
	{
		m_usure = usure < 0.0f ? 0.0f : (usure > 100.0f ? 100.0f : usure);
		m_creveAvant = creveAvant; m_creveArriere = creveArriere;
	}
	int   nbSurregimes() const { return m_nbSurregimes; }
	float tempsRupteur() const { return m_tempsRupteur; }
	void  remettreCompteurs() { m_nbSurregimes = 0; m_tempsRupteur = 0.0f; }
	void casserMoteur()        { m_usure = 100.0f; }
	void creverPneu(int roue)  { if (roue == 0) m_creveAvant = true; else m_creveArriere = true; m_sensTirage = alea01() < 0.5f ? -1.0f : 1.0f; }

	float usureMoteur() const  { return m_usure; }
	bool  moteurCasse() const  { return m_usure >= 100.0f; }
	bool  pneuAvantCreve() const   { return m_creveAvant; }
	bool  pneuArriereCreve() const { return m_creveArriere; }
	float dernierAtterrissage() const { return m_dernierAtterrissage; }
	bool  enRate() const { return m_temps < m_finRate; }   // une coupure (raté) est en cours
	// Dernier atterrissage de la roue i (0 avant, 1 arrière), une seule fois par atterrissage
	bool  prendreChoc(int i, float& choc) { if (i < 0 || i > 1 || !m_nouveauChoc[i]) return false; m_nouveauChoc[i] = false; choc = m_chocRoue[i]; return true; }

private:
	float alea01();

	uint32_t m_alea;
	float m_usure = 0.0f;
	bool  m_creveAvant = false;
	bool  m_creveArriere = false;
	float m_sensTirage = 1.0f;

	int   m_chutePrecedente = 0;
	float m_attenteSurregime = 0.0f;
	float m_tempsEnLAir[2] = {0.0f, 0.0f};
	float m_fenetreAtterrissage[2] = {0.0f, 0.0f}; // temps restant pour mesurer le choc
	float m_chocMax[2] = {0.0f, 0.0f};
	float m_dernierAtterrissage = 0.0f;
	float m_chocRoue[2] = {0.0f, 0.0f};
	bool  m_nouveauChoc[2] = {false, false};
	float m_calme = 0.0f;  // temps restant sans surrégime ni atterrissage (après une chute)

	int   m_nbSurregimes = 0;
	float m_tempsRupteur = 0.0f;

	// Ratés moteur
	float m_prochainRate = 0.5f;
	float m_finRate = 0.0f;
	float m_temps = 0.0f;
};
