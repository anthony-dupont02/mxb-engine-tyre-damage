// ============================================================================
// mecanique.h - 3.0 Bêta 3.2 (Claude) : roues (jante voilée, rayons, roulements),
// refroidissement (niveau de liquide, température estimée), échappement cabossé,
// gravité des chutes, estimations pour le HUD. Indépendant du jeu (testable).
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Gravité d'une chute selon la vitesse (m/s)
enum GraviteChute { CHUTE_AUCUNE = 0, CHUTE_LEGERE = 1, CHUTE_GROSSE = 2, CHUTE_TRES_GROSSE = 3 };
inline GraviteChute graviteChute(float v)
{
	if (!std::isfinite(v) || v < 6.0f) return CHUTE_AUCUNE;     // < 22 km/h
	if (v < 12.0f) return CHUTE_LEGERE;                         // < 43 km/h
	if (v < 20.0f) return CHUTE_GROSSE;                         // < 72 km/h
	return CHUTE_TRES_GROSSE;
}

// Petit générateur pseudo-aléatoire reproductible (tests)
class Hasard
{
public:
	explicit Hasard(uint32_t graine) : m_g(graine ? graine : 1u) {}
	float operator()() { m_g = m_g * 1664525u + 1013904223u; return static_cast<float>(m_g >> 8) / 16777216.0f; }
private:
	uint32_t m_g;
};

// --- Roues : 0 avant, 1 arrière ---------------------------------------------
// Voile de jante (gros choc, chute), rayons abîmés (la jante se voile plus vite)
// et roulement usé (au-delà de 70 %, la roue a du jeu).
class ModeleRoues
{
public:
	struct Reglages {
		float multiplicateur = 1.0f;          // Fragile 6 ... Désactivé 0 (même réglage que filtre et joints)
		// 3.1 : seuils par roue. La fourche (avant) bouge bien plus vite que l'amortisseur arrière
		// (pas de biellette) : au même seuil, la jante avant se voilait à presque chaque grosse réception.
		float seuilChoc[2] = {11.5f, 9.5f};      // m/s de suspension : au-dessus, la jante encaisse (avant, arrière) ; 3.1 : 10,5 / 8 -> 11,5 / 9,5
		float voileParChoc[2] = {1.3f, 2.0f};    // % par m/s au-dessus du seuil (3.8 : 5 -> 3,5 ; 3.1 : 2 / 3,5 -> 1,3 / 2)
		float rayonsParChoc[2] = {1.8f, 2.8f};   // % par m/s au-dessus du seuil (3.1 : 2,5 / 4 -> 1,8 / 2,8)
		float roulementParSeconde = 100.0f / (12.0f * 3600.0f);   // Normal : ~12 h à 15 m/s
	} reglages;
	float renfort[2] = {1.0f, 1.0f};          // pièces renforcées : 0,6

