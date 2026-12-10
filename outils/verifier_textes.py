# Bêta 3.3 : vérifie les textes du plugin (6 langues).
#   python3 outils/verifier_textes.py src/casse.cpp
# 1. chaque L("français", "anglais") a les mêmes %d / %s / %.1f dans les deux langues ;
# 2. chaque texte (6 langues) s'écrit en CP1252 (la police du jeu) ;
# 3. pas d'espace en double ni d'espace en fin de texte traduit.
import importlib.util, re, sys, os

FMT = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?[hlL]*[diouxXeEfgGcsp%]')
def formats(s): return [f for f in FMT.findall(s) if f != '%%']

src = open(sys.argv[1], encoding='utf-8').read()
CH = r'"((?:[^"\\]|\\.)*)"'
paires = re.findall(r'\bL\(\s*' + CH + r'\s*,\s*' + CH + r'\s*\)', src)
erreurs = []
for fr, en in paires:
    if formats(fr) != formats(en): erreurs.append(f'FORMAT FR/EN : "{fr}" / "{en}"')
    for t in (fr, en):
        try: t.encode('cp1252')
        except UnicodeEncodeError: erreurs.append(f'HORS CP1252 : "{t}"')

spec = importlib.util.spec_from_file_location('trad', os.path.join(os.path.dirname(__file__), 'traductions.py'))
mod = importlib.util.module_from_spec(spec)
sys.argv_sauve = sys.argv; sys.argv = ['x']
try: spec.loader.exec_module(mod)
except SystemExit: pass
sys.argv = sys.argv_sauve
for fr, autres in mod.T.items():
    for t in autres:
        if formats(t) != formats(fr): erreurs.append(f'FORMAT traduction : "{fr}" -> "{t}"')
        try: t.encode('cp1252')
        except UnicodeEncodeError: erreurs.append(f'HORS CP1252 : "{t}"')
        if '  ' in t and '  ' not in fr: erreurs.append(f'ESPACE DOUBLE : "{t}"')
        if t != t.rstrip() and fr == fr.rstrip(): erreurs.append(f'ESPACE FINAL : "{t}"')
print(f'{len(paires)} paires FR/EN, {len(mod.T)} textes traduits')
for e in erreurs: print(e)
print('TEXTES OK' if not erreurs else f'{len(erreurs)} problème(s)')
sys.exit(1 if erreurs else 0)
