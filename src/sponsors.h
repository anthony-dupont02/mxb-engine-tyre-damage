// MXB Engine & Tyre Damage - 3.1 : contrats de sponsors - cross6200 - GPL-3.0
// Chaque saison, 3 sponsors (fictifs) proposent un contrat. Un seul contrat à la fois.
// Réussi : prime en crédits ; les offres se renouvellent à la saison suivante.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sponsors
{
	enum Type { SANS_CASSE = 0, SANS_CREVAISON, TOP5, SANS_CHUTE, TERRAIN_DIFFICILE, NB_TYPES };
	constexpr int NB_OFFRES = 3;

	struct Modele { const char* marque; float objectif; int prime; };
	// Marques inventées (aucune vraie marque)
	constexpr Modele MODELES[NB_TYPES] = {
		{"Vortex Oil",   5.0f, 300},   // 5 sorties d'affilée sans casse moteur
		{"Gripline",    30.0f, 250},   // 30 km sans crevaison
		{"Apex Gear",    3.0f, 500},   // 3 courses virtuelles dans le top 5
		{"Ironbar",      3.0f, 250},   // 3 sorties d'affilée sans chute
		{"Dunefilter",  15.0f, 200},   // 15 km sur sable ou boue
	};

	struct Contrat
	{
		int type = -1;          // -1 = aucun
		float progres = 0.0f;
		bool actif() const { return type >= 0 && type < NB_TYPES; }
		float objectif() const { return actif() ? MODELES[type].objectif : 0.0f; }
		bool rempli() const { return actif() && progres >= objectif() - 1e-4f; }
	};

	// Les 3 offres d'une saison (types différents, tirés d'après le numéro de saison)
	inline void offres(int saison, int out[NB_OFFRES])
	{
		uint32_t s = static_cast<uint32_t>(saison) * 2654435761u + 12345u;
		int t[NB_TYPES];
		for (int i = 0; i < NB_TYPES; ++i) t[i] = i;
		for (int i = NB_TYPES - 1; i > 0; --i) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; const int j = static_cast<int>(s % static_cast<uint32_t>(i + 1)); std::swap(t[i], t[j]); }
		for (int i = 0; i < NB_OFFRES; ++i) out[i] = t[i];
	}

	// Suivi : retourne la prime gagnée (0 si le contrat n'est pas rempli à cet instant)
	struct Suivi
	{
		Contrat c;
		int accepter(int type) { if (c.actif() || type < 0 || type >= NB_TYPES) return 0; c.type = type; c.progres = 0.0f; return 1; }
		void abandonner() { c = Contrat{}; }
		// Fin d'une sortie en piste (au moins 2 min) : km roulés, casse moteur, crevaisons, chutes, terrain difficile
		int finSortie(float km, bool casseMoteur, int crevaisons, int chutes, bool terrainDifficile)
		{
			if (!c.actif() || !std::isfinite(km)) return 0;
			km = std::clamp(km, 0.0f, 200.0f);
			switch (c.type) {
			case SANS_CASSE: c.progres = casseMoteur ? 0.0f : c.progres + 1.0f; break;
			case SANS_CREVAISON: c.progres = crevaisons > 0 ? 0.0f : c.progres + km; break;
			case SANS_CHUTE: c.progres = chutes > 0 ? 0.0f : c.progres + 1.0f; break;
			case TERRAIN_DIFFICILE: if (terrainDifficile) c.progres += km; break;
			default: break;
			}
			return encaisser();
		}
		int finCourse(int place) { if (c.actif() && c.type == TOP5 && place >= 1 && place <= 5) c.progres += 1.0f; return encaisser(); }
		int encaisser()
		{
			if (!c.rempli()) return 0;
			const int p = MODELES[c.type].prime;
			c = Contrat{};
			return p;
		}
	};
}
