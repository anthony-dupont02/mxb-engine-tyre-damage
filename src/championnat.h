// MXB Engine & Tyre Damage - 3.1 : championnat contre les pilotes virtuels - cross6200 - GPL-3.0
// Chaque course virtuelle terminée compte comme une manche. Les rivaux sont les mêmes toute
// la saison (même graine de grille) ; points de MXGP pour tout le monde, classement général,
// et prime de fin pour le podium (avec l'économie).
#pragma once
#include <algorithm>
#include <cstdint>
#include "course_virtuelle.h"

namespace champ
{
	constexpr int NB_CHOIX = 6;
	constexpr int MANCHES[NB_CHOIX] = {0, 4, 6, 8, 10, 12};
	constexpr int PRIME_FIN[3] = {5000, 3500, 2500};   // 3.2 : x3,3 ; multipliée par le niveau (Pro x2, Élite x3,5)
	constexpr int MAX = course::MAX_PILOTES + 1;

	inline int pointsPlace(int place)
	{
		static const int P[20] = {25, 22, 20, 18, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
		return place >= 1 && place <= 20 ? P[place - 1] : 0;
	}

	struct Rang { int indice; int points; };   // indice = pilote virtuel, nb = joueur

	struct Championnat
	{
		int manches = 0, courue = 0, nb = 12, niveau = 1, victoires = 0, podiums = 0;
		uint32_t graine = 1;
		int points[MAX] = {};   // points[nb] = joueur
		int placeManche[40] = {};   // place du joueur à chaque manche (0 = pas courue)
		int blessure[MAX] = {};     // 3.2 : manches qu'un pilote virtuel doit encore manquer (blessé)
		float forme[MAX] = {};      // 3.2 : forme d'un pilote virtuel, -1 (en crise) à +1 (en feu)
		int abandons[MAX] = {};     // 3.2 : abandons dans la saison

		bool actif() const { return manches > 0; }
		bool enCours() const { return manches > 0 && courue < manches; }
		bool fini() const { return manches > 0 && courue >= manches; }

		void demarrer(int m, int nbPilotes, int niv, uint32_t g)
		{
			manches = std::max(0, m); courue = 0; victoires = podiums = 0;
			nb = std::clamp(nbPilotes, 1, course::MAX_PILOTES);
			niveau = std::clamp(niv, 0, course::NB_NIVEAUX - 1);
			graine = g ? g : 1;
			for (int& p : points) p = 0;
			for (int& p : placeManche) p = 0;
			raz3_2();
		}
		void arreter() { manches = 0; courue = 0; for (int& p : points) p = 0; for (int& p : placeManche) p = 0; victoires = podiums = 0; raz3_2(); }
		void raz3_2() { for (int& b : blessure) b = 0; for (float& f : forme) f = 0.0f; for (int& a : abandons) a = 0; }
		bool absent(int k) const { return k >= 0 && k < nb && blessure[k] > 0; }

		// Compte une manche à partir du classement de la course. Retourne les points du joueur, -1 sans championnat.
		int compter(const course::Ligne* l, int n)
		{
			if (!enCours()) return -1;
			int pj = 0;
			bool etaitAbsent[MAX] = {};
			for (int k = 0; k < nb; ++k) etaitAbsent[k] = blessure[k] > 0;
			for (int i = 0; i < n; ++i) {
				const int k = l[i].joueur ? nb : l[i].indice;
				if (k < 0 || k > nb) continue;
				if (!l[i].joueur && (etaitAbsent[k] || l[i].abandon)) {   // 3.2 : remplaçant ou abandon : pas de points
					if (!etaitAbsent[k]) {
						++abandons[k];
						forme[k] = std::max(-1.0f, forme[k] - 0.3f);
						if (l[i].blessure > 0) blessure[k] = l[i].blessure + 1;   // +1 : décompté juste en dessous
					}
					continue;
				}
				const int pts = pointsPlace(l[i].place);
				points[k] += pts;
				if (l[i].joueur) { pj = pts; if (courue < 40) placeManche[courue] = l[i].place; if (l[i].place == 1) ++victoires; if (l[i].place <= 3) ++podiums; }
				else {   // 3.2 : la forme suit les résultats et revient doucement vers 0
					float f = forme[k] * 0.7f;
					if (l[i].place <= 3) f += 0.25f; else if (l[i].place <= n / 2) f += 0.08f; else f -= 0.08f;
					forme[k] = std::clamp(f, -1.0f, 1.0f);
				}
			}
			for (int k = 0; k < nb; ++k)
				if (blessure[k] > 0) { --blessure[k]; if (blessure[k] == 0 && etaitAbsent[k]) forme[k] = -0.4f; }   // retour de blessure : en manque de rythme
			++courue;
			return pj;
		}
		// Classement général trié (à égalité, le joueur passe devant)
		int classement(Rang* r) const
		{
			int n = 0;
			for (int i = 0; i <= nb; ++i) r[n++] = Rang{i, points[i]};
			const int j = nb;
			std::stable_sort(r, r + n, [j](const Rang& a, const Rang& b) {
				if (a.points != b.points) return a.points > b.points;
				return a.indice == j && b.indice != j;
			});
			return n;
		}
		int rangJoueur() const
		{
			Rang r[MAX]; const int n = classement(r);
			for (int i = 0; i < n; ++i) if (r[i].indice == nb) return i + 1;
			return n;
		}
		int primeFin() const { if (!fini()) return 0; const int r = rangJoueur(); return r <= 3 ? static_cast<int>(std::lround(PRIME_FIN[r - 1] * course::PRIME_NIVEAU[std::clamp(niveau, 0, course::NB_NIVEAUX - 1)])) : 0; }
		// Nom du pilote virtuel k (le même que dans les courses du championnat)
		const char* nom(int k) const
		{
			int ordre[30]; course::ordreNoms(graine, ordre);
			return course::nomPilote(ordre[std::clamp(k, 0, 29)]);
		}
	};
}
