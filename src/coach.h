// MXB Race Team 3.2 (prototype) : coach de pilotage.
// Repère les virages d'une piste d'après la trajectoire enregistrée (fantomes::Trajet) et compare
// un tour au tour de référence, virage par virage, pour trouver où le pilote perd le plus de temps.
// Lit seulement les données du joueur : aucune action sur la physique, marche aussi en ligne.
// Pur C++ (pas de Windows) : testé dans tests/test_coach.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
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

// --- Un tour vu par le coach : temps, vitesse, frein et gaz à chaque case ------------------------
struct Tour
{
	float t[NB] = {}, v[NB] = {}, frein[NB] = {}, gaz[NB] = {};
	float temps = 0.0f;
	bool pret = false;
};

class Enregistreur
{
public:
	void vider() { for (int i = 0; i < NB; ++i) m_ok[i] = false; m_vus = 0; }
	// case = position depuis la ligne (0..NB-1), t = secondes depuis la ligne, v en m/s, frein et gaz 0..1
	void enregistrer(int c, float t, float v, float frein, float gaz)
	{
		if (c < 0 || c >= NB || !(t >= 0.0f) || !std::isfinite(v)) return;
		if (c > NB * 9 / 10 && t < 3.0f) return;   // fin du tour précédent vue juste après la ligne
		if (m_ok[c] && m_t.t[c] <= t) return;        // on garde le premier passage
		if (!m_ok[c]) ++m_vus;
		m_ok[c] = true; m_t.t[c] = t; m_t.v[c] = v; m_t.frein[c] = std::clamp(frein, 0.0f, 1.0f); m_t.gaz[c] = std::clamp(gaz, 0.0f, 1.0f);
	}
	int vus() const { return m_vus; }
	// Fin du tour : cases manquantes rebouchées, temps vérifiés. Faux si le tour n'est pas exploitable.
	bool finir(float tempsTour, Tour& out)
	{
		if (!(tempsTour > 10.0f) || m_vus < NB * 85 / 100) return false;
		for (int i = 0; i < NB; ++i)   // début vu à la fin du tour (ou l'inverse) : faux
			if (m_ok[i] && ((i < NB / 4 && m_t.t[i] > 0.5f * tempsTour) || (i > 3 * NB / 4 && m_t.t[i] < 0.5f * tempsTour))) { m_ok[i] = false; --m_vus; }
		int vus[NB], n = 0;
		for (int i = 0; i < NB; ++i) if (m_ok[i]) vus[n++] = i;
		if (n < NB / 2) return false;
		out = m_t; out.temps = tempsTour;
		for (int k = 0; k < n; ++k) {
			const int a = vus[k], b = vus[(k + 1) % n];
			const int ecart = (b - a + NB) % NB;
			if (ecart <= 1) continue;
			const float ta = m_t.t[a], tb = m_t.t[b] + (b <= a ? tempsTour : 0.0f);
			for (int j = 1; j < ecart; ++j) {
				const int c = (a + j) % NB; const float s = static_cast<float>(j) / ecart;
				float tt = ta + (tb - ta) * s; if (a + j >= NB) tt = std::max(0.0f, tt - tempsTour);
				out.t[c] = tt;
				out.v[c] = m_t.v[a] + (m_t.v[b] - m_t.v[a]) * s;
				out.frein[c] = m_t.frein[a] + (m_t.frein[b] - m_t.frein[a]) * s;
				out.gaz[c] = m_t.gaz[a] + (m_t.gaz[b] - m_t.gaz[a]) * s;
			}
		}
		for (int i = 1; i < NB; ++i) if (out.t[i] < out.t[i - 1]) out.t[i] = out.t[i - 1];
		if (out.t[0] > 0.1f * tempsTour || out.t[NB / 2] < 0.15f * tempsTour || out.t[NB / 2] > 0.85f * tempsTour || out.t[NB - 1] > tempsTour) return false;
		out.pret = true;
		return true;
	}
private:
	Tour m_t; bool m_ok[NB] = {}; int m_vus = 0;
};

// --- Conseil après un tour ---------------------------------------------------------------------
enum Cause { RIEN = 0, FREINE_TOT, TROP_VITE, LENT_MILIEU, GAZ_TARD, TRAJECTOIRE };
struct Conseil { int virage = -1; Cause cause = RIEN; float perte = 0.0f, metres = 0.0f; };

