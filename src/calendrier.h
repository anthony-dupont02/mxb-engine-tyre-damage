// MXB Race Team - 3.1 : calendrier du championnat virtuel (une piste par manche) - cross6200 - GPL-3.0
// Le plugin ne charge pas les pistes : il reconnaît seulement celle où l'on roule (identifiant du jeu).
// Sans dépendance au jeu : testable.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace calendrier
{
	constexpr int MAX_MANCHES = 12;
	constexpr int TAILLE = 64;

	inline bool memeNom(const char* a, const char* b)
	{
		if (!a || !b) return false;
		for (; *a && *b; ++a, ++b)
			if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
		return *a == *b;
	}
	// Liste triée, sans doublon (la casse ne compte pas)
	inline void ajouter(std::vector<std::string>& l, const char* nom)
	{
		if (!nom || !nom[0] || strlen(nom) >= static_cast<size_t>(TAILLE)) return;
		for (const std::string& s : l) if (memeNom(s.c_str(), nom)) return;
		l.push_back(nom);
		std::sort(l.begin(), l.end(), [](const std::string& a, const std::string& b) {
			return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
				return std::tolower(static_cast<unsigned char>(x)) < std::tolower(static_cast<unsigned char>(y)); });
		});
	}
	// « piste.pkz » -> « piste »
	inline std::string sansExtension(const char* nom)
	{
		std::string s = nom ? nom : "";
		if (s.size() > 4 && memeNom(s.c_str() + s.size() - 4, ".pkz")) s.resize(s.size() - 4);
		return s;
	}

	struct Calendrier
	{
		bool pistes = false;                 // false : n'importe quelle piste compte
		char piste[MAX_MANCHES][TAILLE] = {};

		const char* pour(int manche) const { return manche >= 0 && manche < MAX_MANCHES ? piste[manche] : ""; }
		// La course sur « cle » compte-t-elle pour cette manche ? (manche vide = n'importe quelle piste)
		bool accepte(int manche, const char* cle) const
		{
			if (!pistes) return true;
			const char* p = pour(manche);
			return !p[0] || memeNom(p, cle);
		}
		void fixer(int manche, const char* nom)
		{
			if (manche < 0 || manche >= MAX_MANCHES) return;
			snprintf(piste[manche], TAILLE, "%s", nom ? nom : "");
		}
		// Choisit la piste suivante (sens +1/-1) dans la liste ; vide = « n'importe laquelle »
		void changer(int manche, const std::vector<std::string>& liste, int sens)
		{
			if (manche < 0 || manche >= MAX_MANCHES) return;
			const int n = static_cast<int>(liste.size());
			int i = -1;
			for (int k = 0; k < n; ++k) if (memeNom(liste[k].c_str(), piste[manche])) i = k;
			i += sens < 0 ? -1 : 1;
			if (i < -1) i = n - 1;
			if (i >= n) i = -1;
			fixer(manche, i < 0 ? "" : liste[i].c_str());
		}
		// Remplit les manches au hasard, sans répéter une piste tant que la liste n'est pas épuisée
		void hasard(const std::vector<std::string>& liste, int manches, uint32_t graine)
		{
			const int n = static_cast<int>(liste.size());
			if (n == 0) return;
			std::vector<int> ordre;
			uint32_t g = graine ? graine : 1;
			for (int m = 0; m < std::min(manches, MAX_MANCHES); ++m) {
				if (ordre.empty()) {
					for (int k = 0; k < n; ++k) ordre.push_back(k);
					for (int k = n - 1; k > 0; --k) { g = g * 1664525u + 1013904223u; std::swap(ordre[k], ordre[(g >> 8) % (k + 1)]); }
				}
				fixer(m, liste[ordre.back()].c_str());
				ordre.pop_back();
			}
		}
	};
}
