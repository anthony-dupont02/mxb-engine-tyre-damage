# MXB Engine & Tyre Damage — guide du code (FR)

Code complet du mod, sous licence GNU GPL v3 (voir `LICENSE`). Auteur : cross6200.
Tu peux le lire, le compiler, le modifier et le reprendre dans un autre
projet MX Bikes, à condition que ton projet reste sous GPL v3 et crédite
cross6200. Exception : `pont_bridge/mxb_engine_damage_bridge.h` est sous MIT.

## Ce que contient le dossier

| Fichier | Rôle | Réutilisable pour… |
|---|---|---|
| `src/mxb_api.h` | L'API officielle des plugins de sortie (.dlo) de PiBoSo : télémétrie, événements, dessin | **Tout** plugin MX Bikes |
| `src/casse.cpp` | Le plugin .dlo : réglages (.ini), clavier/souris, widget et menu au style MXBMRP3, fonctions obligatoires du jeu | Base d'un nouveau plugin avec widget + menu |
| `src/degats.h/.cpp` | Le modèle de casse (usure moteur, crevaisons), sans dépendance au jeu | Toute logique « simulation » testable |
| `src/input_api.h` | L'API des plugins d'entrée (.dli), version 4 — retrouvée en analysant le xinput64.dli officiel | Tout plugin qui modifie la manette |
| `src/manette.cpp` | Le plugin .dli : clone exact du xinput64.dli du jeu + effets de la casse | Modifier les entrées de la manette |
| `src/effets_manette.h` | Applique gaz bridé, frein affaibli et direction qui tremble aux axes de la manette | — |
| `src/freins.h` | Freins qui chauffent et s'usent (1.1) | Tout modèle d'usure |
| `src/usure.h` | Usure des pneus (distance, glissement) et de la chaîne (heures) (1.5) | Tout modèle d'usure |
| `src/setuppilot/` | SetupPilot MX (analyse des suspensions), compilé en mode intégré (`LAB_EMBEDDED`) ; ses fonctions `Lab_*` sont appelées par casse.cpp et son ancien menu F2 devient l'onglet SUSPENSIONS | Analyse de suspensions |
| `src/embrayage.h` | Embrayage qui chauffe en patinant et s'use (1.3) | Tout modèle d'usure |
| `src/profil_moteur.h` | Devine 2 temps / 4 temps à partir de la catégorie et du nom de la moto (1.3) | Tout plugin qui doit reconnaître une moto |
| `src/traductions.h` | Textes en espagnol, italien, allemand, portugais (fichier **généré**) | Traduire un plugin |
| `outils/traductions.py` | La table des traductions : vérifie que tout est traduit avec les mêmes %d/%s, puis génère `traductions.h` | Ajouter une langue |
| `outils/fabriquer_sons.py` | Fabrique les sons et la texture de fumée (créations originales) | Générer des sons sans droits |
| `src/etat_partage.h` | Lien entre le .dlo et le .dli (même processus, `GetModuleHandle` + fonction exportée) | Faire parler deux plugins entre eux |
| `tests/tests.cpp` | Tests du modèle de casse (s'exécutent sur PC, sans le jeu) | Modèle de tests |
| `data/` | Polices (.fnt) et icônes (.tga) chargées par le jeu | — |
| `apercu/` | Outil pour voir le widget/menu en image sans lancer le jeu | Mettre au point un affichage |
| `paquet/` : `INSTALL.bat`, `UNINSTALL.bat`, `tools/find_game.ps1`, notices | Installateurs (trouvent MX Bikes dans toutes les bibliothèques Steam) | Tout mod à distribuer |

## Compiler

**La release officielle** est compilée par GitHub Actions (`.github/workflows/release.yml`)
sur Ubuntu 24.04, avec MinGW-w64 GCC 13. Pour obtenir exactement les mêmes fichiers :

```
sudo apt install cmake g++ python3 g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix
scripts/compiler.sh "3.0 RC6"
```

Le script vérifie les traductions, lance les tests, compile les deux plugins
(`cmake/mingw-w64.cmake` : compilation reproductible, sans date ni chemin du PC)
et fabrique `dist/MXB_Engine_Tyre_Damage_3.0_RC6.zip`.

**Sous Windows, avec Visual Studio 2022** (pour développer, pas pour la release) :

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

**Traductions** : après avoir ajouté ou changé un texte `L("français", "anglais")` dans `casse.cpp`,
ajoute sa ligne dans `outils/traductions.py`, puis `python3 outils/traductions.py src/casse.cpp src/traductions.h`
(le script refuse de générer s'il manque une traduction). Pour SetupPilot MX :
`outils/traductions_lab_textes.py` puis `python3 outils/traductions_lab.py src/setuppilot src/setuppilot/traductions_lab.h`.

## Les règles à connaître pour un autre plugin

- **Version de l'API** : `GetModID()` = `"mxbikes"`, `GetModDataVersion()` = 8,
  `GetInterfaceVersion()` = 9. `Startup` renvoie 0 pour recevoir la télémétrie à 100 Hz.
- **Le jeu dessine dans une zone 16:9** de 0 à 1 : un carré fait `h * 9/16` de large.
  Les rectangles se donnent dans l'ordre haut-gauche, bas-gauche, bas-droite, haut-droite.
  Couleurs en **ABGR** (0xAABBGGRR).
- **Le texte est en CP1252**. `casse.cpp` est écrit en UTF-8 et compilé avec
  `-fexec-charset=CP1252` (ou `/execution-charset:windows-1252`) : les accents s'écrivent normalement.
- **Les tableaux passés à `Draw` doivent rester valides** après le retour (variables globales).
- **Chaque fonction appelée par le jeu est protégée par `try/catch`** : une exception ferait planter MX Bikes.
- **Polices et sprites** : chemins relatifs au dossier `plugins`, noms séparés par `\0` (voir `DrawInit`).
- **Plugin d'entrée (.dli)** : il doit se comporter exactement comme le `xinput64.dli`
  du jeu (noms « XInput 1..4 », mêmes axes/boutons), sinon le jeu perd les réglages de la manette.
- **Le clavier ne passe pas par les plugins** : seule une manette peut être modifiée.
- **En ligne** : un plugin ne change que ce qui se passe sur ton PC.

## Prompt pour repartir avec Claude

> Voici le code de mon mod MX Bikes « MXB Engine & Tyre Damage » (plugins .dlo et .dli).
> Je veux faire un nouveau plugin qui [ton idée]. Réutilise `mxb_api.h`, le style du
> widget/menu de `casse.cpp` et l'installateur. Lis d'abord docs/CODE_FR.md.

## Crédits

Style du widget et du menu d'après MXBMRP3 (thomas4f, licence MIT). Polices Roboto Mono
(SIL OFL 1.1) et Enter Sansman (freeware), icônes Font Awesome (CC BY 4.0) :
voir `data/mxb_engine_damage_data/THIRD_PARTY_LICENCES.txt`.