	// Réception : vitesse de suspension (m/s)
	void reception(int roue, float choc)
	{
		if (!roueValide(roue) || reglages.multiplicateur <= 0.0f || !std::isfinite(choc) || choc <= reglages.seuilChoc[roue]) return;
		const float exces = (choc - reglages.seuilChoc[roue]) * reglages.multiplicateur * renfort[roue];
		m_rayons[roue] = std::min(100.0f, m_rayons[roue] + exces * reglages.rayonsParChoc[roue]);
		m_voile[roue] = std::min(100.0f, m_voile[roue] + exces * reglages.voileParChoc[roue] * (1.0f + m_rayons[roue] / 100.0f));
	}
	// Chute : force 0..1
	void chute(int roue, float force)
	{
		if (!roueValide(roue) || !std::isfinite(force) || force <= 0.0f) return;
		const float f = std::min(1.0f, force) * renfort[roue];
		// 3.8 : base réduite (15 -> 4 %, 10 -> 5 %) : une chute à peine au-dessus du seuil ne voile plus la jante
		m_voile[roue] = std::min(100.0f, m_voile[roue] + 3.0f + 30.0f * f);   // 3.1 : 4 + 45 -> 3 + 30
		m_rayons[roue] = std::min(100.0f, m_rayons[roue] + 4.0f + 22.0f * f);
	}
	// Roulage : les roulements s'usent ; des rayons très abîmés laissent la jante se voiler peu à peu
	void rouler(float vitesse, float dt)
	{
		if (reglages.multiplicateur <= 0.0f || !std::isfinite(vitesse) || vitesse < 1.0f || dt <= 0.0f) return;
		const float km = std::min(2.0f, vitesse / 15.0f);
		for (int r = 0; r < 2; ++r) {
			m_roulement[r] = std::min(100.0f, m_roulement[r] + reglages.roulementParSeconde * reglages.multiplicateur * renfort[r] * km * dt);
			if (m_rayons[r] > 70.0f) m_voile[r] = std::min(100.0f, m_voile[r] + 0.02f * (m_rayons[r] - 70.0f) / 30.0f * km * dt);
			// 3.3 : dégâts progressifs. Une jante très voilée s'aggrave en roulant ;
			// un roulement avec beaucoup de jeu finit par marquer la jante.
			if (m_voile[r] > 30.0f) m_voile[r] = std::min(100.0f, m_voile[r] + 0.004f * (m_voile[r] - 30.0f) / 70.0f * km * dt * reglages.multiplicateur);
			if (m_roulement[r] > 85.0f) m_voile[r] = std::min(100.0f, m_voile[r] + 0.003f * km * dt * reglages.multiplicateur);
		}
		m_angle += vitesse / 0.31f * dt;
		if (m_angle > 6283.0f) m_angle = std::fmod(m_angle, 6.2832f);
	}

	float voile(int r) const { return roueValide(r) ? m_voile[r] : 0.0f; }
	float rayons(int r) const { return roueValide(r) ? m_rayons[r] : 0.0f; }
	float roulement(int r) const { return roueValide(r) ? m_roulement[r] : 0.0f; }
	bool  jeu(int r) const { return roulement(r) >= 70.0f; }
	bool  voilee(int r) const { return voile(r) >= 10.0f; }
	bool  abimee(int r) const { return voilee(r) || rayons(r) >= 40.0f; }

	// 0..1 : vibration de la roue (manette), grandit avec la vitesse
	float vibration(int r, float vitesse) const
	{
		if (!roueValide(r)) return 0.0f;
		float a = m_voile[r] / 100.0f * 0.8f;
		if (jeu(r)) a += (m_roulement[r] - 70.0f) / 30.0f * 0.35f;
		return std::clamp(a, 0.0f, 1.0f) * std::clamp(vitesse / 15.0f, 0.0f, 1.0f);
	}
	// Jante avant voilée : la direction « bat » à chaque tour de roue (fraction du stick)
	float battementDirection(float vitesse) const
	{
		const float a = 0.015f * m_voile[0] / 100.0f + (jeu(0) ? 0.006f * (m_roulement[0] - 70.0f) / 30.0f : 0.0f);
		return a * std::clamp(vitesse / 8.0f, 0.0f, 1.0f) * std::sin(m_angle);
	}
	// Avant voilé : freinage moins efficace ; arrière voilé ou avec du jeu : motricité réduite
	float facteurFrein() const { return 1.0f - 0.15f * m_voile[0] / 100.0f - (jeu(0) ? 0.05f : 0.0f); }
	float facteurGaz() const { return 1.0f - 0.08f * m_voile[1] / 100.0f - (jeu(1) ? 0.05f * (m_roulement[1] - 70.0f) / 30.0f : 0.0f); }

	void reparerJante(int r) { if (roueValide(r)) { m_voile[r] = 0.0f; m_rayons[r] = 0.0f; } }
	void reparerRoulements() { m_roulement[0] = m_roulement[1] = 0.0f; }
	void restaurer(int r, float voile, float rayons, float roulement)
	{
		if (!roueValide(r)) return;
		m_voile[r] = borne(voile); m_rayons[r] = borne(rayons); m_roulement[r] = borne(roulement);
	}

private:
	static bool roueValide(int r) { return r == 0 || r == 1; }
	static float borne(float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 100.0f) : 0.0f; }
	float m_voile[2] = {0.0f, 0.0f}, m_rayons[2] = {0.0f, 0.0f}, m_roulement[2] = {0.0f, 0.0f};
	float m_angle = 0.0f;
};

