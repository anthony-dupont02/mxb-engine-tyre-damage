// MXB Race Team 3.2 : modèle 3D d'un pilote de motocross et de sa moto, pour les fantômes en 3D.
// Construit une fois en triangles (repère de la moto : x à droite, y en haut, z vers l'avant, mètres,
// origine au sol au milieu des roues), puis placé, penché et éclairé à chaque image.
// Fait de formes simples (cylindres, boîtes, ellipsoïdes), sans fichier ni image : rien à télécharger.
// Pur (sans Windows ni OpenGL) : testé et rendu en aperçu sur Linux.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace moto3d {

// Matières : la couleur de l'équipe vient du pilote, les autres sont fixes
enum Matiere : uint8_t {
	EQUIPE = 0,      // plastiques, maillot, casque
	EQUIPE_FONCE,    // pantalon
	EQUIPE2,         // couleur de rappel (bandes, protections, visière)
	PNEU,
	CADRE,           // cadre, bras oscillant, moteur
	METAL,           // fourche, échappement, guidon
	BLANC,           // plaques numéro, bottes
	SOMBRE,          // selle, gants, jantes
	VERRE,           // masque
	JANTE,           // jantes et moyeux anodisés foncés
	ECRAN,           // verre du masque (reflet orangé)
	NB_MATIERES
};

