// MXB Race Team 3.1 (test) : fantômes dans la 3D du jeu. Voir rendu_fantomes_gl.h.
// cross6200 - GPL-3.0. Idée (lire la vraie caméra du jeu dans ses appels OpenGL) inspirée de
// MX Dirt Mod (kadenball, GPL-3.0) ; ici sans adresses fixes : seulement la table d'imports
// d'OPENGL32.dll / GDI32.dll de mxbikes.exe, donc indépendant de la version du jeu.
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "rendu_fantomes_gl.h"
#include "fantomes.h"
#include "moto3d.h"

namespace rgl {
namespace {

void (*g_journal)(const char*) = nullptr;
// 3.2 : modèle 3D (moto et pilote) : construit par le mod, ou lu dans un fichier du joueur
moto3d::Modele* g_modele = nullptr;
GLuint g_listes = 0;          // 4 listes : équipe, foncé, rappel, couleurs fixes
bool g_listesFaites = false;
void log(const char* m) { if (g_journal) g_journal(m); }

// --- Table d'imports de mxbikes.exe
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
struct Crochet { const char* dll; const char* nom; void* crochet; void** vrai; void** caseIat; };
bool poser(Crochet& c)
{
	c.caseIat = caseImport(c.dll, c.nom);
	DWORD vieux;
	if (!c.caseIat || !VirtualProtect(c.caseIat, sizeof(void*), PAGE_READWRITE, &vieux)) return false;
	*c.vrai = *c.caseIat;   // peut être le crochet d'un autre plugin : on l'appelle à notre tour (chaîne)
	InterlockedExchangePointer(c.caseIat, c.crochet);
	VirtualProtect(c.caseIat, sizeof(void*), vieux, &vieux);
	return true;
}
void enlever(Crochet& c)
{
	DWORD vieux;
	if (!c.caseIat || !*c.vrai || *c.caseIat != c.crochet || !VirtualProtect(c.caseIat, sizeof(void*), PAGE_READWRITE, &vieux)) return;
	InterlockedExchangePointer(c.caseIat, *c.vrai);
	VirtualProtect(c.caseIat, sizeof(void*), vieux, &vieux);
}

// --- Fonctions d'origine (crochetées) et fonctions OpenGL utilisées pour dessiner
using PMatrixMode = void(APIENTRY*)(GLenum);
using PLoadMatrixf = void(APIENTRY*)(const GLfloat*);
using PLoadIdentity = void(APIENTRY*)();
using PMultMatrixf = void(APIENTRY*)(const GLfloat*);
using PFrustum = void(APIENTRY*)(GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble);
using POrtho = void(APIENTRY*)(GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble);
using PSwap = BOOL(WINAPI*)(HDC);
PMatrixMode v_MatrixMode = nullptr; PLoadMatrixf v_LoadMatrixf = nullptr; PLoadIdentity v_LoadIdentity = nullptr;
PMultMatrixf v_MultMatrixf = nullptr; PFrustum v_Frustum = nullptr; POrtho v_Ortho = nullptr; PSwap v_Swap = nullptr;

using PUseProgram = void(APIENTRY*)(GLuint);
using PActiveTexture = void(APIENTRY*)(GLenum);
using PGetHandle = GLuint(APIENTRY*)(GLenum);
PUseProgram g_useProgram = nullptr, g_useProgramArb = nullptr;
PGetHandle g_getHandleArb = nullptr;
PActiveTexture g_activeTexture = nullptr;
bool g_extCherchees = false;

// --- État suivi (fil de rendu)
GLenum g_mode = GL_MODELVIEW;
float g_P[16] = {}; bool g_perspective = false;
float g_MV[16] = {}; bool g_mvConnue = false;
// Caméra de l'image en cours, et la dernière trouvée
bool g_camImage = false, g_dessine = false;
float g_V[16] = {}, g_Pc[16] = {}; int g_variante = 0;

CRITICAL_SECTION g_cs; bool g_csOk = false;
struct Partage {
	bool actif = false; float jx = 0, jy = 0, jz = 0;
	Fantome f[MAX]; int n = 0;
	float V[16] = {}, P[16] = {}; int variante = 0; ULONGLONG quand = 0; bool cam = false;
} g_p;
bool g_installe = false;
bool g_dejaVu = false;
unsigned g_essais = 0; int g_diag = 0;
volatile long g_nMultP = 0, g_nFrustumHors = 0, g_nMvPersp = 0;
volatile long g_n[10] = {};   // appels : mode, charge proj, charge mv, identité, mult, frustum, ortho, swap, tests caméra, dessins
float g_exEx = 0, g_exEy = 0, g_exEz = 0; int g_exVu = 0; float g_exW = 0, g_exNx = 0, g_exNy = 0, g_exP11 = 0;

// --- Image du pilote (TGA 32 bits non compressée)
std::vector<unsigned char> g_rgba; int g_lt = 0, g_ht = 0;
GLuint g_tex = 0; HGLRC g_texCtx = nullptr;
bool lireTga(const char* chemin)
{
	FILE* f = fopen(chemin, "rb");
	if (!f) return false;
	unsigned char h[18];
	bool ok = fread(h, 1, 18, f) == 18 && h[2] == 2 && h[16] == 32;
	const int l = h[12] | (h[13] << 8), ht = h[14] | (h[15] << 8);
	ok = ok && l > 0 && ht > 0 && l <= 4096 && ht <= 4096;
	if (ok) {
		fseek(f, 18 + h[0], SEEK_SET);
		std::vector<unsigned char> b(static_cast<size_t>(l) * ht * 4);
		ok = fread(b.data(), 1, b.size(), f) == b.size();
		if (ok) {
			const bool hautEnBas = (h[17] & 0x20) != 0;
			g_rgba.resize(b.size());
			for (int y = 0; y < ht; ++y) {   // lignes rangées de bas en haut (t = 0 en bas)
				const int src = hautEnBas ? ht - 1 - y : y;
				for (int x = 0; x < l; ++x) {
					const unsigned char* s = &b[(static_cast<size_t>(src) * l + x) * 4];
					unsigned char* d = &g_rgba[(static_cast<size_t>(y) * l + x) * 4];
					d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = s[3];
				}
			}
			g_lt = l; g_ht = ht;
		}
	}
	fclose(f);
	return ok;
}
bool texture()
{
	const HGLRC ctx = wglGetCurrentContext();
	if (g_tex && g_texCtx == ctx) return true;
	if (g_rgba.empty() || !ctx) return false;
	glGenTextures(1, &g_tex); g_texCtx = ctx;
	glBindTexture(GL_TEXTURE_2D, g_tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F /*CLAMP_TO_EDGE*/);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
	glTexParameteri(GL_TEXTURE_2D, 0x8191 /*GENERATE_MIPMAP*/, GL_TRUE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_lt, g_ht, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_rgba.data());
	return glGetError() == GL_NO_ERROR || true;
}

// 3.1 : tache ronde et douce (ombre au sol, nuages de terre), faite par le plugin
GLuint g_texTache = 0; HGLRC g_tacheCtx = nullptr;
bool textureTache()
{
	const HGLRC ctx = wglGetCurrentContext();
	if (g_texTache && g_tacheCtx == ctx) return true;
	if (!ctx) return false;
	static unsigned char px[64 * 64 * 4];
	for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
		const float u = (x + 0.5f) / 32.0f - 1.0f, v = (y + 0.5f) / 32.0f - 1.0f, d = std::sqrt(u * u + v * v);
		const float a = d >= 1.0f ? 0.0f : (1.0f - d) * (1.0f - d) * (3.0f - 2.0f * (1.0f - d));
		unsigned char* q = &px[(y * 64 + x) * 4]; q[0] = q[1] = q[2] = 255; q[3] = static_cast<unsigned char>(255.0f * std::clamp(a, 0.0f, 1.0f));
	}
	glGenTextures(1, &g_texTache); g_tacheCtx = ctx;
	glBindTexture(GL_TEXTURE_2D, g_texTache);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
	return true;
}

void chercherExtensions()
{
	if (g_extCherchees) return;
	g_extCherchees = true;
	g_useProgram = reinterpret_cast<PUseProgram>(reinterpret_cast<void*>(wglGetProcAddress("glUseProgram")));
	g_useProgramArb = reinterpret_cast<PUseProgram>(reinterpret_cast<void*>(wglGetProcAddress("glUseProgramObjectARB")));
	g_getHandleArb = reinterpret_cast<PGetHandle>(reinterpret_cast<void*>(wglGetProcAddress("glGetHandleARB")));
	g_activeTexture = reinterpret_cast<PActiveTexture>(reinterpret_cast<void*>(wglGetProcAddress("glActiveTexture")));
	if (!g_activeTexture) g_activeTexture = reinterpret_cast<PActiveTexture>(reinterpret_cast<void*>(wglGetProcAddress("glActiveTextureARB")));
}

// Dessine les fantômes avec la caméra de l'image (fil de rendu, contexte du jeu actif)
// 3.2 : listes OpenGL du modèle (faites une fois, dans le contexte du jeu)
void faireListes()
{
	g_listesFaites = true;
	g_listes = glGenLists(4);
	if (!g_listes) return;
	const moto3d::Matiere quoi[3] = {moto3d::EQUIPE, moto3d::EQUIPE_FONCE, moto3d::EQUIPE2};
	for (int l = 0; l < 4; ++l) {
		glNewList(g_listes + l, GL_COMPILE);
		glBegin(GL_TRIANGLES);
		for (int i = 0; i < g_modele->nb(); ++i) {
			const moto3d::Tri& t = g_modele->tri(i);
			const bool equipe = t.pal == 255 && (t.m == moto3d::EQUIPE || t.m == moto3d::EQUIPE_FONCE || t.m == moto3d::EQUIPE2);
			if (l < 3 ? !(equipe && t.m == quoi[l]) : equipe) continue;
			float c[3];
			if (l == 3) { float bidon[3] = {1, 1, 1}; moto3d::couleurMatiere(t.m, bidon, c); if (t.pal != 255) for (int k = 0; k < 3; ++k) c[k] = g_modele->palette(t.pal)[k]; }
			for (int k = 0; k < 3; ++k) {
				const float ao = 0.45f + 0.55f * t.ao[k];
				if (l == 3) glColor4f(c[0] * ao, c[1] * ao, c[2] * ao, 1.0f);
				glNormal3f(t.n[k].x, t.n[k].y, t.n[k].z);
				glVertex3f(t.p[k].x, t.p[k].y, t.p[k].z);
			}
		}
		glEnd();
		glEndList();
	}
	log("Fantômes 3D : modèle 3D prêt");
}
// Dessine les fantômes avec le modèle 3D, éclairé par un soleil fixe. Faux si impossible (on garde les images).
bool dessinerModeles(const Fantome* f, int n)
{
	if (!g_listesFaites) faireListes();
	if (!g_listes) return false;
	glDisable(GL_TEXTURE_2D); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND);
	glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
	glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); glEnable(GL_NORMALIZE); glShadeModel(GL_SMOOTH);
	for (int l = 1; l < 8; ++l) glDisable(GL_LIGHT0 + l);
	glEnable(GL_COLOR_MATERIAL); glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
	glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
	const float amb[4] = {0.42f, 0.42f, 0.45f, 1}, dif[4] = {0.80f, 0.78f, 0.72f, 1}, spe[4] = {0.35f, 0.35f, 0.35f, 1}, zero[4] = {0, 0, 0, 1};
	glLightModelfv(GL_LIGHT_MODEL_AMBIENT, zero);
	glLightfv(GL_LIGHT0, GL_AMBIENT, amb); glLightfv(GL_LIGHT0, GL_DIFFUSE, dif); glLightfv(GL_LIGHT0, GL_SPECULAR, spe);
	glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spe); glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 32.0f);
	{   // soleil : direction fixe dans le monde (repère de la télémétrie -> OpenGL)
		float sx, sy, sz; fantomes::versGl(g_variante, 0.35f, 0.85f, 0.40f, sx, sy, sz);
		const float pos[4] = {sx, sy, sz, 0.0f};
		glLightfv(GL_LIGHT0, GL_POSITION, pos);   // la vue du jeu est chargée : direction du monde
	}
	for (int k = 0; k < n; ++k) {
		const Fantome& g = f[k];
		moto3d::Pose po; po.x = g.x; po.y = g.y; po.z = g.z; po.dx = g.dx; po.dz = g.dz; po.lean = g.lean;
		po.echelle = std::clamp(g.h / 1.80f, 0.8f, 1.2f);
		// matrice du modèle : axes du modèle placés dans le monde, puis vers OpenGL
		float m[16];
		const moto3d::V3 o = po.monde(moto3d::V3{0, 0, 0});
		const moto3d::V3 ax[3] = {po.monde(moto3d::V3{1, 0, 0}), po.monde(moto3d::V3{0, 1, 0}), po.monde(moto3d::V3{0, 0, 1})};
		float ox, oy, oz; fantomes::versGl(g_variante, o.x, o.y, o.z, ox, oy, oz);
		for (int c = 0; c < 3; ++c) {
			float x, y, z; fantomes::versGl(g_variante, ax[c].x, ax[c].y, ax[c].z, x, y, z);
			m[c * 4 + 0] = x - ox; m[c * 4 + 1] = y - oy; m[c * 4 + 2] = z - oz; m[c * 4 + 3] = 0.0f;
		}
		m[12] = ox; m[13] = oy; m[14] = oz; m[15] = 1.0f;
		glPushMatrix();
		glMultMatrixf(m);
		float eq[3] = {(g.couleur & 0xFF) / 255.0f, ((g.couleur >> 8) & 0xFF) / 255.0f, ((g.couleur >> 16) & 0xFF) / 255.0f};
		float c[3];
		moto3d::couleurMatiere(moto3d::EQUIPE, eq, c); glColor4f(c[0], c[1], c[2], 1.0f); glCallList(g_listes + 0);
		moto3d::couleurMatiere(moto3d::EQUIPE_FONCE, eq, c); glColor4f(c[0], c[1], c[2], 1.0f); glCallList(g_listes + 1);
		moto3d::couleurMatiere(moto3d::EQUIPE2, eq, c); glColor4f(c[0], c[1], c[2], 1.0f); glCallList(g_listes + 2);
		glCallList(g_listes + 3);
		glPopMatrix();
	}
	glDisable(GL_LIGHTING); glDisable(GL_COLOR_MATERIAL); glDisable(GL_NORMALIZE);
	return true;
}

