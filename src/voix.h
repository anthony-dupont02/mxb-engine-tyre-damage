// MXB Race Team 3.2 : voix du coach (synthèse vocale de Windows, SAPI).
// Parle dans un fil à part : le jeu ne s'arrête jamais pendant qu'elle parle.
// Cherche d'abord une voix dans la langue demandée parmi les voix récentes de Windows (OneCore),
// puis parmi les voix SAPI classiques. Sans voix : rien n'est dit (le texte reste à l'écran).
#pragma once
namespace voix {
// langue : code Windows (0x40C français, 0x409 anglais, 0xC0A espagnol, 0x410 italien, 0x407 allemand, 0x416 portugais du Brésil)
void demarrer(int langue);
bool message(char* buf, int taille);   // message pour le journal (à lire depuis le fil du jeu)
void arreter();
void dire(const char* texteCp1252);   // remplace ce qui est en cours
void taire();
void volume(int pourcent);
bool disponible();                     // une voix a été trouvée
const char* nom();                     // nom de la voix (vide tant qu'elle n'est pas prête)
}
