// MXB Race Team 3.1 : fantômes des pilotes virtuels.
// Le plugin ne peut pas ajouter de motos sur la piste (API PiBoSo). On enregistre donc la trajectoire
// du joueur (position 3D selon la position sur la piste, et le temps mis pour y arriver), on y place
// chaque pilote virtuel d'après ses temps de tour, puis on le dessine en image (sprite) par-dessus
// la vue du jeu, avec une caméra estimée (vue derrière la moto ou vue casque).
// Pur C++ (pas de Windows) : testé dans tests/tests.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fantomes {

constexpr int NB = 1024;                 // cases de trajectoire par tour
constexpr float COUVERTURE_MIN = 0.85f;  // part du tour vue pour garder un tour

struct Point { float x = 0, y = 0, z = 0, t = 0; bool ok = false; };

// Trajectoire de référence d'une piste
class Trajet
{
public:
	// Échantillon pendant le tour : brute = position sur la piste donnée par le jeu (0..1),
	// t = secondes depuis le passage de la ligne. Les cases sont comptées depuis la ligne d'arrivée.
	void enregistrer(float brute, float x, float y, float z, float t)
	{
		if (m_ligne < 0.0f || !std::isfinite(brute) || brute < 0.0f || brute > 1.0f || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(t)) return;
		float frac = brute - m_ligne; frac -= std::floor(frac);
		if ((frac > 0.9f && t < 3.0f) || frac >= 1.0f) return;   // juste après la ligne
		const int i = std::min(NB - 1, static_cast<int>(frac * NB));
		Point& p = m_tour[i];
		if (p.ok && p.t <= t) return;   // 3.1 : déjà vu plus tôt dans ce tour (on garde le premier passage)
		if (!p.ok) ++m_vus;
		p = {x, y, z, t, true};
	}
	// Ligne franchie à la position brute : la première fois, on apprend où est la ligne
	// tempsMax > 0 : un tour plus lent n'est pas gardé (tour avec une chute)
	bool ligneFranchie(float brute, float tempsTour, bool valide, float tempsMax = 0.0f)
	{
		if (!std::isfinite(brute)) return false;
		float d = std::fabs(brute - m_ligne); d = std::min(d, 1.0f - d);
		if (m_ligne < 0.0f || d > 0.03f) {
			if (m_ligne >= 0.0f) m_pret = false;   // la ligne a changé : trajectoire à refaire
			m_ligne = brute; oublierTour(); return false;
		}
		return finTour(tempsTour, valide, tempsMax);
	}
	float ligne() const { return m_ligne; }
	void fixerLigne(float l) { m_ligne = l; oublierTour(); }
	// Fraction comptée depuis la ligne (pour une position brute du jeu)
	float depuisLigne(float brute) const { float f = brute - std::max(0.0f, m_ligne); return f - std::floor(f); }
	// Le tour qui finit devient la référence s'il est complet et valide
	bool finTour(float tempsTour, bool valide, float tempsMax = 0.0f)
	{
		const bool garde = valide && tempsTour > 10.0f && tempsTour < 1800.0f && m_vus >= static_cast<int>(NB * COUVERTURE_MIN)
			&& (tempsMax > 0.0f ? tempsTour <= tempsMax : (!m_pret || tempsTour <= m_tourRef * 1.15f));   // garde un tour propre (pas un tour avec chute)
		bool ok = false;
		if (garde) {
			static Point tmp[NB];
			for (int i = 0; i < NB; ++i) tmp[i] = m_tour[i];
			boucher(tmp, tempsTour);
			if (plausible(tmp, tempsTour)) {   // 3.1 : un tour aux temps faussés n'est pas gardé
				for (int i = 0; i < NB; ++i) m_p[i] = tmp[i];
				m_tourRef = tempsTour; m_pret = true; m_modifie = true;
				calculerLongueur(); ok = true;
			}
		}
		for (int i = 0; i < NB; ++i) m_tour[i].ok = false;
		m_vus = 0;
		return ok;
	}
	void oublierTour() { for (int i = 0; i < NB; ++i) m_tour[i].ok = false; m_vus = 0; }

	bool pret() const { return m_pret; }
	bool modifie() const { return m_modifie; }
	void sauve() { m_modifie = false; }
	float tourRef() const { return m_tourRef; }
	float longueur() const { return m_longueur; }