void dessiner()
{
	g_dessine = true; ++g_n[9];
	Fantome f[MAX]; int n = 0; bool actif = false;
	if (g_csOk) EnterCriticalSection(&g_cs);
	actif = g_p.actif; n = g_p.n; memcpy(f, g_p.f, sizeof(Fantome) * static_cast<size_t>(n));
	if (g_csOk) LeaveCriticalSection(&g_cs);
	if (!actif || n <= 0 || !v_MatrixMode || !v_LoadMatrixf) return;
	chercherExtensions();

	// Ordre : du plus loin au plus près (transparence)
	struct T { float d; int i; } o[MAX];
	for (int k = 0; k < n; ++k) {
		float gx, gy, gz, cx, cy, cw; fantomes::versGl(g_variante, f[k].x, f[k].y, f[k].z, gx, gy, gz);
		fantomes::clip(g_V, g_Pc, gx, gy, gz, cx, cy, cw); o[k] = {cw, k};
	}
	std::sort(o, o + n, [](const T& a, const T& b) { return a.d > b.d; });   // le plus loin d'abord

	// Sauvegarde de l'état du jeu
	GLint progCourant = 0; GLuint progArb = 0; GLint uniteActive = 0x84C0;
	if (g_useProgram) glGetIntegerv(0x8B8D /*CURRENT_PROGRAM*/, &progCourant);
	else if (g_getHandleArb) progArb = g_getHandleArb(0x8B40 /*PROGRAM_OBJECT_ARB*/);
	if (g_activeTexture) glGetIntegerv(0x84E0 /*ACTIVE_TEXTURE*/, &uniteActive);
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	if (g_useProgram) g_useProgram(0); else if (g_useProgramArb) g_useProgramArb(0);
	if (g_activeTexture) {
		for (int u = 3; u >= 1; --u) { g_activeTexture(0x84C0 + u); glDisable(GL_TEXTURE_2D); glDisable(0x8513 /*TEXTURE_CUBE_MAP*/); }
		g_activeTexture(0x84C0);
	}
	v_MatrixMode(GL_TEXTURE); glPushMatrix(); v_LoadIdentity ? v_LoadIdentity() : glLoadIdentity();
	v_MatrixMode(GL_PROJECTION); glPushMatrix(); v_LoadMatrixf(g_Pc);
	v_MatrixMode(GL_MODELVIEW); glPushMatrix(); v_LoadMatrixf(g_V);

	glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
	glDisable(GL_TEXTURE_GEN_S); glDisable(GL_TEXTURE_GEN_T); glDisable(GL_TEXTURE_GEN_R); glDisable(GL_TEXTURE_GEN_Q);
	glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
	glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.06f);
	glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	if (g_activeTexture) g_activeTexture(0x84C0);
	// Axe droit de la caméra, à l'horizontale
	float rx0 = g_V[0], rz0 = g_V[8];
	{ const float nr = std::sqrt(rx0 * rx0 + rz0 * rz0); if (nr > 1e-4f) { rx0 /= nr; rz0 /= nr; } else { rx0 = 1; rz0 = 0; } }
	// 3.1 : ombre au sol puis terre projetée par la roue arrière (avant les pilotes : elles sont derrière eux)
	if (textureTache()) {
		glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_texTache); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glAlphaFunc(GL_GREATER, 0.01f);
		const float temps = static_cast<float>(GetTickCount64() % 100000ULL) / 1000.0f;
		glBegin(GL_QUADS);
		for (int k = 0; k < n; ++k) {
			const Fantome& g = f[o[k].i];
			float hx = g.dx, hz = g.dz; const float nh = std::sqrt(hx * hx + hz * hz); if (nh > 1e-3f) { hx /= nh; hz /= nh; } else { hx = 0; hz = 1; }
			const float lx = hz, lz = -hx;   // côté
			const float al = ((g.couleur >> 24) & 0xFF) / 255.0f;
			// ombre : 2 m de long, 0,8 m de large, posée au sol
			glColor4f(0, 0, 0, 0.45f * al);
			const float L = 1.0f, W = 0.42f, y0 = g.y + 0.04f;
			const float cxs[4] = {-L, -L, L, L}, czs[4] = {-W, W, W, -W}; const float tu[4] = {0, 0, 1, 1}, tv[4] = {0, 1, 1, 0};
			for (int c = 0; c < 4; ++c) {
				float gx, gy, gz; fantomes::versGl(g_variante, g.x + hx * cxs[c] + lx * czs[c], y0, g.z + hz * cxs[c] + lz * czs[c], gx, gy, gz);
				glTexCoord2f(tu[c], tv[c]); glVertex3f(gx, gy, gz);
			}
			if (g.vitesse <= 0.5f) continue;
			// terre : 4 petits nuages qui partent de la roue arrière, montent et s'effacent
			for (int j = 0; j < 4; ++j) {
				const float ph = std::fmod(temps * 1.8f + j * 0.25f + g.graine * 0.137f, 1.0f);
				const float s = 0.25f + 0.65f * ph, rec = 0.75f + 1.6f * ph, cote = (j % 2 ? 0.25f : -0.25f) * ph;
				const float px = g.x - hx * rec + lx * cote, pz = g.z - hz * rec + lz * cote, py = g.y + 0.1f + 0.45f * ph;
				float bx, by, bz; fantomes::versGl(g_variante, px, py, pz, bx, by, bz);
				glColor4f(0.55f, 0.42f, 0.29f, 0.38f * al * (1.0f - ph));
				const float ax = rx0 * s * 0.5f, az = rz0 * s * 0.5f, h2 = s * 0.5f;
				glTexCoord2f(0, 0); glVertex3f(bx - ax, by - h2, bz - az);
				glTexCoord2f(1, 0); glVertex3f(bx + ax, by - h2, bz + az);
				glTexCoord2f(1, 1); glVertex3f(bx + ax, by + h2, bz + az);
				glTexCoord2f(0, 1); glVertex3f(bx - ax, by + h2, bz - az);
			}
		}
		glEnd();
		glAlphaFunc(GL_GREATER, 0.06f);
	}
	if (g_modele && dessinerModeles(f, n)) {   // 3.2 : vrais modèles 3D à la place des images
		v_MatrixMode(GL_MODELVIEW); glPopMatrix();
		v_MatrixMode(GL_PROJECTION); glPopMatrix();
		v_MatrixMode(GL_TEXTURE); glPopMatrix();
		glPopAttrib();
		if (g_activeTexture) g_activeTexture(static_cast<GLenum>(uniteActive));
		if (g_useProgram) g_useProgram(static_cast<GLuint>(progCourant)); else if (g_useProgramArb && progArb) g_useProgramArb(progArb);
		v_MatrixMode(g_mode);
		return;
	}
	const bool tex = texture();
	if (g_activeTexture) g_activeTexture(0x84C0);
	if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_tex); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); }

	// Axe droit de la caméra, à l'horizontale (image toujours debout, tournée vers la caméra)
	float rx = g_V[0], rz = g_V[8];
	const float nr = std::sqrt(rx * rx + rz * rz); if (nr > 1e-4f) { rx /= nr; rz /= nr; } else { rx = 1; rz = 0; }
	if (tex) glBegin(GL_QUADS);
	for (int k = 0; tex && k < n; ++k) {
		const Fantome& g = f[o[k].i];
		float bx, by, bz; fantomes::versGl(g_variante, g.x, g.y, g.z, bx, by, bz);
		const float h = g.h, w = 0.5f * h, c = std::cos(g.lean), s = std::sin(g.lean);
		const float ux = rx * s * h, uy = c * h, uz = rz * s * h;   // haut de l'image (penché)
		const float hx = rx * w * 0.5f, hz = rz * w * 0.5f;          // demi-largeur
		const unsigned long cl = g.couleur;
		glColor4f((cl & 0xFF) / 255.0f, ((cl >> 8) & 0xFF) / 255.0f, ((cl >> 16) & 0xFF) / 255.0f, ((cl >> 24) & 0xFF) / 255.0f);
		glTexCoord2f(0, 0); glVertex3f(bx - hx, by, bz - hz);
		glTexCoord2f(1, 0); glVertex3f(bx + hx, by, bz + hz);
		glTexCoord2f(1, 1); glVertex3f(bx + hx + ux, by + uy, bz + hz + uz);
		glTexCoord2f(0, 1); glVertex3f(bx - hx + ux, by + uy, bz - hz + uz);
	}
	if (tex) glEnd();

	// Remise en état
	v_MatrixMode(GL_MODELVIEW); glPopMatrix();
	v_MatrixMode(GL_PROJECTION); glPopMatrix();
	v_MatrixMode(GL_TEXTURE); glPopMatrix();
	glPopAttrib();
	if (g_activeTexture) g_activeTexture(static_cast<GLenum>(uniteActive));
	if (g_useProgram) g_useProgram(static_cast<GLuint>(progCourant)); else if (g_useProgramArb && progArb) g_useProgramArb(progArb);
	v_MatrixMode(g_mode);
}

