// MXB Race Team 3.2 (prototype) : coach de pilotage.
// Repère les virages d'une piste d'après la trajectoire enregistrée (fantomes::Trajet) et compare
// un tour au tour de référence, virage par virage, pour trouver où le pilote perd le plus de temps.
// Lit seulement les données du joueur : aucune action sur la physique, marche aussi en ligne.
// Pur C++ (pas de Windows) : testé dans tests/test_coach.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include "fantomes.h"

namespace coach {

constexpr int NB = fantomes::NB;
constexpr int MAX_VIRAGES = 40;

struct Virage
{
	int debut = 0, apex = 0, fin = 0;   // cases (0..NB-1, depuis la ligne)
	float sens = 0.0f;                  // > 0 : à gauche, < 0 : à droite
	float angle = 0.0f;                 // angle total du virage (radians)
};

inline float ecartAngle(float a, float b) { float d = a - b; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f; return d; }

// Virages d'après plusieurs tours (moyenne des positions case par case : les écarts de ligne d'un
// tour à l'autre s'annulent). Courbure lissée sur ~25 m, zones où elle dépasse le seuil.
// Renvoie le nombre de virages, numérotés dans l'ordre depuis la ligne d'arrivée. À calculer une
// fois par piste (puis garder la numérotation), pas à chaque tour.
inline int detecter(const fantomes::Trajet* const* tours, int nt, Virage* v, int max)
{
	static float x[NB], z[NB], cap[NB], pas[NB], c[NB], cl[NB];
	int m = 0;
	for (int i = 0; i < NB; ++i) x[i] = z[i] = 0.0f;
	for (int k = 0; k < nt; ++k) {
		if (!tours[k] || !tours[k]->pret()) continue;
		++m;
		for (int i = 0; i < NB; ++i) { float px, py, pz, dx, dz; tours[k]->position((i + 0.5f) / NB, px, py, pz, dx, dz); x[i] += px; z[i] += pz; }
	}
	if (m == 0 || max <= 0) return 0;
	for (int i = 0; i < NB; ++i) { x[i] /= m; z[i] /= m; }
	const int K = 4;
	for (int i = 0; i < NB; ++i) {
		const int a = (i + NB - K) % NB, b = (i + K) % NB, j = (i + 1) % NB;
		cap[i] = std::atan2(x[b] - x[a], z[b] - z[a]);
		pas[i] = std::sqrt((x[j] - x[i]) * (x[j] - x[i]) + (z[j] - z[i]) * (z[j] - z[i]));
	}
	for (int i = 0; i < NB; ++i) { const int j = (i + 1) % NB; c[i] = pas[i] > 1e-3f ? ecartAngle(cap[j], cap[i]) / pas[i] : 0.0f; }
	float lg = 0.0f; for (int i = 0; i < NB; ++i) lg += pas[i];
	const int L = std::clamp(static_cast<int>(12.5f / std::max(lg / NB, 0.05f)), 3, 60);   // demi-fenêtre de ~12,5 m
	for (int i = 0; i < NB; ++i) {
		float s = 0.0f, d = 0.0f;
		for (int k = -L; k <= L; ++k) { const int j = (i + k + NB) % NB; s += c[j] * pas[j]; d += pas[j]; }
		cl[i] = d > 1e-3f ? s / d : 0.0f;
	}
	const float SEUIL = 0.02f;   // rayon < 50 m
	int d0 = 0; float mini = 1e9f;   // départ dans une ligne droite : un virage n'est pas coupé en deux
	for (int i = 0; i < NB; ++i) if (std::fabs(cl[i]) < mini) { mini = std::fabs(cl[i]); d0 = i; }
	int n = 0, i = 0;
	while (i < NB && n < max) {
		const int a = (d0 + i) % NB;
		if (std::fabs(cl[a]) < SEUIL) { ++i; continue; }
		const float s = cl[a] > 0 ? 1.0f : -1.0f;
		int l = 0; float angle = 0.0f, pic = 0.0f, creux = 1e9f; int apex = a, posCreux = -1;
		while (i + l < NB) {
			const int b = (d0 + i + l) % NB;
			const float cb = cl[b] * s;
			if (cb < SEUIL * 0.6f) break;   // hystérésis
			// deux virages du même côté qui s'enchaînent : on coupe dans le creux entre les deux sommets
			if (cb < creux) { creux = cb; posCreux = l; }
			if (posCreux >= 0 && posCreux < l && cb > pic * 0.5f && creux < 0.6f * pic && creux < 0.6f * cb && cb > 1.5f * SEUIL) {
				const int rest = l - posCreux;   // on revient au creux : la suite sera un nouveau virage
				for (int r = 0; r < rest; ++r) { const int q = (d0 + i + posCreux + r) % NB; angle -= cl[q] * pas[q]; }
				l = posCreux; break;
			}
			angle += cl[b] * pas[b];
			if (cb > pic) { pic = cb; apex = b; creux = cb; posCreux = l; }
			++l;
		}
		if (std::fabs(angle) > 0.7f) {   // au moins ~40° : un vrai virage
			Virage& w = v[n++]; w.debut = a; w.fin = (a + l - 1) % NB; w.apex = apex; w.sens = s; w.angle = std::fabs(angle);
		}
		i += std::max(1, l);
	}
	std::sort(v, v + n, [](const Virage& p, const Virage& q) { return p.apex < q.apex; });
	return n;
}
inline int detecter(const fantomes::Trajet& tr, Virage* v, int max) { const fantomes::Trajet* t = &tr; return detecter(&t, 1, v, max); }

// Temps (s) du tour tr entre les cases a et b (en avançant depuis a)
inline float tempsEntre(const fantomes::Trajet& tr, int a, int b)
{
	const float ta = tr.tempsA((a + 0.5f) / NB) * tr.tourRef(), tb = tr.tempsA((b + 0.5f) / NB) * tr.tourRef();
	return b >= a ? tb - ta : tr.tourRef() - ta + tb;
}

// Où le tour perd le plus par rapport à la référence : zone de chaque virage, du milieu de la ligne
// droite d'avant au milieu de celle d'après. Renvoie l'indice du virage (ou -1), perte en s.
inline int pirePerte(const fantomes::Trajet& ref, const fantomes::Trajet& tour, const Virage* v, int n, float& perte)
{
	perte = 0.0f; int pire = -1;
	for (int k = 0; k < n; ++k) {
		const Virage& p = v[(k + n - 1) % n]; const Virage& s = v[(k + 1) % n];
		int a = n > 1 ? (p.fin + ((v[k].debut - p.fin + NB) % NB) / 2) % NB : (v[k].debut + NB - 40) % NB;
		int b = n > 1 ? (v[k].fin + ((s.debut - v[k].fin + NB) % NB) / 2) % NB : (v[k].fin + 40) % NB;
		const float d = tempsEntre(tour, a, b) - tempsEntre(ref, a, b);
		if (d > perte) { perte = d; pire = k; }
	}
	return pire;
}

} // namespace coach
