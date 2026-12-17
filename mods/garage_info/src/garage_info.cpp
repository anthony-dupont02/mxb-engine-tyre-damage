// MXB Garage Info (TEST) - plugin MX Bikes séparé - cross6200 - GPL-3.0
// Ajoute à l'onglet « Autres » du Garage du jeu : l'usure des pièces (MXB Engine & Tyre Damage),
// le dernier conseil SetupPilot, la fatigue et les blessures (MXB Rider Fatigue) et une case
// pour activer / couper la casse.
//
// Comment (hors de l'API PiBoSo, choix assumé du joueur) :
//  1. Au lancement, copies des menus du jeu (garage.mnu, fichiers de langue .str, ui.pkz) avec
//     nos lignes, dans Documents\PiBoSo\MX Bikes\mxb_garage_info_menus. Le dossier du jeu
//     n'est jamais modifié.
//  2. Quand le jeu ouvre ces fichiers (CreateFileA / fopen de mxbikes.exe), il reçoit nos copies.
//  3. Les lignes contiennent un repère (~ETD07F~....). Un fil séparé le retrouve dans la mémoire
//     du jeu (hors piste seulement) et écrit le vrai texte à sa place, sans dépasser la place.
//  4. La case : quand sa valeur change sous la souris, on change [general] actif dans
//     mxb_engine_damage.ini (lu par le mod au début de chaque sortie en piste).
// Toute lecture / écriture de la mémoire passe par Read/WriteProcessMemory : une zone libérée
// entre-temps fait échouer l'appel au lieu de planter le jeu.
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include "mxb_api.h"
#include "garage_menus.h"
#include "pilote.h"

namespace
{
	#define NOM "mxb_garage_info"
	#define VERSION_TEST "0.6 test"

	char g_dossier[MAX_PATH] = "";       // Documents\PiBoSo\MX Bikes
	char g_copies[MAX_PATH] = "";        // ...\mxb_garage_info_menus
	char g_jeuMin[MAX_PATH] = "";        // 0.6 : dossier du jeu et de nos copies, en minuscules avec « \ »
	char g_copiesMin[MAX_PATH] = "";
	FILE* g_log = nullptr;
	CRITICAL_SECTION g_csLog;
	bool g_csPret = false;

