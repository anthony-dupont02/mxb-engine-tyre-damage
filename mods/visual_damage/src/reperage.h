// MXB Visual Damage (TEST, étape 1 : repérage) - cross6200 - GPL-3.0
// Partie sans Windows ni OpenGL (testée sous Linux) : empreintes des textures et des
// maillages envoyés à la carte graphique, signature d'un appel de dessin, catégories des
// pièces et profil par moto (fichier texte « signature=catégorie »).
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <tuple>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace vd
{
	// Empreinte d'un bloc de données (texture ou maillage) : taille + FNV-1a des 4096 premiers
	// octets et des 4096 derniers. Stable d'une session à l'autre, rapide à calculer.
	inline uint32_t empreinte(const void* donnees, size_t taille)
	{
		uint32_t h = 2166136261u;
		auto melanger = [&h](const unsigned char* p, size_t n) { for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 16777619u; } };
		const auto* p = static_cast<const unsigned char*>(donnees);
		const uint64_t t = taille;
		melanger(reinterpret_cast<const unsigned char*>(&t), sizeof(t));
		if (!p || !taille) return h;
		const size_t n = std::min<size_t>(taille, 4096);
		melanger(p, n);
		if (taille > 8192) melanger(p + taille - 4096, 4096);
		else if (taille > n) melanger(p + n, taille - n);
		return h ? h : 1u;
	}

	// Un appel de dessin, reconnu d'une session à l'autre
	struct Signature
	{
		uint32_t texture = 0, sommets = 0, indices = 0;   // empreintes (0 = inconnue)
		uint32_t nombre = 0, debut = 0;                    // nombre d'indices, décalage dans le tampon
		bool operator<(const Signature& o) const
		{
			return std::tie(texture, sommets, indices, nombre, debut) < std::tie(o.texture, o.sommets, o.indices, o.nombre, o.debut);
		}
		bool operator==(const Signature& o) const { return !(*this < o) && !(o < *this); }
		std::string texte() const
		{
			char b[64];
			snprintf(b, sizeof(b), "t%08X_v%08X_i%08X_n%u_d%u", texture, sommets, indices, nombre, debut);
			return b;
		}
		static bool lire(const char* s, Signature& sg)
		{
			unsigned t, v, i, n, d;
			if (sscanf(s, "t%8X_v%8X_i%8X_n%u_d%u", &t, &v, &i, &n, &d) != 5) return false;
			sg = {t, v, i, n, d};
			return true;
		}
	};

	// Catégories de pièces (la première = pas encore classée)
	constexpr int NB_CATEGORIES = 16;
	inline const char* nomCategorie(int c, bool fr)
	{
		static const char* const N[2][NB_CATEGORIES] = {
			{"Non classee", "Garde-boue AV", "Garde-boue AR", "Ouies / plaques laterales", "Plaque numero AV", "Guidon",
			 "Leviers / commandes", "Radiateur", "Echappement", "Jante AV", "Jante AR", "Selle", "Reservoir", "Cadre / bras", "Pilote (ignorer)", "Autre"},
			{"Unsorted", "Front fender", "Rear fender", "Shrouds / side plates", "Front number plate", "Handlebar",
			 "Levers / controls", "Radiator", "Exhaust", "Front rim", "Rear rim", "Seat", "Tank", "Frame / swingarm", "Rider (ignore)", "Other"}};
		return N[fr ? 0 : 1][c < 0 || c >= NB_CATEGORIES ? 0 : c];
	}

	// Profil d'une moto : signature -> catégorie
	struct Profil
	{
		std::map<Signature, int> categories;
		int categorie(const Signature& s) const { const auto i = categories.find(s); return i == categories.end() ? 0 : i->second; }
		void fixer(const Signature& s, int c) { if (c <= 0) categories.erase(s); else categories[s] = std::min(c, NB_CATEGORIES - 1); }
		std::string ecrire(const std::string& moto) const
		{
			std::string o = "; MXB Visual Damage - pieces reperees pour : " + moto + "\r\n[pieces]\r\n";
			for (const auto& c : categories) { o += c.first.texte(); o += "="; o += std::to_string(c.second); o += "\r\n"; }
			return o;
		}
		static Profil lire(const std::string& texte)
		{
			Profil p;
			size_t d = 0;
			while (d < texte.size()) {
				size_t f = texte.find('\n', d);
				if (f == std::string::npos) f = texte.size();
				std::string l = texte.substr(d, f - d);
				d = f + 1;
				if (!l.empty() && l.back() == '\r') l.pop_back();
				const size_t eg = l.find('=');
				Signature s;
				if (eg == std::string::npos || !Signature::lire(l.substr(0, eg).c_str(), s)) continue;
				p.fixer(s, atoi(l.c_str() + eg + 1));
			}
			return p;
		}
	};

	// Nom de fichier sûr pour une moto
	inline std::string nomFichier(const std::string& moto)
	{
		std::string o;
		for (unsigned char c : moto) o += (std::isalnum(c) || c == '-' || c == '_' || c == '.') ? static_cast<char>(c) : '_';
		if (o.empty()) o = "moto";
		return o.substr(0, 80);
	}

	// Appels de dessin vus près de la caméra : liste stable pour le choix au clavier
	struct Vu { Signature sig; float distance = 0; uint32_t triangles = 0; uint64_t image = 0; };
	class Proches
	{
	public:
		void noter(const Signature& s, float distance, uint64_t image)
		{
			Vu& v = m_vus[s];
			v.sig = s; v.distance = distance; v.triangles = s.nombre / 3; v.image = image;
		}
		// Ceux vus dans les 'garde' dernières images, dans un ordre fixe (signature)
		std::vector<Vu> liste(uint64_t image, uint64_t garde) const
		{
			std::vector<Vu> o;
			for (const auto& v : m_vus) if (image - v.second.image <= garde) o.push_back(v.second);
			return o;
		}
		size_t taille() const { return m_vus.size(); }
		void vider() { m_vus.clear(); }
	private:
		std::map<Signature, Vu> m_vus;
	};
}