void testerCamera()
{
	if (g_camImage || !g_perspective || !g_mvConnue) return;
	++g_n[8];
	float jx, jy, jz; bool actif;
	if (g_csOk) EnterCriticalSection(&g_cs);
	jx = g_p.jx; jy = g_p.jy; jz = g_p.jz; actif = g_p.actif;
	if (g_csOk) LeaveCriticalSection(&g_cs);
	if (!actif) return;
	const int v = fantomes::estCamera(g_MV, g_P, jx, jy, jz);
	if (v < 0) {
		{ float ex, ey, ez; fantomes::oeil(g_MV, jx, jy, jz, ex, ey, ez); const float d = ex * ex + ey * ey + ez * ez;
		  if (d < 196.0f) { float cx, cy, cw; fantomes::clip(g_MV, g_P, jx, jy, jz, cx, cy, cw); g_exW = cw; g_exNx = cw != 0 ? cx / cw : 99; g_exNy = cw != 0 ? cy / cw : 99; g_exP11 = g_P[11]; }
		  if (!g_exVu || d < g_exEx * g_exEx + g_exEy * g_exEy + g_exEz * g_exEz) { g_exEx = ex; g_exEy = ey; g_exEz = ez; g_exVu = 1; } }
		if (!g_dejaVu && g_diag < 3 && std::fabs(g_MV[12]) + std::fabs(g_MV[13]) + std::fabs(g_MV[14]) > 0.5f && ++g_essais % 4000 == 0) {
			float ex, ey, ez; fantomes::oeil(g_MV, jx, jy, jz, ex, ey, ez); ++g_diag;
			char b[200]; snprintf(b, sizeof(b), "Fantômes 3D : caméra pas encore trouvée (ex. oeil %.1f %.1f %.1f, P5 %.2f)", ex, ey, ez, g_P[5]);
			log(b);
		}
		return;
	}
	g_camImage = true; g_dessine = false; g_variante = v;
	memcpy(g_V, g_MV, sizeof(g_V)); memcpy(g_Pc, g_P, sizeof(g_Pc));
	if (!g_dejaVu) {
		g_dejaVu = true;
		float cx, cy, cw; float gx, gy, gz; fantomes::versGl(v, jx, jy, jz, gx, gy, gz); fantomes::clip(g_MV, g_P, gx, gy, gz, cx, cy, cw);
		char b[200]; snprintf(b, sizeof(b), "Fantômes 3D : vraie caméra trouvée (repère %d, focale %.2f, P11 %.1f, moto à %.1f m, écran %.2f %.2f)", v, g_P[5], g_P[11], cw, cx / cw, cy / cw);
		log(b);
	}
}
void mult(float* r, const float* a, const float* b)   // r = a * b (colonne par colonne)
{
	float t[16];
	for (int c = 0; c < 4; ++c) for (int l = 0; l < 4; ++l)
		t[c * 4 + l] = a[l] * b[c * 4] + a[4 + l] * b[c * 4 + 1] + a[8 + l] * b[c * 4 + 2] + a[12 + l] * b[c * 4 + 3];
	memcpy(r, t, sizeof(t));
}
const float IDENTITE[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

void APIENTRY crMatrixMode(GLenum m) { ++g_n[0]; g_mode = m; v_MatrixMode(m); }
void APIENTRY crLoadMatrixf(const GLfloat* m)
{
	if (m) {
		if (g_mode == GL_PROJECTION) { ++g_n[1]; memcpy(g_P, m, sizeof(g_P)); g_perspective = std::fabs(m[11]) > 1e-3f; }
		else if (g_mode == GL_MODELVIEW) { ++g_n[2]; if (g_perspective) ++g_nMvPersp; memcpy(g_MV, m, sizeof(g_MV)); g_mvConnue = true; testerCamera(); }
	}
	v_LoadMatrixf(m);
}
void APIENTRY crLoadIdentity()
{
	++g_n[3];
	if (g_mode == GL_PROJECTION) { memcpy(g_P, IDENTITE, sizeof(g_P)); g_perspective = false; }
	else if (g_mode == GL_MODELVIEW) { memcpy(g_MV, IDENTITE, sizeof(g_MV)); g_mvConnue = true; }
	v_LoadIdentity();
}
void APIENTRY crMultMatrixf(const GLfloat* m)
{
	++g_n[4];
	if (m) {
		if (g_mode == GL_PROJECTION) { ++g_nMultP; mult(g_P, g_P, m); g_perspective = std::fabs(g_P[11]) > 1e-3f; }
		else if (g_mode == GL_MODELVIEW && g_mvConnue) { mult(g_MV, g_MV, m); testerCamera(); }
	}
	v_MultMatrixf(m);
}
void APIENTRY crFrustum(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f)
{
	++g_n[5];
	if (g_mode == GL_PROJECTION) { float F[16]; fantomes::frustum(F, l, r, b, t, n, f); mult(g_P, g_P, F); g_perspective = true; } else ++g_nFrustumHors;
	v_Frustum(l, r, b, t, n, f);
}
void APIENTRY crOrtho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f)
{
	// Le jeu passe à l'affichage 2D : on dessine les fantômes avant (la profondeur de la scène est là)
	++g_n[6];
	if (g_camImage && !g_dessine) dessiner();
	if (g_mode == GL_PROJECTION) g_perspective = false;
	v_Ortho(l, r, b, t, n, f);
}
BOOL WINAPI crSwap(HDC dc)
{
	++g_n[7];
	if (g_camImage && !g_dessine) dessiner();
	if (g_csOk) EnterCriticalSection(&g_cs);
	if (g_camImage) { memcpy(g_p.V, g_V, sizeof(g_V)); memcpy(g_p.P, g_Pc, sizeof(g_Pc)); g_p.variante = g_variante; g_p.quand = GetTickCount64(); g_p.cam = true; }
	if (g_csOk) LeaveCriticalSection(&g_cs);
	g_camImage = false; g_dessine = false;
	return v_Swap(dc);
}

