#!/usr/bin/env python3
"""Zip du mod de test MXB Visual Damage (dates fixes, ordre fixe).
Usage : python3 scripts/paquet_visual.py <dossier_build> <version> <dossier_sortie>"""
import hashlib, os, shutil, sys, time, zipfile
RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(RACINE, "mods", "visual_damage")
def copier(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copyfile(src, dst)
def main():
    build, version, sortie = sys.argv[1:4]
    nom = "MXB_Visual_Damage_" + version.replace(" ", "_")
    tmp = os.path.join(sortie, nom); shutil.rmtree(tmp, ignore_errors=True); os.makedirs(tmp)
    copier(os.path.join(build, "mxb_visual_damage.dlo"), os.path.join(tmp, "plugins", "mxb_visual_damage.dlo"))
    for base, dest in ((os.path.join(MOD, "data"), os.path.join(tmp, "plugins")), (os.path.join(MOD, "paquet"), tmp)):
        for d, _, fs in os.walk(base):
            for f in fs:
                s = os.path.join(d, f); copier(s, os.path.join(dest, os.path.relpath(s, base)))
    lic = open(os.path.join(RACINE, "LICENSE"), "rb").read().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    open(os.path.join(tmp, "LICENCE.txt"), "wb").write(b"MXB Visual Damage - Copyright (C) 2026 cross6200 - GPL-3.0-only\r\n"
        b"RobotoMono fonts: SIL OFL 1.1 (plugins\\mxb_visual_damage_data\\fonts\\OFL_RobotoMono.txt)\r\n\r\n" + lic)
    liste = sorted(os.path.relpath(os.path.join(d, f), tmp).replace(os.sep, "/") for d, _, fs in os.walk(tmp) for f in fs)
    lignes = ["%s  %s" % (hashlib.sha256(open(os.path.join(tmp, r), "rb").read()).hexdigest(), r.replace("/", "\\")) for r in liste]
    open(os.path.join(tmp, "SHA256SUMS.txt"), "wb").write(("\r\n".join(lignes) + "\r\n").encode("ascii"))
    liste = sorted(liste + ["SHA256SUMS.txt"])
    date = time.gmtime(int(os.environ.get("SOURCE_DATE_EPOCH", "1767225600")))[:6]
    zpath = os.path.join(sortie, nom + ".zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for r in liste:
            i = zipfile.ZipInfo(nom + "/" + r, date_time=date); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16; i.create_system = 0
            z.writestr(i, open(os.path.join(tmp, r), "rb").read(), compresslevel=9)
    print(zpath); print(hashlib.sha256(open(zpath, "rb").read()).hexdigest())
if __name__ == "__main__":
    main()
