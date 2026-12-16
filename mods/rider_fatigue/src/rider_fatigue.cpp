// MXB Rider Fatigue (TEST) - plugin MX Bikes séparé - cross6200 - GPL-3.0
// Fatigue du pilote, bras tétanisés, blessures après les chutes, soins chez le médecin.
// Version de test : il AFFICHE ce que la fatigue et les blessures feraient aux commandes,
// il ne les modifie pas (c'est le plugin manette de MXB Engine & Tyre Damage qui le fera
// quand ce module y sera intégré). Pas de réseau, pas de registre : un .ini et un .log
// dans Documents\PiBoSo\MX Bikes.
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include "mxb_api.h"
#include "pilote.h"
#include "traductions_rider.h"

namespace
{
	using namespace pilote;
	#define NOM "mxb_rider_fatigue"
	#define VERSION_TEST "0.3 test"

	// --- Langue : français par défaut ; 6 langues ; « Auto » suit la langue de Windows ---
	using namespace rider_tr;
	constexpr int LANGUE_AUTO = NB_LANGUES;   // dernier choix du menu
	int g_choixLangue = LANGUE_FR, g_langue = LANGUE_FR;
	inline const char* L(const char* fr, const char* en) { return traduire(g_langue, fr, en); }
	void appliquerLangue() { g_langue = g_choixLangue == LANGUE_AUTO ? langueDeWindows(PRIMARYLANGID(GetUserDefaultUILanguage())) : g_choixLangue; }

	// --- État -------------------------------------------------------------------
	char  g_dossier[MAX_PATH] = "";
	FILE* g_log = nullptr;
	ModelePilote g_pilote;
	Hasard g_hasard(0xC0FFEEu);
	int   g_actif = 1, g_hud = 1, g_niveau = 1;   // niveau : 0 doux, 1 normal, 2 dur
	int   g_frais = 0;                              // frais médicaux (crédits simulés)
	int   g_chutes = 0, g_blessuresVie = 0;
	bool  g_enPiste = false;
	float g_dernierTemps = -1.0f, g_vitesse = 0.0f, g_dernierChoc = 0.0f;
	bool  g_voirHistorique = false;
	int   g_chuteAvant = 0;
	// Journal : d'où vient la fatigue du corps (une ligne par minute de roulage)
	float g_jRoulage = 0.0f, g_jChocs = 0.0f, g_jChutes = 0.0f, g_jTemps = 0.0f; int g_jNbChocs = 0;
	ULONGLONG g_tickReel = 0, g_prochaineSauvegarde = 0;
	char  g_message[100] = ""; unsigned long g_couleurMessage = 0xFFFFFFFF; ULONGLONG g_finMessage = 0;
	bool  g_menu = false; int g_sel = 0;
	bool  g_touches[256] = {};
	ULONGLONG g_repete[256] = {};
	// Position du panneau (coin haut gauche, 0..1 de l'écran) ; réglable dans le menu
	constexpr float POS_X_DEFAUT = 0.012f, POS_Y_DEFAUT = 0.62f, PAS_POS = 0.01f, LARGEUR_HUD = 0.240f;
	float g_posX = POS_X_DEFAUT, g_posY = POS_Y_DEFAUT;
	// Lignes du menu avant les blessures
	enum { L_ACTIF = 0, L_INTENSITE, L_GUERISON, L_CONDITION, L_LANGUE, L_HUD, L_POS_X, L_POS_Y, L_POS_DEFAUT, L_HISTORIQUE, FIXES };
	bool reglePosition() { return g_menu && g_sel >= L_POS_X && g_sel <= L_POS_DEFAUT; }

	constexpr float NIVEAUX[3] = {0.5f, 1.0f, 1.5f};
	const char* const NOMS_BLESSURES[2][NB_TYPES] = {
		{"Poignet droit", "Main gauche", "Épaule", "Côtes", "Genou", "Cheville", "Commotion"},
		{"Right wrist", "Left hand", "Shoulder", "Ribs", "Knee", "Ankle", "Concussion"}};
	const char* const NOMS_GRAVITE[2][4] = {{"-", "légère", "moyenne", "grave"}, {"-", "minor", "moderate", "serious"}};
	const char* const NOMS_MODES[2][NB_MODES] = {{"Arcade", "Réaliste", "Hardcore"}, {"Arcade", "Realistic", "Hardcore"}};
	const char* nomBlessure(int t) { t = std::clamp(t, 0, NB_TYPES - 1); return traduire(g_langue, NOMS_BLESSURES[0][t], NOMS_BLESSURES[1][t]); }
	const char* nomGravite(int g) { g = std::clamp(g, 1, 3); return traduire(g_langue, NOMS_GRAVITE[0][g], NOMS_GRAVITE[1][g]); }
	// Grades de carrière de MXB Engine & Tyre Damage (mêmes noms)
	const char* const NOMS_GRADES[2][NB_GRADES] = {{"Sans grade", "Débutant", "Amateur", "Confirmé", "Professionnel", "Légende MX"},
	                                               {"No rank", "Beginner", "Amateur", "Experienced", "Professional", "MX Legend"}};
	const char* nomGrade(int g) { g = std::clamp(g, 0, NB_GRADES - 1); return traduire(g_langue, NOMS_GRADES[0][g], NOMS_GRADES[1][g]); }
	const char* nomMode(int m) { m = std::clamp(m, 0, NB_MODES - 1); return traduire(g_langue, NOMS_MODES[0][m], NOMS_MODES[1][m]); }