Crochet g_crochets[] = {
	{"OPENGL32.dll", "glMatrixMode", reinterpret_cast<void*>(&crMatrixMode), reinterpret_cast<void**>(&v_MatrixMode), nullptr},
	{"OPENGL32.dll", "glLoadMatrixf", reinterpret_cast<void*>(&crLoadMatrixf), reinterpret_cast<void**>(&v_LoadMatrixf), nullptr},
	{"OPENGL32.dll", "glLoadIdentity", reinterpret_cast<void*>(&crLoadIdentity), reinterpret_cast<void**>(&v_LoadIdentity), nullptr},
	{"OPENGL32.dll", "glMultMatrixf", reinterpret_cast<void*>(&crMultMatrixf), reinterpret_cast<void**>(&v_MultMatrixf), nullptr},
	{"OPENGL32.dll", "glFrustum", reinterpret_cast<void*>(&crFrustum), reinterpret_cast<void**>(&v_Frustum), nullptr},
	{"OPENGL32.dll", "glOrtho", reinterpret_cast<void*>(&crOrtho), reinterpret_cast<void**>(&v_Ortho), nullptr},
	{"GDI32.dll", "SwapBuffers", reinterpret_cast<void*>(&crSwap), reinterpret_cast<void**>(&v_Swap), nullptr},
};

} // namespace

