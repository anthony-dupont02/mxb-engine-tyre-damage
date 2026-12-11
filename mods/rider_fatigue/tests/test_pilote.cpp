// Tests du modèle du pilote (MXB Rider Fatigue), sans le jeu.
#undef NDEBUG
#include "pilote.h"
#include <cassert>
#include <cstdio>
using namespace pilote;

static void roulerMinutes(ModelePilote& p, float minutes, float gaz = 0.6f)
{
	for (int i = 0; i < static_cast<int>(minutes * 600); ++i) p.rouler(0.1f, gaz, 0.2f, 0.2f);
}

int main()
{
	{   // Fatigue : ~30 min de moto pour atteindre les bras tétanisés, pas avant 15 min
		ModelePilote p;
		roulerMinutes(p, 15.0f);
		assert(p.fatigue() < SEUIL_TETANIE && !p.effets().brasTetanises);
		roulerMinutes(p, 20.0f);
		assert(p.fatigue() > SEUIL_TETANIE && p.effets().brasTetanises);
		const Effets e = p.effets();
		assert(e.gazMax < 1.0f && e.gazMax > 0.75f && e.freinMax < 1.0f && e.freinMax > 0.70f);
		// Repos : 10 min de 100 % à 0
		p.reposer(5.0 * 60.0); assert(p.fatigue() < 50.0f);
		p.reposer(10.0 * 60.0); assert(p.fatigue() == 0.0f && p.effets().gazMax == 1.0f);
		std::puts("OK: fatigue builds over a moto, arm pump after ~30 min, rest brings it back.");
	}
	{   // Intensité : douce plus lente que dure
		ModelePilote a, b; a.intensite = 0.5f; b.intensite = 1.5f;
		roulerMinutes(a, 10.0f); roulerMinutes(b, 10.0f);
		assert(b.fatigue() > a.fatigue() * 2.5f);
		std::puts("OK: intensity (mild / hard).");
	}
	{   // Grosses réceptions : fatiguent, pas les petites
		ModelePilote p; p.reception(2.0f); assert(p.fatigue() == 0.0f);
		p.reception(6.0f); assert(p.fatigue() > 1.0f && p.fatigue() <= 4.0f);
		std::puts("OK: hard landings add fatigue.");
	}
	{   // Chutes : lentes sans blessure, rapides souvent blessé ; blessures limitées et aggravées
		Hasard h(42);
		int blesseLent = 0, blesseRapide = 0;
		for (int i = 0; i < 400; ++i) { ModelePilote p; if (p.chute(4.0f, h) >= 0) ++blesseLent; }
		for (int i = 0; i < 400; ++i) { ModelePilote p; if (p.chute(25.0f, h) >= 0) ++blesseRapide; }
		assert(blesseLent == 0 && blesseRapide > 250 && blesseRapide < 380);
		ModelePilote p;
		for (int i = 0; i < 100; ++i) p.chute(25.0f, h);
		assert(p.blessures.size() <= static_cast<size_t>(MAX_BLESSURES));
		for (const Blessure& b : p.blessures) assert(b.gravite >= LEGERE && b.gravite <= GRAVE && b.restant > 0.0);
		std::puts("OK: slow crashes do not injure, fast ones often do; at most 6 injuries.");
	}
	{   // Effets des blessures
		ModelePilote p;
		Blessure b; b.type = POIGNET_DROIT; b.gravite = MOYENNE; b.restant = 100; p.blessures.push_back(b);
		assert(p.effets().gazMax < 0.85f && p.effets().direction == 0.0f);
		b.type = EPAULE; b.cote = -1; p.blessures.push_back(b);
		assert(p.effets().direction < 0.0f);
		b.type = COTES; p.blessures.push_back(b);
		assert(p.effets().multFatigue > 1.5f);
		std::puts("OK: wrist limits throttle, shoulder pulls the steering, ribs tire you faster.");
	}
	{   // Guérison en temps réel et soins
		ModelePilote p;
		Blessure b; b.type = CHEVILLE; b.gravite = LEGERE; b.restant = DUREE_GUERISON[LEGERE]; p.blessures.push_back(b);
		b.type = GENOU; b.gravite = GRAVE; b.restant = DUREE_GUERISON[GRAVE]; p.blessures.push_back(b);
		p.tempsReel(31.0 * 60.0);
		assert(p.blessures.size() == 1 && p.blessures[0].type == GENOU);   // la légère a guéri
		assert(p.prixSoin(0) == PRIX_SOIN[GRAVE]);
		p.soigner(0);
		assert(p.blessures.size() == 1 && p.blessures[0].gravite == MOYENNE && p.blessures[0].restant <= DUREE_GUERISON[MOYENNE]);
		assert(p.prixSoin(0) == PRIX_SOIN[MOYENNE]);
		p.soigner(0); assert(p.blessures.empty());
		std::puts("OK: injuries heal in real time; the doctor heals minor/moderate now and shortens serious ones.");
	}
	std::puts("ALL RIDER FATIGUE TESTS PASS");
}
