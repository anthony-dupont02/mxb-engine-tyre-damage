// ============================================================================
// manette.cpp - mxb_casse.dli (v3) : remplace la manette Xbox du jeu
//
// Copie fidèle du plugin officiel plugins\xinput64.dli de MX Bikes (mêmes
// noms "XInput 1..4", mêmes identifiants, mêmes données), avec en plus les
// dégâts calculés par mxb_casse.dlo : accélérateur bridé ou coupé, direction
// qui tremble ou tire d'un côté.
//
// Comme les identifiants sont les mêmes, les réglages de commandes existants
// du joueur restent valables : aucune commande à refaire.
// Le fichier officiel xinput64.dli doit être désactivé (renommé
// xinput64.dli.off) par INSTALLER.bat, sinon les deux manettes coexistent.
//
// Si mxb_casse.dlo n'est pas chargé, ou en pause, les valeurs passent sans
// aucune modification : la manette se comporte comme l'officielle.
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "input_api.h"
#include "etat_partage.h"
#include "effets_manette.h"

namespace
{
	// --- XInput (chargé dynamiquement) ----------------------------------------
	struct GamepadXI
	{
		WORD  wButtons;
		BYTE  bLeftTrigger;
		BYTE  bRightTrigger;
		SHORT sThumbLX;
		SHORT sThumbLY;
		SHORT sThumbRX;
		SHORT sThumbRY;
	};
	struct EtatXI { DWORD dwPacketNumber; GamepadXI Gamepad; };
	struct VibrationXI { WORD wLeftMotorSpeed; WORD wRightMotorSpeed; };
	typedef DWORD(WINAPI* FnXInputGetState)(DWORD, EtatXI*);
	typedef DWORD(WINAPI* FnXInputSetState)(DWORD, VibrationXI*);

	HMODULE g_xinput = nullptr;
	FnXInputGetState g_getState = nullptr;
	FnXInputSetState g_setState = nullptr;

	// --- Identité des manettes : identique au plugin officiel ------------------
	constexpr int NB_EMPLACEMENTS = 4;
	const char* const NOMS[NB_EMPLACEMENTS] = {"XInput 1", "XInput 2", "XInput 3", "XInput 4"};
	const char* const UUIDS[NB_EMPLACEMENTS] = {
		"47f219dc-2cb8-4afc-b670-56c637f64a5a",
		"9ade649d-3e55-4b84-a401-8df5d643b5af",
		"77149f68-773e-42d1-b31d-d74ad60ea477",
		"2eb88625-66b7-4c43-bf58-00b98906c06e",
	};

	// Ordre des 10 boutons du plugin officiel
	constexpr int NB_BOUTONS = 10;
	const WORD MASQUES_BOUTONS[NB_BOUTONS] = {
		0x0010, 0x0020,  // Start, Back
		0x0040, 0x0080,  // clic stick gauche, clic stick droit
		0x0100, 0x0200,  // LB, RB
		0x1000, 0x2000,  // A, B
		0x4000, 0x8000   // X, Y
	};

	// --- Manettes détectées (mis à jour à chaque image dans Update) -----------
	int g_nbManettes = 0;
	SControllerInfo_t g_infos[NB_EMPLACEMENTS];
	EtatXI g_etats[NB_EMPLACEMENTS];          // dernier état lu, par manette détectée
	int g_emplacements[NB_EMPLACEMENTS];      // emplacement XInput de chaque manette détectée

	// --- Lien avec mxb_casse.dlo ------------------------------------------------
	FnLireEtat g_lireEtat = nullptr;
	FnLireEtat2 g_lireEtat2 = nullptr;   // mod 1.1 : freins et vibrations
	FnBoutons g_boutons = nullptr;       // mod 2.1 : bouton du tear-off
	// Vibrations : celles demandées par le jeu, celles de la casse, et ce qui a été envoyé
	float g_vibJeu[4][2] = {};
	float g_vibCasse[2] = {};
	WORD  g_vibEnvoyee[4][2] = {};
	// Frein avant sur un bouton (RB)
	bool  g_freinBouton = false;
	float g_facteurFreinBouton = 1.0f;
	constexpr int BOUTON_RB = 5;   // ordre : Start, Back, LS, RS, LB, RB, A, B, X, Y
	ULONGLONG g_prochaineRechercheDlo = 0;
	bool g_dloSignale = false;

