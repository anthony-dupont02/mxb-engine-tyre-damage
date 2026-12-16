// ============================================================================
// ini_groupe.h - 3.1 : écritures d'INI groupées.
// WritePrivateProfileStringA rouvre, relit et réécrit tout le fichier à
// chaque valeur. Les sauvegardes faites en roulant (moto, portefeuille,
// pilote) en écrivent une centaine : avec un dossier Documents synchronisé
// (OneDrive) ou analysé par l'antivirus, l'image du jeu se figeait 1 à 2 s.
// Dans un « lot », les écritures sont gardées en mémoire puis appliquées en
// une seule lecture + une seule écriture par section (Get/WritePrivateProfileSectionA).
// Une lecture du même fichier pendant le lot applique d'abord ce qui attend.
// Sous Windows, le lot est écrit par un fil en arrière-plan : le jeu ne
// touche plus le disque pendant qu'il dessine (journal du 16/12 : chaque
// sauvegarde de la minute figeait une image 360 à 390 ms). Une lecture ou une
// écriture directe attend d'abord que ce fil ait fini (ordre conservé).
// ============================================================================
#pragma once

#include <string>
#include <vector>
#include <cstring>

namespace ini_groupe
{
	struct Ecriture { std::string chemin, section, cle, valeur; bool efface; };
	inline std::vector<Ecriture>& attente() { static std::vector<Ecriture> v; return v; }
	inline int& profondeur() { static int p = 0; return p; }
	inline bool memeTexte(const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) == 0; }

	// Applique une section : lit ses lignes « clé=valeur », remplace / ajoute / efface, réécrit en une fois.
	inline bool appliquerSection(const std::string& chemin, const std::string& section, const std::vector<const Ecriture*>& liste)
	{
		static std::vector<char> tampon(1 << 17);
		const DWORD lu = GetPrivateProfileSectionA(section.c_str(), tampon.data(), static_cast<DWORD>(tampon.size()), chemin.c_str());
		if (lu >= tampon.size() - 2) return false;   // section trop grande : on écrira clé par clé
		std::vector<std::string> lignes;
		for (const char* p = tampon.data(); *p; p += std::strlen(p) + 1) lignes.emplace_back(p);
		auto cleDe = [](const std::string& l) {
			const size_t eg = l.find('=');
			std::string c = l.substr(0, eg == std::string::npos ? l.size() : eg);
			while (!c.empty() && (c.back() == ' ' || c.back() == '\t')) c.pop_back();
			size_t d = 0; while (d < c.size() && (c[d] == ' ' || c[d] == '\t')) ++d;
			return c.substr(d);
		};
		for (const Ecriture* e : liste) {
			bool trouve = false;
			for (size_t i = 0; i < lignes.size(); ++i) {
				if (lignes[i].empty() || lignes[i][0] == ';' || !memeTexte(cleDe(lignes[i]), e->cle)) continue;
				if (e->efface) lignes.erase(lignes.begin() + static_cast<long>(i));
				else lignes[i] = e->cle + "=" + e->valeur;
				trouve = true;
				break;
			}
			if (!trouve && !e->efface) lignes.push_back(e->cle + "=" + e->valeur);
		}
		std::string bloc;
		for (const std::string& l : lignes) { bloc += l; bloc += '\0'; }
		bloc += '\0';
		if (lignes.empty()) bloc += '\0';
		return WritePrivateProfileSectionA(section.c_str(), bloc.c_str(), chemin.c_str()) != 0;
	}

	// Écrit une liste d'écritures sur le disque (section par section)
	inline void ecrireListe(std::vector<Ecriture>& aEcrire)
	{
		std::vector<bool> fait(aEcrire.size(), false);
		for (size_t i = 0; i < aEcrire.size(); ++i) {
			if (fait[i]) continue;
			std::vector<const Ecriture*> liste;   // même fichier et même section, dans l'ordre
			for (size_t j = i; j < aEcrire.size(); ++j)
				if (!fait[j] && memeTexte(aEcrire[j].chemin, aEcrire[i].chemin) && memeTexte(aEcrire[j].section, aEcrire[i].section)) { liste.push_back(&aEcrire[j]); fait[j] = true; }
			if (!appliquerSection(aEcrire[i].chemin, aEcrire[i].section, liste))
				for (const Ecriture* e : liste)   // repli : une écriture par clé, comme avant
					WritePrivateProfileStringA(e->section.c_str(), e->cle.c_str(), e->efface ? nullptr : e->valeur.c_str(), e->chemin.c_str());
		}
	}

