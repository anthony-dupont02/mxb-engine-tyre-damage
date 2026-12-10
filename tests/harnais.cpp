// Simule MX Bikes : charge mxb_engine_damage.dlo et mxb_engine_damage.dli comme le ferait le jeu.
// À lancer sous Windows (ou Wine) dans le dossier qui contient les deux fichiers.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "mxb_api.h"
#define INPUT_API_STRUCTURES_SEULEMENT
#include "input_api.h"
#include "etat_partage.h"
#include "effets_manette.h"
#include "pont.h"

#define CHARGER(mod, type, nom) reinterpret_cast<type>(reinterpret_cast<void*>(GetProcAddress(mod, nom)))
static int g_echecs = 0;
#define VERIFIER(c) do { if (!(c)) { printf("ECHEC ligne %d : %s\n", __LINE__, #c); ++g_echecs; } } while (0)

static bool fichierContient(const char* chemin, const char* attendu)
{
	FILE* fichier = nullptr;
	if (fopen_s(&fichier, chemin, "r") != 0) return false;
	bool trouve = false;
	char ligne[512];
	while (fgets(ligne, sizeof(ligne), fichier))
		if (strstr(ligne, attendu)) { trouve = true; break; }
	fclose(fichier);
	return trouve;
}

static bool fichierSetupPilotContient(const char* dossier, const char* dossierTest, const char* motif, const char* attendu)
{
	char chemin[MAX_PATH];
	snprintf(chemin, sizeof(chemin), "%s\\suspension_lab\\%s\\%s", dossier, dossierTest, motif);
	WIN32_FIND_DATAA fiche{};
	HANDLE recherche = FindFirstFileA(chemin, &fiche);
	if (recherche == INVALID_HANDLE_VALUE) return false;
	FindClose(recherche);
	snprintf(chemin, sizeof(chemin), "%s\\suspension_lab\\%s\\%s", dossier, dossierTest, fiche.cFileName);
	return fichierContient(chemin, attendu);
}

static bool rapportContient(const char* dossier, const char* attendu)
{
	return fichierSetupPilotContient(dossier, "rapports", "*.txt", attendu);
}

