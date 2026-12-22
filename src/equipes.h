// MXB Race Team - 3.1 : contrats d'équipe (championnat virtuel) - cross6200 - GPL-3.0
// Des équipes inventées te proposent un contrat pour un championnat : un salaire à chaque
// manche courue, un objectif au classement final (prime s'il est atteint) et une remise sur
// les pièces. Les offres dépendent de ta réputation (0 à 5 étoiles), qui monte avec tes
// résultats et baisse si tu rates l'objectif de ton équipe.
#pragma once
#include <algorithm>

namespace equipes
{
	struct Equipe { const char* nom; int etoiles; int salaire; int objectif; int prime; int remise; };
	// Noms inventés (aucune vraie équipe ni marque). objectif = place maximum au général.
	constexpr int NB_EQUIPES = 5;
	constexpr Equipe EQUIPES[NB_EQUIPES] = {
		{"Crestline Racing", 0, 150, 10,  800, 10},
		{"Red Comet MX",     1, 300,  5, 1500, 15},
		{"Sandline Factory", 2, 500,  3, 2500, 20},
		{"Ironpeak Works",   3, 700,  2, 3500, 25},
		{"Vortex Factory",   4, 900,  1, 5000, 30},
	};
	constexpr int MAX_ETOILES = 5;

	// Étoiles méritées par un championnat fini : rang final et niveau (0 Amateur, 1 Pro, 2 Élite)
	inline int etoilesResultat(int rang, int niveau)
	{
		int e = rang <= 1 ? 3 : rang <= 3 ? 2 : rang <= 6 ? 1 : 0;
		if (rang <= 6) e += std::clamp(niveau, 0, 2);
		return std::clamp(e, 0, MAX_ETOILES);
	}

	struct Contrat
	{
		int equipe = -1;   // -1 = pilote privé
		bool actif() const { return equipe >= 0 && equipe < NB_EQUIPES; }
		const Equipe* e() const { return actif() ? &EQUIPES[equipe] : nullptr; }
		int salaire() const { return actif() ? EQUIPES[equipe].salaire : 0; }
		int remise() const { return actif() ? EQUIPES[equipe].remise : 0; }
	};

	struct Carriere
	{
		int etoiles = 0;
		Contrat c;
		// L'équipe t'ouvre ses portes ?
		bool accessible(int i) const { return i >= 0 && i < NB_EQUIPES && EQUIPES[i].etoiles <= etoiles; }
		bool signer(int i) { if (!accessible(i)) return false; c.equipe = i; return true; }
		void quitter() { c.equipe = -1; }
		// Prix d'une pièce avec la remise de l'équipe
		int prix(int base) const { return c.actif() ? std::max(1, (base * (100 - c.remise()) + 50) / 100) : base; }
		// Fin du championnat : retourne la prime (0 si objectif raté ou pas d'équipe) ; met à jour les étoiles.
		// Le contrat se termine dans tous les cas (on en signe un nouveau au championnat suivant).
		int finChampionnat(int rang, int niveau, bool* objectifAtteint = nullptr)
		{
			const int merite = etoilesResultat(rang, niveau);
			bool ok = false; int prime = 0;
			if (c.actif()) { ok = rang <= EQUIPES[c.equipe].objectif; if (ok) prime = EQUIPES[c.equipe].prime; }
			int e = std::max(merite, etoiles - 1);       // un mauvais championnat ne fait perdre qu'une étoile
			if (c.actif() && !ok) e = std::min(e, etoiles - 1);   // objectif raté : une étoile de moins
			etoiles = std::clamp(e, 0, MAX_ETOILES);
			if (objectifAtteint) *objectifAtteint = ok;
			c.equipe = -1;
			return prime;
		}
	};
}
