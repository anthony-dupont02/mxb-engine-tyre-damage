// Tests des traductions de MXB Rider Fatigue, compilés en CP1252 comme le plugin
#include "traductions_rider.h"
#include <cstdio>
#include <cstring>
using namespace rider_tr;

int main()
{
	int echecs = 0;
	const int n = static_cast<int>(sizeof(TRADUCTIONS) / sizeof(TRADUCTIONS[0]));
	for (int i = 1; i < n; ++i)
		if (std::strcmp(TRADUCTIONS[i - 1].fr, TRADUCTIONS[i].fr) >= 0) { printf("ECHEC : ordre %d\n", i); ++echecs; }
	for (int i = 0; i < n; ++i)
		for (int l = LANGUE_ES; l < NB_LANGUES; ++l) {
			const char* t = traduire(l, TRADUCTIONS[i].fr, "anglais");
			if (t != TRADUCTIONS[i].autres[l - LANGUE_ES]) { printf("ECHEC : %s introuvable (langue %d)\n", TRADUCTIONS[i].fr, l); ++echecs; }
			if (std::strlen(t) >= 90) { printf("ECHEC : trop long pour l'affichage : %s\n", t); ++echecs; }
		}
	if (std::strcmp(traduire(LANGUE_FR, "Genou", "Knee"), "Genou") || std::strcmp(traduire(LANGUE_EN, "Genou", "Knee"), "Knee")
	    || std::strcmp(traduire(LANGUE_DE, "Genou", "Knee"), "Knie") || std::strcmp(traduire(LANGUE_IT, "texte inconnu", "unknown"), "unknown")) { puts("ECHEC : traduire"); ++echecs; }
	if (langueDeWindows(0x0C) != LANGUE_FR || langueDeWindows(0x07) != LANGUE_DE || langueDeWindows(0x11) != LANGUE_EN) { puts("ECHEC : langue de Windows"); ++echecs; }
	if (echecs) return 1;
	printf("ALL RIDER FATIGUE TRANSLATION TESTS PASS (%d texts x 6 languages)\n", n);
	return 0;
}