#if defined(_WIN32) && !defined(MXB_SHIM_INI_TEST) && !defined(MXB_INI_SYNCHRONE)
	// --- fil d'écriture en arrière-plan (Windows) ---
	struct Fil
	{
		SRWLOCK verrou = SRWLOCK_INIT;          // protège file / actif / arret
		CONDITION_VARIABLE signal = CONDITION_VARIABLE_INIT;
		SRWLOCK disque = SRWLOCK_INIT;          // tenu pendant les accès au disque
		std::vector<std::vector<Ecriture>> file;
		HANDLE fil = nullptr;
		bool arret = false;
	};
	inline Fil& fil() { static Fil f; return f; }
	inline DWORD WINAPI boucleFil(LPVOID)
	{
		Fil& f = fil();
		for (;;) {
			AcquireSRWLockExclusive(&f.disque);   // pris avant la file : une lecture attend la fin de l'écriture
			AcquireSRWLockExclusive(&f.verrou);
			while (f.file.empty() && !f.arret) {
				ReleaseSRWLockExclusive(&f.disque);
				SleepConditionVariableSRW(&f.signal, &f.verrou, INFINITE, 0);
				ReleaseSRWLockExclusive(&f.verrou);
				AcquireSRWLockExclusive(&f.disque);
				AcquireSRWLockExclusive(&f.verrou);
			}
			if (f.file.empty() && f.arret) { ReleaseSRWLockExclusive(&f.verrou); ReleaseSRWLockExclusive(&f.disque); return 0; }
			std::vector<std::vector<Ecriture>> lot; lot.swap(f.file);
			ReleaseSRWLockExclusive(&f.verrou);
			for (auto& l : lot) ecrireListe(l);
			ReleaseSRWLockExclusive(&f.disque);
		}
	}
	// Confie une liste au fil (le démarre au premier usage)
	inline void confier(std::vector<Ecriture>&& l)
	{
		Fil& f = fil();
		AcquireSRWLockExclusive(&f.verrou);
		if (!f.fil && !f.arret) f.fil = CreateThread(nullptr, 0, boucleFil, nullptr, 0, nullptr);
		const bool sansFil = !f.fil;
		if (!sansFil) { f.file.push_back(std::move(l)); WakeConditionVariable(&f.signal); }
		ReleaseSRWLockExclusive(&f.verrou);
		if (sansFil) ecrireListe(l);   // fil impossible : comme avant
	}
	// Attend que tout ce qui a été confié soit sur le disque (avant une lecture ou une écriture directe)
	inline void attendre()
	{
		Fil& f = fil();
		for (;;) {
			AcquireSRWLockExclusive(&f.disque);
			AcquireSRWLockShared(&f.verrou);
			const bool vide = f.file.empty();
			ReleaseSRWLockShared(&f.verrou);
			if (vide) { ReleaseSRWLockExclusive(&f.disque); return; }
			// le fil n'a pas encore pris la file : on l'écrit nous-mêmes
			AcquireSRWLockExclusive(&f.verrou);
			std::vector<std::vector<Ecriture>> lot; lot.swap(f.file);
			ReleaseSRWLockExclusive(&f.verrou);
			for (auto& l : lot) ecrireListe(l);
			ReleaseSRWLockExclusive(&f.disque);
		}
	}
	// Fin du plugin : tout écrire et arrêter le fil
	inline void arreter()
	{
		Fil& f = fil();
		AcquireSRWLockExclusive(&f.verrou);
		f.arret = true; WakeConditionVariable(&f.signal);
		HANDLE h = f.fil;
		ReleaseSRWLockExclusive(&f.verrou);
		if (h) { WaitForSingleObject(h, 5000); CloseHandle(h); f.fil = nullptr; }
		attendre();
	}
