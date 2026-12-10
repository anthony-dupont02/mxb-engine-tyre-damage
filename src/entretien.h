// ============================================================================
// entretien.h - 3.0 Bêta 3.1 (Claude) : filtre à air et joints de fourche.
// Indépendant du jeu (testable).
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>

// Filtre à air : s'encrasse en roulant, plus vite à pleins gaz et quand la roue
// arrière patine (projections). Au-delà de 40 % le moteur respire moins bien.
class ModeleFiltre
{
public:
	struct Reglages {
		float multiplicateur = 1.0f;               // Fragile 6, Normal 1, Solide 0.5, Très solide 0.25, Désactivé 0
		float encrassementParSeconde = 100.0f / (3.0f * 3600.0f);   // Normal : ~3 h de roulage mixte jusqu'à 100 %
		float usureMoteurMax = 0.004f;             // %/s d'usure moteur en plus à 100 %, pleine charge (poussière)
	} reglages;

	// vitesse et glissement arrière en m/s, gaz 0..1
	void mettreAJour(float vitesse, float gaz, float glissementArriere, bool auSol, float dt)
	{
		if (reglages.multiplicateur <= 0.0f || vitesse < 1.0f || dt <= 0.0f) return;
		const float charge = 0.4f + 0.6f * std::clamp(gaz, 0.0f, 1.0f);
		const float projections = auSol ? 1.0f + std::min(2.0f, std::max(0.0f, glissementArriere) / 3.0f) : 0.6f;
		m_encrassement = std::min(100.0f, m_encrassement + reglages.encrassementParSeconde * charge * projections * reglages.multiplicateur * dt);
	}

	// Puissance : 100 % jusqu'à 40 % d'encrassement, puis jusqu'à -10 % à 100 %
	float facteurGaz() const
	{
		if (m_encrassement <= 40.0f) return 1.0f;
		return 1.0f - 0.10f * (m_encrassement - 40.0f) / 60.0f;
	}

	// Poussière qui passe : un peu d'usure moteur en plus au-delà de 70 %
	float usureMoteur(float charge, float multiplicateurMoteur, float dt) const
	{
		if (m_encrassement <= 70.0f) return 0.0f;
		return reglages.usureMoteurMax * (m_encrassement - 70.0f) / 30.0f * std::clamp(charge, 0.0f, 1.0f) * multiplicateurMoteur * dt;
	}

	float encrassement() const { return m_encrassement; }
	void nettoyer() { m_encrassement = 0.0f; }
	void restaurer(float e) { m_encrassement = std::isfinite(e) ? std::clamp(e, 0.0f, 100.0f) : 0.0f; }

private:
	float m_encrassement = 0.0f;
};

// Joints de fourche : s'usent avec les heures et les réceptions dures. À partir de
// 60 % ils fuient : la fourche talonne plus fort et le pneu avant crève plus facilement.
class ModeleJoints
{
public:
	struct Reglages {
		float multiplicateur = 1.0f;
		float usureParSeconde = 100.0f / (8.0f * 3600.0f);   // Normal : ~8 h de roulage
		float seuilChoc = 6.0f;                              // m/s : réception dure
		float usureParChoc = 0.8f;                           // % par m/s au-dessus du seuil
	} reglages;

	void mettreAJour(bool roule, float dt)
	{
		if (!roule || reglages.multiplicateur <= 0.0f || dt <= 0.0f) return;
		m_usure = std::min(100.0f, m_usure + reglages.usureParSeconde * reglages.multiplicateur * dt);
	}

	// Réception de la roue avant (vitesse de suspension en m/s)
	void reception(float choc)
	{
		if (reglages.multiplicateur <= 0.0f || !std::isfinite(choc) || choc <= reglages.seuilChoc) return;
		m_usure = std::min(100.0f, m_usure + (choc - reglages.seuilChoc) * reglages.usureParChoc * reglages.multiplicateur);
	}

	bool fuient() const { return m_usure >= 60.0f; }
	// Multiplie le seuil de crevaison avant : 1 jusqu'à 60 %, puis jusqu'à 0,7 à 100 %
	float facteurSeuilAvant() const
	{
		if (m_usure <= 60.0f) return 1.0f;
		return 1.0f - 0.30f * (m_usure - 60.0f) / 40.0f;
	}

	float usure() const { return m_usure; }
	void reparer() { m_usure = 0.0f; }
	void restaurer(float u) { m_usure = std::isfinite(u) ? std::clamp(u, 0.0f, 100.0f) : 0.0f; }

private:
	float m_usure = 0.0f;
};

// Gains selon la place à l'arrivée d'une manche (1 = vainqueur)
inline int gainPlace(int place, int partants)
{
	static const int GAINS[10] = {300, 200, 150, 100, 100, 50, 50, 50, 50, 50};
	if (partants < 2 || place < 1 || place > 10 || place > partants) return 0;
	return GAINS[place - 1];
}