bool installer(const char* fichierImage, void (*journal)(const char*))
{
	if (g_installe) return true;
	g_journal = journal;
	if (!g_csOk) { InitializeCriticalSection(&g_cs); g_csOk = true; }
	if (!lireTga(fichierImage)) { log("Fantômes 3D : image du pilote introuvable"); return false; }
	// Toutes les cases doivent exister, sinon on ne pose rien
	for (Crochet& c : g_crochets) if (!caseImport(c.dll, c.nom)) { char b[128]; snprintf(b, sizeof(b), "Fantômes 3D : %s absent, pas de 3D", c.nom); log(b); return false; }
	for (Crochet& c : g_crochets) poser(c);
	g_installe = true;
	log("Fantômes 3D : crochets OpenGL posés (matrices, glOrtho, SwapBuffers)");
	return true;
}
void retirer()
{
	if (!g_installe) return;
	for (int k = static_cast<int>(sizeof(g_crochets) / sizeof(g_crochets[0])) - 1; k >= 0; --k) enlever(g_crochets[k]);
	g_installe = false;
}
bool installe() { return g_installe; }
int chargerModele(const char* fichier)
{
	if (g_modele) return 1;
	g_modele = new (std::nothrow) moto3d::Modele();   // moto et pilote du mod
	if (!g_modele) return 0;
	if (fichier && g_modele->charger(fichier, moto3d::V3{0, 0, 0})) {
		char b[160]; snprintf(b, sizeof(b), "Fantômes 3D : moto lue dans le fichier du joueur (%d triangles)", g_modele->nb()); log(b);
		return 2;
	}
	char b[120]; snprintf(b, sizeof(b), "Fantômes 3D : modèle du mod (%d triangles)", g_modele->nb()); log(b);
	return 1;
}
bool modele3d() { return g_modele != nullptr; }
void diagnostic(char* b, size_t taille)
{
	snprintf(b, taille, "Fantômes 3D (diag) : mode %ld, proj %ld, vue %ld (en persp %ld), identité %ld, mult %ld (proj %ld), frustum %ld (hors proj %ld), ortho %ld, swap %ld, tests %ld, dessins %ld, oeil le plus proche %.1f %.1f %.1f (w %.1f, écran %.2f %.2f, P11 %.1f)",
		g_n[0], g_n[1], g_n[2], g_nMvPersp, g_n[3], g_n[4], g_nMultP, g_n[5], g_nFrustumHors, g_n[6], g_n[7], g_n[8], g_n[9], g_exEx, g_exEy, g_exEz, g_exW, g_exNx, g_exNy, g_exP11);
	g_exVu = 0;
}
void publier(bool actif, float jx, float jy, float jz, const Fantome* f, int n)
{
	if (!g_csOk) return;
	EnterCriticalSection(&g_cs);
	g_p.actif = actif; g_p.jx = jx; g_p.jy = jy; g_p.jz = jz;
	g_p.n = std::clamp(n, 0, MAX);
	if (f && g_p.n) memcpy(g_p.f, f, sizeof(Fantome) * static_cast<size_t>(g_p.n));
	LeaveCriticalSection(&g_cs);
}
bool camera(float* V, float* P, int& variante, unsigned long long& age)
{
	if (!g_csOk) return false;
	EnterCriticalSection(&g_cs);
	const bool ok = g_p.cam;
	if (ok) { memcpy(V, g_p.V, sizeof(g_p.V)); memcpy(P, g_p.P, sizeof(g_p.P)); variante = g_p.variante; age = GetTickCount64() - g_p.quand; }
	LeaveCriticalSection(&g_cs);
	return ok;
}

} // namespace rgl