#else
	inline void confier(std::vector<Ecriture>&& l) { ecrireListe(l); }   // tests : synchrone
	inline void attendre() {}
	inline void arreter() {}
#endif

	// Envoie ce qui attend dans le lot (pour un fichier, ou tous si chemin == nullptr) ;
	// enArrierePlan = false : écrit tout de suite (une lecture en a besoin)
	inline void vider(const char* chemin = nullptr, bool enArrierePlan = false)
	{
		std::vector<Ecriture>& v = attente();
		if (v.empty()) return;
		std::vector<Ecriture> reste, aEcrire;
		for (Ecriture& e : v) (chemin && !memeTexte(e.chemin, chemin) ? reste : aEcrire).push_back(std::move(e));
		v.swap(reste);
		if (enArrierePlan) { confier(std::move(aEcrire)); return; }
		attendre();
		ecrireListe(aEcrire);
	}
	inline bool enAttente(const char* chemin)
	{
		for (const Ecriture& e : attente()) if (memeTexte(e.chemin, chemin)) return true;
		return false;
	}

	// Écritures dont la réussite doit être connue tout de suite (versement des récompenses de
	// carrière : il ne doit jamais être payé deux fois ni perdu) : directes, même dans un lot
	inline int& directes() { static int d = 0; return d; }
	struct Direct
	{
		Direct() { ++directes(); }
		~Direct() { --directes(); }
		Direct(const Direct&) = delete; Direct& operator=(const Direct&) = delete;
	};

	// Remplacent les fonctions de Windows dans casse.cpp (voir les #define plus bas)
	inline BOOL ecrire(const char* section, const char* cle, const char* valeur, const char* chemin)
	{
		if (!section || !cle || !chemin || directes() > 0) {   // effacer une section entière : rare, direct
			if (chemin && enAttente(chemin)) vider(chemin);   // garder l'ordre des écritures
			attendre();
			return WritePrivateProfileStringA(section, cle, valeur, chemin);
		}
		if (profondeur() <= 0) {   // 3.1 : écriture isolée, elle aussi en arrière-plan (historique des chutes : 80 ms)
			if (enAttente(chemin)) vider(chemin, true);
			std::vector<Ecriture> une;
			une.push_back({chemin, section, cle, valeur ? valeur : "", valeur == nullptr});
			confier(std::move(une));
			return TRUE;
		}
		attente().push_back({chemin, section, cle, valeur ? valeur : "", valeur == nullptr});
		return TRUE;
	}
	inline UINT lireInt(const char* section, const char* cle, int defaut, const char* chemin)
	{
		if (chemin && enAttente(chemin)) vider(chemin);
		attendre();
		return GetPrivateProfileIntA(section, cle, defaut, chemin);
	}
	inline DWORD lireTexte(const char* section, const char* cle, const char* defaut, char* tampon, DWORD taille, const char* chemin)
	{
		if (chemin && enAttente(chemin)) vider(chemin);
		attendre();
		return GetPrivateProfileStringA(section, cle, defaut, tampon, taille, chemin);
	}

	// Lot d'écritures : tout ce qui est écrit pendant sa vie part en une fois à la fin du dernier lot ouvert
	struct Lot
	{
		Lot() { ++profondeur(); }
		~Lot() { if (--profondeur() <= 0) { profondeur() = 0; vider(nullptr, true); } }   // en arrière-plan
		Lot(const Lot&) = delete; Lot& operator=(const Lot&) = delete;
	};
}
