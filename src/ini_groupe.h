// ============================================================================
// ini_groupe.h - 3.1 : écritures d'INI groupées.
// WritePrivateProfileStringA rouvre, relit et réécrit tout le fichier à
// chaque valeur. Les sauvegardes faites en roulant (moto, portefeuille,
// pilote) en écrivent une centaine : avec un dossier Documents synchronisé
// (OneDrive) ou analysé par l'antivirus, l'image du jeu se figeait 1 à 2 s.
// Dans un « lot », les écritures sont gardées en mémoire puis appliquées en
// une seule lecture + une seule écriture par section (Get/WritePrivateProfileSectionA).
// Une lecture du même fichier pendant le lot applique d'abord ce qui attend.
// ============================================================================
#pragma once

#include <string>
#include <vector>
#include <cstring>

namespace ini_groupe
{
	struct Ecriture { std::string chemin, section, cle, valeur; bool efface; };
	inline std::vector<Ecriture>& attente() { static std::vector<Ecriture> v; return v; }
	inline int& profondeur() { static int p = 0; return p; }
	inline bool memeTexte(const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) == 0; }

	// Applique une section : lit ses lignes « clé=valeur », remplace / ajoute / efface, réécrit en une fois.
	inline bool appliquerSection(const std::string& chemin, const std::string& section, const std::vector<const Ecriture*>& liste)
	{
		static std::vector<char> tampon(1 << 17);
		const DWORD lu = GetPrivateProfileSectionA(section.c_str(), tampon.data(), static_cast<DWORD>(tampon.size()), chemin.c_str());
		if (lu >= tampon.size() - 2) return false;   // section trop grande : on écrira clé par clé
		std::vector<std::string> lignes;
		for (const char* p = tampon.data(); *p; p += std::strlen(p) + 1) lignes.emplace_back(p);
		auto cleDe = [](const std::string& l) {
			const size_t eg = l.find('=');
			std::string c = l.substr(0, eg == std::string::npos ? l.size() : eg);
			while (!c.empty() && (c.back() == ' ' || c.back() == '\t')) c.pop_back();
			size_t d = 0; while (d < c.size() && (c[d] == ' ' || c[d] == '\t')) ++d;
			return c.substr(d);
		};
		for (const Ecriture* e : liste) {
			bool trouve = false;
			for (size_t i = 0; i < lignes.size(); ++i) {
				if (lignes[i].empty() || lignes[i][0] == ';' || !memeTexte(cleDe(lignes[i]), e->cle)) continue;
				if (e->efface) lignes.erase(lignes.begin() + static_cast<long>(i));
				else lignes[i] = e->cle + "=" + e->valeur;
				trouve = true;
				break;
			}
			if (!trouve && !e->efface) lignes.push_back(e->cle + "=" + e->valeur);
		}
		std::string bloc;
		for (const std::string& l : lignes) { bloc += l; bloc += '\0'; }
		bloc += '\0';
		if (lignes.empty()) bloc += '\0';
		return WritePrivateProfileSectionA(section.c_str(), bloc.c_str(), chemin.c_str()) != 0;
	}

	// Écrit tout ce qui attend (pour un fichier, ou tous si chemin == nullptr)
	inline void vider(const char* chemin = nullptr)
	{
		std::vector<Ecriture>& v = attente();
		if (v.empty()) return;
		std::vector<Ecriture> reste, aEcrire;
		for (Ecriture& e : v) (chemin && !memeTexte(e.chemin, chemin) ? reste : aEcrire).push_back(std::move(e));
		v.swap(reste);
		std::vector<bool> fait(aEcrire.size(), false);
		for (size_t i = 0; i < aEcrire.size(); ++i) {
			if (fait[i]) continue;
			std::vector<const Ecriture*> liste;   // même fichier et même section, dans l'ordre
			for (size_t j = i; j < aEcrire.size(); ++j)
				if (!fait[j] && memeTexte(aEcrire[j].chemin, aEcrire[i].chemin) && memeTexte(aEcrire[j].section, aEcrire[i].section)) { liste.push_back(&aEcrire[j]); fait[j] = true; }
			if (!appliquerSection(aEcrire[i].chemin, aEcrire[i].section, liste))
				for (const Ecriture* e : liste)   // repli : une écriture par clé, comme avant
					WritePrivateProfileStringA(e->section.c_str(), e->cle.c_str(), e->efface ? nullptr : e->valeur.c_str(), e->chemin.c_str());
		}
	}
	inline bool enAttente(const char* chemin)
	{
		for (const Ecriture& e : attente()) if (memeTexte(e.chemin, chemin)) return true;
		return false;
	}

	// Remplacent les fonctions de Windows dans casse.cpp (voir les #define plus bas)
	inline BOOL ecrire(const char* section, const char* cle, const char* valeur, const char* chemin)
	{
		if (profondeur() <= 0 || !section || !cle || !chemin) {
			if (chemin && enAttente(chemin)) vider(chemin);   // garder l'ordre des écritures
			return WritePrivateProfileStringA(section, cle, valeur, chemin);
		}
		attente().push_back({chemin, section, cle, valeur ? valeur : "", valeur == nullptr});
		return TRUE;
	}
	inline UINT lireInt(const char* section, const char* cle, int defaut, const char* chemin)
	{
		if (chemin && enAttente(chemin)) vider(chemin);
		return GetPrivateProfileIntA(section, cle, defaut, chemin);
	}
	inline DWORD lireTexte(const char* section, const char* cle, const char* defaut, char* tampon, DWORD taille, const char* chemin)
	{
		if (chemin && enAttente(chemin)) vider(chemin);
		return GetPrivateProfileStringA(section, cle, defaut, tampon, taille, chemin);
	}

	// Lot d'écritures : tout ce qui est écrit pendant sa vie part en une fois à la fin du dernier lot ouvert
	struct Lot
	{
		Lot() { ++profondeur(); }
		~Lot() { if (--profondeur() <= 0) { profondeur() = 0; vider(); } }
		Lot(const Lot&) = delete; Lot& operator=(const Lot&) = delete;
	};
}
