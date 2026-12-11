// MXB Rider Fatigue (test) - modèle du pilote : fatigue, bras tétanisés, blessures, soins.
// cross6200 - GPL-3.0. Logique pure (sans Windows) : testée sous Linux, réutilisable dans
// MXB Engine & Tyre Damage quand le test sera validé.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pilote
{
enum TypeBlessure { POIGNET_DROIT = 0, MAIN_GAUCHE, EPAULE, COTES, GENOU, CHEVILLE, COMMOTION, NB_TYPES };
enum Gravite { LEGERE = 1, MOYENNE = 2, GRAVE = 3 };

struct Blessure
{
	int type = POIGNET_DROIT;
	int gravite = LEGERE;
	double restant = 0.0;   // secondes de temps réel avant guérison
	int cote = 1;           // épaule : +1 / -1 (sens du tirage de la direction)
};

// Ce que la fatigue et les blessures FERAIENT aux commandes (le mod de test ne fait que l'afficher)
struct Effets
{
	float gazMax = 1.0f;       // gaz maximum (1 = plein gaz possible)
	float freinMax = 1.0f;     // frein maximum
	float direction = 0.0f;    // tirage de la direction (fraction du stick, signe = côté)
	float multFatigue = 1.0f;  // la fatigue monte plus vite
	bool  brasTetanises = false;
};

// Petit générateur reproductible (tests)
struct Hasard
{
	uint32_t etat;
	explicit Hasard(uint32_t graine = 0x9E3779B9u) : etat(graine ? graine : 1u) {}
	float operator()() { etat ^= etat << 13; etat ^= etat >> 17; etat ^= etat << 5; return (etat >> 8) * (1.0f / 16777216.0f); }
};

// Durées de guérison (temps réel) et prix des soins (crédits simulés), par gravité
constexpr double DUREE_GUERISON[4] = {0.0, 30.0 * 60.0, 6.0 * 3600.0, 48.0 * 3600.0};
constexpr int    PRIX_SOIN[4] = {0, 80, 300, 900};
constexpr int    MAX_BLESSURES = 6;
constexpr float  SEUIL_TETANIE = 65.0f;            // % de fatigue : bras tétanisés au-delà
constexpr float  MINUTES_FATIGUE = 35.0f;          // roulage normal jusqu'à 100 %
constexpr float  MINUTES_REPOS = 10.0f;            // repos complet de 100 % à 0

class ModelePilote
{
public:
	float intensite = 1.0f;   // 0,5 douce, 1 normale, 1,5 dure
	std::vector<Blessure> blessures;

	float fatigue() const { return m_fatigue; }
	void  fixerFatigue(float f) { m_fatigue = std::clamp(std::isfinite(f) ? f : 0.0f, 0.0f, 100.0f); }

	// En roulant : gaz, frein (0..1), braquage normalisé (0..1, valeur absolue)
	void rouler(float dt, float gaz, float frein, float braquage)
	{
		if (!(dt > 0.0f) || dt > 1.0f) return;
		const float charge = 0.55f + 0.35f * clamp01(gaz) + 0.25f * clamp01(frein) + 0.15f * clamp01(braquage);
		ajouter(100.0f / (MINUTES_FATIGUE * 60.0f) * charge * intensite * effets().multFatigue * dt);
	}
	// Réception (vitesse de suspension en m/s) : les grosses réceptions fatiguent
	void reception(float choc)
	{
		if (!std::isfinite(choc) || choc <= 2.5f) return;
		ajouter(std::min(4.0f, 0.6f * (choc - 2.5f)) * intensite * effets().multFatigue);
	}
	// À l'arrêt, au stand, dans les menus ou jeu fermé
	void reposer(double secondes)
	{
		if (!(secondes > 0.0)) return;
		const double baisse = 100.0 / (MINUTES_REPOS * 60.0) * secondes;
		m_fatigue = static_cast<float>(std::max(0.0, m_fatigue - baisse));
	}
	// Le temps réel passe : les blessures guérissent (même jeu fermé)
	void tempsReel(double secondes)
	{
		if (!(secondes > 0.0)) return;
		for (Blessure& b : blessures) b.restant -= secondes;
		blessures.erase(std::remove_if(blessures.begin(), blessures.end(), [](const Blessure& b) { return b.restant <= 0.0; }), blessures.end());
	}

	// Chute à la vitesse v (m/s). Retourne l'indice de la blessure créée ou aggravée, -1 sinon.
	int chute(float v, Hasard& h)
	{
		if (!std::isfinite(v) || v < 6.0f) { ajouter(2.0f); return -1; }   // < 22 km/h : on se relève
		const int crash = v < 12.0f ? 1 : v < 20.0f ? 2 : 3;               // légère, grosse, très grosse
		ajouter((crash == 1 ? 5.0f : crash == 2 ? 10.0f : 16.0f) * intensite);
		const float chance = std::min(0.95f, (crash == 1 ? 0.15f : crash == 2 ? 0.45f : 0.80f) * intensite);
		if (h() >= chance) return -1;
		// Gravité selon la chute
		const float r = h();
		int g = crash == 1 ? (r < 0.85f ? LEGERE : MOYENNE) : crash == 2 ? (r < 0.4f ? LEGERE : r < 0.9f ? MOYENNE : GRAVE)
		                                                  : (r < 0.6f ? MOYENNE : GRAVE);
		// Type : poignet et épaule les plus fréquents en MX
		static const float POIDS[NB_TYPES] = {0.22f, 0.12f, 0.20f, 0.12f, 0.12f, 0.12f, 0.10f};
		float t = h(), cumul = 0.0f; int type = NB_TYPES - 1;
		for (int i = 0; i < NB_TYPES; ++i) { cumul += POIDS[i]; if (t < cumul) { type = i; break; } }
		for (size_t i = 0; i < blessures.size(); ++i)
			if (blessures[i].type == type) {   // déjà blessé au même endroit : ça s'aggrave
				Blessure& b = blessures[i];
				b.gravite = std::min<int>(GRAVE, std::max(b.gravite, g) + 1);
				b.restant = DUREE_GUERISON[b.gravite];
				return static_cast<int>(i);
			}
		if (static_cast<int>(blessures.size()) >= MAX_BLESSURES) return -1;
		Blessure b; b.type = type; b.gravite = g; b.restant = DUREE_GUERISON[g]; b.cote = h() < 0.5f ? -1 : 1;
		blessures.push_back(b);
		return static_cast<int>(blessures.size()) - 1;
	}

	Effets effets() const
	{
		Effets e;
		for (const Blessure& b : blessures) {
			const int g = std::clamp(b.gravite, 1, 3);
			switch (b.type) {
			case POIGNET_DROIT: e.gazMax *= g == 1 ? 0.92f : g == 2 ? 0.80f : 0.65f; e.freinMax *= g == 1 ? 0.97f : g == 2 ? 0.90f : 0.80f; break;
			case MAIN_GAUCHE:   e.multFatigue *= 1.0f + 0.05f * g; break;   // embrayage : effet ressenti, pas de commande
			case EPAULE:        e.direction += b.cote * (g == 1 ? 0.02f : g == 2 ? 0.04f : 0.07f); e.multFatigue *= 1.0f + 0.05f * g; break;
			case COTES:         e.multFatigue *= g == 1 ? 1.3f : g == 2 ? 1.6f : 2.0f; break;
			case GENOU:         e.multFatigue *= 1.0f + 0.1f * g; e.freinMax *= g == 3 ? 0.92f : 1.0f; break;
			case CHEVILLE:      e.freinMax *= g == 1 ? 0.95f : g == 2 ? 0.88f : 0.80f; break;
			case COMMOTION:     e.multFatigue *= g == 1 ? 1.5f : g == 2 ? 2.0f : 2.5f; break;
			default: break;
			}
		}
		if (m_fatigue > SEUIL_TETANIE) {   // bras tétanisés : on serre moins fort
			const float t = std::min(1.0f, (m_fatigue - SEUIL_TETANIE) / (100.0f - SEUIL_TETANIE));
			e.brasTetanises = true;
			e.gazMax *= 1.0f - 0.20f * t;
			e.freinMax *= 1.0f - 0.25f * t;
		}
		e.direction = std::clamp(e.direction, -0.10f, 0.10f);
		return e;
	}

	int prixSoin(size_t i) const { return i < blessures.size() ? PRIX_SOIN[std::clamp(blessures[i].gravite, 1, 3)] : 0; }
	// Soins : légère et moyenne guéries tout de suite ; grave : redevient moyenne, il reste un quart du temps
	void soigner(size_t i)
	{
		if (i >= blessures.size()) return;
		Blessure& b = blessures[i];
		if (b.gravite < GRAVE) { blessures.erase(blessures.begin() + static_cast<long>(i)); return; }
		b.gravite = MOYENNE;
		b.restant = std::min(b.restant * 0.25, DUREE_GUERISON[MOYENNE]);
	}

private:
	float m_fatigue = 0.0f;
	void ajouter(float f) { if (std::isfinite(f) && f > 0.0f) m_fatigue = std::min(100.0f, m_fatigue + f); }
	static float clamp01(float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; }
};
}   // namespace pilote