	// Couleurs ABGR (palette MXBMRP3, comme MXB Engine & Tyre Damage)
	constexpr unsigned long BLANC = 0xFFFFFFFF, GRIS = 0xFFBEBEBE, MUET = 0xFF8C8C8C, VERT = 0xFF00D878,
	                        ORANGE = 0xFF00A5FF, ROUGE = 0xFF3030FF, ACCENT = 0xFF3C72FF, FOND = 0xD91B1B1B;

	void journal(const char* f, ...)
	{
		if (!g_log) return;
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(g_log, "%02d:%02d:%02d ", st.wHour, st.wMinute, st.wSecond);
		va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a);
		fprintf(g_log, "\n"); fflush(g_log);
	}
	void message(const char* t, unsigned long c, DWORD ms) { snprintf(g_message, sizeof(g_message), "%s", t); g_couleurMessage = c; g_finMessage = GetTickCount64() + ms; }

	// --- Sauvegarde : Documents\PiBoSo\MX Bikes\mxb_rider_fatigue.ini ----------------
	void cheminIni(char* b, size_t n) { snprintf(b, n, "%s\\" NOM ".ini", g_dossier); }
	void ecrire(const char* s, const char* k, const char* v) { char c[MAX_PATH]; cheminIni(c, sizeof(c)); WritePrivateProfileStringA(s, k, v, c); }
	void ecrireInt(const char* s, const char* k, long long v) { char b[32]; snprintf(b, sizeof(b), "%lld", v); ecrire(s, k, b); }

	void sauver()
	{
		if (!g_dossier[0]) return;
		ecrireInt("reglages", "actif", g_actif); ecrireInt("reglages", "hud", g_hud); ecrireInt("reglages", "niveau", g_niveau);
		ecrireInt("reglages", "mode_guerison", g_pilote.mode()); ecrireInt("reglages", "grade", g_pilote.grade); ecrireInt("reglages", "langue", g_choixLangue);
		char b[64];
		snprintf(b, sizeof(b), "%.3f", g_posX); ecrire("reglages", "position_x", b);
		snprintf(b, sizeof(b), "%.3f", g_posY); ecrire("reglages", "position_y", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.fatigue()); ecrire("pilote", "fatigue", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.bras(BRAS_GAUCHE)); ecrire("pilote", "bras_gauche", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.bras(BRAS_DROIT)); ecrire("pilote", "bras_droit", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.jambes()); ecrire("pilote", "jambes", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.dos()); ecrire("pilote", "dos", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.eau()); ecrire("pilote", "hydratation", b);
		ecrireInt("pilote", "horodatage", static_cast<long long>(time(nullptr)));
		ecrireInt("pilote", "frais", g_frais); ecrireInt("pilote", "chutes", g_chutes); ecrireInt("pilote", "blessures_vie", g_blessuresVie);
		ecrireInt("pilote", "nb", static_cast<long long>(g_pilote.blessures.size()));
		for (int i = 0; i < MAX_BLESSURES; ++i) {
			char k[16]; snprintf(k, sizeof(k), "b%d", i);
			if (i < static_cast<int>(g_pilote.blessures.size())) {
				const Blessure& x = g_pilote.blessures[static_cast<size_t>(i)];
				snprintf(b, sizeof(b), "%d,%d,%.0f,%d", x.type, x.gravite, x.restant, x.cote);
				ecrire("pilote", k, b);
			} else ecrire("pilote", k, nullptr);
		}
		// Historique des blessures : date,type,gravité,km/h,aggravée
		for (int i = 0; i < MAX_HISTORIQUE; ++i) {
			char k[16]; snprintf(k, sizeof(k), "h%d", i);
			if (i < static_cast<int>(g_pilote.historique.size())) {
				const Evenement& e = g_pilote.historique[static_cast<size_t>(i)];
				snprintf(b, sizeof(b), "%lld,%d,%d,%.0f,%d", e.date, e.type, e.gravite, e.kmh, e.aggravee ? 1 : 0);
				ecrire("historique", k, b);
			} else ecrire("historique", k, nullptr);
		}
	}

	void charger()
	{
		char c[MAX_PATH]; cheminIni(c, sizeof(c));
		g_actif = GetPrivateProfileIntA("reglages", "actif", 1, c) != 0;
		g_hud = GetPrivateProfileIntA("reglages", "hud", 1, c) != 0;
		g_niveau = std::clamp(static_cast<int>(GetPrivateProfileIntA("reglages", "niveau", 1, c)), 0, 2);
		g_pilote.intensite = NIVEAUX[g_niveau];
		g_pilote.fixerMode(static_cast<int>(GetPrivateProfileIntA("reglages", "mode_guerison", REALISTE, c)));
		g_pilote.grade = std::clamp(static_cast<int>(GetPrivateProfileIntA("reglages", "grade", SANS_GRADE, c)), 0, NB_GRADES - 1);
		g_choixLangue = std::clamp(static_cast<int>(GetPrivateProfileIntA("reglages", "langue", LANGUE_FR, c)), 0, static_cast<int>(LANGUE_AUTO));
		appliquerLangue();
		char b[64];
		GetPrivateProfileStringA("reglages", "position_x", "", b, sizeof(b), c);
		g_posX = b[0] ? std::clamp(static_cast<float>(atof(b)), 0.0f, 1.0f - LARGEUR_HUD) : POS_X_DEFAUT;
		GetPrivateProfileStringA("reglages", "position_y", "", b, sizeof(b), c);
		g_posY = b[0] ? std::clamp(static_cast<float>(atof(b)), 0.0f, 0.95f) : POS_Y_DEFAUT;
		GetPrivateProfileStringA("pilote", "fatigue", "0", b, sizeof(b), c);
		g_pilote.fixerFatigue(static_cast<float>(atof(b)));
		char bg[32], bd[32];   // 0.2 : pas de bras séparés, on part de la fatigue du corps
		GetPrivateProfileStringA("pilote", "bras_gauche", b, bg, sizeof(bg), c);
		GetPrivateProfileStringA("pilote", "bras_droit", b, bd, sizeof(bd), c);
		g_pilote.fixerBras(static_cast<float>(atof(bg)), static_cast<float>(atof(bd)));
		GetPrivateProfileStringA("pilote", "jambes", "0", bg, sizeof(bg), c);
		GetPrivateProfileStringA("pilote", "dos", "0", bd, sizeof(bd), c);
		g_pilote.fixerJambesDos(static_cast<float>(atof(bg)), static_cast<float>(atof(bd)));
		GetPrivateProfileStringA("pilote", "hydratation", "100", bg, sizeof(bg), c);
		g_pilote.fixerEau(static_cast<float>(atof(bg)));
		g_frais = std::max(0, static_cast<int>(GetPrivateProfileIntA("pilote", "frais", 0, c)));
		g_chutes = std::max(0, static_cast<int>(GetPrivateProfileIntA("pilote", "chutes", 0, c)));
		g_blessuresVie = std::max(0, static_cast<int>(GetPrivateProfileIntA("pilote", "blessures_vie", 0, c)));
		g_pilote.blessures.clear();
		const int nb = std::clamp(static_cast<int>(GetPrivateProfileIntA("pilote", "nb", 0, c)), 0, MAX_BLESSURES);
		for (int i = 0; i < nb; ++i) {
			char k[16]; snprintf(k, sizeof(k), "b%d", i);
			GetPrivateProfileStringA("pilote", k, "", b, sizeof(b), c);
			Blessure x; double r = 0.0;
			if (sscanf(b, "%d,%d,%lf,%d", &x.type, &x.gravite, &r, &x.cote) == 4 && x.type >= 0 && x.type < NB_TYPES && x.gravite >= 1 && x.gravite <= 3) {
				x.restant = std::clamp(r, 0.0, g_pilote.dureeGuerison(x.gravite));
				x.cote = x.cote < 0 ? -1 : 1;
				g_pilote.blessures.push_back(x);
			}
		}
		g_pilote.historique.clear();
		for (int i = 0; i < MAX_HISTORIQUE; ++i) {
			char k[16]; snprintf(k, sizeof(k), "h%d", i);
			GetPrivateProfileStringA("historique", k, "", b, sizeof(b), c);
			Evenement e; int ag = 0;
			if (sscanf(b, "%lld,%d,%d,%f,%d", &e.date, &e.type, &e.gravite, &e.kmh, &ag) == 5 && e.type >= 0 && e.type < NB_TYPES && e.gravite >= 1 && e.gravite <= 3 && std::isfinite(e.kmh)) {
				e.kmh = std::clamp(e.kmh, 0.0f, 400.0f); e.aggravee = ag != 0;
				g_pilote.historique.push_back(e);
			}
		}
		// Temps passé jeu fermé : on s'est reposé et les blessures ont guéri d'autant
		char h[32]; GetPrivateProfileStringA("pilote", "horodatage", "0", h, sizeof(h), c);
		const long long avant = atoll(h), maintenant = static_cast<long long>(time(nullptr));
		if (avant > 0 && maintenant > avant) {
			const double ecoule = static_cast<double>(std::min<long long>(maintenant - avant, 30LL * 24 * 3600));
			g_pilote.reposer(ecoule); g_pilote.tempsReel(ecoule);
			journal("%.0f min depuis la dernière session : fatigue %.0f %%, %d blessure(s)", ecoule / 60.0, g_pilote.fatigue(), static_cast<int>(g_pilote.blessures.size()));
		}
		journal("Guérison : %s, langue %d", NOMS_MODES[0][g_pilote.mode()], g_langue);
	}

	// --- Temps réel (guérison, repos hors piste) -----------------------------------
	void avancerTempsReel()
	{
		const ULONGLONG t = GetTickCount64();
		if (!g_tickReel) { g_tickReel = t; return; }
		const double dt = std::min(10.0, (t - g_tickReel) / 1000.0);
		g_tickReel = t;
		const size_t avant = g_pilote.blessures.size();
		g_pilote.tempsReel(dt);
		if (!g_enPiste || g_vitesse < 1.0f) g_pilote.reposer(dt, !g_enPiste);   // on boit hors de la piste seulement
		if (g_pilote.blessures.size() < avant) message(L("BLESSURE GUÉRIE", "INJURY HEALED"), VERT, 3000);
		if (t >= g_prochaineSauvegarde) { sauver(); g_prochaineSauvegarde = t + 30000; }
	}

	void dureeTexte(double s, char* b, size_t n)
	{
		if (s >= 3600.0) snprintf(b, n, "%d h %02d", static_cast<int>(s / 3600.0), static_cast<int>(fmod(s, 3600.0) / 60.0));
		else snprintf(b, n, "%d min", std::max(1, static_cast<int>(s / 60.0 + 0.5)));
	}

	// --- Dessin -----------------------------------------------------------------
	constexpr int MAX_Q = 64, MAX_S = 64;
	SPluginQuad_t g_q[MAX_Q]; SPluginString_t g_s[MAX_S]; int g_nq = 0, g_ns = 0;
	constexpr float TP = 0.0175f;   // taille du texte
	void rect(float x, float y, float l, float h, unsigned long c)
	{
		if (g_nq >= MAX_Q) return;
		SPluginQuad_t& q = g_q[g_nq++];
		q.m_aafPos[0][0] = x; q.m_aafPos[0][1] = y; q.m_aafPos[1][0] = x; q.m_aafPos[1][1] = y + h;
		q.m_aafPos[2][0] = x + l; q.m_aafPos[2][1] = y + h; q.m_aafPos[3][0] = x + l; q.m_aafPos[3][1] = y;
		q.m_iSprite = 0; q.m_ulColor = c;
	}
	void texte(const char* t, float x, float y, float taille, int just, unsigned long c, int police = 1)
	{
		if (g_ns >= MAX_S) return;
		SPluginString_t& s = g_s[g_ns++];
		snprintf(s.m_szString, sizeof(s.m_szString), "%s", t);
		s.m_afPos[0] = x; s.m_afPos[1] = y; s.m_iFont = police; s.m_fSize = taille; s.m_iJustify = just; s.m_ulColor = c;
	}

	void effetsTexte(const Effets& e, char* b, size_t n)
	{
		char p[128] = "";
		if (e.gazMax < 0.995f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("gaz -%.0f %%  ", "throttle -%.0f %%  "), (1.0f - e.gazMax) * 100.0f);
		if (e.freinMax < 0.995f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("frein -%.0f %%  ", "brake -%.0f %%  "), (1.0f - e.freinMax) * 100.0f);
		if (e.guidonMax < 0.995f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("guidon -%.0f %%  ", "bars -%.0f %%  "), (1.0f - e.guidonMax) * 100.0f);
		if (std::fabs(e.direction) > 0.001f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("tire à %s", "pulls %s"), e.direction > 0 ? L("droite", "right") : L("gauche", "left"));
		if (e.deshydrate) snprintf(p + strlen(p), sizeof(p) - strlen(p), "%s", L("  déshydraté", "  dehydrated"));
		snprintf(b, n, "%s", p[0] ? p : L("aucun", "none"));
	}

	void dessinerHud()
	{
		const Effets e = g_pilote.effets();
		const float l = LARGEUR_HUD, lh = 0.024f;   // par défaut sous le panneau de MXB Engine & Tyre Damage
		const int n = static_cast<int>(g_pilote.blessures.size());
		const float h = 0.012f + lh * (6 + n) + 0.008f;
		const float x = std::clamp(g_posX, 0.0f, 1.0f - l);
		float y = std::clamp(g_posY, 0.0f, std::max(0.0f, 1.0f - h));   // reste entier à l'écran même avec beaucoup de blessures
		if (reglePosition()) rect(x - 0.003f, y - 0.003f, l + 0.006f, h + 0.006f, ACCENT);   // cadre pendant le réglage
		rect(x, y, l, h, FOND);
		rect(x, y, l, 0.003f, ACCENT);
		y += 0.010f;
		texte(L("PILOTE", "RIDER"), x + 0.008f, y, TP, 0, MUET, 2);
		texte("TEST", x + l - 0.008f, y, TP * 0.8f, 2, ORANGE, 2);
		y += lh;
		const float f = g_pilote.fatigue();
		char b[96]; snprintf(b, sizeof(b), L("Fatigue %.0f %%", "Fatigue %.0f %%"), f);
		texte(b, x + 0.008f, y, TP, 0, e.brasTetanises ? ORANGE : BLANC);
		const float bx = x + 0.115f, bl = l - 0.123f;
		rect(bx, y + 0.006f, bl, 0.008f, 0x40FFFFFF);
		rect(bx, y + 0.006f, bl * f / 100.0f, 0.008f, f > 80.0f ? ROUGE : f > 40.0f ? ORANGE : VERT);
		y += lh;
		// Bras gauche / droit : deux petites barres
		texte(L("Bras", "Arms"), x + 0.008f, y, TP, 0, e.brasTetanises ? ORANGE : BLANC);
		const float demi = (bl - 0.010f) / 2.0f;
		for (int cote = 0; cote < 2; ++cote) {
			const float v = g_pilote.bras(cote), cx = bx + cote * (demi + 0.010f);
			texte(cote == BRAS_GAUCHE ? L("G", "L") : L("D", "R"), cx, y, TP * 0.8f, 0, e.bras[cote] ? ORANGE : MUET);
			rect(cx + 0.012f, y + 0.006f, demi - 0.012f, 0.008f, 0x40FFFFFF);
			rect(cx + 0.012f, y + 0.006f, (demi - 0.012f) * v / 100.0f, 0.008f, v > SEUIL_TETANIE ? ROUGE : v > 40.0f ? ORANGE : VERT);
		}
		y += lh;
		// Jambes / dos : deux petites barres
		texte(L("Jambes / dos", "Legs / back"), x + 0.008f, y, TP * 0.8f, 0, e.jambes || e.dos ? ORANGE : BLANC);
		for (int k = 0; k < 2; ++k) {
			const float v = k == 0 ? g_pilote.jambes() : g_pilote.dos(), cx = bx + k * (demi + 0.010f);
			rect(cx + 0.012f, y + 0.006f, demi - 0.012f, 0.008f, 0x40FFFFFF);
			rect(cx + 0.012f, y + 0.006f, (demi - 0.012f) * v / 100.0f, 0.008f, v > SEUIL_TETANIE ? ROUGE : v > 40.0f ? ORANGE : VERT);
		}
		y += lh;
		// Hydratation (100 = bien hydraté) et température de l'air
		const float w = g_pilote.eau();
		snprintf(b, sizeof(b), L("Eau %.0f %%", "Water %.0f %%"), w);
		texte(b, x + 0.008f, y, TP * 0.9f, 0, e.deshydrate ? ORANGE : BLANC);
		rect(bx, y + 0.006f, bl, 0.008f, 0x40FFFFFF);
		rect(bx, y + 0.006f, bl * w / 100.0f, 0.008f, w < 25.0f ? ROUGE : w < SEUIL_DESHYDRATE ? ORANGE : 0xFFFFB040);
		y += lh;
		for (const Blessure& x2 : g_pilote.blessures) {
			char d[32]; dureeTexte(x2.restant, d, sizeof(d));
			snprintf(b, sizeof(b), "%s (%s) %s", nomBlessure(x2.type), nomGravite(x2.gravite), d);
			texte(b, x + 0.008f, y, TP * 0.9f, 0, x2.gravite == GRAVE ? ROUGE : x2.gravite == MOYENNE ? ORANGE : GRIS);
			y += lh;
		}
		char et[96]; effetsTexte(e, et, sizeof(et));
		const char* titre = e.bras[0] && e.bras[1] ? L("Bras tétanisés : ", "Arm pump: ") : e.bras[0] ? L("Bras gauche tétanisé : ", "Left arm pump: ")
		                  : e.bras[1] ? L("Bras droit tétanisé : ", "Right arm pump: ") : L("Effet : ", "Effect: ");
		snprintf(b, sizeof(b), "%s%s", titre, et);
		texte(b, x + 0.008f, y, TP * 0.8f, 0, e.brasTetanises ? ORANGE : MUET);
	}

	// Menu (Ctrl+F7) : flèches haut / bas pour choisir, gauche / droite ou Entrée pour changer
	int nbLignes() { return FIXES + 1 + static_cast<int>(g_pilote.blessures.size()); }
	const char* ouiNon(bool b) { return b ? L("Oui", "Yes") : L("Non", "No"); }
	void ligneMenu(int i, char* lib, size_t nl, char* val, size_t nv)
	{
		const int nb = static_cast<int>(g_pilote.blessures.size());
		switch (i) {
		case L_ACTIF: snprintf(lib, nl, "%s", L("Fatigue et blessures", "Fatigue and injuries")); snprintf(val, nv, "%s", ouiNon(g_actif)); return;
		case L_INTENSITE: snprintf(lib, nl, "%s", L("Intensité", "Intensity")); snprintf(val, nv, "%s", g_niveau == 0 ? L("Douce", "Mild") : g_niveau == 1 ? L("Normale", "Normal") : L("Dure", "Hard")); return;
		case L_GUERISON: snprintf(lib, nl, "%s", L("Guérison", "Healing")); snprintf(val, nv, "%s", nomMode(g_pilote.mode())); return;
		case L_CONDITION: snprintf(lib, nl, "%s", L("Condition physique (grade de carrière)", "Fitness (career rank)")); snprintf(val, nv, "%s", nomGrade(g_pilote.grade)); return;
		case L_LANGUE: snprintf(lib, nl, "%s", L("Langue", "Language")); snprintf(val, nv, "%s", g_choixLangue == LANGUE_AUTO ? L("Auto (Windows)", "Auto (Windows)") : NOMS_LANGUES[g_choixLangue]); return;
		case L_HUD: snprintf(lib, nl, "%s", L("Afficher le panneau", "Show the panel")); snprintf(val, nv, "%s", ouiNon(g_hud)); return;
		case L_POS_X: snprintf(lib, nl, "%s", L("Position du panneau : gauche / droite", "Panel position: left / right")); snprintf(val, nv, "%.0f %%", g_posX * 100.0f); return;
		case L_POS_Y: snprintf(lib, nl, "%s", L("Position du panneau : haut / bas", "Panel position: up / down")); snprintf(val, nv, "%.0f %%", g_posY * 100.0f); return;
		case L_POS_DEFAUT: snprintf(lib, nl, "%s", L("Position par défaut", "Default position")); snprintf(val, nv, "%s", L("Remettre", "Restore")); return;
		case L_HISTORIQUE: snprintf(lib, nl, "%s", L("Historique des blessures", "Injury history")); snprintf(val, nv, "%s", g_voirHistorique ? L("Masquer", "Hide") : L("Afficher", "Show")); return;
		default: break;
		}
		if (i < FIXES + nb) {
			const Blessure& x = g_pilote.blessures[static_cast<size_t>(i - FIXES)];
			snprintf(lib, nl, L("Médecin : %s (%s)", "Doctor: %s (%s)"), nomBlessure(x.type), nomGravite(x.gravite));
			snprintf(val, nv, L("Soigner %d cr", "Treat %d cr"), g_pilote.prixSoin(static_cast<size_t>(i - FIXES)));
		} else { snprintf(lib, nl, "%s", L("Remettre à zéro (test)", "Reset (test)")); snprintf(val, nv, "%s", L("Effacer", "Clear")); }
	}
	void agir(int i, int sens)
	{
		const int nb = static_cast<int>(g_pilote.blessures.size());
		switch (i) {
		case L_ACTIF: g_actif = !g_actif; break;
		case L_INTENSITE: g_niveau = (g_niveau + sens + 3) % 3; g_pilote.intensite = NIVEAUX[g_niveau]; break;
		case L_GUERISON:
			g_pilote.changerMode((g_pilote.mode() + sens + NB_MODES) % NB_MODES);
			journal("Guérison : %s (temps restants ajustés)", NOMS_MODES[0][g_pilote.mode()]);
			break;
		case L_CONDITION:
			g_pilote.grade = (g_pilote.grade + sens + NB_GRADES) % NB_GRADES;
			journal("Condition physique : %s", NOMS_GRADES[0][g_pilote.grade]);
			break;
		case L_LANGUE: g_choixLangue = (g_choixLangue + sens + NB_LANGUES + 1) % (NB_LANGUES + 1); appliquerLangue(); break;
		case L_HUD: g_hud = !g_hud; break;
		case L_POS_X: g_posX = std::clamp(std::round((g_posX + sens * PAS_POS) * 100.0f) / 100.0f, 0.0f, 1.0f - LARGEUR_HUD); break;
		case L_POS_Y: g_posY = std::clamp(std::round((g_posY + sens * PAS_POS) * 100.0f) / 100.0f, 0.0f, 0.95f); break;
		case L_POS_DEFAUT: g_posX = POS_X_DEFAUT; g_posY = POS_Y_DEFAUT; message(L("POSITION PAR DÉFAUT", "DEFAULT POSITION"), GRIS, 2000); break;
		case L_HISTORIQUE: g_voirHistorique = !g_voirHistorique; break;
		default:
			if (i < FIXES + nb) {
				const size_t k = static_cast<size_t>(i - FIXES);
				const int prix = g_pilote.prixSoin(k);
				journal("Soin : %s (%s), %d crédits simulés", NOMS_BLESSURES[0][g_pilote.blessures[k].type], NOMS_GRAVITE[0][g_pilote.blessures[k].gravite], prix);
				g_pilote.soigner(k); g_frais += prix;
				message(L("SOIGNÉ PAR LE MÉDECIN", "TREATED BY THE DOCTOR"), VERT, 2500);
			} else {
				g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f); g_pilote.fixerBras(0.0f, 0.0f); g_pilote.fixerJambesDos(0.0f, 0.0f); g_pilote.fixerEau(100.0f);
				message(L("REMIS À ZÉRO", "RESET"), GRIS, 2000); journal("Remise à zéro (l'historique est gardé)");
			}
		}
		if (i == L_POS_X || i == L_POS_Y) g_prochaineSauvegarde = GetTickCount64() + 1000;   // touche maintenue : on sauve une fois arrêté
		else sauver();
		g_sel = std::clamp(g_sel, 0, nbLignes() - 1);
	}
	// Historique : panneau à droite du menu, 2 lignes par blessure
	void dessinerHistorique(float x, float y0)
	{
		const float l = 0.25f, lh = 0.021f;
		const int n = static_cast<int>(g_pilote.historique.size());
		const float h = 0.040f + std::max(1, n) * lh * 2.0f;
		rect(x, y0, l, h, 0xF01B1B1B); rect(x, y0, l, 0.004f, ACCENT);
		texte(L("HISTORIQUE", "HISTORY"), x + 0.010f, y0 + 0.012f, TP, 0, MUET, 2);
		float y = y0 + 0.040f;
		if (!n) texte(L("Aucune blessure", "No injury"), x + 0.010f, y, TP * 0.8f, 0, GRIS);
		for (const Evenement& e : g_pilote.historique) {
			char d[32] = "--/-- --:--", b[100];
			const time_t t = static_cast<time_t>(e.date);
			struct tm lt;
			if (e.date > 0 && localtime_s(&lt, &t) == 0) strftime(d, sizeof(d), "%d/%m %H:%M", &lt);
			snprintf(b, sizeof(b), e.aggravee ? L("%s  %.0f km/h  aggravée", "%s  %.0f km/h  worsened") : "%s  %.0f km/h", d, e.kmh);
			texte(b, x + 0.010f, y, TP * 0.72f, 0, MUET); y += lh;
			snprintf(b, sizeof(b), "%s (%s)", nomBlessure(e.type), nomGravite(e.gravite));
			texte(b, x + 0.010f, y, TP * 0.8f, 0, e.gravite == GRAVE ? ROUGE : e.gravite == MOYENNE ? ORANGE : GRIS); y += lh;
		}
	}
	void dessinerMenu()
	{
		const int n = nbLignes();
		const float l = 0.42f, x = 0.5f - l / 2.0f - (g_voirHistorique ? 0.13f : 0.0f), lh = 0.030f, h = 0.075f + n * lh + 0.06f;
		float y = std::max(0.01f, 0.5f - h / 2.0f);
		const float y0 = y;
		rect(x, y, l, h, 0xF01B1B1B); rect(x, y, l, 0.004f, ACCENT);
		texte("MXB RIDER FATIGUE", x + 0.015f, y + 0.014f, TP * 1.3f, 0, BLANC, 2);
		texte(VERSION_TEST " - cross6200", x + l - 0.015f, y + 0.018f, TP * 0.8f, 2, ORANGE);
		y += 0.060f;
		for (int i = 0; i < n; ++i) {
			char lib[96], val[48]; ligneMenu(i, lib, sizeof(lib), val, sizeof(val));
			if (i == g_sel) rect(x + 0.006f, y - 0.004f, l - 0.012f, lh, 0x20FFFFFF);
			texte(lib, x + 0.015f, y, TP * 0.95f, 0, i == g_sel ? BLANC : GRIS);
			texte(val, x + l - 0.015f, y, TP * 0.95f, 2, i == g_sel ? ACCENT : GRIS);
			y += lh;
		}
		char b[128];
		snprintf(b, sizeof(b), L("Frais médicaux : %d cr (simulés)   Chutes : %d   Blessures : %d", "Medical bills: %d cr (simulated)   Crashes: %d   Injuries: %d"), g_frais, g_chutes, g_blessuresVie);
		texte(b, x + 0.015f, y + 0.008f, TP * 0.75f, 0, MUET);
		texte(L("Haut/Bas : choisir   Gauche/Droite/Entrée : changer   Ctrl+F7 : fermer", "Up/Down: choose   Left/Right/Enter: change   Ctrl+F7: close"),
		      x + 0.015f, y + 0.030f, TP * 0.72f, 0, MUET);
		if (g_voirHistorique) dessinerHistorique(x + l + 0.01f, y0);
	}

	bool premierPlan()
	{
		DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
		return pid == GetCurrentProcessId();
	}
	bool appui(int vk)
	{
		const bool bas = (GetAsyncKeyState(vk) & 0x8000) != 0;
		const bool nouveau = bas && !g_touches[vk];
		g_touches[vk] = bas;
		return nouveau;
	}
	// Touche maintenue : répète après 0,4 s, toutes les 0,05 s (pour déplacer le panneau vite)
	bool appuiRepete(int vk)
	{
		const bool bas = (GetAsyncKeyState(vk) & 0x8000) != 0;
		const ULONGLONG t = GetTickCount64();
		if (!bas) { g_touches[vk] = false; return false; }
		if (!g_touches[vk]) { g_touches[vk] = true; g_repete[vk] = t + 400; return true; }
		if (t >= g_repete[vk]) { g_repete[vk] = t + 50; return true; }
		return false;
	}
	void clavier()
	{
		if (!premierPlan()) return;
		const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
		if (appui(VK_F7) && ctrl) { g_menu = !g_menu; g_sel = 0; }
		if (!g_menu) return;
		const int n = nbLignes();
		if (appui(VK_UP)) g_sel = (g_sel + n - 1) % n;
		if (appui(VK_DOWN)) g_sel = (g_sel + 1) % n;
		const bool pos = g_sel == L_POS_X || g_sel == L_POS_Y;
		if (pos ? appuiRepete(VK_LEFT) : appui(VK_LEFT)) agir(g_sel, -1);
		if (pos ? appuiRepete(VK_RIGHT) : appui(VK_RIGHT)) agir(g_sel, 1);
		if (appui(VK_RETURN)) agir(g_sel, 1);
		if (appui(VK_ESCAPE)) g_menu = false;
	}

	char g_polices[] = "mxb_rider_fatigue_data\\fonts\\RobotoMono-Regular.fnt\0mxb_rider_fatigue_data\\fonts\\RobotoMono-Bold.fnt\0";
}

