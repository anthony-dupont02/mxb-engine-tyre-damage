// MXB Garage Info (TEST) - cross6200 - GPL-3.0
// Partie sans Windows (testée sous Linux) : copies des menus du jeu avec nos lignes,
// lecture / réécriture de l'archive ui.pkz, rapport SetupPilot, texte des lignes.
// Aucun fichier du jeu n'est modifié : les copies vont dans Documents\PiBoSo\MX Bikes.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace gm
{
	constexpr int NB_LIGNES = 12;          // lignes d'informations (etd_garage_01 .. 12)
	constexpr int LARGEUR_MARQUE = 84;     // place réservée dans le texte de chaque ligne
	constexpr const char* NOM_CASE = "ID_ETD_GARAGE";

	// ---------------------------------------------------------------------------------
	// Marqueur d'une ligne dans le texte du jeu : « ~ETD07F~...... » (F = fichier français,
	// E = autres langues). Le plugin le retrouve en mémoire et écrit le vrai texte à sa place.
	inline std::string marque(int ligne, char langue)
	{
		char b[16];
		snprintf(b, sizeof(b), "~ETD%02d%c~", ligne, langue);
		std::string s = b;
		s.append(static_cast<size_t>(LARGEUR_MARQUE) - s.size(), '.');
		return s;
	}
	// Lit un marqueur au début de p (n octets lisibles) : ligne 0..NB_LIGNES, langue F / E
	inline bool lireMarque(const char* p, size_t n, int& ligne, char& langue)
	{
		if (n < 8 || memcmp(p, "~ETD", 4) != 0 || p[7] != '~') return false;
		if (p[4] < '0' || p[4] > '9' || p[5] < '0' || p[5] > '9') return false;
		ligne = (p[4] - '0') * 10 + (p[5] - '0');
		langue = p[6];
		return ligne <= NB_LIGNES && (langue == 'F' || langue == 'E');
	}

	// ---------------------------------------------------------------------------------
	// garage.mnu : nos lignes dans les onglets « Autres » (idd_garage_others et _others2)
	inline bool boiteDialogue(const std::string& t, const char* nom, size_t& debut, size_t& fin)
	{
		const std::string cle = std::string("name ") + nom;
		size_t d = 0;
		for (;;) {
			d = t.find(cle, d);
			if (d == std::string::npos) return false;
			const char apres = d + cle.size() < t.size() ? t[d + cle.size()] : '\n';
			if (apres == '\r' || apres == '\n' || apres == ' ' || apres == '\t') break;   // nom entier
			d += cle.size();
		}
		const size_t acc = t.rfind('{', d);
		if (acc == std::string::npos) return false;
		int prof = 0;
		for (size_t i = acc; i < t.size(); ++i) {
			if (t[i] == '{') ++prof;
			else if (t[i] == '}' && --prof == 0) { debut = acc; fin = i; return true; }
		}
		return false;
	}
	// Ligne « color ... » / « backcolor ... » d'un élément nommé de la boîte (style du mod de menus)
	inline std::string ligneCouleur(const std::string& t, size_t debut, size_t fin, const char* element, const char* cle, const char* defaut)
	{
		const size_t e = t.find(std::string("name ") + element, debut);
		if (e == std::string::npos || e > fin) return defaut;
		const size_t finElement = t.find('}', t.find("textid", e) == std::string::npos ? e : t.find("textid", e));
		const std::string motif = std::string("\t") + cle + " ";
		const size_t c = t.find(motif, e);
		if (c == std::string::npos || c > finElement || c > fin) return defaut;
		const size_t f = t.find_first_of("\r\n", c + 1);
		return t.substr(c + 1 + strlen(cle) + 1, f - (c + 1 + strlen(cle) + 1));
	}

	inline std::string blocTexte(const char* nl, const char* nom, float y, const char* textid, const std::string& couleur, const std::string& fond)
	{
		char b[1024];
		snprintf(b, sizeof(b),
		         "\titem_text%s\t{%s\t\tname %s%s\t\trect 0.012500 %.6f 0.512500 %.6f%s\t\ttext%s\t\t{%s"
		         "\t\t\tfont main.fnt%s\t\t\tpos 0.006250 0.000000%s\t\t\tfontsize 0.020000%s\t\t\talign left%s\t\t}%s"
		         "\t\ttextid %s%s\t\tcolor %s%s\t\tbackcolor %s%s\t}%s",
		         nl, nl, nom, nl, y, y + 0.022222f, nl, nl, nl, nl, nl, nl, nl, nl, textid, nl, couleur.c_str(), nl, fond.c_str(), nl, nl);
		return b;
	}

	constexpr float Y_TITRE = 0.544444f, Y_CASE = 0.572222f, Y_PREMIERE = 0.600000f, PAS_LIGNE = 0.025000f;

	// Retour : copie modifiée, ou vide si rien à faire (déjà faite ou boîtes introuvables)
	inline std::string patchGarage(const std::string& mnu, int* nbBoites = nullptr)
	{
		if (nbBoites) *nbBoites = 0;
		if (mnu.find(NOM_CASE) != std::string::npos) return {};
		const char* nl = mnu.find("\r\n") != std::string::npos ? "\r\n" : "\n";
		std::string t = mnu;
		int n = 0;
		for (const char* boite : {"idd_garage_others2", "idd_garage_others"}) {
			size_t debut = 0, fin = 0;
			if (!boiteDialogue(t, boite, debut, fin)) continue;
			const std::string titreCouleur = ligneCouleur(t, debut, fin, "ID_GEOMTEXT", "color", "255 37 37 37");
			const std::string titreFond = ligneCouleur(t, debut, fin, "ID_GEOMTEXT", "backcolor", "255 208 208 208");
			const std::string texteCouleur = ligneCouleur(t, debut, fin, "ID_TEXT1", "color", "255 208 208 208");
			std::string bloc = blocTexte(nl, "ID_ETD_HEAD", Y_TITRE, "etd_garage_head", titreCouleur, titreFond);
			char b[1400];
			// Case à cocher sans dessin (le texte dit ACTIF / COUPE) : un clic dessus change l'état
			snprintf(b, sizeof(b),
			         "\titem_checkbox%s\t{%s\t\tname %s%s\t\trect 0.012500 %.6f 0.512500 %.6f%s\t\tspriteposx 0.000000%s"
			         "\t\tspriteposy 0.000000%s\t\tspritesizex 0.000000%s\t\tspritesizey 0.000000%s"
			         "\t\tsprite1 check1.tga%s\t\tsprite2 check2.tga%s\t\tsample2 ui_checkbox.wav%s\t\ttext%s\t\t{%s"
			         "\t\t\tfont main.fnt%s\t\t\tpos 0.006250 0.000000%s\t\t\tfontsize 0.020000%s\t\t\talign left%s\t\t}%s"
			         "\t\ttextid etd_garage_00%s\t\tcolor %s%s\t}%s",
			         nl, nl, NOM_CASE, nl, Y_CASE, Y_CASE + 0.022222f, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl, nl,
			         texteCouleur.c_str(), nl, nl);
			bloc += b;
			for (int i = 1; i <= NB_LIGNES; ++i) {
				char nom[24], id[24];
				snprintf(nom, sizeof(nom), "ID_ETD_L%02d", i);
				snprintf(id, sizeof(id), "etd_garage_%02d", i);
				bloc += blocTexte(nl, nom, Y_PREMIERE + PAS_LIGNE * static_cast<float>(i - 1), id, texteCouleur, "0 0 0 0");
			}
			t.insert(fin, bloc);
			++n;
		}
		if (nbBoites) *nbBoites = n;
		return n ? t : std::string();
	}

	// ---------------------------------------------------------------------------------
	// Fichier de langue .str : lignes « clé » puis « texte ». On ajoute nos clés à la fin.
	inline std::string patchStr(const std::string& str, char langue)
	{
		if (str.find("\netd_garage_head") != std::string::npos) return {};
		const char* nl = str.find("\r\n") != std::string::npos ? "\r\n" : "\n";
		std::string t = str;
		if (!t.empty() && t.back() != '\n') t += nl;
		t += "etd_garage_head"; t += nl;
		t += "MXB Engine & Tyre Damage - Garage (test)"; t += nl;
		for (int i = 0; i <= NB_LIGNES; ++i) {
			char k[24]; snprintf(k, sizeof(k), "etd_garage_%02d", i);
			t += k; t += nl; t += marque(i, langue); t += nl;
		}
		return t;
	}
	inline char langueFichier(const std::string& nom)
	{
		std::string n;
		for (char c : nom) n += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
		return n.rfind("fran", 0) == 0 ? 'F' : 'E';
	}

	// ---------------------------------------------------------------------------------
	// CRC-32 et décompression « deflate » (archive .pkz = zip)
	inline uint32_t crc32(const std::string& d)
	{
		static uint32_t table[256];
		static bool prete = false;
		if (!prete) {
			for (uint32_t i = 0; i < 256; ++i) {
				uint32_t c = i;
				for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
				table[i] = c;
			}
			prete = true;
		}
		uint32_t c = 0xFFFFFFFFu;
		for (unsigned char o : d) c = table[(c ^ o) & 0xFF] ^ (c >> 8);
		return c ^ 0xFFFFFFFFu;
	}

	class Inflate
	{
	public:
		static bool decompresser(const unsigned char* src, size_t n, std::string& out, size_t attendu)
		{
			Inflate z(src, n, out);
			out.clear(); out.reserve(attendu);
			const bool ok = z.tout();
			return ok && out.size() == attendu;
		}
	private:
		struct Huffman { uint16_t compte[16] = {}; uint16_t symbole[320] = {}; };
		const unsigned char* m_src; size_t m_n, m_pos = 0; uint32_t m_bits = 0; int m_nbits = 0; bool m_erreur = false;
		std::string& m_out;
		Inflate(const unsigned char* s, size_t n, std::string& o) : m_src(s), m_n(n), m_out(o) {}

		int bit()
		{
			if (!m_nbits) {
				if (m_pos >= m_n) { m_erreur = true; return 0; }
				m_bits = m_src[m_pos++]; m_nbits = 8;
			}
			const int b = m_bits & 1; m_bits >>= 1; --m_nbits; return b;
		}
		int bits(int n) { int v = 0; for (int i = 0; i < n; ++i) v |= bit() << i; return v; }
		static bool construire(Huffman& h, const uint8_t* longueurs, int n)
		{
			for (int i = 0; i < 16; ++i) h.compte[i] = 0;
			for (int i = 0; i < n; ++i) ++h.compte[longueurs[i]];
			h.compte[0] = 0;
			uint16_t offs[16] = {};
			int reste = 1;
			for (int i = 1; i < 16; ++i) { reste <<= 1; reste -= h.compte[i]; if (reste < 0) return false; }
			for (int i = 1; i < 15; ++i) offs[i + 1] = static_cast<uint16_t>(offs[i] + h.compte[i]);
			for (int i = 0; i < n; ++i) if (longueurs[i]) h.symbole[offs[longueurs[i]]++] = static_cast<uint16_t>(i);
			return true;
		}
		int decoder(const Huffman& h)
		{
			int code = 0, premier = 0, index = 0;
			for (int l = 1; l < 16; ++l) {
				code |= bit();
				const int c = h.compte[l];
				if (code - c < premier) return h.symbole[index + (code - premier)];
				index += c; premier += c; premier <<= 1; code <<= 1;
				if (m_erreur) return -1;
			}
			return -1;
		}
		bool bloc(const Huffman& lit, const Huffman& dist)
		{
			static const uint16_t BASE_L[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
			static const uint8_t  EXTRA_L[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
			static const uint16_t BASE_D[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
			static const uint8_t  EXTRA_D[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
			for (;;) {
				int s = decoder(lit);
				if (s < 0 || m_erreur) return false;
				if (s < 256) { m_out += static_cast<char>(s); continue; }
				if (s == 256) return true;
				s -= 257;
				if (s >= 29) return false;
				const int longueur = BASE_L[s] + bits(EXTRA_L[s]);
				const int ds = decoder(dist);
				if (ds < 0 || ds >= 30) return false;
				const size_t distance = static_cast<size_t>(BASE_D[ds] + bits(EXTRA_D[ds]));
				if (distance > m_out.size() || m_erreur) return false;
				for (int i = 0; i < longueur; ++i) m_out += m_out[m_out.size() - distance];
			}
		}
		bool tout()
		{
			int dernier;
			do {
				dernier = bit();
				const int type = bits(2);
				if (m_erreur) return false;
				if (type == 0) {
					m_nbits = 0;
					if (m_pos + 4 > m_n) return false;
					const unsigned len = m_src[m_pos] | (m_src[m_pos + 1] << 8);
					const unsigned nlen = m_src[m_pos + 2] | (m_src[m_pos + 3] << 8);
					m_pos += 4;
					if ((len ^ 0xFFFFu) != nlen || m_pos + len > m_n) return false;
					m_out.append(reinterpret_cast<const char*>(m_src + m_pos), len);
					m_pos += len;
				} else if (type == 1) {
					static Huffman lit, dist; static bool pret = false;
					if (!pret) {
						uint8_t l[288];
						for (int i = 0; i < 144; ++i) l[i] = 8;
						for (int i = 144; i < 256; ++i) l[i] = 9;
						for (int i = 256; i < 280; ++i) l[i] = 7;
						for (int i = 280; i < 288; ++i) l[i] = 8;
						construire(lit, l, 288);
						uint8_t d[30]; for (int i = 0; i < 30; ++i) d[i] = 5;
						construire(dist, d, 30);
						pret = true;
					}
					if (!bloc(lit, dist)) return false;
				} else if (type == 2) {
					const int nlit = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
					static const uint8_t ORDRE[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
					uint8_t l[320] = {};
					for (int i = 0; i < ncode; ++i) l[ORDRE[i]] = static_cast<uint8_t>(bits(3));
					Huffman codes;
					if (!construire(codes, l, 19) || nlit > 286 || ndist > 30) return false;
					int i = 0;
					uint8_t longueurs[320] = {};
					while (i < nlit + ndist) {
						const int s = decoder(codes);
						if (s < 0 || m_erreur) return false;
						if (s < 16) { longueurs[i++] = static_cast<uint8_t>(s); continue; }
						int rep = 0; uint8_t val = 0;
						if (s == 16) { if (!i) return false; val = longueurs[i - 1]; rep = 3 + bits(2); }
						else if (s == 17) rep = 3 + bits(3);
						else rep = 11 + bits(7);
						if (i + rep > nlit + ndist) return false;
						while (rep--) longueurs[i++] = val;
					}
					Huffman lit, dist;
					if (!construire(lit, longueurs, nlit) || !construire(dist, longueurs + nlit, ndist)) return false;
					if (!bloc(lit, dist)) return false;
				} else return false;
			} while (!dernier);
			return !m_erreur;
		}
	};

	// ---------------------------------------------------------------------------------
	// Archive zip (.pkz)
	struct EntreeZip { std::string nom; uint16_t methode = 0; uint32_t crc = 0, tailleC = 0, tailleU = 0, local = 0; };
	inline uint32_t lire16(const std::string& z, size_t p) { return static_cast<unsigned char>(z[p]) | (static_cast<unsigned char>(z[p + 1]) << 8); }
	inline uint32_t lire32(const std::string& z, size_t p) { return lire16(z, p) | (lire16(z, p + 2) << 16); }
	inline void ecrire16(std::string& o, uint32_t v) { o += static_cast<char>(v & 0xFF); o += static_cast<char>((v >> 8) & 0xFF); }
	inline void ecrire32(std::string& o, uint32_t v) { ecrire16(o, v & 0xFFFF); ecrire16(o, v >> 16); }

	inline bool lireZip(const std::string& z, std::vector<EntreeZip>& entrees, size_t* debutRepertoire = nullptr)
	{
		entrees.clear();
		if (z.size() < 22) return false;
		size_t fin = std::string::npos;
		for (size_t i = z.size() - 22;; --i) {
			if (lire32(z, i) == 0x06054b50u) { fin = i; break; }
			if (i == 0 || z.size() - i > 70000) break;
		}
		if (fin == std::string::npos) return false;
		const uint32_t n = lire16(z, fin + 10);
		size_t cd = lire32(z, fin + 16);
		if (debutRepertoire) *debutRepertoire = cd;
		for (uint32_t k = 0; k < n; ++k) {
			if (cd + 46 > z.size() || lire32(z, cd) != 0x02014b50u) return false;
			EntreeZip e;
			e.methode = static_cast<uint16_t>(lire16(z, cd + 10));
			e.crc = lire32(z, cd + 16); e.tailleC = lire32(z, cd + 20); e.tailleU = lire32(z, cd + 24);
			const uint32_t ln = lire16(z, cd + 28), lx = lire16(z, cd + 30), lc = lire16(z, cd + 32);
			e.local = lire32(z, cd + 42);
			if (cd + 46 + ln > z.size()) return false;
			e.nom = z.substr(cd + 46, ln);
			entrees.push_back(e);
			cd += 46 + ln + lx + lc;
		}
		return true;
	}
	inline bool extraire(const std::string& z, const EntreeZip& e, std::string& out)
	{
		if (static_cast<size_t>(e.local) + 30 > z.size() || lire32(z, e.local) != 0x04034b50u) return false;
		const size_t d = e.local + 30 + lire16(z, e.local + 26) + lire16(z, e.local + 28);
		if (d + e.tailleC > z.size() || e.tailleU > (64u << 20)) return false;
		if (e.methode == 0) { out = z.substr(d, e.tailleU); return e.tailleC == e.tailleU; }
		if (e.methode != 8) return false;
		return Inflate::decompresser(reinterpret_cast<const unsigned char*>(z.data()) + d, e.tailleC, out, e.tailleU) && crc32(out) == e.crc;
	}
	// Copie de l'archive : les entrées d'origine gardées telles quelles, celles de « remplacer »
	// ajoutées à la fin (non compressées) ; nouveau répertoire qui pointe vers elles.
	inline std::string reconstruireZip(const std::string& z, const std::map<std::string, std::string>& remplacer)
	{
		std::vector<EntreeZip> e;
		size_t cd = 0;
		if (!lireZip(z, e, &cd) || cd > z.size()) return {};
		std::string o = z.substr(0, cd);
		struct Ajout { size_t local; uint32_t crc, taille; };
		std::map<std::string, Ajout> ajouts;
		for (const auto& r : remplacer) {
			Ajout a{o.size(), crc32(r.second), static_cast<uint32_t>(r.second.size())};
			ecrire32(o, 0x04034b50u); ecrire16(o, 20); ecrire16(o, 0); ecrire16(o, 0); ecrire16(o, 0); ecrire16(o, 0x21);
			ecrire32(o, a.crc); ecrire32(o, a.taille); ecrire32(o, a.taille);
			ecrire16(o, static_cast<uint32_t>(r.first.size())); ecrire16(o, 0);
			o += r.first; o += r.second;
			ajouts[r.first] = a;
		}
		const size_t debutCd = o.size();
		std::vector<std::string> vus;
		auto entreeCd = [&](const std::string& nom, uint16_t methode, uint32_t crc, uint32_t tc, uint32_t tu, size_t local) {
			ecrire32(o, 0x02014b50u); ecrire16(o, 20); ecrire16(o, 20); ecrire16(o, 0); ecrire16(o, methode);
			ecrire16(o, 0); ecrire16(o, 0x21); ecrire32(o, crc); ecrire32(o, tc); ecrire32(o, tu);
			ecrire16(o, static_cast<uint32_t>(nom.size())); ecrire16(o, 0); ecrire16(o, 0); ecrire16(o, 0); ecrire16(o, 0);
			ecrire32(o, 0); ecrire32(o, static_cast<uint32_t>(local));
			o += nom;
		};
		int n = 0;
		for (const EntreeZip& x : e) {
			const auto a = ajouts.find(x.nom);
			if (a != ajouts.end()) entreeCd(x.nom, 0, a->second.crc, a->second.taille, a->second.taille, a->second.local);
			else entreeCd(x.nom, x.methode, x.crc, x.tailleC, x.tailleU, x.local);
			++n;
		}
		for (const auto& a : ajouts) {
			bool existe = false;
			for (const EntreeZip& x : e) existe |= x.nom == a.first;
			if (!existe) { entreeCd(a.first, 0, a.second.crc, a.second.taille, a.second.taille, a.second.local); ++n; }
		}
		const size_t tailleCd = o.size() - debutCd;
		ecrire32(o, 0x06054b50u); ecrire16(o, 0); ecrire16(o, 0); ecrire16(o, static_cast<uint32_t>(n)); ecrire16(o, static_cast<uint32_t>(n));
		ecrire32(o, static_cast<uint32_t>(tailleCd)); ecrire32(o, static_cast<uint32_t>(debutCd)); ecrire16(o, 0);
		return o;
	}

	// ---------------------------------------------------------------------------------
	// Texte affichable par le jeu : ASCII seulement (les menus du jeu n'ont pas d'accents)
	inline std::string ascii(const std::string& utf8)
	{
		static const char* const TABLE[][2] = {
			{"\xC3\xA0", "a"}, {"\xC3\xA2", "a"}, {"\xC3\xA4", "a"}, {"\xC3\xA7", "c"}, {"\xC3\xA8", "e"}, {"\xC3\xA9", "e"},
			{"\xC3\xAA", "e"}, {"\xC3\xAB", "e"}, {"\xC3\xAE", "i"}, {"\xC3\xAF", "i"}, {"\xC3\xB4", "o"}, {"\xC3\xB6", "o"},
			{"\xC3\xB9", "u"}, {"\xC3\xBB", "u"}, {"\xC3\xBC", "u"}, {"\xC3\x80", "A"}, {"\xC3\x89", "E"}, {"\xC3\x88", "E"},
			{"\xC3\x8A", "E"}, {"\xC3\x87", "C"}, {"\xC3\x94", "O"}, {"\xC2\xB0", " "}, {"\xC2\xA0", " "}, {"\xE2\x80\x99", "'"},
			{"\xC2\xAB", "\""}, {"\xC2\xBB", "\""}, {"\xE2\x80\xA6", "..."}, {"\xE2\x86\x92", "->"}};
		std::string o;
		for (size_t i = 0; i < utf8.size();) {
			const unsigned char c = static_cast<unsigned char>(utf8[i]);
			if (c < 0x80) { if (c >= 32 || c == 10) o += static_cast<char>(c); ++i; continue; }
			bool trouve = false;
			for (const auto& t : TABLE) {
				const size_t l = strlen(t[0]);
				if (utf8.compare(i, l, t[0]) == 0) { o += t[1]; i += l; trouve = true; break; }
			}
			if (trouve) continue;
			// autre caractère : sauté entièrement
			size_t l = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
			i += l;
		}
		return o;
	}
	inline std::string asciiCp1252(const std::string& s)   // textes CP1252 (noms de moto)
	{
		std::string o;
		for (unsigned char c : s) {
			if (c >= 32 && c < 0x80) o += static_cast<char>(c);
			else if (c >= 0xE0 && c <= 0xE5) o += 'a';
			else if (c == 0xE7) o += 'c';
			else if (c >= 0xE8 && c <= 0xEB) o += 'e';
			else if (c >= 0xEC && c <= 0xEF) o += 'i';
			else if (c >= 0xF2 && c <= 0xF6) o += 'o';
			else if (c >= 0xF9 && c <= 0xFC) o += 'u';
			else if (c >= 0xC0 && c <= 0xC5) o += 'A';
			else if (c >= 0xC8 && c <= 0xCB) o += 'E';
			else if (c >= 0x80) o += ' ';
		}
		return o;
	}

	// ---------------------------------------------------------------------------------
	// Dernier rapport SetupPilot (suspension_lab\rapports\*.txt, UTF-8)
	struct RapportSetup { bool lu = false; int numero = 0, score = -1; std::string moto, piste; std::vector<std::string> conseils; };
	inline std::string apresDeuxPoints(const std::string& l)
	{
		const size_t p = l.find(':');
		if (p == std::string::npos) return {};
		size_t d = p + 1;
		while (d < l.size() && l[d] == ' ') ++d;
		size_t f = l.size();
		while (f > d && (l[f - 1] == ' ' || l[f - 1] == '\r')) --f;
		return l.substr(d, f - d);
	}
	inline RapportSetup lireRapport(const std::string& texteUtf8)
	{
		RapportSetup r;
		std::vector<std::string> lignes;
		size_t d = 0;
		const std::string t = ascii(texteUtf8);
		while (d <= t.size()) {
			size_t f = t.find('\n', d);
			if (f == std::string::npos) f = t.size();
			lignes.push_back(t.substr(d, f - d));
			d = f + 1;
		}
		for (size_t i = 0; i < lignes.size(); ++i) {
			const std::string& l = lignes[i];
			int n = 0, s = 0;
			if (sscanf(l.c_str(), "  SETUPPILOT MX - rapport de test n%*[^0-9]%d", &n) == 1 || sscanf(l.c_str(), "  SETUPPILOT MX - test report #%d", &n) == 1) { r.numero = n; r.lu = true; }
			else if (l.rfind("Moto ", 0) == 0 || l.rfind("Bike ", 0) == 0) r.moto = apresDeuxPoints(l);
			else if (l.rfind("Piste ", 0) == 0 || l.rfind("Track ", 0) == 0) r.piste = apresDeuxPoints(l);
			else if (sscanf(l.c_str(), "SCORE SUSPENSION : %d", &s) == 1 || sscanf(l.c_str(), "SUSPENSION SCORE: %d", &s) == 1) r.score = s;
			else if (l.find("PROCHAIN TEST") != std::string::npos || l.find("NEXT TEST") != std::string::npos) {
				size_t k = i + 1;
				if (k < lignes.size() && lignes[k].rfind("====", 0) == 0) ++k;
				for (; k < lignes.size() && r.conseils.size() < 3; ++k) {
					std::string c = lignes[k];
					while (!c.empty() && (c.back() == '\r' || c.back() == ' ')) c.pop_back();
					size_t a = 0;
					while (a < c.size() && (c[a] == ' ' || c[a] == '>')) ++a;
					c = c.substr(a);
					if (c.empty()) { if (!r.conseils.empty()) break; continue; }
					if (c.rfind("---", 0) == 0 || c.rfind("(*", 0) == 0) break;
					r.conseils.push_back(c);
				}
			}
		}
		return r;
	}

	// ---------------------------------------------------------------------------------
	// Lignes affichées dans le Garage
	struct Blessure { int type = 0, gravite = 1; double restant = 0.0; };
	struct Donnees
	{
		bool fr = true;
		bool etdActif = true;
		std::string moto;            // vide : pas encore d'épreuve
		bool usureConnue = false;
		float moteur = 0, embrayage = 0, freins = 0, pneuAv = 0, pneuAr = 0, chaine = 0, filtre = 0, joints = 0;
		float radiateurG = 0, radiateurD = 0, guidon = 0, heures = 0;
		RapportSetup setup;
		bool piloteConnu = false;
		float fatigue = 0;
		std::vector<Blessure> blessures;
	};

	inline void dureeTexte(double s, char* b, size_t n)
	{
		if (s >= 3600.0) snprintf(b, n, "%dh%02d", static_cast<int>(s / 3600.0), static_cast<int>(s / 60.0) % 60);
		else snprintf(b, n, "%d min", s < 60.0 ? 1 : static_cast<int>(s / 60.0 + 0.5));
	}

	// Ligne 0 = texte de la case ; 1..NB_LIGNES = informations. Toujours NB_LIGNES + 1 lignes.
	inline std::vector<std::string> lignes(const Donnees& d)
	{
		const bool fr = d.fr;
		auto L = [fr](const char* f, const char* e) { return fr ? f : e; };
		std::vector<std::string> o;
		char b[160];
		snprintf(b, sizeof(b), "%s %s", d.etdActif ? "[X]" : "[ ]",
		         d.etdActif ? L("Casse et usure : ACTIF (clic pour couper)", "Damage and wear: ON (click to turn off)")
		                    : L("Casse et usure : COUPE (clic pour activer)", "Damage and wear: OFF (click to turn on)"));
		o.push_back(b);
		if (d.moto.empty()) o.push_back(L("Moto : choisis une moto et une piste", "Bike: choose a bike and a track"));
		else {
			snprintf(b, sizeof(b), L("Moto : %s  -  %.1f h de roulage", "Bike: %s  -  %.1f h ridden"), asciiCp1252(d.moto).substr(0, 40).c_str(), d.heures);
			o.push_back(b);
		}
		if (!d.usureConnue) {
			o.push_back(L("Usure : pas encore de donnees pour cette moto", "Wear: no data yet for this bike"));
			o.push_back("");
			o.push_back("");
		} else {
			snprintf(b, sizeof(b), L("Moteur %.0f %%   Embrayage %.0f %%   Freins %.0f %%", "Engine %.0f %%   Clutch %.0f %%   Brakes %.0f %%"), d.moteur, d.embrayage, d.freins);
			o.push_back(b);
			snprintf(b, sizeof(b), L("Pneu AV %.0f %%   Pneu AR %.0f %%   Chaine %.0f %%", "Front tyre %.0f %%   Rear tyre %.0f %%   Chain %.0f %%"), d.pneuAv, d.pneuAr, d.chaine);
			o.push_back(b);
			snprintf(b, sizeof(b), L("Filtre %.0f %%   Joints %.0f %%   Radiateurs %.0f / %.0f %%   Guidon %.0f %%", "Filter %.0f %%   Seals %.0f %%   Radiators %.0f / %.0f %%   Bar %.0f %%"),
			         d.filtre, d.joints, d.radiateurG, d.radiateurD, d.guidon);
			o.push_back(b);
		}
		if (!d.setup.lu) {
			o.push_back(L("SetupPilot : pas encore de test (menu Ctrl+F8 en piste)", "SetupPilot: no test yet (Ctrl+F8 menu on track)"));
			o.push_back(""); o.push_back("");
		} else {
			if (d.setup.score >= 0) snprintf(b, sizeof(b), L("SetupPilot test %d (%s) : score %d / 100", "SetupPilot test %d (%s): score %d / 100"), d.setup.numero, d.setup.piste.substr(0, 28).c_str(), d.setup.score);
			else snprintf(b, sizeof(b), L("SetupPilot test %d (%s)", "SetupPilot test %d (%s)"), d.setup.numero, d.setup.piste.substr(0, 28).c_str());
			o.push_back(b);
			for (size_t i = 0; i < 2; ++i) o.push_back(i < d.setup.conseils.size() ? std::string(L("  Conseil : ", "  Advice: ")) + d.setup.conseils[i] : std::string());
		}
		if (!d.piloteConnu) {
			o.push_back(L("Pilote : MXB Rider Fatigue pas installe", "Rider: MXB Rider Fatigue not installed"));
		} else {
			snprintf(b, sizeof(b), L("Pilote : fatigue %.0f %%  -  %d blessure(s)", "Rider: fatigue %.0f %%  -  %d injur%s"), d.fatigue, static_cast<int>(d.blessures.size()),
			         d.blessures.size() == 1 ? "y" : "ies");
			o.push_back(b);
		}
		static const char* const NOMS[2][7] = {{"Poignet droit", "Main gauche", "Epaule", "Cotes", "Genou", "Cheville", "Commotion"},
		                                       {"Right wrist", "Left hand", "Shoulder", "Ribs", "Knee", "Ankle", "Concussion"}};
		static const char* const GRAV[2][4] = {{"", "legere", "moyenne", "grave"}, {"", "minor", "moderate", "serious"}};
		const int lg = fr ? 0 : 1;
		std::string bl;
		for (size_t i = 0; i < d.blessures.size() && i < 4; ++i) {
			const Blessure& x = d.blessures[i];
			char t[24]; dureeTexte(x.restant, t, sizeof(t));
			snprintf(b, sizeof(b), "%s (%s, %s)", NOMS[lg][x.type < 0 || x.type > 6 ? 0 : x.type], GRAV[lg][x.gravite < 1 || x.gravite > 3 ? 1 : x.gravite], t);
			if (i == 2) { o.push_back("  " + bl); bl.clear(); }
			bl += (bl.empty() ? "" : "   ") + std::string(b);
		}
		if (d.piloteConnu && !d.blessures.empty()) o.push_back("  " + bl);
		if (d.piloteConnu && !d.blessures.empty()) o.push_back(L("  Medecin : Ctrl+F7 en piste", "  Doctor: Ctrl+F7 on track"));
		while (o.size() < static_cast<size_t>(NB_LIGNES) + 1) o.push_back("");
		o.resize(static_cast<size_t>(NB_LIGNES) + 1);
		for (std::string& s : o) if (s.size() > static_cast<size_t>(LARGEUR_MARQUE) - 1) s.resize(static_cast<size_t>(LARGEUR_MARQUE) - 1);
		return o;
	}
}
