# Traductions de MXB Rider Fatigue : texte français -> (espagnol, italien, allemand, portugais du Brésil).
# Lancer :  python3 mods/rider_fatigue/outils/traductions_rider.py mods/rider_fatigue/src/rider_fatigue.cpp mods/rider_fatigue/src/traductions_rider.h
# Vérifie que chaque texte du plugin est traduit, avec les mêmes %d / %s / %.1f, puis écrit l'en-tête.
import re, sys
T = {
"BLESSURE GUÉRIE": ("LESIÓN CURADA", "INFORTUNIO GUARITO", "VERLETZUNG GEHEILT", "LESÃO CURADA"),
"gaz -%.0f %%  ": ("gas -%.0f %%  ", "gas -%.0f %%  ", "Gas -%.0f %%  ", "acelerador -%.0f %%  "),
"frein -%.0f %%  ": ("freno -%.0f %%  ", "freno -%.0f %%  ", "Bremse -%.0f %%  ", "freio -%.0f %%  "),
"guidon -%.0f %%  ": ("manillar -%.0f %%  ", "manubrio -%.0f %%  ", "Lenker -%.0f %%  ", "guidão -%.0f %%  "),
"tire à %s": ("tira a la %s", "tira a %s", "zieht nach %s", "puxa para a %s"),
"droite": ("derecha", "destra", "rechts", "direita"),
"gauche": ("izquierda", "sinistra", "links", "esquerda"),
"  déshydraté": ("  deshidratado", "  disidratato", "  dehydriert", "  desidratado"),
"aucun": ("ninguno", "nessuno", "keiner", "nenhum"),
"PILOTE": ("PILOTO", "PILOTA", "FAHRER", "PILOTO"),
"Fatigue %.0f %%": ("Fatiga %.0f %%", "Fatica %.0f %%", "Ermüdung %.0f %%", "Fadiga %.0f %%"),
"Bras": ("Brazos", "Braccia", "Arme", "Braços"),
"G": ("I", "S", "L", "E"),
"D": ("D", "D", "R", "D"),
"Jambes / dos": ("Piernas / espalda", "Gambe / schiena", "Beine / Rücken", "Pernas / costas"),
"Eau %.0f %%": ("Agua %.0f %%", "Acqua %.0f %%", "Wasser %.0f %%", "Água %.0f %%"),
"Bras tétanisés : ": ("Brazos agarrotados: ", "Braccia indurite: ", "Arme verkrampft: ", "Braços travados: "),
"Bras gauche tétanisé : ": ("Brazo izq. agarrotado: ", "Braccio sin. indurito: ", "Linker Arm verkrampft: ", "Braço esq. travado: "),
"Bras droit tétanisé : ": ("Brazo der. agarrotado: ", "Braccio des. indurito: ", "Rechter Arm verkrampft: ", "Braço dir. travado: "),
"Effet : ": ("Efecto: ", "Effetto: ", "Effekt: ", "Efeito: "),
"Oui": ("Sí", "Sì", "Ja", "Sim"),
"Non": ("No", "No", "Nein", "Não"),
"Fatigue et blessures": ("Fatiga y lesiones", "Fatica e infortuni", "Ermüdung und Verletzungen", "Fadiga e lesões"),
"Intensité": ("Intensidad", "Intensità", "Intensität", "Intensidade"),
"Douce": ("Suave", "Leggera", "Sanft", "Suave"),
"Normale": ("Normal", "Normale", "Normal", "Normal"),
"Dure": ("Dura", "Dura", "Hart", "Difícil"),
"Guérison": ("Curación", "Guarigione", "Heilung", "Cura"),
"Langue": ("Idioma", "Lingua", "Sprache", "Idioma"),
"Auto (Windows)": ("Auto (Windows)", "Auto (Windows)", "Auto (Windows)", "Auto (Windows)"),
"Afficher le panneau": ("Mostrar el panel", "Mostra il pannello", "Anzeige zeigen", "Mostrar o painel"),
"Position du panneau : gauche / droite": ("Posición del panel: izquierda / derecha", "Posizione del pannello: sinistra / destra", "Position der Anzeige: links / rechts", "Posição do painel: esquerda / direita"),
"Position du panneau : haut / bas": ("Posición del panel: arriba / abajo", "Posizione del pannello: su / giù", "Position der Anzeige: oben / unten", "Posição do painel: cima / baixo"),
"Position par défaut": ("Posición por defecto", "Posizione predefinita", "Standardposition", "Posição padrão"),
"Remettre": ("Restablecer", "Ripristina", "Zurücksetzen", "Restaurar"),
"Historique des blessures": ("Historial de lesiones", "Storico infortuni", "Verletzungsverlauf", "Histórico de lesões"),
"Masquer": ("Ocultar", "Nascondi", "Ausblenden", "Ocultar"),
"Afficher": ("Mostrar", "Mostra", "Anzeigen", "Mostrar"),
"Médecin : %s (%s)": ("Médico: %s (%s)", "Medico: %s (%s)", "Arzt: %s (%s)", "Médico: %s (%s)"),
"Soigner %d cr": ("Curar %d cr", "Cura %d cr", "Behandeln %d cr", "Tratar %d cr"),
"Remettre à zéro (test)": ("Reiniciar (prueba)", "Azzera (prova)", "Zurücksetzen (Test)", "Zerar (teste)"),
"Effacer": ("Borrar", "Cancella", "Löschen", "Apagar"),
"POSITION PAR DÉFAUT": ("POSICIÓN POR DEFECTO", "POSIZIONE PREDEFINITA", "STANDARDPOSITION", "POSIÇÃO PADRÃO"),
"SOIGNÉ PAR LE MÉDECIN": ("CURADO POR EL MÉDICO", "CURATO DAL MEDICO", "VOM ARZT BEHANDELT", "TRATADO PELO MÉDICO"),
"REMIS À ZÉRO": ("REINICIADO", "AZZERATO", "ZURÜCKGESETZT", "ZERADO"),
"HISTORIQUE": ("HISTORIAL", "STORICO", "VERLAUF", "HISTÓRICO"),
"Aucune blessure": ("Ninguna lesión", "Nessun infortunio", "Keine Verletzung", "Nenhuma lesão"),
"%s  %.0f km/h  aggravée": ("%s  %.0f km/h  agravada", "%s  %.0f km/h  aggravato", "%s  %.0f km/h  verschlimmert", "%s  %.0f km/h  agravada"),
"Frais médicaux : %d cr (simulés)   Chutes : %d   Blessures : %d": ("Gastos médicos: %d cr (simulados)   Caídas: %d   Lesiones: %d", "Spese mediche: %d cr (simulate)   Cadute: %d   Infortuni: %d", "Arztkosten: %d cr (simuliert)   Stürze: %d   Verletzungen: %d", "Custos médicos: %d cr (simulados)   Quedas: %d   Lesões: %d"),
"Haut/Bas : choisir   Gauche/Droite/Entrée : changer   Ctrl+F7 : fermer": ("Arriba/Abajo: elegir   Izq./Der./Intro: cambiar   Ctrl+F7: cerrar", "Su/Giù: scegli   Sin./Des./Invio: cambia   Ctrl+F7: chiudi", "Auf/Ab: wählen   Links/Rechts/Enter: ändern   Strg+F7: schließen", "Cima/Baixo: escolher   Esq./Dir./Enter: mudar   Ctrl+F7: fechar"),
"BLESSURE : %s (%s)": ("LESIÓN: %s (%s)", "INFORTUNIO: %s (%s)", "VERLETZUNG: %s (%s)", "LESÃO: %s (%s)"),
"BRAS GAUCHE TÉTANISÉ": ("BRAZO IZQUIERDO AGARROTADO", "BRACCIO SINISTRO INDURITO", "LINKER ARM VERKRAMPFT", "BRAÇO ESQUERDO TRAVADO"),
"BRAS DROIT TÉTANISÉ": ("BRAZO DERECHO AGARROTADO", "BRACCIO DESTRO INDURITO", "RECHTER ARM VERKRAMPFT", "BRAÇO DIREITO TRAVADO"),
"DÉSHYDRATÉ : BOIS AU STAND": ("DESHIDRATADO: BEBE EN BOXES", "DISIDRATATO: BEVI AI BOX", "DEHYDRIERT: TRINK IN DER BOX", "DESIDRATADO: BEBA NOS BOXES"),
"Poignet droit": ("Muñeca derecha", "Polso destro", "Rechtes Handgelenk", "Pulso direito"),
"Main gauche": ("Mano izquierda", "Mano sinistra", "Linke Hand", "Mão esquerda"),
"Épaule": ("Hombro", "Spalla", "Schulter", "Ombro"),
"Côtes": ("Costillas", "Costole", "Rippen", "Costelas"),
"Genou": ("Rodilla", "Ginocchio", "Knie", "Joelho"),
"Cheville": ("Tobillo", "Caviglia", "Knöchel", "Tornozelo"),
"Commotion": ("Conmoción", "Commozione", "Gehirnerschütterung", "Concussão"),
"-": ("-", "-", "-", "-"),
"légère": ("leve", "lieve", "leicht", "leve"),
"moyenne": ("moderada", "media", "mittel", "moderada"),
"grave": ("grave", "grave", "schwer", "grave"),
"Condition physique (grade de carrière)": ("Forma física (rango de carrera)", "Forma fisica (grado carriera)", "Fitness (Karriererang)", "Forma física (graduação da carreira)"),
"Sans grade": ("Sin rango", "Nessun grado", "Ohne Rang", "Sem graduação"),
"Débutant": ("Principiante", "Principiante", "Anfänger", "Iniciante"),
"Amateur": ("Aficionado", "Amatore", "Amateur", "Amador"),
"Confirmé": ("Avanzado", "Esperto", "Fortgeschritten", "Experiente"),
"Professionnel": ("Profesional", "Professionista", "Profi", "Profissional"),
"Légende MX": ("Leyenda MX", "Leggenda MX", "MX-Legende", "Lenda MX"),
"Arcade": ("Arcade", "Arcade", "Arcade", "Arcade"),
"Réaliste": ("Realista", "Realistico", "Realistisch", "Realista"),
"Hardcore": ("Hardcore", "Hardcore", "Hardcore", "Hardcore"),
}

