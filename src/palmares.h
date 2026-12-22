// MXB Race Team - 3.1 : palmarès des championnats virtuels - cross6200 - GPL-3.0
// Chaque championnat fini est noté (le plus récent en premier, 20 au plus). Les lignes sont
// gardées dans l'ini sous la forme « niveau|manches|pilotes|rang|points|victoires|podiums|holeshots|equipe ».
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace palmares
{
	constexpr int MAX = 20;
	struct Saison { int numero = 0, niveau = 0, manches = 0, pilotes = 0, rang = 0, points = 0, victoires = 0, podiums = 0, holeshots = 0, equipe = -1; };

	struct Palmares
	{
		Saison s[MAX];
		int n = 0, total = 0;   // total = championnats finis depuis le début (numérote les saisons)
		void ajouter(Saison x)
		{
			x.numero = ++total;
			for (int i = std::min(n, MAX - 1); i > 0; --i) s[i] = s[i - 1];
			s[0] = x; n = std::min(n + 1, MAX);
		}
		int titres() const { int t = 0; for (int i = 0; i < n; ++i) if (s[i].rang == 1) ++t; return t; }
		int podiumsFinaux() const { int t = 0; for (int i = 0; i < n; ++i) if (s[i].rang >= 1 && s[i].rang <= 3) ++t; return t; }
		int victoires() const { int t = 0; for (int i = 0; i < n; ++i) t += s[i].victoires; return t; }
		int meilleurRang() const { int m = 0; for (int i = 0; i < n; ++i) if (s[i].rang > 0 && (m == 0 || s[i].rang < m)) m = s[i].rang; return m; }
	};

	inline void ecrire(const Saison& x, char* b, size_t t)
	{
		snprintf(b, t, "%d|%d|%d|%d|%d|%d|%d|%d|%d|%d", x.numero, x.niveau, x.manches, x.pilotes, x.rang, x.points, x.victoires, x.podiums, x.holeshots, x.equipe);
	}
	inline bool lire(const char* b, Saison& x)
	{
		int v[10]; int k = 0; const char* q = b;
		while (k < 10 && q && *q) { v[k++] = atoi(q); q = strchr(q, '|'); if (q) ++q; }
		if (k < 10) return false;
		x.numero = std::max(0, v[0]); x.niveau = std::clamp(v[1], 0, 2); x.manches = std::clamp(v[2], 0, 40);
		x.pilotes = std::clamp(v[3], 0, 40); x.rang = std::clamp(v[4], 0, 41); x.points = std::clamp(v[5], 0, 5000);
		x.victoires = std::clamp(v[6], 0, 40); x.podiums = std::clamp(v[7], 0, 40); x.holeshots = std::clamp(v[8], 0, 40); x.equipe = std::clamp(v[9], -1, 9);
		return x.manches > 0;
	}
}
