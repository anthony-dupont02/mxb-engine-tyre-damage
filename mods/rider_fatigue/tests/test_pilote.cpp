// Tests du modèle du pilote (MXB Rider Fatigue), sans le jeu.
#undef NDEBUG
#include "pilote.h"
#include <cassert>
#include <cmath>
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
		ModelePilote p; p.reception(4.0f); assert(p.fatigue() == 0.0f);   // bosses : rien
		p.reception(8.0f); assert(p.fatigue() == 0.0f);                    // pas encore roulé : pas de budget
		roulerMinutes(p, 1.0f); const float f0 = p.fatigue();
		p.reception(8.0f); assert(p.fatigue() > f0 + 0.3f && p.fatigue() <= f0 + 0.8f);
		// Piste pleine de bosses et de sauts : une réception par seconde pendant 10 min
		ModelePilote q, r;
		for (int i = 0; i < 600; ++i) { for (int k = 0; k < 10; ++k) { q.rouler(0.1f, 0.6f, 0.2f, 0.2f); r.rouler(0.1f, 0.6f, 0.2f, 0.2f); } q.reception(9.0f); }
		assert(q.fatigue() - r.fatigue() <= 10.0f * MAX_CHOCS_MINUTE + 3.0f + 0.01f);   // au plus 1,5 %/min (+ réserve)
		assert(q.fatigue() < 45.0f);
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
		const double* R = DUREES_MODE[REALISTE];
		Blessure b; b.type = CHEVILLE; b.gravite = LEGERE; b.restant = R[LEGERE]; p.blessures.push_back(b);
		b.type = GENOU; b.gravite = GRAVE; b.restant = R[GRAVE]; p.blessures.push_back(b);
		p.tempsReel(31.0 * 60.0);
		assert(p.blessures.size() == 1 && p.blessures[0].type == GENOU);   // la légère a guéri
		assert(p.prixSoin(0) == PRIX_SOIN[GRAVE]);
		p.soigner(0);
		assert(p.blessures.size() == 1 && p.blessures[0].gravite == MOYENNE && p.blessures[0].restant <= R[MOYENNE]);
		assert(p.prixSoin(0) == PRIX_SOIN[MOYENNE]);
		p.soigner(0); assert(p.blessures.empty());
		std::puts("OK: injuries heal in real time; the doctor heals minor/moderate now and shortens serious ones.");
	}
	{   // 0.3 - Modes de guérison : Arcade / Réaliste / Hardcore
		assert(DUREES_MODE[ARCADE][LEGERE] == 5 * 60 && DUREES_MODE[ARCADE][GRAVE] == 30 * 60);
		assert(DUREES_MODE[REALISTE][LEGERE] == 30 * 60 && DUREES_MODE[REALISTE][MOYENNE] == 6 * 3600 && DUREES_MODE[REALISTE][GRAVE] == 48 * 3600);
		assert(DUREES_MODE[HARDCORE][LEGERE] == 2 * 3600 && DUREES_MODE[HARDCORE][GRAVE] == 72 * 3600);
		for (int m = 0; m < NB_MODES; ++m) for (int g = 1; g <= 3; ++g) assert(DUREES_MODE[m][g] <= DUREE_GUERISON[g]);
		ModelePilote p; assert(p.mode() == REALISTE);   // par défaut : les durées de la 0.2
		Hasard h(7);
		p.changerMode(ARCADE);
		while (p.blessures.empty()) p.chute(25.0f, h);
		assert(p.blessures[0].restant <= DUREES_MODE[ARCADE][GRAVE]);
		// Changer de mode garde la proportion du temps restant
		p.blessures.clear(); p.changerMode(REALISTE);
		Blessure b; b.type = GENOU; b.gravite = MOYENNE; b.restant = 3.0 * 3600.0; p.blessures.push_back(b);   // moitié de 6 h
		p.changerMode(HARDCORE);
		assert(std::fabs(p.blessures[0].restant - 12.0 * 3600.0) < 1.0);   // moitié de 24 h
		p.changerMode(ARCADE);
		assert(std::fabs(p.blessures[0].restant - 7.5 * 60.0) < 1.0);      // moitié de 15 min
		// Le médecin suit le mode
		b.gravite = GRAVE; b.restant = DUREES_MODE[ARCADE][GRAVE]; p.blessures[0] = b;
		p.soigner(0); assert(p.blessures[0].restant <= DUREES_MODE[ARCADE][MOYENNE]);
		p.changerMode(99); assert(p.mode() == HARDCORE);
		p.fixerMode(-3); assert(p.mode() == ARCADE);
		std::puts("OK: healing modes Arcade / Realistic / Hardcore, remaining time follows the mode.");
	}
	{   // 0.3 - Deux bras : le droit (gaz, frein avant) et le gauche (embrayage, guidon)
		ModelePilote p;
		for (int i = 0; i < 20 * 600; ++i) p.rouler(0.1f, 0.9f, 0.6f, 0.0f, 0.1f, 0.0f);   // 20 min gaz et frein avant
		assert(p.bras(BRAS_DROIT) > p.bras(BRAS_GAUCHE) + 15.0f);
		ModelePilote q;
		for (int i = 0; i < 20 * 600; ++i) q.rouler(0.1f, 0.3f, 0.0f, 0.3f, 0.8f, 0.6f);   // embrayage et guidon
		assert(q.bras(BRAS_GAUCHE) > q.bras(BRAS_DROIT));
		// Pas tétanisé avant 15 min de roulage normal, tétanisé vers 30 min
		ModelePilote n; roulerMinutes(n, 15.0f); assert(!n.effets().brasTetanises);
		roulerMinutes(n, 17.0f); assert(n.effets().bras[1] && n.effets().brasTetanises);
		// Bras droit tétanisé : gaz et frein ; bras gauche : guidon
		ModelePilote d; d.fixerBras(0.0f, 100.0f);
		Effets e = d.effets(); assert(e.bras[1] && !e.bras[0] && e.gazMax < 0.85f && e.freinMax < 0.80f && e.guidonMax == 1.0f);
		d.fixerBras(100.0f, 0.0f);
		e = d.effets(); assert(e.bras[0] && !e.bras[1] && e.gazMax == 1.0f && e.guidonMax < 0.90f);
		// Un pilote fatigué se tétanise plus vite
		ModelePilote frais, fatigue; fatigue.fixerFatigue(90.0f);
		for (int i = 0; i < 600; ++i) { frais.rouler(0.1f, 0.6f, 0.2f, 0.2f); fatigue.rouler(0.1f, 0.6f, 0.2f, 0.2f); }
		assert(fatigue.bras(BRAS_DROIT) > frais.bras(BRAS_DROIT) * 1.5f);
		// Main gauche blessée : le bras gauche se fatigue plus vite
		ModelePilote m1, m2; Blessure b; b.type = MAIN_GAUCHE; b.gravite = GRAVE; b.restant = 100; m2.blessures.push_back(b);
		for (int i = 0; i < 600; ++i) { m1.rouler(0.1f, 0.5f, 0.2f, 0.2f); m2.rouler(0.1f, 0.5f, 0.2f, 0.2f); }
		assert(m2.bras(BRAS_GAUCHE) > m1.bras(BRAS_GAUCHE) * 1.3f);
		// Repos : les bras récupèrent en 6 min, plus vite que le corps
		d.fixerBras(100.0f, 100.0f); d.fixerFatigue(100.0f); d.reposer(6.0 * 60.0);
		assert(d.bras(BRAS_GAUCHE) == 0.0f && d.bras(BRAS_DROIT) == 0.0f && d.fatigue() > 30.0f);
		d.fixerBras(NAN, 500.0f); assert(d.bras(BRAS_GAUCHE) == 0.0f && d.bras(BRAS_DROIT) == 100.0f);
		std::puts("OK: left and right arm pump separately (throttle/front brake vs clutch/bars).");
	}
	{   // 0.3 - Historique des blessures : 10 au plus, la plus récente en premier ; aggravation repérée
		ModelePilote p;
		for (int i = 0; i < 15; ++i) { Evenement e; e.date = 1000 + i; p.noter(e); }
		assert(p.historique.size() == static_cast<size_t>(MAX_HISTORIQUE) && p.historique[0].date == 1014 && p.historique.back().date == 1005);
		Hasard h(3);
		ModelePilote q; int i = -1;
		while (i < 0) i = q.chute(25.0f, h);
		assert(!q.derniereAggravee());
		bool aggr = false;
		for (int k = 0; k < 200 && !aggr; ++k) aggr = q.chute(25.0f, h) >= 0 && q.derniereAggravee();
		assert(aggr);
		q.chute(3.0f, h); assert(!q.derniereAggravee());
		std::puts("OK: injury history keeps the last 10; worsened injuries are flagged.");
	}
	{   // 0.3 - Hydratation : la charge et la chaleur font transpirer ; on ne boit qu'hors de la piste
		ModelePilote p; assert(p.eau() == 100.0f && p.tempAir() == 20.0f);
		roulerMinutes(p, 30.0f);
		assert(p.eau() < 75.0f && p.eau() > 40.0f);
		ModelePilote chaud; chaud.fixerTempAir(35.0f); roulerMinutes(chaud, 30.0f);
		assert(chaud.eau() < p.eau() - 10.0f);
		chaud.fixerTempAir(NAN); assert(chaud.tempAir() == 20.0f);
		chaud.fixerTempAir(80.0f); assert(chaud.tempAir() == 50.0f);
		const float avant = p.eau();
		p.reposer(600.0, false); assert(p.eau() == avant);     // arrêté sur la piste : pas d'eau
		p.reposer(60.0, true);  assert(p.eau() > avant);       // au stand : on boit
		p.reposer(180.0);       assert(p.eau() == 100.0f);     // 3 min suffisent
		// Déshydraté : tout se fatigue plus vite
		ModelePilote sec, ok; sec.fixerEau(10.0f);
		assert(sec.effets().deshydrate && !ok.effets().deshydrate && sec.effets().multFatigue > 1.4f);
		for (int i = 0; i < 600; ++i) { sec.rouler(0.1f, 0.6f, 0.2f, 0.2f); ok.rouler(0.1f, 0.6f, 0.2f, 0.2f); }
		assert(sec.fatigue() > ok.fatigue() * 1.4f && sec.bras(BRAS_DROIT) > ok.bras(BRAS_DROIT) * 1.4f);
		sec.fixerEau(NAN); assert(sec.eau() == 100.0f);
		std::puts("OK: hydration drops with effort and heat, refills only off track, dehydration tires faster.");
	}
	{   // 0.3 - Jambes et dos : les réceptions surtout ; jambes fatiguées -> les bras encaissent plus
		ModelePilote p;
		roulerMinutes(p, 10.0f);
		const float j0 = p.jambes();
		assert(j0 > 0.0f && j0 < 20.0f && p.dos() < j0);
		for (int i = 0; i < 20; ++i) p.reception(9.0f);   // la réserve de 10 min de roulage
		assert(p.jambes() > j0 + 3.0f && p.dos() > 2.0f && p.jambes() > p.dos());
		ModelePilote a, b; b.fixerJambesDos(100.0f, 0.0f);
		assert(b.effets().jambes && !a.effets().jambes);
		roulerMinutes(a, 2.0f); roulerMinutes(b, 2.0f); const float ga = a.bras(BRAS_GAUCHE), gb = b.bras(BRAS_GAUCHE);
		a.reception(9.0f); b.reception(9.0f);
		assert(b.bras(BRAS_GAUCHE) - gb > (a.bras(BRAS_GAUCHE) - ga) * 1.4f);
		ModelePilote d; d.fixerJambesDos(0.0f, 100.0f);
		assert(d.effets().dos && d.effets().multFatigue > 1.15f);
		d.reposer(10.0 * 60.0, false); assert(d.dos() == 0.0f);
		d.fixerJambesDos(NAN, 300.0f); assert(d.jambes() == 0.0f && d.dos() == 100.0f);
		std::puts("OK: legs and back tire mostly on landings; tired legs pass the shocks to the arms.");
	}
	{   // Chutes : fatiguent un peu, pas énormément (essai réel : 8 chutes en 7 min)
		Hasard h(21); ModelePilote p;
		const float v[8] = {7.2f, 18.6f, 8.6f, 11.7f, 13.1f, 14.4f, 1.4f, 21.1f};   // km/h de l'essai / 3,6
		for (float x : v) p.chute(x, h);
		assert(p.fatigue() > 10.0f && p.fatigue() < 25.0f);
		ModelePilote q; q.chute(3.0f, h); assert(q.fatigue() > 0.0f && q.fatigue() <= 0.5f);
		std::puts("OK: crashes tire a little (8 crashes about 20 %).");
	}
	{   // Condition physique selon le grade de carrière (E&TD) ; sans grade = réglages de base
		ModelePilote base; assert(base.grade == SANS_GRADE && base.effets().multFatigue == 1.0f);
		for (int g = 1; g < NB_GRADES; ++g)
			assert(CONDITION_FATIGUE[g] < CONDITION_FATIGUE[g - 1] && CONDITION_REPOS[g] > CONDITION_REPOS[g - 1] && CONDITION_BLESSURE[g] < CONDITION_BLESSURE[g - 1]);
		ModelePilote legende; legende.grade = LEGENDE;
		roulerMinutes(base, 20.0f); roulerMinutes(legende, 20.0f);
		assert(legende.fatigue() < base.fatigue() * 0.75f && legende.bras(BRAS_DROIT) < base.bras(BRAS_DROIT) * 0.75f);
		// Récupération plus rapide pour un pilote en forme
		base.fixerFatigue(60.0f); legende.fixerFatigue(60.0f);
		base.reposer(120.0, false); legende.reposer(120.0, false);
		assert(legende.fatigue() < base.fatigue() - 5.0f);
		// Moins de blessures avec l'expérience
		Hasard h1(9), h2(9); int nd = 0, nl = 0;
		for (int i = 0; i < 2000; ++i) { ModelePilote a, b; b.grade = LEGENDE; nd += a.chute(15.0f, h1) >= 0; nl += b.chute(15.0f, h2) >= 0; }
		assert(nd > nl * 1.1f);
		ModelePilote x; x.grade = 99; assert(x.effets().multFatigue == CONDITION_FATIGUE[LEGENDE]);
		std::puts("OK: physical condition improves with the career rank (no rank = base, legend -30 % fatigue).");
	}
	{   // 3.1 : liaison MXRP Ragdoll : la blessure suit les parties du corps touchées
		const float tete[6] = {1, 0, 0, 0, 0, 0}, jambes[6] = {0, 0, 0, 0, 1, 1}, brasG[6] = {0, 0, 1, 0, 0, 0}, rien[6] = {0, 0, 0, 0, 0, 0};
		Hasard h(21); int commotions = 0, autres = 0, piedsGenoux = 0, nj = 0, gauche = 0, ng = 0;
		for (int i = 0; i < 600; ++i) {
			ModelePilote a; const int k = a.chute(20.0f, tete, h);
			if (k >= 0) { if (a.blessures[k].type == COMMOTION) ++commotions; else ++autres; }
			ModelePilote b; const int kb = b.chute(20.0f, jambes, h);
			if (kb >= 0) { ++nj; if (b.blessures[kb].type == GENOU || b.blessures[kb].type == CHEVILLE) ++piedsGenoux; }
			ModelePilote c; const int kc = c.chute(20.0f, brasG, h);
			if (kc >= 0) { ++ng; const Blessure& bl = c.blessures[kc]; if (bl.type == MAIN_GAUCHE || (bl.type == EPAULE && bl.cote == -1)) ++gauche; }
		}
		assert(commotions > 0 && autres == 0 && nj > 0 && piedsGenoux == nj && ng > 0 && gauche == ng);
		// Rien touché = comme sans le ragdoll ; choc franc = plus de blessures qu'un frôlement
		Hasard h1(5), h2(5); ModelePilote x, y; assert(x.chute(15.0f, rien, h1) == y.chute(15.0f, h2));
		const float leger[6] = {0, 0.1f, 0, 0, 0, 0}, fort[6] = {0, 1, 0, 0, 0, 0};
		Hasard h3(8), h4(8); int nl = 0, nf = 0;
		for (int i = 0; i < 2000; ++i) { ModelePilote p, q; nl += p.chute(15.0f, leger, h3) >= 0; nf += q.chute(15.0f, fort, h4) >= 0; }
		assert(nf > nl * 1.5f);
		// A pied : courir fatigue plus que marcher ; une jambe blessée ralentit et peut interdire la course
		ModelePilote m, c2; m.aPied(200.0f, 0.0f); c2.aPied(0.0f, 200.0f);
		assert(m.fatigue() > 0.0f && c2.fatigue() > m.fatigue() * 3.0f && c2.eau() < 100.0f && m.eau() == 100.0f);
		ModelePilote blesse; assert(blesse.vitesseMarche() == 1.0f && blesse.courseAutorisee() && blesse.tempsRelevage() == 1.0f);
		Blessure g; g.type = CHEVILLE; g.gravite = GRAVE; g.restant = 100.0; blesse.blessures.push_back(g);
		assert(blesse.vitesseMarche() < 0.6f && !blesse.courseAutorisee() && blesse.tempsRelevage() > 1.5f);
		std::puts("OK: MXRP Ragdoll link (injury follows the body parts hit, walking and running fatigue, walk speed).");
	}
	std::puts("ALL RIDER FATIGUE TESTS PASS");
}
