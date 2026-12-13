// MXB Engine & Tyre Damage - par cross6200 - GPL-3.0
// 3.0 RC7 : copie de secours des sauvegardes (.ini).
//
// Au lancement du jeu, chaque sauvegarde est vérifiée :
//  - lisible et bien formée : elle est copiée dans <fichier>.sauvegarde (l'ancienne copie
//    passe en <fichier>.sauvegarde2) ;
//  - abîmée (fichier vide, octets nuls, ligne coupée après une coupure de courant ou un plantage) :
//    elle est gardée sous <fichier>.corrompu et remplacée par la dernière copie saine.
// Un fichier absent n'est jamais recréé : l'effacer reste la façon de tout remettre à zéro.
// Fichiers ordinaires seulement (fopen / rename), aucune autre partie du jeu n'est touchée.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>

namespace secours {

enum Etat { ABSENT = 0, VALIDE, CORROMPU };

inline bool lireTout(const char* chemin, std::string& contenu)
{
	contenu.clear();
	FILE* f = std::fopen(chemin, "rb");
	if (!f) return false;
	char buf[16384];
	size_t n;
	while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
		contenu.append(buf, n);
		if (contenu.size() > (64u << 20)) break;   // garde-fou : 64 Mo
	}
	std::fclose(f);
	return true;
}

// Texte d'un .ini écrit par WritePrivateProfileString : [section], clé=valeur, commentaires.
inline Etat verifierTexte(const std::string& s)
{
	if (s.empty()) return CORROMPU;
	if (s.size() >= 2 && static_cast<unsigned char>(s[0]) == 0xFF && static_cast<unsigned char>(s[1]) == 0xFE)
		return VALIDE;                              // UTF-16 (écrit par Windows) : pas vérifié ligne à ligne
	size_t i = 0;
	if (s.size() >= 3 && !std::memcmp(s.data(), "\xEF\xBB\xBF", 3)) i = 3;
	bool contenu = false;
	while (i < s.size()) {
		size_t fin = s.find('\n', i);
		if (fin == std::string::npos) fin = s.size();
		std::string l = s.substr(i, fin - i);
		i = fin + 1;
		if (l.find('\0') != std::string::npos) return CORROMPU;
		while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
		size_t d = 0;
		while (d < l.size() && (l[d] == ' ' || l[d] == '\t')) ++d;
		l.erase(0, d);
		if (l.empty() || l[0] == ';' || l[0] == '#') continue;
		if (l[0] == '[') { if (l.find(']') == std::string::npos) return CORROMPU; contenu = true; continue; }
		if (l.find('=') == std::string::npos) return CORROMPU;
		contenu = true;
	}
	return contenu ? VALIDE : CORROMPU;
}

inline Etat verifier(const char* chemin)
{
	std::string s;
	if (!lireTout(chemin, s)) return ABSENT;
	return verifierTexte(s);
}

// Copie sûre : écrite à côté, puis mise à la place (une copie à moitié écrite ne remplace rien).
inline bool copier(const char* source, const char* cible)
{
	std::string s;
	if (!lireTout(source, s)) return false;
	const std::string tmp = std::string(cible) + ".tmp";
	FILE* f = std::fopen(tmp.c_str(), "wb");
	if (!f) return false;
	const bool ok = std::fwrite(s.data(), 1, s.size(), f) == s.size();
	if (std::fclose(f) != 0 || !ok) { std::remove(tmp.c_str()); return false; }
	std::remove(cible);                             // Windows : rename n'écrase pas
	if (std::rename(tmp.c_str(), cible) != 0) { std::remove(tmp.c_str()); return false; }
	return true;
}

struct Resultat {
	Etat etat = ABSENT;     // état du fichier avant l'opération
	bool restaure = false;  // remplacé par une copie de secours
	int  copie = 0;         // copie utilisée : 1 (.sauvegarde) ou 2 (.sauvegarde2)
	bool sauvegarde = false;// copie de secours mise à jour
};

inline Resultat proteger(const char* chemin)
{
	Resultat r;
	const std::string c1 = std::string(chemin) + ".sauvegarde";
	const std::string c2 = std::string(chemin) + ".sauvegarde2";
	r.etat = verifier(chemin);
	if (r.etat == ABSENT) return r;
	if (r.etat == CORROMPU) {
		const std::string* copies[2] = {&c1, &c2};
		for (int k = 0; k < 2; ++k) {
			if (verifier(copies[k]->c_str()) != VALIDE) continue;
			copier(chemin, (std::string(chemin) + ".corrompu").c_str());   // gardé pour comprendre
			if (copier(copies[k]->c_str(), chemin)) { r.restaure = true; r.copie = k + 1; }
			break;
		}
		return r;                                   // pas de copie saine : le fichier reste tel quel
	}
	if (verifier(c1.c_str()) == VALIDE) copier(c1.c_str(), c2.c_str());
	r.sauvegarde = copier(chemin, c1.c_str());
	return r;
}

} // namespace secours