	// Position (et direction de la piste) à la fraction f, interpolée
	void position(float f, float& x, float& y, float& z, float& dx, float& dz) const
	{
		f = f - std::floor(f);
		const float u = f * NB;
		const int i = static_cast<int>(u) % NB, j = (i + 1) % NB;
		const float a = u - std::floor(u);
		x = m_p[i].x + (m_p[j].x - m_p[i].x) * a;
		y = m_p[i].y + (m_p[j].y - m_p[i].y) * a;
		z = m_p[i].z + (m_p[j].z - m_p[i].z) * a;
		const int k = (i + 4) % NB, l = (i + NB - 4) % NB;
		dx = m_p[k].x - m_p[l].x; dz = m_p[k].z - m_p[l].z;
		const float n = std::sqrt(dx * dx + dz * dz);
		if (n > 1e-3f) { dx /= n; dz /= n; } else { dx = 0.0f; dz = 1.0f; }
	}
	// 3.2 : fraction (depuis la ligne) du point du tracé le plus proche de (x, z), dans le sens (sx, sz).
	// -1 si aucun point à moins de distMax mètres ne va dans ce sens.
	float plusProche(float x, float z, float sx, float sz, float distMax) const
	{
		if (!m_pret) return -1.0f;
		int best = -1; float bd = distMax * distMax;
		for (int i = 0; i < NB; ++i) {
			const float ex = m_p[i].x - x, ez = m_p[i].z - z, d = ex * ex + ez * ez;
			if (d >= bd) continue;
			const int k = (i + 4) % NB, l = (i + NB - 4) % NB;
			float dx = m_p[k].x - m_p[l].x, dz = m_p[k].z - m_p[l].z;
			const float n = std::sqrt(dx * dx + dz * dz);
			if (n < 1e-3f || (dx * sx + dz * sz) / n < 0.5f) continue;
			bd = d; best = i;
		}
		return best < 0 ? -1.0f : static_cast<float>(best) / NB;
	}
	// 3.2 : mètres le long du tracé de fa à fb (vers l'avant, fb après fa sur le tour)
	float distanceEntre(float fa, float fb) const
	{
		if (!m_pret) return 0.0f;
		fa -= std::floor(fa); fb -= std::floor(fb);
		if (fb < fa) fb += 1.0f;
		float d = 0.0f, x0, y0, z0, x1, y1, z1, dx, dz;
		position(fa, x0, y0, z0, dx, dz);
		for (float f = fa; f < fb;) {
			const float g = std::min(fb, (std::floor(f * NB) + 1.0f) / NB);
			position(g, x1, y1, z1, dx, dz);
			d += std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
			x0 = x1; z0 = z1; f = g;
		}
		return d;
	}
	// 3.2 : fraction atteinte en avançant de dist mètres le long du tracé depuis f
	float avancer(float f, float dist) const
	{
		if (!m_pret || dist <= 0.0f) return f - std::floor(f);
		float x0, y0, z0, x1, y1, z1, dx, dz, reste = dist;
		position(f, x0, y0, z0, dx, dz);
		for (int n = 0; n < 2 * NB; ++n) {
			const float g = (std::floor(f * NB + 1e-4f) + 1.0f) / NB;
			position(g, x1, y1, z1, dx, dz);
			const float l = std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
			if (l >= reste) { const float r = l > 1e-4f ? reste / l : 0.0f; f += (g - f) * r; return f - std::floor(f); }
			reste -= l; f = g; x0 = x1; z0 = z1;
		}
		return f - std::floor(f);
	}
	// Temps du tour de référence (0..1) pour la fraction f
	float tempsA(float f) const
	{
		f = std::clamp(f, 0.0f, 1.0f);
		if (f >= 1.0f) return 1.0f;
		const float u = f * NB;
		const int i = std::min(NB - 1, static_cast<int>(u));
		const float t0 = m_p[i].t, t1 = i + 1 < NB ? m_p[i + 1].t : m_tourRef;
		return (t0 + (t1 - t0) * (u - i)) / m_tourRef;
	}
	// Fraction de la piste atteinte après la part e (0..1) du temps du tour
	float fractionPourTemps(float e) const
	{
		if (!m_pret) return std::clamp(e, 0.0f, 1.0f);
		const float t = std::clamp(e, 0.0f, 1.0f) * m_tourRef;
		int lo = 0, hi = NB - 1;
		if (t <= m_p[0].t) return 0.0f;
		if (t >= m_p[NB - 1].t) {
			const float r = (m_tourRef - m_p[NB - 1].t);
			return (NB - 1 + (r > 1e-4f ? (t - m_p[NB - 1].t) / r : 0.0f)) / NB;
		}
		while (hi - lo > 1) { const int m = (lo + hi) / 2; if (m_p[m].t <= t) lo = m; else hi = m; }
		const float d = m_p[hi].t - m_p[lo].t;
		return (lo + (d > 1e-5f ? (t - m_p[lo].t) / d : 0.0f)) / NB;
	}

