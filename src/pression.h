// ============================================================================
// pression.h - 3.1 : pression des pneus (réglée au stand, par moto).
// Le jeu ne laisse pas changer l'adhérence : la pression agit sur ce que le mod
// simule. Par rapport à la pression conseillée pour le terrain :
//   plus basse : le pneu s'use moins, mais crève plus facilement (pincement)
//                et la jante encaisse plus les gros chocs
//   plus haute : le pneu s'use plus vite, crève un peu moins facilement
// Sans dépendance au jeu : testable.
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>

namespace pression
{
	constexpr float MINI = 0.50f, MAXI = 1.30f, PAS = 0.05f;   // bar
	// Conseil par terrain (Normal, Sable, Boue, Sol dur, Supercross) ; l'arrière 0,05 bar plus bas
	constexpr float CONSEIL[5] = {0.90f, 0.70f, 0.80f, 1.00f, 0.95f};
	inline float conseil(int terrain, int roue)
	{
		const float c = CONSEIL[terrain < 0 || terrain > 4 ? 0 : terrain];
		return roue == 1 ? c - 0.05f : c;
	}
	inline float arrondir(float bar) { return std::clamp(std::round(bar / PAS) * PAS, MINI, MAXI); }

	struct Effets
	{
		float usure = 1.0f;       // multiplie l'usure du pneu
		float crevaison = 1.0f;   // multiplie le seuil de crevaison (plus bas = crève plus vite)
		float jante = 1.0f;       // multiplie le choc reçu par la jante
	};
	inline Effets effets(float bar, float conseille)
	{
		Effets e;
		const float x = std::clamp(bar - conseille, -0.6f, 0.6f);   // écart en bar
		if (x < 0.0f) {
			e.usure = std::max(0.7f, 1.0f + 0.5f * x);        // -0,2 bar : usure x0,90
			e.crevaison = std::max(0.4f, 1.0f + 1.5f * x);    // -0,2 bar : crève avec un choc 30 % plus faible
			e.jante = 1.0f - 1.0f * x;                        // -0,2 bar : la jante prend 20 % de plus
		} else {
			e.usure = 1.0f + 1.5f * x;                        // +0,2 bar : usure x1,30
			e.crevaison = 1.0f + 0.5f * x;                    // +0,2 bar : il faut un choc 10 % plus fort
		}
		return e;
	}
}
