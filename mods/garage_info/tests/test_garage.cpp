// Tests de MXB Garage Info (sans le jeu, sans fichiers du jeu : menus inventés au même format)
#include "garage_menus.h"
#include <cstdio>

static int g_echecs = 0;
#define VERIF(c) do { if (!(c)) { printf("ECHEC ligne %d : %s\n", __LINE__, #c); ++g_echecs; } } while (0)

static const char* MNU =
	"\r\ndialog\r\n{\r\n\tname idd_garage\r\n\titem_text\r\n\t{\r\n\t\tname ID_X\r\n\t}\r\n}\r\n"
	"\r\ndialog\r\n{\r\n\tname idd_garage_others\r\n"
	"\titem_text\r\n\t{\r\n\t\tname ID_GEOMTEXT\r\n\t\trect 0 0 1 1\r\n\t\ttext\r\n\t\t{\r\n\t\t\tfont main.fnt\r\n\t\t}\r\n\t\ttextid geom_garage\r\n\t\tcolor 255 1 2 3\r\n\t\tbackcolor 255 4 5 6\r\n\t}\r\n"
	"\titem_text\r\n\t{\r\n\t\tname ID_TEXT1\r\n\t\ttext\r\n\t\t{\r\n\t\t}\r\n\t\ttextid swingarm_garage\r\n\t\tcolor 255 7 8 9\r\n\t\tbackcolor 0 0 0 0\r\n\t}\r\n"
	"}\r\n\r\ndialog\r\n{\r\n\tname idd_garage_others2\r\n\titem_text\r\n\t{\r\n\t\tname ID_GEOMTEXT\r\n\t\ttextid geom_garage\r\n\t\tcolor 255 1 2 3\r\n\t\tbackcolor 255 4 5 6\r\n\t}\r\n}\r\n"
	"\r\ndialog\r\n{\r\n\tname idd_garage_othersX\r\n}\r\n"
	"\r\ndialog\r\n{\r\n\tname idd_garage_suspensions\r\n\titem_text\r\n\t{\r\n\t\tname ID_FORK\r\n\t\ttextid fork\r\n\t\tcolor 255 11 12 13\r\n\t\tbackcolor 255 14 15 16\r\n\t}\r\n}\r\n";

static int compter(const std::string& t, const std::string& m)
{
	int n = 0;
	for (size_t p = t.find(m); p != std::string::npos; p = t.find(m, p + 1)) ++n;
	return n;
}

