// MXB Race Team Menu : tests de la partie sans Windows (copie de testsetup.mnu, langues, repères)
#include <cassert>
#include <cstdio>
#include "rtm_menus.h"

int main()
{
	using namespace rtm;
	const std::string mnu =
		"dialog\r\n{\r\n\tname idd_testing_setup\r\n}\r\n\r\ndialog\r\n{\r\n\tname idd_testing_set\r\n"
		"\titem_text\r\n\t{\r\n\t\tname id_weathertext\r\n\t\trect 0.4 0.2 0.6 0.22\r\n\t\ttextid weather\r\n\t\tcolor 255 1 2 3\r\n\t\tbackcolor 255 4 5 6\r\n\t}\r\n"
		"\titem_checkbox\r\n\t{\r\n\t\tname ID_CRASHMODE\r\n\t\ttextid overjump_crash\r\n\t\tcolor 255 7 8 9\r\n\t}\r\n}\r\n\r\ndialog\r\n{\r\n\tname idd_track_image\r\n}\r\n";
	int n = 0;
	const std::string p = patchTestsetup(mnu, &n);
	assert(n == 1 && !p.empty());
	// le panneau est dans idd_testing_set, avant idd_track_image ; couleurs reprises du mod de menus
	const size_t set = p.find("name idd_testing_set"), img = p.find("name idd_track_image"), tete = p.find("ID_RTM_HEAD");
	assert(tete > set && tete < img && p.find("ID_RTM_C1") < img && p.find("ID_RTM_C2") == std::string::npos);
	assert(p.find("backcolor 255 4 5 6") != std::string::npos && p.find("color 255 7 8 9", tete) != std::string::npos);
	assert(p.find("\r\n\titem_checkbox\r\n\t{\r\n\t\tname ID_RTM_C0") != std::string::npos);
	assert(patchTestsetup(p).empty());                         // déjà faite
	assert(patchTestsetup("dialog\n{\n\tname autre\n}\n").empty());   // boîte absente
	// Fichiers de langue
	const std::string s = patchStr("Testing\r\nJouer\r\n", 'F');
	assert(s.find("rtm_titre\r\nRACE TEAM - CHAMPIONNAT\r\n") != std::string::npos && s.find(idLigne(L_CASE0 + 1)) != std::string::npos);
	assert(patchStr(s, 'F').empty() && langueFichier("Fran\xE7" "ais.str") == 'F' && langueFichier("english.str") == 'E');
	// Repères
	const std::string m = marque(3, 'F'); int l = 0; char lg = 0;
	assert(m.size() == static_cast<size_t>(LARGEUR_MARQUE) && lireMarque(m.c_str(), m.size(), l, lg) && l == 3 && lg == 'F');
	const std::string c = marque(L_CASE0 + 1, 'E');
	assert(lireMarque(c.c_str(), c.size(), l, lg) && l == L_CASE0 + 1 && lg == 'E');
	assert(!lireMarque("~RTM08F~", 8, l, lg) && !lireMarque("~RTM12F~", 8, l, lg));                  // ligne non utilisée
	assert(!lireMarque("~ETD03F~", 8, l, lg));                  // repère de Garage Info : pas le nôtre
	// Cases sous les lignes, dans la boîte (bas de l'image : 0.944)
	assert(rectCase(0).y0 > rectTexte(NB_TEXTES - 1).y1 && rectCase(NB_CASES - 1).y1 < 0.944f && rectTexte(0).y0 > 0.544f);
	printf("Race Team Menu : OK\n");
	return 0;
}
