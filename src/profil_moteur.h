// ============================================================================
// profil_moteur.h - Devine si la moto est un 2 temps ou un 4 temps à partir
// de sa catégorie et de son nom (le jeu ne le dit pas au plugin).
// Un 2 temps casse plutôt en sur-régime et au rupteur, un 4 temps plutôt en
// surchauffe ; un 2 temps demande aussi une révision plus souvent.
// ============================================================================
#pragma once

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

enum TypeMoteur { MOTEUR_4T = 0, MOTEUR_2T = 1 };

struct ProfilMoteur
{
	float rupteur, surregime, surchauffe;
	float heuresRevision;   // heures de roulage avant la révision conseillée
};

inline ProfilMoteur profilDe(int type)
{
	if (type == MOTEUR_2T) return {1.3f, 1.5f, 0.8f, 5.0f};
	return {1.0f, 1.0f, 1.2f, 10.0f};
}

namespace detail
{
	inline std::string majuscules(const char* s)
	{
		std::string r;
		for (; s && *s; ++s) r += static_cast<char>(std::toupper(static_cast<unsigned char>(*s)));
		return r;
	}
	inline bool contient(const std::string& s, const char* m) { return s.find(m) != std::string::npos; }
}

// Retourne MOTEUR_2T ou MOTEUR_4T
inline int devinerTypeMoteur(const char* categorie, const char* nom)
{
	using namespace detail;
	const std::string c = majuscules(categorie), n = majuscules(nom);
	// 1. La catégorie le dit souvent (« MX2-2T », « 125 2T », « MX1 4T »...)
	if (contient(c, "2T") || contient(c, "2-T") || contient(c, "2 STROKE") || contient(c, "2STROKE")) return MOTEUR_2T;
	if (contient(c, "4T") || contient(c, "4-T") || contient(c, "4 STROKE") || contient(c, "4STROKE")) return MOTEUR_4T;
	if (contient(n, "2T") || contient(n, "2-STROKE") || contient(n, "TWO STROKE")) return MOTEUR_2T;
	if (contient(n, "4T") || contient(n, "4-STROKE")) return MOTEUR_4T;

	// 2. Modèles 4 temps reconnaissables
	static const char* const QUATRE[] = {"CRF", "RM-Z", "RMZ", "SX-F", "SXF", "EXC-F", "XC-F", "KX-F", "KXF",
	                                     "YZ-F", "FC ", "FC2", "FC3", "FC4", "FX ", "FE ", "MC-F", "MCF", "TC-F", "FS ", "MX-F"};
	for (const char* m : QUATRE) if (contient(n, m)) return MOTEUR_4T;

	// 3. Cylindrée suivie d'un F (YZ450F, KX250F, MC 450F...) : 4 temps
	for (size_t i = 0; i + 1 < n.size(); ++i) {
		if (!std::isdigit(static_cast<unsigned char>(n[i]))) continue;
		size_t j = i;
		while (j < n.size() && std::isdigit(static_cast<unsigned char>(n[j]))) ++j;
		const std::string cyl = n.substr(i, j - i);
		const bool cylindreeMoto = cyl == "85" || cyl == "125" || cyl == "144" || cyl == "150" || cyl == "200" ||
		                           cyl == "250" || cyl == "300" || cyl == "350" || cyl == "390" || cyl == "450" || cyl == "500";
		if (cylindreeMoto && j < n.size() && (n[j] == 'F' || (n[j] == ' ' && j + 1 < n.size() && n[j + 1] == 'F' &&
		    (j + 2 >= n.size() || !std::isalpha(static_cast<unsigned char>(n[j + 2]))))))
			return MOTEUR_4T;
		i = j;
	}

	// Kawasaki a retiré le F depuis 2021 : une KX250 récente est un 4 temps
	if (contient(n, "KX250") || contient(n, "KX 250")) {
		for (size_t i = 0; i + 4 <= n.size(); ++i)
			if (n[i] == '2' && n[i + 1] == '0' && std::isdigit(static_cast<unsigned char>(n[i + 2])) &&
			    std::isdigit(static_cast<unsigned char>(n[i + 3])) && (n.compare(i, 4, "2009") >= 0) &&
			    (i + 4 == n.size() || !std::isdigit(static_cast<unsigned char>(n[i + 4]))))
				return MOTEUR_4T;
	}

	// 4. Petites cylindrées et modèles 2 temps connus
	static const char* const DEUX[] = {"CR125", "CR250", "CR 125", "CR 250", "YZ125", "YZ250", "YZ 125", "YZ 250",
	                                   "KX125", "KX250", "KX 125", "KX 250", "RM125", "RM250", "RM 125", "RM 250",
	                                   "TC125", "TC250", "TC 125", "TC 250", "MC125", "MC250", "MC 125", "MC 250",
	                                   "SX125", "SX150", "SX250", "SX 125", "SX 150", "SX 250", "TE ", "EC ", "TM ",
	                                   "85", "125", "144", "150", "300"};
	for (const char* m : DEUX) if (contient(n, m)) return MOTEUR_2T;

	// Par défaut : 4 temps (la plupart des motos du jeu)
	return MOTEUR_4T;
}

// ---------------------------------------------------------------------------
// 3.0 Bêta 3.3 : cylindrée devinée (nom de la moto, sinon catégorie).
// Une moto plus puissante use plus vite pneus, chaîne, embrayage et freins.
// Retourne 0 si inconnue (facteurs neutres).
inline int devinerCylindree(const char* categorie, const char* nom)
{
	using namespace detail;
	const std::string n = majuscules(nom), c = majuscules(categorie);
	static const int CONNUES[] = {50, 65, 85, 125, 144, 150, 200, 250, 300, 350, 390, 400, 450, 500, 505};
	for (size_t i = 0; i < n.size(); ++i) {
		if (!std::isdigit(static_cast<unsigned char>(n[i])) || (i > 0 && std::isdigit(static_cast<unsigned char>(n[i - 1])))) continue;
		size_t j = i;
		while (j < n.size() && std::isdigit(static_cast<unsigned char>(n[j]))) ++j;
		if (j - i > 3) { i = j; continue; }   // une année (2023), pas une cylindrée
		const int v = std::atoi(n.substr(i, j - i).c_str());
		for (int k : CONNUES) if (v == k) return v;
		i = j;
	}
	if (contient(c, "MX1") || contient(c, "450")) return 450;
	if (contient(c, "MX2") || contient(c, "250")) return 250;
	if (contient(c, "125")) return 125;
	return 0;
}

struct FacteursMoto { float pneus, chaine, embrayage, freins; };
inline FacteursMoto facteursMoto(int cylindree)
{
	if (cylindree <= 0) return {1.0f, 1.0f, 1.0f, 1.0f};
	if (cylindree <= 150) return {0.85f, 0.85f, 0.9f, 0.9f};    // 85 / 125 / 150
	if (cylindree <= 300) return {1.0f, 1.0f, 1.0f, 1.0f};      // 250 / 300 (référence)
	return {1.2f, 1.15f, 1.15f, 1.1f};                           // 350 / 450 / 500
}
