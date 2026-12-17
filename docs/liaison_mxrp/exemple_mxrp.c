/* Exemple pour MXRP Ragdoll : écrire son bloc et lire celui de MXB Engine & Tyre Damage.
 * Example for MXRP Ragdoll: write its block and read the MXB Engine & Tyre Damage one.
 * cross6200 - libre d'utilisation (MIT, comme mxrp_etd_link.h). Les noms de fonctions
 * "ragdoll_..." sont des exemples : branche-les où ça va dans ton code. */
#include <windows.h>
#include "mxrp_etd_link.h"

static HANDLE            s_monFichier = NULL;
static MXRP_RagdollLink* s_moi = NULL;        /* mon bloc (j'écris) */
static HANDLE            s_etdFichier = NULL;
static const MXED_RiderLink* s_etd = NULL;    /* bloc de E&TD (je lis) */
static DWORD             s_etdEssai = 0;

/* --- Au démarrage du plugin (Startup) --------------------------------------- */
void liaison_ouvrir(void)
{
	s_monFichier = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(MXRP_RagdollLink), MXRP_LINK_NAME);
	if (!s_monFichier) return;
	s_moi = (MXRP_RagdollLink*)MapViewOfFile(s_monFichier, FILE_MAP_WRITE, 0, 0, sizeof(MXRP_RagdollLink));
	if (!s_moi) { CloseHandle(s_monFichier); s_monFichier = NULL; return; }
	memset(s_moi, 0, sizeof(*s_moi));
	s_moi->magic = MXRP_LINK_MAGIC; s_moi->version = MXRP_LINK_VERSION; s_moi->size = sizeof(*s_moi);
}

/* --- Chaque image (Draw ou télémétrie) --------------------------------------- */
void liaison_image(int pluginActif, int enRagdoll, int aPied, int court, float metresMarchesCetteImage, float metresCourusCetteImage)
{
	if (!s_moi) return;
	mxrp_link_begin(&s_moi->sequence);
	s_moi->flags = (pluginActif ? MXRP_FLAG_ACTIVE : 0u) | (enRagdoll ? MXRP_FLAG_RAGDOLL : 0u)
	             | (aPied ? MXRP_FLAG_ON_FOOT : 0u) | (court ? MXRP_FLAG_RUNNING : 0u);
	s_moi->heartbeat++;
	if (court) s_moi->runDistance += metresCourusCetteImage;
	else       s_moi->walkDistance += metresMarchesCetteImage;
	mxrp_link_end(&s_moi->sequence);
}

/* --- Pendant la chute : garder le plus fort choc de chaque partie du corps --- */
static float s_impact = 0.0f, s_moto = 0.0f, s_zones[MXRP_NB_PARTS], s_debut = 0.0f;
void liaison_debut_chute(float temps) { int i; s_impact = s_moto = 0.0f; for (i = 0; i < MXRP_NB_PARTS; ++i) s_zones[i] = 0.0f; s_debut = temps; }
/* vitesse = vitesse de ce morceau du corps contre le sol au contact (m/s) */
void liaison_contact(int partie, float vitesse)
{
	const float choc = vitesse / 12.0f;   /* 12 m/s (43 km/h) contre le sol = choc maximal : à ajuster */
	if (partie < 0 || partie >= MXRP_NB_PARTS) return;
	if (vitesse > s_impact) s_impact = vitesse;
	if (choc > s_zones[partie]) s_zones[partie] = choc > 1.0f ? 1.0f : choc;
}
void liaison_contact_moto(float vitesse) { if (vitesse > s_moto) s_moto = vitesse; }

/* --- Quand le corps s'est arrêté (le pilote peut se relever) ----------------- */
void liaison_fin_chute(float temps)
{
	int i;
	if (!s_moi) return;
	mxrp_link_begin(&s_moi->sequence);
	s_moi->impactSpeed = s_impact;
	for (i = 0; i < MXRP_NB_PARTS; ++i) s_moi->bodyHit[i] = s_zones[i];
	s_moi->bikeImpactSpeed = s_moto;
	s_moi->fallDuration = temps - s_debut;
	s_moi->crashCount++;          /* EN DERNIER : E&TD lit la chute quand ce compteur change */
	mxrp_link_end(&s_moi->sequence);
}

/* --- Lire l'état du pilote donné par E&TD ------------------------------------ */
/* Retourne 1 si E&TD est là : vitesse, course et relevage sont alors remplis. */
int liaison_pilote(float* vitesseMarche, int* courseAutorisee, float* tempsRelevage)
{
	MXED_RiderLink c;
	if (!s_etd && GetTickCount() - s_etdEssai > 5000) {   /* E&TD peut démarrer après nous */
		s_etdEssai = GetTickCount();
		s_etdFichier = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_RIDER_NAME);
		if (s_etdFichier) {
			s_etd = (const MXED_RiderLink*)MapViewOfFile(s_etdFichier, FILE_MAP_READ, 0, 0, sizeof(MXED_RiderLink));
			if (!s_etd) { CloseHandle(s_etdFichier); s_etdFichier = NULL; }
		}
	}
	if (!s_etd || !mxed_rider_read(s_etd, &c) || !(c.flags & MXED_RIDER_ACTIVE)) return 0;
	*vitesseMarche = c.walkSpeedFactor;    /* 0,5..1 : multiplier la vitesse de marche/course */
	*courseAutorisee = c.runAllowed;       /* 0 : jambe gravement blessée ou épuisé */
	*tempsRelevage = c.getUpTimeFactor;    /* 1..2 : multiplier le temps pour se relever */
	return 1;
}

/* --- À l'arrêt du plugin (Shutdown) ------------------------------------------ */
void liaison_fermer(void)
{
	if (s_moi) { mxrp_link_begin(&s_moi->sequence); s_moi->flags = 0; s_moi->magic = 0; mxrp_link_end(&s_moi->sequence); UnmapViewOfFile(s_moi); s_moi = NULL; }
	if (s_monFichier) { CloseHandle(s_monFichier); s_monFichier = NULL; }
	if (s_etd) { UnmapViewOfFile((void*)s_etd); s_etd = NULL; }
	if (s_etdFichier) { CloseHandle(s_etdFichier); s_etdFichier = NULL; }
}
