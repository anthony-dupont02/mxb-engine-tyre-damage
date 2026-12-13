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

namespace
{
	using namespace pilote;
	#define NOM "mxb_rider_fatigue"
	#define VERSION_TEST "0.2 test"

	// --- Langue : français si Windows est en français, anglais sinon -------------
	bool g_fr = true;
	inline const char* L(const char* fr, const char* en) { return g_fr ? fr : en; }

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
	int   g_chuteAvant = 0;
	ULONGLONG g_tickReel = 0, g_prochaineSauvegarde = 0;
	char  g_message[100] = ""; unsigned long g_couleurMessage = 0xFFFFFFFF; ULONGLONG g_finMessage = 0;
	bool  g_menu = false; int g_sel = 0;
	bool  g_touches[256] = {};
	ULONGLONG g_repete[256] = {};
	// Position du panneau (coin haut gauche, 0..1 de l'écran) ; réglable dans le menu
	constexpr float POS_X_DEFAUT = 0.012f, POS_Y_DEFAUT = 0.62f, PAS_POS = 0.01f, LARGEUR_HUD = 0.240f;
	float g_posX = POS_X_DEFAUT, g_posY = POS_Y_DEFAUT;
	constexpr int L_POS_X = 3, L_POS_Y = 4, L_POS_DEFAUT = 5, FIXES = 6;   // lignes du menu avant les blessures
	bool reglePosition() { return g_menu && g_sel >= L_POS_X && g_sel <= L_POS_DEFAUT; }

