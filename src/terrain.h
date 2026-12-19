// MXB Engine & Tyre Damage - type de terrain (3.0 RC6) - cross6200 - GPL-3.0
// Le jeu ne donne pas le type de sol (seulement un numéro de matériau propre à chaque piste) :
// le terrain est deviné d'après le nom de la piste, et le joueur peut le choisir pour chaque piste.
// Le terrain change seulement la VITESSE d'usure de certaines pièces ; « Normal » ne change rien.
#pragma once
#include <cctype>
#include <cstring>

enum Terrain { TERRAIN_NORMAL = 0, TERRAIN_SABLE, TERRAIN_BOUE, TERRAIN_DUR, TERRAIN_SUPERCROSS, NB_TERRAINS };

struct FacteursTerrain
{
	float filtre = 1.0f;   // encrassement du filtre à air
	float chaine = 1.0f;   // usure de la chaîne
	float pneus = 1.0f;    // usure des pneus
	float jantes = 1.0f;   // chocs de réception sur les jantes (multiplie le choc reçu)
	float joints = 1.0f;   // usure des joints de fourche
	float moteur = 1.0f;   // 3.1 : usure du piston (sable abrasif, boue qui colle)
	float embrayage = 1.0f; // 3.1 : on patine plus dans la boue et le sable
	float freins = 1.0f;   // 3.1 : plaquettes rongées par la boue, le sable et le sol dur
};

inline FacteursTerrain facteursTerrain(int t)
{
	FacteursTerrain f;
	switch (t) {
	case TERRAIN_SABLE:      f.filtre = 1.6f; f.chaine = 1.4f; f.pneus = 1.25f; f.jantes = 0.9f;  f.joints = 1.0f;  f.moteur = 1.3f;  f.embrayage = 1.2f;  f.freins = 1.1f;  break;
	case TERRAIN_BOUE:       f.filtre = 1.4f; f.chaine = 1.6f; f.pneus = 0.9f;  f.jantes = 1.0f;  f.joints = 1.1f;  f.moteur = 1.1f;  f.embrayage = 1.4f;  f.freins = 1.3f;  break;
	case TERRAIN_DUR:        f.filtre = 0.9f; f.chaine = 1.0f; f.pneus = 1.3f;  f.jantes = 1.1f;  f.joints = 1.2f;  f.moteur = 1.0f;  f.embrayage = 1.0f;  f.freins = 1.15f; break;
	case TERRAIN_SUPERCROSS: f.filtre = 0.7f; f.chaine = 1.0f; f.pneus = 1.1f;  f.jantes = 1.05f; f.joints = 1.25f; f.moteur = 0.95f; f.embrayage = 1.15f; f.freins = 1.0f;  break;
	default: break;
	}
	return f;
}

namespace terrain_detail
{
	// Le mot apparaît-il dans le texte (sans tenir compte des majuscules) ?
	// mot_entier : il ne doit pas être collé à une lettre (« sx » ne doit pas matcher « essex »).
	inline bool contient(const char* texte, const char* mot, bool motEntier)
	{
		if (!texte || !mot || !*mot) return false;
		const size_t n = strlen(mot);
		for (const char* p = texte; *p; ++p) {
			size_t i = 0;
			while (i < n && p[i] && tolower(static_cast<unsigned char>(p[i])) == tolower(static_cast<unsigned char>(mot[i]))) ++i;
			if (i != n) continue;
			if (!motEntier) return true;
			const bool avantOk = p == texte || !isalpha(static_cast<unsigned char>(p[-1]));
			const bool apresOk = !isalpha(static_cast<unsigned char>(p[n]));
			if (avantOk && apresOk) return true;
		}
		return false;
	}
	inline bool unDe(const char* t, const char* const* mots, bool motEntier)
	{
		for (; *mots; ++mots) if (contient(t, *mots, motEntier)) return true;
		return false;
	}
}

// Terrain deviné d'après le nom et l'identifiant de la piste ; Normal si rien ne correspond.
inline int devinerTerrain(const char* nom, const char* id)
{
	using namespace terrain_detail;
	// Mots longs : n'importe où dans le nom ; mots courts : mot entier seulement (« rain » ne doit pas trouver « Bahrain »)
	static const char* const SX[] = {"supercross", "stadium", "arenacross", "indoor", nullptr};
	static const char* const SX_MOTS[] = {"sx", "ax", "arena", nullptr};
	static const char* const SABLE[] = {"sand", "sable", "zand", "sabbia", "dune", "lommel", "valkenswaard", "hawkstone", "southwick", "enduropale", "beach", nullptr};
	static const char* const SABLE_MOTS[] = {"assen", "mantova", "riola", nullptr};
	static const char* const BOUE[] = {"schlamm", "fango", "barro", "mudder", nullptr};
	static const char* const BOUE_MOTS[] = {"mud", "muddy", "boue", "wet", "rain", "pluie", nullptr};
	static const char* const DUR[] = {"hardpack", "hard pack", "hard-pack", "desert", nullptr};
	static const char* const DUR_MOTS[] = {"clay", "dur", nullptr};
	for (const char* t : {nom, id}) {
		if (!t || !*t) continue;
		if (unDe(t, BOUE, false) || unDe(t, BOUE_MOTS, true)) return TERRAIN_BOUE;
		if (unDe(t, SX, false) || unDe(t, SX_MOTS, true)) return TERRAIN_SUPERCROSS;
		if (unDe(t, SABLE, false) || unDe(t, SABLE_MOTS, true)) return TERRAIN_SABLE;
		if (unDe(t, DUR, false) || unDe(t, DUR_MOTS, true)) return TERRAIN_DUR;
	}
	return TERRAIN_NORMAL;
}