// ============================================================================
// Interface PiBoSo
// ============================================================================
char* GetModID() { static char id[] = "mxbikes"; return id; }
int GetModDataVersion() { return 8; }
int GetInterfaceVersion() { return 9; }

int Startup(char* _szSavePath)
{
	if (_szSavePath) snprintf(g_dossier, sizeof(g_dossier), "%s", _szSavePath);
	char c[MAX_PATH]; snprintf(c, sizeof(c), "%s\\" NOM ".log", g_dossier);
	fopen_s(&g_log, c, "w");
	journal("MXB Rider Fatigue " VERSION_TEST " (cross6200) démarré : test, n'agit pas sur les commandes");
	charger();
	g_hasard = Hasard(static_cast<uint32_t>(GetTickCount64()) | 1u);
	return 0;   // télémétrie à la fréquence par défaut
}
void Shutdown() { sauver(); journal("Arrêt"); if (g_log) { fclose(g_log); g_log = nullptr; } }
void EventInit(void*, int) {}
void EventDeinit() { sauver(); }
void RunInit(void* _pData, int _iDataSize)
{
	// Température de l'air de la session (donnée par le jeu) : la chaleur déshydrate plus vite
	if (_pData && _iDataSize >= static_cast<int>(sizeof(SPluginsBikeSession_t))) {
		SPluginsBikeSession_t s; memcpy(&s, _pData, sizeof(s));
		g_pilote.fixerTempAir(s.m_fAirTemperature);
		journal("Session : air %.0f °C", g_pilote.tempAir());
	}
}
void RunDeinit() { g_enPiste = false; sauver(); }
void RunStart() { g_enPiste = true; g_dernierTemps = -1.0f; }
void RunStop() { g_enPiste = false; sauver(); }

