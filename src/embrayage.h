// ============================================================================
// embrayage.h - Embrayage qui chauffe quand on le fait patiner (départs,
// sorties de virage) et qui s'use quand il est trop chaud. Un embrayage usé
// patine : une partie des gaz ne passe plus. Sans dépendance au jeu : testable.
// ============================================================================
#pragma once

#include <algorithm>

struct ReglagesEmbrayage
{
	float chauffe = 0.12f;          // chaleur ajoutée par seconde, patinage complet à pleins gaz
	float refroidissement = 0.05f;  // fraction de la chaleur perdue par seconde
	float usureParSeconde = 2.0f;   // % par seconde au maximum de chaleur
	float usurePatinage = 0.2f;     // % par seconde de patinage complet, même froid (1.4)
	float multiplicateur = 1.0f;    // usure : 4 fragile, 1 normal, 0,5 solide, 0,25 très solide, 0 désactivé
	float multiplicateurChauffe = 1.0f;   // chauffe : 1,6 fragile, 1 normal, 0,75 solide, 0,5 très solide, 0 désactivé
};

class ModeleEmbrayage
{
public:
	ReglagesEmbrayage reglages;

	// levier : 0 = embrayé, 1 = débrayé (m_fClutch) ; gaz 0..1 ; regime : fraction du rupteur
	// enCharge : une vitesse est passée et la roue arrière touche le sol
	void mettreAJour(float levier, float gaz, float regime, bool enCharge, float dt)
	{
		levier = std::clamp(levier, 0.0f, 1.0f);
		// Patinage : levier à mi-course (ni embrayé, ni débrayé), le plus fort vers 0,5
		float patinage = 0.0f;
		if (enCharge && levier > 0.05f && levier < 0.95f)
			patinage = 1.0f - std::abs(levier - 0.5f) / 0.45f;
		patinage *= std::clamp(gaz, 0.0f, 1.0f) * std::clamp(regime / 0.5f, 0.0f, 1.0f);
		m_patinage = patinage;   // 3.1 : pour le rodage
		m_patine = patinage > 0.05f;
		if (m_patine) m_tempsPatinage += dt;

		m_chaleur += reglages.chauffe * reglages.multiplicateurChauffe * patinage * dt;
		m_chaleur -= reglages.refroidissement * m_chaleur * dt;
		m_chaleur = std::clamp(m_chaleur, 0.0f, 1.0f);
		// Usure seulement quand il est chaud (au-dessus de 0,4)
		if (m_chaleur > 0.4f)
			m_usure += reglages.usureParSeconde * reglages.multiplicateur * (m_chaleur - 0.4f) / 0.6f * dt;
		// Chaque patinage use un peu les disques, même froids
		m_usure += reglages.usurePatinage * reglages.multiplicateur * patinage * dt;
		m_usure = std::clamp(m_usure, 0.0f, 100.0f);
	}

	// Part des gaz qui passe encore : 1 = normal ; un embrayage usé patine
	float facteurGaz() const
	{
		if (m_usure <= 35.0f) return 1.0f;
		if (m_usure < 50.0f) return 1.0f - 0.12f * (m_usure - 35.0f) / 15.0f;
		if (m_usure < 80.0f) return 0.88f - 0.18f * (m_usure - 50.0f) / 30.0f;
		return 0.7f - 0.25f * (m_usure - 80.0f) / 20.0f;
	}

	bool  chaud() const { return m_chaleur > 0.6f; }
	bool  patine() const { return m_patine; }
	float chaleur() const { return m_chaleur; }
	float usure() const { return m_usure; }
	float patinage() const { return m_patinage; }   // 3.1 : dernier patinage (0..1)
	float tempsPatinage() const { return m_tempsPatinage; }
	void  remettreCompteurs() { m_tempsPatinage = 0.0f; }
	void  reparer() { m_chaleur = 0.0f; m_usure = 0.0f; }
	void  user(float pourcent) { m_usure = std::clamp(pourcent, 0.0f, 100.0f); }

private:
	float m_patinage = 0.0f;
	float m_chaleur = 0.0f;   // 0..1
	float m_usure = 0.0f;     // %
	float m_tempsPatinage = 0.0f;
	bool  m_patine = false;
};
