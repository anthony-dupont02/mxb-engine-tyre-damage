// Tests de la copie de secours des sauvegardes (src/secours.h) - 3.0 RC7
#undef NDEBUG
#include "secours.h"
#include <cassert>
#include <cstdio>
#include <string>

static void ecrire(const std::string& p, const std::string& s) { FILE* f = std::fopen(p.c_str(), "wb"); assert(f); std::fwrite(s.data(), 1, s.size(), f); std::fclose(f); }
static std::string lire(const std::string& p) { std::string s; secours::lireTout(p.c_str(), s); return s; }
static void effacer(const std::string& p) { for (const char* x : {"", ".sauvegarde", ".sauvegarde2", ".corrompu", ".sauvegarde.tmp"}) std::remove((p + x).c_str()); }

int main()
{
	using namespace secours;
	// textes
	assert(verifierTexte("[portefeuille]\r\ncredits=120\r\n\r\n[Bike 1]\r\nmoteur=12.5\r\n") == VALIDE);
	assert(verifierTexte("\xEF\xBB\xBF; commentaire\n[a]\nb=\n") == VALIDE);
	assert(verifierTexte("") == CORROMPU);                         // fichier vidé
	assert(verifierTexte(std::string("[a]\nb=1\n\0\0\0\0", 12)) == CORROMPU);   // octets nuls (coupure de courant)
	assert(verifierTexte("[a]\nb=1\ncred") == CORROMPU);            // ligne coupée
	assert(verifierTexte("[portefeu") == CORROMPU);                 // section coupée
	assert(verifierTexte("\n\n  \n") == CORROMPU);                  // rien d'utile
	assert(verifierTexte(std::string("\xFF\xFE[\0a\0]\0", 8)) == VALIDE);       // UTF-16 de Windows

	const std::string p = "test_secours_tmp.ini";
	effacer(p);
	// absent : rien n'est créé
	Resultat r = proteger(p.c_str());
	assert(r.etat == ABSENT && !r.sauvegarde && verifier((p + ".sauvegarde").c_str()) == ABSENT && verifier(p.c_str()) == ABSENT);
	// 1er lancement : copie
	ecrire(p, "[portefeuille]\ncredits=100\n");
	r = proteger(p.c_str());
	assert(r.etat == VALIDE && r.sauvegarde && lire(p + ".sauvegarde") == "[portefeuille]\ncredits=100\n");
	// 2e lancement : l'ancienne copie passe en .sauvegarde2
	ecrire(p, "[portefeuille]\ncredits=250\n");
	r = proteger(p.c_str());
	assert(lire(p + ".sauvegarde") == "[portefeuille]\ncredits=250\n" && lire(p + ".sauvegarde2") == "[portefeuille]\ncredits=100\n");
	// fichier abîmé : remis depuis la dernière copie saine, l'abîmé est gardé
	const std::string abime("[portefeuille]\ncre\0\0\0", 21); ecrire(p, abime);
	r = proteger(p.c_str());
	assert(r.etat == CORROMPU && r.restaure && r.copie == 1);
	assert(lire(p) == "[portefeuille]\ncredits=250\n" && lire(p + ".corrompu") == abime);
	assert(lire(p + ".sauvegarde2") == "[portefeuille]\ncredits=100\n");     // pas tournée
	// la copie 1 aussi abîmée : la copie 2 sert
	ecrire(p, ""); ecrire(p + ".sauvegarde", "[x");
	r = proteger(p.c_str());
	assert(r.restaure && r.copie == 2 && lire(p) == "[portefeuille]\ncredits=100\n");
	// aucune copie saine : le fichier n'est pas touché
	ecrire(p, "[a"); ecrire(p + ".sauvegarde", ""); ecrire(p + ".sauvegarde2", "[b");
	r = proteger(p.c_str());
	assert(r.etat == CORROMPU && !r.restaure && lire(p) == "[a");
	// une copie saine n'est jamais écrasée par un fichier abîmé
	ecrire(p, "[ok]\nv=1\n"); proteger(p.c_str()); ecrire(p, "[ok]\nv"); proteger(p.c_str());
	assert(lire(p + ".sauvegarde") == "[ok]\nv=1\n" && lire(p) == "[ok]\nv=1\n");
	assert(verifier((p + ".sauvegarde.tmp").c_str()) == ABSENT);
	effacer(p);
	std::puts("test_secours : OK");
	return 0;
}