	void journal(const char* f, ...)
	{
		if (!g_log || !g_csPret) return;
		EnterCriticalSection(&g_csLog);
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(g_log, "%02d:%02d:%02d ", st.wHour, st.wMinute, st.wSecond);
		va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a);
		fprintf(g_log, "\n"); fflush(g_log);
		LeaveCriticalSection(&g_csLog);
	}

	std::string lireFichier(const char* chemin, size_t max = 64u << 20)
	{
		std::string s;
		FILE* f = fopen(chemin, "rb");
		if (!f) return s;
		fseek(f, 0, SEEK_END);
		const long n = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (n > 0 && static_cast<size_t>(n) <= max) {
			s.resize(static_cast<size_t>(n));
			if (fread(&s[0], 1, s.size(), f) != s.size()) s.clear();
		}
		fclose(f);
		return s;
	}
	bool ecrireFichier(const std::string& chemin, const std::string& d)
	{
		FILE* f = fopen(chemin.c_str(), "wb");
		if (!f) return false;
		const bool ok = fwrite(d.data(), 1, d.size(), f) == d.size();
		return fclose(f) == 0 && ok;
	}
	// Efface nos copies en mémoire avant de les libérer : seuls les textes du jeu gardent le repère
	void effacer(std::string& s) { if (!s.empty()) SecureZeroMemory(&s[0], s.size()); s.clear(); }
	std::string minuscules(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32); return s; }

	// ================================================================================
	// 1. Copies des menus
	// ================================================================================
	struct Redirection { std::string nom; std::string copie; };   // nom en minuscules (« garage.mnu »)
	std::vector<Redirection> g_redirUi;   // fichiers du dossier ui du jeu
	std::string g_copiePkz;               // copie de ui.pkz (vide = pas de copie)

	// ui.pkz complété (garage.mnu et fichiers de langue) ; vide = rien à compléter ou archive illisible
	std::string patcherPkz(const std::string& z, int* nb)
	{
		std::vector<gm::EntreeZip> entrees;
		if (!gm::lireZip(z, entrees)) return std::string();
		std::map<std::string, std::string> rempl;
		for (const gm::EntreeZip& e : entrees) {
			const std::string n = minuscules(e.nom);
			if (n.rfind("ui/", 0) != 0) continue;
			const bool garage = n == "ui/garage.mnu", str = n.size() > 4 && n.compare(n.size() - 4, 4, ".str") == 0;
			if (!garage && !str) continue;
			std::string contenu;
			if (!gm::extraire(z, e, contenu)) { journal("ui.pkz : %s illisible", e.nom.c_str()); continue; }
			const std::string p = garage ? gm::patchGarage(contenu) : gm::patchStr(contenu, gm::langueFichier(e.nom.substr(3)));
			if (!p.empty()) rempl[e.nom] = p;
		}
		if (nb) *nb = static_cast<int>(rempl.size());
		std::string nz = rempl.empty() ? std::string() : gm::reconstruireZip(z, rempl);
		for (auto& x : rempl) effacer(x.second);
		return nz;
	}

	void preparerCopies(const std::string& jeu)
	{
		CreateDirectoryA(g_copies, nullptr);
		const std::string dossierUi = jeu + "\\ui\\";
		int nbStr = 0;
		// Fichiers du dossier ui (mod de menus, ou fichiers sortis de l'archive)
		{
			const std::string g = lireFichier((dossierUi + "garage.mnu").c_str());
			int boites = 0;
			std::string p = g.empty() ? std::string() : gm::patchGarage(g, &boites);
			if (!p.empty() && ecrireFichier(std::string(g_copies) + "\\garage.mnu", p)) {
				g_redirUi.push_back({"garage.mnu", std::string(g_copies) + "\\garage.mnu"});
				journal("ui\\garage.mnu : copie avec %d onglet(s) Autres complété(s)", boites);
			} else if (!g.empty()) journal("ui\\garage.mnu : onglets Autres introuvables ou déjà complétés, pas de copie");
			effacer(p);
			WIN32_FIND_DATAA fd;
			HANDLE h = FindFirstFileA((dossierUi + "*.str").c_str(), &fd);
			if (h != INVALID_HANDLE_VALUE) {
				do {
					if (strlen(fd.cFileName) > 60) continue;
					const std::string s = lireFichier((dossierUi + fd.cFileName).c_str(), 4u << 20);
					std::string ps = s.empty() ? std::string() : gm::patchStr(s, gm::langueFichier(fd.cFileName));
					const std::string dest = std::string(g_copies) + "\\" + fd.cFileName;
					if (!ps.empty() && ecrireFichier(dest, ps)) { g_redirUi.push_back({minuscules(fd.cFileName), dest}); ++nbStr; }
					effacer(ps);
				} while (FindNextFileA(h, &fd));
				FindClose(h);
			}
		}
		// Archive ui.pkz
		const std::string z = lireFichier((jeu + "\\ui.pkz").c_str());
		int nbPkz = 0;
		std::string nz = z.empty() ? std::string() : patcherPkz(z, &nbPkz);
		const std::string dest = std::string(g_copies) + "\\ui.pkz";
		if (z.empty()) journal("ui.pkz introuvable ou illisible (%s)", (jeu + "\\ui.pkz").c_str());
		else if (!nz.empty() && ecrireFichier(dest, nz)) { g_copiePkz = dest; journal("ui.pkz : copie avec %d fichier(s) complété(s)", nbPkz); }
		effacer(nz);
		journal("dossier ui : %d redirection(s) (%d fichier(s) de langue)", static_cast<int>(g_redirUi.size()), nbStr);
	}

	// 0.6 : un autre plugin (ex. MXRP Ragdoll) donne au jeu SA copie des menus (ui.pkz, garage.mnu,
	// fichier de langue) ailleurs que dans le dossier du jeu. On complète alors SA copie (une fois,
	// gardée en cache) au lieu de la remplacer par la nôtre : ses menus et nos lignes cohabitent.
	CRITICAL_SECTION g_csAutres;
	bool g_csAutresPret = false;
	std::map<std::string, std::string> g_autres;   // chemin source (minuscules) -> notre copie ("" = rien à faire)
	const char* copieAutre(const char* chemin, const std::string& cle, const char* nomFichier)
	{
		if (!g_csAutresPret || !g_copies[0]) return nullptr;
		EnterCriticalSection(&g_csAutres);
		auto it = g_autres.find(cle);
		if (it == g_autres.end()) {
			std::string copie;
			const std::string src = lireFichier(chemin);
			std::string p;
			int nb = 0;
			if (!src.empty()) {
				if (!strcmp(nomFichier, "ui.pkz")) p = patcherPkz(src, &nb);
				else if (!strcmp(nomFichier, "garage.mnu")) p = gm::patchGarage(src, &nb);
				else p = gm::patchStr(src, gm::langueFichier(nomFichier));
			}
			if (!p.empty()) {
				const std::string dossier = std::string(g_copies) + "\\autres";
				CreateDirectoryA(dossier.c_str(), nullptr);
				char nom[MAX_PATH];
				snprintf(nom, sizeof nom, "%s\\%08x_%s", dossier.c_str(), static_cast<unsigned>(std::hash<std::string>{}(cle)), nomFichier);
				if (ecrireFichier(nom, p)) copie = nom;
			}
			effacer(p);
			journal("copie d'un autre plugin %s : %s", chemin, copie.empty() ? "rien à compléter, laissée telle quelle" : "complétée");
			it = g_autres.emplace(cle, copie).first;
		}
		const char* r = it->second.empty() ? nullptr : it->second.c_str();
		LeaveCriticalSection(&g_csAutres);
		return r;
	}
	// Ce fichier de langue fait-il partie de ceux du jeu (français.str, english.str...) ?
	bool langueDuJeu(const char* nomFichier)
	{
		for (const Redirection& x : g_redirUi) if (x.nom == nomFichier) return true;
		return false;
	}

	// Chemin à donner au jeu à la place de « chemin » (nullptr = le sien)
	std::atomic<int> g_ouvertures{0}, g_remplacees{0};
	// 0.4 : heure de la dernière ouverture de fichier du jeu. On n'écrit rien dans sa mémoire tant
	// qu'il charge (menus, motos, pilote) : le 16/12, une écriture pendant le chargement l'a fait planter.
	std::atomic<unsigned long long> g_derniereOuverture{0};
	const char* redirection(const char* chemin)
	{
		g_derniereOuverture = GetTickCount64();
		if (!chemin) return nullptr;
		const size_t n = strnlen(chemin, MAX_PATH);
		if (n < 6 || n >= MAX_PATH) return nullptr;
		char b[MAX_PATH];
		for (size_t i = 0; i <= n; ++i) {
			char c = chemin[i];
			if (c == '/') c = '\\';
			if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
			b[i] = c;
		}
		const char* base = strrchr(b, '\\');
		const char* nomFichier = base ? base + 1 : b;
		const size_t ln = strlen(nomFichier);
		const bool interessant = (ln > 4 && (!strcmp(nomFichier + ln - 4, ".mnu") || !strcmp(nomFichier + ln - 4, ".str") || !strcmp(nomFichier + ln - 4, ".pkz")));
		if (!interessant) return nullptr;
		const int k = ++g_ouvertures;
		const char* r = nullptr;
		// Chemin complet (C:\...) hors du dossier du jeu et hors de nos copies : copie d'un autre plugin
		const bool absolu = n > 2 && b[1] == ':';
		const bool dansJeu = absolu && g_jeuMin[0] && !strncmp(b, g_jeuMin, strlen(g_jeuMin));
		const bool dansNosCopies = absolu && g_copiesMin[0] && !strncmp(b, g_copiesMin, strlen(g_copiesMin));
		const bool autrePlugin = absolu && !dansJeu && !dansNosCopies;
		const bool menuOuLangue = !strcmp(nomFichier, "ui.pkz") || !strcmp(nomFichier, "garage.mnu") || (ln > 4 && !strcmp(nomFichier + ln - 4, ".str") && langueDuJeu(nomFichier));
		if (autrePlugin && menuOuLangue) r = copieAutre(chemin, b, nomFichier);
		else if (!strcmp(nomFichier, "ui.pkz")) r = (dansNosCopies || g_copiePkz.empty()) ? nullptr : g_copiePkz.c_str();
		else if (base) {
			// dossier parent = « ui » ?
			const char* p = base;
			const char* debut = p;
			while (debut > b && debut[-1] != '\\') --debut;
			if (p - debut == 2 && debut[0] == 'u' && debut[1] == 'i')
				for (const Redirection& x : g_redirUi)
					if (x.nom == nomFichier) { r = x.copie.c_str(); break; }
		}
		if (r) ++g_remplacees;
		if (k <= 120) journal("ouverture %s%s", chemin, r ? "  -> copie du plugin" : "");
		return r;
	}

	// ================================================================================
	// 2. Détournement des ouvertures de fichiers de mxbikes.exe (table d'imports)
	// ================================================================================
	using CreateFileAFn = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
	using FopenFn = FILE*(__cdecl*)(const char*, const char*);
	CreateFileAFn g_vraiCreateFileA = nullptr;
	FopenFn g_vraiFopen = nullptr;
	void** g_caseCfa = nullptr;
	void** g_caseFopen = nullptr;

	HANDLE WINAPI crochetCreateFileA(LPCSTR p, DWORD acces, DWORD partage, LPSECURITY_ATTRIBUTES sa, DWORD creation, DWORD attributs, HANDLE modele)
	{
		const char* r = (!(acces & (GENERIC_WRITE | GENERIC_ALL)) && creation == OPEN_EXISTING) ? redirection(p) : nullptr;
		return g_vraiCreateFileA(r ? r : p, acces, partage, sa, creation, attributs, modele);
	}
	FILE* __cdecl crochetFopen(const char* p, const char* mode)
	{
		const bool lecture = mode && mode[0] == 'r' && !strchr(mode, '+');
		const char* r = lecture ? redirection(p) : nullptr;
		return g_vraiFopen(r ? r : p, mode);
	}

	// Case de la table d'imports de mxbikes.exe pour dll!fonction (par le nom, pas l'adresse :
	// si un autre plugin a déjà détourné la fonction, on passe par lui)
	void** caseImport(const char* dll, const char* fonction)
	{
		auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleA(nullptr));
		if (!base) return nullptr;
		auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
		auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
		const IMAGE_DATA_DIRECTORY& rep = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
		if (!rep.VirtualAddress) return nullptr;
		for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + rep.VirtualAddress); d->Name; ++d) {
			if (_stricmp(reinterpret_cast<const char*>(base + d->Name), dll) != 0 || !d->OriginalFirstThunk) continue;
			auto* noms = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
			auto* cases = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
			for (; noms->u1.AddressOfData; ++noms, ++cases) {
				if (IMAGE_SNAP_BY_ORDINAL(noms->u1.Ordinal)) continue;
				auto* nom = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + noms->u1.AddressOfData);
				if (!strcmp(reinterpret_cast<const char*>(nom->Name), fonction)) return reinterpret_cast<void**>(&cases->u1.Function);
			}
		}
		return nullptr;
	}
	bool poser(void** c, void* crochet, void** ancien)
	{
		DWORD vieux;
		if (!c || !VirtualProtect(c, sizeof(void*), PAGE_READWRITE, &vieux)) return false;
		*ancien = *c;
		InterlockedExchangePointer(c, crochet);
		VirtualProtect(c, sizeof(void*), vieux, &vieux);
		return true;
	}
	void retirer(void** c, void* crochet, void* ancien)
	{
		DWORD vieux;
		if (!c || !ancien || *c != crochet || !VirtualProtect(c, sizeof(void*), PAGE_READWRITE, &vieux)) return;   // un autre l'a remplacé : on n'y touche pas
		InterlockedExchangePointer(c, ancien);
		VirtualProtect(c, sizeof(void*), vieux, &vieux);
	}

	// ================================================================================
	// 3. Données affichées
	// ================================================================================
	char g_moto[100] = "";
	std::atomic<bool> g_enPiste{false};
	std::atomic<bool> g_fin{false};
	HANDLE g_fil = nullptr;

	std::string chemin(const char* nom) { return std::string(g_dossier) + "\\" + nom; }
	float lireFloat(const char* section, const char* cle, const std::string& ini, float defaut)
	{
		char b[64];
		GetPrivateProfileStringA(section, cle, "", b, sizeof(b), ini.c_str());
		return b[0] ? static_cast<float>(atof(b)) : defaut;
	}

	std::string dernierRapport()
	{
		std::string meilleur; FILETIME t{};
		for (const char* sous : {"suspension_lab\\rapports\\", "mxb_garage\\rapports\\"}) {
			const std::string dossier = chemin(sous);
			WIN32_FIND_DATAA fd;
			HANDLE h = FindFirstFileA((dossier + "*.txt").c_str(), &fd);
			if (h == INVALID_HANDLE_VALUE) continue;
			do {
				if (CompareFileTime(&fd.ftLastWriteTime, &t) > 0) { t = fd.ftLastWriteTime; meilleur = dossier + fd.cFileName; }
			} while (FindNextFileA(h, &fd));
			FindClose(h);
		}
		return meilleur;
	}

	// Message court affiché à la place du résultat (ex. « pièce en bon état »)
	std::string g_message; ULONGLONG g_finMessage = 0;
	std::string cheminGarageIni() { return chemin("mxb_engine_damage_garage.ini"); }

	gm::Donnees lireDonnees()
	{
		gm::Donnees d;
		const std::string ini = chemin("mxb_engine_damage.ini");
		d.etdActif = GetPrivateProfileIntA("general", "actif", 1, ini.c_str()) != 0;
		d.moto = g_moto;
		// État des pièces écrit par MXB Engine & Tyre Damage (3.0 RC7) pour la moto de l'épreuve
		const std::string g = cheminGarageIni();
		char b[200];
		GetPrivateProfileStringA("etat", "moto", "", b, sizeof(b), g.c_str());
		d.etatConnu = !d.moto.empty() && d.moto == b;
		if (d.etatConnu) {
			d.economie = GetPrivateProfileIntA("etat", "economie", 0, g.c_str()) != 0;
			d.credits = static_cast<int>(GetPrivateProfileIntA("etat", "credits", 0, g.c_str()));
			d.commandees = static_cast<int>(GetPrivateProfileIntA("etat", "commandees", 0, g.c_str()));
			d.heures = lireFloat("etat", "heures", g, 0.0f);
			for (int k = 0; k < gm::NB_PIECES; ++k) {
				char cle[16]; snprintf(cle, sizeof(cle), "p%02d", k);
				GetPrivateProfileStringA("etat", cle, "", b, sizeof(b), g.c_str());
				int utile = 0, prix = 0, lu = 0;
				if (sscanf(b, "%d|%d|%n", &utile, &prix, &lu) >= 2 && lu > 0) {
					d.pieces[k].connue = true; d.pieces[k].utile = utile != 0; d.pieces[k].prix = prix;
					d.pieces[k].etat = gm::asciiCp1252(b + lu);
				}
				// 0.5 : qualités (posée | choisie), écrites par E&TD 3.1
				snprintf(cle, sizeof(cle), "q%02d", k);
				GetPrivateProfileStringA("etat", cle, "", b, sizeof(b), g.c_str());
				int qp = 0, qc = 0;
				if (sscanf(b, "%d|%d", &qp, &qc) == 2) { d.pieces[k].posee = qp; d.pieces[k].choisie = qc; }
			}
			GetPrivateProfileStringA("demande", "moto", "", b, sizeof(b), g.c_str());
			if (d.moto == b) d.cochees = static_cast<int>(GetPrivateProfileIntA("demande", "pieces", 0, g.c_str()));
			GetPrivateProfileStringA("resultat", "texte", "", b, sizeof(b), g.c_str());
			d.resultat = gm::asciiCp1252(b);
		}
		if (GetTickCount64() < g_finMessage) d.message = g_message;
		const std::string rapport = dernierRapport();
		if (!rapport.empty()) d.setup = gm::lireRapport(lireFichier(rapport.c_str(), 1u << 20));
		// Pilote (MXB Rider Fatigue) : état enregistré + temps passé depuis (repos, guérison)
		const std::string rider = chemin("mxb_rider_fatigue.ini");
		if (GetFileAttributesA(rider.c_str()) != INVALID_FILE_ATTRIBUTES) {
			d.piloteConnu = true;
			pilote::ModelePilote m;
			m.fixerFatigue(lireFloat("pilote", "fatigue", rider, 0.0f));
			const int nb = std::clamp(static_cast<int>(GetPrivateProfileIntA("pilote", "nb", 0, rider.c_str())), 0, pilote::MAX_BLESSURES);
			for (int i = 0; i < nb; ++i) {
				char k[16], b[64]; snprintf(k, sizeof(k), "b%d", i);
				GetPrivateProfileStringA("pilote", k, "", b, sizeof(b), rider.c_str());
				pilote::Blessure x; double r = 0.0;
				if (sscanf(b, "%d,%d,%lf,%d", &x.type, &x.gravite, &r, &x.cote) == 4 && x.type >= 0 && x.type < pilote::NB_TYPES && x.gravite >= 1 && x.gravite <= 3) {
					x.restant = std::clamp(r, 0.0, pilote::DUREE_GUERISON[pilote::GRAVE]);
					m.blessures.push_back(x);
				}
			}
			char h[32]; GetPrivateProfileStringA("pilote", "horodatage", "0", h, sizeof(h), rider.c_str());
			const long long avant = atoll(h), maintenant = static_cast<long long>(time(nullptr));
			if (avant > 0 && maintenant > avant) {
				const double ecoule = static_cast<double>(std::min<long long>(maintenant - avant, 30LL * 24 * 3600));
				m.reposer(ecoule); m.tempsReel(ecoule);
			}
			d.fatigue = m.fatigue();
			for (const pilote::Blessure& x : m.blessures) d.blessures.push_back({x.type, x.gravite, x.restant});
		}
		return d;
	}

	// ================================================================================
	// 4. Lignes et case dans la mémoire du jeu
	// ================================================================================
	struct Emplacement { uintptr_t adresse; size_t place; int ligne; char langue; std::string ecrit; };
	std::vector<Emplacement> g_emplacements;
	std::vector<uintptr_t> g_zones;         // zones mémoire où des lignes / la case ont été vues
	struct Case { uintptr_t adresse; uint32_t valeur; int id; };   // id -1 = activer / couper, 0..16 = pièce
	// Nom de case à l'adresse p : -1 activer / couper, 0..16 pièce, -2 autre chose
	int idCase(const unsigned char* p, size_t n)
	{
		const size_t lc = strlen(gm::NOM_CASE) + 1, lp = strlen(gm::PREFIXE_CASE_PIECE);
		if (n >= lc && !memcmp(p, gm::NOM_CASE, lc)) return -1;
		if (n >= lp + 3 && !memcmp(p, gm::PREFIXE_CASE_PIECE, lp) && p[lp] >= '0' && p[lp] <= '9' && p[lp + 1] >= '0' && p[lp + 1] <= '9' && p[lp + 2] == 0) {
			const int k = (p[lp] - '0') * 10 + (p[lp + 1] - '0');
			return k < gm::NB_PIECES ? k : -2;
		}
		return -2;
	}
	std::vector<Case> g_cases;
	uint32_t g_valeurs[gm::NB_PIECES + 1] = {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};   // dernière valeur vue par case (2 = jamais)
	constexpr size_t DECALAGE_VALEUR = 64;  // valeur d'une case du jeu : 64 octets après son nom

	bool copier(void* dst, uintptr_t src, size_t n)
	{
		SIZE_T lu = 0;
		return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(src), dst, n, &lu) && lu == n;
	}
	bool ecrire(uintptr_t dst, const void* src, size_t n)
	{
		SIZE_T ecrit = 0;
		return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(dst), src, n, &ecrit) && ecrit == n;
	}
	bool zoneValide(const MEMORY_BASIC_INFORMATION& m)
	{
		return m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && (m.Protect & PAGE_READWRITE) && !(m.Protect & PAGE_GUARD) && m.RegionSize < (size_t(64) << 20);
	}

	constexpr size_t MORCEAU = 256 * 1024, RECOUVREMENT = 128;
	std::vector<unsigned char> g_tampon(MORCEAU + RECOUVREMENT);

	void ajouterZone(uintptr_t base) { if (std::find(g_zones.begin(), g_zones.end(), base) == g_zones.end() && g_zones.size() < 32) g_zones.push_back(base); }

	// Textes déjà écrits par nous (longueur fixe, finis par des espaces) : le jeu en refait des
	// copies quand il affiche l'onglet ; on les retrouve par leur contenu exact.
	constexpr size_t LONGUEUR_TEXTE = static_cast<size_t>(gm::LARGEUR_MARQUE) - 1;
	struct Origine { int ligne; char langue; };
	std::unordered_map<std::string, Origine> g_connus;
	std::string fixe(std::string t)
	{
		if (t.size() > LONGUEUR_TEXTE - 3) t.resize(LONGUEUR_TEXTE - 3);
		t.append(LONGUEUR_TEXTE - t.size(), ' ');
		return t;
	}

	void chercherDans(uintptr_t base, size_t taille, std::vector<Emplacement>& lignes, std::vector<Case>& cases, bool copies = false)
	{
		for (size_t off = 0; off < taille; off += MORCEAU) {
			if (g_fin || g_enPiste) return;   // en piste : on arrête (reprise plus tard)
			size_t n = std::min(taille - off, MORCEAU + RECOUVREMENT);
			SIZE_T lu = 0;
			if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(base + off), g_tampon.data(), n, &lu)) { if (!lu) continue; }
			if (lu < n) n = lu;
			const unsigned char* p = g_tampon.data();
			const size_t limite = std::min(n, MORCEAU);   // un repère qui commence dans le recouvrement sera vu au morceau suivant
			for (size_t i = 0; i < limite;) {
				const void* q = memchr(p + i, '~', limite - i);
				const void* q2 = memchr(p + i, 'I', limite - i);
				if (!q && !q2) break;
				size_t j = std::min(q ? static_cast<size_t>(static_cast<const unsigned char*>(q) - p) : n,
				                    q2 ? static_cast<size_t>(static_cast<const unsigned char*>(q2) - p) : n);
				int ligne; char langue;
				if (p[j] == '~' && gm::lireMarque(reinterpret_cast<const char*>(p + j), n - j, ligne, langue)) {
					size_t place = 0;
					while (j + place < n && p[j + place] && place < 200) ++place;
					if (j + place < n && p[j + place] == 0 && place >= 12 && lignes.size() < 200)
						lignes.push_back({base + off + j, place + 1, ligne, langue, std::string(reinterpret_cast<const char*>(p + j), place)});
					ajouterZone(base);
				} else if (p[j] == 'I' && j + DECALAGE_VALEUR + 4 <= n) {
					const int id = idCase(p + j, n - j);
					uint32_t v; memcpy(&v, p + j + DECALAGE_VALEUR, 4);
					if (id >= -1 && v <= 1 && cases.size() < 200) { cases.push_back({base + off + j, v, id}); ajouterZone(base); }
				}
				i = j + 1;
			}
			// Copies de nos textes (zones connues seulement : rapide)
			if (copies && !g_connus.empty()) {
				for (size_t i = LONGUEUR_TEXTE; i < n;) {
					const void* q = memchr(p + i, 0, n - i);
					if (!q) break;
					const size_t j = static_cast<size_t>(static_cast<const unsigned char*>(q) - p);
					if (j >= LONGUEUR_TEXTE && j - LONGUEUR_TEXTE < limite && p[j - 1] == ' ' && p[j - 2] == ' ' && p[j - 3] == ' ') {
						const auto k = g_connus.find(std::string(reinterpret_cast<const char*>(p + j - LONGUEUR_TEXTE), LONGUEUR_TEXTE));
						if (k != g_connus.end() && lignes.size() < 400)
							lignes.push_back({base + off + j - LONGUEUR_TEXTE, LONGUEUR_TEXTE + 1, k->second.ligne, k->second.langue, k->first});
					}
					i = j + 1;
				}
			}
		}
	}
	// Toute la mémoire du jeu (quelques secondes, dans ce fil) ou seulement les zones connues
	void chercher(bool toutes, std::vector<Emplacement>& lignes, std::vector<Case>& cases)
	{
		if (!toutes) {
			for (uintptr_t z : std::vector<uintptr_t>(g_zones)) {
				MEMORY_BASIC_INFORMATION m;
				if (VirtualQuery(reinterpret_cast<void*>(z), &m, sizeof(m)) == sizeof(m) && reinterpret_cast<uintptr_t>(m.BaseAddress) == z && zoneValide(m))
					chercherDans(z, m.RegionSize, lignes, cases, true);
			}
			return;
		}
		MEMORY_BASIC_INFORMATION m;
		uintptr_t a = 0x10000;
		const uintptr_t fin = sizeof(void*) == 8 ? uintptr_t(1) << 40 : 0x7FFF0000u;
		while (a < fin && !g_fin && VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof(m)) == sizeof(m)) {
			const uintptr_t base = reinterpret_cast<uintptr_t>(m.BaseAddress), bout = base + m.RegionSize;
			if (zoneValide(m)) chercherDans(base, m.RegionSize, lignes, cases);
			if (bout <= a) break;
			a = bout;
		}
	}

	// Écrit le texte d'une ligne si l'emplacement contient toujours ce qu'on y a laissé
	constexpr ULONGLONG CALME_MS = 10000;
	std::vector<uintptr_t> g_adressesNotees;   // 0.4 : diagnostic, première écriture à chaque adresse
	bool mettreAJour(Emplacement& e, const std::string& texte)
	{
		std::string actuel(e.ecrit.size() + 1, '\0');
		if (!copier(&actuel[0], e.adresse, actuel.size()) || actuel.compare(0, e.ecrit.size(), e.ecrit) != 0 || actuel.back() != '\0') return false;
		if (texte == e.ecrit) return true;
		std::string t = texte.substr(0, e.place - 1);
		t.push_back('\0');
		if (std::find(g_adressesNotees.begin(), g_adressesNotees.end(), e.adresse) == g_adressesNotees.end() && g_adressesNotees.size() < 400) {
			g_adressesNotees.push_back(e.adresse);
			MEMORY_BASIC_INFORMATION m = {};
			VirtualQuery(reinterpret_cast<void*>(e.adresse), &m, sizeof(m));
			journal("écriture n°%d : 0x%llx (zone 0x%llx +0x%llx, %zu octets, ligne %d%c)", static_cast<int>(g_adressesNotees.size()),
			        static_cast<unsigned long long>(e.adresse), static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(m.AllocationBase)),
			        static_cast<unsigned long long>(e.adresse - reinterpret_cast<uintptr_t>(m.AllocationBase)), t.size(), e.ligne, e.langue);
		}
		if (!ecrire(e.adresse, t.data(), t.size())) return false;
		t.pop_back();
		e.ecrit = t;
		return true;
	}

	bool sourisSur(const gm::Rect& r)
	{
		HWND w = GetForegroundWindow();
		DWORD pid = 0;
		if (w) GetWindowThreadProcessId(w, &pid);
		POINT pt; RECT rc;
		if (!w || pid != GetCurrentProcessId() || !GetCursorPos(&pt) || !ScreenToClient(w, &pt) || !GetClientRect(w, &rc) || rc.right <= 0 || rc.bottom <= 0) return false;
		const float x = static_cast<float>(pt.x) / rc.right, y = static_cast<float>(pt.y) / rc.bottom;
		return x >= r.x0 - 0.01f && x <= r.x1 + 0.01f && y >= r.y0 - 0.01f && y <= r.y1 + 0.01f;
	}
	gm::Rect rectCase(int id) { return id < 0 ? gm::Rect{0.0125f, gm::Y_CASE, 0.5125f, gm::Y_CASE + 0.022222f} : gm::rectPiece(id); }
	void message(const std::string& m) { g_message = m; g_finMessage = GetTickCount64() + 4000; }

	// Clic sur une case : activer / couper, ou cocher / décocher une pièce à changer.
	// Un même clic peut être vu deux fois (case recréée par le jeu) : on en garde un par 0,7 s.
	ULONGLONG g_dernierClic[gm::NB_PIECES + 1] = {};
	void clic(int id)
	{
		const ULONGLONG t = GetTickCount64();
		if (t - g_dernierClic[id + 1] < 700) return;
		g_dernierClic[id + 1] = t;
		if (id < 0) {
			const std::string ini = chemin("mxb_engine_damage.ini");
			const bool actif = GetPrivateProfileIntA("general", "actif", 1, ini.c_str()) != 0;
			WritePrivateProfileStringA("general", "actif", actif ? "0" : "1", ini.c_str());
			journal("Garage : casse et usure %s", actif ? "coupées" : "activées");
			return;
		}
		const gm::Donnees d = lireDonnees();
		const bool fr = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH;
		const int bit = gm::BITS_PIECES[id];
		if (!d.etatConnu) { message(fr ? "Sors une fois en piste avec cette moto d'abord" : "Ride this bike once first"); return; }
		if (d.commandees & bit) { message(std::string(gm::nomPiece(id, fr)) + (fr ? " : deja commandee" : ": already ordered")); return; }
		if (!d.pieces[id].utile && !(d.cochees & bit)) { message(std::string(gm::nomPiece(id, fr)) + (fr ? " : en bon etat" : ": in good shape")); return; }
		const int coche = d.cochees ^ bit;
		const std::string g = cheminGarageIni();
		char v[16]; snprintf(v, sizeof(v), "%d", coche);
		WritePrivateProfileStringA("demande", "moto", g_moto, g.c_str());
		WritePrivateProfileStringA("demande", "pieces", v, g.c_str());
		journal("Garage : %s %s", gm::nomPiece(id, true), (coche & bit) ? "cochée" : "décochée");
	}

	// Cases trouvées par une recherche : une case recréée par le jeu après un clic arrive avec
	// l'autre valeur ; si la souris est dessus, c'est ce clic.
	bool ajouterCases(const std::vector<Case>& c)
	{
		bool clique = false;
		for (const Case& x : c) {
			if (std::any_of(g_cases.begin(), g_cases.end(), [&](const Case& k) { return k.adresse == x.adresse; })) continue;
			g_cases.push_back(x);
			uint32_t& avant = g_valeurs[x.id + 1];
			if (avant <= 1 && x.valeur != avant && sourisSur(rectCase(x.id))) { clic(x.id); clique = true; }
			avant = x.valeur;
		}
		return clique;
	}

	DWORD WINAPI filGarage(LPVOID)
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
		const ULONGLONG debut = GetTickCount64();
		ULONGLONG prochaineRecherche = debut + 4000, prochainesDonnees = 0, prochainesCopies = 0;
		int recherches = 0, copiesJournal = 0;
		bool attenteNotee = false;
		std::vector<std::string> textes[2];   // [0] français, [1] anglais
		while (!g_fin) {
			Sleep(150);
			if (g_enPiste) continue;   // en piste : rien (pas de ralentissement)
			const ULONGLONG t = GetTickCount64();
			// 0.4 : le jeu charge encore (fichier ouvert il y a moins de 10 s, ou moins de 20 s après le démarrage)
			if (t - g_derniereOuverture.load() < CALME_MS || t - debut < 20000) {
				if (!attenteNotee) { journal("attente : le jeu charge encore, aucune écriture dans sa mémoire"); attenteNotee = true; }
				continue;
			}
			if (attenteNotee) { journal("le jeu a fini de charger : reprise"); attenteNotee = false; }
			bool changement = false, perdu = false;
			// La case : un clic change sa valeur (le jeu la recrée parfois : on la recherche alors)
			for (size_t i = 0; i < g_cases.size(); ++i) {
				unsigned char nom[24] = {}; uint32_t v = 2;
				if (!copier(nom, g_cases[i].adresse, sizeof(nom)) || idCase(nom, sizeof(nom)) != g_cases[i].id || !copier(&v, g_cases[i].adresse + DECALAGE_VALEUR, 4) || v > 1) {
					g_cases.erase(g_cases.begin() + static_cast<long>(i)); --i; perdu = true; continue;
				}
				if (v != g_cases[i].valeur) {
					g_cases[i].valeur = v;
					g_valeurs[g_cases[i].id + 1] = v;
					if (sourisSur(rectCase(g_cases[i].id))) { clic(g_cases[i].id); changement = true; }
				}
			}
			if (changement || t >= prochainesDonnees) {
				gm::Donnees d = lireDonnees();
				d.fr = true; textes[0] = gm::lignes(d);
				d.fr = false; textes[1] = gm::lignes(d);
				if (g_connus.size() > 3000) g_connus.clear();
				for (int lg = 0; lg < 2; ++lg)
					for (size_t k = 0; k < textes[lg].size(); ++k) {
						if (!gm::ligneUtilisee(static_cast<int>(k))) continue;
						textes[lg][k] = fixe(textes[lg][k]);
						g_connus[textes[lg][k]] = {static_cast<int>(k), lg ? 'E' : 'F'};
					}
				prochainesDonnees = t + 2000;
			}
			// Lignes : mise à jour ; emplacement perdu = on cherche à nouveau
			for (size_t i = 0; i < g_emplacements.size(); ++i) {
				Emplacement& e = g_emplacements[i];
				const std::vector<std::string>& tx = textes[e.langue == 'F' ? 0 : 1];
				if (static_cast<size_t>(e.ligne) >= tx.size()) continue;
				if (!mettreAJour(e, tx[static_cast<size_t>(e.ligne)])) { g_emplacements.erase(g_emplacements.begin() + static_cast<long>(i)); --i; perdu = true; }
			}
			if ((perdu || changement || t >= prochainesCopies) && !g_zones.empty()) {
				std::vector<Emplacement> l; std::vector<Case> c;
				chercher(false, l, c);
				int nouvelles = 0;
				for (auto& x : l)
					if (std::none_of(g_emplacements.begin(), g_emplacements.end(), [&](const Emplacement& k) { return k.adresse == x.adresse; })) {
						const std::vector<std::string>& tx = textes[x.langue == 'F' ? 0 : 1];
						if (static_cast<size_t>(x.ligne) < tx.size()) mettreAJour(x, tx[static_cast<size_t>(x.ligne)]);
						g_emplacements.push_back(x);
						++nouvelles;
					}
				if (nouvelles && ++copiesJournal <= 30) journal("%d copie(s) de lignes retrouvée(s) (%d suivies)", nouvelles, static_cast<int>(g_emplacements.size()));
				if (ajouterCases(c)) prochainesDonnees = 0;
				prochainesCopies = GetTickCount64() + 2500;
			}
			if ((g_emplacements.empty() || g_cases.empty()) && t >= prochaineRecherche) {
				const ULONGLONG t0 = GetTickCount64();
				std::vector<Emplacement> l; std::vector<Case> c;
				chercher(true, l, c);
				++recherches;
				for (auto& x : l) if (std::none_of(g_emplacements.begin(), g_emplacements.end(), [&](const Emplacement& k) { return k.adresse == x.adresse; })) g_emplacements.push_back(x);
				if (ajouterCases(c)) prochainesDonnees = 0;
				if (recherches <= 20 || !l.empty())
					journal("recherche n°%d dans la mémoire du jeu : %d ligne(s), %d case(s) trouvée(s) en %.1f s (ouvertures de menus vues : %d, remplacées : %d)",
					        recherches, static_cast<int>(l.size()), static_cast<int>(c.size()), (GetTickCount64() - t0) / 1000.0, g_ouvertures.load(), g_remplacees.load());
				// rien trouvé : de moins en moins souvent (le jeu n'a peut-être pas pris nos copies)
				prochaineRecherche = GetTickCount64() + (l.empty() ? std::min<ULONGLONG>(120000, 10000ULL * static_cast<ULONGLONG>(recherches)) : 30000);
			}
		}
		return 0;
	}
}