	bool ecrire(const char* chemin) const
	{
		if (!m_pret) return false;
		FILE* f = std::fopen(chemin, "w");
		if (!f) return false;
		std::fprintf(f, "MXBRT-TRAJET 2 %d %.3f %.5f\n", NB, m_tourRef, m_ligne);
		for (int i = 0; i < NB; ++i) std::fprintf(f, "%.2f %.2f %.2f %.3f\n", m_p[i].x, m_p[i].y, m_p[i].z, m_p[i].t);
		std::fclose(f);
		return true;
	}
	bool lire(const char* chemin)
	{
		FILE* f = std::fopen(chemin, "r");
		if (!f) return false;
		int v = 0, n = 0; float ref = 0.0f, lig = -1.0f;
		bool ok = std::fscanf(f, "MXBRT-TRAJET %d %d %f %f", &v, &n, &ref, &lig) == 4 && v == 2 && n == NB && ref > 10.0f && ref < 1800.0f && lig >= 0.0f && lig <= 1.0f;
		static Point tmp[NB];
		for (int i = 0; ok && i < NB; ++i) {
			ok = std::fscanf(f, "%f %f %f %f", &tmp[i].x, &tmp[i].y, &tmp[i].z, &tmp[i].t) == 4
				&& std::isfinite(tmp[i].x) && std::isfinite(tmp[i].y) && std::isfinite(tmp[i].z) && std::isfinite(tmp[i].t);
			tmp[i].ok = true;
		}
		std::fclose(f);
		if (!ok || !plausible(tmp, ref)) return false;   // 3.1 : fichier aux temps faussés (ancienne version) : ignoré
		for (int i = 0; i < NB; ++i) m_p[i] = tmp[i];
		m_tourRef = ref; m_ligne = lig; m_pret = true; m_modifie = false;
		calculerLongueur();
		return true;
	}
	void vider() { m_pret = false; m_modifie = false; m_tourRef = 0.0f; m_longueur = 0.0f; m_ligne = -1.0f; oublierTour(); }

private:
	// Bouche les cases non vues (interpolation entre voisines vues) et rend les temps croissants
	// 3.1 : temps croissants et répartis sur le tour (pas tous collés au début ou à la fin)
	static bool plausible(const Point* p, float tempsTour)
	{
		if (!(tempsTour > 0.0f)) return false;
		for (int i = 1; i < NB; ++i) if (p[i].t < p[i - 1].t - 1e-3f) return false;
		const float q1 = p[NB / 4].t / tempsTour, q2 = p[NB / 2].t / tempsTour, q3 = p[3 * NB / 4].t / tempsTour;
		return p[0].t < 0.1f * tempsTour && q1 > 0.03f && q1 < 0.6f && q2 > 0.15f && q2 < 0.85f && q3 > 0.4f && q3 < 0.97f && p[NB - 1].t > 0.85f * tempsTour;
	}
	static void boucher(Point* p, float tempsTour)
	{
		// 3.1 : cases du début vues à la fin du tour (la moto passe la ligne avant que le jeu compte le tour)
		// ou de la fin vues au début : fausses, on les rebouche
		for (int i = 0; i < NB; ++i)
			if (p[i].ok && ((i < NB / 4 && p[i].t > 0.5f * tempsTour) || (i > 3 * NB / 4 && p[i].t < 0.5f * tempsTour))) p[i].ok = false;
		int vus[NB], n = 0;
		for (int i = 0; i < NB; ++i) if (p[i].ok) vus[n++] = i;
		if (n == 0) return;
		for (int k = 0; k < n; ++k) {
			const int a = vus[k], b = vus[(k + 1) % n];
			const int ecart = k + 1 < n ? b - a : b + NB - a;
			const float ta = p[a].t, tb = k + 1 < n ? p[b].t : p[b].t + tempsTour;
			for (int j = 1; j < ecart; ++j) {
				const int c = (a + j) % NB; const float s = static_cast<float>(j) / ecart;
				p[c].x = p[a].x + (p[b].x - p[a].x) * s; p[c].y = p[a].y + (p[b].y - p[a].y) * s;
				p[c].z = p[a].z + (p[b].z - p[a].z) * s;
				float tt = ta + (tb - ta) * s; if (a + j >= NB) tt = std::max(0.0f, tt - tempsTour); else if (tt >= tempsTour) tt -= tempsTour;   // 3.1 : après la ligne = tour suivant
				p[c].t = tt; p[c].ok = true;
			}
		}
		// Temps croissants de 0 à tempsTour (le tour commence à la ligne)
		float m = 0.0f;
		for (int i = 0; i < NB; ++i) {
			float tt = std::clamp(p[i].t, 0.0f, tempsTour);
			if (i > NB / 2 && tt < tempsTour * 0.25f) tt = tempsTour;   // case d'avant la ligne bouchée par le tour suivant
			if (tt < m) tt = m;
			p[i].t = m = tt;
		}
	}
	void calculerLongueur()
	{
		float l = 0.0f;
		for (int i = 0; i < NB; ++i) {
			const Point& a = m_p[i]; const Point& b = m_p[(i + 1) % NB];
			l += std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z));
		}
		m_longueur = l;
	}

	Point m_p[NB];
	Point m_tour[NB];
	int m_vus = 0;
	float m_tourRef = 0.0f, m_longueur = 0.0f, m_ligne = -1.0f;
	bool m_pret = false, m_modifie = false;
};