int main()
{
	// --- Menus
	int boites = 0;
	const std::string p = gm::patchGarage(MNU, &boites);
	VERIF(boites == 3);
	VERIF(compter(p, "name ID_ETD_GARAGE") == 2);
	VERIF(compter(p, "name ID_ETD_P17\r\n") == 2 && compter(p, "name ID_ETD_P18") == 0);   // 0.5 : 18 pièces (disques)
	VERIF(compter(p, "textid etd_garage_18") == 2 && compter(p, "textid etd_garage_22") == 2);
	VERIF(compter(p, "textid etd_garage_35") == 1 && compter(p, "textid etd_garage_36") == 0);
	VERIF(p.find("backcolor 255 14 15 16") != std::string::npos);     // titre au style de l'onglet Suspensions
	{   // colonnes des pièces : 9 à gauche, 9 à droite (0.5), dans le panneau
		const gm::Rect a = gm::rectPiece(0), b = gm::rectPiece(8), c = gm::rectPiece(9), e = gm::rectPiece(17);
		VERIF(a.x0 < c.x0 && b.y0 > a.y0 && c.y0 == a.y0 && e.y1 < gm::Y_TOTAL && e.x1 <= 0.5126f && gm::Y_RESULTAT + 0.0223f < 0.911f);
	}
	VERIF(compter(p, "{") == compter(p, "}"));
	VERIF(p.find("color 255 7 8 9") != std::string::npos);          // couleur reprise du mod de menus
	VERIF(p.find("backcolor 255 4 5 6") != std::string::npos);
	VERIF(p.find("\n") == p.find("\r\n") + 1);                       // fins de ligne gardées
	{   // nos lignes sont bien dans la boîte idd_garage_others, pas dans idd_garage_othersX
		size_t d, f;
		VERIF(gm::boiteDialogue(p, "idd_garage_others", d, f));
		VERIF(p.find("ID_ETD_HEAD", d) < f);
		VERIF(gm::boiteDialogue(p, "idd_garage_othersX", d, f));
		VERIF(p.substr(d, f - d).find("ID_ETD") == std::string::npos);
	}
	VERIF(gm::patchGarage(p).empty());                                  // déjà fait : rien
	VERIF(gm::patchGarage("dialog\n{\n\tname idd_garage\n}\n").empty());

	// --- Fichiers de langue
	const std::string s = gm::patchStr("yes\r\nYES\r\nno\r\nNO\r\n", 'F');
	VERIF(s.find("etd_garage_head\r\nMXB Engine & Tyre Damage") != std::string::npos);
	VERIF(s.find("etd_garage_07\r\n~ETD07F~....") != std::string::npos);
	VERIF(s.find("etd_garage_18\r\n~ETD18F~") != std::string::npos && s.find("etd_garage_19") == std::string::npos && s.find("etd_garage_30\r\n~ETD30F~") != std::string::npos);
	VERIF(s.find("Atelier") != std::string::npos && gm::patchStr("a\nb\n", 'E').find("Workshop") != std::string::npos);
	VERIF(gm::patchStr(s, 'F').empty());
	VERIF(gm::langueFichier("Fran\xE7" "ais.str") == 'F' && gm::langueFichier("fran\xC3\xA7" "ais.str") == 'F' && gm::langueFichier("english.str") == 'E');
	{
		const std::string m = gm::marque(9, 'E');
		int l; char g;
		VERIF(m.size() == static_cast<size_t>(gm::LARGEUR_MARQUE));
		VERIF(gm::lireMarque(m.c_str(), m.size(), l, g) && l == 9 && g == 'E');
		VERIF(!gm::lireMarque("~ETD99F~", 8, l, g));
		VERIF(!gm::lireMarque("~ETD19F~", 8, l, g));                   // numéro pas utilisé
		VERIF(!gm::lireMarque("~ETD0", 5, l, g));
	}

	// --- Archive : décompression (bloc fixe et bloc dynamique), copie avec remplacement
	{
		// « hello hello hello hello » compressé (zlib.compress, en-tête et Adler retirés)
		static const unsigned char DEF[] = {0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x57, 0xc8, 0x40, 0x27, 0x01};
		std::string o;
		VERIF(gm::Inflate::decompresser(DEF, sizeof(DEF), o, 23) && o == "hello hello hello hello");
		VERIF(!gm::Inflate::decompresser(DEF, 3, o, 23));
	}
	{
		std::string z;   // archive minimale : une entrée non compressée
		const std::string nom = "ui/a.str", d = "yes\r\nYES\r\n";
		gm::ecrire32(z, 0x04034b50u); gm::ecrire16(z, 20); gm::ecrire16(z, 0); gm::ecrire16(z, 0); gm::ecrire16(z, 0); gm::ecrire16(z, 0);
		gm::ecrire32(z, gm::crc32(d)); gm::ecrire32(z, static_cast<uint32_t>(d.size())); gm::ecrire32(z, static_cast<uint32_t>(d.size()));
		gm::ecrire16(z, static_cast<uint32_t>(nom.size())); gm::ecrire16(z, 0); z += nom; z += d;
		const size_t cd = z.size();
		gm::ecrire32(z, 0x02014b50u); gm::ecrire16(z, 20); gm::ecrire16(z, 20); gm::ecrire16(z, 0); gm::ecrire16(z, 0); gm::ecrire16(z, 0); gm::ecrire16(z, 0);
		gm::ecrire32(z, gm::crc32(d)); gm::ecrire32(z, static_cast<uint32_t>(d.size())); gm::ecrire32(z, static_cast<uint32_t>(d.size()));
		gm::ecrire16(z, static_cast<uint32_t>(nom.size())); for (int i = 0; i < 4; ++i) gm::ecrire16(z, 0); gm::ecrire32(z, 0); gm::ecrire32(z, 0); z += nom;
		const size_t tcd = z.size() - cd;
		gm::ecrire32(z, 0x06054b50u); gm::ecrire16(z, 0); gm::ecrire16(z, 0); gm::ecrire16(z, 1); gm::ecrire16(z, 1);
		gm::ecrire32(z, static_cast<uint32_t>(tcd)); gm::ecrire32(z, static_cast<uint32_t>(cd)); gm::ecrire16(z, 0);
		std::vector<gm::EntreeZip> e;
		VERIF(gm::lireZip(z, e) && e.size() == 1 && e[0].nom == nom);
		std::string lu;
		VERIF(gm::extraire(z, e[0], lu) && lu == d);
		const std::string nz = gm::reconstruireZip(z, {{nom, gm::patchStr(d, 'E')}, {"ui/b.mnu", "x"}});
		std::vector<gm::EntreeZip> e2;
		VERIF(gm::lireZip(nz, e2) && e2.size() == 2);
		VERIF(gm::extraire(nz, e2[0], lu) && lu.find("~ETD01E~") != std::string::npos);
		VERIF(gm::extraire(nz, e2[1], lu) && lu == "x");
		VERIF(gm::crc32("123456789") == 0xCBF43926u);
	}

	// --- Rapport SetupPilot
	{
		const std::string r =
			"\xEF\xBB\xBF=====\n  SETUPPILOT MX - rapport de test n\xC2\xB0" "4\n=====\nMoto      : KTM 450\nPiste     : Club MX\n"
			"SCORE SUSPENSION : 68 / 100\n\n=====\n  PROCHAIN TEST : change SEULEMENT ceci\n=====\n"
			"  D\xC3\xA9tente fourche : 10  ->  12 clics\n\n  AUTO-R\xC3\xA9GLAGE : garder\n\n--- FICHE ---\n";
		const gm::RapportSetup x = gm::lireRapport(r);
		VERIF(x.lu && x.numero == 4 && x.score == 68 && x.moto == "KTM 450" && x.piste == "Club MX");
		VERIF(!x.conseils.empty() && x.conseils[0] == "Detente fourche : 10  ->  12 clics");
		const gm::RapportSetup y = gm::lireRapport("  SETUPPILOT MX - test report #2\nSUSPENSION SCORE: 81 / 100\n  NEXT TEST: change ONLY this\n=====\n  Rear rebound: 12 -> 14\n");
		VERIF(y.numero == 2 && y.score == 81 && y.conseils.size() == 1 && y.conseils[0] == "Rear rebound: 12 -> 14");
	}

	// --- Lignes
	{
		gm::Donnees d;
		std::vector<std::string> l = gm::lignes(d);
		VERIF(l.size() == static_cast<size_t>(gm::NB_LIGNES));
		VERIF(l[gm::L_ACTIF].find("ACTIF") != std::string::npos);
		VERIF(l[gm::L_CREDITS].find("Choisis une moto") != std::string::npos);
		d.moto = "Yamaha"; l = gm::lignes(d);
		VERIF(l[gm::L_CREDITS].find("sors une fois") != std::string::npos || l[gm::L_CREDITS].find("sors") != std::string::npos);
		d.etatConnu = true; d.economie = true; d.credits = 500; d.etdActif = false;
		for (int k = 0; k < gm::NB_PIECES; ++k) d.pieces[k] = {true, false, 50, "2 %"};
		d.pieces[6] = {true, true, 800, "45 %"};      // moteur
		d.pieces[1] = {true, true, 60, "crev\xE9"};    // pneu AR (texte CP1252 de E&TD)
		d.pieces[4] = {true, true, 120, "30 %"};
		d.cochees = gm::BITS_PIECES[6] | gm::BITS_PIECES[1] | gm::BITS_PIECES[9];   // guidon coché mais en bon état : ignoré
		d.commandees = gm::BITS_PIECES[4];
		l = gm::lignes(d);
		VERIF(l[gm::L_ACTIF].find("COUPE") != std::string::npos);
		VERIF(l[gm::L_CREDITS].find("Credits : 500") != std::string::npos);
		VERIF(l[gm::L_PIECE0 + 6] == "[X] Moteur 45/100 800cr");
		VERIF(l[gm::L_PIECE0 + 4].rfind("[=] Kit chaine", 0) == 0 && l[gm::L_PIECE0 + 4].find("cr") == std::string::npos);
		VERIF(l[gm::L_PIECE0 + 0].rfind(" -  Pneu AV", 0) == 0);
		VERIF(l[gm::L_PIECE0 + 9].rfind(" -  Guidon", 0) == 0);
		int nb = 0;
		VERIF(gm::totalCoche(d, &nb) == 860 && nb == 2);
		VERIF(l[gm::L_TOTAL].find("2 piece(s), 860 cr (credits insuffisants)") != std::string::npos);
		d.economie = false; l = gm::lignes(d);
		VERIF(l[gm::L_TOTAL].find("2 piece(s) - posees") != std::string::npos && l[gm::L_PIECE0 + 6] == "[X] Moteur 45/100");
		d.resultat = "Derniere commande : 2 piece(s)"; d.message = ""; l = gm::lignes(d);
		VERIF(l[gm::L_RESULTAT] == d.resultat);
		d.message = "Guidon : en bon etat"; l = gm::lignes(d);
		VERIF(l[gm::L_RESULTAT] == d.message);
		d.piloteConnu = true; d.fatigue = 70;
		d.blessures = {{0, 3, 40000}, {5, 1, 300}, {3, 2, 7200}};
		d.setup.lu = true; d.setup.numero = 3; d.setup.score = 70; d.setup.piste = "Club"; d.setup.conseils = {"Ressort AR : 54 -> 56", ">>> Reglage pret : 450_auto2"};
		l = gm::lignes(d);
		VERIF(l[gm::L_SUSP0].find("Test 3 (Club) : score 70") != std::string::npos);
		VERIF(l[gm::L_SUSP0 + 1] == "  Ressort AR : 54 -> 56");
		VERIF(l[gm::L_SUSP0 + 3].find("fatigue 70/100  -  3 blessure(s)") != std::string::npos);
		VERIF(l[gm::L_SUSP0 + 4].find("Poignet droit (grave, 11h06)") != std::string::npos);
		bool cheville = false;
		for (const std::string& x : l) {
			cheville |= x.find("Cheville (legere, 5 min)") != std::string::npos;
			VERIF(x.size() < static_cast<size_t>(gm::LARGEUR_MARQUE));
			for (unsigned char c : x) VERIF(c >= 32 && c < 128);
		}
		VERIF(cheville);
		for (int k = 0; k < gm::NB_PIECES; ++k) VERIF(l[static_cast<size_t>(gm::L_PIECE0 + k)].size() <= 36);
		d.fr = false; l = gm::lignes(d);
		VERIF(l[gm::L_ACTIF].find("OFF") != std::string::npos && l[gm::L_PIECE0 + 6].find("Engine 45/100") != std::string::npos);
		for (int i = 0; i < gm::NB_LIGNES; ++i) if (!gm::ligneUtilisee(i)) VERIF(l[static_cast<size_t>(i)].empty());
	}

	{   // 0.5 : qualités (posée après le nom, achetée après le prix), disques, largeur d'une colonne
		gm::Donnees d; d.etatConnu = true; d.economie = true; d.credits = 900; d.moto = "M"; d.fr = true;
		for (int k = 0; k < gm::NB_PIECES; ++k) d.pieces[k] = {true, true, 350, "36 %", 3, 1};
		d.pieces[6] = {true, true, 800, "45 %", 0, 3};
		d.pieces[17] = {true, true, 140, "50 %", 1, 0};
		std::vector<std::string> l = gm::lignes(d);
		VERIF(l[gm::L_PIECE0 + 6] == "[ ] Moteur 45/100 800cr(C)");
		VERIF(l[gm::L_PIECE0 + 17] == "[ ] Disques (R) 50/100 140cr");
		VERIF(l[gm::L_PIECE0 + 0] == "[ ] Pneu AV (C) 36/100 350cr(R)");
		for (bool fr : {true, false}) {
			d.fr = fr; l = gm::lignes(d);
			for (int k = 0; k < gm::NB_PIECES; ++k) {
				const std::string& x = l[gm::L_PIECE0 + k];
				VERIF(x.size() <= 36 && x.find("cr") != std::string::npos);   // le prix n'est jamais coupé
			}
		}
		VERIF(gm::lignes(d)[gm::L_PIECE0 + 17].find("Brake discs") != std::string::npos);
	}
	{   // 0.4 : aucun « % » dans les textes écrits dans la mémoire du jeu
		gm::Donnees d; d.etatConnu = true; d.economie = true; d.credits = 500; d.fatigue = 33.0f;
		for (int k = 0; k < gm::NB_PIECES; ++k) d.pieces[k] = {true, true, 50, "77 %"};
		for (bool fr : {true, false}) { d.fr = fr; for (const std::string& x : gm::lignes(d)) VERIF(x.find('%') == std::string::npos); }
	}
	if (g_echecs) { printf("%d echec(s)\n", g_echecs); return 1; }
	printf("MXB Garage Info : tous les tests passent\n");
	return 0;
}