	constexpr float NIVEAUX[3] = {0.5f, 1.0f, 1.5f};
	const char* const NOMS_BLESSURES[2][NB_TYPES] = {
		{"Poignet droit", "Main gauche", "Épaule", "Côtes", "Genou", "Cheville", "Commotion"},
		{"Right wrist", "Left hand", "Shoulder", "Ribs", "Knee", "Ankle", "Concussion"}};
	const char* const NOMS_GRAVITE[2][4] = {{"", "légère", "moyenne", "grave"}, {"", "minor", "moderate", "serious"}};
	const char* nomBlessure(int t) { return NOMS_BLESSURES[g_fr ? 0 : 1][std::clamp(t, 0, NB_TYPES - 1)]; }
	const char* nomGravite(int g) { return NOMS_GRAVITE[g_fr ? 0 : 1][std::clamp(g, 1, 3)]; }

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
		char b[64];
		snprintf(b, sizeof(b), "%.3f", g_posX); ecrire("reglages", "position_x", b);
		snprintf(b, sizeof(b), "%.3f", g_posY); ecrire("reglages", "position_y", b);
		snprintf(b, sizeof(b), "%.2f", g_pilote.fatigue()); ecrire("pilote", "fatigue", b);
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
	}

	void charger()
	{
		char c[MAX_PATH]; cheminIni(c, sizeof(c));
		g_actif = GetPrivateProfileIntA("reglages", "actif", 1, c) != 0;
		g_hud = GetPrivateProfileIntA("reglages", "hud", 1, c) != 0;
		g_niveau = std::clamp(static_cast<int>(GetPrivateProfileIntA("reglages", "niveau", 1, c)), 0, 2);
		g_pilote.intensite = NIVEAUX[g_niveau];
		char b[64];
		GetPrivateProfileStringA("reglages", "position_x", "", b, sizeof(b), c);
		g_posX = b[0] ? std::clamp(static_cast<float>(atof(b)), 0.0f, 1.0f - LARGEUR_HUD) : POS_X_DEFAUT;
		GetPrivateProfileStringA("reglages", "position_y", "", b, sizeof(b), c);
		g_posY = b[0] ? std::clamp(static_cast<float>(atof(b)), 0.0f, 0.95f) : POS_Y_DEFAUT;
		GetPrivateProfileStringA("pilote", "fatigue", "0", b, sizeof(b), c);
		g_pilote.fixerFatigue(static_cast<float>(atof(b)));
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
				x.restant = std::clamp(r, 0.0, DUREE_GUERISON[GRAVE]);
				x.cote = x.cote < 0 ? -1 : 1;
				g_pilote.blessures.push_back(x);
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
		if (!g_enPiste || g_vitesse < 1.0f) g_pilote.reposer(dt);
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
		char p[96] = "";
		if (e.gazMax < 0.995f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("gaz -%.0f %%  ", "throttle -%.0f %%  "), (1.0f - e.gazMax) * 100.0f);
		if (e.freinMax < 0.995f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("frein -%.0f %%  ", "brake -%.0f %%  "), (1.0f - e.freinMax) * 100.0f);
		if (std::fabs(e.direction) > 0.001f) snprintf(p + strlen(p), sizeof(p) - strlen(p), L("tire à %s", "pulls %s"), e.direction > 0 ? L("droite", "right") : L("gauche", "left"));
		snprintf(b, n, "%s", p[0] ? p : L("aucun", "none"));
	}

	void dessinerHud()
	{
		const Effets e = g_pilote.effets();
		const float l = LARGEUR_HUD, lh = 0.024f;   // par défaut sous le panneau de MXB Engine & Tyre Damage
		const int n = static_cast<int>(g_pilote.blessures.size());
		const float h = 0.012f + lh * (3 + n) + 0.008f;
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
		rect(bx, y + 0.006f, bl * f / 100.0f, 0.008f, f > SEUIL_TETANIE ? ROUGE : f > 40.0f ? ORANGE : VERT);
		y += lh;
		for (const Blessure& x2 : g_pilote.blessures) {
			char d[32]; dureeTexte(x2.restant, d, sizeof(d));
			snprintf(b, sizeof(b), "%s (%s) %s", nomBlessure(x2.type), nomGravite(x2.gravite), d);
			texte(b, x + 0.008f, y, TP * 0.9f, 0, x2.gravite == GRAVE ? ROUGE : x2.gravite == MOYENNE ? ORANGE : GRIS);
			y += lh;
		}
		char et[96]; effetsTexte(e, et, sizeof(et));
		snprintf(b, sizeof(b), L("%s%s", "%s%s"), e.brasTetanises ? L("Bras tétanisés : ", "Arm pump: ") : L("Effet : ", "Effect: "), et);
		texte(b, x + 0.008f, y, TP * 0.8f, 0, e.brasTetanises ? ORANGE : MUET);
	}

	// Menu (Ctrl+F7) : flèches haut / bas pour choisir, gauche / droite ou Entrée pour changer
	int nbLignes() { return FIXES + 1 + static_cast<int>(g_pilote.blessures.size()); }
	void ligneMenu(int i, char* lib, size_t nl, char* val, size_t nv)
	{
		const int nb = static_cast<int>(g_pilote.blessures.size());
		if (i == 0) { snprintf(lib, nl, "%s", L("Fatigue et blessures", "Fatigue and injuries")); snprintf(val, nv, "%s", g_actif ? L("Oui", "Yes") : L("Non", "No")); }
		else if (i == 1) { snprintf(lib, nl, "%s", L("Intensité", "Intensity")); snprintf(val, nv, "%s", g_niveau == 0 ? L("Douce", "Mild") : g_niveau == 1 ? L("Normale", "Normal") : L("Dure", "Hard")); }
		else if (i == 2) { snprintf(lib, nl, "%s", L("Afficher le panneau", "Show the panel")); snprintf(val, nv, "%s", g_hud ? L("Oui", "Yes") : L("Non", "No")); }
		else if (i == L_POS_X) { snprintf(lib, nl, "%s", L("Position du panneau : gauche / droite", "Panel position: left / right")); snprintf(val, nv, "%.0f %%", g_posX * 100.0f); }
		else if (i == L_POS_Y) { snprintf(lib, nl, "%s", L("Position du panneau : haut / bas", "Panel position: up / down")); snprintf(val, nv, "%.0f %%", g_posY * 100.0f); }
		else if (i == L_POS_DEFAUT) { snprintf(lib, nl, "%s", L("Position par défaut", "Default position")); snprintf(val, nv, "%s", L("Remettre", "Restore")); }
		else if (i < FIXES + nb) {
			const Blessure& x = g_pilote.blessures[static_cast<size_t>(i - FIXES)];
			snprintf(lib, nl, L("Médecin : %s (%s)", "Doctor: %s (%s)"), nomBlessure(x.type), nomGravite(x.gravite));
			snprintf(val, nv, L("Soigner %d cr", "Treat %d cr"), g_pilote.prixSoin(static_cast<size_t>(i - FIXES)));
		} else { snprintf(lib, nl, "%s", L("Remettre à zéro (test)", "Reset (test)")); snprintf(val, nv, "%s", L("Effacer", "Clear")); }
	}
	void agir(int i, int sens)
	{
		const int nb = static_cast<int>(g_pilote.blessures.size());
		if (i == 0) g_actif = !g_actif;
		else if (i == 1) { g_niveau = (g_niveau + sens + 3) % 3; g_pilote.intensite = NIVEAUX[g_niveau]; }
		else if (i == 2) g_hud = !g_hud;
		else if (i == L_POS_X) g_posX = std::clamp(std::round((g_posX + sens * PAS_POS) * 100.0f) / 100.0f, 0.0f, 1.0f - LARGEUR_HUD);
		else if (i == L_POS_Y) g_posY = std::clamp(std::round((g_posY + sens * PAS_POS) * 100.0f) / 100.0f, 0.0f, 0.95f);
		else if (i == L_POS_DEFAUT) { g_posX = POS_X_DEFAUT; g_posY = POS_Y_DEFAUT; message(L("POSITION PAR DÉFAUT", "DEFAULT POSITION"), GRIS, 2000); }
		else if (i < FIXES + nb) {
			const size_t k = static_cast<size_t>(i - FIXES);
			const int prix = g_pilote.prixSoin(k);
			journal("Soin : %s (%s), %d crédits simulés", NOMS_BLESSURES[0][g_pilote.blessures[k].type], NOMS_GRAVITE[0][g_pilote.blessures[k].gravite], prix);
			g_pilote.soigner(k); g_frais += prix;
			message(L("SOIGNÉ PAR LE MÉDECIN", "TREATED BY THE DOCTOR"), VERT, 2500);
		} else { g_pilote.blessures.clear(); g_pilote.fixerFatigue(0.0f); message(L("REMIS À ZÉRO", "RESET"), GRIS, 2000); journal("Remise à zéro"); }
		if (i == L_POS_X || i == L_POS_Y) g_prochaineSauvegarde = GetTickCount64() + 1000;   // touche maintenue : on sauve une fois arrêté
		else sauver();
		g_sel = std::clamp(g_sel, 0, nbLignes() - 1);
	}
	void dessinerMenu()
	{
		const int n = nbLignes();
		const float l = 0.42f, x = 0.5f - l / 2.0f, lh = 0.032f, h = 0.075f + n * lh + 0.06f;
		float y = 0.5f - h / 2.0f;
		rect(x, y, l, h, 0xF01B1B1B); rect(x, y, l, 0.004f, ACCENT);
		texte("MXB RIDER FATIGUE", x + 0.015f, y + 0.014f, TP * 1.3f, 0, BLANC, 2);
		texte(VERSION_TEST " - cross6200", x + l - 0.015f, y + 0.018f, TP * 0.8f, 2, ORANGE);
		y += 0.060f;
		for (int i = 0; i < n; ++i) {
			char lib[96], val[48]; ligneMenu(i, lib, sizeof(lib), val, sizeof(val));
			if (i == g_sel) rect(x + 0.006f, y - 0.004f, l - 0.012f, lh, 0x20FFFFFF);
			texte(lib, x + 0.015f, y, TP, 0, i == g_sel ? BLANC : GRIS);
			texte(val, x + l - 0.015f, y, TP, 2, i == g_sel ? ACCENT : GRIS);
			y += lh;
		}
		char b[128];
		snprintf(b, sizeof(b), L("Frais médicaux : %d cr (simulés)   Chutes : %d   Blessures : %d", "Medical bills: %d cr (simulated)   Crashes: %d   Injuries: %d"), g_frais, g_chutes, g_blessuresVie);
		texte(b, x + 0.015f, y + 0.008f, TP * 0.8f, 0, MUET);
		texte(L("Haut/Bas : choisir   Gauche/Droite/Entrée : changer   Ctrl+F7 : fermer", "Up/Down: choose   Left/Right/Enter: change   Ctrl+F7: close"),
		      x + 0.015f, y + 0.030f, TP * 0.75f, 0, MUET);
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
	g_fr = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH;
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
void RunInit(void*, int) {}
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
		const int i = g_pilote.chute(g_vitesse, g_hasard);
		if (i >= 0) {
			++g_blessuresVie;
			const Blessure& b = g_pilote.blessures[static_cast<size_t>(i)];
			char m[100]; snprintf(m, sizeof(m), L("BLESSURE : %s (%s)", "INJURY: %s (%s)"), nomBlessure(b.type), nomGravite(b.gravite));
			for (char* p = m; *p; ++p) {   // majuscules, accents CP1252 compris (é -> É)
				const unsigned char c = static_cast<unsigned char>(*p);
				*p = static_cast<char>(c >= 0xE0 && c <= 0xFE && c != 0xF7 ? c - 0x20 : toupper(c));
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
	if (choc > 2.5f && g_dernierChoc > 1.0f) { g_pilote.reception(choc); g_dernierChoc = 0.0f; }
	if (g_vitesse > 1.0f) {
		const bool avant = g_pilote.effets().brasTetanises;
		g_pilote.rouler(dt, d.m_fThrottle, std::max(d.m_fFrontBrake, d.m_fRearBrake), std::fabs(d.m_fSteer) / 30.0f);
		if (!avant && g_pilote.effets().brasTetanises) { message(L("BRAS TÉTANISÉS", "ARM PUMP"), ORANGE, 3500); journal("Bras tétanisés (fatigue %.0f %%)", g_pilote.fatigue()); }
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
