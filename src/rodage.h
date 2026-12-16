// ============================================================================
// rodage.h - 3.1 : rodage des pièces neuves (moteur / piston, embrayage).
// Après un changement, quelques minutes à ménager : sous 75 % du rupteur pour
// le moteur, sans faire patiner l'embrayage. À la fin, une note :
//   bien rodé (note >= 0,7)  : la pièce s'use 15 % moins jusqu'au prochain changement
//   correct   (0,4 à 0,7)    : normal
//   mal rodé  (< 0,4)        : la pièce s'use 10 % plus
// Pendant le rodage, le rupteur use le moteur deux fois plus (calculé dans casse.cpp).
// Sans dépendance au jeu : testable.
// ============================================================================
#pragma once

#include <algorithm>

namespace rodage
{
	enum Piece { MOTEUR = 0, EMBRAYAGE = 1, NB = 2 };
	enum Fin { AUCUNE = 0, BIEN = 1, CORRECT = 2, MAL = 3 };

	constexpr float DUREE[NB] = {300.0f, 120.0f};   // 5 min (moteur), 2 min (embrayage), de roulage
	constexpr float SEUIL_REGIME = 0.75f;           // moteur : au-delà, le rodage est abîmé
	constexpr float SEUIL_PATINAGE = 0.30f;         // embrayage : au-delà, le rodage est abîmé
	constexpr float SEVERITE = 4.0f;                // 10 % du temps à fond = note -0,4
	constexpr float BONUS = 0.85f, MALUS = 1.10f;

	struct Etat
	{
		float restant = 0.0f;   // secondes de roulage encore à faire
		float note = 1.0f;      // 1 parfait, 0 maltraité
		float mult = 1.0f;      // multiplicateur d'usure gagné à la fin (jusqu'au prochain changement)
		bool  actif() const { return restant > 0.0f; }
	};

	class Rodage
	{
	public:
		Etat e[NB];

		// Pièce neuve : le rodage recommence (l'ancien bonus ou malus est perdu)
		void commencer(Piece p) { e[p].restant = DUREE[p]; e[p].note = 1.0f; e[p].mult = 1.0f; }

		// excesMax : 0 = dans les clous, 1 = au maximum (rupteur, patinage complet)
		static float exces(Piece p, float valeur)
		{
			const float s = p == MOTEUR ? SEUIL_REGIME : SEUIL_PATINAGE;
			return valeur > s ? std::min(1.0f, (valeur - s) / (1.0f - s)) : 0.0f;
		}

		// Un tick. valeur : régime (fraction du rupteur) pour le moteur, patinage (0..1) pour l'embrayage.
		// roule : la moto avance, moteur tournant (le rodage ne compte qu'en roulant).
		Fin avancer(Piece p, float valeur, bool roule, float dt)
		{
			Etat& s = e[p];
			if (!s.actif() || !roule || !(dt > 0.0f)) return AUCUNE;
			const float x = exces(p, valeur);
			s.note = std::clamp(s.note - SEVERITE * x * dt / DUREE[p], 0.0f, 1.0f);
			s.restant -= dt;
			if (s.restant > 0.0f) return AUCUNE;
			s.restant = 0.0f;
			if (s.note >= 0.7f) { s.mult = BONUS; return BIEN; }
			if (s.note >= 0.4f) { s.mult = 1.0f; return CORRECT; }
			s.mult = MALUS; return MAL;
		}

		float facteur(Piece p) const { return e[p].mult; }
		void restaurer(Piece p, float restant, float note, float mult)
		{
			e[p].restant = std::clamp(restant, 0.0f, DUREE[p]);
			e[p].note = std::clamp(note, 0.0f, 1.0f);
			e[p].mult = mult == BONUS || mult == MALUS ? mult : (mult > 0.9f && mult < 1.05f ? 1.0f : (mult < 0.9f ? BONUS : MALUS));
		}
	};
}