	// --- Journal ------------------------------------------------------------------
	FILE* g_log = nullptr;
	unsigned long g_nbData = 0;
	short g_dernierRT = 0;
	float g_dernierFacteur = 1.0f;
	int g_dernierNb = -1;
	ULONGLONG g_prochainBilan = 0;

	void journal(const char* format, ...)
	{
		if (!g_log) return;
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(g_log, "%02d:%02d:%02d ", st.wHour, st.wMinute, st.wSecond);
		va_list args; va_start(args, format); vfprintf(g_log, format, args); va_end(args);
		fprintf(g_log, "\n");
		fflush(g_log);
	}

	void ouvrirJournal()
	{
		if (g_log) return;
		char docs[MAX_PATH];
		if (SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, docs) != S_OK) return;
		char chemin[MAX_PATH];
		snprintf(chemin, sizeof(chemin), "%s\\PiBoSo\\MX Bikes\\mxb_engine_damage_manette.log", docs);
		fopen_s(&g_log, chemin, "w");
	}

	void journalPeriodique()
	{
		const ULONGLONG maintenant = GetTickCount64();
		if (maintenant < g_prochainBilan) return;
		g_prochainBilan = maintenant + 10000;
		journal("Bilan : %d manette(s), %lu lectures | g\xE2\x63hette droite envoy\xE9\x65 %d/255, puissance %.0f %%",
			g_nbManettes, g_nbData, g_dernierRT, g_dernierFacteur * 100.0f);
	}

	void chargerXInput()
	{
		if (g_getState) return;
		const char* dlls[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
		for (const char* nom : dlls) {
			g_xinput = LoadLibraryA(nom);   // (RC4 : LoadLibraryExA System32 retiré, faux positif DeepInstinct sur VirusTotal)
			if (!g_xinput) continue;
			g_getState = reinterpret_cast<FnXInputGetState>(reinterpret_cast<void*>(GetProcAddress(g_xinput, "XInputGetState")));
			g_setState = reinterpret_cast<FnXInputSetState>(reinterpret_cast<void*>(GetProcAddress(g_xinput, "XInputSetState")));
			if (g_getState) { journal("XInput charg\xE9 : %s", nom); return; }
			FreeLibrary(g_xinput);
			g_xinput = nullptr;
		}
		journal("ERREUR : XInput introuvable");
	}

	void remplirInfo(SControllerInfo_t& info, int emplacement)
	{
		memset(&info, 0, sizeof(info));
		snprintf(info.m_szName, sizeof(info.m_szName), "%s", NOMS[emplacement]);
		snprintf(info.m_szUUID, sizeof(info.m_szUUID), "%s", UUIDS[emplacement]);
		info.m_iID = emplacement + 1;
		info.m_iNumAxis = 4;
		for (int i = 0; i < 4; ++i) {
			info.m_aaiAxisRange[i][0] = -32768;
			info.m_aaiAxisRange[i][1] = 32767;
			info.m_aaiAxisRange[i][2] = 0;
		}
		info.m_iNumSliders = 2;
		info.m_aiSliderRange[0] = 255;
		info.m_aiSliderRange[1] = 255;
		info.m_iNumButtons = NB_BOUTONS;
		info.m_iNumPOV = 1;
		info.m_iNumDials = 0;
	}

	// Croix : 0 = relâchée, sinon angle (centièmes de degré) + 1, comme l'officiel
	unsigned short calculerPOV(WORD boutons)
	{
		float x = 0.0f, y = 0.0f;
		if (boutons & 0x0001) y = 1.0f;   // haut
		if (boutons & 0x0002) y = -1.0f;  // bas
		if (boutons & 0x0004) x = -1.0f;  // gauche
		if (boutons & 0x0008) x = 1.0f;   // droite
		if (std::sqrt(x * x + y * y) <= 0.5) return 0;
		double angle = std::atan2(x, y);
		if (angle < 0.0) angle += 6.283185308;
		return static_cast<unsigned short>(angle * 5729.578 + 1.0);
	}

	const char* g_moduleCasse = nullptr;   // module propre à Engine & Tyre Damage

	// Lit l'état de la casse (version 2 si possible). Retourne false si rien de valide.
	bool lireEtatCasse(EtatCasse2& etat)
	{
		etat = EtatCasse2{};
		etat.facteurFrein = 1.0f;
		// Vérifier à chaque fois que le module est toujours chargé
		if ((g_lireEtat || g_lireEtat2) && (!g_moduleCasse || !GetModuleHandleA(g_moduleCasse))) {
			g_lireEtat = nullptr; g_lireEtat2 = nullptr; g_boutons = nullptr;
		}
		if (!g_lireEtat && !g_lireEtat2) {
			const ULONGLONG maintenant = GetTickCount64();
			if (maintenant < g_prochaineRechercheDlo) return false;
			g_prochaineRechercheDlo = maintenant + 1000;
			const char* modules[1] = {MXB_CASSE_NOM_MODULE};
			for (const char* nom : modules) {
				HMODULE dlo = GetModuleHandleA(nom);
				if (!dlo) continue;
				g_lireEtat2 = reinterpret_cast<FnLireEtat2>(reinterpret_cast<void*>(GetProcAddress(dlo, MXB_CASSE_FONCTION2)));
				if (!g_lireEtat2)
					g_lireEtat = reinterpret_cast<FnLireEtat>(reinterpret_cast<void*>(GetProcAddress(dlo, MXB_CASSE_FONCTION)));
				g_boutons = reinterpret_cast<FnBoutons>(reinterpret_cast<void*>(GetProcAddress(dlo, MXB_CASSE_FONCTION_BOUTONS)));
				if (g_lireEtat || g_lireEtat2) { g_moduleCasse = nom; break; }
			}
			if ((g_lireEtat || g_lireEtat2) && !g_dloSignale) {
				journal("Lien \xE9tabli avec %s (%s)", g_moduleCasse, g_lireEtat2 ? "freins et vibrations" : "version 1");
				g_dloSignale = true;
			}
			if (!g_lireEtat && !g_lireEtat2) return false;
		}
		if (g_lireEtat2) return g_lireEtat2(&etat) != 0;
		return g_lireEtat(&etat.base) != 0;
	}

	// Envoie à la manette la plus forte des deux vibrations (jeu, casse)
	void envoyerVibration(int i)
	{
		if (!g_setState || i < 0 || i >= 4) return;
		float g = g_vibJeu[i][0], d = g_vibJeu[i][1];
		if (i == 0) { g = std::max(g, g_vibCasse[0]); d = std::max(d, g_vibCasse[1]); }
		const WORD wg = static_cast<WORD>(std::clamp(g, 0.0f, 1.0f) * 65535.0f);
		const WORD wd = static_cast<WORD>(std::clamp(d, 0.0f, 1.0f) * 65535.0f);
		if (wg == g_vibEnvoyee[i][0] && wd == g_vibEnvoyee[i][1]) return;
		VibrationXI v{};
		v.wLeftMotorSpeed = wg;
		v.wRightMotorSpeed = wd;
		if (g_setState(static_cast<DWORD>(g_emplacements[i]), &v) == 0) {
			g_vibEnvoyee[i][0] = wg;
			g_vibEnvoyee[i][1] = wd;
		}
	}

	int trouverParId(int id)
	{
		for (int i = 0; i < g_nbManettes; ++i)
			if (g_infos[i].m_iID == id) return i;
		return -1;
	}
}

