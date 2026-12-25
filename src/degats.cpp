// ============================================================================
// degats.cpp - Modèle de dégâts moteur et pneus
// ============================================================================
#include "degats.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float PI = 3.14159265f;
	constexpr float TEMPS_EN_L_AIR_MIN = 0.25f;   // s avant de considérer un saut
	constexpr float FENETRE_CHOC = 0.08f;         // s pour mesurer le choc après contact
}

float ModeleDegats::alea01()
{
	// xorshift32 : rapide et suffisant pour un jeu
	m_alea ^= m_alea << 13;
	m_alea ^= m_alea >> 17;
	m_alea ^= m_alea << 5;
	return (m_alea & 0xFFFFFF) / static_cast<float>(0x1000000);
}

void ModeleDegats::reparer()
{
	m_usure = 0.0f;
	m_creveAvant = false;
	m_creveArriere = false;
	m_finRate = 0.0f;
}

int ModeleDegats::mettreAJour(const EntreeDegats& e)
{
	const float dt = std::clamp(e.dt, 0.0f, 0.1f);
	m_temps += dt;
	int evts = EVT_AUCUN;

	const float usureAvant = m_usure;
	const bool avantCreve = m_creveAvant;
	const bool arriereCreve = m_creveArriere;

	// Pendant une chute et quelques secondes après, la moto roule par terre :
	// le moteur s'emballe et les roues rebondissent. Ce ne sont ni des
	// surrégimes ni des atterrissages, on ne les compte pas.
	if (e.chute) m_calme = reglages.calmeApresChute;
	else m_calme = std::max(0.0f, m_calme - dt);
	const bool calme = e.chute || m_calme > 0.0f;

	// --- Moteur --------------------------------------------------------------
	if (e.limiteur > 0 && !calme) {
		// Au rupteur, roue arrière au sol (moteur en charge). En l'air, le moteur ne s'use pas.
		const float k = reglages.multiplicateurMoteur * reglages.multRevision;
		if (e.rpm >= static_cast<int>(e.limiteur * 0.99f) && e.roueAuSol[1]) {
			m_usure += reglages.usureRupteurParSeconde * k * reglages.multRupteur * dt;
			m_tempsRupteur += dt;
		}
		// Haut régime en charge : de 80 % à 99 % du rupteur, de plus en plus vite
		else if (e.rpm >= static_cast<int>(e.limiteur * 0.80f) && e.roueAuSol[1]) {
			const float x = (static_cast<float>(e.rpm) / e.limiteur - 0.80f) / 0.19f;
			m_usure += reglages.usureHautRegimeParSeconde * x * x * k * reglages.multRupteur * dt;
		}

		m_attenteSurregime = std::max(0.0f, m_attenteSurregime - dt);
		if (e.rpm > static_cast<int>(e.limiteur * 1.02f) && m_attenteSurregime <= 0.0f) {
			m_usure += reglages.usureSurregime * k * reglages.multSurregime;
			++m_nbSurregimes;
			m_attenteSurregime = 1.0f; // un seul surrégime compté par seconde
		}
	}

	if (std::isfinite(e.tempMoteur) && std::isfinite(e.tempAlarmeHaute) &&
	    e.tempAlarmeHaute > 0.0f && e.tempMoteur > e.tempAlarmeHaute &&
	    (!reglages.thermiqueProgressive || e.rpm > 0)) {
		const float facteur = reglages.thermiqueProgressive ? std::min((e.tempMoteur - e.tempAlarmeHaute) / 10.0f, 3.0f) : 1.0f;
		m_usure += reglages.usureSurchauffeParSeconde * reglages.multiplicateurMoteur * reglages.multRevision * reglages.multSurchauffe * dt * facteur;
	}

	// --- Chute ---------------------------------------------------------------
	if (e.chute && !m_chutePrecedente && e.vitesse > reglages.vitesseChute) {
		m_usure += reglages.usureChute;
		const float chance = reglages.chanceChute / 100.0f;
		if (alea01() < chance) creverPneu(0);
		if (alea01() < chance) creverPneu(1);
	}
	m_chutePrecedente = e.chute;

	// --- Atterrissages ---------------------------------------------------------
	for (int i = 0; i < 2; ++i) {
		if (calme) {
			m_tempsEnLAir[i] = 0.0f;
			m_fenetreAtterrissage[i] = 0.0f;
			continue;
		}
		if (!e.roueAuSol[i]) {
			m_tempsEnLAir[i] += dt;
			m_fenetreAtterrissage[i] = 0.0f;
			continue;
		}

		if (m_tempsEnLAir[i] >= TEMPS_EN_L_AIR_MIN) {
			// La roue vient de toucher le sol après un saut : mesurer le choc
			m_fenetreAtterrissage[i] = FENETRE_CHOC;
			m_chocMax[i] = 0.0f;
		}
		m_tempsEnLAir[i] = 0.0f;

		if (m_fenetreAtterrissage[i] > 0.0f) {
			m_chocMax[i] = std::max(m_chocMax[i], std::fabs(e.vitesseSuspension[i]));
			m_fenetreAtterrissage[i] -= dt;
			if (m_fenetreAtterrissage[i] <= 0.0f) {
				m_dernierAtterrissage = m_chocMax[i];
				m_chocRoue[i] = m_chocMax[i];
				m_nouveauChoc[i] = true;
				evts |= EVT_ATTERRISSAGE;
				const float seuil = std::max(0.1f, reglages.seuilAtterrissage * std::clamp(reglages.facteurSeuilPneu[i], 0.3f, 1.0f));
				if (m_chocMax[i] > seuil) {
					// Juste au-dessus du seuil : presque aucun risque ; il grandit avec
					// la violence du choc (3.2 : 25 % au plus, atteint à 2 fois le seuil ; avant 35 % à 1,6 fois)
					const float chance = std::min(0.25f, (m_chocMax[i] - seuil) / seuil * 0.25f);
					if (alea01() < chance) creverPneu(i);
				}
			}
		}
	}

	m_usure += std::max(0.0f, e.usureExterne);   // 2.1 : radiateur percé
	m_usure = std::clamp(m_usure, 0.0f, 100.0f);

	// --- Ratés moteur (usure 80 à 99 %) ----------------------------------------
	// De plus en plus fréquents et longs en approchant de la casse
	if (m_usure >= 80.0f && m_usure < 100.0f) {
		if (m_temps >= m_prochainRate) {
			const float p = (m_usure - 80.0f) / 20.0f;               // 0 à 80 %, 1 à 100 %
			m_finRate = m_temps + 0.05f + (0.08f + 0.08f * p) * alea01();       // coupure 50 à 210 ms
			m_prochainRate = m_temps + (0.6f - 0.35f * p) + (1.8f - 1.2f * p) * alea01();  // 0,6-2,4 s, puis 0,25-0,85 s
		}
	}

	// --- Événements ------------------------------------------------------------
	if (usureAvant < 50.0f && m_usure >= 50.0f) evts |= EVT_MOTEUR_FATIGUE;
	if (usureAvant < 80.0f && m_usure >= 80.0f) evts |= EVT_MOTEUR_AGONIE;
	if (usureAvant < 100.0f && m_usure >= 100.0f) evts |= EVT_MOTEUR_CASSE;
	if (!avantCreve && m_creveAvant) evts |= EVT_CREVAISON_AV;
	if (!arriereCreve && m_creveArriere) evts |= EVT_CREVAISON_AR;
	return evts;
}

