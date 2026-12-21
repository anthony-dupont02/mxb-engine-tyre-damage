// MXB Engine & Tyre Damage - 3.1 : course contre des pilotes virtuels (hors ligne) - cross6200 - GPL-3.0
// Le jeu ne permet pas d'ajouter des motos : les pilotes virtuels n'existent qu'au chrono.
// Leurs temps au tour partent de TON meilleur tour sur la piste (tour de référence), avec un
// rythme propre à chacun selon le niveau, un peu de hasard, des fautes et parfois une chute.
// Départ lancé : la course part la première fois que tu passes la ligne ; elle se termine
// quand tu as bouclé le nombre de tours choisi.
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
	constexpr float PRIME_NIVEAU[NB_NIVEAUX] = {1.0f, 1.5f, 2.0f};
	constexpr int PRIME_PLACE[MAX_PILOTES + 1] = {300, 240, 200, 170, 150, 130, 110, 95, 80, 70, 60, 50, 45, 40, 35, 30, 25, 20, 15, 10, 5};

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
		// Temps (depuis le départ) pour atteindre la progression p (en tours)
		float tempsA(float p, int nbTours) const
		{
			if (p <= 0.0f) return 0.0f;
			const int k = std::min(static_cast<int>(p), nbTours - 1);
			const float f = std::min(p - static_cast<float>(k), p >= static_cast<float>(nbTours) ? 1.0f : 0.9999f);
			return cumul[k] + f * tours[k] + (p > static_cast<float>(nbTours) ? (p - nbTours) * rythme : 0.0f);
		}
	};

	struct Ligne { int place; const char* nom; float temps; bool joueur; int indice = -1; };   // indice = pilote virtuel (-1 = joueur)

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
		enum Etat { ARRET = 0, REFERENCE, ATTENTE, EN_COURSE, TERMINEE };

		// Prépare la grille. refTour = meilleur tour du joueur sur la piste (s) ; 0 = à faire d'abord.
		// graineGrille != 0 : noms et rythmes fixés par cette graine (championnat), seuls les tours changent.
		void preparer(int nbPilotes, int niveau, int nbTours, float refTour, uint32_t graine, uint32_t graineGrille = 0)
		{
			m_graineGrille = graineGrille;
			m_nb = std::clamp(nbPilotes, 1, MAX_PILOTES);
			m_niveau = std::clamp(niveau, 0, NB_NIVEAUX - 1);
			m_nbTours = std::clamp(nbTours, 1, MAX_TOURS);
			m_graine = graine;
			m_ref = refTour > 5.0f && std::isfinite(refTour) ? refTour : 0.0f;
			m_horloge = 0.0f; m_toursJoueur = 0; m_tempsLigne = 0.0f;
			m_etat = m_ref > 0.0f ? ATTENTE : REFERENCE;
			if (m_ref > 0.0f) genererGrille();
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
				[[fallthrough]];
			case ATTENTE:
				m_etat = EN_COURSE; m_horloge = 0.0f; m_toursJoueur = 0; m_tempsLigne = 0.0f;
				return true;
			case EN_COURSE:
				++m_toursJoueur; m_tempsLigne = m_horloge;
				if (m_toursJoueur >= m_nbTours) { m_tempsFinal = m_horloge; m_etat = TERMINEE; return true; }
				return false;
			default: return false;
			}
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
			const float f = m_ref > 0.0f ? std::min(0.98f, (m_horloge - m_tempsLigne) / (m_ref * 1.03f)) : 0.0f;
			return static_cast<float>(m_toursJoueur) + std::max(0.0f, f);
		}
		// Place du joueur (1 = premier) parmi nb+1
		int place() const
		{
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
			for (int i = 0; i < m_nb && n < max; ++i) l[n++] = Ligne{0, m_pilotes[i].nom, m_pilotes[i].cumul[m_nbTours], false, i};
			if (n < max) l[n++] = Ligne{0, nullptr, m_tempsFinal, true};
			std::sort(l, l + n, [](const Ligne& a, const Ligne& b) { return a.temps < b.temps; });
			for (int i = 0; i < n; ++i) l[i].place = i + 1;
			return n;
		}
		// Prime en crédits pour une place
		int prime(int place) const
		{
			const int p = std::clamp(place, 1, MAX_PILOTES + 1) - 1;
			const float taille = std::clamp(static_cast<float>(m_nb) / 12.0f, 0.5f, 1.5f);
			const float longueur = std::clamp(static_cast<float>(m_nbTours) / 8.0f, 0.5f, 1.5f);
			return static_cast<int>(std::lround(PRIME_PLACE[p] * PRIME_NIVEAU[m_niveau] * taille * longueur));
		}

	private:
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
				snprintf(p.nom, sizeof(p.nom), "%s", nomPilote(ordre[i]));
				const float u = m_nb > 1 ? static_cast<float>(i) / (m_nb - 1) : 0.5f;
				p.rythme = m_ref * (lo + (hi - lo) * u) * (1.0f + 0.005f * (m_graineGrille ? hg.normal() : h.normal()));
				p.incidents = 0; p.cumul[0] = 0.0f;
				for (int k = 0; k < m_nbTours; ++k) {
					float t = p.rythme * (1.0f + 0.012f * h.normal());
					if (k == 0) t += 1.5f + 2.0f * h();                 // départ lancé : premier tour un peu plus lent
					const float r = h();
					if (r < 0.015f) { t += 10.0f + 8.0f * h(); ++p.incidents; }         // chute
					else if (r < 0.065f) { t += 2.0f + 4.0f * h(); ++p.incidents; }     // faute
					p.tours[k] = std::max(t, m_ref * 0.9f);
					p.cumul[k + 1] = p.cumul[k] + p.tours[k];
				}
			}
		}
		int voisin(bool avant, float* ecart) const
		{
			const float p = progression(), t = m_horloge;
			int meilleur = -1; float e = 1e9f;
			for (int i = 0; i < m_nb; ++i) {
				const float d = t - m_pilotes[i].tempsA(p, m_nbTours);   // > 0 : il est passé ici avant toi
				if (avant ? (d > 0.0f && d < e) : (d <= 0.0f && -d < e)) { e = avant ? d : -d; meilleur = i; }
			}
			if (ecart) *ecart = meilleur >= 0 ? e : -1.0f;
			return meilleur;
		}

		Etat m_etat = ARRET;
		Pilote m_pilotes[MAX_PILOTES];
		int m_nb = 12, m_niveau = 0, m_nbTours = 8, m_toursJoueur = 0;
		uint32_t m_graine = 1, m_graineGrille = 0;
		float m_ref = 0.0f, m_horloge = 0.0f, m_tempsLigne = 0.0f, m_tempsFinal = 0.0f;
	};
}
