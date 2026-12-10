// ============================================================================
// effets_manette.h - Applique l'état de la moto (gaz bridés, direction qui
// tremble) aux valeurs de la manette. Fonctions pures, testables sans le jeu.
//
// Axes de la manette virtuelle (valeurs XInput brutes) :
//   0 = stick gauche X (-32768..32767)   1 = stick gauche Y (haut = positif)
//   2 = stick droit X                    3 = stick droit Y (haut = positif)
//   4 = gâchette gauche (0..255)         5 = gâchette droite (0..255)
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>

#include "etat_partage.h"

enum IndexAxe { AXE_LX = 0, AXE_LY = 1, AXE_RX = 2, AXE_RY = 3, AXE_LT = 4, AXE_RT = 5 };

inline short limiterAxe(float v, float mini, float maxi)
{
	return static_cast<short>(std::lround(std::clamp(v, mini, maxi)));
}

// axes : tableau de 6 valeurs, modifié sur place
inline void appliquerEffets(short* axes, const EtatCasse& etat)
{
	if (!etat.actif) return;

	const float f = std::clamp(etat.facteurGaz, 0.0f, 1.0f);
	switch (etat.axeGaz) {
	case AXE_GAZ_LT:
		axes[AXE_LT] = limiterAxe(axes[AXE_LT] * f, 0.0f, 255.0f);
		break;
	case AXE_GAZ_RY_HAUT:
		if (axes[AXE_RY] > 0) axes[AXE_RY] = limiterAxe(axes[AXE_RY] * f, 0.0f, 32767.0f);
		break;
	case AXE_GAZ_LY_HAUT:
		if (axes[AXE_LY] > 0) axes[AXE_LY] = limiterAxe(axes[AXE_LY] * f, 0.0f, 32767.0f);
		break;
	case AXE_GAZ_RT:
	default:
		axes[AXE_RT] = limiterAxe(axes[AXE_RT] * f, 0.0f, 255.0f);
		break;
	}

	const float d = std::clamp(etat.decalageDirection, -0.3f, 0.3f);
	if (d != 0.0f)
		axes[AXE_LX] = limiterAxe(axes[AXE_LX] + d * 32767.0f, -32768.0f, 32767.0f);
}

// Version 2 : en plus, le frein perd de son efficacité (chaud ou usé)
inline void appliquerEffets2(short* axes, const EtatCasse2& etat)
{
	appliquerEffets(axes, etat.base);
	if (!etat.base.actif) return;
	const float f = std::clamp(etat.facteurFrein, 0.0f, 1.0f);
	if (f >= 1.0f) return;
	switch (etat.axeFrein) {
	case AXE_FREIN_LT:
	case AXE_FREIN_LT_RB: axes[AXE_LT] = limiterAxe(axes[AXE_LT] * f, 0.0f, 255.0f); break;
	case AXE_FREIN_RT: axes[AXE_RT] = limiterAxe(axes[AXE_RT] * f, 0.0f, 255.0f); break;
	case AXE_FREIN_LY_BAS: if (axes[AXE_LY] < 0) axes[AXE_LY] = limiterAxe(axes[AXE_LY] * f, -32768.0f, 0.0f); break;
	case AXE_FREIN_RY_BAS: if (axes[AXE_RY] < 0) axes[AXE_RY] = limiterAxe(axes[AXE_RY] * f, -32768.0f, 0.0f); break;
	default: break;
	}
}

// Un bouton de frein (RB) ne peut pas être appuyé « à moitié » : on le laisse
// passer une partie des images seulement. facteur 0,7 = 7 images sur 10.
// accu garde le reste d'une image à l'autre (une variable par bouton).
inline bool impulsionBouton(bool appuye, float facteur, float& accu)
{
	if (!appuye) { accu = 0.0f; return false; }
	if (facteur >= 0.999f) return true;
	accu += std::clamp(facteur, 0.0f, 1.0f);
	if (accu >= 1.0f) { accu -= 1.0f; return true; }
	return false;
}