float ModeleDegats::facteurGazMoteur() const
{
	float f = 1.0f;
	if (m_usure >= 100.0f) return 0.0f;
	// Perte de puissance progressive : 100 % jusqu'à 50 d'usure, « fatigue » à 80, « agonie » à 100
	if (m_usure >= 80.0f) {
		f = reglages.gazMoteurFatigue + (reglages.gazMoteurAgonie - reglages.gazMoteurFatigue) * (m_usure - 80.0f) / 20.0f;
		if (m_temps < m_finRate) f = 0.0f; // raté
	} else if (m_usure > 50.0f) {
		// La fatigue est sensible dès le franchissement du seuil.
		const float reste = (80.0f - m_usure) / 30.0f;
		f = reglages.gazMoteurFatigue + (1.0f - reglages.gazMoteurFatigue) * reste * reste;
	}
	return std::clamp(f, 0.0f, 1.0f);
}

float ModeleDegats::plafondGazCrevaison() const
{
	const float avant = m_creveAvant ? reglages.gazPneuAvant : 1.0f;
	const float arriere = m_creveArriere ? reglages.gazPneuArriere : 1.0f;
	return std::clamp(std::min(avant, arriere), 0.0f, 1.0f);
}

float ModeleDegats::facteurGaz() const
{
	return std::min(facteurGazMoteur(), plafondGazCrevaison());
}

float ModeleDegats::decalageDirection(float vitesse) const
{
	// Les effets de pneu grandissent avec la vitesse (plein effet à 54 km/h)
	const float echelle = std::clamp(vitesse / 15.0f, 0.0f, 1.0f);
	float d = 0.0f;
	if (m_creveAvant) {
		d += m_sensTirage * reglages.tirageAvant;
		d += reglages.tremblementAvant * std::sin(2.0f * PI * 2.5f * m_temps);
	}
	if (m_creveArriere)
		d += reglages.tremblementArriere * std::sin(2.0f * PI * 1.5f * m_temps + 1.0f);
	return std::clamp(d * echelle, -0.3f, 0.3f);
}
