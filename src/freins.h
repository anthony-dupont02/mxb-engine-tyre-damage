// ============================================================================
// freins.h - Freins qui chauffent (perte d'efficacité passagère) et qui s'usent
// (perte durable, jusqu'à la réparation). Sans dépendance au jeu : testable.
// ============================================================================
#pragma once

#include <algorithm>

struct ReglagesFreins
{
	float chauffe = 0.15f;          // chaleur ajoutée par seconde, frein à fond à 72 km/h
	float refroidissement = 0.07f;  // fraction de la chaleur perdue par seconde (plus en roulant)
	float usureParSeconde = 0.25f;  // % d'usure par seconde, frein à fond à 72 km/h
	float multiplicateurUsure = 1.0f;    // solidité : 3 fragile, 1 normal, 0,5 solide, 0,25 très solide, 0 désactivés
	float multiplicateurChauffe = 1.0f;  // solidité : 1,5 fragile, 1 normal, 0,75 solide, 0,5 très solide, 0 désactivés
};

class ModeleFreins
{
public:
	ReglagesFreins reglages;

	// frein : 0..1 (le plus fort des deux freins), vitesse en m/s
	void mettreAJour(float frein, float vitesse, float dt)
	{
		frein = std::clamp(frein, 0.0f, 1.0f);
		const float v = std::max(0.0f, vitesse);
		const float puissance = frein * v / 20.0f;   // 1 = frein à fond à 72 km/h
		m_chaleur += reglages.chauffe * reglages.multiplicateurChauffe * puissance * dt;
		m_chaleur -= reglages.refroidissement * m_chaleur * (0.3f + v / 30.0f) * dt;
		m_chaleur = std::clamp(m_chaleur, 0.0f, 1.0f);
		// Des freins chauds s'usent jusqu'à 2 fois plus vite
		const float surchauffe = std::max(0.0f, m_chaleur - 0.5f) * 2.0f;
		m_usure += reglages.usureParSeconde * reglages.multiplicateurUsure * puissance * (1.0f + surchauffe) * dt;
		m_usure = std::clamp(m_usure, 0.0f, 100.0f);
	}

	float facteurChaleur() const
	{
		return m_chaleur > 0.5f ? 1.0f - 0.45f * (m_chaleur - 0.5f) / 0.5f : 1.0f;
	}

	float facteurUsure() const
	{
		// 35 % : intact ; 50 / 80 / 100 % : repères d'efficacité conservés.
		if (m_usure <= 35.0f) return 1.0f;
		if (m_usure < 50.0f) return 1.0f - 0.15f * (m_usure - 35.0f) / 15.0f;
		if (m_usure < 80.0f) return 0.85f - 0.15f * (m_usure - 50.0f) / 30.0f;
		return 0.7f - 0.2f * (m_usure - 80.0f) / 20.0f;
	}

	float facteur() const { return std::min(facteurChaleur(), facteurUsure()); }

	bool  chauds() const { return m_chaleur > 0.5f; }
	float chaleur() const { return m_chaleur; }
	float usure() const { return m_usure; }
	void  reparer() { m_chaleur = 0.0f; m_usure = 0.0f; }
	void  user(float pourcent) { m_usure = std::clamp(pourcent, 0.0f, 100.0f); }   // tests

private:
	float m_chaleur = 0.0f;   // 0..1
	float m_usure = 0.0f;     // %
};