def textes_du_plugin(chemin):
    c = open(chemin, encoding='utf-8').read()
    J = lambda s: ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', s))
    paires = []
    for m in re.finditer(r'\bL\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+),\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\)', c):
        paires.append((J(m.group(1)), J(m.group(2))))
    for m in re.finditer(r'const char\* const (NOMS_\w+)\[2\]\[[^\]]+\]\s*=\s*\{\s*\{(.*?)\},\s*\{(.*?)\}\s*\};', c, re.S):
        fr = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(2)); en = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(3))
        if len(fr) != len(en): raise SystemExit('tableau %s : %d textes FR, %d EN' % (m.group(1), len(fr), len(en)))
        paires += list(zip(fr, en))
    return paires

FORMAT = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?[dsfgxu%]')
if __name__ == '__main__':
    paires = textes_du_plugin(sys.argv[1])
    erreurs = 0
    for fr, en in paires:
        if FORMAT.findall(en) != FORMAT.findall(fr): print('FORMAT ANGLAIS DIFFÉRENT :', fr, '->', en); erreurs += 1
        if fr not in T: print('NON TRADUIT :', fr); erreurs += 1; continue
        for t in T[fr]:
            if FORMAT.findall(t) != FORMAT.findall(fr): print('FORMAT DIFFÉRENT :', fr, '->', t); erreurs += 1
    for i in sorted(set(T) - {fr for fr, _ in paires}): print('inutilisé :', i); erreurs += 1
    if erreurs: sys.exit(1)
    esc = lambda s: s.replace('\\', '\\\\').replace('"', '\\"')
    with open(sys.argv[2], 'w', encoding='utf-8', newline='\n') as f:
        f.write('// ============================================================================\n'
                '// traductions_rider.h - Fichier généré par mods/rider_fatigue/outils/traductions_rider.py :\n'
                '// ne pas modifier. Français et anglais dans rider_fatigue.cpp (L("français", "anglais")) ;\n'
                '// ici, espagnol, italien, allemand et portugais, retrouvés à partir du texte français.\n'
                '// ============================================================================\n'
                '#pragma once\n\n#include <cstring>\n\nnamespace rider_tr\n{\n'
                'enum { LANGUE_FR = 0, LANGUE_EN, LANGUE_ES, LANGUE_IT, LANGUE_DE, LANGUE_PT, NB_LANGUES };\n'
                'static const char* const NOMS_LANGUES[NB_LANGUES] = {"Français", "English", "Español", "Italiano", "Deutsch", "Português"};\n\n'
                'struct Traduction { const char* fr; const char* autres[4]; };   // es, it, de, pt\n'
                'static const Traduction TRADUCTIONS[] = {\n')
        for fr in sorted(T, key=lambda s: s.encode('cp1252')):
            f.write('\t{"%s", {%s}},\n' % (esc(fr), ', '.join('"%s"' % esc(t) for t in T[fr])))
        f.write('};\n\n'
                '// Langue de Windows (identifiant principal) -> langue du mod ; anglais par défaut\n'
                'inline int langueDeWindows(unsigned int primaire)\n{\n'
                '\tswitch (primaire) {\n'
                '\tcase 0x0C: return LANGUE_FR;\n\tcase 0x0A: return LANGUE_ES;\n\tcase 0x10: return LANGUE_IT;\n'
                '\tcase 0x07: return LANGUE_DE;\n\tcase 0x16: return LANGUE_PT;\n\tdefault: return LANGUE_EN;\n\t}\n}\n\n'
                'inline const char* traduire(int langue, const char* fr, const char* en)\n{\n'
                '\tif (langue == LANGUE_FR) return fr;\n'
                '\tif (langue <= LANGUE_EN || langue >= NB_LANGUES) return en;\n'
                '\t// Recherche par dichotomie : le tableau est trié sur le texte français (octets CP1252)\n'
                '\tint bas = 0, haut = static_cast<int>(sizeof(TRADUCTIONS) / sizeof(TRADUCTIONS[0])) - 1;\n'
                '\twhile (bas <= haut) {\n'
                '\t\tconst int milieu = (bas + haut) / 2;\n'
                '\t\tconst int c = std::strcmp(fr, TRADUCTIONS[milieu].fr);\n'
                '\t\tif (c == 0) return TRADUCTIONS[milieu].autres[langue - LANGUE_ES];\n'
                '\t\tif (c < 0) haut = milieu - 1; else bas = milieu + 1;\n'
                '\t}\n\treturn en;   // texte non traduit : anglais\n}\n}   // namespace rider_tr\n')
    print('traductions_rider.h : %d textes, 6 langues' % len(T))
