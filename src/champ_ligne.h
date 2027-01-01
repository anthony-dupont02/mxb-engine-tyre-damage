// MXB Race Team - 3.2 : championnat en ligne entre vrais pilotes, et code de règles à partager.
// Chaque joueur compte les manches 1 et 2 du jeu sur son PC, d'après le classement du serveur : les
// deux PC trouvent les mêmes points. Le code de règles donne à tous exactement la même casse et le
// même ravitaillement. Pur (sans Windows) : testé dans tests/tests.cpp. Licence GPL-3.0, auteur cross6200.
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ligne {

constexpr int MAX_PILOTES = 40;
constexpr int TAILLE_NOM = 48;
// Barème MXGP : 25, 22, 20, 18, 16, 15 … 1 (20e)
inline int pointsPlace(int place)
{
	static const int P[20] = {25, 22, 20, 18, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
	return place >= 1 && place <= 20 ? P[place - 1] : 0;
}

struct Pilote { char nom[TAILLE_NOM]; int points, victoires, podiums, manches, abandons, meilleure; };
struct Resultat { const char* nom; int place; };   // place 0 = abandon ou disqualifié

class Championnat
{
public:
	bool actif = false;
	int prevues = 0;      // manches prévues (0 = sans fin)
	int courues = 0;
	int nb = 0;
	Pilote p[MAX_PILOTES] = {};

	void nouveau(int manches) { nb = 0; courues = 0; prevues = std::clamp(manches, 0, 40); actif = true; }
	bool fini() const { return prevues > 0 && courues >= prevues; }
	int trouver(const char* nom) const { for (int i = 0; i < nb; ++i) if (std::strcmp(p[i].nom, nom) == 0) return i; return -1; }
	// Une manche : résultats dans l'ordre d'arrivée du serveur (non partants déjà retirés). false si rien compté.
	bool compter(const Resultat* r, int n)
	{
		if (!actif || fini() || n <= 0) return false;
		for (int k = 0; k < n; ++k) {
			if (!r[k].nom || !r[k].nom[0]) continue;
			int i = trouver(r[k].nom);
			if (i < 0) {
				if (nb >= MAX_PILOTES) continue;
				i = nb++;
				std::memset(&p[i], 0, sizeof(Pilote));
				std::snprintf(p[i].nom, TAILLE_NOM, "%s", r[k].nom);
			}
			Pilote& q = p[i];
			++q.manches;
			if (r[k].place <= 0) { ++q.abandons; continue; }
			q.points += pointsPlace(r[k].place);
			if (r[k].place == 1) ++q.victoires;
			if (r[k].place <= 3) ++q.podiums;
			if (q.meilleure == 0 || r[k].place < q.meilleure) q.meilleure = r[k].place;
		}
		++courues;
		return true;
	}
	// Classement : points, puis victoires, puis meilleure place
	int classement(int* ordre) const
	{
		for (int i = 0; i < nb; ++i) ordre[i] = i;
		std::stable_sort(ordre, ordre + nb, [this](int a, int b) {
			if (p[a].points != p[b].points) return p[a].points > p[b].points;
			if (p[a].victoires != p[b].victoires) return p[a].victoires > p[b].victoires;
			const int ma = p[a].meilleure ? p[a].meilleure : 99, mb = p[b].meilleure ? p[b].meilleure : 99;
			return ma < mb;
		});
		return nb;
	}
	bool ecrire(const char* chemin) const
	{
		FILE* f = std::fopen(chemin, "w");
		if (!f) return false;
		std::fprintf(f, "MXBRT-LIGNE 1 %d %d %d %d\n", actif ? 1 : 0, prevues, courues, nb);
		for (int i = 0; i < nb; ++i)
			std::fprintf(f, "%d %d %d %d %d %d %s\n", p[i].points, p[i].victoires, p[i].podiums, p[i].manches, p[i].abandons, p[i].meilleure, p[i].nom);
		return std::fclose(f) == 0;
	}
	bool lire(const char* chemin)
	{
		FILE* f = std::fopen(chemin, "r");
		if (!f) return false;
		int v = 0, a = 0, pr = 0, co = 0, n = 0;
		bool ok = std::fscanf(f, "MXBRT-LIGNE %d %d %d %d %d", &v, &a, &pr, &co, &n) == 5 && v == 1 && n >= 0 && n <= MAX_PILOTES && co >= 0 && pr >= 0;
		Pilote t[MAX_PILOTES] = {};
		for (int i = 0; ok && i < n; ++i) {
			ok = std::fscanf(f, "%d %d %d %d %d %d ", &t[i].points, &t[i].victoires, &t[i].podiums, &t[i].manches, &t[i].abandons, &t[i].meilleure) == 6 &&
			     std::fgets(t[i].nom, TAILLE_NOM, f) != nullptr;
			if (ok) { t[i].nom[std::strcspn(t[i].nom, "\r\n")] = '\0'; ok = t[i].nom[0] != '\0'; }
		}
		std::fclose(f);
		if (!ok) return false;
		actif = a != 0; prevues = pr; courues = co; nb = n;
		for (int i = 0; i < n; ++i) p[i] = t[i];
		return true;
	}
};

// --- Code de règles : « RT1- » + un caractère par règle (0-9, A-Z) + un caractère de contrôle ---------
constexpr int NB_REGLES = 16;
// valeur maximale de chaque règle (dans l'ordre du code)
constexpr int MAX_REGLES[NB_REGLES] = {
	1,  // casse activée
	3,  // moteur
	3,  // pneus
	4,  // freins (4 = désactivés)
	4,  // embrayage
	4,  // chaîne
	4,  // entretien (filtre, joints)
	4,  // roues
	2,  // chutes
	2,  // mode de réparation
	1,  // mode course
	4,  // durée de réparation
	1,  // carburant
	8,  // prix du litre
	1,  // économie (crédits)
	1,  // la casse agit en ligne
};
inline char chiffre36(int v) { return static_cast<char>(v < 10 ? '0' + v : 'A' + v - 10); }
inline int valeur36(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
	if (c >= 'a' && c <= 'z') return c - 'a' + 10;
	return -1;
}
inline int controle(const int* v)
{
	int s = 7;
	for (int i = 0; i < NB_REGLES; ++i) s = (s * 31 + v[i] + 1) % 36;
	return s;
}
// taille >= NB_REGLES + 6
inline void ecrireCode(const int* v, char* out, size_t taille)
{
	char b[NB_REGLES + 8]; int n = 0;
	b[n++] = 'R'; b[n++] = 'T'; b[n++] = '1'; b[n++] = '-';
	for (int i = 0; i < NB_REGLES; ++i) b[n++] = chiffre36(std::clamp(v[i], 0, MAX_REGLES[i]));
	int c[NB_REGLES]; for (int i = 0; i < NB_REGLES; ++i) c[i] = std::clamp(v[i], 0, MAX_REGLES[i]);
	b[n++] = chiffre36(controle(c));
	b[n] = '\0';
	std::snprintf(out, taille, "%s", b);
}
// Lit un code (espaces autour permis). false s'il est faux : v n'est pas touché.
inline bool lireCode(const char* texte, int* v)
{
	if (!texte) return false;
	while (*texte == ' ' || *texte == '\t' || *texte == '\r' || *texte == '\n') ++texte;
	if ((texte[0] != 'R' && texte[0] != 'r') || (texte[1] != 'T' && texte[1] != 't') || texte[2] != '1' || texte[3] != '-') return false;
	int t[NB_REGLES];
	for (int i = 0; i < NB_REGLES; ++i) { t[i] = valeur36(texte[4 + i]); if (t[i] < 0 || t[i] > MAX_REGLES[i]) return false; }
	const int c = valeur36(texte[4 + NB_REGLES]);
	if (c != controle(t)) return false;
	const char fin = texte[5 + NB_REGLES];
	if (fin && fin != ' ' && fin != '\r' && fin != '\n' && fin != '\t') return false;
	for (int i = 0; i < NB_REGLES; ++i) v[i] = t[i];
	return true;
}

} // namespace ligne
