// MXB Visual Damage (TEST, étape 1 : repérage) - plugin MX Bikes séparé - cross6200 - GPL-3.0
//
// But final : casse visible (plastiques qui cassent ou tombent, guidon tordu, rayures, boue,
// radiateur, échappement, jantes) d'après la casse simulée par MXB Engine & Tyre Damage.
// Cette étape 1 sert seulement à REPÉRER les pièces de chaque moto :
//  - le plugin suit ce que le jeu envoie à la carte graphique (textures, maillages, appels de
//    dessin) via les fonctions OpenGL importées par mxbikes.exe ;
//  - en mode repérage (Ctrl+F9), Page préc. / Page suiv. choisissent un morceau de la moto, qui
//    est caché à l'écran : tu vois tout de suite de quelle pièce il s'agit ;
//  - Début / Fin lui donnent une catégorie (garde-boue AV, guidon, radiateur...), enregistrée
//    dans Documents\PiBoSo\MX Bikes\mxb_visual_damage\profils\<moto>.ini.
// Hors du mode repérage, le plugin ne change RIEN à l'image. Pas de réseau.
// Comme MXRP Ragdoll ou MXB Damage, il sort de l'API des plugins PiBoSo (choix du joueur).
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "mxb_api.h"
#include "reperage.h"

namespace
{
	#define NOM "mxb_visual_damage"
	#define VERSION_TEST "0.7 test (reperage)"

	bool g_fr = true;
	inline const char* L(const char* fr, const char* en) { return g_fr ? fr : en; }

	char g_dossier[MAX_PATH] = "";
	FILE* g_log = nullptr;
	CRITICAL_SECTION g_cs;   // journal + données partagées (fil de rendu / clavier)