// --- Refroidissement ---------------------------------------------------------
// Un radiateur percé vide le liquide quand le moteur tourne. Sous 70 % de liquide,
// le moteur chauffe plus que ce que le jeu indique : c'est une température ESTIMÉE
// (température réelle du jeu + supplément). Au-dessus de l'alarme : perte de puissance,
// et le moteur s'use (casse si on insiste), comme une vraie surchauffe.
class ModeleRefroidissement
{
public:
	struct Reglages {
		float vidangeParSeconde = 100.0f / 200.0f;  // %/s avec une fuite de 100 %, pleine charge (3.1 : vide en 200 s au lieu de 90)
		float supplementMax = 60.0f;                // °C de plus, réservoir vide, pleine charge (3.3.1 : 40 -> 60)
		float constanteTemps = 20.0f;               // s : montée et descente de la température
	} reglages;

	// fuite 0..100 (% des radiateurs), charge 0..1
	void mettreAJour(float fuite, bool moteurTourne, float charge, float dt)
	{
		if (dt <= 0.0f || !std::isfinite(dt)) return;
		charge = std::isfinite(charge) ? std::clamp(charge, 0.0f, 1.0f) : 0.0f;
		if (moteurTourne && std::isfinite(fuite) && fuite > 0.0f)
			m_niveau = std::max(0.0f, m_niveau - std::min(100.0f, fuite) / 100.0f * reglages.vidangeParSeconde * (0.5f + 0.5f * charge) * dt);
		const float manque = std::clamp((70.0f - m_niveau) / 70.0f, 0.0f, 1.0f);
		// 3.3.1 : même au ralenti, un moteur sans liquide chauffe (plancher 0,6)
		const float cible = moteurTourne ? reglages.supplementMax * std::pow(manque, 1.3f) * (0.6f + 0.4f * charge) : 0.0f;
		m_supplement += (cible - m_supplement) * std::min(1.0f, dt / reglages.constanteTemps);
	}
	// 3.3 : au-delà de l'alarme + 5 °C, le liquide bout et s'échappe (même sans fuite)
	void ebullition(float temperature, float alarme, float dt)
	{
		if (!std::isfinite(temperature) || !std::isfinite(alarme) || alarme <= 0.0f || dt <= 0.0f || temperature <= alarme + 5.0f) return;
		m_niveau = std::max(0.0f, m_niveau - 0.10f * std::min(1.0f, (temperature - alarme - 5.0f) / 10.0f + 0.2f) * dt);
	}
	float temperature(float reelle) const { return std::isfinite(reelle) ? reelle + m_supplement : reelle; }
	bool  estimee() const { return m_supplement > 0.5f; }
	float supplement() const { return m_supplement; }
	// Puissance : (3.3.1) le manque de liquide bride directement le moteur (jusqu'à -30 % réservoir vide),
	// et la surchauffe au-dessus de l'alarme ajoute jusqu'à -20 %. Alarme inconnue : 110 °C.
	float facteurGaz(float temperature, float alarme) const
	{
		const float manque = std::clamp((30.0f - m_niveau) / 30.0f, 0.0f, 1.0f);
		float f = 1.0f - 0.30f * manque;
		if (!std::isfinite(alarme) || alarme <= 0.0f) alarme = 110.0f;
		if (std::isfinite(temperature) && m_supplement > 0.5f && temperature > alarme)
			f *= 1.0f - 0.20f * std::min(1.0f, (temperature - alarme) / 20.0f);
		return f;
	}
	// 3.3.1 : usure moteur directe quand il n'y a presque plus de liquide (%/s), même sans alarme
	float usureMoteur(bool moteurTourne, float charge, float multMoteur, float dt) const
	{
		if (!moteurTourne || m_niveau >= 10.0f || dt <= 0.0f) return 0.0f;
		const float manque = (10.0f - m_niveau) / 10.0f;
		return 0.25f * manque * (0.3f + 0.7f * std::clamp(charge, 0.0f, 1.0f)) * std::max(0.0f, multMoteur) * dt;
	}
	float niveau() const { return m_niveau; }
	bool  bas() const { return m_niveau < 70.0f; }
	void  appoint() { m_niveau = 100.0f; }
	void  restaurer(float niveau) { m_niveau = std::isfinite(niveau) ? std::clamp(niveau, 0.0f, 100.0f) : 100.0f; m_supplement = 0.0f; }

private:
	float m_niveau = 100.0f, m_supplement = 0.0f;
};