// ============================================================================
// Interface des plugins d'entrée (version 4)
// ============================================================================
int Version()
{
	return 4;
}

int Startup()
{
	try {
		g_nbManettes = 0;
		ouvrirJournal();
		journal("mxb_engine_damage.dli 1.1 d\xE9marr\xE9 (interface version 4, remplace xinput64.dli)");
		chargerXInput();
	} catch (...) {}
	return 0; // 0 = plugin activé
}

void Shutdown()
{
	try {
		journal("mxb_engine_damage.dli arr\xEAt\xE9");
		// Ne pas laisser une manette vibrer après la fermeture du jeu
		if (g_setState) for (int i = 0; i < g_nbManettes && i < 4; ++i) {
			VibrationXI v{};
			g_setState(static_cast<DWORD>(g_emplacements[i]), &v);
		}
		if (g_xinput) { FreeLibrary(g_xinput); g_xinput = nullptr; g_getState = nullptr; g_setState = nullptr; }
		if (g_log) { fclose(g_log); g_log = nullptr; }
	} catch (...) {}
}

// Appelée à chaque image : détecte les manettes et lit leur état (comme l'officiel)
void Update()
{
	try {
		if (!g_getState) { g_nbManettes = 0; return; }
		int n = 0;
		for (int emplacement = 0; emplacement < NB_EMPLACEMENTS; ++emplacement) {
			EtatXI etat{};
			if (g_getState(static_cast<DWORD>(emplacement), &etat) != ERROR_SUCCESS) continue;
			remplirInfo(g_infos[n], emplacement);
			g_etats[n] = etat;
			g_emplacements[n] = emplacement;
			++n;
		}
		g_nbManettes = n;
		if (n != g_dernierNb) {
			journal("%d manette(s) Xbox d\xE9tect\xE9\x65(s)", n);
			g_dernierNb = n;
		}
		journalPeriodique();
	} catch (...) {}
}