int main()
{
	HMODULE dlo = LoadLibraryA(".\\mxb_engine_damage.dlo");
	VERIFIER(dlo != nullptr);
	if (!dlo) return 1;

	auto modId = CHARGER(dlo, char* (*)(), "GetModID");
	auto dataV = CHARGER(dlo, int (*)(), "GetModDataVersion");
	auto intV  = CHARGER(dlo, int (*)(), "GetInterfaceVersion");
	auto startup = CHARGER(dlo, int (*)(char*), "Startup");
	auto shutdown = CHARGER(dlo, void (*)(), "Shutdown");
	auto drawInit = CHARGER(dlo, int (*)(int*, char**, int*, char**), "DrawInit");
	auto eventInit = CHARGER(dlo, void (*)(void*, int), "EventInit");
	auto eventDeinit = CHARGER(dlo, void (*)(), "EventDeinit");
	auto runInit = CHARGER(dlo, void (*)(void*, int), "RunInit");
	auto runStart = CHARGER(dlo, void (*)(), "RunStart");
	auto runDeinit = CHARGER(dlo, void (*)(), "RunDeinit");
	auto runStop = CHARGER(dlo, void (*)(), "RunStop");
	auto telem = CHARGER(dlo, void (*)(void*, int, float, float), "RunTelemetry");
	auto draw = CHARGER(dlo, void (*)(int, int*, void**, int*, void**), "Draw");

	VERIFIER(strcmp(modId(), "mxbikes") == 0 && dataV() == 8 && intV() == 9);

	char dossier[MAX_PATH], ini[MAX_PATH];
	snprintf(dossier, sizeof(dossier), ".\\sauvegarde-%lu-%llu", GetCurrentProcessId(), GetTickCount64());
	VERIFIER(CreateDirectoryA(dossier, nullptr));
	VERIFIER(startup(dossier) == 0);
	snprintf(ini, sizeof(ini), "%s\\mxb_engine_damage.ini", dossier);
	VERIFIER(GetFileAttributesA(ini) != INVALID_FILE_ATTRIBUTES);
	HANDLE pontParDefaut = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_BRIDGE_NAME);
	VERIFIER(!pontParDefaut);
	if (pontParDefaut) CloseHandle(pontParDefaut);

	int ns = 0, nf = 0; char* sprites = nullptr; char* polices = nullptr;
	drawInit(&ns, &sprites, &nf, &polices);
	VERIFIER(nf >= 1 && polices && strstr(polices, "mxb_engine_damage_data") != nullptr);

	SPluginsBikeEvent_t ev{};
	strcpy(ev.m_szBikeName, "Test 450; \"Solo\""); strcpy(ev.m_szTrackName, "Piste test");
	ev.m_iLimiter = 13000; ev.m_afEngineTemperatureAlarm[1] = 115.0f;
	eventInit(&ev, sizeof(ev));
	SPluginsBikeSession_t se{};
	runInit(&se, sizeof(se));
	runStart();

	// Lien avec la manette, comme le fait le .dli
	HMODULE parNom = GetModuleHandleA(MXB_CASSE_NOM_MODULE);
	VERIFIER(parNom == dlo);
	auto lire = CHARGER(parNom, FnLireEtat, MXB_CASSE_FONCTION);
	VERIFIER(lire != nullptr);

	SPluginsBikeData_t d{};
	d.m_iRPM = 8000; d.m_fSpeedometer = 15.0f; d.m_fEngineTemperature = 90.0f;
	d.m_aiWheelMaterial[0] = d.m_aiWheelMaterial[1] = 1;
	float t = 0.0f;
	for (int i = 0; i < 100; ++i) { t += 0.01f; telem(&d, sizeof(d), t, 0.5f); }
	EtatCasse e{};
	VERIFIER(lire(&e) == 1 && e.facteurGaz == 1.0f && e.actif == 1);

	// Données plus courtes que prévu (ancienne version du jeu) : pas de plantage
	unsigned char donneesCourtes[16]{};
	telem(donneesCourtes, sizeof(donneesCourtes), t, 0.5f);
	telem(nullptr, 0, t, 0.5f);

	// 180 s au rupteur : moteur cassé avec le barème du 450 4T.
	d.m_iRPM = 13000;
	for (int i = 0; i < 18000; ++i) {
		t += 0.01f;
		telem(&d, sizeof(d), t, 0.5f);
		if (i == 7199) {
			// Environ 54 % d'usure avec la télémétrie de ce scénario.
			VERIFIER(lire(&e) == 1 && e.facteurGaz > 0.91f && e.facteurGaz < 0.96f);
			short axes[6] = {0, 0, 0, 0, 0, 255};
			appliquerEffets(axes, e);
			VERIFIER(axes[AXE_RT] > 232 && axes[AXE_RT] < 245);
		}
	}
	VERIFIER(lire(&e) == 1 && e.facteurGaz == 0.0f);

	int nq = 0, nt = 0; void* q = nullptr; void* s = nullptr;
	draw(0, &nq, &q, &nt, &s);
	printf("Draw : %d rectangles, %d textes\n", nq, nt);
	VERIFIER(nq >= 4 && nt >= 4 && q && s);
	bool messageCasse = false;
	for (int i = 0; i < nt; ++i)
		if (strstr(static_cast<SPluginString_t*>(s)[i].m_szString, "MOTEUR CASS")) messageCasse = true;
	VERIFIER(messageCasse);
	draw(0, nullptr, nullptr, nullptr, nullptr); // pointeurs nuls : pas de plantage

	// En pause : plus d'effet sur la manette
	runStop();
	VERIFIER(lire(&e) == 0);

	runDeinit();
	VERIFIER(rapportContient(dossier, "gaz min. 0 % / frein avant min. 100 %"));
	VERIFIER(rapportContient(dossier, "Essai exclu : commandes reduites par les degats."));
	VERIFIER(fichierSetupPilotContient(dossier, "telemetrie", "*.csv", "position_piste;facteur_gaz;facteur_frein_av"));
	VERIFIER(fichierSetupPilotContient(dossier, "telemetrie", "*.csv", ";0.500000;1.0000;1.0000"));
	VERIFIER(fichierSetupPilotContient(dossier, "telemetrie", "*.csv", ";0.500000;0.0000;1.0000"));
	char historique[MAX_PATH];
	snprintf(historique, sizeof(historique), "%s\\suspension_lab\\historique.csv", dossier);
	VERIFIER(fichierContient(historique, ";conseil"));
	VERIFIER(fichierContient(historique, "[MXED:BRIDAGE] "));
	VERIFIER(fichierContient(historique, "\"Test 450; \"\"Solo\"\"\";"));

	// Retour au stand : réparation
	runInit(&se, sizeof(se)); runStart();
	d.m_iRPM = 8000; telem(&d, sizeof(d), t + 0.01f, 0.5f);
	VERIFIER(lire(&e) == 1 && e.facteurGaz == 1.0f);

	// Manette virtuelle
	HMODULE dli = LoadLibraryA(".\\mxb_engine_damage.dli");
	VERIFIER(dli != nullptr);
	if (dli) {
		auto version = CHARGER(dli, int (*)(), "Version");
		auto st = CHARGER(dli, int (*)(), "Startup");
		auto nb = CHARGER(dli, int (*)(), "GetNumControllers");
		auto info = CHARGER(dli, int (*)(int, SControllerInfo_t*), "GetControllerInfo");
		auto data = CHARGER(dli, int (*)(int, SControllerData_t*), "GetControllerData");
		auto sd = CHARGER(dli, void (*)(), "Shutdown");
		VERIFIER(version() == 4 && st() == 0);
		printf("Manettes detectees : %d\n", nb());
		SControllerInfo_t ci{};
		VERIFIER(info(0, &ci) == 0 || nb() == 0);
		SControllerData_t cd{};
		data(ci.m_iID, &cd);
		data(ci.m_iID, nullptr);
		data(12345, &cd);
		sd();
	}

	shutdown();
	VERIFIER(WritePrivateProfileStringA("general", "pont", "1", ini));
	VERIFIER(WritePrivateProfileStringA("general", "effets_commandes", "0", ini));
	VERIFIER(startup(dossier) == 0);
	HANDLE pontLecture = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_BRIDGE_NAME);
	VERIFIER(pontLecture);
	HANDLE pontEcriture = OpenFileMappingA(FILE_MAP_WRITE, FALSE, MXED_BRIDGE_NAME);
	if (pontEcriture) {
		void* vueEcriture = MapViewOfFile(pontEcriture, FILE_MAP_WRITE, 0, 0, sizeof(MXED_Bridge));
		VERIFIER(!vueEcriture);
		if (vueEcriture) UnmapViewOfFile(vueEcriture);
		CloseHandle(pontEcriture);
	}
	if (pontLecture) {
		const auto* vue = static_cast<const MXED_Bridge*>(MapViewOfFile(pontLecture, FILE_MAP_READ, 0, 0, sizeof(MXED_Bridge)));
		MXED_Bridge copie{};
		VERIFIER(vue && mxed_bridge_read(vue, &copie));
		eventInit(&ev, sizeof(ev));
		runInit(&se, sizeof(se));
		runStart();
		d.m_iRPM = 13000;
		for (int i = 0; i < 18000; ++i) telem(&d, sizeof(d), float(i) * 0.01f, 0.5f);
		VERIFIER(lire(&e) == 1 && e.facteurGaz == 1.0f);
		VERIFIER(vue && mxed_bridge_read(vue, &copie) && copie.engineBlown && copie.throttleFactor == 0.0f);
		shutdown();
		VERIFIER(vue && !mxed_bridge_read(vue, &copie));
		if (vue) UnmapViewOfFile(vue);
		CloseHandle(pontLecture);
	} else shutdown();

	// Rejouer le même type d'essai avec l'option désactivée.
	eventDeinit();
	snprintf(dossier, sizeof(dossier), ".\\sauvegarde-sans-filtre-%lu-%llu", GetCurrentProcessId(), GetTickCount64());
	VERIFIER(CreateDirectoryA(dossier, nullptr));
	char dossierLab[MAX_PATH], iniLab[MAX_PATH];
	snprintf(dossierLab, sizeof(dossierLab), "%s\\suspension_lab", dossier);
	VERIFIER(CreateDirectoryA(dossierLab, nullptr));
	snprintf(iniLab, sizeof(iniLab), "%s\\config.ini", dossierLab);
	VERIFIER(WritePrivateProfileStringA("options", "filtrer_commandes_reduites", "0", iniLab));
	VERIFIER(startup(dossier) == 0);
	eventInit(&ev, sizeof(ev));
	runInit(&se, sizeof(se));
	runStart();
	d.m_iRPM = 13000;
	for (int i = 0; i < 18000; ++i) telem(&d, sizeof(d), float(i) * 0.01f, 0.5f);
	runDeinit();
	VERIFIER(rapportContient(dossier, "gaz min. 0 % / frein avant min. 100 %"));
	VERIFIER(!rapportContient(dossier, "Essai exclu : commandes reduites par les degats."));
	snprintf(historique, sizeof(historique), "%s\\suspension_lab\\historique.csv", dossier);
	VERIFIER(fichierContient(historique, ";conseil"));
	VERIFIER(!fichierContient(historique, "[MXED:BRIDAGE] "));
	eventDeinit();
	shutdown();
	printf(g_echecs == 0 ? "HARNAIS : TOUT FONCTIONNE\n" : "HARNAIS : %d ECHEC(S)\n", g_echecs);
	return g_echecs;
}