// --- Échappement --------------------------------------------------------------
class ModeleEchappement
{
public:
	float renfort = 1.0f;
	void chute(float force)
	{
		if (!std::isfinite(force) || force <= 0.0f) return;
		m_cabosse = std::min(100.0f, m_cabosse + (20.0f + 50.0f * std::min(1.0f, force)) * renfort);
	}
	// Puissance : jusqu'à -15 % pot écrasé (3.3.1 : -8 % ne se sentait pas)
	float facteurGaz() const { return 1.0f - 0.15f * m_cabosse / 100.0f; }
	bool  abime() const { return m_cabosse >= 20.0f; }
	float cabosse() const { return m_cabosse; }
	// Pétarade au lâcher de gaz (pot fendu) : vrai si le son doit être joué
	bool petarade(float gazAvant, float gaz, float regime, float hasard)
	{
		// 3.3.1 : plus fréquent (aussi en donnant des coups de gaz à l'arrêt)
		const bool lacher = gazAvant > 0.45f && gaz < 0.2f && regime > 0.4f;
		if (!lacher || m_cabosse < 30.0f) return false;
		return hasard < 0.6f + 0.4f * (m_cabosse - 30.0f) / 70.0f;
	}
	// 3.3.1 : pot percé (60 % et plus) : bruit de pot crevé quand on accélère fort
	bool rale(float gaz, float regime) const
	{
		return m_cabosse >= 60.0f && gaz > 0.6f && regime > 0.35f;
	}
	void reparer() { m_cabosse = 0.0f; }
	void restaurer(float c) { m_cabosse = std::isfinite(c) ? std::clamp(c, 0.0f, 100.0f) : 0.0f; }

private:
	float m_cabosse = 0.0f;
};

// --- Estimations pour le HUD (affichées avec « ~ », jamais comme une mesure) ---
// Freins : chaleur du modèle 0..1 -> °C du disque (chauds à 0,5 : ~280 °C)
inline float tempFreinsEstimee(float chaleur) { return 60.0f + 440.0f * std::clamp(chaleur, 0.0f, 1.0f); }
// Embrayage : chaleur 0..1 -> °C (chaud à 0,6 : ~200 °C)
inline float tempEmbrayageEstimee(float chaleur) { return 50.0f + 250.0f * std::clamp(chaleur, 0.0f, 1.0f); }

// Pneus : pression estimée (bar) selon l'échauffement (vitesse, glissement)
class EstimationPneus
{
public:
	void mettreAJour(int roue, float vitesse, float glissement, float dt)
	{
		if ((roue != 0 && roue != 1) || dt <= 0.0f || !std::isfinite(dt)) return;
		const float cible = std::clamp((std::isfinite(vitesse) ? vitesse : 0.0f) / 25.0f + (std::isfinite(glissement) ? std::fabs(glissement) : 0.0f) / 5.0f, 0.0f, 1.0f);
		m_chauffe[roue] += (cible - m_chauffe[roue]) * std::min(1.0f, dt / 60.0f);
	}
	float pression(int roue, bool creve) const
	{
		if (roue != 0 && roue != 1) return 0.0f;
		return creve ? 0.0f : 0.90f + 0.12f * m_chauffe[roue];
	}
private:
	float m_chauffe[2] = {0.0f, 0.0f};
};

