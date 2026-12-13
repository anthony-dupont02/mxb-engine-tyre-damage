// Tests de MXB Visual Damage, étape 1 (sans le jeu ni OpenGL)
#include "reperage.h"
#include <cstdio>

static int g_echecs = 0;
#define VERIF(c) do { if (!(c)) { printf("ECHEC ligne %d : %s\n", __LINE__, #c); ++g_echecs; } } while (0)

int main()
{
	// Empreintes : stables, différentes si les données ou la taille changent
	std::vector<unsigned char> a(20000), b(20000);
	for (size_t i = 0; i < a.size(); ++i) a[i] = b[i] = static_cast<unsigned char>(i * 7);
	VERIF(vd::empreinte(a.data(), a.size()) == vd::empreinte(b.data(), b.size()));
	b[19990] ^= 1;   // fin des données
	VERIF(vd::empreinte(a.data(), a.size()) != vd::empreinte(b.data(), b.size()));
	VERIF(vd::empreinte(a.data(), 100) != vd::empreinte(a.data(), 101));
	VERIF(vd::empreinte(nullptr, 64) != vd::empreinte(nullptr, 128) && vd::empreinte(nullptr, 0) != 0);

	// Signature : texte aller-retour
	vd::Signature s{0x12AB34CDu, 0xDEADBEEFu, 7u, 3000u, 1024u};
	vd::Signature r;
	VERIF(vd::Signature::lire(s.texte().c_str(), r) && r == s);
	VERIF(!vd::Signature::lire("n'importe quoi", r));

	// Profil : écrire / relire, catégorie 0 = retirée
	vd::Profil p;
	p.fixer(s, 5);
	vd::Signature s2 = s; s2.debut = 0;
	p.fixer(s2, 1);
	p.fixer(s2, 0);
	p.fixer(vd::Signature{1, 2, 3, 6, 0}, 99);   // borné
	const std::string t = p.ecrire("KTM 450 SX-F");
	const vd::Profil q = vd::Profil::lire(t);
	VERIF(q.categorie(s) == 5 && q.categorie(s2) == 0 && q.categorie(vd::Signature{1, 2, 3, 6, 0}) == vd::NB_CATEGORIES - 1);
	VERIF(q.categories.size() == 2);
	VERIF(vd::Profil::lire("[pieces]\nmauvaise ligne\n\n").categories.empty());

	// Noms
	VERIF(vd::nomFichier("KTM 450 SX-F (2024)") == "KTM_450_SX-F__2024_");
	VERIF(vd::nomFichier("") == "moto");
	for (int c = 0; c < vd::NB_CATEGORIES; ++c) VERIF(vd::nomCategorie(c, true)[0] && vd::nomCategorie(c, false)[0]);
	VERIF(!strcmp(vd::nomCategorie(5, true), "Guidon"));

	// Liste des morceaux proches : ordre fixe, oubli des morceaux pas revus
	vd::Proches pr;
	pr.noter(vd::Signature{3, 0, 0, 30, 0}, 1.0f, 100);
	pr.noter(vd::Signature{1, 0, 0, 60, 0}, 2.0f, 100);
	pr.noter(vd::Signature{2, 0, 0, 90, 0}, 0.5f, 10);
	auto l = pr.liste(100, 30);
	VERIF(l.size() == 2 && l[0].sig.texture == 1 && l[1].sig.texture == 3 && l[0].triangles == 20);
	VERIF(pr.liste(200, 30).empty() && pr.taille() == 3);

	if (g_echecs) { printf("%d echec(s)\n", g_echecs); return 1; }
	printf("MXB Visual Damage (reperage) : tous les tests passent\n");
	return 0;
}