struct V3 { float x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float longueur(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unitaire(V3 a) { const float l = longueur(a); return l > 1e-9f ? a * (1.0f / l) : V3{0, 1, 0}; }

struct Tri { V3 p[3]; V3 n[3]; Matiere m; float ao[3]; uint8_t pal = 255; };   // pal : couleur lue dans un fichier (255 = celle de la matière)   // n : normale à chaque sommet (ombrage lisse), ao : lumière ambiante reçue (0..1)

constexpr int MAX_TRIS = 60000;

// Couleur de base des matières fixes (r, g, b de 0 à 1) ; EQUIPE et EQUIPE_FONCE viennent du pilote
inline void couleurMatiere(Matiere m, float equipe[3], float out[3])
{
	static const float fixe[NB_MATIERES][3] = {
		{1, 1, 1}, {1, 1, 1}, {1, 1, 1},
		{0.09f, 0.09f, 0.09f},   // pneu
		{0.22f, 0.22f, 0.24f},   // cadre
		{0.62f, 0.63f, 0.66f},   // métal
		{0.93f, 0.93f, 0.92f},   // blanc
		{0.13f, 0.13f, 0.14f},   // sombre
		{0.05f, 0.07f, 0.10f},   // masque
		{0.07f, 0.07f, 0.08f},   // jante
		{0.85f, 0.45f, 0.10f},   // écran du masque
	};
	if (m == EQUIPE) { for (int c = 0; c < 3; ++c) out[c] = equipe[c]; return; }
	if (m == EQUIPE_FONCE) { for (int c = 0; c < 3; ++c) out[c] = 0.07f + 0.12f * equipe[c]; return; }   // pantalon presque noir
	if (m == EQUIPE2) {   // rappel : blanc sur une couleur foncée, noir sur une couleur claire
		const float l = 0.30f * equipe[0] + 0.59f * equipe[1] + 0.11f * equipe[2];
		for (int c = 0; c < 3; ++c) out[c] = l > 0.62f ? 0.12f : 0.94f;
		return;
	}
	for (int c = 0; c < 3; ++c) out[c] = fixe[m][c];
}

class Modele
{
public:
	Modele() { construire(); occlusion(); }
	int nb() const { return m_n; }
	const float* palette(int i) const { return m_pal[i]; }
	// Moto lue dans un fichier « MXBRT-MOTO 1 » (repère du modèle, mètres), plus notre pilote posé dessus.
	// Les couleurs rouges saturées deviennent la couleur de l'équipe. Faux si le fichier est absent ou abîmé.
	bool charger(const char* chemin, V3 decalagePilote)
	{
		FILE* f = std::fopen(chemin, "r");
		if (!f) return false;
		char l[160];
		if (!std::fgets(l, sizeof(l), f) || std::strncmp(l, "MXBRT-MOTO 1", 12)) { std::fclose(f); return false; }
		std::vector<V3> v(200000); int nv = 0;
		m_n = 0; m_haut = 0.0f; m_nPal = 0;
		Matiere matPal[32] = {};
		const bool propres = std::strstr(l, "couleurs") != nullptr;   // « MXBRT-MOTO 1 couleurs » : garder les couleurs du fichier
		while (std::fgets(l, sizeof(l), f)) {
			if (l[0] == 'm') {
				int i; float r, g, b;
				if (std::sscanf(l + 1, "%d %f %f %f", &i, &r, &g, &b) == 4 && i >= 0 && i < 32) {
					m_pal[i][0] = r; m_pal[i][1] = g; m_pal[i][2] = b; m_nPal = std::max(m_nPal, i + 1);
					const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), lum = 0.30f * r + 0.59f * g + 0.11f * b;
					matPal[i] = (!propres && r > 0.6f && g < 0.35f && b < 0.35f) ? EQUIPE : (mx - mn < 0.12f && lum > 0.85f) ? BLANC : (mx - mn < 0.15f && lum > 0.45f) ? METAL : lum < 0.25f ? SOMBRE : CADRE;
				}
			} else if (l[0] == 'v' && nv < 200000) {
				V3 p; if (std::sscanf(l + 1, "%f %f %f", &p.x, &p.y, &p.z) == 3) v[nv++] = p;
			} else if (l[0] == 'f') {
				int m, a, b, c;
				if (std::sscanf(l + 1, "%d %d %d %d", &m, &a, &b, &c) == 4 && m >= 0 && m < 32 && a >= 0 && b >= 0 && c >= 0 && a < nv && b < nv && c < nv) {
					const int avant = m_n;
					tri3(v[a], v[b], v[c], matPal[m]);
					if (m_n > avant && matPal[m] != EQUIPE) m_t[m_n - 1].pal = static_cast<uint8_t>(m);
				}
			}
		}
		std::fclose(f);
		if (m_n < 100) { construire(); occlusion(); return false; }
		lisser();
		construirePilote(decalagePilote);
		occlusion();
		return true;
	}
	const Tri& tri(int i) const { return m_t[i]; }
	float hauteur() const { return m_haut; }

private:
	Tri m_t[MAX_TRIS];
	float m_pal[32][3] = {};
	int m_nPal = 0;
	// Normales lissées des triangles lus (mêmes sommets, angle < 45°)
	void lisser()
	{
		// regroupe les sommets identiques (même position, même matière) par tri des clés
		struct K { int x, y, z, m; int t, k; };
		std::vector<K> cle(static_cast<size_t>(m_n) * 3);
		int n = 0;
		for (int t = 0; t < m_n; ++t) for (int k = 0; k < 3; ++k) {
			const V3 p = m_t[t].p[k];
			cle[n++] = K{static_cast<int>(std::lround(p.x * 2000)), static_cast<int>(std::lround(p.y * 2000)), static_cast<int>(std::lround(p.z * 2000)), m_t[t].pal * 16 + m_t[t].m, t, k};
		}
		std::sort(cle.begin(), cle.begin() + n, [](const K& a, const K& b) { return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z != b.z ? a.z < b.z : a.m < b.m; });
		for (int i = 0; i < n;) {
			int j = i;
			while (j < n && cle[j].x == cle[i].x && cle[j].y == cle[i].y && cle[j].z == cle[i].z && cle[j].m == cle[i].m) ++j;
			for (int a = i; a < j; ++a) {
				const V3 fa = m_t[cle[a].t].n[cle[a].k];
				V3 s{0, 0, 0};
				for (int b = i; b < j; ++b) { const V3 fb = m_t[cle[b].t].n[cle[b].k]; if (dot(fa, fb) > 0.70f) s = s + fb; }
				m_t[cle[a].t].ao[cle[a].k] = 1.0f;
				m_lisse[cle[a].t * 3 + cle[a].k] = unitaire(s);
			}
			i = j;
		}
		for (int t = 0; t < m_n; ++t) for (int k = 0; k < 3; ++k) m_t[t].n[k] = m_lisse[t * 3 + k];
	}
	V3 m_lisse[MAX_TRIS * 3];
	int m_n = 0;
	float m_haut = 0.0f;

	void tri3(V3 a, V3 b, V3 c, Matiere m, const V3* na = nullptr, const V3* nb = nullptr, const V3* nc = nullptr)
	{
		if (m_n >= MAX_TRIS) return;
		const V3 n = cross(b - a, c - a);
		if (longueur(n) < 1e-10f) return;
		const V3 f = unitaire(n);
		m_t[m_n++] = Tri{{a, b, c}, {na ? unitaire(*na) : f, nb ? unitaire(*nb) : f, nc ? unitaire(*nc) : f}, m, {1, 1, 1}, 255};
		m_haut = std::max({m_haut, a.y, b.y, c.y});
	}
	void quad(V3 a, V3 b, V3 c, V3 d, Matiere m) { tri3(a, b, c, m); tri3(a, c, d, m); }
	// Quad lisse : une normale par sommet
	void quadN(V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, Matiere m) { tri3(a, b, c, m, &na, &nb, &nc); tri3(a, c, d, m, &na, &nc, &nd); }

	// Repère autour d'un axe (pour cylindres et boîtes orientées)
	static void repere(V3 axe, V3& u, V3& v)
	{
		const V3 a = unitaire(axe);
		const V3 r = std::fabs(a.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0};
		u = unitaire(cross(a, r)); v = cross(a, u);
	}
	// Cylindre (ou tronc de cône) de a vers b, rayons ra et rb, n côtés, bouts fermés
	void cylindre(V3 a, V3 b, float ra, float rb, int n, Matiere m, bool bouts = true)
	{
		V3 u, v; repere(b - a, u, v);
		const float pi2 = 6.2831853f;
		for (int i = 0; i < n; ++i) {
			const float t0 = pi2 * i / n, t1 = pi2 * (i + 1) / n;
			const V3 d0 = u * std::cos(t0) + v * std::sin(t0), d1 = u * std::cos(t1) + v * std::sin(t1);
			quadN(a + d0 * ra, a + d1 * ra, b + d1 * rb, b + d0 * rb, d0, d1, d1, d0, m);
			if (bouts) { tri3(a, a + d1 * ra, a + d0 * ra, m); tri3(b, b + d0 * rb, b + d1 * rb, m); }
		}
	}
	// Boîte : centre, demi-tailles le long des axes x (largeur), y (hauteur) et z (longueur) penchée de « tangage » (rad)
	void boite(V3 c, float lx, float ly, float lz, Matiere m, float tangage = 0.0f, float bas = 1.0f)
	{
		const float cs = std::cos(tangage), sn = std::sin(tangage);
		auto P = [&](float x, float y, float z) {
			if (y < 0) x *= bas;   // bas plus étroit (formes en coin)
			const float yy = y * cs + z * sn, zz = -y * sn + z * cs;
			return V3{c.x + x, c.y + yy, c.z + zz};
		};
		const V3 p[8] = {P(-lx, -ly, -lz), P(lx, -ly, -lz), P(lx, ly, -lz), P(-lx, ly, -lz),
		                 P(-lx, -ly, lz), P(lx, -ly, lz), P(lx, ly, lz), P(-lx, ly, lz)};
		quad(p[0], p[3], p[2], p[1], m); quad(p[4], p[5], p[6], p[7], m);   // arrière, avant
		quad(p[0], p[4], p[7], p[3], m); quad(p[1], p[2], p[6], p[5], m);   // gauche, droite
		quad(p[3], p[7], p[6], p[2], m); quad(p[0], p[1], p[5], p[4], m);   // dessus, dessous
	}
	// Ellipsoïde
	void ellipsoide(V3 c, float rx, float ry, float rz, int nl, int nm, Matiere m)
	{
		auto P = [&](int i, int j) {
			const float th = 3.1415927f * i / nl, ph = 6.2831853f * j / nm;
			return V3{c.x + rx * std::sin(th) * std::cos(ph), c.y + ry * std::cos(th), c.z + rz * std::sin(th) * std::sin(ph)};
		};
		auto N = [&](int i, int j) { const V3 q = P(i, j) - c; return V3{q.x / (rx * rx), q.y / (ry * ry), q.z / (rz * rz)}; };
		for (int i = 0; i < nl; ++i)
			for (int j = 0; j < nm; ++j) quadN(P(i, j), P(i, j + 1), P(i + 1, j + 1), P(i + 1, j), N(i, j), N(i, j + 1), N(i + 1, j + 1), N(i + 1, j), m);
	}
	// Ellipsoïde allongé de a vers b (rayons r1 sur le côté x, r2 dans l'autre sens)
	void ellipsoideAxe(V3 a, V3 b, float r1, float r2, int nl, int nm, Matiere m)
	{
		const V3 c = (a + b) * 0.5f, ax = (b - a) * 0.5f;
		const float L = longueur(ax);
		const V3 w = unitaire(ax);
		V3 u = unitaire(cross(w, V3{0, 0, 1}));
		if (longueur(cross(w, V3{0, 0, 1})) < 1e-3f) u = V3{1, 0, 0};
		if (u.x < 0) u = u * -1.0f;
		const V3 v = cross(w, u);
		auto P = [&](int i, int j, V3& n) {
			const float th = 3.1415927f * i / nl, ph = 6.2831853f * j / nm;
			const float cw = std::cos(th), sw = std::sin(th), cu = std::cos(ph), sv = std::sin(ph);
			n = w * (cw / L) + u * (sw * cu / r1) + v * (sw * sv / r2);
			return c + w * (L * cw) + u * (r1 * sw * cu) + v * (r2 * sw * sv);
		};
		for (int i = 0; i < nl; ++i)
			for (int j = 0; j < nm; ++j) {
				V3 n0, n1, n2, n3;
				const V3 p0 = P(i, j, n0), p1 = P(i, j + 1, n1), p2 = P(i + 1, j + 1, n2), p3 = P(i + 1, j, n3);
				quadN(p0, p1, p2, p3, n0, n1, n2, n3, m);
			}
	}
	// Roue : pneu (bande + flancs), jante, moyeu
	void roue(float z, float r, float largeur, float yc)
	{
		const int n = 30;
		const float rj = r * 0.70f, pi2 = 6.2831853f, w = largeur / 2.0f;
		for (int i = 0; i < n; ++i) {
			const float t0 = pi2 * i / n, t1 = pi2 * (i + 1) / n;
			auto Q = [&](float t, float rr, float x) { return V3{x, yc + rr * std::sin(t), z + rr * std::cos(t)}; };
			auto R = [&](float t, float x) { return V3{x, std::sin(t), std::cos(t)}; };   // normales du pneu (bombé)
			quadN(Q(t0, r, -w), Q(t1, r, -w), Q(t1, r, w), Q(t0, r, w), R(t0, -0.5f), R(t1, -0.5f), R(t1, 0.5f), R(t0, 0.5f), PNEU);   // bande
			for (int k = 0; k < 2; ++k) {   // crampons
				const float tc = t0 + (t1 - t0) * (0.25f + 0.5f * k), xk = (k ? 0.45f : -0.45f) * w * ((i % 2) ? 1.0f : -1.0f);
				const V3 c0{xk, yc + (r + 0.008f) * std::sin(tc), z + (r + 0.008f) * std::cos(tc)};
				const V3 rad{0, std::sin(tc), std::cos(tc)}, tan{0, std::cos(tc), -std::sin(tc)};
				const V3 a0 = c0 + tan * 0.018f + V3{0.016f, 0, 0}, a1 = c0 - tan * 0.018f + V3{0.016f, 0, 0}, a2 = c0 - tan * 0.018f - V3{0.016f, 0, 0}, a3 = c0 + tan * 0.018f - V3{0.016f, 0, 0};
				quadN(a0, a1, a2, a3, rad, rad, rad, rad, PNEU);
			}
			quadN(Q(t0, rj, -w * 0.8f), Q(t1, rj, -w * 0.8f), Q(t1, r, -w), Q(t0, r, -w), R(t0, -2.0f), R(t1, -2.0f), R(t1, -0.6f), R(t0, -0.6f), PNEU);   // flancs
			quadN(Q(t0, r, w), Q(t1, r, w), Q(t1, rj, w * 0.8f), Q(t0, rj, w * 0.8f), R(t0, 0.6f), R(t1, 0.6f), R(t1, 2.0f), R(t0, 2.0f), PNEU);
			quad(Q(t0, rj * 0.96f, -w * 0.5f), Q(t1, rj * 0.96f, -w * 0.5f), Q(t1, rj, -w * 0.8f), Q(t0, rj, -w * 0.8f), JANTE);   // jante
			quad(Q(t0, rj, w * 0.8f), Q(t1, rj, w * 0.8f), Q(t1, rj * 0.96f, w * 0.5f), Q(t0, rj * 0.96f, w * 0.5f), JANTE);
		}
		// rayons : quelques fines barres, et le moyeu
		for (int i = 0; i < 32; ++i) {   // 32 rayons croisés
			const float t = pi2 * i / 32, t2 = t + (i % 2 ? 0.35f : -0.35f);
			const float cx = (i % 2 ? 0.45f : -0.45f) * w;
			cylindre(V3{cx, yc + 0.045f * std::sin(t2), z + 0.045f * std::cos(t2)}, V3{cx * 0.6f, yc + rj * 0.95f * std::sin(t), z + rj * 0.95f * std::cos(t)}, 0.0035f, 0.0035f, 3, METAL, false);
		}
		cylindre(V3{-w * 0.75f, yc, z}, V3{w * 0.75f, yc, z}, 0.055f, 0.055f, 10, JANTE);
	}

	// Section d'une forme lissée : centre, demi-largeur (x) et demi-hauteur (perpendiculaire à l'axe, dans le plan y-z)
	struct Sec { V3 c; float w, h; };
	// Forme lissée qui passe par les sections (superellipses d'exposant e : 2 = ovale, 4 = presque carré)
	void loft(const Sec* s, int ns, int n, float e, Matiere m, bool bouts = true, float x0 = 0.0f)
	{
		constexpr int NMAX = 24, SMAX = 12;
		if (ns < 2 || ns > SMAX || n > NMAX) return;
		V3 P[SMAX][NMAX + 1];
		for (int i = 0; i < ns; ++i) {
			const V3 T = unitaire(s[std::min(i + 1, ns - 1)].c - s[std::max(i - 1, 0)].c);
			const V3 X{1, 0, 0};
			const V3 H = unitaire(cross(T, X));
			const V3 Hv = H.y < 0 ? H * -1.0f : H;
			for (int j = 0; j <= n; ++j) {
				const float t = 6.2831853f * j / n, ct = std::cos(t), st = std::sin(t);
				const float px = (ct < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(ct), 2.0f / e) * s[i].w;
				const float py = (st < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(st), 2.0f / e) * s[i].h;
				P[i][j] = s[i].c + X * (px + x0) + Hv * py;
			}
		}
		for (int i = 0; i + 1 < ns; ++i)
			for (int j = 0; j < n; ++j) {
				auto N = [&](int a, int b) {
					const V3 du = P[std::min(a + 1, ns - 1)][b] - P[std::max(a - 1, 0)][b];
					const V3 dv = P[a][(b + 1) % n] - P[a][(b + n - 1) % n];
					return cross(dv, du);
				};
				quadN(P[i][j], P[i][j + 1], P[i + 1][j + 1], P[i + 1][j], N(i, j), N(i, j + 1), N(i + 1, j + 1), N(i + 1, j), m);
			}
		if (bouts)
			for (int k = 0; k < 2; ++k) {
				const int i = k ? ns - 1 : 0;
				const V3 c = s[i].c + V3{x0, 0, 0};
				for (int j = 0; j < n; ++j) { if (k) tri3(c, P[i][j], P[i][j + 1], m); else tri3(c, P[i][j + 1], P[i][j], m); }
			}
	}
	// Disque plat (frein)
	void disque(V3 c, float r, float x, Matiere m)
	{
		const int n = 16;
		for (int i = 0; i < n; ++i) {
			const float a = 6.2831853f * i / n, b = 6.2831853f * (i + 1) / n;
			tri3(V3{c.x + x, c.y, c.z}, V3{c.x + x, c.y + r * std::sin(a), c.z + r * std::cos(a)}, V3{c.x + x, c.y + r * std::sin(b), c.z + r * std::cos(b)}, m);
		}
	}

	void construire() { m_n = 0; m_haut = 0.0f; construireMoto(); construirePilote(V3{0, 0, 0}); }
	void construireMoto()
	{
		// ===== La moto (empattement 1,48 m, roues 21" et 19") =====
		const float zr = -0.72f, zf = 0.76f, rr = 0.335f, rf = 0.355f;
		roue(zr, rr, 0.13f, rr);
		roue(zf, rf, 0.09f, rf);
		disque(V3{0, rf, zf}, 0.13f, -0.050f, METAL);
		disque(V3{0, rr, zr}, 0.11f, -0.075f, METAL);
		// fourche (chasse 27°), protections de fourche, tés
		const V3 tetHaut{0, 1.02f, 0.51f};
		for (int s = -1; s <= 1; s += 2) {   // fourche inversée : gros tubes en haut, plongeurs en bas
			const V3 axe{0.080f * s, rf, zf}, haut{0.080f * s, tetHaut.y + 0.02f, tetHaut.z - 0.01f};
			cylindre(axe + V3{0, -0.02f, 0.01f}, axe + (haut - axe) * 0.52f, 0.026f, 0.026f, 10, METAL);   // plongeur
			cylindre(axe + (haut - axe) * 0.45f, haut, 0.040f, 0.040f, 12, SOMBRE);                       // fourreau
			const V3 g0 = axe + (haut - axe) * 0.06f + V3{0.014f * s, 0, 0.022f}, g1 = axe + (haut - axe) * 0.40f + V3{0.014f * s, 0, 0.022f};
			const Sec pf[3] = {{g0, 0.018f, 0.030f}, {(g0 + g1) * 0.5f, 0.020f, 0.036f}, {g1, 0.016f, 0.030f}};
			loft(pf, 3, 10, 3.0f, EQUIPE2);                                                                // protection
			boite(V3{0.080f * s, rf + 0.02f, zf - 0.035f}, 0.02f, 0.03f, 0.035f, SOMBRE);                  // pied de fourche
			boite(V3{-0.06f, rf + 0.10f, zf - 0.05f}, 0.012f, 0.04f, 0.03f, METAL);                        // étrier
		}
		boite(V3{0, 0.92f, 0.56f}, 0.11f, 0.02f, 0.045f, METAL, -0.47f);
		boite(V3{0, 1.02f, 0.51f}, 0.11f, 0.02f, 0.045f, METAL, -0.47f);
		// guidon, poignées, protège-mains
		cylindre(V3{-0.415f, 1.09f, 0.45f}, V3{0.415f, 1.09f, 0.45f}, 0.013f, 0.013f, 8, METAL);
		for (int s = -1; s <= 1; s += 2) {
			cylindre(V3{0.30f * s, 1.09f, 0.45f}, V3{0.415f * s, 1.09f, 0.45f}, 0.020f, 0.020f, 8, SOMBRE);
			const Sec pm[3] = {{V3{0.27f * s, 1.10f, 0.50f}, 0.012f, 0.035f}, {V3{0.36f * s, 1.11f, 0.52f}, 0.012f, 0.045f}, {V3{0.42f * s, 1.10f, 0.47f}, 0.010f, 0.030f}};
			loft(pm, 3, 8, 3.0f, EQUIPE2);
			cylindre(V3{0.05f * s, 1.03f, 0.50f}, V3{0.05f * s, 1.09f, 0.46f}, 0.015f, 0.015f, 6, METAL);
		}
		// garde-boue avant (sous le té) et plaque avant
		{
			const Sec gb[5] = {{V3{0, 0.865f, 0.46f}, 0.070f, 0.022f}, {V3{0, 0.88f, 0.62f}, 0.080f, 0.026f}, {V3{0, 0.875f, 0.80f}, 0.080f, 0.024f},
			                   {V3{0, 0.855f, 0.96f}, 0.070f, 0.018f}, {V3{0, 0.815f, 1.10f}, 0.050f, 0.010f}};
			loft(gb, 5, 14, 3.0f, EQUIPE);
			const Sec pl[4] = {{V3{0, 0.84f, 0.67f}, 0.06f, 0.012f}, {V3{0, 0.90f, 0.645f}, 0.13f, 0.014f}, {V3{0, 1.00f, 0.60f}, 0.135f, 0.014f}, {V3{0, 1.08f, 0.565f}, 0.09f, 0.012f}};
			loft(pl, 4, 14, 4.0f, BLANC);
		}
		// cadre, moteur, radiateurs, bras oscillant, amortisseur, chaîne
		cylindre(V3{0, 0.95f, 0.50f}, V3{0, 0.46f, 0.22f}, 0.030f, 0.030f, 8, CADRE);
		for (int s = -1; s <= 1; s += 2) {   // cadre périmétrique : deux longerons plats de la colonne de direction au pivot
			const Sec lo[4] = {{V3{0.045f * s, 0.95f, 0.47f}, 0.020f, 0.045f}, {V3{0.085f * s, 0.86f, 0.24f}, 0.022f, 0.055f},
			                   {V3{0.095f * s, 0.74f, 0.02f}, 0.022f, 0.060f}, {V3{0.090f * s, 0.52f, -0.10f}, 0.022f, 0.055f}};
			loft(lo, 4, 10, 5.0f, METAL);
		}
		{
			const Sec mo[4] = {{V3{0, 0.47f, -0.16f}, 0.11f, 0.12f}, {V3{0, 0.47f, -0.02f}, 0.135f, 0.14f}, {V3{0, 0.48f, 0.12f}, 0.13f, 0.13f}, {V3{0, 0.50f, 0.22f}, 0.09f, 0.09f}};
			loft(mo, 4, 16, 4.0f, CADRE);                                                         // carter moteur
			const Sec cu[3] = {{V3{0, 0.56f, 0.02f}, 0.075f, 0.06f}, {V3{0, 0.64f, 0.06f}, 0.085f, 0.07f}, {V3{0, 0.70f, 0.08f}, 0.075f, 0.05f}};
			loft(cu, 3, 12, 4.0f, CADRE);                                                         // cylindre, culasse
			boite(V3{0.14f, 0.47f, 0.02f}, 0.012f, 0.080f, 0.10f, METAL);                        // couvercle d'embrayage
			for (int s = -1; s <= 1; s += 2) boite(V3{0.11f * s, 0.76f, 0.36f}, 0.035f, 0.13f, 0.07f, SOMBRE, 0.25f);   // radiateurs
		}
		for (int s = -1; s <= 1; s += 2) {
			const Sec bo[3] = {{V3{0.075f * s, 0.44f, -0.10f}, 0.020f, 0.040f}, {V3{0.080f * s, 0.39f, -0.42f}, 0.022f, 0.034f}, {V3{0.080f * s, rr, zr + 0.02f}, 0.018f, 0.026f}};
			loft(bo, 3, 10, 3.0f, METAL);
		}
		cylindre(V3{0, 0.46f, -0.18f}, V3{0, 0.82f, -0.12f}, 0.036f, 0.036f, 10, METAL);
		cylindre(V3{0, 0.62f, -0.165f}, V3{0, 0.80f, -0.125f}, 0.05f, 0.05f, 10, EQUIPE2, false);   // ressort
		cylindre(V3{-0.10f, 0.40f, 0.10f}, V3{-0.10f, rr, zr}, 0.010f, 0.010f, 4, SOMBRE, false);    // chaîne
		// échappement (à droite)
		cylindre(V3{0.03f, 0.66f, 0.16f}, V3{0.11f, 0.62f, 0.00f}, 0.022f, 0.024f, 8, METAL);
		cylindre(V3{0.11f, 0.62f, 0.00f}, V3{0.125f, 0.68f, -0.20f}, 0.024f, 0.028f, 8, METAL);
		{
			const Sec ec[5] = {{V3{0.125f, 0.69f, -0.22f}, 0.030f, 0.030f}, {V3{0.135f, 0.74f, -0.40f}, 0.042f, 0.042f}, {V3{0.14f, 0.79f, -0.58f}, 0.042f, 0.042f},
			                   {V3{0.14f, 0.83f, -0.72f}, 0.036f, 0.036f}, {V3{0.14f, 0.845f, -0.78f}, 0.020f, 0.020f}};
			loft(ec, 5, 12, 2.0f, METAL);
		}
		// réservoir et ouïes de radiateur (une seule forme lisse), selle, garde-boue arrière et plaques latérales
		{
			const Sec ta[5] = {{V3{0, 0.935f, 0.00f}, 0.10f, 0.045f}, {V3{0, 0.93f, 0.14f}, 0.13f, 0.065f}, {V3{0, 0.91f, 0.28f}, 0.13f, 0.07f},
			                   {V3{0, 0.89f, 0.40f}, 0.10f, 0.06f}, {V3{0, 0.88f, 0.47f}, 0.06f, 0.04f}};
			loft(ta, 5, 16, 4.0f, EQUIPE);                                                             // réservoir (étroit)
			for (int s2 = -1; s2 <= 1; s2 += 2) {   // ouïes : grandes ailes plates et anguleuses, jusque devant la fourche
				const float sx = static_cast<float>(s2);
				const V3 A{0.12f * sx, 0.95f, 0.10f}, B{0.19f * sx, 0.93f, 0.40f}, C{0.20f * sx, 0.86f, 0.62f}, D{0.17f * sx, 0.62f, 0.56f}, E{0.14f * sx, 0.70f, 0.24f};
				const V3 o{0.025f * sx, 0, 0};
				auto face = [&](V3 p, V3 q, V3 r, Matiere m) { if (s2 > 0) tri3(p, q, r, m); else tri3(p, r, q, m); };
				face(A, B, E, EQUIPE); face(B, C, D, EQUIPE); face(B, D, E, EQUIPE);
				face(A + o, E + o, B + o, EQUIPE); face(B + o, D + o, C + o, EQUIPE); face(B + o, E + o, D + o, EQUIPE);
				face(A, A + o, B, EQUIPE); face(B, A + o, B + o, EQUIPE); face(B, B + o, C, EQUIPE); face(C, B + o, C + o, EQUIPE);
				face(C, C + o, D, EQUIPE); face(D, C + o, D + o, EQUIPE); face(D, D + o, E, EQUIPE); face(E, D + o, E + o, EQUIPE);
				// bande de déco sur l'ouïe (rappel), en diagonale
				const V3 o2 = o * 1.15f + V3{0.002f * sx, 0, 0};
				const V3 d0 = E * 0.62f + B * 0.38f + o2, d1 = D * 0.62f + C * 0.38f + o2, d2 = D * 0.42f + C * 0.58f + o2, d3 = E * 0.42f + B * 0.58f + o2;
				if (s2 > 0) quad(d0, d1, d2, d3, EQUIPE2); else quad(d0, d3, d2, d1, EQUIPE2);
			}
			const Sec ar[6] = {{V3{0, 1.03f, -1.08f}, 0.035f, 0.008f}, {V3{0, 1.00f, -0.90f}, 0.10f, 0.020f}, {V3{0, 0.96f, -0.70f}, 0.13f, 0.05f},
			                   {V3{0, 0.90f, -0.50f}, 0.15f, 0.10f}, {V3{0, 0.87f, -0.28f}, 0.14f, 0.11f}, {V3{0, 0.88f, -0.06f}, 0.12f, 0.07f}};
			loft(ar, 6, 18, 5.0f, EQUIPE);                                                             // garde-boue arrière et plaques latérales d'une pièce
			for (int s2 = -1; s2 <= 1; s2 += 2) {   // zone numéro sur la plaque latérale
				const Sec pn[3] = {{V3{0.0f, 0.88f, -0.56f}, 0.005f, 0.06f}, {V3{0.0f, 0.85f, -0.42f}, 0.005f, 0.10f}, {V3{0.0f, 0.82f, -0.28f}, 0.005f, 0.075f}};
				loft(pn, 3, 8, 4.0f, BLANC, true, 0.153f * s2);
			}
			boite(V3{0, 0.74f, -0.30f}, 0.10f, 0.07f, 0.13f, SOMBRE);                                // boîte à air
			const Sec se[5] = {{V3{0, 1.015f, -0.74f}, 0.07f, 0.016f}, {V3{0, 1.000f, -0.52f}, 0.10f, 0.032f}, {V3{0, 0.990f, -0.20f}, 0.11f, 0.038f},
			                   {V3{0, 0.985f, 0.05f}, 0.095f, 0.034f}, {V3{0, 0.99f, 0.26f}, 0.055f, 0.020f}};
			loft(se, 5, 16, 3.5f, SOMBRE);
		}
		cylindre(V3{-0.21f, 0.40f, -0.02f}, V3{0.21f, 0.40f, -0.02f}, 0.013f, 0.013f, 6, METAL);   // repose-pieds

	}
	// Le pilote, décalé de « d » (pour une moto chargée d'un fichier)
	void construirePilote(V3 d)
	{
		const int debut = m_n;
		construirePiloteIci();
		for (int i = debut; i < m_n; ++i) for (V3& p : m_t[i].p) p = p + d;
	}
	void construirePiloteIci()
	{
		// ===== Le pilote, debout en position d'attaque =====
		for (int s = -1; s <= 1; s += 2) {
			const float x = static_cast<float>(s);
			const V3 cheville{0.17f * x, 0.48f, -0.04f}, genou{0.17f * x, 0.80f, 0.17f}, hanche{0.115f * x, 1.07f, -0.21f};
			// botte : pied et tige, avec boucles
			const Sec pd[4] = {{V3{0.17f * x, 0.44f, -0.10f}, 0.045f, 0.040f}, {V3{0.17f * x, 0.44f, 0.00f}, 0.050f, 0.040f}, {V3{0.17f * x, 0.43f, 0.08f}, 0.045f, 0.030f}, {V3{0.17f * x, 0.42f, 0.13f}, 0.030f, 0.018f}};
			loft(pd, 4, 12, 3.0f, BLANC);
			cylindre(cheville, cheville + (genou - cheville) * 0.70f, 0.062f, 0.070f, 12, BLANC);
			for (int b = 1; b <= 3; ++b) { const V3 q = cheville + (genou - cheville) * (0.15f * b); cylindre(q - V3{0, 0.008f, 0}, q + V3{0, 0.008f, 0}, 0.068f + 0.002f * b, 0.068f + 0.002f * b, 12, SOMBRE, false); }
			// genou (genouillère) et cuisse
			ellipsoideAxe(cheville + (genou - cheville) * 0.66f, genou + (hanche - genou) * 0.15f, 0.072f, 0.072f, 6, 10, EQUIPE_FONCE);
			ellipsoideAxe(genou, hanche, 0.088f, 0.095f, 8, 12, EQUIPE_FONCE);
			ellipsoideAxe(genou + (hanche - genou) * 0.25f + V3{0.045f * x, 0.01f, 0}, genou + (hanche - genou) * 0.80f + V3{0.050f * x, 0.01f, 0}, 0.050f, 0.075f, 5, 8, EQUIPE);   // panneau du pantalon
			ellipsoide(genou + V3{0.01f * x, 0.0f, 0.04f}, 0.07f, 0.07f, 0.05f, 5, 8, EQUIPE2);
			// bras : épaule, coude, main sur la poignée
			const V3 epaule{0.21f * x, 1.46f, 0.02f}, coude{0.34f * x, 1.28f, 0.21f}, main{0.35f * x, 1.10f, 0.45f};
			ellipsoideAxe(epaule, coude, 0.062f, 0.062f, 6, 10, EQUIPE);
			ellipsoideAxe(coude, main - (main - coude) * 0.12f, 0.052f, 0.052f, 6, 10, EQUIPE);
			ellipsoide(coude, 0.058f, 0.058f, 0.058f, 4, 8, EQUIPE2);                                   // coudière
			ellipsoideAxe(coude + (main - coude) * 0.55f, coude + (main - coude) * 0.72f, 0.056f, 0.056f, 4, 8, EQUIPE2);   // poignet du maillot
			ellipsoideAxe(main - (main - coude) * 0.20f, main + V3{0, 0, 0.02f}, 0.042f, 0.040f, 5, 8, SOMBRE);   // gant
		}
		// bassin, buste (maillot), épaules, numéro dans le dos, cou
		ellipsoide(V3{0, 1.08f, -0.23f}, 0.17f, 0.11f, 0.15f, 6, 12, EQUIPE_FONCE);
		{
			const Sec bu[6] = {{V3{0, 1.06f, -0.25f}, 0.150f, 0.11f}, {V3{0, 1.14f, -0.20f}, 0.165f, 0.13f}, {V3{0, 1.25f, -0.13f}, 0.185f, 0.14f},
			                   {V3{0, 1.36f, -0.05f}, 0.205f, 0.135f}, {V3{0, 1.45f, 0.02f}, 0.200f, 0.115f}, {V3{0, 1.51f, 0.07f}, 0.11f, 0.07f}};
			loft(bu, 6, 18, 2.6f, EQUIPE);
			const Sec ce[3] = {{V3{0, 1.15f, -0.19f}, 0.168f, 0.132f}, {V3{0, 1.19f, -0.17f}, 0.174f, 0.137f}, {V3{0, 1.23f, -0.145f}, 0.181f, 0.140f}};
			loft(ce, 3, 18, 2.6f, EQUIPE2, false);                                                     // bande du maillot
		}
		{
			const Sec nd[2] = {{V3{0, 1.24f, -0.235f}, 0.085f, 0.006f}, {V3{0, 1.38f, -0.155f}, 0.090f, 0.006f}};
			loft(nd, 2, 8, 6.0f, BLANC);
		}
		cylindre(V3{0, 1.49f, 0.05f}, V3{0, 1.58f, 0.10f}, 0.055f, 0.055f, 10, SOMBRE, false);
		{   // minerve (protection du cou), sur les épaules
			const Sec mi[2] = {{V3{0, 1.50f, 0.04f}, 0.135f, 0.095f}, {V3{0, 1.545f, 0.06f}, 0.115f, 0.085f}};
			loft(mi, 2, 16, 2.4f, SOMBRE, false);
		}
		// casque : coque allongée, mentonnière en pointe, visière, masque et son élastique
		{
			const Sec ca[6] = {{V3{0, 1.64f, -0.03f}, 0.08f, 0.08f}, {V3{0, 1.665f, 0.03f}, 0.125f, 0.125f}, {V3{0, 1.67f, 0.12f}, 0.140f, 0.140f},
			                   {V3{0, 1.66f, 0.21f}, 0.130f, 0.125f}, {V3{0, 1.62f, 0.28f}, 0.095f, 0.095f}, {V3{0, 1.57f, 0.33f}, 0.040f, 0.045f}};
			loft(ca, 6, 18, 2.2f, EQUIPE2);
			const Sec bd[4] = {{V3{0, 1.70f, -0.03f}, 0.045f, 0.010f}, {V3{0, 1.79f, 0.05f}, 0.050f, 0.012f}, {V3{0, 1.813f, 0.13f}, 0.050f, 0.012f}, {V3{0, 1.79f, 0.22f}, 0.045f, 0.010f}};
			loft(bd, 4, 8, 3.0f, EQUIPE);                                                              // bande sur le casque
			const Sec vi[3] = {{V3{0, 1.785f, 0.16f}, 0.09f, 0.012f}, {V3{0, 1.728f, 0.28f}, 0.125f, 0.012f}, {V3{0, 1.700f, 0.39f}, 0.11f, 0.008f}};
			loft(vi, 3, 10, 4.0f, EQUIPE);                                                             // visière
			const Sec ma[2] = {{V3{0, 1.665f, 0.255f}, 0.110f, 0.036f}, {V3{0, 1.665f, 0.300f}, 0.104f, 0.033f}};
			loft(ma, 2, 14, 4.0f, SOMBRE);                                                             // monture du masque
			const Sec ec2[2] = {{V3{0, 1.665f, 0.300f}, 0.094f, 0.026f}, {V3{0, 1.665f, 0.312f}, 0.090f, 0.024f}};
			loft(ec2, 2, 14, 4.0f, ECRAN);                                                             // écran
		}
	}
	// Occlusion ambiante cuite une fois : les creux (sous la selle, entre les jambes, au fond des roues) reçoivent moins de lumière.
	void occlusion()
	{
		constexpr float PAS = 0.02f;
		constexpr int NX = 60, NY = 100, NZ = 120;   // 1,2 x 2,0 x 2,4 m
		const V3 o{-0.60f, -0.05f, -1.20f};
		std::vector<uint8_t> grille(static_cast<size_t>(NX) * NY * NZ, 0);
		auto G = [&](int x, int y, int z) -> uint8_t& { return grille[(static_cast<size_t>(x) * NY + y) * NZ + z]; };
		auto cellule = [&](V3 p, int& x, int& y, int& z) {
			x = static_cast<int>((p.x - o.x) / PAS); y = static_cast<int>((p.y - o.y) / PAS); z = static_cast<int>((p.z - o.z) / PAS);
			return x >= 0 && x < NX && y >= 0 && y < NY && z >= 0 && z < NZ;
		};
		for (int t = 0; t < m_n; ++t) {
			const Tri& q = m_t[t];
			const float l = std::max({longueur(q.p[1] - q.p[0]), longueur(q.p[2] - q.p[0]), longueur(q.p[2] - q.p[1])});
			const int k = std::max(1, static_cast<int>(l / (PAS * 0.7f)));
			for (int i = 0; i <= k; ++i)
				for (int j = 0; i + j <= k; ++j) {
					const float a = static_cast<float>(i) / k, b = static_cast<float>(j) / k;
					const V3 p = q.p[0] + (q.p[1] - q.p[0]) * a + (q.p[2] - q.p[0]) * b;
					int x, y, z; if (cellule(p, x, y, z)) G(x, y, z) = 1;
				}
		}
		V3 dir[20];
		for (int i = 0; i < 20; ++i) {
			const float yy = 1.0f - 2.0f * (i + 0.5f) / 20.0f, r = std::sqrt(std::max(0.0f, 1.0f - yy * yy)), ph = 2.39996f * i;
			dir[i] = V3{r * std::cos(ph), yy, r * std::sin(ph)};
		}
		for (int t = 0; t < m_n; ++t)
			for (int v = 0; v < 3; ++v) {
				Tri& q = m_t[t];
				float vu = 0.0f, tot = 0.0f;
				for (const V3& d0 : dir) {
					V3 d = d0; float c = dot(d, q.n[v]);
					if (std::fabs(c) < 0.05f) continue;
					if (c < 0) { d = d * -1.0f; c = -c; }
					tot += c;
					bool bloque = false;
					for (float st = 2.5f * PAS; st < 0.40f && !bloque; st += PAS) {
						const V3 p = q.p[v] + d * st;
						if (p.y < 0.0f) { bloque = true; break; }
						int x, y, z; if (cellule(p, x, y, z) && G(x, y, z)) bloque = true;
					}
					if (!bloque) vu += c;
				}
				q.ao[v] = tot > 0.0f ? std::clamp(0.25f + 0.75f * vu / tot, 0.25f, 1.0f) : 1.0f;
			}
	}
};

// Place un point du modèle dans le monde : penché de « lean » (rad, + = à droite) autour de l'axe au sol,
// tourné dans le sens (dx, dz) (repère de la télémétrie : x à droite de la direction (0, 1), y en haut), posé en (x, y, z).
struct Pose
{
	float x = 0, y = 0, z = 0, dx = 0, dz = 1, lean = 0, echelle = 1;
	V3 monde(V3 p) const
	{
		const float c = std::cos(lean), s = std::sin(lean);
		const float px = p.x * c + p.y * s, py = -p.x * s + p.y * c;   // penché vers la droite quand lean > 0
		float hx = dx, hz = dz; const float nh = std::sqrt(hx * hx + hz * hz); if (nh > 1e-4f) { hx /= nh; hz /= nh; } else { hx = 0; hz = 1; }
		const float lx = hz, lz = -hx;   // droite (même repère que l'ombre des fantômes)
		const float e = echelle;
		return V3{x + e * (lx * px + hx * p.z), y + e * py, z + e * (lz * px + hz * p.z)};
	}
	V3 normale(V3 n) const
	{
		Pose q = *this; q.x = q.y = q.z = 0; q.echelle = 1;
		return unitaire(q.monde(n));
	}
};

// Lumière : soleil haut + lumière du ciel + reflet (plastiques et métal brillants)
inline float eclairage(V3 n)
{
	const V3 soleil = unitaire(V3{0.35f, 0.85f, 0.40f});
	const float d = std::max(0.0f, dot(n, soleil));
	const float ciel = 0.5f + 0.5f * n.y;
	return 0.26f + 0.64f * d + 0.24f * ciel;
}
// Couleur finale d'un sommet : n (monde, tournée vers la caméra), v = direction du sommet vers la caméra
inline void teinte(Matiere m, float equipe[3], V3 n, V3 v, float out[3], float ao = 1.0f, const float* propre = nullptr)
{
	float base[3]; couleurMatiere(m, equipe, base);
	if (propre) for (int c = 0; c < 3; ++c) base[c] = propre[c];   // couleur lue dans le fichier
	const float L = eclairage(n) * (0.35f + 0.65f * ao);
	const V3 soleil = unitaire(V3{0.35f, 0.85f, 0.40f});
	const V3 h = unitaire(soleil + v);
	const float brillance = (m == METAL ? 0.55f : (m == EQUIPE || m == EQUIPE2 || m == BLANC) ? 0.30f : (m == VERRE || m == ECRAN) ? 0.8f : m == JANTE ? 0.25f : 0.06f) * ao;
	const float expo = m == METAL ? 24.0f : 40.0f;
	const float sp = brillance * std::pow(std::max(0.0f, dot(n, h)), expo);
	const float bord = 0.10f * std::pow(1.0f - std::max(0.0f, dot(n, v)), 3.0f);   // liseré clair sur les bords
	for (int c = 0; c < 3; ++c) out[c] = std::min(1.0f, base[c] * L + sp + bord);
}

} // namespace moto3d