// Plusieurs tours du joueur sur la même piste : chaque pilote virtuel en rejoue un, selon son niveau
// (les plus rapides rejouent ton meilleur tour, les plus lents tes tours plus lents).
class Bibliotheque
{
public:
	static constexpr int MAX = 5;
	int nombre() const { return m_n; }
	Trajet& tour(int i) { return m_t[i]; }
	const Trajet& tour(int i) const { return m_t[i]; }
	void vider() { m_n = 0; m_horloge = 0; }
	// Ajoute une copie du tour. Plein : remplace le plus ancien, jamais le meilleur.
	int ajouter(const Trajet& tr)
	{
		int i = m_n;
		if (m_n < MAX) ++m_n;
		else {
			const int best = meilleur(); i = -1;
			for (int k = 0; k < m_n; ++k) if (k != best && (i < 0 || m_age[k] < m_age[i])) i = k;
			if (i < 0) i = 0;   // (impossible avec MAX > 1, par sûreté)
		}
		m_t[i] = tr; m_age[i] = ++m_horloge;
		return i;
	}
	// Ajout d'un tour lu sur le disque (déjà prêt)
	Trajet* place() { if (m_n >= MAX) return nullptr; m_age[m_n] = ++m_horloge; return &m_t[m_n++]; }
	void retirerDernier() { if (m_n > 0) --m_n; }
	int meilleur() const
	{
		int b = -1;
		for (int k = 0; k < m_n; ++k) if (m_t[k].pret() && (b < 0 || m_t[k].tourRef() < m_t[b].tourRef())) b = k;
		return b;
	}
	// u = 0 : pilote le plus rapide, 1 : le plus lent -> tour à rejouer
	int pourNiveau(float u) const
	{
		if (m_n <= 0) return -1;
		int o[MAX]; for (int k = 0; k < m_n; ++k) o[k] = k;
		std::sort(o, o + m_n, [&](int a, int b) { return m_t[a].tourRef() < m_t[b].tourRef(); });
		const int r = static_cast<int>(std::lround(std::clamp(u, 0.0f, 1.0f) * static_cast<float>(m_n - 1)));
		return o[std::clamp(r, 0, m_n - 1)];
	}
private:
	Trajet m_t[MAX];
	unsigned m_age[MAX] = {};
	int m_n = 0;
	unsigned m_horloge = 0;
};