void RunTelemetry(void* _pData, int _iDataSize, float _fTime, float)
{
	if (!_pData || _iDataSize < static_cast<int>(sizeof(SPluginsBikeData_t))) return;
	SPluginsBikeData_t d; memcpy(&d, _pData, sizeof(d));
	const float dt = g_dernierTemps < 0.0f ? 0.0f : std::clamp(_fTime - g_dernierTemps, 0.0f, 0.2f);
	g_dernierTemps = _fTime;
	if (!g_actif) { g_vitesse = d.m_fSpeedometer; g_chuteAvant = d.m_iCrashed; return; }
	// Chute : au moment où le pilote quitte la moto, avec la vitesse d'avant
	if (d.m_iCrashed && !g_chuteAvant) {
		++g_chutes;
		const float fAvant = g_pilote.fatigue();
		const int i = g_pilote.chute(g_vitesse, g_hasard);
		g_jChutes += g_pilote.fatigue() - fAvant;
		if (i >= 0) {
			++g_blessuresVie;
			const Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
			Evenement ev; ev.date = static_cast<long long>(time(nullptr)); ev.type = b.type; ev.gravite = b.gravite;
			ev.kmh = g_vitesse * 3.6f; ev.aggravee = g_pilote.derniereAggravee();
			g_pilote.noter(ev);
			char m[100]; snprintf(m, sizeof(m), L("BLESSURE : %s (%s)", "INJURY: %s (%s)"), nomBlessure(b.type), nomGravite(b.gravite));
			for (char* p = m; *p; ++p) {   // majuscules, accents CP1252 compris (é -> É)
				const unsigned char c = static_cast<unsigned char>(*p);
				*p = static_cast<char>(c >= 0xE0 && c <= 0xFE && c != 0xF7 ? c - 0x20 : (c < 0x80 ? toupper(c) : c));
			}
			message(m, b.gravite == GRAVE ? ROUGE : ORANGE, 5000);
			journal("Chute à %.0f km/h : %s (%s)", g_vitesse * 3.6f, NOMS_BLESSURES[0][b.type], NOMS_GRAVITE[0][b.gravite]);
		} else journal("Chute à %.0f km/h : pas de blessure", g_vitesse * 3.6f);
		sauver();
	}
	g_chuteAvant = d.m_iCrashed;
	g_vitesse = std::isfinite(d.m_fSpeedometer) ? d.m_fSpeedometer : 0.0f;
	if (d.m_iCrashed || dt <= 0.0f) return;
	// Grosse réception : pic de vitesse de suspension (un seul par seconde)
	const float choc = std::max(std::fabs(d.m_afSuspVelocity[0]), std::fabs(d.m_afSuspVelocity[1]));
	g_dernierChoc += dt;
	if (choc > SEUIL_RECEPTION && g_dernierChoc > 1.0f) {
		const float fAvant = g_pilote.fatigue();
		g_pilote.reception(choc); g_dernierChoc = 0.0f;
		g_jChocs += g_pilote.fatigue() - fAvant; ++g_jNbChocs;
	}
	if (g_vitesse > 1.0f) {
		const Effets avant = g_pilote.effets();
		// Bras droit : gaz et frein avant ; bras gauche : embrayage ; frein arrière au pied (corps seulement)
		const float fAvant = g_pilote.fatigue();
		g_pilote.rouler(dt, d.m_fThrottle, d.m_fFrontBrake, d.m_fRearBrake, std::fabs(d.m_fSteer) / 30.0f, d.m_fClutch);
		g_jRoulage += g_pilote.fatigue() - fAvant;
		g_jTemps += dt;
		if (g_jTemps >= 60.0f) {
			journal("1 min : fatigue %.0f %% (+%.1f roulage, +%.1f réceptions x%d, +%.1f chutes), bras G %.0f D %.0f, jambes %.0f, dos %.0f, eau %.0f",
			        g_pilote.fatigue(), g_jRoulage, g_jChocs, g_jNbChocs, g_jChutes, g_pilote.bras(BRAS_GAUCHE), g_pilote.bras(BRAS_DROIT),
			        g_pilote.jambes(), g_pilote.dos(), g_pilote.eau());
			g_jRoulage = g_jChocs = g_jChutes = g_jTemps = 0.0f; g_jNbChocs = 0;
		}
		const Effets apres = g_pilote.effets();
		for (int cote = 0; cote < 2; ++cote)
			if (!avant.bras[cote] && apres.bras[cote]) {
				message(cote == BRAS_GAUCHE ? L("BRAS GAUCHE TÉTANISÉ", "LEFT ARM PUMP") : L("BRAS DROIT TÉTANISÉ", "RIGHT ARM PUMP"), ORANGE, 3500);
				journal("Bras %s tétanisé (bras %.0f %%, fatigue %.0f %%)", cote == BRAS_GAUCHE ? "gauche" : "droit", g_pilote.bras(cote), g_pilote.fatigue());
			}
		if (!avant.deshydrate && apres.deshydrate) { message(L("DÉSHYDRATÉ : BOIS AU STAND", "DEHYDRATED: DRINK IN THE PITS"), ORANGE, 4000); journal("Déshydraté (air %.0f °C)", g_pilote.tempAir()); }
	}
}

