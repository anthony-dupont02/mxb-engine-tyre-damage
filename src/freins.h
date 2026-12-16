// ============================================================================
// freins.h - Freins qui chauffent (perte d'efficacité passagère) et qui s'usent
// (perte durable, jusqu'à la réparation). Sans dépendance au jeu : testable.
// 3.1 : plaquettes et disques séparés. Les plaquettes s'usent vite ; le disque
// environ 5 fois moins, mais bien plus vite quand les plaquettes sont finies
// (métal contre métal) ou qu'il surchauffe. Un disque usé freine un peu moins
// et chauffe plus vite (il est plus fin).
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
	float usureDisque = 0.2f;            // 3.1 : usure du disque par rapport aux plaquettes
	float multiplicateurDisque = 1.0f;   // 3.1 : solidité + pièce renforcée / d'occasion du disque
	float plaquettesFinies = 90.0f;      // 3.1 : au-delà, le disque s'use jusqu'à 5 fois plus vite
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
		m_chaleur += reglages.chauffe * reglages.multiplicateurChauffe * (1.0f + 0.6f * m_disque / 100.0f) * puissance * dt;
		m_chaleur -= reglages.refroidissement * m_chaleur * (0.3f + v / 30.0f) * dt;
		m_chaleur = std::clamp(m_chaleur, 0.0f, 1.0f);
		// Des freins chauds s'usent jusqu'à 2 fois plus vite
		const float surchauffe = std::max(0.0f, m_chaleur - 0.5f) * 2.0f;
		m_usure += reglages.usureParSeconde * reglages.multiplicateurUsure * puissance * (1.0f + surchauffe) * dt;
		m_usure = std::clamp(m_usure, 0.0f, 100.0f);
		// 3.1 : disque. Plaquettes finies = métal contre métal (jusqu'à x5 à 100 %)
		const float metal = m_usure > reglages.plaquettesFinies ? 1.0f + 4.0f * (m_usure - reglages.plaquettesFinies) / (100.0f - reglages.plaquettesFinies) : 1.0f;
		m_disque += reglages.usureParSeconde * reglages.usureDisque * reglages.multiplicateurDisque * reglages.multiplicateurUsure
		            * puissance * (1.0f + surchauffe) * metal * dt;
		m_disque = std::clamp(m_disque, 0.0f, 100.0f);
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

	// 3.1 : un disque usé (au-delà de 50 %) freine jusqu'à 15 % de moins
	float facteurDisque() const { return m_disque <= 50.0f ? 1.0f : 1.0f - 0.15f * (m_disque - 50.0f) / 50.0f; }

	float facteur() const { return std::min(facteurChaleur(), facteurUsure() * facteurDisque()); }

	bool  chauds() const { return m_chaleur > 0.5f; }
	float chaleur() const { return m_chaleur; }
	float usure() const { return m_usure; }
	float disque() const { return m_disque; }   // 3.1 : usure du disque, %
	float pire() const { return std::max(m_usure, m_disque); }   // pour les voyants et les barres
	bool  metalContreMetal() const { return m_usure > reglages.plaquettesFinies; }
	void  reparer() { m_chaleur = 0.0f; m_usure = 0.0f; m_disque = 0.0f; }   // freins complets
	void  reparerPlaquettes() { m_usure = 0.0f; }
	void  reparerDisque() { m_disque = 0.0f; }
	void  user(float pourcent) { m_usure = std::clamp(pourcent, 0.0f, 100.0f); }   // plaquettes (sauvegarde, tests)
	void  userDisque(float pourcent) { m_disque = std::clamp(pourcent, 0.0f, 100.0f); }

private:
	float m_chaleur = 0.0f;   // 0..1
	float m_usure = 0.0f;     // % (plaquettes)
	float m_disque = 0.0f;    // % (3.1 : disque)
};
