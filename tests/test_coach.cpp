// Test du prototype de coach : virages stables d'un tour à l'autre, et perte trouvée au bon virage.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../src/coach.h"
using namespace fantomes;
static int echecs = 0;
#define VERIFIER(c) do { if (!(c)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #c); ++echecs; } } while (0)

static const float PI2 = 6.2831853f, LIGNE = 0.4f;
static void centre(float f, float& x, float& z) { const float u = PI2 * f, r = 90.0f + 28.0f * std::sin(3 * u) + 14.0f * std::sin(5 * u + 1.0f); x = r * std::cos(u); z = r * std::sin(u); }
// Un tour : écart latéral (ligne de chaque tour), bruit, et une zone lente (frein trop tôt)
static coach::Enregistreur g_ce;
static float rouler(Trajet& tr, unsigned graine, float lentDe, float lentA, float lentPerte, float plafond = 0.0f)
{
	std::srand(graine);
	const int N = 6000; const float ph = (std::rand() % 1000) / 1000.0f, amp = 0.8f + (std::rand() % 100) / 100.0f;
	std::vector<float> X(N), Z(N);
	for (int i = 0; i < N; ++i) {
		const float f = (i + 0.5f) / N; float x, z, x2, z2; centre(f, x, z); centre(f + 1e-3f, x2, z2);
		float dx = x2 - x, dz = z2 - z; const float n = std::sqrt(dx * dx + dz * dz); dx /= n; dz /= n;
		const float o = amp * std::sin(PI2 * (7 * f + ph)) + 0.15f * ((std::rand() % 200) / 100.0f - 1.0f);
		X[i] = x + dz * o; Z[i] = z - dx * o;
	}
	float t = 0.0f; g_ce.vider();
	std::vector<float> V(N);
	for (int i = 0; i < N; ++i) {
		const float f = (i + 0.5f) / N, e = 0.004f;   // courbure de l'axe de la piste (sans le bruit)
		float x0, z0, x1, z1, x2, z2; centre(f - e, x0, z0); centre(f, x1, z1); centre(f + e, x2, z2);
		const float a1 = std::atan2(x1 - x0, z1 - z0), a2 = std::atan2(x2 - x1, z2 - z1);
		const float ds = std::sqrt((x2 - x1) * (x2 - x1) + (z2 - z1) * (z2 - z1));
		const float courbe = std::fabs(coach::ecartAngle(a2, a1)) / std::max(ds, 1e-3f);
		V[i] = std::clamp(std::sqrt(6.0f / std::max(courbe, 1e-3f)), 8.0f, 22.0f);
		if (f > lentDe && f < lentA) V[i] = plafond > 0.0f ? std::min(V[i], plafond) : V[i] * lentPerte;
	}
	for (int pass = 0; pass < 2; ++pass)   // freinage limité : la vitesse baisse au plus de 0,05 m/s par point
		for (int i = N - 1; i >= 0; --i) V[i] = std::min(V[i], V[(i + 1) % N] + 0.05f);
	for (int i = 0; i < N; ++i) {
		const int j = (i + 1) % N, k = (i + N - 1) % N;
		const float a1 = std::atan2(X[i] - X[k], Z[i] - Z[k]), a2 = std::atan2(X[j] - X[i], Z[j] - Z[i]);
		const float ds = std::sqrt((X[j] - X[i]) * (X[j] - X[i]) + (Z[j] - Z[i]) * (Z[j] - Z[i]));
		const float courbe = std::fabs(coach::ecartAngle(a2, a1)) / std::max(ds, 1e-3f);
		(void)courbe; const float v = V[i]; const float f = (i + 0.5f) / N;
		tr.enregistrer(std::fmod(f + LIGNE, 1.0f), X[i], 1.0f, Z[i], t);
		const float dv = V[(i + 1) % N] - v;
		g_ce.enregistrer(std::min(coach::NB - 1, static_cast<int>(f * coach::NB)), t, v, dv < -0.01f ? 0.8f : 0.0f, dv > 0.0f ? 1.0f : 0.3f);
		t += ds / v;
	}
	return t;
}
int main()
{
	// 3 tours de référence (comme la bibliothèque des fantômes), virages d'après leur moyenne
	static Trajet r[6]; const Trajet* pr[3]; const Trajet* pr2[3];
	float T = 0;
	for (int k = 0; k < 6; ++k) { r[k].fixerLigne(LIGNE); const float tt = rouler(r[k], 100 + k, 2, 2, 1); VERIFIER(r[k].finTour(tt, true)); if (k == 0) T = tt; }
	for (int k = 0; k < 3; ++k) { pr[k] = &r[k]; pr2[k] = &r[k + 3]; }
	const Trajet& ref = r[0];
	static coach::Virage v0[coach::MAX_VIRAGES]; const int n0 = coach::detecter(pr, 3, v0, coach::MAX_VIRAGES);
	std::printf("longueur %.0f m, %d virages :", ref.longueur(), n0);
	for (int k = 0; k < n0; ++k) std::printf(" %d(%.0f°%c)", v0[k].apex, v0[k].angle * 57.3f, v0[k].sens > 0 ? 'G' : 'D');
	std::printf("\n");
	VERIFIER(n0 >= 5 && n0 <= 12);
	// 3 autres tours : mêmes virages ; puis 20 groupes de 3 tours au hasard
	auto memes = [&](const Trajet* const* g) {
		static coach::Virage v[coach::MAX_VIRAGES]; const int n = coach::detecter(g, 3, v, coach::MAX_VIRAGES);
		bool ok = n == n0;
		for (int k = 0; ok && k < n; ++k) { int d = std::abs(v[k].apex - v0[k].apex); d = std::min(d, NB - d); ok = d < NB * 3 / 100; }
		if (!ok) std::printf("  groupe : %d virages\n", n);
		return ok;
	};
	VERIFIER(memes(pr2));
	int stables = 0;
	static Trajet g[3];
	for (unsigned s = 0; s < 20; ++s) {
		const Trajet* pg[3];
		for (int k = 0; k < 3; ++k) { g[k].vider(); g[k].fixerLigne(LIGNE); const float tt = rouler(g[k], 1000 + s * 3 + k, 2, 2, 1); VERIFIER(g[k].finTour(tt, true)); pg[k] = &g[k]; }
		if (memes(pg)) ++stables;
	}
	std::printf("virages identiques sur %d groupes / 20\n", stables);
	VERIFIER(stables >= 19);
	// Un tour lent autour du 4e virage : le coach doit montrer ce virage
	if (n0 >= 4) {
		const float fa = v0[3].apex / static_cast<float>(NB);
		static Trajet t; t.vider(); t.fixerLigne(LIGNE);
		const float tt = rouler(t, 50, fa - 0.04f, fa, 0.85f); VERIFIER(t.finTour(tt, true));
		float perte; const int k = coach::pirePerte(ref, t, v0, n0, perte);
		std::printf("tour lent avant le virage 4 : le coach montre le virage %d, perte %.2f s (tour +%.2f s)\n", k + 1, perte, tt - T);
		VERIFIER(k == 3 && perte > 0.2f);
	}
	// Conseil : tour de référence, puis un tour qui freine trop tôt avant le virage 4, et un qui sort lentement
	{
		static Trajet tr0; tr0.fixerLigne(LIGNE); static coach::Tour ref, tour;
		const float T0 = rouler(tr0, 100, 2, 2, 1); VERIFIER(tr0.finTour(T0, true) && g_ce.finir(T0, ref));
		const float mpc = tr0.longueur() / coach::NB;
		const coach::Virage& w = v0[3];
		const float fa = w.apex / static_cast<float>(NB), fd = w.debut / static_cast<float>(NB);
		static Trajet tr1; tr1.vider(); tr1.fixerLigne(LIGNE);
		float T1 = rouler(tr1, 100, fd - 0.035f, fa, 1.0f, 12.6f);   // freine 3,5 % du tour plus tôt, roule à la vitesse du virage
		VERIFIER(g_ce.finir(T1, tour));
		coach::Conseil c = coach::analyser(ref, tour, v0, n0, mpc, 0.15f);
		std::printf("frein trop tôt : virage %d, cause %d, %.2f s, %.0f m\n", c.virage + 1, c.cause, c.perte, c.metres);
		VERIFIER(c.virage == 3 && c.cause == coach::FREINE_TOT && c.metres > 8.0f);
		const float fs = w.fin / static_cast<float>(NB);
		tr1.vider(); tr1.fixerLigne(LIGNE);
		T1 = rouler(tr1, 100, fs + 0.015f, fs + 0.05f, 0.8f); VERIFIER(g_ce.finir(T1, tour));
		c = coach::analyser(ref, tour, v0, n0, mpc, 0.15f);
		std::printf("sortie lente : virage %d, cause %d, %.2f s\n", c.virage + 1, c.cause, c.perte);
		VERIFIER(c.virage == 3 && c.cause == coach::GAZ_TARD);
		// même tour : rien à dire
		tr1.vider(); tr1.fixerLigne(LIGNE); T1 = rouler(tr1, 100, 2, 2, 1); VERIFIER(g_ce.finir(T1, tour));
		c = coach::analyser(ref, tour, v0, n0, mpc, 0.15f); VERIFIER(c.virage < 0);
		// fichier
		VERIFIER(coach::ecrire("test_coach.txt", v0, n0, ref));
		static coach::Virage vl[coach::MAX_VIRAGES]; int nl = 0; static coach::Tour rl;
		VERIFIER(coach::lire("test_coach.txt", vl, nl, coach::MAX_VIRAGES, rl) && nl == n0 && rl.pret && std::fabs(rl.temps - ref.temps) < 0.01f && vl[3].apex == v0[3].apex);
		std::remove("test_coach.txt");
		(void)fa;
	}
	std::printf(echecs ? "ECHECS : %d\n" : "OK coach\n", echecs);
	return echecs ? 1 : 0;
}