// Amortisseur arrière : s'échauffe quand la suspension travaille vite
class EstimationAmortisseur
{
public:
	void mettreAJour(float vitesseSuspension, float dt)
	{
		if (dt <= 0.0f || !std::isfinite(dt) || !std::isfinite(vitesseSuspension)) return;
		const float v = std::min(3.0f, std::fabs(vitesseSuspension));
		m_chaleur += 0.05f * v * v * dt;
		m_chaleur -= 0.01f * m_chaleur * dt;
		m_chaleur = std::clamp(m_chaleur, 0.0f, 1.0f);
	}
	float temperature() const { return 40.0f + 110.0f * m_chaleur; }   // °C estimés (huile)
	bool  chaud() const { return m_chaleur > 0.6f; }
	void  refroidir() { m_chaleur = 0.0f; }
private:
	float m_chaleur = 0.0f;
};

// Budget : historique de saison (dépenses, gains)
struct Saison
{
	int numero = 1, depenses = 0, gains = 0, budget = 0;   // budget 0 = sans limite
	int carburant = 0;                                     // 3.4 : dont carburant et huile (compris dans depenses)
	// 3.0 RC6 : championnat. manches = nombre de manches prévues (0 = pas de championnat)
	int manches = 0, courues = 0, points = 0, victoires = 0, podiums = 0;
	bool depasse() const { return budget > 0 && depenses > budget; }
	int  reste() const { return budget > 0 ? budget - depenses : 0; }
	bool championnatEnCours() const { return manches > 0 && courues < manches; }
	bool championnatFini() const { return manches > 0 && courues >= manches; }
	// Points de MXGP / AMA : 25, 22, 20, 18, 16, 15 ... 1 (20e) ; 0 au-delà ou en cas d'abandon
	static int pointsPlace(int place)
	{
		static const int P[20] = {25, 22, 20, 18, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
		return place >= 1 && place <= 20 ? P[place - 1] : 0;
	}
	// Compte une manche terminée (place 0 = abandon). Retourne les points marqués, ou -1 si pas de championnat en cours.
	int compterManche(int place)
	{
		if (!championnatEnCours()) return -1;
		const int pts = pointsPlace(place);
		++courues; points += pts;
		if (place == 1) ++victoires;
		if (place >= 1 && place <= 3) ++podiums;
		return pts;
	}
	void nouvelle() { ++numero; depenses = 0; gains = 0; carburant = 0; courues = 0; points = 0; victoires = 0; podiums = 0; }
};

// --- 3.3 : entretien préventif -----------------------------------------------
// Seuils « à prévoir » (avant la casse) : à partir de ces valeurs, le mod conseille
// de prévoir la pièce ; « à faire » = plan de l'atelier (seuils plus hauts).
struct SeuilPreventif { float aPrevoir, aFaire; };
inline bool aPrevoir(float usure, SeuilPreventif s) { return std::isfinite(usure) && usure >= s.aPrevoir && usure < s.aFaire; }

// --- 3.3 : style mécanique d'une sortie (0 = très doux, 100 = très dur) ---------
struct StyleSortie { float temps, rupteur, freinsChauds, patinage; int surregimes, receptionsDures; float km; };
inline int scoreStyle(const StyleSortie& s)
{
	if (!(s.temps > 60.0f)) return -1;   // trop court pour juger
	const float h = s.temps / 3600.0f;
	float score = 0.0f;
	score += std::min(35.0f, 100.0f * s.rupteur / s.temps * 3.0f);            // % du temps au rupteur
	score += std::min(20.0f, s.surregimes / h * 2.0f);                          // surrégimes par heure
	score += std::min(15.0f, 100.0f * s.freinsChauds / s.temps);                // freins chauds
	score += std::min(15.0f, 100.0f * s.patinage / s.temps * 2.0f);            // embrayage patiné
	score += std::min(15.0f, s.receptionsDures / std::max(1.0f, s.km) * 3.0f); // réceptions dures par km
	return static_cast<int>(std::clamp(score, 0.0f, 100.0f) + 0.5f);
}
