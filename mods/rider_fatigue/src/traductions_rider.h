// ============================================================================
// traductions_rider.h - Fichier généré par mods/rider_fatigue/outils/traductions_rider.py :
// ne pas modifier. Français et anglais dans rider_fatigue.cpp (L("français", "anglais")) ;
// ici, espagnol, italien, allemand et portugais, retrouvés à partir du texte français.
// ============================================================================
#pragma once

#include <cstring>

namespace rider_tr
{
enum { LANGUE_FR = 0, LANGUE_EN, LANGUE_ES, LANGUE_IT, LANGUE_DE, LANGUE_PT, NB_LANGUES };
static const char* const NOMS_LANGUES[NB_LANGUES] = {"Français", "English", "Español", "Italiano", "Deutsch", "Português"};

struct Traduction { const char* fr; const char* autres[4]; };   // es, it, de, pt
static const Traduction TRADUCTIONS[] = {
	{"  déshydraté", {"  deshidratado", "  disidratato", "  dehydriert", "  desidratado"}},
	{"%s  %.0f km/h  aggravée", {"%s  %.0f km/h  agravada", "%s  %.0f km/h  aggravato", "%s  %.0f km/h  verschlimmert", "%s  %.0f km/h  agravada"}},
	{"-", {"-", "-", "-", "-"}},
	{"Afficher", {"Mostrar", "Mostra", "Anzeigen", "Mostrar"}},
	{"Afficher le panneau", {"Mostrar el panel", "Mostra il pannello", "Anzeige zeigen", "Mostrar o painel"}},
	{"Amateur", {"Aficionado", "Amatore", "Amateur", "Amador"}},
	{"Arcade", {"Arcade", "Arcade", "Arcade", "Arcade"}},
	{"Aucune blessure", {"Ninguna lesión", "Nessun infortunio", "Keine Verletzung", "Nenhuma lesão"}},
	{"Auto (Windows)", {"Auto (Windows)", "Auto (Windows)", "Auto (Windows)", "Auto (Windows)"}},
	{"BLESSURE : %s (%s)", {"LESIÓN: %s (%s)", "INFORTUNIO: %s (%s)", "VERLETZUNG: %s (%s)", "LESÃO: %s (%s)"}},
	{"BLESSURE GUÉRIE", {"LESIÓN CURADA", "INFORTUNIO GUARITO", "VERLETZUNG GEHEILT", "LESÃO CURADA"}},
	{"BRAS DROIT TÉTANISÉ", {"BRAZO DERECHO AGARROTADO", "BRACCIO DESTRO INDURITO", "RECHTER ARM VERKRAMPFT", "BRAÇO DIREITO TRAVADO"}},
	{"BRAS GAUCHE TÉTANISÉ", {"BRAZO IZQUIERDO AGARROTADO", "BRACCIO SINISTRO INDURITO", "LINKER ARM VERKRAMPFT", "BRAÇO ESQUERDO TRAVADO"}},
	{"Bras", {"Brazos", "Braccia", "Arme", "Braços"}},
	{"Bras droit tétanisé : ", {"Brazo der. agarrotado: ", "Braccio des. indurito: ", "Rechter Arm verkrampft: ", "Braço dir. travado: "}},
	{"Bras gauche tétanisé : ", {"Brazo izq. agarrotado: ", "Braccio sin. indurito: ", "Linker Arm verkrampft: ", "Braço esq. travado: "}},
	{"Bras tétanisés : ", {"Brazos agarrotados: ", "Braccia indurite: ", "Arme verkrampft: ", "Braços travados: "}},
	{"Cheville", {"Tobillo", "Caviglia", "Knöchel", "Tornozelo"}},
	{"Commotion", {"Conmoción", "Commozione", "Gehirnerschütterung", "Concussão"}},
	{"Condition physique (grade de carrière)", {"Forma física (rango de carrera)", "Forma fisica (grado carriera)", "Fitness (Karriererang)", "Forma física (graduação da carreira)"}},
	{"Confirmé", {"Avanzado", "Esperto", "Fortgeschritten", "Experiente"}},
	{"Côtes", {"Costillas", "Costole", "Rippen", "Costelas"}},
	{"D", {"D", "D", "R", "D"}},
	{"Douce", {"Suave", "Leggera", "Sanft", "Suave"}},
	{"Dure", {"Dura", "Dura", "Hart", "Difícil"}},
	{"DÉSHYDRATÉ : BOIS AU STAND", {"DESHIDRATADO: BEBE EN BOXES", "DISIDRATATO: BEVI AI BOX", "DEHYDRIERT: TRINK IN DER BOX", "DESIDRATADO: BEBA NOS BOXES"}},
	{"Débutant", {"Principiante", "Principiante", "Anfänger", "Iniciante"}},
	{"Eau %.0f %%", {"Agua %.0f %%", "Acqua %.0f %%", "Wasser %.0f %%", "Água %.0f %%"}},
	{"Effacer", {"Borrar", "Cancella", "Löschen", "Apagar"}},
	{"Effet : ", {"Efecto: ", "Effetto: ", "Effekt: ", "Efeito: "}},
	{"Fatigue %.0f %%", {"Fatiga %.0f %%", "Fatica %.0f %%", "Ermüdung %.0f %%", "Fadiga %.0f %%"}},
	{"Fatigue et blessures", {"Fatiga y lesiones", "Fatica e infortuni", "Ermüdung und Verletzungen", "Fadiga e lesões"}},
	{"Frais médicaux : %d cr (simulés)   Chutes : %d   Blessures : %d", {"Gastos médicos: %d cr (simulados)   Caídas: %d   Lesiones: %d", "Spese mediche: %d cr (simulate)   Cadute: %d   Infortuni: %d", "Arztkosten: %d cr (simuliert)   Stürze: %d   Verletzungen: %d", "Custos médicos: %d cr (simulados)   Quedas: %d   Lesões: %d"}},
	{"G", {"I", "S", "L", "E"}},
	{"Genou", {"Rodilla", "Ginocchio", "Knie", "Joelho"}},
	{"Guérison", {"Curación", "Guarigione", "Heilung", "Cura"}},
	{"HISTORIQUE", {"HISTORIAL", "STORICO", "VERLAUF", "HISTÓRICO"}},
	{"Hardcore", {"Hardcore", "Hardcore", "Hardcore", "Hardcore"}},
	{"Haut/Bas : choisir   Gauche/Droite/Entrée : changer   Ctrl+F7 : fermer", {"Arriba/Abajo: elegir   Izq./Der./Intro: cambiar   Ctrl+F7: cerrar", "Su/Giù: scegli   Sin./Des./Invio: cambia   Ctrl+F7: chiudi", "Auf/Ab: wählen   Links/Rechts/Enter: ändern   Strg+F7: schließen", "Cima/Baixo: escolher   Esq./Dir./Enter: mudar   Ctrl+F7: fechar"}},
	{"Historique des blessures", {"Historial de lesiones", "Storico infortuni", "Verletzungsverlauf", "Histórico de lesões"}},
	{"Intensité", {"Intensidad", "Intensità", "Intensität", "Intensidade"}},
	{"Jambes / dos", {"Piernas / espalda", "Gambe / schiena", "Beine / Rücken", "Pernas / costas"}},
	{"Langue", {"Idioma", "Lingua", "Sprache", "Idioma"}},
	{"Légende MX", {"Leyenda MX", "Leggenda MX", "MX-Legende", "Lenda MX"}},
	{"Main gauche", {"Mano izquierda", "Mano sinistra", "Linke Hand", "Mão esquerda"}},
	{"Masquer", {"Ocultar", "Nascondi", "Ausblenden", "Ocultar"}},
	{"Médecin : %s (%s)", {"Médico: %s (%s)", "Medico: %s (%s)", "Arzt: %s (%s)", "Médico: %s (%s)"}},
	{"Non", {"No", "No", "Nein", "Não"}},
	{"Normale", {"Normal", "Normale", "Normal", "Normal"}},
	{"Oui", {"Sí", "Sì", "Ja", "Sim"}},
	{"PILOTE", {"PILOTO", "PILOTA", "FAHRER", "PILOTO"}},
	{"POSITION PAR DÉFAUT", {"POSICIÓN POR DEFECTO", "POSIZIONE PREDEFINITA", "STANDARDPOSITION", "POSIÇÃO PADRÃO"}},
	{"Poignet droit", {"Muñeca derecha", "Polso destro", "Rechtes Handgelenk", "Pulso direito"}},
	{"Position du panneau : gauche / droite", {"Posición del panel: izquierda / derecha", "Posizione del pannello: sinistra / destra", "Position der Anzeige: links / rechts", "Posição do painel: esquerda / direita"}},
	{"Position du panneau : haut / bas", {"Posición del panel: arriba / abajo", "Posizione del pannello: su / giù", "Position der Anzeige: oben / unten", "Posição do painel: cima / baixo"}},
	{"Position par défaut", {"Posición por defecto", "Posizione predefinita", "Standardposition", "Posição padrão"}},
	{"Professionnel", {"Profesional", "Professionista", "Profi", "Profissional"}},
	{"REMIS À ZÉRO", {"REINICIADO", "AZZERATO", "ZURÜCKGESETZT", "ZERADO"}},
	{"Remettre", {"Restablecer", "Ripristina", "Zurücksetzen", "Restaurar"}},
	{"Remettre à zéro (test)", {"Reiniciar (prueba)", "Azzera (prova)", "Zurücksetzen (Test)", "Zerar (teste)"}},
	{"Réaliste", {"Realista", "Realistico", "Realistisch", "Realista"}},
	{"SOIGNÉ PAR LE MÉDECIN", {"CURADO POR EL MÉDICO", "CURATO DAL MEDICO", "VOM ARZT BEHANDELT", "TRATADO PELO MÉDICO"}},
	{"Sans grade", {"Sin rango", "Nessun grado", "Ohne Rang", "Sem graduação"}},
	{"Soigner %d cr", {"Curar %d cr", "Cura %d cr", "Behandeln %d cr", "Tratar %d cr"}},
	{"aucun", {"ninguno", "nessuno", "keiner", "nenhum"}},
	{"droite", {"derecha", "destra", "rechts", "direita"}},
	{"frein -%.0f %%  ", {"freno -%.0f %%  ", "freno -%.0f %%  ", "Bremse -%.0f %%  ", "freio -%.0f %%  "}},
	{"gauche", {"izquierda", "sinistra", "links", "esquerda"}},
	{"gaz -%.0f %%  ", {"gas -%.0f %%  ", "gas -%.0f %%  ", "Gas -%.0f %%  ", "acelerador -%.0f %%  "}},
	{"grave", {"grave", "grave", "schwer", "grave"}},
	{"guidon -%.0f %%  ", {"manillar -%.0f %%  ", "manubrio -%.0f %%  ", "Lenker -%.0f %%  ", "guidão -%.0f %%  "}},
	{"légère", {"leve", "lieve", "leicht", "leve"}},
	{"moyenne", {"moderada", "media", "mittel", "moderada"}},
	{"tire à %s", {"tira a la %s", "tira a %s", "zieht nach %s", "puxa para a %s"}},
	{"Épaule", {"Hombro", "Spalla", "Schulter", "Ombro"}},
};

// Langue de Windows (identifiant principal) -> langue du mod ; anglais par défaut
inline int langueDeWindows(unsigned int primaire)
{
	switch (primaire) {
	case 0x0C: return LANGUE_FR;
	case 0x0A: return LANGUE_ES;
	case 0x10: return LANGUE_IT;
	case 0x07: return LANGUE_DE;
	case 0x16: return LANGUE_PT;
	default: return LANGUE_EN;
	}
}

inline const char* traduire(int langue, const char* fr, const char* en)
{
	if (langue == LANGUE_FR) return fr;
	if (langue <= LANGUE_EN || langue >= NB_LANGUES) return en;
	// Recherche par dichotomie : le tableau est trié sur le texte français (octets CP1252)
	int bas = 0, haut = static_cast<int>(sizeof(TRADUCTIONS) / sizeof(TRADUCTIONS[0])) - 1;
	while (bas <= haut) {
		const int milieu = (bas + haut) / 2;
		const int c = std::strcmp(fr, TRADUCTIONS[milieu].fr);
		if (c == 0) return TRADUCTIONS[milieu].autres[langue - LANGUE_ES];
		if (c < 0) haut = milieu - 1; else bas = milieu + 1;
	}
	return en;   // texte non traduit : anglais
}
}   // namespace rider_tr
