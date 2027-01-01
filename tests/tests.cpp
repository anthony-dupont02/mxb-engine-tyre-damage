// Tests de la logique de dégâts, sans MX Bikes.
#include "moto3d.h"
#include <cmath>
#include <cstdio>

#include "degats.h"
#include "effets_manette.h"
#include "freins.h"
#include "embrayage.h"
#include "profil_moteur.h"
#include "traductions.h"
#include "usure.h"
#include "chocs.h"
#include "rodage.h"
#include "pression.h"
#include "course_virtuelle.h"
#include "equipes.h"
#include "palmares.h"
#include "sponsors.h"
#include "championnat.h"
#include "zone_reparation.h"
#include "calendrier.h"
#include "depart.h"
#include "champ_ligne.h"
#include "pont.h"
#include <cstring>
#include "entretien.h"
#include "mecanique.h"
#include "carburant.h"
#include "fantomes.h"
#include <cstddef>

static int g_echecs = 0;
#define VERIFIER(cond) do { if (!(cond)) { printf("ECHEC ligne %d : %s\n", __LINE__, #cond); ++g_echecs; } } while (0)

static EntreeDegats roulage(int rpm = 8000)
{
	EntreeDegats e{};
	e.dt = 0.01f; e.rpm = rpm; e.limiteur = 13000;
	e.tempMoteur = 90.0f; e.tempAlarmeHaute = 115.0f;
	e.vitesse = 15.0f; e.roueAuSol[0] = e.roueAuSol[1] = 1;
	return e;
}