	void journal(const char* f, ...)
	{
		if (!g_log) return;
		EnterCriticalSection(&g_cs);
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(g_log, "%02d:%02d:%02d ", st.wHour, st.wMinute, st.wSecond);
		va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a);
		fprintf(g_log, "\n"); fflush(g_log);
		LeaveCriticalSection(&g_cs);
	}

	// ================================================================================
	// Détournement des fonctions OpenGL de mxbikes.exe (table d'imports, par le nom)
	// ================================================================================
	void** caseImport(const char* dll, const char* fonction)
	{
		auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleA(nullptr));
		if (!base) return nullptr;
		auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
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
	struct Crochet { const char* nom; void* crochet; void** vrai; void** caseIat; };
	bool poser(Crochet& c)
	{
		c.caseIat = caseImport("OPENGL32.dll", c.nom);
		DWORD vieux;
		if (!c.caseIat || !VirtualProtect(c.caseIat, sizeof(void*), PAGE_READWRITE, &vieux)) return false;
		*c.vrai = *c.caseIat;
		InterlockedExchangePointer(c.caseIat, c.crochet);
		VirtualProtect(c.caseIat, sizeof(void*), vieux, &vieux);
		return true;
	}
	void retirer(Crochet& c)
	{
		DWORD vieux;
		if (!c.caseIat || !*c.vrai || *c.caseIat != c.crochet || !VirtualProtect(c.caseIat, sizeof(void*), PAGE_READWRITE, &vieux)) return;
		InterlockedExchangePointer(c.caseIat, *c.vrai);
		VirtualProtect(c.caseIat, sizeof(void*), vieux, &vieux);
	}

	// --- Fonctions d'origine
	using PDrawElements = void(APIENTRY*)(GLenum, GLsizei, GLenum, const void*);
	using PBindTexture = void(APIENTRY*)(GLenum, GLuint);
	using PTexImage2D = void(APIENTRY*)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
	using PGetProc = PROC(WINAPI*)(LPCSTR);
	using PGetFloatv = void(APIENTRY*)(GLenum, GLfloat*);
	using PBindBuffer = void(APIENTRY*)(GLenum, GLuint);
	using PBufferData = void(APIENTRY*)(GLenum, ptrdiff_t, const void*, GLenum);
	using PDrawRange = void(APIENTRY*)(GLenum, GLuint, GLuint, GLsizei, GLenum, const void*);
	using PDrawRangeBase = void(APIENTRY*)(GLenum, GLuint, GLuint, GLsizei, GLenum, const void*, GLint);
	using PCompTex = void(APIENTRY*)(GLenum, GLint, GLenum, GLsizei, GLsizei, GLint, GLsizei, const void*);
	using PActiveTex = void(APIENTRY*)(GLenum);

	PDrawElements g_vDrawElements = nullptr;
	PBindTexture g_vBindTexture = nullptr;
	PTexImage2D g_vTexImage2D = nullptr;
	PGetProc g_vGetProc = nullptr;
	PGetFloatv g_vGetFloatv = nullptr;
	using PGetBooleanv = void(APIENTRY*)(GLenum, GLboolean*);
	PGetBooleanv g_vGetBooleanv = nullptr;
	PBindBuffer g_vBindBuffer = nullptr;
	PBufferData g_vBufferData = nullptr;
	PDrawRange g_vDrawRange = nullptr;
	PDrawRangeBase g_vDrawRangeBase = nullptr;
	PCompTex g_vCompTex = nullptr;
	PActiveTex g_vActiveTex = nullptr;

	constexpr GLenum TAMPON_SOMMETS = 0x8892, TAMPON_INDICES = 0x8893, TEXTURE0 = 0x84C0;
	uint32_t empreinteRelue(GLenum cible, GLuint id);
	std::atomic<bool> g_extensionsBranchees{false};

	// --- État suivi (fil de rendu du jeu)
	std::unordered_map<GLuint, uint32_t> g_empTextures, g_empTampons;
	GLuint g_texture0 = 0, g_sommets = 0, g_indices = 0;
	GLenum g_unite = TEXTURE0;
	std::atomic<uint64_t> g_image{0};
	std::atomic<bool> g_reperage{false};
	std::atomic<uint32_t> g_dessins{0}, g_dessinsImage{0};
	// Compteurs de l'image en cours / précédente (diagnostic) : par fonction, 2D/ombres, proches
	enum { C_ELEMENTS, C_RANGE, C_RANGE_BASE, C_ORTHO, C_PROCHE, C_LOIN, C_TEX, C_VBO, C_SANS_COULEUR, NB_C };
	std::atomic<uint32_t> g_cpt[NB_C];
	uint32_t g_cptImage[NB_C] = {};
	vd::Proches g_proches;
	vd::Signature g_cachee;            // pièce cachée en ce moment (repérage)
	std::atomic<bool> g_cacher{false};
	std::atomic<bool> g_seul{true};    // true : seul le morceau choisi reste visible ; false : lui seul est caché
	constexpr float DISTANCE_MOTO = 6.0f;   // m de la caméra : moto, pilote (vue derrière ou casque)

	void dessin(int fonction, GLsizei nombre, const void* indices, bool& sauter)
	{
		sauter = false;
		++g_dessins;
		if (!g_reperage) return;
		++g_cpt[fonction];
		vd::Signature s;
		{
			const auto t = g_empTextures.find(g_texture0);
			s.texture = t == g_empTextures.end() ? 0 : t->second;
			auto v = g_empTampons.find(g_sommets);
			if (v == g_empTampons.end() && g_sommets) v = g_empTampons.emplace(g_sommets, empreinteRelue(TAMPON_SOMMETS, g_sommets)).first;
			s.sommets = v == g_empTampons.end() ? 0 : v->second;
			auto i = g_empTampons.find(g_indices);
			if (i == g_empTampons.end() && g_indices) i = g_empTampons.emplace(g_indices, empreinteRelue(TAMPON_INDICES, g_indices)).first;
			s.indices = i == g_empTampons.end() ? 0 : i->second;
		}
		if (s.texture) ++g_cpt[C_TEX];
		// Un morceau = sa forme (maillage + plage d'indices). Le jeu dessine parfois le même morceau
		// avec une autre texture (propre / sale...) : on ne la compte pas dans la signature.
		s.texture = 0;
		if (s.sommets) ++g_cpt[C_VBO];
		s.nombre = static_cast<uint32_t>(nombre);
		s.debut = g_indices ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(indices)) : 0;
		float m[16] = {}, p[16] = {};
		if (g_vGetFloatv) { g_vGetFloatv(GL_MODELVIEW_MATRIX, m); g_vGetFloatv(GL_PROJECTION_MATRIX, p); }
		// projection en perspective seulement : pas l'interface 2D ni les passes d'ombre (orthographiques)
		if (std::fabs(p[11]) < 0.5f) { ++g_cpt[C_ORTHO]; return; }
		const float d = std::sqrt(m[12] * m[12] + m[13] * m[13] + m[14] * m[14]);
		if (!(std::isfinite(d) && d < DISTANCE_MOTO)) ++g_cpt[C_LOIN];
		else {
			// Passe sans couleur (profondeur seule, ombre) : pas listée (elle ne se voit pas), mais
			// cachée avec son morceau, sinon elle masquerait le morceau affiché seul.
			GLboolean cm[4] = {1, 1, 1, 1};
			if (g_vGetBooleanv) g_vGetBooleanv(GL_COLOR_WRITEMASK, cm);
			const bool couleur = cm[0] || cm[1] || cm[2] || cm[3];
			if (couleur) ++g_cpt[C_PROCHE]; else ++g_cpt[C_SANS_COULEUR];
			EnterCriticalSection(&g_cs);
			if (couleur) g_proches.noter(s, d, g_image);
			// Mode « seul » : on ne saute que les dessins en couleur des autres morceaux. Les passes de
			// profondeur restent (le jeu dessine ensuite la couleur « à profondeur égale » : sans elles,
			// le morceau choisi ne s'afficherait pas).
			if (g_cacher) sauter = g_seul ? (couleur && !(s == g_cachee)) : s == g_cachee;
			LeaveCriticalSection(&g_cs);
		}
	}

	void APIENTRY crDrawElements(GLenum mode, GLsizei n, GLenum type, const void* ind)
	{
		bool sauter; dessin(C_ELEMENTS, n, ind, sauter);
		if (!sauter) g_vDrawElements(mode, n, type, ind);
	}
	void APIENTRY crDrawRange(GLenum mode, GLuint a, GLuint b, GLsizei n, GLenum type, const void* ind)
	{
		bool sauter; dessin(C_RANGE, n, ind, sauter);
		if (!sauter) g_vDrawRange(mode, a, b, n, type, ind);
	}
	void APIENTRY crDrawRangeBase(GLenum mode, GLuint a, GLuint b, GLsizei n, GLenum type, const void* ind, GLint base)
	{
		bool sauter; dessin(C_RANGE_BASE, n, ind, sauter);
		if (!sauter) g_vDrawRangeBase(mode, a, b, n, type, ind, base);
	}
	void brancherExtensions();
	void APIENTRY crBindTexture(GLenum cible, GLuint id)
	{
		if (!g_extensionsBranchees) brancherExtensions();
		if (cible == GL_TEXTURE_2D && g_unite == TEXTURE0) g_texture0 = id;
		g_vBindTexture(cible, id);
	}
	void APIENTRY crActiveTex(GLenum unite) { g_unite = unite; g_vActiveTex(unite); }
	size_t tailleTexture(GLsizei l, GLsizei h, GLenum format, GLenum type)
	{
		size_t comp = format == GL_RGBA || format == 0x80E1 /*BGRA*/ ? 4 : format == GL_RGB || format == 0x80E0 /*BGR*/ ? 3 : format == GL_LUMINANCE_ALPHA ? 2 : 1;
		size_t octet = type == GL_UNSIGNED_BYTE ? 1 : type == GL_FLOAT ? 4 : 2;
		return static_cast<size_t>(std::max(l, 0)) * static_cast<size_t>(std::max(h, 0)) * comp * octet;
	}
	void APIENTRY crTexImage2D(GLenum cible, GLint niveau, GLint interne, GLsizei l, GLsizei h, GLint bord, GLenum format, GLenum type, const void* p)
	{
		if (cible == GL_TEXTURE_2D && niveau == 0 && g_unite == TEXTURE0 && g_texture0)
			g_empTextures[g_texture0] = vd::empreinte(p, p ? tailleTexture(l, h, format, type) : 0) ^ static_cast<uint32_t>(l * 31 + h);
		g_vTexImage2D(cible, niveau, interne, l, h, bord, format, type, p);
	}
	void APIENTRY crCompTex(GLenum cible, GLint niveau, GLenum interne, GLsizei l, GLsizei h, GLint bord, GLsizei taille, const void* p)
	{
		if (cible == GL_TEXTURE_2D && niveau == 0 && g_unite == TEXTURE0 && g_texture0)
			g_empTextures[g_texture0] = vd::empreinte(p, p ? static_cast<size_t>(std::max(taille, 0)) : 0) ^ static_cast<uint32_t>(l * 31 + h);
		g_vCompTex(cible, niveau, interne, l, h, bord, taille, p);
	}
	void APIENTRY crBindBuffer(GLenum cible, GLuint id)
	{
		if (cible == TAMPON_SOMMETS) g_sommets = id;
		else if (cible == TAMPON_INDICES) g_indices = id;
		g_vBindBuffer(cible, id);
	}
	void APIENTRY crBufferData(GLenum cible, ptrdiff_t taille, const void* p, GLenum usage)
	{
		const GLuint id = cible == TAMPON_SOMMETS ? g_sommets : cible == TAMPON_INDICES ? g_indices : 0;
		if (id) g_empTampons[id] = vd::empreinte(p, p && taille > 0 ? static_cast<size_t>(taille) : 0);
		g_vBufferData(cible, taille, p, usage);
	}

	// Extensions OpenGL : le jeu les demande à wglGetProcAddress, on lui donne nos versions
	std::atomic<int> g_extensions{0};
	struct ExtensionSuivie { const char* n; void** vrai; void* crochet; };
	const ExtensionSuivie EXTENSIONS[] = {
		{"glBindBufferARB", reinterpret_cast<void**>(&g_vBindBuffer), reinterpret_cast<void*>(&crBindBuffer)},
		{"glBindBuffer", reinterpret_cast<void**>(&g_vBindBuffer), reinterpret_cast<void*>(&crBindBuffer)},
		{"glBufferDataARB", reinterpret_cast<void**>(&g_vBufferData), reinterpret_cast<void*>(&crBufferData)},
		{"glBufferData", reinterpret_cast<void**>(&g_vBufferData), reinterpret_cast<void*>(&crBufferData)},
		{"glDrawRangeElementsEXT", reinterpret_cast<void**>(&g_vDrawRange), reinterpret_cast<void*>(&crDrawRange)},
		{"glDrawRangeElements", reinterpret_cast<void**>(&g_vDrawRange), reinterpret_cast<void*>(&crDrawRange)},
		{"glDrawRangeElementsBaseVertex", reinterpret_cast<void**>(&g_vDrawRangeBase), reinterpret_cast<void*>(&crDrawRangeBase)},
		{"glCompressedTexImage2DARB", reinterpret_cast<void**>(&g_vCompTex), reinterpret_cast<void*>(&crCompTex)},
		{"glCompressedTexImage2D", reinterpret_cast<void**>(&g_vCompTex), reinterpret_cast<void*>(&crCompTex)},
		{"glActiveTextureARB", reinterpret_cast<void**>(&g_vActiveTex), reinterpret_cast<void*>(&crActiveTex)},
		{"glActiveTexture", reinterpret_cast<void**>(&g_vActiveTex), reinterpret_cast<void*>(&crActiveTex)},
	};
	PROC WINAPI crGetProc(LPCSTR nom)
	{
		PROC r = g_vGetProc(nom);
		if (!r || !nom || reinterpret_cast<uintptr_t>(nom) < 0x10000) return r;
		for (const ExtensionSuivie& e : EXTENSIONS)
			if (!strcmp(nom, e.n)) {
				// une seule fonction d'origine par crochet (si le jeu demande les deux noms, on garde la première)
				if (!*e.vrai) *e.vrai = reinterpret_cast<void*>(r);
				else if (*e.vrai != reinterpret_cast<void*>(r)) return r;
				++g_extensions;
				journal("extension suivie : %s", nom);
				return reinterpret_cast<PROC>(e.crochet);
			}
		return r;
	}
	Crochet g_crochets[] = {
		{"glDrawElements", reinterpret_cast<void*>(&crDrawElements), reinterpret_cast<void**>(&g_vDrawElements), nullptr},
		{"glBindTexture", reinterpret_cast<void*>(&crBindTexture), reinterpret_cast<void**>(&g_vBindTexture), nullptr},
		{"glTexImage2D", reinterpret_cast<void*>(&crTexImage2D), reinterpret_cast<void**>(&g_vTexImage2D), nullptr},
		{"wglGetProcAddress", reinterpret_cast<void*>(&crGetProc), reinterpret_cast<void**>(&g_vGetProc), nullptr},
	};
	bool g_crochetsPoses = false;

	// Le jeu a souvent demandé ses extensions (dessins 3D, tampons) AVANT le chargement du plugin
	// et gardé leurs adresses dans ses variables : on remplace ces adresses, dans les zones
	// modifiables de mxbikes.exe, par nos versions. À faire dans le fil de rendu (contexte actif).
	void brancherExtensions()
	{
		if (g_extensionsBranchees.exchange(true) || !g_vGetProc) return;
		auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleA(nullptr));
		auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
		IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
		for (const ExtensionSuivie& e : EXTENSIONS) {
			void* vrai = reinterpret_cast<void*>(g_vGetProc(e.n));
			if (!vrai) continue;
			if (*e.vrai && *e.vrai != vrai) continue;   // l'autre nom de la même fonction, déjà branché
			int remplaces = 0;
			for (unsigned k = 0; k < nt->FileHeader.NumberOfSections; ++k) {
				if (!(sec[k].Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
				auto* debut = reinterpret_cast<void**>(base + sec[k].VirtualAddress);
				const size_t n = std::max(sec[k].Misc.VirtualSize, sec[k].SizeOfRawData) / sizeof(void*);
				for (size_t i = 0; i < n; ++i) {
					if (debut[i] != vrai) continue;
					DWORD vieux;
					if (!VirtualProtect(&debut[i], sizeof(void*), PAGE_READWRITE, &vieux)) continue;
					InterlockedExchangePointer(&debut[i], e.crochet);
					VirtualProtect(&debut[i], sizeof(void*), vieux, &vieux);
					++remplaces;
				}
			}
			if (!*e.vrai) *e.vrai = vrai;
			if (remplaces) g_extensions += remplaces;
			journal("extension %s : %d adresse(s) du jeu remplacée(s)", e.n, remplaces);
		}
	}

	// Tampon envoyé avant le branchement : on relit son contenu une fois (mode repérage seulement)
	using PGetBufParam = void(APIENTRY*)(GLenum, GLenum, GLint*);
	using PGetBufSub = void(APIENTRY*)(GLenum, ptrdiff_t, ptrdiff_t, void*);
	uint32_t empreinteRelue(GLenum cible, GLuint id)
	{
		static PGetBufParam param = nullptr; static PGetBufSub lire = nullptr; static bool cherche = false;
		if (!cherche) {
			cherche = true;
			param = reinterpret_cast<PGetBufParam>(reinterpret_cast<void*>(g_vGetProc("glGetBufferParameterivARB")));
			lire = reinterpret_cast<PGetBufSub>(reinterpret_cast<void*>(g_vGetProc("glGetBufferSubDataARB")));
		}
		if (!param || !lire || !id) return 0;
		GLint taille = 0;
		param(cible, 0x8764 /*GL_BUFFER_SIZE*/, &taille);
		if (taille <= 0) return 0;
		std::vector<unsigned char> d(static_cast<size_t>(taille));
		const size_t t = d.size();
		if (t <= 8192) lire(cible, 0, static_cast<ptrdiff_t>(t), d.data());
		else { lire(cible, 0, 4096, d.data()); lire(cible, static_cast<ptrdiff_t>(t - 4096), 4096, d.data() + t - 4096); }
		return vd::empreinte(d.data(), t);
	}

	// ================================================================================
	// Repérage : choix au clavier, catégories, profil par moto
	// ================================================================================
	char g_moto[100] = "";
	uint64_t g_imageActivation = 0;
	vd::Profil g_profil;
	int g_choix = 0;
	std::vector<vd::Vu> g_liste;
	bool g_touches[256] = {};

	std::string cheminProfil()
	{
		return std::string(g_dossier) + "\\" NOM "\\profils\\" + vd::nomFichier(g_moto[0] ? g_moto : "moto") + ".ini";
	}
	void chargerProfil()
	{
		std::string t;
		if (FILE* f = fopen(cheminProfil().c_str(), "rb")) {
			char b[4096]; size_t n;
			while ((n = fread(b, 1, sizeof(b), f)) > 0) t.append(b, n);
			fclose(f);
		}
		g_profil = vd::Profil::lire(t);
		journal("profil %s : %d pièce(s) classée(s)", cheminProfil().c_str(), static_cast<int>(g_profil.categories.size()));
	}
	void sauverProfil()
	{
		const std::string d1 = std::string(g_dossier) + "\\" NOM, d2 = d1 + "\\profils";
		CreateDirectoryA(d1.c_str(), nullptr); CreateDirectoryA(d2.c_str(), nullptr);
		if (FILE* f = fopen(cheminProfil().c_str(), "wb")) {
			const std::string t = g_profil.ecrire(g_moto);
			fwrite(t.data(), 1, t.size(), f);
			fclose(f);
		} else journal("ERREUR : profil impossible à écrire (%s)", cheminProfil().c_str());
	}
	bool appui(int vk)
	{
		const bool bas = (GetAsyncKeyState(vk) & 0x8000) != 0;
		const bool nouveau = bas && !g_touches[vk];
		g_touches[vk] = bas;
		return nouveau;
	}
	bool premierPlan()
	{
		DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
		return pid == GetCurrentProcessId();
	}
	void journalCompteurs()
	{
		journal("image : %u dessins (glDrawElements %u, RangeElements %u, BaseVertex %u) ; 2D/ombres %u, proches %u (+%u sans couleur), loin %u ; avec texture connue %u, avec tampon %u",
		        g_dessinsImage.load(), g_cptImage[C_ELEMENTS], g_cptImage[C_RANGE], g_cptImage[C_RANGE_BASE], g_cptImage[C_ORTHO], g_cptImage[C_PROCHE],
		        g_cptImage[C_SANS_COULEUR], g_cptImage[C_LOIN], g_cptImage[C_TEX], g_cptImage[C_VBO]);
	}
	void viderJournalImage()
	{
		journalCompteurs();
		journal("--- pièces vues près de la caméra (%d) ---", static_cast<int>(g_liste.size()));
		for (size_t i = 0; i < g_liste.size(); ++i)
			journal("%3d  %s  %u triangles  %.2f m  %s", static_cast<int>(i + 1), g_liste[i].sig.texte().c_str(), g_liste[i].triangles, g_liste[i].distance,
			        vd::nomCategorie(g_profil.categorie(g_liste[i].sig), true));
	}

	void clavier()
	{
		if (!premierPlan()) return;
		const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
		if (appui(VK_F9) && ctrl) {
			if (!g_crochetsPoses) { journal("repérage impossible : fonctions OpenGL non suivies"); return; }
			g_reperage = !g_reperage;
			g_cacher = false;
			if (g_reperage) {
				EnterCriticalSection(&g_cs); g_proches.vider(); LeaveCriticalSection(&g_cs);
				chargerProfil(); g_choix = 0; g_imageActivation = g_image;
				journal("repérage activé (%s) : %d texture(s), %d tampon(s) suivis, %d extension(s)", g_moto, static_cast<int>(g_empTextures.size()),
				        static_cast<int>(g_empTampons.size()), g_extensions.load());
			} else journal("repérage désactivé");
		}
		if (!g_reperage) return;
		const int n = static_cast<int>(g_liste.size());
		if (n) {
			if (appui(VK_NEXT)) g_choix = (g_choix + 1) % n;
			if (appui(VK_PRIOR)) g_choix = (g_choix + n - 1) % n;
			g_choix = std::clamp(g_choix, 0, n - 1);
			const vd::Signature s = g_liste[static_cast<size_t>(g_choix)].sig;
			const int c = g_profil.categorie(s);
			if (appui(VK_END)) { g_profil.fixer(s, (c + 1) % vd::NB_CATEGORIES); sauverProfil(); journal("morceau %d : %s", g_choix + 1, vd::nomCategorie((c + 1) % vd::NB_CATEGORIES, true)); }
			if (appui(VK_HOME)) { g_profil.fixer(s, (c + vd::NB_CATEGORIES - 1) % vd::NB_CATEGORIES); sauverProfil(); journal("morceau %d : %s", g_choix + 1, vd::nomCategorie((c + vd::NB_CATEGORIES - 1) % vd::NB_CATEGORIES, true)); }
			// Touches directes : 1..9 = catégories 1..9, 0 = jante AR (10), Suppr = non classée
			// (rangée du haut ou pavé numérique)
			for (int k = 0; k <= 9; ++k) {
				const bool haut = appui('0' + k), pave = appui(VK_NUMPAD0 + k);
				if (haut || pave) {
					g_profil.fixer(s, k == 0 ? 10 : k); sauverProfil();
					journal("morceau %d (%s) classé : %s", g_choix + 1, s.texte().c_str(), vd::nomCategorie(k == 0 ? 10 : k, true));
				}
			}
			if (appui(VK_DELETE)) { g_profil.fixer(s, 0); sauverProfil(); }
			if (appui(VK_INSERT)) g_seul = !g_seul;
			EnterCriticalSection(&g_cs); g_cachee = s; g_cacher = true; LeaveCriticalSection(&g_cs);
		} else {
			appui(VK_NEXT); appui(VK_PRIOR); appui(VK_END); appui(VK_HOME); appui(VK_DELETE); appui(VK_INSERT);
			for (int k = 0; k <= 9; ++k) { appui('0' + k); appui(VK_NUMPAD0 + k); }
			g_cacher = false;
		}
		if (appui(VK_F10) && ctrl) viderJournalImage();
	}

	// ================================================================================
	// Affichage du mode repérage (API de dessin des plugins)
	// ================================================================================
	constexpr int MAX_Q = 16, MAX_S = 16;
	SPluginQuad_t g_q[MAX_Q]; SPluginString_t g_s[MAX_S]; int g_nq = 0, g_ns = 0;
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
	constexpr unsigned long BLANC = 0xFFFFFFFF, GRIS = 0xFFBEBEBE, MUET = 0xFF8C8C8C, ORANGE = 0xFF00A5FF, ACCENT = 0xFF3C72FF, FOND = 0xD91B1B1B, VERT = 0xFF00D878;

	void dessinerPanneau()
	{
		const float l = 0.46f, x = 0.5f - l / 2.0f, y0 = 0.03f, lh = 0.026f, t = 0.0175f;
		rect(x, y0, l, 0.300f, FOND); rect(x, y0, l, 0.004f, ACCENT);
		char b[128];
		const int n = static_cast<int>(g_liste.size());
		texte(L("MXB VISUAL DAMAGE - REPERAGE", "MXB VISUAL DAMAGE - PART FINDER"), x + 0.012f, y0 + 0.012f, t * 1.1f, 0, BLANC, 2);
		texte(VERSION_TEST, x + l - 0.012f, y0 + 0.014f, t * 0.8f, 2, ORANGE);
		float y = y0 + 0.012f + lh * 1.3f;
		if (!n) {
			snprintf(b, sizeof(b), L("Aucun morceau de moto vu (%u dessins par image).", "No bike piece seen (%u draws per frame)."), g_dessinsImage.load());
			texte(b, x + 0.012f, y, t, 0, ORANGE); y += lh;
			texte(L("Mets-toi en piste, camera derriere la moto.", "Go on track, camera behind the bike."), x + 0.012f, y, t, 0, GRIS); y += lh;
			texte(L("Si ca reste vide : envoie mxb_visual_damage.log", "If it stays empty: send mxb_visual_damage.log"), x + 0.012f, y, t, 0, GRIS);
		} else {
			const vd::Vu& v = g_liste[static_cast<size_t>(std::clamp(g_choix, 0, n - 1))];
			const int c = g_profil.categorie(v.sig);
			snprintf(b, sizeof(b), g_seul ? L("Morceau %d / %d : SEUL visible (Inser : inverser)", "Piece %d / %d: ONLY one shown (Ins: swap)")
			                              : L("Morceau %d / %d : CACHE a l'ecran (Inser : inverser)", "Piece %d / %d: HIDDEN on screen (Ins: swap)"), g_choix + 1, n);
			texte(b, x + 0.012f, y, t, 0, BLANC); y += lh;
			snprintf(b, sizeof(b), L("Categorie : %s", "Category: %s"), vd::nomCategorie(c, g_fr));
			texte(b, x + 0.012f, y, t * 1.05f, 0, c ? VERT : ORANGE, 2); y += lh;
			snprintf(b, sizeof(b), L("%u triangles, a %.1f m de la camera", "%u triangles, %.1f m from the camera"), v.triangles, v.distance);
			texte(b, x + 0.012f, y, t * 0.9f, 0, GRIS); y += lh;
			int classees = 0;
			for (const vd::Vu& w : g_liste) classees += g_profil.categorie(w.sig) ? 1 : 0;
			snprintf(b, sizeof(b), L("Classes : %d / %d   Moto : %.40s", "Sorted: %d / %d   Bike: %.40s"), classees, n, g_moto);
			texte(b, x + 0.012f, y, t * 0.9f, 0, GRIS); y += lh;
		}
		y = y0 + 0.300f - lh * 3.9f;
		texte(L("1 Garde-boue AV  2 Garde-boue AR  3 Ouies  4 Plaque numero", "1 Front fender  2 Rear fender  3 Shrouds  4 Number plate"), x + 0.012f, y, t * 0.8f, 0, GRIS); y += lh * 0.8f;
		texte(L("5 Guidon  6 Leviers  7 Radiateur  8 Echappement", "5 Handlebar  6 Levers  7 Radiator  8 Exhaust"), x + 0.012f, y, t * 0.8f, 0, GRIS); y += lh * 0.8f;
		texte(L("9 Jante AV  0 Jante AR  Debut/Fin : autres  Suppr : effacer", "9 Front rim  0 Rear rim  Home/End: others  Del: clear"), x + 0.012f, y, t * 0.8f, 0, GRIS); y += lh * 0.8f;
		texte(L("Page prec./suiv. : morceau  Ctrl+F10 : journal  Ctrl+F9 : quitter", "Page Up/Down: piece  Ctrl+F10: log  Ctrl+F9: exit"), x + 0.012f, y, t * 0.8f, 0, MUET);
	}

	char g_polices[] = "mxb_visual_damage_data\\fonts\\RobotoMono-Regular.fnt\0mxb_visual_damage_data\\fonts\\RobotoMono-Bold.fnt\0";
}

