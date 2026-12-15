// ============================================================================
// usure.h - Usure des pneus et de la chaîne (1.5). Sans dépendance au jeu :
// testable. La crevaison reste gérée par ModeleDegats (atterrissages) ; un pneu
// usé crève plus facilement (seuil abaissé, voir seuilCrevaison()).
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>

// --- Pneu : s'use avec la distance, et surtout quand il glisse ---------------
struct ReglagesPneu
{
	float usureParKm = 0.6f;          // % par km roulé
	float usureGlissement = 0.009f;   // % par mètre de glissement (patinage, roue bloquée)
	float multiplicateur = 1.0f;      // solidité : 6 fragile, 1 normal, 0,5 solide, 0,25 très solide
};

class ModelePneu
{
public:
	ReglagesPneu reglages;

	// vitesse de la moto et de la roue en m/s ; auSol : la roue touche le sol
	void mettreAJour(float vitesse, float vitesseRoue, bool auSol, float dt)
	{
		if (!auSol) return;
		const float v = std::max(0.0f, vitesse);
		// Glissement au-delà d'1 m/s d'écart (en dessous : déformation normale du pneu)
		const float glisse = std::max(0.0f, std::fabs(vitesseRoue - v) - 1.0f);
		m_glissement = glisse;
		m_usure += reglages.multiplicateur * (reglages.usureParKm * v * dt / 1000.0f + reglages.usureGlissement * glisse * dt);
		m_usure = std::clamp(m_usure, 0.0f, 100.0f);
	}

	// Adhérence restante (1 = neuf) : baisse doucement à partir de 50 % d'usure
	float adherence() const
	{
		if (m_usure <= 50.0f) return 1.0f;
		if (m_usure <= 80.0f) return 1.0f - 0.08f * (m_usure - 50.0f) / 30.0f;
		return 0.92f - 0.07f * (m_usure - 80.0f) / 20.0f;   // 0,85 à 100 %
	}
	// Un pneu usé crève plus facilement : le seuil de choc baisse jusqu'à 60 %
	float seuilCrevaison() const { return 1.0f - 0.4f * m_usure / 100.0f; }

	float usure() const { return m_usure; }
	float glissement() const { return m_glissement; }
	void  reparer() { m_usure = 0.0f; }
	void  user(float pourcent) { m_usure = std::clamp(pourcent, 0.0f, 100.0f); }

private:
	float m_usure = 0.0f;
	float m_glissement = 0.0f;
};

// --- Chaîne : s'use avec les heures de roulage, plus vite à fond et en patinant
// 3.1 : graissage et tension. La graisse part en roulant (plus vite dans la boue et le sable) ;
// une chaîne sèche s'use jusqu'à 2 fois plus vite. En s'usant, la chaîne s'allonge : le jeu
// augmente et, à 80 %, elle saute sur la couronne même si elle n'est pas finie. Graisser et
// retendre (menu ATELIER) remet graisse à 100 % et jeu à 0. Une chaîne neuve est graissée et tendue.
struct ReglagesChaine
{
	float dureeHeures = 5.0f;       // durée de vie en roulage moyen (niveau Normal)
	float multiplicateur = 1.0f;    // 5 fragile (~1 h), 1 normal (~5 h), 0,5 solide (~10 h), 0,25 très solide (~20 h), 0 désactivée
	float graissageHeures = 1.5f;   // 3.1 : graisse partie en ~1 h 30 de roulage moyen (niveau Normal)
	float jeuParUsure = 2.5f;       // 3.1 : % de jeu gagné par % d'usure (80 % de jeu après ~32 % d'usure)
};

class ModeleChaine
{
public:
	ReglagesChaine reglages;

	// enPrise : une vitesse est passée et la moto roule ; gaz 0..1 ; glissement de la roue arrière (m/s)
	void mettreAJour(bool enPrise, float gaz, float glissement, float dt)
	{
		m_temps += dt;
		if (enPrise && m_usure < 100.0f && reglages.multiplicateur > 0.0f) {
			// Charge moyenne ~1 : gaz à moitié, un peu de patinage
			const float charge = 0.4f + 0.6f * std::clamp(gaz, 0.0f, 1.0f) + 0.5f * std::min(1.0f, glissement / 5.0f);
			const float secheresse = 1.0f + (100.0f - m_graissage) / 100.0f;   // 3.1 : x1 graissée, x2 sèche
			const float du = 100.0f / (reglages.dureeHeures * 3600.0f) * charge * reglages.multiplicateur * secheresse * dt;
			m_usure += du;
			m_jeu = std::min(100.0f, m_jeu + du * reglages.jeuParUsure);
			m_graissage = std::max(0.0f, m_graissage - 100.0f / (reglages.graissageHeures * 3600.0f) * (0.5f + 0.5f * charge) * reglages.multiplicateur * dt);
			if (m_usure >= 100.0f) { m_usure = 100.0f; m_cassee = true; }
		}
		// Chaîne détendue (usée ou pas retendue, 80 %) : elle saute de temps en temps sur la couronne
		const float jeu = jeuTotal();
		if (!m_cassee && jeu >= 80.0f && enPrise && gaz > 0.5f && m_temps >= m_prochainSaut) {
			const float p = (jeu - 80.0f) / 20.0f;
			m_finSaut = m_temps + 0.08f + 0.06f * p;
			m_prochainSaut = m_temps + (6.0f - 4.0f * p) * (0.5f + hasard());
		}
	}

	// Part des gaz transmise : 0 chaîne cassée, 0 pendant un saut de chaîne
	float facteurGaz() const
	{
		if (m_cassee) return 0.0f;
		if (m_temps < m_finSaut) return 0.0f;
		return 1.0f;
	}

	bool  cassee() const { return m_cassee; }
	float usure() const { return m_usure; }
	float graissage() const { return m_graissage; }   // 3.1 : 100 graissée, 0 sèche
	float jeu() const { return m_jeu; }               // 3.1 : 0 tendue, 100 très détendue (hors usure)
	float jeuTotal() const { return std::max(m_usure, m_jeu); }   // ce qui fait sauter la chaîne
	bool  aEntretenir() const { return !m_cassee && (m_graissage < 40.0f || m_jeu >= 50.0f); }
	void  entretenir() { m_graissage = 100.0f; m_jeu = 0.0f; }   // 3.1 : graisser et retendre
	void  restaurerEntretien(float graissage, float jeu)
	{
		m_graissage = std::isfinite(graissage) ? std::clamp(graissage, 0.0f, 100.0f) : 100.0f;
		m_jeu = std::isfinite(jeu) ? std::clamp(jeu, 0.0f, 100.0f) : 0.0f;
	}
	void  reparer() { m_usure = 0.0f; m_cassee = false; m_finSaut = 0.0f; entretenir(); }
	void  user(float pourcent) { m_usure = std::clamp(pourcent, 0.0f, 100.0f); m_cassee = m_usure >= 100.0f; }
	void  casser() { m_usure = 100.0f; m_cassee = true; }

private:
	float hasard() { m_graine = m_graine * 1664525u + 1013904223u; return static_cast<float>(m_graine >> 8) / 16777216.0f; }
	float m_usure = 0.0f, m_temps = 0.0f, m_finSaut = 0.0f, m_prochainSaut = 0.0f;
	float m_graissage = 100.0f, m_jeu = 0.0f;
	bool  m_cassee = false;
	unsigned m_graine = 12345u;
};