// Caméra estimée. cap = direction de la moto (radians, 0 = +Z, positif vers +X).
struct Camera
{
	float x = 0, y = 0, z = 0, cap = 0;
	float focale = 0.728f;     // distance focale / hauteur de l'écran (≈ 69° vertical)
	float horizon = 0.42f;     // hauteur de l'horizon à l'écran (0 = haut)
	float aspect = 16.0f / 9.0f;
	bool miroir = false;       // inverse gauche / droite (si le repère du jeu est dans l'autre sens)
};
// Vue derrière la moto : 3,5 m derrière, 1,4 m au-dessus du point de référence du châssis
inline Camera cameraDerriere(float x, float y, float z, float cap)
{
	Camera c; c.cap = cap;
	c.x = x - 3.5f * std::sin(cap); c.z = z - 3.5f * std::cos(cap); c.y = y + 1.4f;
	return c;
}
inline Camera cameraCasque(float x, float y, float z, float cap)
{
	Camera c; c.cap = cap; c.x = x; c.z = z; c.y = y + 0.9f; c.horizon = 0.47f;
	return c;
}
// Repère caméra : lat = à droite (m), prof = devant (m), haut = au-dessus de l'œil (m)
inline void versCamera(const Camera& c, float x, float y, float z, float& lat, float& prof, float& haut)
{
	const float dx = x - c.x, dz = z - c.z, s = std::sin(c.cap), co = std::cos(c.cap);
	prof = dx * s + dz * co;
	lat = dx * co - dz * s;
	if (c.miroir) lat = -lat;
	haut = y - c.y;
}
// Point -> écran (0..1). Faux si derrière la caméra.
inline bool projeter(const Camera& c, float x, float y, float z, float& sx, float& sy, float& prof)
{
	float lat, haut;
	versCamera(c, x, y, z, lat, prof, haut);
	if (prof < 0.5f) return false;
	sy = c.horizon - c.focale * haut / prof;
	sx = 0.5f + c.focale * lat / prof / c.aspect;
	return std::isfinite(sx) && std::isfinite(sy);
}

