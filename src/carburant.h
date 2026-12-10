// ============================================================================
// carburant.h - 3.0 Bêta 3.4 (Claude) : ravitaillement et huile.
// La consommation reste celle du jeu (m_fFuel, m_fMaxFuel de l'API officielle).
// Le mod ne touche jamais au réservoir : il LIT le niveau, estime la conso et
// l'autonomie, et compte les pleins faits dans le jeu (niveau qui remonte) pour
// les payer avec le stock de l'atelier ou les crédits. Indépendant du jeu (testable).
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>

class SuiviCarburant
{
public:
	// Niveau lu dans la télémétrie. Retourne les litres ajoutés depuis la dernière lecture
	// (plein fait dans le jeu ou réservoir remis au départ d'une session), 0 sinon.
	float lire(float litres, float capacite, bool roule, float dt)
	{
		if (!std::isfinite(litres) || litres < 0.0f) return 0.0f;
		m_capacite = std::isfinite(capacite) && capacite > 0.0f ? capacite : m_capacite;
		float ajout = 0.0f;
		if (roule && dt > 0.0f) m_tempsRoule += dt;
		if (m_dernier >= 0.0f) {
			const float d = litres - m_dernier;
			if (d > SEUIL_PLEIN) ajout = d;
			else if (d < 0.0f && roule && dt > 0.0f && -d < 0.05f) {   // consommation (bornée : pas de saut)
				m_litresConsommes += -d;
				m_tempsMesure += dt;
			}
			else if (d < -SEUIL_PLEIN) {
				// 3.8 : baisse brutale (réservoir réduit au garage, ou lecture fausse d'une image
				// au retour au stand / changement de session). Elle n'est prise comme nouvelle
				// référence qu'après CONFIRMATION_BAISSE lectures stables : une valeur fausse
				// isolée (0 L puis plein) ne fait donc jamais payer un plein en trop.
				if (m_baisseLectures > 0 && std::fabs(litres - m_baisseNiveau) < 0.05f) ++m_baisseLectures;
				else { m_baisseNiveau = litres; m_baisseLectures = 1; }
				if (m_baisseLectures < CONFIRMATION_BAISSE) return 0.0f;
			}
		}
		m_baisseLectures = 0;
		m_dernier = litres;
		return ajout;
	}
	// Litres par heure de roulage (0 tant que la mesure est trop courte)
	float consommation() const { return m_tempsMesure > 60.0f ? m_litresConsommes / (m_tempsMesure / 3600.0f) : m_consoMemorisee; }
	// Le jeu consomme-t-il ? (après 3 min de roulage sans baisse : non)
	bool jeuConsomme() const { return m_litresConsommes > 0.01f || m_tempsRoule < 180.0f || m_consoMemorisee > 0.0f; }
	float niveau() const { return std::max(0.0f, m_dernier); }
	float capacite() const { return m_capacite; }
	float pourcent() const { return m_capacite > 0.0f ? 100.0f * niveau() / m_capacite : 100.0f; }
	// Autonomie en minutes (-1 = inconnue)
	float autonomie() const
	{
		const float c = consommation();
		return c > 0.05f && m_dernier >= 0.0f ? 60.0f * m_dernier / c : -1.0f;
	}
	// 0 suffisant, 1 prévoir (25 %), 2 réserve (10 %), 3 panne sèche imminente (5 %)
	int alerte() const
	{
		if (m_capacite <= 0.0f || m_dernier < 0.0f || !jeuConsomme()) return 0;
		const float p = pourcent();
		return p <= 5.0f ? 3 : p <= 10.0f ? 2 : p <= 25.0f ? 1 : 0;
	}
	// Mémoire par moto : dernier niveau connu et conso moyenne
	void restaurer(float dernier, float conso)
	{
		m_dernier = std::isfinite(dernier) && dernier >= 0.0f ? dernier : -1.0f;
		m_consoMemorisee = std::isfinite(conso) ? std::clamp(conso, 0.0f, 60.0f) : 0.0f;
		m_litresConsommes = 0.0f; m_tempsMesure = 0.0f; m_tempsRoule = 0.0f; m_baisseLectures = 0;
	}
	float dernier() const { return m_dernier; }
	float consoAMemoriser() const { return m_tempsMesure > 60.0f ? consommation() : m_consoMemorisee; }
	float litresConsommes() const { return m_litresConsommes; }

	static constexpr float SEUIL_PLEIN = 0.05f;   // litres : en dessous, c'est du bruit
	static constexpr int CONFIRMATION_BAISSE = 50; // 3.8 : lectures (0,5 s à 100 Hz) avant d'accepter une baisse brutale

private:
	float m_dernier = -1.0f, m_capacite = 0.0f;
	float m_litresConsommes = 0.0f, m_tempsMesure = 0.0f, m_tempsRoule = 0.0f, m_consoMemorisee = 0.0f;
	float m_baisseNiveau = 0.0f; int m_baisseLectures = 0;   // 3.8 : baisse brutale en attente de confirmation
};

// Paiement d'un plein : stock de l'atelier d'abord, puis crédits, puis dette
struct PaiementPlein { float duStock = 0.0f, achetes = 0.0f; int cout = 0, dette = 0; };
inline PaiementPlein payerPlein(float litres, float& stock, int& credits, int prixLitre)
{
	PaiementPlein p;
	if (!std::isfinite(litres) || litres <= 0.0f) return p;
	p.duStock = std::min(std::max(0.0f, stock), litres);
	stock -= p.duStock;
	p.achetes = litres - p.duStock;
	const int du = static_cast<int>(std::ceil(p.achetes * std::max(0, prixLitre) - 0.001f));
	p.cout = std::min(std::max(0, credits), du);
	credits -= p.cout;
	p.dette = du - p.cout;
	return p;
}

// Huile : 2T = mélange (huile consommée avec l'essence), 4T = vidange selon les heures
constexpr float RATIO_MELANGE_2T = 1.0f / 40.0f;   // 2,5 % : 0,025 L d'huile par litre d'essence
class HuileMoteur4T
{
public:
	float heuresVidange = 6.0f;                     // Normal
	void rouler(float dtHeures, float charge) { if (dtHeures > 0.0f && std::isfinite(dtHeures)) m_heures += dtHeures * (0.7f + 0.6f * std::clamp(charge, 0.0f, 1.0f)); }
	float usure() const { return heuresVidange > 0.0f ? std::min(150.0f, 100.0f * m_heures / heuresVidange) : 0.0f; }
	bool  aFaire() const { return usure() >= 100.0f; }
	// Huile usée au-delà de la vidange : le moteur s'use plus (%/s, à ajouter)
	float usureMoteur(float charge, float multMoteur, float dt) const
	{
		const float u = usure();
		if (u <= 100.0f || dt <= 0.0f) return 0.0f;
		return 0.004f * (u - 100.0f) / 50.0f * (0.3f + 0.7f * std::clamp(charge, 0.0f, 1.0f)) * std::max(0.0f, multMoteur) * dt;
	}
	void vidanger() { m_heures = 0.0f; }
	void restaurer(float h) { m_heures = std::isfinite(h) ? std::clamp(h, 0.0f, 1000.0f) : 0.0f; }
	float heures() const { return m_heures; }
private:
	float m_heures = 0.0f;
};
