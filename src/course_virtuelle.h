// MXB Engine & Tyre Damage - 3.1 : course contre des pilotes virtuels (hors ligne) - cross6200 - GPL-3.0
// Le jeu ne permet pas d'ajouter des motos : les pilotes virtuels n'existent qu'au chrono.
// Leurs temps au tour partent de TON meilleur tour sur la piste (tour de référence), avec un
// rythme propre à chacun selon le niveau, un peu de hasard, des fautes et parfois une chute.
// Départ lancé : la course part la première fois que tu passes la ligne ; elle se termine
// quand tu as bouclé le nombre de tours choisi.
// 3.1 : qualifications (un tour chrono fixe la grille ; chaque place coûte DECALAGE_PLACE s au
// départ) et départ arrêté (le joueur s'arrête, panneaux 15 et 5 dans le mod, puis la grille
// tombe : le premier passage de la ligne ne compte pas comme un tour, c'est la fin du départ).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace course
{
	constexpr int MAX_PILOTES = 20, MAX_TOURS = 15, NB_NIVEAUX = 3;
	constexpr int NIVEAU_AMATEUR = 0, NIVEAU_PRO = 1, NIVEAU_ELITE = 2;

	// Rythme du plus rapide et du plus lent, en multiple du tour de référence
	constexpr float RYTHME_MIN[NB_NIVEAUX] = {1.02f, 0.99f, 0.96f};
	constexpr float RYTHME_MAX[NB_NIVEAUX] = {1.15f, 1.09f, 1.04f};
	constexpr float PRIME_NIVEAU[NB_NIVEAUX] = {1.0f, 2.0f, 3.5f};   // 3.2 : Amateur 1000, Pro 2000, Élite 3500 pour une victoire
	constexpr float DECALAGE_PLACE = 0.25f;   // 3.1 : retard au départ par place sur la grille (s)
	constexpr float LANCEMENT = 1.0f;         // 3.1 : temps perdu à démarrer arrêté (s)
	// 3.2 : abandons et blessures des pilotes virtuels
	constexpr float ABANDON_SUR_CHUTE = 0.25f;   // une chute sur 4 finit en abandon
	constexpr float BLESSURE_SUR_ABANDON = 0.4f; // un abandon sur 2,5 finit en blessure (1 à 3 manches)
	constexpr float FORME_EFFET = 0.006f;        // forme +1 = 0,6 % plus vite au tour
	constexpr float TEMPS_ABANDON = 1.0e6f;      // temps d'un pilote qui a abandonné (jamais devant)
	constexpr int PRIME_PLACE[MAX_PILOTES + 1] = {1000, 800, 660, 560, 500, 430, 370, 320, 270, 230, 200, 170, 150, 130, 115, 100, 85, 70, 55, 40, 25};   // 3.2 : x3,3

	inline const char* nomPilote(int i)
	{
		static const char* const NOMS[] = {
			"D. Morel", "L. Petit", "K. Roux", "T. Garnier", "M. Lefevre", "J. Bonnet", "A. Fontaine", "N. Girard",
			"S. Mercier", "P. Dupuis", "R. Lambert", "E. Faure", "H. Rousseau", "B. Blanc", "G. Guerin", "C. Muller",
			"F. Henry", "V. Perrin", "Y. Morin", "O. Chevalier", "W. Janssen", "M. Rossi", "J. Walker", "L. Garcia",
			"T. Becker", "A. Novak", "R. Silva", "S. Berg", "N. Costa", "E. Moreau"};
		constexpr int N = static_cast<int>(sizeof(NOMS) / sizeof(NOMS[0]));
		return NOMS[((i % N) + N) % N];
	}

	// Petit générateur déterministe (même graine = même course : testable)
	struct Hasard
	{
		uint32_t s;
		explicit Hasard(uint32_t g = 1) : s(g ? g : 1) {}
		float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 16777216.0f; }
		float normal() { float a = 0; for (int i = 0; i < 4; ++i) a += (*this)(); return (a - 2.0f) * 1.732f; }   // ~N(0,1)
	};

	struct Pilote
	{
		char nom[24] = "";
		float rythme = 0.0f;            // temps de base d'un tour (s)
		float tours[MAX_TOURS] = {};    // temps de chaque tour (s)
		float cumul[MAX_TOURS + 1] = {};// temps au passage de la ligne après k tours
		int incidents = 0;              // fautes et chutes (pour le classement final)
		float debut = 0.0f;             // 3.1 : temps du départ au premier passage de la ligne (grille, départ arrêté)
		float qualif = 0.0f;            // 3.1 : chrono de qualification (s)
		int grille = 0;                 // 3.1 : place sur la grille (1 = pole), 0 = pas de grille
		int abandonTour = 0;            // 3.2 : abandon pendant ce tour (1 = premier tour), 0 = va au bout
		float tAbandon = 0.0f;          // 3.2 : moment de l'abandon depuis son départ (s)
		int blessure = 0;               // 3.2 : manches manquées après cette course (0 = pas blessé)
		bool remplacant = false;        // 3.2 : remplace un pilote blessé du championnat
		// Temps (depuis le départ) pour atteindre la progression p (en tours)
		float tempsA(float p, int nbTours) const
		{
			if (p <= 0.0f) return debut;
			const float r = tempsTours(p, nbTours);
			if (abandonTour > 0 && r > tAbandon) return debut + TEMPS_ABANDON + p;   // 3.2 : arrêté sur la piste
			return debut + r;
		}
		float tempsTours(float p, int nbTours) const
		{
			const int k = std::min(static_cast<int>(p), nbTours - 1);
			const float f = std::min(p - static_cast<float>(k), p >= static_cast<float>(nbTours) ? 1.0f : 0.9999f);
			return cumul[k] + f * tours[k] + (p > static_cast<float>(nbTours) ? (p - nbTours) * rythme : 0.0f);
		}
	};

	struct Ligne { int place; const char* nom; float temps; bool joueur; int indice = -1; bool abandon = false; int blessure = 0; bool remplacant = false; };   // indice = pilote virtuel (-1 = joueur)

	// Ordre des noms tiré d'une graine (championnat : mêmes rivaux à chaque manche)
	inline void ordreNoms(uint32_t graine, int ordre[30])
	{
		Hasard h(graine * 2654435761u + 29u);
		for (int i = 0; i < 30; ++i) ordre[i] = i;
		for (int i = 29; i > 0; --i) { const int j = static_cast<int>(h() * (i + 1)) % (i + 1); std::swap(ordre[i], ordre[j]); }
	}

	class Course
	{
	public:
		enum Etat { ARRET = 0, REFERENCE, ATTENTE, EN_COURSE, TERMINEE, QUALIF, GRILLE };   // 3.1 : QUALIF, GRILLE

		// Prépare la grille. refTour = meilleur tour du joueur sur la piste (s) ; 0 = à faire d'abord.
		// graineGrille != 0 : noms et rythmes fixés par cette graine (championnat), seuls les tours changent.
		// 3.1 : qualif = un tour chrono fixe la grille ; arrete = départ arrêté (demarrerArrete)
		void preparer(int nbPilotes, int niveau, int nbTours, float refTour, uint32_t graine, uint32_t graineGrille = 0,
		              bool qualif = false, bool arrete = false, const int* absents = nullptr, const float* forme = nullptr)
		{
			// 3.2 : championnat : absents[i] > 0 = pilote blessé, remplacé ; forme[i] = -1..1
			for (int i = 0; i < MAX_PILOTES; ++i) {
				m_absent[i] = absents && absents[i] > 0;
				m_forme[i] = forme && std::isfinite(forme[i]) ? std::clamp(forme[i], -1.0f, 1.0f) : 0.0f;
			}
			m_qualif = qualif; m_arrete = arrete; m_grilleJoueur = 0; m_qualifJoueur = 0.0f;
			m_premierPassage = false; m_holeshot = false; m_annonceHoleshot = false; m_penalite = 0.0f;
			m_graineGrille = graineGrille;
			m_nb = std::clamp(nbPilotes, 1, MAX_PILOTES);
			m_niveau = std::clamp(niveau, 0, NB_NIVEAUX - 1);
			m_nbTours = std::clamp(nbTours, 1, MAX_TOURS);
			m_graine = graine;
			m_ref = refTour > 5.0f && std::isfinite(refTour) ? refTour : 0.0f;
			m_horloge = 0.0f; m_toursJoueur = 0; m_tempsLigne = 0.0f;
			m_etat = m_ref > 0.0f ? (m_qualif ? QUALIF : m_arrete ? GRILLE : ATTENTE) : REFERENCE;
			if (m_ref > 0.0f) genererGrille();
			if (m_ref > 0.0f && !m_qualif) grilleSansQualif();
		}
		void arreter() { m_etat = ARRET; }

		// Le joueur passe la ligne (fin d'un tour du jeu). tempsTour = temps de ce tour (s), 0 si inconnu.
		// Retourne true si l'état a changé (départ, référence, arrivée).
		bool ligne(float tempsTour)
		{
			switch (m_etat) {
			case REFERENCE:
				if (tempsTour > 5.0f && std::isfinite(tempsTour)) { m_ref = tempsTour; genererGrille(); }
				else return false;
				if (m_qualif) qualifier(tempsTour); else grilleSansQualif();   // 3.1 : le tour de référence sert de qualif
				if (m_arrete) { m_etat = GRILLE; return true; }
				lancer(); return true;
			case QUALIF:   // 3.1
				if (!(tempsTour > 5.0f && std::isfinite(tempsTour))) return false;
				qualifier(tempsTour);
				if (m_arrete) { m_etat = GRILLE; return true; }
				lancer(); return true;
			case ATTENTE:
				lancer();
				return true;
			case EN_COURSE:
				if (m_premierPassage) {   // 3.1 : départ arrêté : fin du départ, les tours commencent
					m_premierPassage = false; m_tempsLigne = m_horloge;
					int devant = 0;
					for (int i = 0; i < m_nb; ++i) if (m_pilotes[i].debut < m_horloge) ++devant;
					m_holeshot = devant == 0; m_annonceHoleshot = m_holeshot;
					return false;
				}
				++m_toursJoueur; m_tempsLigne = m_horloge;
				if (m_toursJoueur >= m_nbTours) { m_tempsFinal = m_horloge; m_etat = TERMINEE; return true; }
				return false;
			default: return false;
			}
		}
		// 3.1 : départ arrêté. fraction = part du tour entre l'arrêt et la ligne (0..1),
		// penalite = départ anticipé (s). Les pilotes virtuels partent en même temps.
		void demarrerArrete(float fraction, float penalite)
		{
			if (m_etat != GRILLE) return;
			const float f = std::isfinite(fraction) ? std::clamp(fraction, 0.0f, 1.0f) : 0.5f;
			m_penalite = std::isfinite(penalite) ? std::clamp(penalite, 0.0f, 60.0f) : 0.0f;
			for (int i = 0; i < m_nb; ++i) {
				Pilote& p = m_pilotes[i];
				p.debut = DECALAGE_PLACE * (p.grille - 1) + LANCEMENT + f * p.rythme * 1.02f;
			}
			m_etat = EN_COURSE; m_toursJoueur = 0; m_tempsLigne = 0.0f;
			m_horloge = decalageJoueur() + m_penalite;
			m_horlogeDepart = m_horloge; m_fracDepart = f;
			m_debutPrevu = m_horloge + LANCEMENT + f * m_ref * 1.02f;
			m_premierPassage = true; m_holeshot = false; m_annonceHoleshot = false;
		}
		// 3.2 : course hébergée : le jeu dit que la course est finie (au temps, ou le joueur a fini ses tours
		// dans le jeu). Si le joueur a bouclé moins de tours que prévu, tout le monde est classé sur ces tours.
		void terminer()
		{
			if (m_etat != EN_COURSE) return;
			const int faits = m_premierPassage ? 0 : m_toursJoueur;
			if (faits < m_nbTours) {
				m_nbTours = std::max(1, faits);
				if (faits == 0) { m_toursJoueur = 0; }   // pas un tour bouclé : classé d'après le départ
			}
			m_toursJoueur = m_nbTours; m_tempsFinal = m_horloge; m_etat = TERMINEE; m_premierPassage = false;
		}
		// 3.2 : la vraie longueur du départ (grille -> ligne), mesurée en roulant, remplace celle devinée
		// d'après la position sur le tour (fausse quand la grille est à côté du tracé). Avant la ligne seulement.
		bool recalerDepart(float fraction)
		{
			if (m_etat != EN_COURSE || !m_premierPassage || !std::isfinite(fraction)) return false;
			const float f = std::clamp(fraction, 0.0f, 1.0f);
			if (std::fabs(f - m_fracDepart) < 0.03f) return false;
			for (int i = 0; i < m_nb; ++i) {
				Pilote& p = m_pilotes[i];
				p.debut = DECALAGE_PLACE * (p.grille - 1) + LANCEMENT + f * p.rythme * 1.02f;
			}
			m_debutPrevu = m_horlogeDepart + LANCEMENT + f * m_ref * 1.02f;
			m_fracDepart = f;
			return true;
		}
		float fracDepart() const { return m_fracDepart; }
		// 3.2 : secondes depuis le dernier passage de ligne compté (ou depuis le départ)
		float depuisLigne() const { return m_horloge - m_tempsLigne; }
		bool qualif() const { return m_qualif; }
		bool arrete() const { return m_arrete; }
		int grilleJoueur() const { return m_grilleJoueur; }
		float qualifJoueur() const { return m_qualifJoueur; }
		float penalite() const { return m_penalite; }
		bool premierPassage() const { return m_premierPassage; }
		// 3.1 : où est le joueur sur le tour (0..1 depuis la ligne), < 0 = inconnu
		void fixerFraction(float f) { m_fracJoueur = std::isfinite(f) && f >= 0.0f && f <= 1.0f ? f : -1.0f; }
		bool holeshot() const { return m_holeshot; }
		// Annonce du holeshot (une seule fois)
		bool prendreHoleshot() { const bool h = m_annonceHoleshot; m_annonceHoleshot = false; return h; }
		// Pole : chrono du premier de la grille (joueur compris)
		float pole() const
		{
			float m = m_qualifJoueur > 0.0f ? m_qualifJoueur : 1e9f;
			for (int i = 0; i < m_nb; ++i) if (m_pilotes[i].qualif > 0.0f) m = std::min(m, m_pilotes[i].qualif);
			return m < 1e8f ? m : 0.0f;
		}
		// Horloge de la course (le jeu en pause ou au stand : on n'avance pas)
		void avancer(float dt) { if (m_etat == EN_COURSE && dt > 0.0f && dt < 1.0f) m_horloge += dt; }
		// 3.1 : temps passé au stand pendant la course (les autres continuent de rouler)
		void retard(float s) { if (m_etat == EN_COURSE && s > 0.0f && std::isfinite(s)) m_horloge += std::min(s, 600.0f); }

		Etat etat() const { return m_etat; }
		int nbPilotes() const { return m_nb; }
		int nbTours() const { return m_nbTours; }
		int tourJoueur() const { return std::min(m_toursJoueur + 1, m_nbTours); }
		float reference() const { return m_ref; }
		float horloge() const { return m_horloge; }
		const Pilote& pilote(int i) const { return m_pilotes[std::clamp(i, 0, MAX_PILOTES - 1)]; }

		// Progression du joueur (en tours), estimée dans le tour en cours avec le tour de référence
		float progression() const
		{
			if (m_etat == TERMINEE) return static_cast<float>(m_nbTours);
			if (m_premierPassage) return 0.0f;
			const float dt = m_horloge - m_tempsLigne;
			float f = m_ref > 0.0f ? std::min(0.98f, dt / (m_ref * 1.03f)) : 0.0f;
			if (m_fracJoueur >= 0.0f) {   // 3.1 : vraie place sur la piste (pas une estimation d'après le temps)
				f = std::min(m_fracJoueur, 0.999f);
				if (f > 0.8f && dt < 10.0f) f = 0.0f;                          // le tour vient d'être compté, la moto n'a pas encore passé la ligne
				else if (f < 0.2f && m_ref > 0.0f && dt > 0.7f * m_ref) f = 0.999f;   // la ligne est passée, le tour pas encore compté
			}
			return static_cast<float>(m_toursJoueur) + std::max(0.0f, f);
		}
		// Place du joueur (1 = premier) parmi nb+1
		int place() const
		{
			if (m_etat == GRILLE || m_etat == QUALIF) return m_grilleJoueur > 0 ? m_grilleJoueur : m_nb + 1;   // 3.1
			if (m_premierPassage) {   // 3.1 : pendant le départ, d'après l'heure prévue à la ligne
				int devant = 0;
				for (int i = 0; i < m_nb; ++i) if (m_pilotes[i].debut < m_debutPrevu) ++devant;
				return devant + 1;
			}
			const float p = progression(), t = m_etat == TERMINEE ? m_tempsFinal : m_horloge;
			int devant = 0;
			for (int i = 0; i < m_nb; ++i) if (m_pilotes[i].tempsA(p, m_nbTours) < t) ++devant;
			return devant + 1;
		}
		// Pilote juste devant / derrière et l'écart en secondes (-1 = aucun)
		int devant(float* ecart) const { return voisin(true, ecart); }
		int derriere(float* ecart) const { return voisin(false, ecart); }

		// Classement final (joueur compris), trié ; retourne le nombre de lignes
		int classement(Ligne* l, int max) const
		{
			int n = 0;
			for (int i = 0; i < m_nb && n < max; ++i) {
				const Pilote& q = m_pilotes[i];
				const bool ab = q.abandonTour > 0 && q.abandonTour <= m_nbTours;
				// 3.2 : un abandon est classé derrière ceux qui finissent, d'après les tours faits
				const float t = ab ? TEMPS_ABANDON + 1000.0f * (m_nbTours - q.abandonTour) + q.tAbandon : q.debut + q.cumul[m_nbTours];
				l[n++] = Ligne{0, q.nom, t, false, i, ab, ab ? q.blessure : 0, q.remplacant};
			}
			if (n < max) l[n++] = Ligne{0, nullptr, m_tempsFinal, true};
			std::sort(l, l + n, [](const Ligne& a, const Ligne& b) { return a.temps < b.temps; });
			for (int i = 0; i < n; ++i) l[i].place = i + 1;
			return n;
		}
		// 3.2 : classement en direct (joueur compris), trié : écart au joueur (s, < 0 = devant) et tours faits
		struct Direct { int indice; float ecart; int tours; };   // indice = pilote virtuel (-1 = joueur)
		int enDirect(Direct* d, int max) const
		{
			if ((m_etat != EN_COURSE && m_etat != TERMINEE) || max <= 0) return 0;
			const float p = progression(), t = m_etat == TERMINEE ? m_tempsFinal : m_horloge;
			int n = 0;
			for (int i = 0; i < m_nb && n < max; ++i) {
				const Pilote& q = m_pilotes[i];
				const float e = m_premierPassage ? q.debut - m_debutPrevu : q.tempsA(p, m_nbTours) - t;
				int tours = 0; for (int k = 1; k <= m_nbTours; ++k) if (q.debut + q.cumul[k] <= m_horloge) tours = k;
				d[n++] = Direct{i, e, tours};
			}
			if (n < max) d[n++] = Direct{-1, 0.0f, m_premierPassage ? 0 : m_toursJoueur};
			std::stable_sort(d, d + n, [](const Direct& a, const Direct& b) { return a.ecart < b.ecart; });
			return n;
		}
		// 3.2 : le pilote i a-t-il déjà abandonné (en course) ?
		bool aAbandonne(int i) const
		{
			if (i < 0 || i >= m_nb || (m_etat != EN_COURSE && m_etat != TERMINEE)) return false;
			const Pilote& q = m_pilotes[i];
			return q.abandonTour > 0 && q.abandonTour <= m_nbTours && m_horloge >= q.debut + q.tAbandon;
		}
		bool remplacant(int i) const { return i >= 0 && i < m_nb && m_pilotes[i].remplacant; }
		int nbAbandons() const { int a = 0; for (int i = 0; i < m_nb; ++i) if (m_pilotes[i].abandonTour > 0 && m_pilotes[i].abandonTour <= m_nbTours) ++a; return a; }
		// Prime en crédits pour une place
		int prime(int place) const
		{
			const int p = std::clamp(place, 1, MAX_PILOTES + 1) - 1;
			// 3.2 : grille pleine (12 pilotes ou plus) = prime entière ; course longue : jusqu'à +30 %
			const float taille = std::clamp(static_cast<float>(m_nb) / 12.0f, 0.5f, 1.0f);
			const float longueur = std::clamp(static_cast<float>(m_nbTours) / 5.0f, 1.0f, 1.3f);
			return static_cast<int>(std::lround(PRIME_PLACE[p] * PRIME_NIVEAU[m_niveau] * taille * longueur));
		}

		// 3.1 : grille de qualification triée (joueur compris) ; retourne le nombre de lignes
		int grilleQualif(Ligne* l, int max) const
		{
			int n = 0;
			for (int i = 0; i < m_nb && n < max; ++i) l[n++] = Ligne{m_pilotes[i].grille, m_pilotes[i].nom, m_pilotes[i].qualif, false, i};
			if (n < max) l[n++] = Ligne{m_grilleJoueur, nullptr, m_qualifJoueur, true};
			std::sort(l, l + n, [](const Ligne& a, const Ligne& b) { return a.place < b.place; });
			return n;
		}

	private:
		float decalageJoueur() const { return m_grilleJoueur > 0 ? DECALAGE_PLACE * (m_grilleJoueur - 1) : 0.0f; }
		void lancer()
		{
			// Départ lancé : avec une grille (qualif), chacun garde son retard de grille
			for (int i = 0; i < m_nb; ++i) m_pilotes[i].debut = m_qualif && m_pilotes[i].grille > 0 ? DECALAGE_PLACE * (m_pilotes[i].grille - 1) : 0.0f;
			m_etat = EN_COURSE; m_toursJoueur = 0; m_premierPassage = false;
			m_horloge = m_qualif ? decalageJoueur() : 0.0f; m_tempsLigne = m_horloge;
		}
		// Chronos de qualif des pilotes virtuels (un peu plus vite que leur rythme de course) et grille
		void qualifier(float tempsJoueur)
		{
			Hasard h(m_graine * 2654435761u + 91u);
			m_qualifJoueur = tempsJoueur;
			for (int i = 0; i < m_nb; ++i) m_pilotes[i].qualif = m_pilotes[i].rythme * (0.975f + 0.008f * h.normal());
			for (int i = 0; i < m_nb; ++i) {
				int g = 1;
				for (int j = 0; j < m_nb; ++j) if (j != i && (m_pilotes[j].qualif < m_pilotes[i].qualif || (m_pilotes[j].qualif == m_pilotes[i].qualif && j < i))) ++g;
				if (tempsJoueur <= m_pilotes[i].qualif) ++g;
				m_pilotes[i].grille = g;
			}
			int gj = 1;
			for (int i = 0; i < m_nb; ++i) if (m_pilotes[i].qualif < tempsJoueur) ++gj;
			m_grilleJoueur = gj;
		}
		// Sans qualif : départ arrêté au milieu de la grille ; pilotes dans l'ordre de leur rythme
		void grilleSansQualif()
		{
			if (!m_arrete) { m_grilleJoueur = 0; for (int i = 0; i < m_nb; ++i) m_pilotes[i].grille = 0; return; }
			m_grilleJoueur = (m_nb + 2) / 2;
			for (int i = 0; i < m_nb; ++i) m_pilotes[i].grille = i + 1 >= m_grilleJoueur ? i + 2 : i + 1;
		}
		void genererGrille()
		{
			Hasard h(m_graine * 2654435761u + 17u);
			// Noms tirés sans doublon
			int ordre[30];
			if (m_graineGrille) ordreNoms(m_graineGrille, ordre);
			else {
				for (int i = 0; i < 30; ++i) ordre[i] = i;
				for (int i = 29; i > 0; --i) { const int j = static_cast<int>(h() * (i + 1)) % (i + 1); std::swap(ordre[i], ordre[j]); }
			}
			Hasard hg(m_graineGrille * 2246822519u + 3u);
			const float lo = RYTHME_MIN[m_niveau], hi = RYTHME_MAX[m_niveau];
			for (int i = 0; i < m_nb; ++i) {
				Pilote& p = m_pilotes[i];
				p.remplacant = m_absent[i];
				if (p.remplacant) snprintf(p.nom, sizeof(p.nom), "%s", nomPilote(ordre[std::min(29, MAX_PILOTES + (i % (30 - MAX_PILOTES)))]));   // 3.2 : remplaçant
				else snprintf(p.nom, sizeof(p.nom), "%s", nomPilote(ordre[i]));
				const float u = m_nb > 1 ? static_cast<float>(i) / (m_nb - 1) : 0.5f;
				p.rythme = m_ref * (lo + (hi - lo) * u) * (1.0f + 0.005f * (m_graineGrille ? hg.normal() : h.normal()));
				if (p.remplacant) p.rythme *= 1.02f;                     // un remplaçant va un peu moins vite
				else p.rythme *= 1.0f - FORME_EFFET * m_forme[i];        // 3.2 : forme du championnat
				p.incidents = 0; p.cumul[0] = 0.0f; p.debut = 0.0f; p.qualif = 0.0f; p.grille = 0;
				p.abandonTour = 0; p.tAbandon = 0.0f; p.blessure = 0;
				for (int k = 0; k < m_nbTours; ++k) {
					float t = p.rythme * (1.0f + 0.012f * h.normal());
					if (k == 0) { const float lent = 1.5f + 2.0f * h(); if (!m_arrete) t += lent; }   // départ lancé : premier tour un peu plus lent
					const float r = h();
					if (r < 0.015f) {   // chute
						t += 10.0f + 8.0f * h(); ++p.incidents;
						const float a = h(), b = h();   // 3.2 : abandon, parfois blessé
						if (!p.abandonTour && a < ABANDON_SUR_CHUTE) {
							p.abandonTour = k + 1;
							p.tAbandon = p.cumul[k] + (0.2f + 0.6f * b) * p.rythme;
							if (b < BLESSURE_SUR_ABANDON) { const float g = h(); p.blessure = g < 0.5f ? 1 : g < 0.85f ? 2 : 3; }
						}
					}
					else if (r < 0.065f) { t += 2.0f + 4.0f * h(); ++p.incidents; }     // faute
					p.tours[k] = std::max(t, m_ref * 0.9f);
					p.cumul[k + 1] = p.cumul[k] + p.tours[k];
				}
				if (p.abandonTour)   // 3.2 : après l'abandon, il n'avance plus (jamais devant le joueur)
					for (int k = p.abandonTour; k <= m_nbTours; ++k) p.cumul[k] = TEMPS_ABANDON + k;
			}
		}
		int voisin(bool avant, float* ecart) const
		{
			const float p = progression(), t = m_premierPassage ? m_debutPrevu : m_horloge;
			int meilleur = -1; float e = 1e9f;
			for (int i = 0; i < m_nb; ++i) {
				const float d = t - (m_premierPassage ? m_pilotes[i].debut : m_pilotes[i].tempsA(p, m_nbTours));   // > 0 : il est passé ici avant toi
				if (avant ? (d > 0.0f && d < e) : (d <= 0.0f && -d < e)) { e = avant ? d : -d; meilleur = i; }
			}
			if (ecart) *ecart = meilleur >= 0 ? e : -1.0f;
			return meilleur;
		}

		Etat m_etat = ARRET;
		Pilote m_pilotes[MAX_PILOTES];
		int m_nb = 12, m_niveau = 0, m_nbTours = 8, m_toursJoueur = 0;
		uint32_t m_graine = 1, m_graineGrille = 0;
		float m_ref = 0.0f, m_horloge = 0.0f, m_tempsLigne = 0.0f, m_tempsFinal = 0.0f, m_fracJoueur = -1.0f;
		bool m_qualif = false, m_arrete = false, m_premierPassage = false, m_holeshot = false, m_annonceHoleshot = false;   // 3.1
		int m_grilleJoueur = 0;
		bool m_absent[MAX_PILOTES] = {};   // 3.2
		float m_horlogeDepart = 0.0f, m_fracDepart = 0.0f;   // 3.2 : départ arrêté
		float m_forme[MAX_PILOTES] = {};   // 3.2
		float m_qualifJoueur = 0.0f, m_debutPrevu = 0.0f, m_penalite = 0.0f;
	};
}
