// MXB Race Team 3.2 : voix du coach. Voir voix.h.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sapi.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include "voix.h"

namespace voix {
namespace {
HANDLE g_fil = nullptr, g_evt = nullptr;
CRITICAL_SECTION g_cs;
bool g_csOk = false;
std::atomic<bool> g_fin{false}, g_dispo{false};
wchar_t g_texte[512] = {};
bool g_nouveau = false, g_taire = false;
int g_volume = 80, g_langue = 0x40C;
char g_nom[96] = {};
char g_msg[3][160] = {}; int g_nMsg = 0;

void note(const char* m) { if (!g_csOk) return; EnterCriticalSection(&g_cs); if (g_nMsg < 3) snprintf(g_msg[g_nMsg++], 160, "%s", m); LeaveCriticalSection(&g_cs); }

ISpObjectToken* chercher(const wchar_t* categorie, int langue)
{
	ISpObjectTokenCategory* cat = nullptr;
	if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_ISpObjectTokenCategory, reinterpret_cast<void**>(&cat))) || !cat) return nullptr;
	ISpObjectToken* token = nullptr;
	if (SUCCEEDED(cat->SetId(categorie, FALSE))) {
		wchar_t filtre[32]; swprintf(filtre, 32, L"Language=%X", langue);
		IEnumSpObjectTokens* e = nullptr;
		if (SUCCEEDED(cat->EnumTokens(filtre, nullptr, &e)) && e) {
			ULONG n = 0;
			if (SUCCEEDED(e->GetCount(&n)) && n > 0) e->Next(1, &token, nullptr);
			e->Release();
		}
	}
	cat->Release();
	return token;
}

DWORD WINAPI boucle(LPVOID)
{
	if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) { note("Voix : COM indisponible"); return 0; }
	ISpVoice* v = nullptr;
	if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, reinterpret_cast<void**>(&v))) || !v) {
		note("Voix : synthèse vocale de Windows indisponible");
		CoUninitialize(); return 0;
	}
	// voix récentes (OneCore) d'abord, puis voix classiques
	ISpObjectToken* t = chercher(L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices", g_langue);
	if (!t) t = chercher(SPCAT_VOICES, g_langue);
	if (!t && g_langue != 0x409) { t = chercher(L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices", 0x409); if (!t) t = chercher(SPCAT_VOICES, 0x409); }
	if (t && SUCCEEDED(v->SetVoice(t))) {
		wchar_t* desc = nullptr;
		if (SUCCEEDED(t->GetStringValue(nullptr, &desc)) && desc) { WideCharToMultiByte(1252, 0, desc, -1, g_nom, sizeof(g_nom), nullptr, nullptr); CoTaskMemFree(desc); }
		g_dispo = true;
		char m[160]; snprintf(m, sizeof(m), "Voix du coach : %s", g_nom); note(m);
	} else note("Voix : aucune voix trouvée pour la langue (texte seulement)");
	if (t) t->Release();
	while (!g_fin) {
		WaitForSingleObject(g_evt, 500);
		if (g_fin) break;
		wchar_t texte[512]; bool dire = false, taire = false; int vol;
		EnterCriticalSection(&g_cs);
		if (g_nouveau) { wcscpy(texte, g_texte); dire = true; g_nouveau = false; }
		taire = g_taire; g_taire = false; vol = g_volume;
		LeaveCriticalSection(&g_cs);
		if (!g_dispo) continue;
		v->SetVolume(static_cast<USHORT>(vol < 0 ? 0 : vol > 100 ? 100 : vol));
		if (taire && !dire) v->Speak(L"", SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
		if (dire) v->Speak(texte, SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr);
	}
	v->Speak(L"", SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
	v->Release();
	CoUninitialize();
	return 0;
}
} // namespace

void demarrer(int langue)
{
	if (g_fil) return;
	if (!g_csOk) { InitializeCriticalSection(&g_cs); g_csOk = true; }
	g_langue = langue; g_fin = false;
	g_evt = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	g_fil = CreateThread(nullptr, 0, boucle, nullptr, 0, nullptr);
	if (g_fil) SetThreadPriority(g_fil, THREAD_PRIORITY_BELOW_NORMAL);
}
void arreter()
{
	if (!g_fil) return;
	g_fin = true; SetEvent(g_evt);
	WaitForSingleObject(g_fil, 2000);
	CloseHandle(g_fil); g_fil = nullptr;
	CloseHandle(g_evt); g_evt = nullptr;
	g_dispo = false;
}
void dire(const char* texte)
{
	if (!g_fil || !texte) return;
	EnterCriticalSection(&g_cs);
	MultiByteToWideChar(1252, 0, texte, -1, g_texte, 512); g_texte[511] = 0;
	g_nouveau = true;
	LeaveCriticalSection(&g_cs);
	SetEvent(g_evt);
}
void taire() { if (!g_fil) return; EnterCriticalSection(&g_cs); g_taire = true; g_nouveau = false; LeaveCriticalSection(&g_cs); SetEvent(g_evt); }
void volume(int p) { if (!g_csOk) { g_volume = p; return; } EnterCriticalSection(&g_cs); g_volume = p; LeaveCriticalSection(&g_cs); }
bool message(char* buf, int taille)
{
	if (!g_csOk) return false;
	EnterCriticalSection(&g_cs);
	const bool ok = g_nMsg > 0;
	if (ok) { snprintf(buf, taille, "%s", g_msg[0]); for (int i = 1; i < g_nMsg; ++i) memcpy(g_msg[i - 1], g_msg[i], 160); --g_nMsg; }
	LeaveCriticalSection(&g_cs);
	return ok;
}
bool disponible() { return g_dispo; }
const char* nom() { return g_nom; }
} // namespace voix