// ============================================================================
// Interface PiBoSo
// ============================================================================
char* GetModID() { static char id[] = "mxbikes"; return id; }
int GetModDataVersion() { return 8; }
int GetInterfaceVersion() { return 9; }

int Startup(char* _szSavePath)
{
	InitializeCriticalSection(&g_cs);
	g_fr = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH;
	if (_szSavePath) snprintf(g_dossier, sizeof(g_dossier), "%s", _szSavePath);
	char c[MAX_PATH]; snprintf(c, sizeof(c), "%s\\" NOM ".log", g_dossier);
	g_log = fopen(c, "w");
	journal("MXB Visual Damage " VERSION_TEST " (cross6200) démarré");
	if (GetModuleHandleA("mxb_damage.dlo")) journal("ATTENTION : MXB Damage (FroxyMXB) est chargé aussi : les deux suivent l'affichage, résultat imprévisible");
	HMODULE gl = GetModuleHandleA("opengl32.dll");
	if (!gl) gl = LoadLibraryA("opengl32.dll");
	g_vGetFloatv = gl ? reinterpret_cast<PGetFloatv>(reinterpret_cast<void*>(GetProcAddress(gl, "glGetFloatv"))) : nullptr;
	g_vGetBooleanv = gl ? reinterpret_cast<PGetBooleanv>(reinterpret_cast<void*>(GetProcAddress(gl, "glGetBooleanv"))) : nullptr;
	int ok = 0;
	for (Crochet& k : g_crochets) {
		const bool b = poser(k);
		ok += b ? 1 : 0;
		journal("%s : %s", k.nom, b ? "suivi" : "INTROUVABLE");
	}
	g_crochetsPoses = ok == static_cast<int>(sizeof(g_crochets) / sizeof(g_crochets[0])) && g_vGetFloatv;
	if (!g_crochetsPoses) { for (Crochet& k : g_crochets) retirer(k); journal("affichage pas suivi : le repérage ne marchera pas"); }
	return 0;
}
void Shutdown()
{
	g_reperage = false;
	for (Crochet& k : g_crochets) retirer(k);
	journal("Arrêt : %d texture(s), %d tampon(s) suivis, %d extension(s)", static_cast<int>(g_empTextures.size()), static_cast<int>(g_empTampons.size()), g_extensions.load());
	if (g_log) { fclose(g_log); g_log = nullptr; }
}
void EventInit(void* _pData, int _iDataSize)
{
	if (_pData && _iDataSize >= static_cast<int>(sizeof(SPluginsBikeEvent_t))) {
		snprintf(g_moto, sizeof(g_moto), "%s", static_cast<const SPluginsBikeEvent_t*>(_pData)->m_szBikeName);
		journal("épreuve : %s", g_moto);
		if (g_reperage) chargerProfil();
	}
}
void EventDeinit() {}
void RunInit(void*, int) {}
void RunDeinit() {}
void RunStart() {}
void RunStop() {}
void RunTelemetry(void*, int, float, float) {}
int DrawInit(int* _piNumSprites, char** _pszSpriteName, int* _piNumFonts, char** _pszFontName)
{
	if (_piNumSprites) *_piNumSprites = 0;
	if (_pszSpriteName) *_pszSpriteName = nullptr;
	if (_piNumFonts) *_piNumFonts = 2;
	if (_pszFontName) *_pszFontName = g_polices;
	return 0;
}
void Draw(int, int* _piNumQuads, void** _ppQuad, int* _piNumString, void** _ppString)
{
	g_nq = g_ns = 0;
	g_dessinsImage = g_dessins.exchange(0);
	for (int i = 0; i < NB_C; ++i) g_cptImage[i] = g_cpt[i].exchange(0);
	++g_image;
	if (g_crochetsPoses && !g_extensionsBranchees) brancherExtensions();
	clavier();
	if (g_reperage) {
		EnterCriticalSection(&g_cs);
		g_liste = g_proches.liste(g_image, 30);   // vus dans la dernière demi-seconde
		LeaveCriticalSection(&g_cs);
		if (g_image - g_imageActivation == 90) { journalCompteurs(); viderJournalImage(); }   // bilan automatique après 1,5 s
		// le morceau caché reste dans la liste même s'il n'est plus dessiné : on garde son rang
		dessinerPanneau();
	}
	if (_piNumQuads) *_piNumQuads = g_nq;
	if (_ppQuad) *_ppQuad = g_q;
	if (_piNumString) *_piNumString = g_ns;
	if (_ppString) *_ppString = g_s;
}
