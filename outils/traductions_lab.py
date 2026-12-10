# -*- coding: utf-8 -*-
"""Bêta 3.7 : génère src/setuppilot/traductions_lab.h (textes SetupPilot MX en ES/IT/DE/PT).

Usage : python3 outils/traductions_lab.py src/setuppilot src/setuppilot/traductions_lab.h

- Vérifie que chaque TR("fr", "en") de lab.c / analysis.c a sa traduction.
- Vérifie que les %d / %s / %.1f sont identiques au français.
- Un texte français sans accent est affiché tel quel par SetupPilot : sa traduction
  est alors aussi écrite sans accent (sinon les lettres seraient cassées à l'écran).
- Table triée pour une recherche binaire (sl_tr dans analysis.c).
"""
import os, re, sys, unicodedata
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from traductions_lab_textes import T

LANGUES = ("es", "it", "de", "pt")
RE_TR = re.compile(r'TR\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\)')
RE_FMT = re.compile(r'%[-+ #0]*[0-9]*(?:\.[0-9]+)?[a-zA-Z%]')


def c_vers_texte(s):
    return s.replace('\\\\', '\x00').replace('\\n', '\n').replace('\\"', '"').replace("\\'", "'").replace('\x00', '\\')


def texte_vers_c(s):
    out = []
    for ch in s:
        if ch == '\\': out.append('\\\\')
        elif ch == '"': out.append('\\"')
        elif ch == '\n': out.append('\\n')
        elif ord(ch) < 128: out.append(ch)
        else:
            for b in ch.encode('utf-8'): out.append('\\x%02X' % b)
            out.append('""')   # coupe la séquence \x pour la lettre suivante
    return ''.join(out)


def sans_accent(s):
    # majuscule suivie d'une majuscule : NÄCHSTER -> NAECHSTER
    s = re.sub(r'([ÄÖÜ])(?=[A-ZÄÖÜ])', lambda m: {'Ä': 'AE', 'Ö': 'OE', 'Ü': 'UE'}[m.group(1)], s)
    s = s.replace('ä', 'ae').replace('ö', 'oe').replace('ü', 'ue').replace('Ä', 'Ae').replace('Ö', 'Oe').replace('Ü', 'Ue').replace('ß', 'ss')
    s = s.replace('«', '"').replace('»', '"').replace('¿', '').replace('¡', '').replace('º', 'o').replace('±', '+/-')
    s = unicodedata.normalize('NFKD', s)
    return ''.join(c for c in s if not unicodedata.combining(c) and ord(c) < 128)


def main():
    dossier, sortie = sys.argv[1], sys.argv[2]
    cles = {}
    for nom in ("lab.c", "analysis.c"):
        with open(os.path.join(dossier, nom), encoding="utf-8") as f:
            for fr, en in RE_TR.findall(f.read()):
                cles[fr] = en
    erreurs = []
    for fr in cles:
        if fr not in T:
            erreurs.append("manque : " + fr)
    lignes = {}
    for fr, trad in T.items():
        if len(trad) != 4:
            erreurs.append("4 langues attendues : " + fr); continue
        texte_fr = c_vers_texte(fr)
        ascii_fr = all(ord(c) < 128 for c in texte_fr)
        fmt_fr = RE_FMT.findall(texte_fr)
        vals = []
        for lg, t in zip(LANGUES, trad):
            tt = c_vers_texte(t)
            if RE_FMT.findall(tt) != fmt_fr:
                erreurs.append("format %s : %s -> %s" % (lg, fr, t))
            if ascii_fr:
                tt = sans_accent(tt)
            vals.append(tt)
        lignes[texte_fr] = vals
    if erreurs:
        print("\n".join(erreurs)); sys.exit(1)
    ordre = sorted(lignes, key=lambda k: k.encode("utf-8"))
    with open(sortie, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Fichier généré par outils/traductions_lab.py - ne pas modifier à la main. */\n")
        f.write("/* SetupPilot MX : textes es / it / de / pt, clé = texte français (UTF-8). */\n")
        f.write("#ifndef SL_TRADUCTIONS_LAB_H\n#define SL_TRADUCTIONS_LAB_H\n")
        f.write("typedef struct { const char *fr; const char *t[4]; } SLTrad;\n")
        f.write("static const SLTrad SL_TRAD[] = {\n")
        for k in ordre:
            f.write('    {"%s", {%s}},\n' % (texte_vers_c(k), ", ".join('"%s"' % texte_vers_c(v) for v in lignes[k])))
        f.write("};\n#define SL_NB_TRAD ((int)(sizeof SL_TRAD / sizeof SL_TRAD[0]))\n#endif\n")
    print("OK : %d textes, %d TR du code couverts -> %s" % (len(ordre), len(cles), sortie))


if __name__ == "__main__":
    main()