int main()
{
	// 1. Roulage normal : pas d'usure, gaz plein
	{
		ModeleDegats m;
		for (int i = 0; i < 6000; ++i) m.mettreAJour(roulage());
		VERIFIER(m.usureMoteur() == 0.0f);
		VERIFIER(m.facteurGaz() == 1.0f);
		VERIFIER(m.decalageDirection(15.0f) == 0.0f);
	}
	// 2. Au rupteur : 1,5 %/s -> casse en environ 67 s
	{
		ModeleDegats m;
		m.reglages.usureRupteurParSeconde = 1.5f;
		int evts = 0;
		float tFatigue = -1, tCasse = -1;
		for (int i = 0; i < 8000; ++i) {
			const int e = m.mettreAJour(roulage(13000));
			if ((e & EVT_MOTEUR_FATIGUE) && tFatigue < 0) tFatigue = i * 0.01f;
			if ((e & EVT_MOTEUR_CASSE) && tCasse < 0) tCasse = i * 0.01f;
			evts |= e;
		}
		printf("Rupteur : fatigue a %.1f s, casse a %.1f s\n", tFatigue, tCasse);
		VERIFIER(evts & EVT_MOTEUR_FATIGUE);
		VERIFIER(evts & EVT_MOTEUR_AGONIE);
		VERIFIER(evts & EVT_MOTEUR_CASSE);
		VERIFIER(std::fabs(tCasse - 66.7f) < 1.0f);
		VERIFIER(m.moteurCasse());
		VERIFIER(m.facteurGaz() == 0.0f);
		m.reparer();
		VERIFIER(m.usureMoteur() == 0.0f && m.facteurGaz() == 1.0f);
	}
	// 3. Moteur fatigué : la puissance baisse peu à peu (1.3), de 100 % à 50 d'usure jusqu'à 85 % à 80
	{
		ModeleDegats m;
		m.reglages.usureRupteurParSeconde = 1.5f;
		for (int i = 0; i < 3500; ++i) m.mettreAJour(roulage(13000)); // ~52 %
		VERIFIER(m.usureMoteur() > 50.0f && m.usureMoteur() < 80.0f);
		const float reste = (80.0f - m.usureMoteur()) / 30.0f;
		const float attendu = 0.75f + 0.25f * reste * reste;
		VERIFIER(std::fabs(m.facteurGaz() - attendu) < 1e-4f);
		VERIFIER(m.facteurGaz() < 1.0f && m.facteurGaz() > 0.75f);
	}
	// 4. Agonie : ratés (gaz coupé par moments)
	{
		ModeleDegats m;
		m.reglages.usureRupteurParSeconde = 1.5f;
		for (int i = 0; i < 5500; ++i) m.mettreAJour(roulage(13000)); // ~82 %
		int coupures = 0, normaux = 0;
		for (int i = 0; i < 1000; ++i) {
			m.mettreAJour(roulage(8000));
			if (m.facteurGaz() == 0.0f) ++coupures; else if (m.facteurGaz() >= 0.6f && m.facteurGaz() <= 0.85f) ++normaux;
		}
		printf("Agonie sur 10 s : %d ticks coupes, %d ticks entre 60 et 85 %%\n", coupures, normaux);
		VERIFIER(coupures > 20 && coupures < 400);
		VERIFIER(normaux > 500);
	}
	// 4b. Valeur par défaut v2 : 0,75 %/s, et rien quand la roue arrière est en l'air
	{
		ModeleDegats m;
		for (int i = 0; i < 1000; ++i) m.mettreAJour(roulage(13000));
		VERIFIER(std::fabs(m.usureMoteur() - 7.5f) < 0.2f);
		ModeleDegats air;
		EntreeDegats e = roulage(13000); e.roueAuSol[1] = 0;
		for (int i = 0; i < 1000; ++i) air.mettreAJour(e);
		VERIFIER(air.usureMoteur() == 0.0f);
	}
	// 5. Surrégime : +8 % une fois par seconde maximum
	{
		ModeleDegats m;
		for (int i = 0; i < 50; ++i) m.mettreAJour(roulage(14000)); // 0,5 s au-delà du rupteur
		printf("Surregime 0,5 s : usure %.2f %%\n", m.usureMoteur());
		VERIFIER(m.usureMoteur() > 8.0f && m.usureMoteur() < 9.5f);
	}
	// 6. Surchauffe
	{
		ModeleDegats m;
		EntreeDegats e = roulage(); e.tempMoteur = 120.0f;
		for (int i = 0; i < 1000; ++i) m.mettreAJour(e);
		VERIFIER(std::fabs(m.usureMoteur() - 20.0f) < 0.5f);
	}
	// Surchauffe progressive : transition continue au seuil, moteur tournant.
	{
		for (float ecart : {0.0f, 0.5f, 1.0f, 5.0f, 10.0f, 30.0f, 80.0f}) {
			ModeleDegats m; m.reglages.thermiqueProgressive = true;
			EntreeDegats e = roulage(); e.tempMoteur = e.tempAlarmeHaute + ecart;
			for (int i=0;i<100;++i) m.mettreAJour(e);
			const float attendu=ecart>0?2.0f*std::min(ecart/10.0f,3.0f):0.0f;
			VERIFIER(std::fabs(m.usureMoteur()-attendu)<0.001f);
		}
		ModeleDegats m; m.reglages.thermiqueProgressive=true;
		EntreeDegats e=roulage(); e.tempAlarmeHaute=0; e.tempMoteur=150;
		m.mettreAJour(e); VERIFIER(m.usureMoteur()==0);
		e.tempAlarmeHaute = 115;
		e.rpm = 0;
		m.mettreAJour(e); VERIFIER(m.usureMoteur()==0);
	}
	// 7. Chute rapide (> 54 km/h) : +3 % une seule fois, crevaisons avec 100 % de chance
	{
		ModeleDegats m;
		m.reglages.chanceChute = 100.0f;
		EntreeDegats e = roulage(); e.chute = 1; e.vitesse = 20.0f;
		for (int i = 0; i < 100; ++i) m.mettreAJour(e);
		VERIFIER(std::fabs(m.usureMoteur() - 3.0f) < 0.01f);
		VERIFIER(m.pneuAvantCreve() && m.pneuArriereCreve());
		VERIFIER(std::fabs(m.facteurGaz() - 0.55f) < 1e-5f);
	}
	// 7b. Chute à 50 km/h : rien du tout
	{
		ModeleDegats m;
		m.reglages.chanceChute = 100.0f;
		EntreeDegats e = roulage(); e.chute = 1; e.vitesse = 14.0f;
		for (int i = 0; i < 100; ++i) m.mettreAJour(e);
		VERIFIER(m.usureMoteur() == 0.0f && !m.pneuAvantCreve() && !m.pneuArriereCreve());
	}
	// 7c. La moto qui roule par terre : moteur emballé et rebonds violents ne comptent pas
	{
		int crevaisons = 0;
		float usureMax = 0.0f;
		for (int essai = 0; essai < 200; ++essai) {
			ModeleDegats m(essai + 1);
			m.reglages.chanceChute = 0.0f;
			EntreeDegats e = roulage(14000); e.chute = 1; e.vitesse = 20.0f;
			for (int rebond = 0; rebond < 4; ++rebond) {
				e.roueAuSol[0] = e.roueAuSol[1] = 0;
				for (int i = 0; i < 40; ++i) m.mettreAJour(e);
				e.roueAuSol[0] = e.roueAuSol[1] = 1;
				e.vitesseSuspension[0] = e.vitesseSuspension[1] = 12.0f;
				for (int i = 0; i < 20; ++i) m.mettreAJour(e);
			}
			e.chute = 0; e.vitesse = 0.0f; e.vitesseSuspension[0] = e.vitesseSuspension[1] = 0.0f;
			e.roueAuSol[0] = e.roueAuSol[1] = 0;                       // la moto se relève
			for (int i = 0; i < 40; ++i) m.mettreAJour(e);
			e.roueAuSol[0] = e.roueAuSol[1] = 1; e.vitesseSuspension[0] = e.vitesseSuspension[1] = 12.0f;
			for (int i = 0; i < 20; ++i) m.mettreAJour(e);
			crevaisons += m.pneuAvantCreve() + m.pneuArriereCreve();
			usureMax = std::max(usureMax, m.usureMoteur());
		}
		printf("Moto par terre : %d crevaisons sur 400 pneus, usure max %.1f %%\n", crevaisons, usureMax);
		VERIFIER(crevaisons == 0);
		VERIFIER(usureMax <= 3.01f);
	}
	// 8. Chute lente : rien
	{
		ModeleDegats m;
		m.reglages.chanceChute = 100.0f;
		EntreeDegats e = roulage(); e.chute = 1; e.vitesse = 3.0f;
		m.mettreAJour(e);
		VERIFIER(m.usureMoteur() == 0.0f && !m.pneuAvantCreve());
	}
	// 9. Atterrissages : doux = jamais de crevaison, violent = crevaisons
	{
		int crevaisonsDoux = 0, crevaisonsViolent = 0;
		for (int essai = 0; essai < 200; ++essai) {
			for (int violent = 0; violent < 2; ++violent) {
				ModeleDegats m(essai + 1);
				EntreeDegats e = roulage();
				e.roueAuSol[0] = e.roueAuSol[1] = 0;
				for (int i = 0; i < 80; ++i) m.mettreAJour(e);          // 0,8 s en l'air
				e.roueAuSol[0] = e.roueAuSol[1] = 1;
				e.vitesseSuspension[0] = e.vitesseSuspension[1] = violent ? -7.0f : -2.0f;
				int evts = 0;
				for (int i = 0; i < 20; ++i) evts |= m.mettreAJour(e);
				VERIFIER(evts & EVT_ATTERRISSAGE);
				const int n = (m.pneuAvantCreve() ? 1 : 0) + (m.pneuArriereCreve() ? 1 : 0);
				if (violent) crevaisonsViolent += n; else crevaisonsDoux += n;
			}
		}
		printf("Atterrissages : %d crevaisons (doux), %d crevaisons (violents, sur 400 pneus)\n", crevaisonsDoux, crevaisonsViolent);
		VERIFIER(crevaisonsDoux == 0);
		VERIFIER(crevaisonsViolent > 40 && crevaisonsViolent < 200);   // 3.2 : moins fragile
	}
	// 10. Petit saut (< 0,25 s) : pas compté comme atterrissage
	{
		ModeleDegats m;
		EntreeDegats e = roulage();
		e.roueAuSol[0] = 0;
		for (int i = 0; i < 10; ++i) m.mettreAJour(e);
		e.roueAuSol[0] = 1; e.vitesseSuspension[0] = -9.0f;
		int evts = 0;
		for (int i = 0; i < 20; ++i) evts |= m.mettreAJour(e);
		VERIFIER(!(evts & EVT_ATTERRISSAGE));
	}
	// 11. Pneu avant crevé : la direction tremble, plus fort avec la vitesse
	{
		ModeleDegats m;
		m.creverPneu(0);
		float maxLent = 0, maxRapide = 0;
		for (int i = 0; i < 200; ++i) {
			m.mettreAJour(roulage());
			maxLent = std::fmax(maxLent, std::fabs(m.decalageDirection(2.0f)));
			maxRapide = std::fmax(maxRapide, std::fabs(m.decalageDirection(20.0f)));
		}
		printf("Pneu avant creve : decalage max %.3f (lent) %.3f (rapide)\n", maxLent, maxRapide);
		VERIFIER(maxRapide > 0.09f && maxRapide <= 0.3f);
		VERIFIER(maxLent < maxRapide * 0.2f);
		VERIFIER(std::fabs(m.facteurGaz() - 0.7f) < 1e-5f);
	}
	// 12. Effets sur la manette
	{
		short a[6] = {0, 0, 0, 0, 0, 255};
		EtatCasse etat{0.5f, 0.0f, AXE_GAZ_RT, 1};
		appliquerEffets(a, etat);
		VERIFIER(a[AXE_RT] == 128);

		short b[6] = {32000, 0, 0, 0, 0, 255};
		EtatCasse inactif{0.0f, 0.3f, AXE_GAZ_RT, 0};
		appliquerEffets(b, inactif);
		VERIFIER(b[AXE_RT] == 255 && b[AXE_LX] == 32000); // inactif : rien ne change

		short c[6] = {32000, 0, 0, 0, 0, 200};
		EtatCasse casse{0.0f, 0.3f, AXE_GAZ_RT, 1};
		appliquerEffets(c, casse);
		VERIFIER(c[AXE_RT] == 0 && c[AXE_LX] == 32767);  // gaz coupé, direction bornée

		short d[6] = {0, 0, 0, 20000, 0, 0};
		EtatCasse stick{0.5f, 0.0f, AXE_GAZ_RY_HAUT, 1};
		appliquerEffets(d, stick);
		VERIFIER(d[AXE_RY] == 10000);
		short e2[6] = {0, 0, 0, -20000, 0, 0};
		appliquerEffets(e2, stick);
		VERIFIER(e2[AXE_RY] == -20000); // le stick vers le bas (frein) n'est pas bridé

		short f[6] = {-32768, 0, 0, 0, 0, 0};
		EtatCasse gauche{1.0f, -0.3f, AXE_GAZ_RT, 1};
		appliquerEffets(f, gauche);
		VERIFIER(f[AXE_LX] == -32768);
	}

	// 20. Freins : un long freinage fort les fait chauffer, puis ils refroidissent en roulant
	{
		ModeleFreins f;
		for (int i = 0; i < 100; ++i) f.mettreAJour(0.3f, 15.0f, 0.01f);   // freinage normal 1 s
		VERIFIER(!f.chauds() && f.facteur() > 0.99f);
		for (int i = 0; i < 800; ++i) f.mettreAJour(1.0f, 20.0f, 0.01f);   // 8 s à fond à 72 km/h
		VERIFIER(f.chauds());
		VERIFIER(f.facteur() < 1.0f && f.facteur() >= 0.55f);
		for (int i = 0; i < 3000; ++i) f.mettreAJour(0.0f, 15.0f, 0.01f);  // 30 s sans freiner
		VERIFIER(!f.chauds());
		printf("Freins : chaleur %.2f, usure %.2f %% apres 9 s de freinage\n", f.chaleur(), f.usure());
		VERIFIER(f.usure() > 0.0f && f.usure() < 5.0f);
	}
	// 21z. 3.2 : fantômes superposés : ils s'écartent ; loin l'un de l'autre ou arrêtés : rien ne bouge
	{
		float x[3] = {0.0f, 0.1f, 0.0f}, z[3] = {0.0f, 0.5f, 10.0f}; const float dx[3] = {0, 0, 0}, dz[3] = {1, 1, 1}; const int a[3] = {1, 1, 1};
		fantomes::separer(x, z, dx, dz, a, 3);
		VERIFIER(std::fabs(x[1] - x[0]) > 0.8f && std::fabs(z[1] - 0.5f) < 1e-3f && x[2] == 0.0f && z[2] == 10.0f);
		float x2[2] = {0.0f, 0.0f}, z2[2] = {0.0f, 0.2f}; const int b[2] = {1, 0};
		fantomes::separer(x2, z2, dx, dz, b, 2);
		VERIFIER(x2[0] == 0.0f && x2[1] == 0.0f);
	}
	// 21. Freins usés : paliers d'efficacité ; réparation ; usure coupée
	{
		ModeleFreins f;
		f.user(35.0f); VERIFIER(f.facteurUsure() == 1.0f);
		f.user(50.0f); VERIFIER(std::fabs(f.facteurUsure() - 0.85f) < 0.001f);
		f.user(60.0f); VERIFIER(std::fabs(f.facteur() - 0.80f) < 0.001f);
		f.user(80.0f); VERIFIER(std::fabs(f.facteurUsure() - 0.70f) < 0.001f);
		f.user(85.0f); VERIFIER(std::fabs(f.facteur() - 0.65f) < 0.001f);
		f.user(100.0f); VERIFIER(std::fabs(f.facteur() - 0.5f) < 0.001f);
		f.reparer(); VERIFIER(f.facteur() == 1.0f && f.usure() == 0.0f);
		f.reglages.multiplicateurUsure = 0.0f;
		for (int i = 0; i < 1000; ++i) f.mettreAJour(1.0f, 20.0f, 0.01f);
		VERIFIER(f.usure() == 0.0f);
	}
	// 21b. 3.1 : disques. ~5 fois moins vite que les plaquettes ; métal contre métal = bien plus vite ;
	//      disque usé = freine moins et chauffe plus ; réparations séparées
	{
		ModeleFreins f;
		for (int i = 0; i < 2000; ++i) f.mettreAJour(0.6f, 15.0f, 0.01f);
		printf("Freins : plaquettes %.2f %%, disque %.2f %%\n", f.usure(), f.disque());
		VERIFIER(f.disque() > 0.0f && f.disque() < f.usure() * 0.3f && f.disque() > f.usure() * 0.1f);
		ModeleFreins neuf, fini; fini.user(100.0f);
		for (int i = 0; i < 500; ++i) { neuf.mettreAJour(0.6f, 15.0f, 0.01f); fini.mettreAJour(0.6f, 15.0f, 0.01f); }
		VERIFIER(fini.metalContreMetal() && !neuf.metalContreMetal() && fini.disque() > neuf.disque() * 4.0f);
		ModeleFreins d; d.userDisque(50.0f); VERIFIER(d.facteur() == 1.0f);
		d.userDisque(100.0f); VERIFIER(std::fabs(d.facteur() - 0.85f) < 0.001f && d.pire() == 100.0f);
		d.user(50.0f); VERIFIER(std::fabs(d.facteur() - 0.85f * 0.85f) < 0.001f);
		ModeleFreins froid, fin; fin.userDisque(100.0f);
		for (int i = 0; i < 300; ++i) { froid.mettreAJour(1.0f, 20.0f, 0.01f); fin.mettreAJour(1.0f, 20.0f, 0.01f); }
		VERIFIER(fin.chaleur() > froid.chaleur() * 1.3f);
		d.reparerPlaquettes(); VERIFIER(d.usure() == 0.0f && d.disque() == 100.0f);
		d.reparerDisque(); VERIFIER(d.disque() == 0.0f);
		d.user(40.0f); d.userDisque(40.0f); d.reparer(); VERIFIER(d.pire() == 0.0f);
		ModeleFreins off; off.reglages.multiplicateurUsure = 0.0f; off.user(100.0f);
		for (int i = 0; i < 1000; ++i) off.mettreAJour(1.0f, 20.0f, 0.01f);
		VERIFIER(off.disque() == 0.0f);
	}
	// 21c. 3.1 : rodage. Moteur 5 min, embrayage 2 min ; sage = -15 %, un peu de rupteur = normal,
	//      beaucoup = +10 % ; compte seulement en roulant ; sauvegarde / reprise
	{
		using namespace rodage;
		Rodage r; r.commencer(MOTEUR);
		VERIFIER(r.e[MOTEUR].actif() && r.facteur(MOTEUR) == 1.0f && !r.e[EMBRAYAGE].actif());
		Fin f = AUCUNE;
		for (int i = 0; i < 3100 && f == AUCUNE; ++i) f = r.avancer(MOTEUR, 0.6f, true, 0.1f);
		VERIFIER(f == BIEN && r.facteur(MOTEUR) == BONUS && !r.e[MOTEUR].actif());
		r.commencer(MOTEUR);   // pièce neuve : le bonus est perdu
		VERIFIER(r.facteur(MOTEUR) == 1.0f);
		f = AUCUNE;
		for (int i = 0; f == AUCUNE && i < 4000; ++i) f = r.avancer(MOTEUR, i % 10 == 0 ? 1.0f : 0.6f, true, 0.1f);   // 10 % du temps au rupteur
		VERIFIER(f == CORRECT && r.facteur(MOTEUR) == 1.0f);
		r.commencer(MOTEUR); f = AUCUNE;
		for (int i = 0; f == AUCUNE && i < 4000; ++i) f = r.avancer(MOTEUR, 1.0f, true, 0.1f);
		VERIFIER(f == MAL && r.facteur(MOTEUR) == MALUS);
		r.commencer(EMBRAYAGE);
		for (int i = 0; i < 5000; ++i) VERIFIER(r.avancer(EMBRAYAGE, 0.9f, false, 0.1f) == AUCUNE);   // à l'arrêt : rien
		VERIFIER(r.e[EMBRAYAGE].restant == DUREE[EMBRAYAGE] && r.e[EMBRAYAGE].note == 1.0f);
		f = AUCUNE; int ticks = 0;
		for (; f == AUCUNE && ticks < 5000; ++ticks) f = r.avancer(EMBRAYAGE, 0.1f, true, 0.1f);
		VERIFIER(f == BIEN && ticks >= 1199 && ticks <= 1201);   // 2 min
		Rodage r2; r2.restaurer(MOTEUR, 123.0f, 0.55f, 0.85f); r2.restaurer(EMBRAYAGE, 999.0f, 2.0f, 0.3f);
		VERIFIER(r2.e[MOTEUR].restant == 123.0f && r2.e[MOTEUR].note == 0.55f && r2.facteur(MOTEUR) == BONUS);
		VERIFIER(r2.e[EMBRAYAGE].restant == DUREE[EMBRAYAGE] && r2.e[EMBRAYAGE].note == 1.0f && r2.facteur(EMBRAYAGE) == BONUS);
		printf("Rodage : OK\n");
	}
	// 21d. 3.1 : pression des pneus. Au conseil : aucun effet ; basse : moins d'usure, crève plus vite, jante plus exposée ;
	//      haute : plus d'usure, crève moins vite ; bornes et pas de 0,05 bar ; conseil par terrain (AR 0,05 plus bas)
	{
		using namespace pression;
		const Effets n = effets(0.9f, 0.9f);
		VERIFIER(n.usure == 1.0f && n.crevaison == 1.0f && n.jante == 1.0f);
		const Effets b = effets(0.7f, 0.9f), h = effets(1.1f, 0.9f);
		VERIFIER(b.usure < 1.0f && b.crevaison < 1.0f && b.jante > 1.0f);
		VERIFIER(h.usure > 1.0f && h.crevaison > 1.0f && h.jante == 1.0f);
		VERIFIER(std::fabs(b.usure - 0.9f) < 0.001f && std::fabs(b.crevaison - 0.7f) < 0.001f && std::fabs(h.usure - 1.3f) < 0.001f);
		VERIFIER(effets(0.0f, 1.3f).crevaison >= 0.4f && effets(0.0f, 1.3f).usure >= 0.7f);
		VERIFIER(arrondir(0.93f) == 0.95f && arrondir(0.1f) == MINI && arrondir(9.0f) == MAXI);
		VERIFIER(conseil(1, 0) == 0.70f && std::fabs(conseil(1, 1) - 0.65f) < 0.001f && conseil(3, 0) > conseil(0, 0) && conseil(99, 0) == conseil(0, 0));
		printf("Pression : OK\n");
	}
	// 21e. 3.1 : course contre des pilotes virtuels (départ lancé, place, écarts, classement, prime)
	{
		using namespace course;
		Course c;
		c.preparer(12, NIVEAU_PRO, 3, 0.0f, 7);
		VERIFIER(c.etat() == Course::REFERENCE);
		VERIFIER(!c.ligne(2.0f) && c.etat() == Course::REFERENCE);        // tour trop court : ignoré
		VERIFIER(c.ligne(100.0f) && c.etat() == Course::EN_COURSE && std::fabs(c.reference() - 100.0f) < 0.01f);
		for (int i = 0; i < 12; ++i) VERIFIER(c.pilote(i).nom[0] && c.pilote(i).rythme > 90.0f && c.pilote(i).rythme < 115.0f);
		for (int i = 0; i < 12; ++i) for (int j = i + 1; j < 12; ++j) VERIFIER(strcmp(c.pilote(i).nom, c.pilote(j).nom) != 0);
		// Très lent : dernier ; très rapide : premier
		for (int k = 0; k < 150 * 10; ++k) c.avancer(0.1f);
		VERIFIER(c.place() >= 10);
		float e = 0.0f; VERIFIER(c.devant(&e) >= 0 && e > 0.0f);
		{   // 3.2 : classement en direct (pour les autres plugins) : trié, le joueur dedans, à sa place
			Course::Direct d[MAX_PILOTES + 1]; const int nd = c.enDirect(d, MAX_PILOTES + 1);
			int ij = -1; for (int i = 0; i < nd; ++i) { if (d[i].indice < 0) ij = i; if (i) VERIFIER(d[i].ecart >= d[i - 1].ecart); }
			VERIFIER(nd == 13 && ij + 1 == c.place());
			Course vide; VERIFIER(vide.enDirect(d, MAX_PILOTES + 1) == 0);
		}
		Course r; r.preparer(8, NIVEAU_AMATEUR, 2, 100.0f, 3);
		VERIFIER(r.etat() == Course::ATTENTE && r.ligne(0.0f) && r.etat() == Course::EN_COURSE);
		for (int k = 0; k < 900; ++k) r.avancer(0.1f);        // 90 s : bien plus vite que le rythme amateur
		VERIFIER(r.place() == 1);
		VERIFIER(!r.ligne(90.0f) && r.ligne(90.0f) && r.etat() == Course::TERMINEE);
		for (int k = 0; k < 900; ++k) r.avancer(0.1f);        // l'horloge ne bouge plus après l'arrivée
		Ligne l[MAX_PILOTES + 1]; const int n = r.classement(l, MAX_PILOTES + 1);
		VERIFIER(n == 9 && l[0].joueur && l[0].place == 1 && std::fabs(l[0].temps - 90.0f) < 0.5f);
		for (int i = 1; i < n; ++i) VERIFIER(l[i].temps >= l[i - 1].temps);
		VERIFIER(r.prime(1) > r.prime(5) && r.prime(5) > r.prime(9) && r.prime(9) > 0);
		Course el; el.preparer(12, NIVEAU_ELITE, 8, 100.0f, 3);
		VERIFIER(el.prime(1) > r.prime(1));
		// Même graine = même grille
		Course a, b; a.preparer(10, NIVEAU_PRO, 5, 80.0f, 42); b.preparer(10, NIVEAU_PRO, 5, 80.0f, 42);
		for (int i = 0; i < 10; ++i) VERIFIER(a.pilote(i).cumul[5] == b.pilote(i).cumul[5]);
		printf("Course virtuelle : OK\n");
	}
	// 21j. 3.1 : qualifications, grille, départ arrêté, holeshot, départ anticipé
	{
		using namespace course;
		// Qualif + départ lancé : la qualif fixe la grille, chaque place coûte DECALAGE_PLACE
		Course q; q.preparer(8, NIVEAU_PRO, 3, 100.0f, 5, 0, true, false);
		VERIFIER(q.etat() == Course::QUALIF && q.qualif() && !q.arrete());
		VERIFIER(!q.ligne(1.0f) && q.etat() == Course::QUALIF);          // tour non valable
		VERIFIER(q.ligne(200.0f) && q.etat() == Course::EN_COURSE);     // très lent : dernier sur la grille
		VERIFIER(q.grilleJoueur() == 9 && std::fabs(q.horloge() - 8 * DECALAGE_PLACE) < 0.01f && q.qualifJoueur() == 200.0f);
		bool vu[10] = {}; vu[q.grilleJoueur()] = true;
		for (int i = 0; i < 8; ++i) { const int g = q.pilote(i).grille; VERIFIER(g >= 1 && g <= 9 && !vu[g]); vu[g] = true; VERIFIER(std::fabs(q.pilote(i).debut - DECALAGE_PLACE * (g - 1)) < 0.01f); }
		Ligne gq[MAX_PILOTES + 1]; VERIFIER(q.grilleQualif(gq, MAX_PILOTES + 1) == 9 && gq[8].joueur && gq[0].place == 1 && q.pole() > 0.0f && q.pole() < 200.0f);
		Course p; p.preparer(8, NIVEAU_PRO, 3, 100.0f, 5, 0, true, false);
		VERIFIER(p.ligne(60.0f) && p.grilleJoueur() == 1 && p.horloge() == 0.0f);   // très rapide : pole
		// Sans référence : le tour de référence sert de qualif
		Course r; r.preparer(8, NIVEAU_PRO, 3, 0.0f, 5, 0, true, true);
		VERIFIER(r.etat() == Course::REFERENCE && r.ligne(100.0f) && r.etat() == Course::GRILLE && r.grilleJoueur() >= 1);
		// Départ arrêté : on attend sur la grille, le passage de la ligne ne lance rien
		Course a; a.preparer(8, NIVEAU_AMATEUR, 2, 100.0f, 9, 0, true, true);
		VERIFIER(a.ligne(80.0f) && a.etat() == Course::GRILLE && a.grilleJoueur() == 1);
		VERIFIER(!a.ligne(80.0f) && a.etat() == Course::GRILLE && a.place() == 1);
		a.demarrerArrete(0.25f, 0.0f);
		VERIFIER(a.etat() == Course::EN_COURSE && a.premierPassage() && a.tourJoueur() == 1);
		for (int i = 0; i < 8; ++i) VERIFIER(a.pilote(i).debut > LANCEMENT + 0.25f * 100.0f);
		for (int k = 0; k < 200; ++k) a.avancer(0.1f);                    // 20 s jusqu'à la ligne : devant tout le monde
		VERIFIER(!a.ligne(20.0f) && !a.premierPassage() && a.holeshot() && a.prendreHoleshot() && !a.prendreHoleshot());
		VERIFIER(a.tourJoueur() == 1);                                    // le départ n'est pas un tour
		for (int k = 0; k < 850; ++k) a.avancer(0.1f);
		VERIFIER(!a.ligne(85.0f));
		for (int k = 0; k < 850; ++k) a.avancer(0.1f);
		VERIFIER(a.ligne(85.0f) && a.etat() == Course::TERMINEE);
		Ligne l[MAX_PILOTES + 1]; const int n = a.classement(l, MAX_PILOTES + 1);
		VERIFIER(n == 9 && l[0].joueur);
		for (int i = 1; i < n; ++i) VERIFIER(l[i].temps >= l[i - 1].temps);
		// Départ anticipé : +5 s ; dernier de la grille : pas de holeshot
		Course b; b.preparer(8, NIVEAU_PRO, 2, 100.0f, 9, 0, true, true);
		VERIFIER(b.ligne(130.0f) && b.grilleJoueur() == 9);
		b.demarrerArrete(0.5f, 5.0f);
		VERIFIER(std::fabs(b.horloge() - (8 * DECALAGE_PLACE + 5.0f)) < 0.01f && b.penalite() == 5.0f && b.place() == 9);
		for (int k = 0; k < 520; ++k) b.avancer(0.1f);
		VERIFIER(!b.ligne(52.0f) && !b.holeshot());
		// Rien à démarrer hors de la grille
		Course c; c.preparer(8, NIVEAU_PRO, 2, 100.0f, 9); c.demarrerArrete(0.5f, 0.0f);
		VERIFIER(c.etat() == Course::ATTENTE && c.grilleJoueur() == 0);
		printf("Qualifs et départ arrêté : OK\n");
	}
	// 21l. 3.1 : fantômes (trajectoire, temps, projection, position des pilotes virtuels)
	{
		using namespace fantomes;
		static Trajet tr;
		const float R = 50.0f, PI2 = 6.2831853f, LIGNE = 0.3f;   // cercle ; la ligne est à 0.3 de la position brute du jeu
		// Un tour : moitié rapide (10 m/s), moitié lente (5 m/s) -> temps du tour
		auto tempsDe = [&](float f) { return f < 0.5f ? f * PI2 * R / 10.0f : 0.5f * PI2 * R / 10.0f + (f - 0.5f) * PI2 * R / 5.0f; };
		const float T = tempsDe(1.0f);
		auto tour = [&](bool complet) {
			for (int i = 0; i < 3000; ++i) {
				const float f = (i + 0.5f) / 3000.0f;   // depuis la ligne
				if (!complet && f > 0.5f && f < 0.7f) continue;
				const float b = std::fmod(f + LIGNE, 1.0f), a = PI2 * f;
				tr.enregistrer(b, R * std::sin(a), 2.0f, R * std::cos(a), tempsDe(f));
			}
		};
		VERIFIER(!tr.ligneFranchie(LIGNE, 0.0f, false) && tr.ligne() == LIGNE);   // 1er passage : on apprend la ligne
		tour(false); VERIFIER(!tr.ligneFranchie(LIGNE + 0.001f, T, true) && !tr.pret());   // 20 % manquant : refusé
		tour(true); VERIFIER(tr.ligneFranchie(LIGNE, T, true) && tr.pret());
		VERIFIER(std::fabs(tr.tourRef() - T) < 1e-3f && std::fabs(tr.longueur() - PI2 * R) < 1.0f);
		{   // 3.1 : début du tour vu seulement à la fin (passage de la ligne avant que le jeu compte le tour) : temps non faussés
			static Trajet tb; tb.fixerLigne(LIGNE);
			for (int i = 0; i < 3000; ++i) {
				const float f = (i + 0.5f) / 3000.0f; if (f < 0.04f) continue;
				const float b = std::fmod(f + LIGNE, 1.0f), a = PI2 * f; tb.enregistrer(b, R * std::sin(a), 2.0f, R * std::cos(a), tempsDe(f));
			}
			for (int i = 0; i < 60; ++i) { const float f = (i + 0.5f) / 3000.0f, a = PI2 * f; tb.enregistrer(std::fmod(f + LIGNE, 1.0f), R * std::sin(a), 2.0f, R * std::cos(a), T + tempsDe(f)); }
			VERIFIER(tb.finTour(T, true) && std::fabs(tb.tempsA(0.5f) - tempsDe(0.5f) / T) < 0.02f && std::fabs(tb.fractionPourTemps(0.5f) - tr.fractionPourTemps(0.5f)) < 0.02f);
			// ancien fichier aux temps tous égaux : refusé à la lecture
			FILE* fx = std::fopen("test_trajet_faux.txt", "w");
			std::fprintf(fx, "MXBRT-TRAJET 2 %d 61.466 0.99985\n", fantomes::NB);
			for (int i = 0; i < fantomes::NB; ++i) std::fprintf(fx, "%.2f 1.00 %.2f 61.466\n", 0.1f * i, 0.2f * i);
			std::fclose(fx);
			static Trajet tf; VERIFIER(!tf.lire("test_trajet_faux.txt") && !tf.pret());
			std::remove("test_trajet_faux.txt");
		}
		// temps <-> fraction
		VERIFIER(std::fabs(tr.tempsA(0.5f) - tempsDe(0.5f) / T) < 0.01f);
		for (float e = 0.05f; e < 1.0f; e += 0.1f) VERIFIER(std::fabs(tr.tempsA(tr.fractionPourTemps(e)) - e) < 0.01f);
		VERIFIER(std::fabs(tr.fractionPourTemps(1.0f / 3.0f) - 0.5f) < 0.01f);   // 1/3 du temps = moitié du tour
		float x, y, z, dx, dz; tr.position(0.25f, x, y, z, dx, dz);
		VERIFIER(std::fabs(x - R) < 0.5f && std::fabs(z) < 0.5f && dz < -0.9f);
		VERIFIER(std::fabs(tr.depuisLigne(0.35f) - 0.05f) < 1e-4f && std::fabs(tr.depuisLigne(0.1f) - 0.8f) < 1e-4f);
		// Projection : droit devant = centre ; à droite = x > 0,5 ; plus loin = plus petit
		Camera c = cameraDerriere(0.0f, 0.0f, 0.0f, 0.0f);
		float sx, sy, pr, sx2, sy2, pr2;
		VERIFIER(projeter(c, 0.0f, 0.0f, 10.0f, sx, sy, pr) && std::fabs(sx - 0.5f) < 1e-4f && sy > c.horizon && std::fabs(pr - 13.5f) < 1e-3f);
		VERIFIER(projeter(c, 2.0f, 0.0f, 10.0f, sx2, sy2, pr2) && sx2 > 0.5f);
		VERIFIER(!projeter(c, 0.0f, 0.0f, -10.0f, sx, sy, pr));   // derrière
		c.miroir = true; VERIFIER(projeter(c, 2.0f, 0.0f, 10.0f, sx2, sy2, pr2) && sx2 < 0.5f);
		Camera c2 = cameraDerriere(0.0f, 0.0f, 0.0f, 1.5707963f);   // cap vers +X
		VERIFIER(projeter(c2, 10.0f, 0.0f, 0.0f, sx, sy, pr) && std::fabs(sx - 0.5f) < 1e-3f);
		// Pilote virtuel : 3 tours de 30 s, départ arrêté à 0.8 du tour, attente 1 s, ligne à 7 s
		float cumul[4] = {0, 30, 60, 90}, tours[3] = {30, 30, 30}, fr, prog;
		VERIFIER(localiser(tr, 0.5f, 7.0f, 1.0f, cumul, tours, 3, true, 0.8f, fr, prog) && fr == 0.8f && prog < 0.0f);   // sur la grille
		VERIFIER(localiser(tr, 4.0f, 7.0f, 1.0f, cumul, tours, 3, true, 0.8f, fr, prog) && fr > 0.8f && fr < 1.0f);    // vers la ligne
		VERIFIER(localiser(tr, 7.0f + 10.0f, 7.0f, 1.0f, cumul, tours, 3, true, 0.8f, fr, prog) && std::fabs(fr - 0.5f) < 0.01f && prog > 0.0f && prog < 1.0f);
		VERIFIER(localiser(tr, 7.0f + 45.0f, 7.0f, 1.0f, cumul, tours, 3, true, 0.8f, fr, prog) && prog > 1.0f && prog < 2.0f);
		VERIFIER(!localiser(tr, 7.0f + 95.0f, 7.0f, 1.0f, cumul, tours, 3, true, 0.8f, fr, prog));   // course finie
		// Chute : un tour de 45 s pour un rythme de 30 s -> 15 s au sol, puis il repart
		{
			float cu[3] = {0, 45, 75}, to[2] = {45, 30};
			int et = 0, auSol = 0, arret = 0; float fmin = 2.0f, fmax = -1.0f, dernier = -1.0f; bool recule = false;
			for (float s = 0.0f; s < 74.0f; s += 0.25f) {
				VERIFIER(localiser(tr, s, 0.0f, 0.0f, cu, to, 2, true, 0.0f, fr, prog, 30.0f, 3, &et));
				if (et == 2) { ++auSol; fmin = std::min(fmin, fr); fmax = std::max(fmax, fr); }
				if (et == 1) ++arret;
				if (prog < dernier - 1e-4f) recule = true;
				dernier = prog;
			}
			VERIFIER(auSol > 40 && auSol < 60 && arret >= 4 && fmax - fmin < 1e-4f && fmin > 0.1f && fmin < 0.9f && !recule);
			// tour normal : jamais arrêté
			float cu2[2] = {0, 30}, to2[1] = {30};
			for (float s = 0.0f; s < 29.0f; s += 0.5f) { localiser(tr, s, 0.0f, 0.0f, cu2, to2, 1, false, 0.0f, fr, prog, 30.0f, 3, &et); VERIFIER(et == 0); }
			for (float f2 = 0.0f; f2 < 1.0f; f2 += 0.01f) VERIFIER(std::fabs(ecartLigne(4, f2)) <= 2.2f);
		}
		// Sauvegarde / lecture
		VERIFIER(tr.ecrire("test_trajet.txt"));
		static Trajet tr2; VERIFIER(tr2.lire("test_trajet.txt") && tr2.pret() && std::fabs(tr2.tourRef() - T) < 1e-2f && std::fabs(tr2.ligne() - LIGNE) < 1e-4f);
		tr2.position(0.25f, x, y, z, dx, dz); VERIFIER(std::fabs(x - R) < 0.5f);
		{   // 3.2 : grille à 6 m du tracé : on retrouve sa place sur le tour (dans le bon sens seulement)
			const float a = PI2 * 0.83f, gx = (R + 6.0f) * std::sin(a), gz = (R + 6.0f) * std::cos(a);
			const float fg = tr2.plusProche(gx, gz, std::cos(a), -std::sin(a), 40.0f);
			VERIFIER(std::fabs(fg - 0.83f) < 0.01f);
			VERIFIER(tr2.plusProche(gx, gz, -std::cos(a), std::sin(a), 40.0f) < 0.0f);
			VERIFIER(tr2.plusProche(0.0f, 0.0f, 1.0f, 0.0f, 40.0f) < 0.0f);   // trop loin du tracé
		}
		{   // 3.2 : distances le long du tracé (cercle de rayon R)
			VERIFIER(std::fabs(tr2.distanceEntre(0.1f, 0.35f) - 0.25f * PI2 * R) < 1.0f);
			VERIFIER(std::fabs(tr2.distanceEntre(0.9f, 0.1f) - 0.2f * PI2 * R) < 1.0f);
			VERIFIER(std::fabs(tr2.avancer(0.2f, 0.1f * PI2 * R) - 0.3f) < 0.003f);
			VERIFIER(std::fabs(tr2.avancer(0.95f, 0.1f * PI2 * R) - 0.05f) < 0.003f);
		}
		{   // 3.2 : chemin du départ : grille à 10 m du cercle, ligne droite de 30 m qui le rejoint
			depart::Chemin ch; ch.debut(0.0f, 2.0f, -10.0f, 1.5707963f);   // vers +x
			for (int k = 1; k <= 300; ++k) ch.ajouter(k * 0.1f, 2.0f, -10.0f);
			VERIFIER(ch.nombre() == 31 && std::fabs(ch.longueur() - 30.0f) < 0.5f && !ch.joint());
			float px, py, pz, pdx, pdz; ch.position(15.0f, px, py, pz, pdx, pdz);
			VERIFIER(std::fabs(px - 15.0f) < 0.2f && std::fabs(pz + 10.0f) < 0.1f && pdx > 0.99f);
			ch.position(40.0f, px, py, pz, pdx, pdz); VERIFIER(std::fabs(px - 40.0f) < 0.3f);   // au-delà : tout droit
			ch.ajouter(100.0f, 2.0f, -10.0f); VERIFIER(ch.nombre() == 31);   // téléporté : ignoré
			ch.joindre(0.55f); VERIFIER(ch.joint());
			VERIFIER(ch.ecrire("test_depart.txt"));
			depart::Chemin c2; VERIFIER(c2.lire("test_depart.txt") && c2.joint() && c2.nombre() == 31 && std::fabs(c2.fJ() - 0.55f) < 1e-4f && std::fabs(c2.longueur() - ch.longueur()) < 0.1f);
			float av, co; c2.ecartGrille(1.0f, -12.0f, av, co); VERIFIER(std::fabs(av - 1.0f) < 0.1f && std::fabs(co - 2.0f) < 0.1f);   // 2 m à droite
			std::remove("test_depart.txt");
			depart::Chemin c3; VERIFIER(!c3.lire("test_depart_absent.txt"));
		}
		{   // 3.2 : championnat en ligne entre vrais pilotes
			ligne::Championnat ch; ch.nouveau(2);
			const ligne::Resultat m1[] = {{"Anthony", 1}, {"Ami", 2}, {"Autre", 0}};
			VERIFIER(ch.compter(m1, 3) && ch.courues == 1 && ch.nb == 3);
			const ligne::Resultat m2[] = {{"Ami", 1}, {"Anthony", 2}};
			VERIFIER(ch.compter(m2, 2) && ch.fini());
			VERIFIER(!ch.compter(m2, 2));   // fini : plus rien compté
			int o[ligne::MAX_PILOTES]; VERIFIER(ch.classement(o) == 3);
			VERIFIER(ch.p[o[0]].points == 47 && ch.p[o[1]].points == 47 && std::strcmp(ch.p[o[2]].nom, "Autre") == 0 && ch.p[o[2]].abandons == 1);
			VERIFIER(ch.ecrire("test_ligne.txt"));
			ligne::Championnat c2; VERIFIER(c2.lire("test_ligne.txt") && c2.nb == 3 && c2.courues == 2 && c2.prevues == 2 && c2.actif);
			VERIFIER(c2.trouver("Ami") >= 0 && c2.p[c2.trouver("Ami")].victoires == 1 && c2.p[c2.trouver("Anthony")].meilleure == 1);
			std::remove("test_ligne.txt");
			// code de règles
			int v[ligne::NB_REGLES] = {1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 4, 1, 1}, w[ligne::NB_REGLES] = {};
			char code[32]; ligne::ecrireCode(v, code, sizeof(code));
			VERIFIER(std::strlen(code) == 4 + ligne::NB_REGLES + 1 && ligne::lireCode(code, w));
			bool pareil = true; for (int i = 0; i < ligne::NB_REGLES; ++i) pareil = pareil && v[i] == w[i];
			VERIFIER(pareil);
			char faux[32]; std::snprintf(faux, sizeof(faux), "%s", code); faux[6] = faux[6] == '1' ? '2' : '1';
			VERIFIER(!ligne::lireCode(faux, w) && !ligne::lireCode("RT1-XYZ", w) && !ligne::lireCode("bonjour", w));
			char esp[40]; std::snprintf(esp, sizeof(esp), "  %s\r\n", code); VERIFIER(ligne::lireCode(esp, w));
		}
		std::remove("test_trajet.txt");
		// La ligne change (autre tracé) : on recommence
		VERIFIER(!tr2.ligneFranchie(0.9f, T, true) && !tr2.pret());
		// Bibliothèque : 5 tours au plus, le meilleur n'est jamais remplacé, choix selon le niveau
		{
			static Bibliotheque bib; static Trajet tt;
			const float temps[7] = {42.0f, 40.0f, 45.0f, 41.0f, 44.0f, 43.0f, 46.0f};
			for (int k = 0; k < 7; ++k) {
				tt.vider(); VERIFIER(!tt.ligneFranchie(LIGNE, 0.0f, false));
				const float Tk = temps[k];
				for (int i = 0; i < 3000; ++i) { const float f = (i + 0.5f) / 3000.0f, b = std::fmod(f + LIGNE, 1.0f), a = PI2 * f; tt.enregistrer(b, R * std::sin(a), 2.0f, R * std::cos(a), f * Tk); }
				VERIFIER(tt.ligneFranchie(LIGNE, Tk, true, 60.0f));
				bib.ajouter(tt);
			}
			VERIFIER(bib.nombre() == 5);
			VERIFIER(std::fabs(bib.tour(bib.meilleur()).tourRef() - 40.0f) < 0.01f);   // le meilleur est gardé
			VERIFIER(std::fabs(bib.tour(bib.pourNiveau(0.0f)).tourRef() - 40.0f) < 0.01f);
			float tmax = 0.0f; for (int k = 0; k < 5; ++k) tmax = std::max(tmax, bib.tour(k).tourRef());
			VERIFIER(std::fabs(bib.tour(bib.pourNiveau(1.0f)).tourRef() - tmax) < 0.01f);
			// un tour trop lent (tempsMax) n'est pas gardé
			tt.vider(); tt.ligneFranchie(LIGNE, 0.0f, false);
			for (int i = 0; i < 3000; ++i) { const float f = (i + 0.5f) / 3000.0f, b = std::fmod(f + LIGNE, 1.0f), a = PI2 * f; tt.enregistrer(b, R * std::sin(a), 2.0f, R * std::cos(a), f * 70.0f); }
			VERIFIER(!tt.ligneFranchie(LIGNE, 70.0f, true, 52.0f));
		}
		// Vraie caméra : vue OpenGL (regard vers -Z), joueur 3,5 m devant et 1,4 m sous la caméra
		{
			float V[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, -10,-3,-20,1}, P[16];
			frustum(P, -0.1 * 16 / 9.0 * 0.7, 0.1 * 16 / 9.0 * 0.7, -0.07, 0.07, 0.1, 1000.0);
			VERIFIER(estCamera(V, P, 10.0f, 1.6f, 16.5f) == 0);
			VERIFIER(estCamera(V, P, 10.0f, 1.6f, -16.5f) == 1);   // Z inversé dans le jeu
			VERIFIER(estCamera(V, P, 40.0f, 1.6f, 16.5f) < 0);     // loin de la caméra : pas elle
			float ciel[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
			VERIFIER(estCamera(ciel, P, 0.0f, -1.4f, -3.5f) < 0);  // pas de translation
			float sx, sy, pr;
			VERIFIER(projeterGl(V, P, 0, 10.0f, 3.0f, 10.0f, sx, sy, pr) && std::fabs(sx - 0.5f) < 1e-3f && std::fabs(sy - 0.5f) < 1e-3f && std::fabs(pr - 10.0f) < 1e-3f);
			VERIFIER(projeterGl(V, P, 0, 12.0f, 3.0f, 10.0f, sx, sy, pr) && sx > 0.5f);
			VERIFIER(projeterGl(V, P, 0, 10.0f, 1.0f, 10.0f, sx, sy, pr) && sy > 0.5f);   // plus bas = plus bas à l'écran
			VERIFIER(!projeterGl(V, P, 0, 10.0f, 3.0f, 30.0f, sx, sy, pr));               // derrière
			// Le jeu regarde vers +Z (projection retournée : P * échelle(1,1,-1)) : la moto est à z = +3,5
			float Pz[16]; for (int k = 0; k < 16; ++k) Pz[k] = P[k];
			for (int k = 8; k < 12; ++k) Pz[k] = -P[k];
			VERIFIER(estCamera(V, Pz, 10.0f, 1.6f, 23.5f) == 0);
			VERIFIER(estCamera(V, Pz, 10.0f, 1.6f, 16.5f) < 0);   // derrière la caméra
			VERIFIER(projeterGl(V, Pz, 0, 10.0f, 3.0f, 30.0f, sx, sy, pr) && std::fabs(sx - 0.5f) < 1e-3f && std::fabs(pr - 10.0f) < 1e-3f);
		}
		printf("Fantômes : OK\n");
	}
	// 21k. 3.1 : contrats d'équipe (réputation, remise, objectif) et palmarès
	{
		using namespace equipes;
		Carriere c;
		VERIFIER(c.etoiles == 0 && c.accessible(0) && !c.accessible(1) && !c.signer(4) && c.prix(100) == 100);
		VERIFIER(c.signer(0) && c.c.actif() && c.c.salaire() == EQUIPES[0].salaire && c.prix(100) == 90 && c.prix(1) >= 1);
		// Objectif top 10 atteint (5e en Pro) : prime, réputation 1 + 1 = 2, contrat fini
		bool ok = false;
		VERIFIER(c.finChampionnat(5, 1, &ok) == EQUIPES[0].prime && ok && c.etoiles == 2 && !c.c.actif());
		VERIFIER(c.accessible(2) && !c.accessible(3) && c.signer(2));
		// Objectif top 3 raté (8e) : pas de prime, une étoile de moins
		VERIFIER(c.finChampionnat(8, 2, &ok) == 0 && !ok && c.etoiles == 1);
		// Champion Élite sans équipe : 5 étoiles
		VERIFIER(c.finChampionnat(1, 2) == 0 && c.etoiles == 5 && c.accessible(NB_EQUIPES - 1));
		VERIFIER(etoilesResultat(20, 2) == 0 && etoilesResultat(1, 0) == 3);
		using namespace palmares;
		Palmares p;
		for (int i = 0; i < 25; ++i) { palmares::Saison x; x.manches = 6; x.rang = i % 3 == 0 ? 1 : 4; x.victoires = 2; p.ajouter(x); }
		VERIFIER(p.n == MAX && p.total == 25 && p.s[0].numero == 25 && p.s[MAX - 1].numero == 6);
		VERIFIER(p.titres() == 7 && p.victoires() == 40 && p.meilleurRang() == 1);
		char b[96]; palmares::Saison y; y.numero = 3; y.niveau = 2; y.manches = 8; y.pilotes = 13; y.rang = 2; y.points = 150; y.victoires = 3; y.podiums = 5; y.holeshots = 2; y.equipe = 1;
		palmares::ecrire(y, b, sizeof(b)); palmares::Saison z;
		VERIFIER(palmares::lire(b, z) && z.numero == 3 && z.niveau == 2 && z.rang == 2 && z.points == 150 && z.holeshots == 2 && z.equipe == 1);
		VERIFIER(!palmares::lire("1|2|3", z) && !palmares::lire("", z));
		printf("Equipes et palmares : OK\n");
	}
	// 21i. 3.1 : calendrier du championnat (une piste par manche)
	{
		std::vector<std::string> l;
		calendrier::ajouter(l, "Widowmaker"); calendrier::ajouter(l, "alpha"); calendrier::ajouter(l, "WIDOWMAKER"); calendrier::ajouter(l, "");
		VERIFIER(l.size() == 2 && l[0] == "alpha" && l[1] == "Widowmaker");
		VERIFIER(calendrier::sansExtension("Piste.PKZ") == "Piste" && calendrier::sansExtension("dossier") == "dossier");
		calendrier::Calendrier c;
		VERIFIER(c.accepte(0, "nimporte"));              // libre
		c.pistes = true;
		VERIFIER(c.accepte(0, "nimporte"));              // manche vide : n'importe laquelle
		c.changer(0, l, 1); VERIFIER(!strcmp(c.pour(0), "alpha"));
		c.changer(0, l, 1); VERIFIER(!strcmp(c.pour(0), "Widowmaker") && c.accepte(0, "widowmaker") && !c.accepte(0, "alpha"));
		c.changer(0, l, 1); VERIFIER(!c.pour(0)[0]);   // retour à « n'importe laquelle »
		c.changer(0, l, -1); VERIFIER(!strcmp(c.pour(0), "Widowmaker"));
		calendrier::ajouter(l, "beta");
		c.hasard(l, 6, 42);
		int compte[3] = {};
		for (int m = 0; m < 6; ++m) for (int k = 0; k < 3; ++k) if (!strcmp(c.pour(m), l[k].c_str())) ++compte[k];
		VERIFIER(compte[0] == 2 && compte[1] == 2 && compte[2] == 2);   // chaque piste avant de répéter
		VERIFIER(!c.pour(-1)[0] && !c.pour(99)[0]);
		printf("Calendrier : OK\n");
	}
	// 21h. 3.1 : zone de réparation au bord de la piste
	{
		zone::Zone z;
		VERIFIER(!z.posee && z.devant(0.5f, 2000.0f) > 1e8f && !z.dedans(0.0f, 0.0f));
		z.poser(0.25f, 100.0f, -40.0f);
		VERIFIER(z.dedans(110.0f, -40.0f) && !z.dedans(120.0f, -40.0f) && !z.sortie(118.0f, -40.0f) && z.sortie(125.0f, -40.0f));
		VERIFIER(std::fabs(z.devant(0.20f, 2000.0f) - 100.0f) < 0.1f);    // 5 % de 2 km devant
		VERIFIER(std::fabs(z.devant(0.30f, 2000.0f) - 1900.0f) < 0.1f);   // déjà passée : au tour suivant
		char b[64]; z.ecrire(b, sizeof(b));
		zone::Zone r; VERIFIER(r.lire(b) && r.posee && std::fabs(r.pos - 0.25f) < 1e-4f && std::fabs(r.x - 100.0f) < 0.01f);
		VERIFIER(!r.lire("") && !r.posee && !r.lire("abc") && !r.lire("2|0|0"));
		z.poser(std::nanf(""), 0.0f, 0.0f); VERIFIER(std::fabs(z.pos - 0.25f) < 1e-4f);   // valeur invalide : ignorée
		z.retirer(); VERIFIER(!z.posee);
		printf("Zone de reparation : OK\n");
	}
	// 21g. 3.1 : championnat virtuel (mêmes rivaux, points, classement, prime de fin)
	{
		using namespace course;
		champ::Championnat c;
		c.demarrer(2, 6, NIVEAU_PRO, 1234);
		VERIFIER(c.enCours() && !c.fini() && c.rangJoueur() == 1);
		Course a, b;
		a.preparer(6, NIVEAU_PRO, 3, 90.0f, 1, c.graine); b.preparer(6, NIVEAU_PRO, 3, 90.0f, 99, c.graine);
		for (int i = 0; i < 6; ++i) VERIFIER(!strcmp(a.pilote(i).nom, b.pilote(i).nom) && !strcmp(a.pilote(i).nom, c.nom(i)));   // mêmes rivaux
		bool different = false;
		for (int i = 0; i < 6; ++i) different |= a.pilote(i).cumul[3] != b.pilote(i).cumul[3];
		VERIFIER(different);   // mais d'autres tours à chaque manche
		Ligne l[7];
		for (int i = 0; i < 6; ++i) l[i] = Ligne{i + 2, a.pilote(i).nom, 0.0f, false, i};
		l[6] = Ligne{1, nullptr, 0.0f, true};
		VERIFIER(c.compter(l, 7) == 25 && c.points[6] == 25 && c.points[0] == 22 && c.victoires == 1 && c.podiums == 1);
		for (int i = 0; i < 6; ++i) l[i].place = i + 1;
		l[6].place = 7;   // 7e : 14 points
		VERIFIER(c.compter(l, 7) == 14 && c.fini() && c.points[0] == 47 && c.points[6] == 39);
		VERIFIER(c.rangJoueur() == 3 && c.primeFin() == static_cast<int>(std::lround(champ::PRIME_FIN[2] * course::PRIME_NIVEAU[c.niveau])));   // 47, 42, puis toi (39)
		VERIFIER(c.compter(l, 7) == -1 && c.courue == 2);   // fini : plus rien ne compte
		champ::Rang r[champ::MAX]; VERIFIER(c.classement(r) == 7 && r[0].indice == 0 && r[1].indice == 1 && r[2].indice == 6);
		c.arreter(); VERIFIER(!c.actif() && c.primeFin() == 0);
		printf("Championnat virtuel : OK\n");
	}
	// 21g3. 3.2 : modèle 3D des fantômes (moto + pilote), et moto lue dans un fichier
	{
		static moto3d::Modele m;
		VERIFIER(m.nb() > 3000 && m.nb() < moto3d::MAX_TRIS && m.hauteur() > 1.6f && m.hauteur() < 2.0f);
		for (int i = 0; i < m.nb(); i += 97) { const moto3d::Tri& t = m.tri(i); for (int k = 0; k < 3; ++k) VERIFIER(t.ao[k] >= 0.25f && t.ao[k] <= 1.0f && std::fabs(moto3d::longueur(t.n[k]) - 1.0f) < 1e-3f); }
		VERIFIER(!m.charger("/nexiste/pas.txt", moto3d::V3{0, 0, 0}));
		FILE* f = fopen("test_moto.txt", "w");
		fprintf(f, "MXBRT-MOTO 1\nm 0 0.9 0.1 0.1\nm 1 0.2 0.2 0.2\n");
		for (int i = 0; i < 60; ++i) fprintf(f, "v %f 0 %f\nv %f 0.5 %f\nv %f 0 %f\n", i * 0.01f, 0.0f, i * 0.01f, 0.1f, i * 0.01f + 0.01f, 0.2f);
		for (int i = 0; i < 60; ++i) fprintf(f, "f %d %d %d %d\n", i % 2, 3 * i, 3 * i + 1, 3 * i + 2);
		fclose(f);
		VERIFIER(!m.charger("test_moto.txt", moto3d::V3{0, 0, 0}) && m.nb() > 3000);   // trop petit : on garde la moto du mod
		f = fopen("test_moto.txt", "w");
		fprintf(f, "MXBRT-MOTO 1\nm 0 0.9 0.1 0.1\nm 1 0.2 0.2 0.2\n");
		for (int i = 0; i < 300; ++i) fprintf(f, "v %f 0 %f\nv %f 0.5 %f\nv %f 0 %f\n", i * 0.003f, 0.0f, i * 0.003f, 0.1f, i * 0.003f + 0.01f, 0.2f);
		for (int i = 0; i < 300; ++i) fprintf(f, "f %d %d %d %d\n", i % 2, 3 * i, 3 * i + 1, 3 * i + 2);
		fclose(f);
		VERIFIER(m.charger("test_moto.txt", moto3d::V3{0, 0, 0}));
		int equipe = 0, pal = 0;
		for (int i = 0; i < 300; ++i) { if (m.tri(i).m == moto3d::EQUIPE && m.tri(i).pal == 255) ++equipe; if (m.tri(i).pal == 1) ++pal; }
		VERIFIER(equipe == 150 && pal == 150 && m.nb() > 300);   // rouge -> couleur de l'équipe, pilote ajouté
		remove("test_moto.txt");
		printf("Modèle 3D des fantômes : OK\n");
	}
	// 21g4. 3.2 : course hébergée : le jeu finit la manche au passage de la ligne, avant que le mod l'ait compté
	{
		using namespace course;
		Course c; c.preparer(20, NIVEAU_AMATEUR, 5, 95.0f, 11, 0, false, true);
		VERIFIER(c.etat() == Course::GRILLE);
		c.demarrerArrete(0.86f, 0.0f);
		auto rouler = [&](float s) { for (float t = 0; t < s; t += 0.5f) c.avancer(0.5f); };
		rouler(82.0f); c.ligne(0.0f);                                    // holeshot
		for (int k = 0; k < 3; ++k) { rouler(97.0f); c.ligne(97.0f); }   // 3 tours comptés
		rouler(97.0f);                                                     // 4e tour bouclé : le jeu finit, le mod n'a pas vu la ligne
		const int placeEnDirect = c.place();
		if (c.depuisLigne() > 10.0f) c.ligne(0.0f);
		if (c.etat() == Course::EN_COURSE) c.terminer();
		VERIFIER(c.etat() == Course::TERMINEE && c.place() == placeEnDirect && c.place() < 21);
		printf("Arrivée de la course hébergée : OK (place %d)\n", c.place());
	}
	// 21g5. 3.2 : grille à côté du tracé : départ recalé sur la vraie distance jusqu'à la ligne
	{
		using namespace course;
		Course c; c.preparer(20, NIVEAU_AMATEUR, 5, 70.0f, 5, 0, false, true);
		c.demarrerArrete(0.02f, 0.0f);                          // le jeu croit la grille juste avant la ligne
		for (float t = 0; t < 12.0f; t += 0.1f) c.avancer(0.1f);   // en tête, il met 12 s pour atteindre la ligne
		Course d = c;                                             // même course, sans recalage
		VERIFIER(c.recalerDepart(0.17f) && !c.recalerDepart(0.17f));
		c.ligne(0.0f); d.ligne(0.0f);
		VERIFIER(d.place() == 21 && c.place() <= 8);              // avant : dernier à la ligne, comme dans le jeu
		for (float t = 0; t < 72.0f; t += 0.1f) { c.avancer(0.1f); d.avancer(0.1f); }
		c.ligne(72.0f); d.ligne(72.0f);
		VERIFIER(c.place() < d.place());
		printf("Départ recalé sur la vraie distance : OK (place %d)\n", c.place());
	}
	// 21g2. 3.2 : abandons, blessures et forme des pilotes virtuels
	{
		using namespace course;
		// Sur beaucoup de courses : quelques abandons, une partie blessés, jamais devant le joueur une fois arrêtés
		int courses = 0, abandons = 0, blesses = 0;
		for (uint32_t g = 1; g <= 400; ++g) {
			Course c; c.preparer(20, NIVEAU_PRO, 5, 90.0f, g, 0, false, false);
			++courses; abandons += c.nbAbandons();
			for (int i = 0; i < c.nbPilotes(); ++i) {
				const Pilote& p = c.pilote(i);
				if (!p.abandonTour) continue;
				VERIFIER(p.abandonTour >= 1 && p.abandonTour <= 5 && p.blessure >= 0 && p.blessure <= 3);
				if (p.blessure) ++blesses;
				VERIFIER(p.tempsA(5.0f, 5) > TEMPS_ABANDON);   // il n'arrive jamais
				Ligne l[MAX_PILOTES + 1]; const int n = c.classement(l, MAX_PILOTES + 1);
				for (int k = 0; k < n; ++k) if (l[k].indice == i) { VERIFIER(l[k].abandon && l[k].blessure == p.blessure); }
				for (int k = 1; k < n; ++k) VERIFIER(l[k - 1].abandon <= l[k].abandon);   // les abandons en dernier
			}
		}
		const float parCourse = static_cast<float>(abandons) / courses;
		VERIFIER(parCourse > 0.15f && parCourse < 1.0f);           // environ un abandon toutes les 2 ou 3 courses à 20 pilotes
		VERIFIER(blesses > 0 && blesses < abandons);
		// Pas d'abandon -> classement inchangé (pas de drapeau)
		Course d; d.preparer(6, NIVEAU_PRO, 3, 90.0f, 7, 0);
		// Championnat : un abandon ne marque pas, une blessure fait manquer des manches (remplaçant sans points)
		champ::Championnat c;
		c.demarrer(4, 6, NIVEAU_PRO, 1234);
		Ligne l[7];
		for (int i = 0; i < 6; ++i) l[i] = Ligne{i + 2, c.nom(i), 0.0f, false, i};
		l[6] = Ligne{1, nullptr, 0.0f, true};
		l[5].abandon = true; l[5].blessure = 2;   // le pilote 5 abandonne, blessé 2 manches
		VERIFIER(c.compter(l, 7) == 25 && c.points[5] == 0 && c.abandons[5] == 1 && c.blessure[5] == 2 && c.absent(5));
		VERIFIER(c.forme[5] < 0.0f && c.forme[0] > 0.0f);   // podium : en forme
		// Manche 2 : le 5 est absent ; son remplaçant (même indice) gagne : pas de points
		Course r; r.preparer(6, NIVEAU_PRO, 3, 90.0f, 3, c.graine, false, false, c.blessure, c.forme);
		VERIFIER(r.remplacant(5) && strcmp(r.pilote(5).nom, c.nom(5)) != 0 && !r.remplacant(0));
		Ligne m[7];
		m[0] = Ligne{1, r.pilote(5).nom, 0.0f, false, 5, false, 0, true};
		for (int i = 0; i < 5; ++i) m[i + 1] = Ligne{i + 2, c.nom(i), 0.0f, false, i};
		m[6] = Ligne{7, nullptr, 0.0f, true};
		c.compter(m, 7);
		VERIFIER(c.points[5] == 0 && c.blessure[5] == 1 && c.abandons[5] == 1);
		c.compter(m, 7);
		VERIFIER(c.points[5] == 0 && c.blessure[5] == 0 && !c.absent(5) && std::fabs(c.forme[5] + 0.4f) < 1e-4f);   // de retour, en manque de rythme
		Course s2; s2.preparer(6, NIVEAU_PRO, 3, 90.0f, 3, c.graine, false, false, c.blessure, c.forme);
		VERIFIER(!s2.remplacant(5) && !strcmp(s2.pilote(5).nom, c.nom(5)));
		c.arreter(); VERIFIER(c.blessure[5] == 0 && c.forme[5] == 0.0f && c.abandons[5] == 0);
		printf("Abandons et blessures des pilotes virtuels : OK\n");
	}
	// 21f. 3.1 : contrats de sponsors
	{
		using namespace sponsors;
		int o[NB_OFFRES]; offres(1, o);
		VERIFIER(o[0] != o[1] && o[1] != o[2] && o[0] != o[2]);
		int o2[NB_OFFRES]; offres(1, o2); VERIFIER(o2[0] == o[0] && o2[2] == o[2]);
		Suivi s;
		VERIFIER(s.accepter(SANS_CASSE) && !s.accepter(SANS_CHUTE));       // un seul contrat
		VERIFIER(s.finSortie(5, false, 0, 0, false) == 0 && s.finSortie(5, false, 0, 0, false) == 0);
		VERIFIER(s.finSortie(5, true, 0, 0, false) == 0 && s.c.progres == 0.0f);   // casse : on recommence
		for (int i = 0; i < 4; ++i) VERIFIER(s.finSortie(5, false, 0, 0, false) == 0);
		VERIFIER(s.finSortie(5, false, 0, 0, false) == MODELES[SANS_CASSE].prime && !s.c.actif());
		VERIFIER(s.accepter(SANS_CREVAISON));
		VERIFIER(s.finSortie(20, false, 0, 0, false) == 0 && s.finSortie(20, false, 1, 0, false) == 0 && s.c.progres == 0.0f);
		VERIFIER(s.finSortie(31, false, 0, 0, false) == MODELES[SANS_CREVAISON].prime);
		VERIFIER(s.accepter(TOP5) && s.finCourse(6) == 0 && s.finCourse(5) == 0 && s.finCourse(1) == 0 && s.finCourse(3) == MODELES[TOP5].prime);
		VERIFIER(s.accepter(TERRAIN_DIFFICILE) && s.finSortie(50, false, 0, 0, false) == 0 && s.c.progres == 0.0f);
		VERIFIER(s.finSortie(16, false, 0, 0, true) == MODELES[TERRAIN_DIFFICILE].prime);
		VERIFIER(s.accepter(SANS_CHUTE)); s.abandonner(); VERIFIER(!s.c.actif());
		printf("Sponsors : OK\n");
	}
	// 22. Manette : le frein (LT) est réduit, l'accélérateur (RT) non
	{
		EtatCasse2 e{};
		e.base = EtatCasse{1.0f, 0.0f, AXE_GAZ_RT, 1};
		e.facteurFrein = 0.5f; e.axeFrein = AXE_FREIN_LT;
		short axes[6] = {0, 0, 0, 0, 200, 255};
		appliquerEffets2(axes, e);
		VERIFIER(axes[AXE_LT] == 100 && axes[AXE_RT] == 255);
		short axes2[6] = {0, -30000, 0, 0, 0, 0};
		e.axeFrein = AXE_FREIN_LY_BAS;
		appliquerEffets2(axes2, e);
		VERIFIER(axes2[AXE_LY] == -15000);
		e.base.actif = 0;
		short axes3[6] = {0, 0, 0, 0, 200, 255};
		appliquerEffets2(axes3, e);
		VERIFIER(axes3[AXE_LT] == 200);
	}

	// 23. Frein sur bouton (RB) : passe 7 images sur 10 à 70 %, tout à 100 %, rien relâché
	{
		float accu = 0.0f; int n = 0;
		for (int i = 0; i < 100; ++i) n += impulsionBouton(true, 0.7f, accu) ? 1 : 0;
		VERIFIER(n >= 69 && n <= 71);
		accu = 0.0f; n = 0;
		for (int i = 0; i < 100; ++i) n += impulsionBouton(true, 1.0f, accu) ? 1 : 0;
		VERIFIER(n == 100);
		VERIFIER(!impulsionBouton(false, 0.7f, accu) && accu == 0.0f);
		EtatCasse2 e{}; e.base = EtatCasse{1.0f, 0.0f, AXE_GAZ_RT, 1}; e.facteurFrein = 0.5f; e.axeFrein = AXE_FREIN_LT_RB;
		short axes[6] = {0, 0, 0, 0, 200, 255};
		appliquerEffets2(axes, e);
		VERIFIER(axes[AXE_LT] == 100 && axes[AXE_RT] == 255);
	}

	// 24. Haut régime : usure entre 80 et 99 % du rupteur ; solidité « Fragile » x6
	{
		ModeleDegats m;
		EntreeDegats e = roulage(13000 * 9 / 10);   // 90 % du rupteur (rupteur 13000)
		for (int i = 0; i < 6000; ++i) m.mettreAJour(e);   // 60 s
		const float normal = m.usureMoteur();
		VERIFIER(normal > 0.5f && normal < 2.0f);
		ModeleDegats f; f.reglages.multiplicateurMoteur = 6.0f;
		for (int i = 0; i < 6000; ++i) f.mettreAJour(e);
		VERIFIER(std::fabs(f.usureMoteur() - 6.0f * normal) < 0.05f);
		ModeleDegats b;   // en dessous de 80 % : rien
		EntreeDegats e2 = roulage(13000 * 3 / 4);
		for (int i = 0; i < 6000; ++i) b.mettreAJour(e2);
		VERIFIER(b.usureMoteur() == 0.0f);
	}
	// 25. Estimation : pilotage « attaque » (35 % du temps à 85-97 %, 3 % au rupteur)
	{
		const char* noms[4] = {"Fragile", "Normal", "Solide", "Tres solide"};
		const float mult[4] = {6.0f, 1.0f, 0.5f, 0.25f};
		for (int n = 0; n < 4; ++n) {
			ModeleDegats m(7); m.reglages.multiplicateurMoteur = mult[n];
			int pas = 0, a80 = -1;
			while (pas < 100 * 60 * 180 && !m.moteurCasse()) {
				const int phase = pas % 1000;   // cycle de 10 s
				int rpm = 9000;
				if (phase < 30) rpm = 12950;              // 3 % au rupteur
				else if (phase < 380) rpm = 11200 + (phase % 100) * 14;   // 35 % entre 86 et 97 %
				m.mettreAJour(roulage(rpm));
				if (a80 < 0 && m.usureMoteur() >= 80.0f) a80 = pas;
				++pas;
			}
			printf("Solidite %-11s : 80 %% apres %.0f min, casse apres %.0f min\n", noms[n], a80 / 6000.0f, pas / 6000.0f);
		}
	}

	// 26. Embrayage (1.3) : un départ normal ne l'abîme pas, le faire patiner longtemps oui
	{
		ModeleEmbrayage emb;
		for (int i = 0; i < 100; ++i) emb.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f);   // 1 s de patinage complet
		printf("Embrayage : chaleur %.3f apres un depart\n", emb.chaleur());
		VERIFIER(emb.chaleur() > 0.05f && emb.chaleur() < 0.2f && emb.usure() < 0.5f);
		for (int i = 0; i < 1000; ++i) emb.mettreAJour(0.0f, 1.0f, 0.9f, true, 0.01f);   // embrayé : il refroidit
		VERIFIER(emb.chaleur() < 0.1f);
		VERIFIER(emb.facteurGaz() == 1.0f);
		ModeleEmbrayage abus;
		int tChaud = -1;
		for (int i = 0; i < 3000; ++i) { abus.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f); if (tChaud < 0 && abus.chaud()) tChaud = i; }
		printf("Embrayage maltraite 30 s : chaud apres %.1f s, usure %.1f %%\n", tChaud / 100.0f, abus.usure());
		VERIFIER(tChaud > 300 && tChaud < 1500);
		VERIFIER(abus.usure() > 5.0f && abus.usure() < 60.0f);
		VERIFIER(abus.tempsPatinage() > 29.0f);
		// Levier entièrement tiré ou relâché, point mort, roue en l'air : pas de patinage
		ModeleEmbrayage rien;
		for (int i = 0; i < 2000; ++i) { rien.mettreAJour(1.0f, 1.0f, 0.9f, true, 0.01f); rien.mettreAJour(0.5f, 1.0f, 0.9f, false, 0.01f); }
		VERIFIER(rien.chaleur() == 0.0f && rien.tempsPatinage() == 0.0f);
		// Usé : il patine et prend une part des gaz ; désactivé : rien
		rien.user(35.0f); VERIFIER(rien.facteurGaz() == 1.0f);
		rien.user(50.0f); VERIFIER(std::fabs(rien.facteurGaz() - 0.88f) < 1e-5f);
		rien.user(65.0f); VERIFIER(std::fabs(rien.facteurGaz() - 0.79f) < 1e-5f);
		rien.user(80.0f); VERIFIER(std::fabs(rien.facteurGaz() - 0.7f) < 1e-5f);
		rien.user(85.0f); VERIFIER(std::fabs(rien.facteurGaz() - 0.6375f) < 1e-5f);
		rien.user(100.0f); VERIFIER(std::fabs(rien.facteurGaz() - 0.45f) < 1e-5f);
		ModeleEmbrayage off; off.reglages.multiplicateur = 0.0f; off.reglages.multiplicateurChauffe = 0.0f;
		for (int i = 0; i < 3000; ++i) off.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f);
		VERIFIER(off.chaleur() == 0.0f && off.usure() == 0.0f);
	}
	// 26b. Embrayage Fragile (1.4) : nettement plus fragile que Normal
	{
		// 20 départs « à la cravache » (1 s de patinage complet), 30 s d'écart
		auto departs = [](float mult, float chauffe) {
			ModeleEmbrayage e; e.reglages.multiplicateur = mult; e.reglages.multiplicateurChauffe = chauffe;
			for (int d = 0; d < 20; ++d) {
				for (int i = 0; i < 100; ++i) e.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f);
				for (int i = 0; i < 3000; ++i) e.mettreAJour(0.0f, 0.6f, 0.7f, true, 0.01f);
			}
			return e.usure();
		};
		const float fragile = departs(15.0f, 2.5f), normal = departs(1.0f, 1.0f);
		// Patiner 15 s d'affilée en Fragile
		ModeleEmbrayage abus; abus.reglages.multiplicateur = 15.0f; abus.reglages.multiplicateurChauffe = 2.5f;
		for (int i = 0; i < 1500; ++i) abus.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f);
		printf("Embrayage 20 departs : Fragile %.1f %%, Normal %.1f %% ; Fragile 15 s de patinage : %.1f %%\n", fragile, normal, abus.usure());
		VERIFIER(fragile > 40.0f && fragile < 90.0f);
		VERIFIER(normal > 2.0f && normal < 10.0f);
		VERIFIER(abus.usure() > 40.0f);
	}
	// 26c. Fragile (1.4.2) : freins et embrayage à ~50 % après environ 10 min de pilotage normal
	{
		// Tour de 2 min : 8 freinages de 1,5 s à 70 % ; 12 sorties de virage avec 0,6 s d'embrayage à mi-course
		auto minutes = [](bool freins, float seuil) {
			ModeleFreins f; f.reglages.multiplicateurUsure = 8.0f; f.reglages.multiplicateurChauffe = 2.0f;
			ModeleEmbrayage e; e.reglages.multiplicateur = 15.0f; e.reglages.multiplicateurChauffe = 2.5f;
			if (!freins) for (int i = 0; i < 120; ++i) e.mettreAJour(0.5f, 1.0f, 0.9f, true, 0.01f);   // départ
			for (int tour = 1; tour <= 30; ++tour) {
				for (int s = 0; s < 12000; ++s) {
					if (freins) { const int t = s % 1500; f.mettreAJour(t < 150 ? 0.7f : 0.0f, t < 150 ? 18.0f - t * 0.08f : 15.0f, 0.01f); }
					else e.mettreAJour(s % 1000 < 60 ? 0.35f : 0.0f, 0.8f, 0.85f, true, 0.01f);
				}
				if ((freins ? f.usure() : e.usure()) >= seuil) return tour * 2;
			}
			return 999;
		};
		const int f50 = minutes(true, 50.0f), e50 = minutes(false, 50.0f);
		printf("Fragile, pilotage normal : freins 50 %% en %d min, embrayage 50 %% en %d min\n", f50, e50);
		VERIFIER(f50 >= 6 && f50 <= 14);
		VERIFIER(e50 >= 6 && e50 <= 14);
	}
	// 26d. Pneus (1.5) : pilotage normal à 54 km/h, la roue arrière patine 25 % du temps (3 m/s d'écart)
	{
		auto minutes = [](float mult, int roue, float seuil) {
			ModelePneu p; p.reglages.multiplicateur = mult;
			for (int s = 1; s <= 200 * 60 * 100; ++s) {
				const bool patine = roue == 1 && (s % 400) < 100;
				p.mettreAJour(15.0f, patine ? 18.0f : 15.0f, true, 0.01f);
				if (p.usure() >= seuil) return s / 6000.0f;
			}
			return 999.0f;
		};
		const float frAr = minutes(6.0f, 1, 50.0f), frAv = minutes(6.0f, 0, 50.0f), noAr = minutes(1.0f, 1, 50.0f);
		printf("Pneus 50 %% : Fragile AR %.0f min, AV %.0f min ; Normal AR %.0f min\n", frAr, frAv, noAr);
		VERIFIER(frAr >= 7.0f && frAr <= 14.0f);
		VERIFIER(frAv > frAr);   // l'arrière (qui patine) s'use plus vite
		VERIFIER(noAr >= 45.0f && noAr <= 90.0f);
		// En l'air : pas d'usure ; adhérence et seuil de crevaison
		ModelePneu p; p.mettreAJour(30.0f, 50.0f, false, 1.0f); VERIFIER(p.usure() == 0.0f);
		VERIFIER(p.adherence() == 1.0f && p.seuilCrevaison() == 1.0f);
		p.user(80.0f); VERIFIER(std::fabs(p.adherence() - 0.92f) < 1e-4f);
		p.user(100.0f); VERIFIER(std::fabs(p.adherence() - 0.85f) < 1e-4f && std::fabs(p.seuilCrevaison() - 0.6f) < 1e-4f);
		// Un pneu usé crève sur des chocs qu'un pneu neuf encaisse
		auto crevaisons = [](float facteur) {
			int n = 0;
			ModeleDegats m; m.reglages.seuilAtterrissage = 7.0f; m.reglages.facteurSeuilPneu[1] = facteur;
			for (int k = 0; k < 200; ++k) {
				m.reparerPneu(1);
				for (int i = 0; i < 50; ++i) m.mettreAJour(roulage());
				EntreeDegats e = roulage(); e.roueAuSol[1] = 0;
				for (int i = 0; i < 60; ++i) m.mettreAJour(e);
				e = roulage(); e.vitesseSuspension[1] = 6.5f;
				for (int i = 0; i < 30; ++i) m.mettreAJour(e);
				if (m.pneuArriereCreve()) ++n;
			}
			return n;
		};
		const int neuf = crevaisons(1.0f), use = crevaisons(0.6f);
		printf("Choc de 6,5 m/s (seuil 7) sur 200 sauts : %d crevaisons pneu neuf, %d pneu use\n", neuf, use);
		VERIFIER(neuf == 0 && use > 10);
	}
	// 26e. Chaîne (1.5) : ~5 h en Normal, ~1 h en Fragile, saute à 80 %, casse à 100 %
	{
		// 3.1 : entretien = graisser et retendre toutes les heures de roulage (0 = jamais)
		auto heures = [](float mult, int entretienS) {
			ModeleChaine c; c.reglages.multiplicateur = mult;
			for (int s = 1; s <= 20 * 3600 * 10; ++s) {   // pas de 0,1 s
				c.mettreAJour(true, (s % 10) < 6 ? 1.0f : 0.2f, (s % 40) < 10 ? 2.0f : 0.0f, 0.1f);
				if (entretienS && s % (entretienS * 10) == 0) c.entretenir();
				if (c.cassee()) return s / 36000.0f;
			}
			return 99.0f;
		};
		const float fr = heures(5.0f, 720), no = heures(1.0f, 3600), neglige = heures(1.0f, 0), frNeglige = heures(5.0f, 0);
		printf("Chaine cassee apres : Fragile %.1f h (sans entretien %.1f h), Normal %.1f h (sans entretien %.1f h)\n", fr, frNeglige, no, neglige);
		VERIFIER(fr > 0.8f && fr < 1.6f);
		VERIFIER(no > 4.0f && no < 8.0f);
		VERIFIER(neglige > 2.5f && neglige < no - 0.5f && frNeglige < fr);   // 3.1 : chaîne sèche = usure plus rapide
		{	// 3.1 : graisse partie en ~1 h 30, jeu à 80 % après ~32 % d'usure : la chaîne saute
			ModeleChaine d;
			for (int s = 0; s < 3600 * 10; ++s) d.mettreAJour(true, 0.5f, 0.0f, 0.1f);
			printf("Chaine apres 1 h : graisse %.0f %%, jeu %.0f %%, usure %.0f %%\n", d.graissage(), d.jeu(), d.usure());
			VERIFIER(d.graissage() > 15.0f && d.graissage() < 60.0f);
			for (int s = 0; s < 1800 * 10; ++s) d.mettreAJour(true, 0.5f, 0.0f, 0.1f);
			VERIFIER(d.aEntretenir());                  // après 1 h 30 : à graisser / retendre
			d.entretenir();
			VERIFIER(d.graissage() == 100.0f && d.jeu() == 0.0f && !d.aEntretenir() && d.usure() > 10.0f);
			ModeleChaine j; j.user(30.0f); j.restaurerEntretien(100.0f, 85.0f);
			int sautsJeu = 0;
			for (int i = 0; i < 6000; ++i) { j.mettreAJour(true, 1.0f, 0.0f, 0.01f); if (j.facteurGaz() == 0.0f) ++sautsJeu; }
			VERIFIER(sautsJeu > 10);                     // détendue : saute même peu usée
			j.entretenir(); sautsJeu = 0;
			for (int i = 0; i < 6000; ++i) { j.mettreAJour(true, 1.0f, 0.0f, 0.01f); if (j.facteurGaz() == 0.0f && i > 100) ++sautsJeu; }
			VERIFIER(sautsJeu == 0);                     // retendue : plus de sauts
			ModeleChaine n; n.user(60.0f); n.restaurerEntretien(10.0f, 70.0f); n.reparer();
			VERIFIER(n.graissage() == 100.0f && n.jeu() == 0.0f);   // chaîne neuve : graissée et tendue
			n.restaurerEntretien(NAN, -5.0f);
			VERIFIER(n.graissage() == 100.0f && n.jeu() == 0.0f);
		}
		ModeleChaine c; c.user(85.0f);
		int sauts = 0;
		for (int i = 0; i < 6000; ++i) { c.mettreAJour(true, 1.0f, 0.0f, 0.01f); if (c.facteurGaz() == 0.0f) ++sauts; }
		VERIFIER(sauts > 10 && sauts < 1500 && !c.cassee());
		ModeleChaine neuve; for (int i = 0; i < 6000; ++i) { neuve.mettreAJour(true, 1.0f, 0.0f, 0.01f); VERIFIER(neuve.facteurGaz() == 1.0f); }
		c.casser(); VERIFIER(c.facteurGaz() == 0.0f); c.reparer(); VERIFIER(c.facteurGaz() == 1.0f && c.usure() == 0.0f);
		ModeleChaine off; off.reglages.multiplicateur = 0.0f; for (int i = 0; i < 1000; ++i) off.mettreAJour(true, 1.0f, 5.0f, 1.0f);
		VERIFIER(off.usure() == 0.0f);
	}
	// 27. Type de moteur deviné à partir de la catégorie et du nom
	{
		struct Cas { const char* cat; const char* nom; int attendu; };
		const Cas cas[] = {
			{"MX1 OEM", "2023 Suzuki RM-Z450", MOTEUR_4T}, {"MX2 OEM", "2024 Yamaha YZ250F", MOTEUR_4T},
			{"MX1 OEM", "2023 Honda CRF450R", MOTEUR_4T}, {"MX2 OEM", "2023 KTM 250 SX-F", MOTEUR_4T},
			{"MX1 OEM", "2022 Kawasaki KX450", MOTEUR_4T}, {"MX2 OEM", "2023 Kawasaki KX250", MOTEUR_4T},
			{"MX1 OEM", "2023 GasGas MC 450F", MOTEUR_4T}, {"MX2 OEM", "2023 Husqvarna FC 250", MOTEUR_4T},
			{"125 OEM", "2023 KTM 125 SX", MOTEUR_2T}, {"MX2-2T", "2023 Yamaha YZ250", MOTEUR_2T},
			{"MX1-2T", "2023 KTM 300 SX", MOTEUR_2T}, {"", "2004 Honda CR250R", MOTEUR_2T},
			{"", "2005 Kawasaki KX250", MOTEUR_2T}, {"", "2023 Husqvarna TC 125", MOTEUR_2T},
			{"MX1 4T", "Moto inconnue", MOTEUR_4T}, {"", "", MOTEUR_4T},
		};
		for (const Cas& c : cas) {
			const int t = devinerTypeMoteur(c.cat, c.nom);
			if (t != c.attendu) printf("  type faux pour %s / %s\n", c.cat, c.nom);
			VERIFIER(t == c.attendu);
		}
		VERIFIER(profilDe(MOTEUR_2T).surregime > profilDe(MOTEUR_4T).surregime);
		VERIFIER(profilDe(MOTEUR_4T).surchauffe > profilDe(MOTEUR_2T).surchauffe);
	}
	// 28. Profil et révision : multiplient bien l'usure ; compteurs du bilan
	{
		ModeleDegats a, b;
		b.reglages.multRupteur = 1.3f; b.reglages.multRevision = 1.5f;
		for (int i = 0; i < 1000; ++i) { a.mettreAJour(roulage(13000)); b.mettreAJour(roulage(13000)); }
		VERIFIER(std::fabs(b.usureMoteur() / a.usureMoteur() - 1.95f) < 0.02f);
		VERIFIER(std::fabs(a.tempsRupteur() - 10.0f) < 0.05f);
		ModeleDegats s;
		for (int i = 0; i < 350; ++i) s.mettreAJour(roulage(14000));   // 3,5 s en surrégime : 4 comptés
		VERIFIER(s.nbSurregimes() == 4);
		s.remettreCompteurs(); VERIFIER(s.nbSurregimes() == 0 && s.tempsRupteur() == 0.0f);
		// Usure sauvegardée
		ModeleDegats r; r.restaurer(73.5f, false, true);
		VERIFIER(r.usureMoteur() == 73.5f && !r.pneuAvantCreve() && r.pneuArriereCreve());
		r.restaurer(250.0f, false, false); VERIFIER(r.moteurCasse());
	}
	// 29. Puissance : baisse continue (jamais de saut) de 50 à 100 % d'usure
	{
		ModeleDegats m;
		float precedent = 1.0f; bool continu = true;
		for (int u = 0; u <= 990; ++u) {
			m.restaurer(u / 10.0f, false, false);
			const float f = m.facteurGaz();
			if (f > precedent + 1e-6f || precedent - f > 0.01f) continu = false;
			precedent = f;
		}
		VERIFIER(continu);
		m.restaurer(50.0f, false, false); VERIFIER(m.facteurGaz() == 1.0f);
		m.restaurer(54.0f, false, false); VERIFIER(m.facteurGaz() > 0.93f && m.facteurGaz() < 0.94f);
		m.restaurer(80.0f, false, false); VERIFIER(m.facteurGaz() == 0.75f);
		m.reglages.gazMoteurFatigue = 0.90f;
		VERIFIER(m.facteurGaz() == 0.90f);
		m.reglages.gazMoteurFatigue = 0.75f;
		m.restaurer(99.0f, false, false); VERIFIER(m.facteurGaz() < 0.62f);
	}
	// 30. Traductions : tableau trié (recherche par dichotomie) et chaque texte retrouvé
	{
		const int n = static_cast<int>(sizeof(TRADUCTIONS) / sizeof(TRADUCTIONS[0]));
		bool trie = true, trouve = true;
		for (int i = 1; i < n; ++i) if (std::strcmp(TRADUCTIONS[i - 1].fr, TRADUCTIONS[i].fr) >= 0) trie = false;
		for (int i = 0; i < n; ++i)
			for (int l = LANGUE_ES; l < NB_LANGUES; ++l)
				if (traduire(l, TRADUCTIONS[i].fr, "?") != TRADUCTIONS[i].autres[l - LANGUE_ES]) trouve = false;
		VERIFIER(trie && trouve);
		VERIFIER(std::strcmp(traduire(LANGUE_FR, "Moteur", "Engine"), "Moteur") == 0);
		VERIFIER(std::strcmp(traduire(LANGUE_EN, "Moteur", "Engine"), "Engine") == 0);
		VERIFIER(std::strcmp(traduire(LANGUE_DE, "Moteur", "Engine"), "Motor") == 0);
		VERIFIER(std::strcmp(traduire(LANGUE_IT, "texte inconnu", "unknown"), "unknown") == 0);
		VERIFIER(langueDeWindows(0x0C) == LANGUE_FR && langueDeWindows(0x16) == LANGUE_PT && langueDeWindows(0x11) == LANGUE_EN);
	}

	// 31. (2.1) Radiateur, guidon, lunettes
	{
		ModeleChocs c;
		// Chute lente : rien ; aucune casse si les chutes sont désactivées
		VERIFIER(c.surChute(3.0f) == 0 && !c.radiateurPerce() && !c.guidonTordu() && c.nbTaches() == 0);
		c.reglages.multiplicateur = 0.0f;
		for (int i = 0; i < 50; ++i) c.surChute(30.0f);
		VERIFIER(!c.radiateurPerce() && !c.guidonTordu() && c.nbTaches() > 0);   // la boue reste possible
		// Chutes rapides : radiateur et guidon finissent par prendre (3.1 : chances 12 % / 35 %, x 1,33 à 72 km/h)
		ModeleChocs d; int radiateur = 0, guidon = 0;
		for (int i = 0; i < 200; ++i) { const int r = d.surChute(20.0f); if (r & 1) ++radiateur; if (r & 2) ++guidon; d.reparerRadiateurs(); d.reparerGuidon(); }
		VERIFIER(radiateur > 15 && radiateur < 60 && guidon > 60 && guidon < 150);
		// Guidon : borné, et toujours du même côté une fois tordu
		ModeleChocs g; g.tordre(0.03f);
		for (int i = 0; i < 100; ++i) g.surChute(30.0f);
		VERIFIER(g.guidon() > 0.0f && g.guidon() <= ModeleChocs::GUIDON_MAX + 1e-6f);
		// Radiateur vide, pleine charge, Normal : ~0,35 %/s ; rien si intact
		ModeleChocs r;
		VERIFIER(r.usureMoteur(1.0f, 1.0f, 1.0f, 1.0f) == 0.0f && r.vapeur(1.0f) == 0.0f);
		r.percer(0, 60.0f); r.percer(1, 60.0f);   // les deux côtés : les fuites s'ajoutent (bornées à 100)
		VERIFIER(r.fuite() == 100.0f && r.fuite(0) == 60.0f && r.radiateurPerce(1));
		VERIFIER(std::fabs(r.usureMoteur(1.0f, 1.0f, 1.0f, 1.0f) - 0.35f) < 1e-4f);
		VERIFIER(r.usureMoteur(0.0f, 1.0f, 1.0f, 1.0f) < r.usureMoteur(1.0f, 1.0f, 1.0f, 1.0f));
		VERIFIER(r.vapeur(1.0f) > 0.9f);
		r.reparerRadiateur(1); VERIFIER(r.fuite() == 60.0f && !r.radiateurPerce(1) && r.radiateurPerce(0));
		// Chutes : un côté à la fois le plus souvent, les deux sur certaines très grosses chutes
		ModeleChocs cotes; int gauche = 0, droite = 0, deux = 0;
		for (int i = 0; i < 400; ++i) {
			if (cotes.surChute(40.0f) & 1) {
				const bool g = cotes.radiateurPerce(0), dr = cotes.radiateurPerce(1);
				gauche += g && !dr; droite += dr && !g; deux += g && dr;
			}
			cotes.reparerRadiateurs();
		}
		printf("Radiateurs sur 400 chutes a 144 km/h : gauche %d, droit %d, les deux %d\n", gauche, droite, deux);
		VERIFIER(gauche > 15 && droite > 15 && deux > 8 && deux < gauche + droite);
		// Fuite à 50 % sur le modèle moteur : usure externe appliquée et casse détectée
		ModeleDegats m; m.restaurer(99.9f, false, false);
		EntreeDegats e = roulage(); e.usureExterne = 0.5f;
		VERIFIER((m.mettreAJour(e) & EVT_MOTEUR_CASSE) && m.moteurCasse());
		// Lunettes : tear-off enlève la boue, pas les fissures ; le stand enlève tout
		ModeleChocs l; int fissures = 0;
		for (int i = 0; i < 20 && fissures == 0; ++i) { l.surChute(40.0f); fissures = l.nbFissures(); }
		VERIFIER(l.nbTaches() > 0 && fissures > 0 && l.nbTaches() <= ModeleChocs::MAX_TACHES);
		VERIFIER(l.couverture() > 0.0f && l.couverture() <= 1.0f);
		l.tearOff(); VERIFIER(l.nbTaches() == 0 && l.nbFissures() == fissures);
		l.nouvellesLunettes(); VERIFIER(l.nbFissures() == 0);
		// Lunettes désactivées : jamais de boue ; roulage seulement au réglage 2
		ModeleChocs o; o.reglages.lunettes = 0; o.surChute(40.0f); VERIFIER(o.nbTaches() == 0);
		ModeleChocs q; q.reglages.lunettes = 1;
		for (int i = 0; i < 60000; ++i) q.rouler(20.0f, true, 0.01f);
		VERIFIER(q.nbTaches() == 0);
		q.reglages.lunettes = 2;
		for (int i = 0; i < 60000; ++i) q.rouler(20.0f, true, 0.01f);   // 10 min
		VERIFIER(q.nbTaches() >= 3 && q.nbTaches() <= 12);
		// Restauration bornée
		ModeleChocs s; s.restaurer(250.0f, 30.0f, -1.0f);
		VERIFIER(s.fuite(0) == 100.0f && s.fuite(1) == 30.0f && s.fuite() == 100.0f && s.guidon() == -ModeleChocs::GUIDON_MAX);
	}
	// 32. (2.1) Pont : lecture cohérente, refus d'un bloc invalide
	{
		MXED_Bridge src{}, dst{};
		src.magic = MXED_BRIDGE_MAGIC; src.version = MXED_BRIDGE_VERSION; src.size = sizeof(src);
		src.engineWear = 42.0f; src.crashCount = 3;
		VERIFIER(mxed_bridge_read(&src, &dst) && dst.engineWear == 42.0f && dst.crashCount == 3);
		src.sequence = 1;   // écriture en cours
		VERIFIER(!mxed_bridge_read(&src, &dst));
		src.sequence = 2; src.magic = 0;
		VERIFIER(!mxed_bridge_read(&src, &dst));
		VERIFIER(sizeof(MXED_Bridge) % 4 == 0 && sizeof(MXED_Bridge) < 512);
	}

	// --- Bêta 3.1 : filtre à air
	{
		ModeleFiltre f;
		VERIFIER(f.facteurGaz() == 1.0f && f.usureMoteur(1.0f, 1.0f, 1.0f) == 0.0f);
		for (int i = 0; i < 3600 * 10; ++i) f.mettreAJour(15.0f, 0.5f, 0.0f, true, 0.1f);   // 1 h de roulage moyen
		VERIFIER(f.encrassement() > 15.0f && f.encrassement() < 40.0f);
		ModeleFiltre g;
		for (int i = 0; i < 3600 * 10; ++i) g.mettreAJour(15.0f, 1.0f, 6.0f, true, 0.1f);   // 1 h pleins gaz, ça patine
		VERIFIER(g.encrassement() > f.encrassement() * 2.0f);
		g.restaurer(40.0f); VERIFIER(g.facteurGaz() == 1.0f);
		g.restaurer(100.0f); VERIFIER(std::fabs(g.facteurGaz() - 0.9f) < 1e-4f && g.usureMoteur(1.0f, 1.0f, 1.0f) > 0.0f);
		g.restaurer(70.0f); VERIFIER(g.usureMoteur(1.0f, 1.0f, 1.0f) == 0.0f);
		g.nettoyer(); VERIFIER(g.encrassement() == 0.0f);
		ModeleFiltre arrete; arrete.mettreAJour(0.5f, 1.0f, 5.0f, true, 100.0f); VERIFIER(arrete.encrassement() == 0.0f);
		ModeleFiltre off; off.reglages.multiplicateur = 0.0f; off.mettreAJour(20.0f, 1.0f, 5.0f, true, 1000.0f); VERIFIER(off.encrassement() == 0.0f);
		off.restaurer(std::nanf("")); VERIFIER(off.encrassement() == 0.0f);
		off.restaurer(500.0f); VERIFIER(off.encrassement() == 100.0f);
	}
	// --- Bêta 3.1 : joints de fourche
	{
		ModeleJoints j;
		j.reception(5.0f); VERIFIER(j.usure() == 0.0f);          // réception normale
		j.reception(11.0f); VERIFIER(std::fabs(j.usure() - 4.0f) < 1e-4f);
		VERIFIER(!j.fuient() && j.facteurSeuilAvant() == 1.0f);
		j.restaurer(60.0f); VERIFIER(j.fuient() && j.facteurSeuilAvant() == 1.0f);
		j.restaurer(100.0f); VERIFIER(std::fabs(j.facteurSeuilAvant() - 0.7f) < 1e-4f);
		ModeleJoints h;
		for (int i = 0; i < 8 * 3600; ++i) h.mettreAJour(true, 1.0f);
		VERIFIER(h.usure() > 99.0f);
		ModeleJoints arret; arret.mettreAJour(false, 1000.0f); VERIFIER(arret.usure() == 0.0f);
		j.reparer(); VERIFIER(j.usure() == 0.0f);
		j.reception(std::nanf("")); VERIFIER(j.usure() == 0.0f);
	}
	// --- Bêta 3.1 : primes selon la place
	{
		VERIFIER(gainPlace(1, 10) == 300 && gainPlace(2, 10) == 200 && gainPlace(3, 10) == 150);
		VERIFIER(gainPlace(10, 10) == 50 && gainPlace(11, 20) == 0);
		VERIFIER(gainPlace(1, 1) == 0);            // seul en piste : pas de prime
		VERIFIER(gainPlace(0, 10) == 0 && gainPlace(5, 4) == 0);
	}
	// Bêta 3.1 : le pont garde sa taille (320 octets) et ses champs d'origine
	{
		VERIFIER(sizeof(MXED_Bridge) == 320);
		VERIFIER(offsetof(MXED_Bridge, bikeName) == 156 && offsetof(MXED_Bridge, airFilterClog) == 256);
	}

	// --- Bêta 3.2 : gravité des chutes
	{
		VERIFIER(graviteChute(3.0f) == CHUTE_AUCUNE && graviteChute(8.0f) == CHUTE_LEGERE);
		VERIFIER(graviteChute(15.0f) == CHUTE_GROSSE && graviteChute(25.0f) == CHUTE_TRES_GROSSE);
		VERIFIER(graviteChute(std::nanf("")) == CHUTE_AUCUNE);
	}
	// --- Bêta 3.2 : roues
	{
		ModeleRoues r;
		r.reception(0, 7.0f); VERIFIER(r.voile(0) == 0.0f);                    // sous le seuil
		// 3.1 : la fourche bouge plus vite que l'amortisseur : seuil avant plus haut, jante avant plus solide
		r.reception(0, 10.0f); VERIFIER(r.voile(0) == 0.0f);                   // avant : 10 m/s ne voile plus
		r.reception(0, 12.0f); VERIFIER(r.voile(0) > 0.0f && !r.voilee(0));    // une grosse réception : à peine
		{ ModeleRoues a; for (int i = 0; i < 3; ++i) a.reception(0, 15.0f); VERIFIER(a.voilee(0)); }   // plusieurs très grosses : voilée
		r.reception(1, 12.0f); VERIFIER(r.voile(1) > 0.0f && r.rayons(1) > 5.0f && !r.voilee(1));   // 3.1 : arrière, une grosse : à peine
		r.reception(1, 15.0f); VERIFIER(r.voilee(1));                                               // une très grosse : voilée
		r.reception(0, 16.0f); r.reception(0, 16.0f); VERIFIER(r.voilee(0) && r.facteurFrein() < 1.0f);
		VERIFIER(r.vibration(0, 20.0f) > 0.05f && r.vibration(0, 0.0f) == 0.0f);
		ModeleRoues renf; renf.renfort[0] = 0.6f; renf.reception(0, 12.0f); renf.reception(0, 16.0f); renf.reception(0, 16.0f);
		VERIFIER(renf.voile(0) < r.voile(0));                                 // renforcée : moins voilée
		r.chute(1, 1.0f); VERIFIER(r.voile(1) >= 33.0f && r.facteurGaz() < 0.97f);
		{ ModeleRoues p; p.chute(0, 0.1f); VERIFIER(!p.voilee(0)); }   // 3.8 : petite chute : jante pas voilée
		ModeleRoues u;
		for (int i = 0; i < 12 * 3600; ++i) u.rouler(15.0f, 1.0f);           // ~12 h
		VERIFIER(u.jeu(0) && u.jeu(1) && u.roulement(0) > 95.0f);
		ModeleRoues off; off.reglages.multiplicateur = 0.0f; off.reception(0, 20.0f); off.rouler(20.0f, 1000.0f);
		VERIFIER(off.voile(0) == 0.0f && off.roulement(0) == 0.0f);
		r.reparerJante(0); VERIFIER(r.voile(0) == 0.0f && r.rayons(0) == 0.0f);
		r.restaurer(1, std::nanf(""), 500.0f, -3.0f); VERIFIER(r.voile(1) == 0.0f && r.rayons(1) == 100.0f && r.roulement(1) == 0.0f);
		// battement de direction : borné et nul à l'arrêt
		ModeleRoues b; b.chute(0, 1.0f); float maxi = 0.0f;
		for (int i = 0; i < 200; ++i) { b.rouler(15.0f, 0.01f); maxi = std::max(maxi, std::fabs(b.battementDirection(15.0f))); }
		VERIFIER(maxi > 0.003f && maxi <= 0.016f && b.battementDirection(0.0f) == 0.0f);
	}
	// --- Bêta 3.2 : refroidissement
	{
		ModeleRefroidissement c;
		for (int i = 0; i < 600; ++i) c.mettreAJour(0.0f, true, 1.0f, 0.1f);
		VERIFIER(c.niveau() == 100.0f && !c.estimee() && c.temperature(90.0f) == 90.0f);
		for (int i = 0; i < 1200; ++i) c.mettreAJour(100.0f, true, 1.0f, 0.1f);  // 3.1 : 120 s pleine charge, fuite 100 %
		VERIFIER(c.niveau() < 50.0f && c.bas());
		for (int i = 0; i < 1200; ++i) c.mettreAJour(100.0f, true, 1.0f, 0.1f);
		VERIFIER(c.niveau() == 0.0f && c.temperature(90.0f) > 120.0f && c.estimee());
		// 3.3.1 : réservoir vide = -30 % même sans alarme, et jusqu'à -20 % de plus au-dessus de l'alarme
		VERIFIER(std::fabs(c.facteurGaz(100.0f, 115.0f) - 0.70f) < 1e-4f);
		VERIFIER(c.facteurGaz(c.temperature(90.0f), 115.0f) < 0.70f && c.facteurGaz(c.temperature(90.0f), 115.0f) >= 0.56f);
		VERIFIER(c.facteurGaz(100.0f, 0.0f) <= 0.70f);                                   // alarme inconnue : 110 °C
		VERIFIER(c.usureMoteur(true, 0.5f, 1.0f, 1.0f) > 0.1f && c.usureMoteur(false, 1.0f, 1.0f, 1.0f) == 0.0f);
		{ ModeleRefroidissement plein; VERIFIER(plein.facteurGaz(100.0f, 115.0f) == 1.0f && plein.usureMoteur(true, 1.0f, 1.0f, 1.0f) == 0.0f); }
		{ ModeleRefroidissement ralenti; ralenti.restaurer(0.0f); for (int i = 0; i < 1200; ++i) ralenti.mettreAJour(0.0f, true, 0.0f, 0.1f);
		  VERIFIER(ralenti.supplement() > 35.0f); }                                         // vide, au ralenti : chauffe quand même
		const float avant = c.niveau();
		c.mettreAJour(100.0f, false, 0.0f, 10.0f); VERIFIER(c.niveau() == avant);      // moteur coupé : ne se vide plus
		for (int i = 0; i < 600; ++i) c.mettreAJour(100.0f, false, 0.0f, 0.1f);
		VERIFIER(c.supplement() < 2.0f);                                                 // refroidit à l'arrêt
		c.appoint(); VERIFIER(c.niveau() == 100.0f);
		c.restaurer(std::nanf("")); VERIFIER(c.niveau() == 100.0f);
	}
	// --- Bêta 3.2 : échappement, estimations, saison
	{
		ModeleEchappement e;
		VERIFIER(e.facteurGaz() == 1.0f && !e.petarade(1.0f, 0.0f, 0.9f, 0.0f));
		e.chute(1.0f); VERIFIER(e.cabosse() >= 69.0f && e.abime() && e.facteurGaz() < 0.90f && e.rale(0.9f, 0.6f) && !e.rale(0.3f, 0.6f));
		VERIFIER(e.petarade(1.0f, 0.0f, 0.9f, 0.1f) && !e.petarade(0.3f, 0.0f, 0.9f, 0.1f) && !e.petarade(1.0f, 0.0f, 0.3f, 0.1f));
		ModeleEchappement r; r.renfort = 0.6f; r.chute(1.0f); VERIFIER(r.cabosse() < e.cabosse());
		e.reparer(); VERIFIER(e.cabosse() == 0.0f);
		VERIFIER(std::fabs(tempFreinsEstimee(0.5f) - 280.0f) < 0.1f && tempEmbrayageEstimee(0.0f) == 50.0f);
		EstimationPneus p;
		for (int i = 0; i < 3000; ++i) p.mettreAJour(0, 25.0f, 0.0f, 0.1f);
		VERIFIER(p.pression(0, false) > 0.97f && p.pression(1, false) == 0.90f && p.pression(0, true) == 0.0f);
		EstimationAmortisseur a; for (int i = 0; i < 3000; ++i) a.mettreAJour(2.0f, 0.1f);
		VERIFIER(a.chaud() && a.temperature() > 100.0f);
		Saison s; s.budget = 1000; s.depenses = 1200; VERIFIER(s.depasse() && s.reste() == -200);
		s.nouvelle(); VERIFIER(s.numero == 2 && s.depenses == 0 && s.budget == 1000);
		VERIFIER(offsetof(MXED_Bridge, rimBend) == 272 && sizeof(MXED_Bridge) == 320);
	}

	// --- Bêta 3.4 : carburant
	{
		SuiviCarburant c;
		VERIFIER(c.lire(7.5f, 7.5f, false, 0.01f) == 0.0f);                 // première lecture : pas un plein
		float niveau = 7.5f;
		for (int i = 0; i < 50000; ++i) { niveau -= 6.0f / 3600.0f * 0.1f; c.lire(niveau, 7.5f, true, 0.1f); if (niveau < 0.5f) break; }
		VERIFIER(std::fabs(c.consommation() - 6.0f) < 0.1f && c.autonomie() > 0.0f);
		VERIFIER(c.alerte() == 3 || c.alerte() == 2);
		VERIFIER(std::fabs(c.lire(7.0f, 7.5f, false, 0.01f) - (7.0f - niveau)) < 1e-3f);   // plein détecté
		VERIFIER(c.alerte() == 0);
		VERIFIER(c.lire(6.99f, 7.5f, true, 0.01f) == 0.0f && c.lire(std::nanf(""), 7.5f, true, 0.01f) == 0.0f);
		{   // 3.8 : une lecture fausse isolée (0 L puis le niveau réel) ne compte pas comme un plein
			SuiviCarburant g; g.lire(5.0f, 7.5f, false, 0.01f);
			VERIFIER(g.lire(0.0f, 7.5f, false, 0.01f) == 0.0f && g.dernier() == 5.0f);
			VERIFIER(g.lire(5.0f, 7.5f, false, 0.01f) == 0.0f);
			for (int i = 0; i < 3; ++i) VERIFIER(g.lire(0.0f, 7.5f, false, 0.01f) == 0.0f);   // retour au stand : quelques images à 0
			VERIFIER(g.lire(5.0f, 7.5f, true, 0.01f) == 0.0f);
			// réservoir vraiment réduit au garage (3 L), puis plein à 7 L : 4 L payés, pas 2 + 4
			for (int i = 0; i < SuiviCarburant::CONFIRMATION_BAISSE; ++i) VERIFIER(g.lire(3.0f, 7.5f, false, 0.01f) == 0.0f);
			VERIFIER(g.dernier() == 3.0f && std::fabs(g.lire(7.0f, 7.5f, false, 0.01f) - 4.0f) < 1e-3f);
			// redémarrage : niveau restauré après le plein -> le même plein n'est pas refacturé
			SuiviCarburant r; r.restaurer(g.dernier(), 0.0f); VERIFIER(r.lire(7.0f, 7.5f, false, 0.01f) == 0.0f);
		}
		SuiviCarburant sec; for (int i = 0; i < 2000; ++i) sec.lire(5.0f, 7.5f, true, 0.1f);   // le jeu ne consomme pas
		VERIFIER(!sec.jeuConsomme() && sec.alerte() == 0);
		float stock = 2.0f; int credits = 100;
		PaiementPlein p = payerPlein(5.0f, stock, credits, 8);
		VERIFIER(p.duStock == 2.0f && stock == 0.0f && p.cout == 24 && credits == 76 && p.dette == 0);
		credits = 5; p = payerPlein(3.0f, stock, credits, 8);
		VERIFIER(p.cout == 5 && credits == 0 && p.dette == 19);
		credits = 50; p = payerPlein(-1.0f, stock, credits, 8); VERIFIER(p.cout == 0 && credits == 50);
		HuileMoteur4T h; VERIFIER(!h.aFaire() && h.usureMoteur(1.0f, 1.0f, 1.0f) == 0.0f);
		for (int i = 0; i < 3600; ++i) h.rouler(5.0f / 3600.0f, 1.0f);             // 5 h pleine charge = 6,5 h équivalent
		VERIFIER(h.aFaire() && h.usureMoteur(1.0f, 1.0f, 1.0f) > 0.0f);
		h.vidanger(); VERIFIER(h.usure() == 0.0f);
		VERIFIER(offsetof(MXED_Bridge, fuelRangeMinutes) == 292 && sizeof(MXED_Bridge) == 320);
	}

	if (g_echecs == 0) printf("TOUS LES TESTS PASSENT\n");
	return g_echecs == 0 ? 0 : 1;
}
