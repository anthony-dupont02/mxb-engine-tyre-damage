// MXB Rider Fatigue (test) - modèle du pilote : fatigue, bras tétanisés, blessures, soins.
// cross6200 - GPL-3.0. Logique pure (sans Windows) : testée sous Linux, réutilisable dans
// MXB Engine & Tyre Damage quand le test sera validé.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pilote
{
enum TypeBlessure { POIGNET_DROIT = 0, MAIN_GAUCHE, EPAULE, COTES, GENOU, CHEVILLE, COMMOTION, NB_TYPES };
enum Gravite { LEGERE = 1, MOYENNE = 2, GRAVE = 3 };
enum ModeGuerison { ARCADE = 0, REALISTE = 1, HARDCORE = 2, NB_MODES };
enum Bras { BRAS_GAUCHE = 0, BRAS_DROIT = 1 };
// Grades de carrière de MXB Engine & Tyre Damage (15 / 50 / 150 / 300 / 600 km) : la condition
// physique du pilote progresse avec la carrière. Sans E&TD (version de test) : choisi dans le menu.
enum Grade { SANS_GRADE = 0, DEBUTANT, AMATEUR, CONFIRME, PROFESSIONNEL, LEGENDE, NB_GRADES };
// Sans grade = réglages de base ; chaque grade fait progresser le pilote (jamais plus dur au départ).
constexpr float CONDITION_FATIGUE[NB_GRADES] = {1.00f, 0.95f, 0.90f, 0.85f, 0.78f, 0.70f};   // la fatigue monte x
constexpr float CONDITION_REPOS[NB_GRADES]   = {1.00f, 1.05f, 1.10f, 1.15f, 1.20f, 1.30f};   // la récupération va x
constexpr float CONDITION_BLESSURE[NB_GRADES] = {1.00f, 0.97f, 0.94f, 0.91f, 0.88f, 0.85f};  // chance de blessure x

struct Blessure
{
	int type = POIGNET_DROIT;
	int gravite = LEGERE;
	double restant = 0.0;   // secondes de temps réel avant guérison
	int cote = 1;           // épaule : +1 / -1 (sens du tirage de la direction)
};

// Historique : une ligne par blessure (nouvelle ou aggravée), la plus récente en premier
struct Evenement
{
	long long date = 0;     // secondes depuis 1970 (heure du PC)
	int type = POIGNET_DROIT;
	int gravite = LEGERE;
	float kmh = 0.0f;       // vitesse de la chute
	bool aggravee = false;  // blessure déjà là, qui s'est aggravée
};

// Ce que la fatigue et les blessures FERAIENT aux commandes (le mod de test ne fait que l'afficher)
struct Effets
{
	float gazMax = 1.0f;       // gaz maximum (1 = plein gaz possible)
	float freinMax = 1.0f;     // frein maximum
	float direction = 0.0f;    // tirage de la direction (fraction du stick, signe = côté)
	float guidonMax = 1.0f;    // force sur le guidon (bras gauche tétanisé)
	float multFatigue = 1.0f;  // la fatigue monte plus vite
	float multBras[2] = {1.0f, 1.0f};   // un bras se fatigue plus vite (main gauche, poignet droit blessés)
	bool  deshydrate = false;           // hydratation sous 50 % : tout se fatigue plus vite
	bool  jambes = false, dos = false;  // jambes ou dos au-delà du seuil
	bool  brasTetanises = false;        // l'un des deux bras
	bool  bras[2] = {false, false};     // gauche, droit
};

// Petit générateur reproductible (tests)
struct Hasard
{
	uint32_t etat;
	explicit Hasard(uint32_t graine = 0x9E3779B9u) : etat(graine ? graine : 1u) {}
	float operator()() { etat ^= etat << 13; etat ^= etat >> 17; etat ^= etat << 5; return (etat >> 8) * (1.0f / 16777216.0f); }
};

// Durées de guérison (temps réel) par mode et par gravité : Arcade, Réaliste (celles de la 0.2), Hardcore.
// Ce sont des réglages de jeu, pas des durées médicales.
constexpr double DUREES_MODE[NB_MODES][4] = {
	{0.0, 5.0 * 60.0, 15.0 * 60.0, 30.0 * 60.0},
	{0.0, 30.0 * 60.0, 6.0 * 3600.0, 48.0 * 3600.0},
	{0.0, 2.0 * 3600.0, 24.0 * 3600.0, 72.0 * 3600.0}};
// Plafond par gravité (le plus long des modes) : sert à vérifier les valeurs relues dans le .ini
constexpr double DUREE_GUERISON[4] = {0.0, 2.0 * 3600.0, 24.0 * 3600.0, 72.0 * 3600.0};
// Prix des soins (crédits simulés), par gravité
constexpr int    PRIX_SOIN[4] = {0, 80, 300, 900};
constexpr int    MAX_BLESSURES = 6;
constexpr float  SEUIL_TETANIE = 65.0f;            // % de fatigue : bras tétanisés au-delà
constexpr float  MINUTES_FATIGUE = 35.0f;          // roulage normal jusqu'à 100 %
constexpr float  MINUTES_REPOS = 10.0f;            // repos complet de 100 % à 0
constexpr float  MINUTES_BRAS = 30.0f;             // un bras, à charge moyenne et pilote reposé, jusqu'à 100 %
constexpr float  MINUTES_REPOS_BRAS = 6.0f;        // les bras récupèrent plus vite que le corps
constexpr int    MAX_HISTORIQUE = 10;
// 0.3 - Hydratation (100 = bien hydraté) : à 20 °C et charge moyenne, de 100 à 0 en ~70 min.
// Elle ne remonte qu'en buvant : hors de la piste (stand, menus, entre deux sorties), 100 % en 3 min.
constexpr float  MINUTES_EAU = 85.0f;
constexpr float  MINUTES_BOIRE = 3.0f;
constexpr float  SEUIL_DESHYDRATE = 50.0f;
// 0.3 - Réceptions : seulement les vraies grosses (vitesse de suspension), et au plus
// MAX_CHOCS_MINUTE % de fatigue du corps par minute de roulage, même sur une piste pleine de bosses.
// Fatigue du corps ajoutée par une chute : lente (< 22 km/h), légère, grosse, très grosse.
// (0.2 : 2 / 5 / 10 / 16 % : huit chutes en 7 min menaient à 80 %.)
constexpr float  FATIGUE_CHUTE[4] = {0.5f, 1.5f, 3.0f, 5.0f};
constexpr float  SEUIL_RECEPTION = 4.5f;           // m/s
constexpr float  MAX_CHOCS_MINUTE = 1.5f;          // % par minute
// 0.3 - Jambes et dos : surtout les chocs (réceptions), un peu en roulant
constexpr float  MINUTES_JAMBES = 45.0f;

class ModelePilote
{
public:
	float intensite = 1.0f;   // 0,5 douce, 1 normale, 1,5 dure
	int   grade = SANS_GRADE; // condition physique (carrière) : SANS_GRADE = réglages de base
	std::vector<Blessure> blessures;
	std::vector<Evenement> historique;   // MAX_HISTORIQUE au plus, le plus récent en premier

	float fatigue() const { return m_fatigue; }
	void  fixerFatigue(float f) { m_fatigue = borne(f); }
	float bras(int cote) const { return m_bras[cote == BRAS_GAUCHE ? 0 : 1]; }
	float eau() const { return m_eau; }
	float jambes() const { return m_jambes; }
	float dos() const { return m_dos; }
	void  fixerEau(float e) { m_eau = std::isfinite(e) ? std::clamp(e, 0.0f, 100.0f) : 100.0f; }
	void  fixerJambesDos(float j, float d) { m_jambes = borne(j); m_dos = borne(d); }
	// Température de l'air de la session (°C, donnée par le jeu) : la chaleur déshydrate plus vite
	float tempAir() const { return m_tempAir; }
	void  fixerTempAir(float t) { m_tempAir = std::isfinite(t) ? std::clamp(t, -10.0f, 50.0f) : 20.0f; }
	void  fixerBras(float gauche, float droit) { m_bras[0] = borne(gauche); m_bras[1] = borne(droit); }

	// Mode de guérison. En changeant de mode, le temps restant des blessures suit (même proportion).
	int  mode() const { return m_mode; }
	double dureeGuerison(int gravite) const { return DUREES_MODE[m_mode][std::clamp(gravite, 1, 3)]; }
	void changerMode(int m)
	{
		m = std::clamp(m, 0, NB_MODES - 1);
		if (m == m_mode) return;
		for (Blessure& b : blessures) {
			const int g = std::clamp(b.gravite, 1, 3);
			b.restant = std::clamp(b.restant * DUREES_MODE[m][g] / DUREES_MODE[m_mode][g], 1.0, DUREES_MODE[m][g]);
		}
		m_mode = m;
	}
	// Au chargement : le mode enregistré, sans toucher aux temps restants enregistrés
	void fixerMode(int m) { m_mode = std::clamp(m, 0, NB_MODES - 1); }

	// En roulant : gaz, frein (0..1), braquage normalisé (0..1, valeur absolue)
	void rouler(float dt, float gaz, float frein, float braquage) { rouler(dt, gaz, frein, frein, braquage, 0.0f); }
	// Version complète : le bras droit tient les gaz et le frein avant, le gauche l'embrayage ;
	// les deux tiennent le guidon. Un pilote déjà fatigué se tétanise plus vite.
	void rouler(float dt, float gaz, float freinAvant, float freinArriere, float braquage, float embrayage)
	{
		if (!(dt > 0.0f) || dt > 1.0f) return;
		gaz = clamp01(gaz); freinAvant = clamp01(freinAvant); freinArriere = clamp01(freinArriere);
		braquage = clamp01(braquage); embrayage = clamp01(embrayage);
		const Effets e = effets();
		const float charge = 0.55f + 0.35f * gaz + 0.25f * std::max(freinAvant, freinArriere) + 0.15f * braquage;
		ajouter(100.0f / (MINUTES_FATIGUE * 60.0f) * charge * intensite * e.multFatigue * dt);
		m_budgetChocs = std::min(2.0f * MAX_CHOCS_MINUTE, m_budgetChocs + MAX_CHOCS_MINUTE / 60.0f * dt);
		const float corps = (0.6f + 0.8f * m_fatigue / 100.0f) * intensite * e.multFatigue * 100.0f / (MINUTES_BRAS * 60.0f) * dt;
		ajouterBras(BRAS_DROIT, (0.45f + 0.45f * gaz + 0.35f * freinAvant + 0.10f * braquage) * corps * e.multBras[1]);
		ajouterBras(BRAS_GAUCHE, (0.45f + 0.35f * embrayage + 0.30f * braquage + 0.10f * gaz) * corps * e.multBras[0]);
		// Jambes et dos : un peu en roulant (debout sur les cale-pieds)
		const float base = 100.0f / (MINUTES_JAMBES * 60.0f) * intensite * e.multFatigue * dt;
		ajouterJambes(0.35f * charge * base); ajouterDos(0.25f * charge * base);
		// Hydratation : la charge et la chaleur font transpirer
		const float chaleur = 1.0f + std::max(0.0f, m_tempAir - 15.0f) / 20.0f;   // 1 à 15 °C, 2 à 35 °C
		m_eau = std::max(0.0f, m_eau - 100.0f / (MINUTES_EAU * 60.0f) * (0.6f + 0.6f * charge) * chaleur * dt);
	}
	// Réception (vitesse de suspension en m/s) : les grosses réceptions fatiguent, les bras aussi
	void reception(float choc)
	{
		if (!std::isfinite(choc) || choc <= SEUIL_RECEPTION) return;
		const Effets e = effets();
		const float voulu = std::min(0.8f, 0.15f * (choc - SEUIL_RECEPTION)) * intensite * e.multFatigue;
		const float f = std::min(voulu, m_budgetChocs);   // plafond par minute de roulage
		if (!(f > 0.0f)) return;
		m_budgetChocs -= f;
		ajouter(f);
		// Jambes fatiguées : elles amortissent moins, les bras et le dos prennent plus
		const float tj = e.jambes ? 1.0f + 0.5f * std::min(1.0f, (m_jambes - SEUIL_TETANIE) / (100.0f - SEUIL_TETANIE)) : 1.0f;
		ajouterBras(BRAS_GAUCHE, f * e.multBras[0] * tj);          // le guidon encaisse
		ajouterBras(BRAS_DROIT, 0.8f * f * e.multBras[1] * tj);
		ajouterJambes(1.5f * f);
		ajouterDos(1.0f * f * tj);
	}
	// À l'arrêt, au stand, dans les menus ou jeu fermé. boire = hors de la piste (on peut boire) ;
	// arrêté sur la piste, on récupère mais on ne boit pas.
	void reposer(double secondes, bool boire = true)
	{
		if (!(secondes > 0.0)) return;
		const double forme = CONDITION_REPOS[std::clamp(grade, 0, NB_GRADES - 1)];
		const double baisse = 100.0 / (MINUTES_REPOS * 60.0) * secondes * forme;
		m_fatigue = static_cast<float>(std::max(0.0, m_fatigue - baisse));
		m_jambes = static_cast<float>(std::max(0.0, m_jambes - baisse));
		m_dos = static_cast<float>(std::max(0.0, m_dos - baisse));
		if (boire) m_eau = static_cast<float>(std::min(100.0, m_eau + 100.0 / (MINUTES_BOIRE * 60.0) * secondes));
		const double baisseBras = 100.0 / (MINUTES_REPOS_BRAS * 60.0) * secondes * forme;
		for (float& b : m_bras) b = static_cast<float>(std::max(0.0, b - baisseBras));
	}
	// Le temps réel passe : les blessures guérissent (même jeu fermé)
	void tempsReel(double secondes)
	{
		if (!(secondes > 0.0)) return;
		for (Blessure& b : blessures) b.restant -= secondes;
		blessures.erase(std::remove_if(blessures.begin(), blessures.end(), [](const Blessure& b) { return b.restant <= 0.0; }), blessures.end());
	}

	// Chute à la vitesse v (m/s). Retourne l'indice de la blessure créée ou aggravée, -1 sinon.
	// derniereAggravee() dit ensuite si c'était une blessure déjà là.
	int chute(float v, Hasard& h) { return chute(v, nullptr, h); }
	// 3.1 (liaison MXRP Ragdoll) : zones[6] = choc de 0 à 1 sur la tête, le torse, le bras gauche,
	// le bras droit, la jambe gauche, la jambe droite. La blessure suit les parties touchées.
	// Sans zones (nullptr) : tirage selon les statistiques du MX, comme avant.
	int chute(float v, const float* zones, Hasard& h)
	{
		m_aggravee = false;
		float z[6] = {0, 0, 0, 0, 0, 0}, zmax = 0.0f;
		if (zones) for (int i = 0; i < 6; ++i) { z[i] = clamp01(zones[i]); zmax = std::max(zmax, z[i]); }
		if (zmax <= 0.0f) zones = nullptr;   // rien de touché : comme sans le ragdoll
		const int gr = std::clamp(grade, 0, NB_GRADES - 1);
		if (!std::isfinite(v) || v < 6.0f) { ajouter(FATIGUE_CHUTE[0] * intensite * CONDITION_FATIGUE[gr]); return -1; }   // < 22 km/h : on se relève
		const int crash = v < 12.0f ? 1 : v < 20.0f ? 2 : 3;               // légère, grosse, très grosse
		const float choc = FATIGUE_CHUTE[crash] * intensite * CONDITION_FATIGUE[gr];
		ajouter(choc);
		if (zones) {   // la fatigue des membres suit les parties touchées
			ajouterBras(BRAS_GAUCHE, (0.2f + 0.8f * z[2]) * choc); ajouterBras(BRAS_DROIT, (0.2f + 0.8f * z[3]) * choc);
			ajouterJambes((0.2f + 0.6f * std::max(z[4], z[5])) * choc); ajouterDos((0.3f + 0.7f * z[1]) * choc);
		} else {
			ajouterBras(BRAS_GAUCHE, 0.5f * choc); ajouterBras(BRAS_DROIT, 0.5f * choc);
			ajouterJambes(0.5f * choc); ajouterDos(0.7f * choc);
		}
		// Avec le ragdoll : un choc franc blesse plus souvent, une chute qui ne touche presque rien moins souvent
		const float facteurZones = zones ? 0.6f + 0.8f * zmax : 1.0f;
		const float chance = std::min(0.95f, (crash == 1 ? 0.15f : crash == 2 ? 0.45f : 0.80f) * intensite * CONDITION_BLESSURE[gr] * facteurZones);
		if (h() >= chance) return -1;
		// Gravité selon la chute
		const float r = h();
		int g = crash == 1 ? (r < 0.85f ? LEGERE : MOYENNE) : crash == 2 ? (r < 0.4f ? LEGERE : r < 0.9f ? MOYENNE : GRAVE)
		                                                  : (r < 0.6f ? MOYENNE : GRAVE);
		// Type : poignet et épaule les plus fréquents en MX
		static const float POIDS[NB_TYPES] = {0.22f, 0.12f, 0.20f, 0.12f, 0.12f, 0.12f, 0.10f};
		float poids[NB_TYPES];
		for (int i = 0; i < NB_TYPES; ++i) poids[i] = POIDS[i];
		if (zones) {   // poignet <- bras droit, main <- bras gauche, épaule <- bras, côtes <- torse, genou/cheville <- jambes, commotion <- tête
			const float jambe = std::max(z[4], z[5]);
			poids[POIGNET_DROIT] = 0.6f * z[3]; poids[MAIN_GAUCHE] = 0.6f * z[2];
			poids[EPAULE] = 0.4f * std::max(z[2], z[3]) + 0.2f * z[1];
			poids[COTES] = z[1]; poids[GENOU] = 0.5f * jambe; poids[CHEVILLE] = 0.5f * jambe; poids[COMMOTION] = z[0];
		}
		float somme = 0.0f;
		for (float p : poids) somme += p;
		float t = h() * somme, cumul = 0.0f; int type = NB_TYPES - 1;
		for (int i = 0; i < NB_TYPES; ++i) { cumul += poids[i]; if (t < cumul) { type = i; break; } }
		for (size_t i = 0; i < blessures.size(); ++i)
			if (blessures[i].type == type) {   // déjà blessé au même endroit : ça s'aggrave
				Blessure& b = blessures[i];
				b.gravite = std::min<int>(GRAVE, std::max(b.gravite, g) + 1);
				b.restant = dureeGuerison(b.gravite);
				m_aggravee = true;
				return static_cast<int>(i);
			}
		if (static_cast<int>(blessures.size()) >= MAX_BLESSURES) return -1;
		Blessure b; b.type = type; b.gravite = g; b.restant = dureeGuerison(g); b.cote = h() < 0.5f ? -1 : 1;
		if (zones && type == EPAULE && z[2] != z[3]) b.cote = z[2] > z[3] ? -1 : 1;   // l'épaule du côté le plus touché
		blessures.push_back(b);
		return static_cast<int>(blessures.size()) - 1;
	}

	Effets effets() const
	{
		Effets e;
		e.multFatigue = CONDITION_FATIGUE[std::clamp(grade, 0, NB_GRADES - 1)];   // condition physique (carrière)
		for (const Blessure& b : blessures) {
			const int g = std::clamp(b.gravite, 1, 3);
			switch (b.type) {
			case POIGNET_DROIT: e.gazMax *= g == 1 ? 0.92f : g == 2 ? 0.80f : 0.65f; e.freinMax *= g == 1 ? 0.97f : g == 2 ? 0.90f : 0.80f;
			                    e.multBras[1] *= 1.0f + 0.10f * g; break;
			case MAIN_GAUCHE:   e.multFatigue *= 1.0f + 0.05f * g; e.multBras[0] *= 1.0f + 0.15f * g; break;   // embrayage : bras gauche
			case EPAULE:        e.direction += b.cote * (g == 1 ? 0.02f : g == 2 ? 0.04f : 0.07f); e.multFatigue *= 1.0f + 0.05f * g; break;
			case COTES:         e.multFatigue *= g == 1 ? 1.3f : g == 2 ? 1.6f : 2.0f; break;
			case GENOU:         e.multFatigue *= 1.0f + 0.1f * g; e.freinMax *= g == 3 ? 0.92f : 1.0f; break;
			case CHEVILLE:      e.freinMax *= g == 1 ? 0.95f : g == 2 ? 0.88f : 0.80f; break;
			case COMMOTION:     e.multFatigue *= g == 1 ? 1.5f : g == 2 ? 2.0f : 2.5f; break;
			default: break;
			}
		}
		// Bras tétanisés (chacun au-delà du seuil) : on serre moins fort
		if (m_bras[1] > SEUIL_TETANIE) {   // droit : gaz et frein avant
			const float t = std::min(1.0f, (m_bras[1] - SEUIL_TETANIE) / (100.0f - SEUIL_TETANIE));
			e.bras[1] = true;
			e.gazMax *= 1.0f - 0.20f * t;
			e.freinMax *= 1.0f - 0.25f * t;
		}
		if (m_bras[0] > SEUIL_TETANIE) {   // gauche : le guidon
			const float t = std::min(1.0f, (m_bras[0] - SEUIL_TETANIE) / (100.0f - SEUIL_TETANIE));
			e.bras[0] = true;
			e.guidonMax *= 1.0f - 0.15f * t;
		}
		e.brasTetanises = e.bras[0] || e.bras[1];
		// Déshydraté : jusqu'à +60 % de fatigue à 0 % d'eau
		if (m_eau < SEUIL_DESHYDRATE) { e.deshydrate = true; e.multFatigue *= 1.0f + 0.6f * (SEUIL_DESHYDRATE - m_eau) / SEUIL_DESHYDRATE; }
		// Dos fatigué : jusqu'à +20 % de fatigue ; jambes fatiguées : voir reception()
		if (m_dos > SEUIL_TETANIE) { e.dos = true; e.multFatigue *= 1.0f + 0.2f * std::min(1.0f, (m_dos - SEUIL_TETANIE) / (100.0f - SEUIL_TETANIE)); }
		e.jambes = m_jambes > SEUIL_TETANIE;
		e.direction = std::clamp(e.direction, -0.10f, 0.10f);
		return e;
	}

	// 3.1 (liaison MXRP Ragdoll) : à pied, en mètres marchés et courus. Courir fatigue et déshydrate.
	void aPied(float marche, float course)
	{
		const float m = std::isfinite(marche) ? std::clamp(marche, 0.0f, 500.0f) : 0.0f;
		const float c = std::isfinite(course) ? std::clamp(course, 0.0f, 500.0f) : 0.0f;
		if (m + c <= 0.0f) return;
		const float mult = intensite * CONDITION_FATIGUE[std::clamp(grade, 0, NB_GRADES - 1)];
		ajouter((0.002f * m + 0.010f * c) * mult);           // 100 m en courant : +1 %
		ajouterJambes((0.004f * m + 0.020f * c) * mult);
		m_eau = std::max(0.0f, m_eau - 0.002f * c * mult);   // 100 m en courant : -0,2 %
	}
	// Ce que le mod suggère au ragdoll pour la marche (il choisit ce qu'il en fait)
	float vitesseMarche() const
	{
		float v = 1.0f;
		for (const Blessure& b : blessures)
			if (b.type == GENOU || b.type == CHEVILLE) v = std::min(v, 1.0f - 0.15f * std::clamp(b.gravite, 1, 3));
		if (m_jambes > SEUIL_TETANIE) v *= 0.9f;
		if (m_fatigue > 80.0f) v *= 0.9f;
		return std::clamp(v, 0.5f, 1.0f);
	}
	bool courseAutorisee() const
	{
		for (const Blessure& b : blessures) if ((b.type == GENOU || b.type == CHEVILLE) && b.gravite >= GRAVE) return false;
		return m_fatigue < 95.0f;
	}
	float tempsRelevage() const
	{
		int pire = 0; bool commotion = false;
		for (const Blessure& b : blessures) { pire = std::max(pire, b.gravite); commotion = commotion || b.type == COMMOTION; }
		return std::clamp(1.0f + 0.2f * pire + (commotion ? 0.3f : 0.0f), 1.0f, 2.0f);
	}

	int prixSoin(size_t i) const { return i < blessures.size() ? PRIX_SOIN[std::clamp(blessures[i].gravite, 1, 3)] : 0; }
	// Soins : légère et moyenne guéries tout de suite ; grave : redevient moyenne, il reste un quart du temps
	void soigner(size_t i)
	{
		if (i >= blessures.size()) return;
		Blessure& b = blessures[i];
		if (b.gravite < GRAVE) { blessures.erase(blessures.begin() + static_cast<long>(i)); return; }
		b.gravite = MOYENNE;
		b.restant = std::min(b.restant * 0.25, dureeGuerison(MOYENNE));
	}

	bool derniereAggravee() const { return m_aggravee; }
	void noter(const Evenement& e)
	{
		historique.insert(historique.begin(), e);
		if (historique.size() > static_cast<size_t>(MAX_HISTORIQUE)) historique.resize(MAX_HISTORIQUE);
	}

private:
	float m_fatigue = 0.0f;
	float m_bras[2] = {0.0f, 0.0f};
	float m_jambes = 0.0f, m_dos = 0.0f, m_eau = 100.0f, m_tempAir = 20.0f;
	float m_budgetChocs = 0.0f;
	int   m_mode = REALISTE;
	bool  m_aggravee = false;
	void ajouter(float f) { if (std::isfinite(f) && f > 0.0f) m_fatigue = std::min(100.0f, m_fatigue + f); }
	void ajouterBras(int cote, float f) { float& b = m_bras[cote == BRAS_GAUCHE ? 0 : 1]; if (std::isfinite(f) && f > 0.0f) b = std::min(100.0f, b + f); }
	void ajouterJambes(float f) { if (std::isfinite(f) && f > 0.0f) m_jambes = std::min(100.0f, m_jambes + f); }
	void ajouterDos(float f) { if (std::isfinite(f) && f > 0.0f) m_dos = std::min(100.0f, m_dos + f); }
	static float borne(float f) { return std::clamp(std::isfinite(f) ? f : 0.0f, 0.0f, 100.0f); }
	static float clamp01(float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; }
};
}   // namespace pilote