// --- Vraie caméra du jeu (matrices OpenGL, colonne par colonne) -------------------------------
// Point du monde (repère de la télémétrie) -> repère OpenGL : le jeu peut avoir Z (ou X) inversé.
inline void versGl(int variante, float x, float y, float z, float& gx, float& gy, float& gz)
{
	gx = (variante & 2) ? -x : x; gy = y; gz = (variante & 1) ? -z : z;
}
// Repère de l'œil : vue (modelview) appliquée à un point du monde OpenGL
inline void oeil(const float* V, float x, float y, float z, float& ex, float& ey, float& ez)
{
	ex = V[0] * x + V[4] * y + V[8] * z + V[12];
	ey = V[1] * x + V[5] * y + V[9] * z + V[13];
	ez = V[2] * x + V[6] * y + V[10] * z + V[14];
}
// Point du monde OpenGL -> coordonnées de découpe (clip) avec vue V et projection P
inline void clip(const float* V, const float* P, float gx, float gy, float gz, float& cx, float& cy, float& cw)
{
	float ex, ey, ez; oeil(V, gx, gy, gz, ex, ey, ez);
	cx = P[0] * ex + P[4] * ey + P[8] * ez + P[12];
	cy = P[1] * ex + P[5] * ey + P[9] * ez + P[13];
	cw = P[3] * ex + P[7] * ey + P[11] * ez + P[15];
}
// Une matrice de modelview est-elle la caméra ? (rotation pure, et la moto du joueur juste devant, au
// milieu et dans le bas de l'image : vue derrière la moto ou vue casque). Le jeu peut regarder vers +Z
// ou -Z (la projection le dit) : on juge d'après l'image (P), pas d'après le signe de z.
// Renvoie la variante de repère qui marche, ou -1.
inline int estCamera(const float* V, const float* P, float px, float py, float pz)
{
	for (int k = 0; k < 16; ++k) if (!std::isfinite(V[k]) || !std::isfinite(P[k])) return -1;
	for (int c = 0; c < 3; ++c) {   // colonnes de rotation : longueur 1
		const float l = V[c * 4] * V[c * 4] + V[c * 4 + 1] * V[c * 4 + 1] + V[c * 4 + 2] * V[c * 4 + 2];
		if (std::fabs(l - 1.0f) > 0.02f) return -1;
	}
	if (std::fabs(V[3]) + std::fabs(V[7]) + std::fabs(V[11]) > 1e-4f || std::fabs(V[15] - 1.0f) > 1e-4f) return -1;
	if (std::fabs(V[12]) + std::fabs(V[13]) + std::fabs(V[14]) < 0.5f) return -1;   // ciel : pas de translation
	for (int v = 0; v < 4; ++v) {
		float gx, gy, gz, ex, ey, ez; versGl(v, px, py, pz, gx, gy, gz); oeil(V, gx, gy, gz, ex, ey, ez);
		const float d2 = ex * ex + ey * ey + ez * ez;
		if (d2 > 14.0f * 14.0f) continue;
		float cx, cy, cw; clip(V, P, gx, gy, gz, cx, cy, cw);
		if (cw < 0.3f || cw > 15.0f) continue;   // devant la caméra
		const float nx = cx / cw, ny = cy / cw;
		if (std::fabs(nx) < 0.6f && ny < 0.35f && ny > -1.2f) return v;   // au milieu, dans le bas (ou juste sous l'œil en vue casque)
	}
	return -1;
}
// Point du monde -> écran (0..1, 0 = haut) avec les vraies matrices. Faux si derrière la caméra.
inline bool projeterGl(const float* V, const float* P, int variante, float x, float y, float z, float& sx, float& sy, float& prof)
{
	float gx, gy, gz; versGl(variante, x, y, z, gx, gy, gz);
	float cx, cy, cw; clip(V, P, gx, gy, gz, cx, cy, cw);
	if (cw < 0.3f) return false;
	sx = 0.5f + 0.5f * cx / cw; sy = 0.5f - 0.5f * cy / cw; prof = cw;   // w = distance devant la caméra
	return std::isfinite(sx) && std::isfinite(sy);
}
// Matrice de glFrustum (pour suivre la projection du jeu)
inline void frustum(float* P, double l, double r, double b, double t, double n, double f)
{
	for (int k = 0; k < 16; ++k) P[k] = 0.0f;
	P[0] = static_cast<float>(2 * n / (r - l)); P[5] = static_cast<float>(2 * n / (t - b));
	P[8] = static_cast<float>((r + l) / (r - l)); P[9] = static_cast<float>((t + b) / (t - b));
	P[10] = static_cast<float>(-(f + n) / (f - n)); P[11] = -1.0f; P[14] = static_cast<float>(-2 * f * n / (f - n));
}

