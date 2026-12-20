// ============================================================================
// chocs.h - Casses dues aux chutes (2.1) : radiateur percé, guidon tordu,
// et lunettes du pilote (boue, fissures, tear-off). Indépendant du jeu.
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

struct ReglagesChocs
{
	float vitesseChute = 15.0f;          // m/s : en dessous, une chute ne tord ni ne perce rien (comme le moteur)
	float multiplicateur = 1.0f;         // réglage « Dégâts des chutes » : 0 aucune, 1 légère, 2 forte
	float chanceRadiateur = 0.12f;       // chance de percer le radiateur sur une chute à vitesseChute (x mult.) ; 3.1 : 0,25 -> 0,12
	float chanceGuidon = 0.35f;          // chance de tordre le guidon
	float usureFuiteParSeconde = 0.35f;  // usure moteur (%/s) radiateur vide, pleine charge, solidité Normal
	int   lunettes = 1;                  // 0 désactivées, 1 boue des chutes, 2 chutes + roulage
	float vitesseLunettes = 6.0f;        // m/s : une chute plus rapide salit les lunettes
	float bouePlusParMinute = 0.06f;     // en roulant (lunettes = 2), à pleine vitesse
};

// Une tache de boue sur les lunettes (coordonnées de l'écran 0..1)
struct Tache { float x, y, taille, alpha, angle; };
// Une fissure (dessinée avec le sprite de fissure)
struct Fissure { float x, y, taille, angle; };

class ModeleChocs
{
public:
	static constexpr int MAX_TACHES = 28;
	static constexpr int MAX_FISSURES = 3;

	ReglagesChocs reglages;

	explicit ModeleChocs(uint32_t graine = 0x2468ACEu) : m_graine(graine ? graine : 1u) {}

	// Début d'une chute à la vitesse v (m/s). Retourne un masque : 1 radiateur percé, 2 guidon tordu,
	// 4 lunettes salies, 8 lunettes fissurées.
	int surChute(float v)
	{
		int r = 0;
		const float m = reglages.multiplicateur;
		if (m > 0.0f && v > reglages.vitesseChute) {
			const float force = std::min(2.0f, v / reglages.vitesseChute);   // 1 à 2
			if (hasard() < std::min(0.9f, reglages.chanceRadiateur * m * force)) {
				// Un côté (gauche ou droit) ; sur une très grosse chute, parfois les deux
				const int cote = hasard() < 0.5f ? 0 : 1;
				const bool lesDeux = force > 1.6f && hasard() < 0.35f;
				for (int i = 0; i < 2; ++i)
					if (i == cote || lesDeux)
						m_fuite[i] = std::min(100.0f, m_fuite[i] + 10.0f + 25.0f * force * (0.6f + 0.4f * hasard()));   // 3.1 : 20 + 35 -> 10 + 25
				r |= 1;
			}
			if (hasard() < std::min(0.9f, reglages.chanceGuidon * m * force)) {
				const float sens = (m_guidon != 0.0f) ? (m_guidon > 0.0f ? 1.0f : -1.0f) : (hasard() < 0.5f ? -1.0f : 1.0f);
				m_guidon = std::clamp(m_guidon + sens * (0.012f + 0.02f * force * hasard()), -GUIDON_MAX, GUIDON_MAX);
				r |= 2;
			}
		}
		if (reglages.lunettes > 0 && v > reglages.vitesseLunettes) {
			const float force = std::clamp((v - reglages.vitesseLunettes) / 15.0f, 0.2f, 1.0f);
			eclabousser(3 + static_cast<int>(7.0f * force), 0.9f);
			r |= 4;
			if (v > 2.0f * reglages.vitesseChute && m_nbFissures < MAX_FISSURES && hasard() < 0.5f) {
				Fissure& f = m_fissures[m_nbFissures++];
				f.x = 0.15f + 0.7f * hasard(); f.y = 0.12f + 0.6f * hasard();
				f.taille = 0.18f + 0.14f * hasard(); f.angle = hasard() * 6.2832f;
				r |= 8;
			}
		}
		return r;
	}

	// Roulage (lunettes = 2) : la boue des autres et du terrain s'accumule peu à peu
	void rouler(float vitesse, bool auSol, float dt)
	{
		if (reglages.lunettes < 2 || !auSol || vitesse < 3.0f) return;
		m_aEclabousser += reglages.bouePlusParMinute / 60.0f * std::min(1.0f, vitesse / 20.0f) * dt * 12.0f;
		while (m_aEclabousser >= 1.0f) { m_aEclabousser -= 1.0f; eclabousser(1, 0.55f); }
	}

