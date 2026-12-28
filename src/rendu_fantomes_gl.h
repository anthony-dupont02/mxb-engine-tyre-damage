// MXB Race Team 3.1 (test) : fantômes dessinés DANS la 3D du jeu (cachés par le décor).
// Sort de l'API des plugins PiBoSo (choix du joueur, option « Fantômes en 3D ») : le plugin suit les
// fonctions OpenGL de matrices importées par mxbikes.exe (glMatrixMode, glLoadMatrixf, glFrustum,
// glOrtho, SwapBuffers) pour connaître la vraie caméra, et dessine ses images de pilote juste avant
// que le jeu passe à l'affichage 2D. Il ne modifie ni les fichiers du jeu ni ce que le jeu dessine.
// Uniquement hors ligne. Seulement sous Windows (dans les tests : rien).
#pragma once
#include <cstddef>

namespace rgl {

struct Fantome
{
	float x, y, z;        // pied du pilote (repère de la télémétrie)
	float h;              // hauteur (m)
	float lean;           // inclinaison (radians, + = vers la droite)
	unsigned long couleur; // ABGR (alpha compris)
	float dx = 0.0f, dz = 1.0f; // 3.1 : sens de la piste (pour l'ombre et la terre projetée)
	float vitesse = 0.0f;  // 3.1 : > 0.5 : il roule (terre projetée)
	int graine = 0;
};

constexpr int MAX = 24;

// Pose les crochets (une fois). dossierJeu : dossier des plugins ; journal : écrit une ligne.
bool installer(const char* fichierImage, void (*journal)(const char*));
void retirer();
bool installe();
// 3.2 : modèle 3D des fantômes (moto + pilote). fichier : moto du joueur (format MXBRT-MOTO), facultatif.
// 0 = échec (on garde les images), 1 = modèle du mod, 2 = moto du fichier. Une seule fois.
int chargerModele(const char* fichier);
bool modele3d();
// Compteurs d'appels (pour le journal quand la caméra n'est pas trouvée)
void diagnostic(char* buf, size_t taille);
// Depuis le plugin, à chaque image : la moto du joueur (pour trouver la caméra) et les fantômes à dessiner.
void publier(bool actif, float joueurX, float joueurY, float joueurZ, const Fantome* f, int n);
// Dernière vraie caméra trouvée : vue, projection (colonne par colonne), variante de repère, âge (ms).
bool camera(float* vue16, float* proj16, int& variante, unsigned long long& ageMs);

} // namespace rgl