int GetNumControllers()
{
	return g_nbManettes;
}

int GetControllerInfo(int _iIndex, SControllerInfo_t* _psInfo)
{
	if (_iIndex < 0 || _iIndex >= g_nbManettes || !_psInfo) return 1;
	memcpy(_psInfo, &g_infos[_iIndex], sizeof(SControllerInfo_t));
	return 0;
}

int GetControllerData(int _iID, SControllerData_t* _psData)
{
	try {
		const int i = trouverParId(_iID);
		if (i < 0 || !_psData) return 1;
		++g_nbData;

		const GamepadXI& g = g_etats[i].Gamepad;
		WORD boutons = g.wButtons;
		short valeurs[6] = {g.sThumbLX, g.sThumbLY, g.sThumbRX, g.sThumbRY,
		                    static_cast<short>(g.bLeftTrigger), static_cast<short>(g.bRightTrigger)};

		// Dégâts : seulement sur la première manette (celle du joueur)
		float facteur = 1.0f;
		if (i == 0) {
			EtatCasse2 etat{};
			if (lireEtatCasse(etat)) {
				appliquerEffets2(valeurs, etat);
				facteur = etat.base.facteurGaz;
				g_vibCasse[0] = etat.vibrationGauche;
				g_vibCasse[1] = etat.vibrationDroite;
				g_freinBouton = etat.base.actif && etat.axeFrein == AXE_FREIN_LT_RB;
				g_facteurFreinBouton = etat.facteurFrein;
				// 2.1 : le .dlo voit les boutons (tear-off) et dit lequel cacher au jeu
				if (g_boutons) boutons = static_cast<WORD>(boutons & ~g_boutons(g.wButtons));
			} else {
				g_vibCasse[0] = g_vibCasse[1] = 0.0f;
				g_freinBouton = false;
			}
			envoyerVibration(0);
			g_dernierRT = valeurs[AXE_RT];
			g_dernierFacteur = facteur;
		}

		memset(_psData, 0, sizeof(*_psData));
		for (int a = 0; a < 4; ++a) _psData->m_aiAxis[a] = valeurs[a];
		_psData->m_aiSlider[0] = valeurs[AXE_LT];
		_psData->m_aiSlider[1] = valeurs[AXE_RT];
		for (int b = 0; b < NB_BOUTONS; ++b)
			_psData->m_aiButton[b] = (boutons & MASQUES_BOUTONS[b]) ? 1 : 0;
		// Frein avant sur RB (bouton) : affaibli par impulsions
		if (i == 0 && g_freinBouton) {
			static float accu = 0.0f;
			_psData->m_aiButton[BOUTON_RB] = impulsionBouton(_psData->m_aiButton[BOUTON_RB] != 0, g_facteurFreinBouton, accu) ? 1 : 0;
		}
		_psData->m_aiPOV[0] = calculerPOV(boutons);
		return 0;
	} catch (...) {
		if (_psData) memset(_psData, 0, sizeof(*_psData));
	}
	return 1;
}

int SetControllerRumble(int _iID, float _fLeft, float _fRight)
{
	try {
		const int i = trouverParId(_iID);
		if (i < 0) return 1;
		if (i < 4) {
			g_vibJeu[i][0] = _fLeft;
			g_vibJeu[i][1] = _fRight;
			envoyerVibration(i);
		}
		return 0;
	} catch (...) {}
	return 1;
}