int DrawInit(int* _piNumSprites, char** _pszSpriteName, int* _piNumFonts, char** _pszFontName)
{
	if (_piNumSprites) *_piNumSprites = 0;
	if (_pszSpriteName) *_pszSpriteName = nullptr;
	if (_piNumFonts) *_piNumFonts = 2;
	if (_pszFontName) *_pszFontName = g_polices;
	return 0;
}

void Draw(int _iState, int* _piNumQuads, void** _ppQuad, int* _piNumString, void** _ppString)
{
	g_nq = g_ns = 0;
	avancerTempsReel();
	clavier();
	if (g_menu) dessinerMenu();
	// 0 = en piste (1 spectateur, 2 replay). Pendant le réglage de la position, le panneau reste visible par-dessus le menu.
	if (reglePosition() || (g_actif && g_hud && _iState == 0 && g_enPiste && !g_menu)) dessinerHud();
	if (g_message[0] && GetTickCount64() < g_finMessage) {
		rect(0.35f, 0.08f, 0.30f, 0.040f, FOND);
		texte(g_message, 0.5f, 0.089f, TP * 1.1f, 1, g_couleurMessage, 2);
	}
	if (_piNumQuads) *_piNumQuads = g_nq;
	if (_ppQuad) *_ppQuad = g_q;
	if (_piNumString) *_piNumString = g_ns;
	if (_ppString) *_ppString = g_s;
}