inline float tempsEntre(const Tour& t, int a, int b) { return b >= a ? t.t[b] - t.t[a] : t.temps - t.t[a] + t.t[b]; }
// Zone d'un virage : du milieu de la ligne droite d'avant au milieu de celle d'après
inline void zone(const Virage* v, int n, int k, int& a, int& b)
{
	const Virage& p = v[(k + n - 1) % n]; const Virage& s = v[(k + 1) % n];
	a = n > 1 ? (p.fin + ((v[k].debut - p.fin + NB) % NB) / 2) % NB : (v[k].debut + NB - 40) % NB;
	b = n > 1 ? (v[k].fin + ((s.debut - v[k].fin + NB) % NB) / 2) % NB : (v[k].fin + 40) % NB;
}
// Point de freinage : début du premier vrai freinage (au moins 3 cases de suite) entre a et le
// sommet, en cases depuis a ; -1 si pas de freinage
inline int freinage(const Tour& t, int a, int apex)
{
	const int lg = (apex - a + NB) % NB;
	for (int j = 0; j + 2 <= lg; ++j)
		if (t.frein[(a + j) % NB] > 0.25f && t.frein[(a + j + 1) % NB] > 0.25f && t.frein[(a + j + 2) % NB] > 0.25f) return j;
	return -1;
}
// La correction la plus rentable du tour : le virage où l'on perd le plus (au moins seuil), et pourquoi.
// mParCase = longueur du tour / NB (pour dire « freine 12 m plus tard »).
inline Conseil analyser(const Tour& ref, const Tour& tour, const Virage* v, int n, float mParCase, float seuil)
{
	Conseil c;
	if (!ref.pret || !tour.pret || n <= 0) return c;
	for (int k = 0; k < n; ++k) {
		int a, b; zone(v, n, k, a, b);
		const float d = tempsEntre(tour, a, b) - tempsEntre(ref, a, b);
		if (d > c.perte) { c.perte = d; c.virage = k; }
	}
	if (c.virage < 0 || c.perte < seuil) { c.virage = -1; c.perte = 0.0f; return c; }
	const Virage& w = v[c.virage];
	int a, b; zone(v, n, c.virage, a, b);
	// vitesses : au milieu du virage (minimum) et en sortie (à mi-chemin entre la fin du virage et b)
	// vitesse mini au cœur du virage (autour du sommet)
	const int d1 = (w.apex - w.debut + NB) % NB / 2, d2 = (w.fin - w.apex + NB) % NB / 2;
	auto mini = [&](const Tour& t) { float m = 1e9f; for (int j = -d1; j <= d2; ++j) m = std::min(m, t.v[(w.apex + j + NB) % NB]); return m; };
	const int sortie = (w.fin + ((b - w.fin + NB) % NB) / 2) % NB;
	const float dMin = mini(tour) - mini(ref), dSortie = tour.v[sortie] - ref.v[sortie];
	const int a0 = n > 1 ? v[(c.virage + n - 1) % n].fin : a;   // freinage cherché depuis la sortie du virage d'avant
	const int fr = freinage(ref, a0, w.apex), ft = freinage(tour, a0, w.apex);
	const float dFrein = fr >= 0 && ft >= 0 ? static_cast<float>(ft - fr) * mParCase : 0.0f;   // > 0 : freine plus tard
	if (fr >= 0 && ft >= 0 && dFrein < -8.0f && dMin > -2.0f) { c.cause = FREINE_TOT; c.metres = -dFrein; }
	else if (dMin < -1.5f && dFrein > 5.0f) { c.cause = TROP_VITE; c.metres = dFrein; }
	else if (dMin < -1.5f) c.cause = LENT_MILIEU;
	else if (dSortie < -1.5f) c.cause = GAZ_TARD;
	else c.cause = TRAJECTOIRE;
	return c;
}

// --- Fichier du coach d'une piste : virages et tour de référence ---------------------------------
inline bool ecrire(const char* chemin, const Virage* v, int n, const Tour& ref)
{
	FILE* f = std::fopen(chemin, "w");
	if (!f) return false;
	std::fprintf(f, "MXBRT-COACH 1 %d %d %.3f\n", NB, n, ref.pret ? ref.temps : 0.0f);
	for (int k = 0; k < n; ++k) std::fprintf(f, "%d %d %d %.0f %.3f\n", v[k].debut, v[k].apex, v[k].fin, v[k].sens, v[k].angle);
	if (ref.pret) for (int i = 0; i < NB; ++i) std::fprintf(f, "%.3f %.2f %.2f %.2f\n", ref.t[i], ref.v[i], ref.frein[i], ref.gaz[i]);
	return std::fclose(f) == 0;
}
inline bool lire(const char* chemin, Virage* v, int& n, int max, Tour& ref)
{
	n = 0; ref.pret = false;
	FILE* f = std::fopen(chemin, "r");
	if (!f) return false;
	int nb = 0, nv = 0; float temps = 0.0f;
	bool ok = std::fscanf(f, "MXBRT-COACH 1 %d %d %f", &nb, &nv, &temps) == 3 && nb == NB && nv >= 0 && nv <= max;
	for (int k = 0; ok && k < nv; ++k) {
		float s = 0.0f;
		ok = std::fscanf(f, "%d %d %d %f %f", &v[k].debut, &v[k].apex, &v[k].fin, &s, &v[k].angle) == 5 && v[k].debut >= 0 && v[k].debut < NB && v[k].apex >= 0 && v[k].apex < NB && v[k].fin >= 0 && v[k].fin < NB;
		v[k].sens = s < 0 ? -1.0f : 1.0f;
	}
	if (ok) n = nv;
	if (ok && temps > 10.0f) {
		static Tour t; bool tok = true;
		for (int i = 0; tok && i < NB; ++i) tok = std::fscanf(f, "%f %f %f %f", &t.t[i], &t.v[i], &t.frein[i], &t.gaz[i]) == 4;
		for (int i = 1; tok && i < NB; ++i) tok = t.t[i] >= t.t[i - 1];
		if (tok) { t.temps = temps; t.pret = true; ref = t; }
	}
	std::fclose(f);
	return ok;
}

} // namespace coach
