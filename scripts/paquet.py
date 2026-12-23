#!/usr/bin/env python3
"""Fabrique le zip public du mod, toujours identique pour les mêmes fichiers.

Usage : python3 scripts/paquet.py <dossier_build> <version> <dossier_sortie>
Exemple : python3 scripts/paquet.py build-win "3.0 RC5" dist

- Dates fixes dans le zip (SOURCE_DATE_EPOCH, sinon 1er janvier 2026),
  fichiers rangés par ordre alphabétique : le zip ne dépend pas du PC.
- SHA256SUMS.txt (fins de ligne Windows, chemins avec des \\) liste
  chaque fichier du paquet.
"""
import hashlib, os, shutil, sys, time, zipfile

RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def copier(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(src, dst)


def main():
    build, version, sortie = sys.argv[1], sys.argv[2], sys.argv[3]
    nom = "MXB_Race_Team_" + version.replace(" ", "_")   # 3.1 : nouveau nom (ex MXB Engine & Tyre Damage)
    tmp = os.path.join(sortie, nom)
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)

    # Plugins compilés + données
    for f in ("mxb_engine_damage.dlo", "mxb_engine_damage.dli", "mxb_race_team_menu.dlo"):   # 3.1 beta 2 : Garage Info retiré ; + panneau SINGLEPLAYER (optionnel)
        copier(os.path.join(build, f), os.path.join(tmp, "plugins", f))
    donnees = os.path.join(RACINE, "data", "mxb_engine_damage_data")
    for d, _, fichiers in os.walk(donnees):
        for f in fichiers:
            src = os.path.join(d, f)
            copier(src, os.path.join(tmp, "plugins", "mxb_engine_damage_data", os.path.relpath(src, donnees)))

    # Installateurs, notices, licence
    paquet = os.path.join(RACINE, "paquet")
    for d, _, fichiers in os.walk(paquet):
        for f in fichiers:
            src = os.path.join(d, f)
            copier(src, os.path.join(tmp, os.path.relpath(src, paquet)))
    entete = open(os.path.join(RACINE, "NOTICE.txt"), "rb").read()
    with open(os.path.join(tmp, "LICENCE.txt"), "wb") as fo:
        fo.write(entete + b"\r\n" + open(os.path.join(RACINE, "LICENSE"), "rb").read().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n"))
    copier(os.path.join(RACINE, "SetupPilot MX - Analyseur.html"), os.path.join(tmp, "SetupPilot MX - Analyseur.html"))
    for f in os.listdir(os.path.join(RACINE, "pont_bridge")):
        copier(os.path.join(RACINE, "pont_bridge", f), os.path.join(tmp, "pont_bridge", f))

    # Liste des fichiers, rangée
    liste = []
    for d, _, fichiers in os.walk(tmp):
        for f in fichiers:
            liste.append(os.path.relpath(os.path.join(d, f), tmp).replace(os.sep, "/"))
    liste.sort()

    lignes = []
    for rel in liste:
        h = hashlib.sha256(open(os.path.join(tmp, rel), "rb").read()).hexdigest()
        lignes.append("%s  %s" % (h, rel.replace("/", "\\")))
    with open(os.path.join(tmp, "SHA256SUMS.txt"), "wb") as fo:
        fo.write(("\r\n".join(lignes) + "\r\n").encode("ascii"))
    liste.append("SHA256SUMS.txt")
    liste.sort()

    epoch = int(os.environ.get("SOURCE_DATE_EPOCH", "1767225600"))
    date = time.gmtime(max(epoch, 315532800))[:6]
    zpath = os.path.join(sortie, nom + ".zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for rel in liste:
            info = zipfile.ZipInfo(nom + "/" + rel, date_time=date)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            info.create_system = 0
            z.writestr(info, open(os.path.join(tmp, rel), "rb").read(), compresslevel=9)
    print(zpath)
    print(hashlib.sha256(open(zpath, "rb").read()).hexdigest())


if __name__ == "__main__":
    main()