	// Usure moteur à ajouter (%), radiateur percé : le moteur chauffe et s'use quand il tourne
	float usureMoteur(float charge, float multiplicateurMoteur, float multSurchauffe, float dt) const
	{
		const float f = fuite();
		if (f <= 0.0f) return 0.0f;
		return f / 100.0f * reglages.usureFuiteParSeconde * (0.3f + 0.7f * std::clamp(charge, 0.0f, 1.0f)) *
		       multiplicateurMoteur * multSurchauffe * dt;
	}

	// 0..1 : quantité de vapeur à l'écran
	float vapeur(float charge) const
	{
		if (fuite() < 10.0f) return 0.0f;
		return std::clamp(fuite() / 100.0f, 0.0f, 1.0f) * (0.35f + 0.65f * std::clamp(charge, 0.0f, 1.0f));
	}

	void tearOff() { m_nbTaches = 0; m_aEclabousser = 0.0f; }          // la boue part, pas les fissures
	void nouvellesLunettes() { tearOff(); m_nbFissures = 0; }          // au stand
	void reparerRadiateur(int cote) { if (cote == 0 || cote == 1) m_fuite[cote] = 0.0f; }
	void reparerRadiateurs() { m_fuite[0] = m_fuite[1] = 0.0f; }
	void reparerGuidon() { m_guidon = 0.0f; }
	void restaurer(float fuiteGauche, float fuiteDroite, float guidon)
	{
		m_fuite[0] = std::clamp(fuiteGauche, 0.0f, 100.0f);
		m_fuite[1] = std::clamp(fuiteDroite, 0.0f, 100.0f);
		m_guidon = std::clamp(guidon, -GUIDON_MAX, GUIDON_MAX);
	}
	void percer(int cote, float pourcent) { if (cote == 0 || cote == 1) m_fuite[cote] = std::clamp(pourcent, 0.0f, 100.0f); }   // tests
	void tordre(float g) { m_guidon = std::clamp(g, -GUIDON_MAX, GUIDON_MAX); }       // tests

	// Les deux radiateurs (0 gauche, 1 droit) partagent le liquide : les fuites s'ajoutent
	float fuite() const { return std::min(100.0f, m_fuite[0] + m_fuite[1]); }
	float fuite(int cote) const { return (cote == 0 || cote == 1) ? m_fuite[cote] : 0.0f; }
	bool  radiateurPerce() const { return fuite() >= 1.0f; }
	bool  radiateurPerce(int cote) const { return fuite(cote) >= 1.0f; }
	float guidon() const { return m_guidon; }                         // ajouté à la direction (fraction du stick)
	bool  guidonTordu() const { return std::fabs(m_guidon) >= 0.005f; }
	int   nbTaches() const { return m_nbTaches; }
	const Tache& tache(int i) const { return m_taches[i]; }
	int   nbFissures() const { return m_nbFissures; }
	const Fissure& fissure(int i) const { return m_fissures[i]; }
	// 0..1 : part de l'écran couverte (approximative)
	float couverture() const
	{
		float c = 0.0f;
		for (int i = 0; i < m_nbTaches; ++i) c += m_taches[i].taille * m_taches[i].taille * m_taches[i].alpha;
		return std::min(1.0f, c * 1.6f);
	}

	static constexpr float GUIDON_MAX = 0.08f;

private:
	float hasard() { m_graine = m_graine * 1664525u + 1013904223u; return static_cast<float>(m_graine >> 8) / 16777216.0f; }

	void eclabousser(int n, float alphaMax)
	{
		for (int k = 0; k < n; ++k) {
			Tache t;
			// Plutôt sur les bords et en bas, le centre reste en partie lisible
			float x = hasard(), y = hasard();
			if (hasard() < 0.6f) {
				const float cote = hasard();
				if (cote < 0.35f) x = 0.12f * hasard();
				else if (cote < 0.7f) x = 1.0f - 0.12f * hasard();
				else y = 0.72f + 0.28f * hasard();
			}
			const bool centre = std::fabs(x - 0.5f) < 0.18f && std::fabs(y - 0.45f) < 0.18f;
			t.x = x; t.y = y;
			t.taille = (centre ? 0.035f : 0.05f) + (centre ? 0.035f : 0.09f) * hasard();
			t.alpha = std::min(alphaMax, 0.45f + 0.5f * hasard());
			t.angle = hasard() * 6.2832f;
			if (m_nbTaches < MAX_TACHES) m_taches[m_nbTaches++] = t;
			else m_taches[static_cast<int>(hasard() * MAX_TACHES) % MAX_TACHES] = t;
		}
	}

	uint32_t m_graine;
	float m_fuite[2] = {0.0f, 0.0f};   // % : radiateurs percés (0 gauche, 1 droit)
	float m_guidon = 0.0f;     // décalage de direction
	Tache m_taches[MAX_TACHES] = {};
	int   m_nbTaches = 0;
	Fissure m_fissures[MAX_FISSURES] = {};
	int   m_nbFissures = 0;
	float m_aEclabousser = 0.0f;
};