// Où est un pilote virtuel ? t = horloge de la course, cumul/tours = ses temps, debut = temps jusqu'à
// la ligne au départ. attente = temps avant qu'il ne bouge (départ arrêté). fracDepart = position de
// la grille sur la piste. rythme = son tour normal : un tour beaucoup plus lent contient une faute
// (il s'arrête un moment) ou une chute (il est au sol), à un endroit tiré d'après graine.
// etat : 0 = roule, 1 = arrêté (faute), 2 = à terre (chute). Renvoie faux s'il a fini la course.
inline bool localiser(const Trajet& tr, float t, float debut, float attente, const float* cumul, const float* tours, int nbTours,
	bool arrete, float fracDepart, float& frac, float& progression, float rythme = 0.0f, int graine = 0, int* etat = nullptr)
{
	if (etat) *etat = 0;
	if (!tr.pret() || !std::isfinite(t)) return false;
	if (t < debut) {
		if (arrete) {
			const float fs = std::clamp(fracDepart, 0.0f, 1.0f);
			if (t <= attente || debut - attente < 0.1f) frac = fs;
			else {
				const float e = (t - attente) / (debut - attente);
				const float t0 = tr.tempsA(fs), t1 = 1.0f;
				frac = tr.fractionPourTemps(t0 + (t1 - t0) * std::clamp(e, 0.0f, 1.0f));
			}
			progression = frac - 1.0f;
		} else {
			const float e = 1.0f - (debut - t) / tr.tourRef();
			frac = tr.fractionPourTemps(std::clamp(e, 0.0f, 1.0f));
			progression = frac - 1.0f;
		}
		return true;
	}
	const float r = t - debut;
	if (r >= cumul[nbTours]) return false;
	int k = 0;
	while (k + 1 < nbTours && cumul[k + 1] <= r) ++k;
	float dans = r - cumul[k], tour = tours[k];
	const float perdu = rythme > 0.0f ? tours[k] - rythme * 1.02f - (k == 0 && !arrete ? 3.5f : 0.0f) : 0.0f;
	if (perdu > 2.0f) {   // faute ou chute : le temps perdu l'est sur place
		unsigned h = static_cast<unsigned>(graine) * 2654435761u + static_cast<unsigned>(k) * 40503u + 17u;
		h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
		const float ou = 0.15f + 0.7f * static_cast<float>(h % 1000u) / 1000.0f;   // endroit (fraction du tour)
		const float normal = tour - perdu;
		const float arrivee = normal * tr.tempsA(ou);
		if (dans >= arrivee && dans < arrivee + perdu) {
			frac = ou; progression = static_cast<float>(k) + frac;
			if (etat) *etat = perdu > 8.0f && dans < arrivee + perdu - 2.0f ? 2 : 1;   // il se relève 2 s avant de repartir
			return true;
		}
		if (dans >= arrivee + perdu) dans -= perdu;
		tour = normal;
	}
	const float e = tour > 0.0f ? dans / tour : 0.0f;
	frac = tr.fractionPourTemps(std::clamp(e, 0.0f, 0.9999f));
	progression = static_cast<float>(k) + frac;
	return true;
}

// Trajectoire propre à chaque pilote : un écart latéral qui varie doucement le long du tour (m)
inline float ecartLigne(int i, float frac)
{
	const float a = 6.2831853f * frac, ph = 0.37f * static_cast<float>(i);
	const float e = 1.1f * std::sin(3.0f * a + ph * 5.0f) + 0.6f * std::sin(7.0f * a + ph * 11.0f) + 0.3f * std::sin(13.0f * a + ph * 3.0f);
	return std::clamp(e, -2.2f, 2.2f);
}

// Décalage latéral (m) pour que deux pilotes ne soient pas l'un dans l'autre
inline float couloir(int i) { return 0.9f * static_cast<float>((i * 3) % 5 - 2); }

// 3.2 : deux pilotes au même endroit ne se superposent pas : ils s'écartent l'un de l'autre sur le côté
// (1,3 m au plus près, rien au-delà de 2,5 m devant/derrière). x, z : positions (modifiées) ; dx, dz : sens
// de la piste ; actif : 1 = roule (0 = arrêté, pas déplacé). Écartement doux : pas de saut d'une image à l'autre.
inline void separer(float* x, float* z, const float* dx, const float* dz, const int* actif, int n)
{
	static float px[64], pz[64];
	if (n > 64) n = 64;
	for (int i = 0; i < n; ++i) px[i] = pz[i] = 0.0f;
	for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) {
		if (!actif[i] || !actif[j]) continue;
		float hx = dx[i] + dx[j], hz = dz[i] + dz[j]; const float nh = std::sqrt(hx * hx + hz * hz);
		if (nh < 1e-3f) continue;   // sens opposés : pas le même endroit de la piste
		hx /= nh; hz /= nh;
		const float rx = x[j] - x[i], rz = z[j] - z[i];
		const float av = rx * hx + rz * hz, lat = rx * hz - rz * hx;   // lat > 0 : j à droite de i
		if (std::fabs(av) >= 2.5f || std::fabs(lat) >= 1.3f) continue;
		const float s = lat > 0.05f ? 1.0f : lat < -0.05f ? -1.0f : (lat >= 0.0f ? 1.0f : -1.0f);
		const float k = 0.5f * (1.3f - std::fabs(lat)) * (1.0f - std::fabs(av) / 2.5f);
		// côté droit = (hz, -hx)
		px[j] += s * k * hz; pz[j] -= s * k * hx; px[i] -= s * k * hz; pz[i] += s * k * hx;
	}
	for (int i = 0; i < n; ++i) { x[i] += px[i]; z[i] += pz[i]; }
}

} // namespace fantomes