// ============================================================================
// Interface PiBoSo
// ============================================================================
char* GetModID() { static char id[] = "mxbikes"; return id; }
int GetModDataVersion() { return 8; }
int GetInterfaceVersion() { return 9; }

int Startup(char* _szSavePath)
{
	InitializeCriticalSection(&g_csLog); g_csPret = true;
	if (_szSavePath) snprintf(g_dossier, sizeof(g_dossier), "%s", _szSavePath);
	snprintf(g_copies, sizeof(g_copies), "%s\\" NOM "_menus", g_dossier);
	char c[MAX_PATH]; snprintf(c, sizeof(c), "%s\\" NOM ".log", g_dossier);
	{   // 0.4 : garder le journal du démarrage précédent (utile après un plantage)
		char ancien[MAX_PATH]; snprintf(ancien, sizeof(ancien), "%s\\" NOM "_precedent.log", g_dossier);
		MoveFileExA(c, ancien, MOVEFILE_REPLACE_EXISTING);
	}
	g_log = fopen(c, "w");
	journal("MXB Garage Info " VERSION_TEST " (cross6200) démarré");
	char exe[MAX_PATH] = "";
	GetModuleFileNameA(nullptr, exe, sizeof(exe));
	std::string jeu = exe;
	const size_t p = jeu.find_last_of("\\/");
	jeu = p == std::string::npos ? std::string(".") : jeu.substr(0, p);
	journal("jeu : %s", jeu.c_str());
	{   // 0.6 : pour reconnaître les copies des menus faites par d'autres plugins
		auto min = [](const std::string& x, char* d) {
			size_t i = 0;
			for (; i < x.size() && i + 2 < MAX_PATH; ++i) { char c = x[i] == '/' ? '\\' : x[i]; d[i] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }
			d[i++] = '\\'; d[i] = 0;
		};
		min(jeu, g_jeuMin); min(g_copies, g_copiesMin);
		InitializeCriticalSection(&g_csAutres); g_csAutresPret = true;
	}
	preparerCopies(jeu);
	if (!g_redirUi.empty() || !g_copiePkz.empty()) {
		g_caseCfa = caseImport("KERNEL32.dll", "CreateFileA");
		g_caseFopen = caseImport("MSVCR90.dll", "fopen");
		const bool a = poser(g_caseCfa, reinterpret_cast<void*>(&crochetCreateFileA), reinterpret_cast<void**>(&g_vraiCreateFileA));
		const bool b = poser(g_caseFopen, reinterpret_cast<void*>(&crochetFopen), reinterpret_cast<void**>(&g_vraiFopen));
		journal("ouvertures de fichiers suivies : CreateFileA %s, fopen %s", a ? "oui" : "non", b ? "oui" : "non");
	}
	g_fil = CreateThread(nullptr, 0, filGarage, nullptr, 0, nullptr);
	return 0;
}
void Shutdown()
{
	g_fin = true;
	if (g_fil) { WaitForSingleObject(g_fil, 3000); CloseHandle(g_fil); g_fil = nullptr; }
	retirer(g_caseCfa, reinterpret_cast<void*>(&crochetCreateFileA), reinterpret_cast<void*>(g_vraiCreateFileA));
	retirer(g_caseFopen, reinterpret_cast<void*>(&crochetFopen), reinterpret_cast<void*>(g_vraiFopen));
	journal("Arrêt (ouvertures de menus vues : %d, remplacées : %d)", g_ouvertures.load(), g_remplacees.load());
	if (g_log) { fclose(g_log); g_log = nullptr; }
}
void EventInit(void* _pData, int _iDataSize)
{
	if (_pData && _iDataSize >= static_cast<int>(sizeof(SPluginsBikeEvent_t))) {
		const auto* e = static_cast<const SPluginsBikeEvent_t*>(_pData);
		snprintf(g_moto, sizeof(g_moto), "%s", e->m_szBikeName);
		journal("épreuve : %s", g_moto);
	}
}
void EventDeinit() {}
void RunInit(void*, int) { g_enPiste = true; }
void RunDeinit() { g_enPiste = false; }
void RunStart() {}
void RunStop() {}
void RunTelemetry(void*, int, float, float) {}
int DrawInit(int* _piNumSprites, char** _pszSpriteName, int* _piNumFonts, char** _pszFontName)
{
	if (_piNumSprites) *_piNumSprites = 0;
	if (_pszSpriteName) *_pszSpriteName = nullptr;
	if (_piNumFonts) *_piNumFonts = 0;
	if (_pszFontName) *_pszFontName = nullptr;
	return 0;
}
void Draw(int, int* _piNumQuads, void**, int* _piNumString, void**)
{
	if (_piNumQuads) *_piNumQuads = 0;
	if (_piNumString) *_piNumString = 0;
}
