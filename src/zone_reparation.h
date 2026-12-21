// MXB Engine & Tyre Damage - 3.1 : zone de réparation au bord de la piste - cross6200 - GPL-3.0
// Le joueur pose un point (un par piste) ; s'y arrêter compte comme passer au stand.
// Le jeu ne permet pas d'afficher un objet dans le décor : la zone est annoncée à l'écran,
// avec la distance restante le long de la ligne de la piste. Sans dépendance au jeu : testable.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace zone
{
	constexpr float RAYON = 15.0f;     // m : à l'arrêt à moins de 15 m, on est dedans
	constexpr float SORTIE = 20.0f;    // m : au-delà, on en est sorti (marge contre les va-et-vient)
	constexpr float ANNONCE = 300.0f;  // m : le bandeau s'affiche à cette distance

	struct Zone
	{
		bool posee = false;
		float pos = 0.0f;          // position sur la ligne de la piste, 0..1
		float x = 0.0f, z = 0.0f;  // position dans le monde (m), plan horizontal

		void poser(float p, float px, float pz)
		{
			if (!std::isfinite(p) || !std::isfinite(px) || !std::isfinite(pz)) return;
			posee = true; pos = p - std::floor(p); x = px; z = pz;
		}
		void retirer() { posee = false; }
		float ecart(float px, float pz) const { return posee ? std::hypot(px - x, pz - z) : 1e9f; }
		bool dedans(float px, float pz) const { return ecart(px, pz) <= RAYON; }
		bool sortie(float px, float pz) const { return ecart(px, pz) > SORTIE; }
		// Distance restante (m) le long de la ligne jusqu'à la zone, dans le sens de la course
		float devant(float p, float longueur) const
		{
			if (!posee || !std::isfinite(p) || !(longueur > 0.0f)) return 1e9f;
			float d = pos - (p - std::floor(p));
			if (d < 0.0f) d += 1.0f;
			return d * longueur;
		}
		// Sauvegarde : « pos|x|z »
		void ecrire(char* b, size_t n) const { snprintf(b, n, "%.5f|%.2f|%.2f", pos, x, z); }
		bool lire(const char* b)
		{
			float p, px, pz;
			if (!b || sscanf(b, "%f|%f|%f", &p, &px, &pz) != 3 || !std::isfinite(p) || p < 0.0f || p > 1.0f) { posee = false; return false; }
			poser(p, px, pz);
			return true;
		}
	};
}
