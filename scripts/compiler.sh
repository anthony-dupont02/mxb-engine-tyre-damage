#!/usr/bin/env bash
# Compile les deux plugins, lance les tests et fabrique le zip public.
# Usage : scripts/compiler.sh "3.0 RC5"
# Prérequis (Ubuntu 24.04) : cmake g++ python3 g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix
set -euo pipefail
VERSION="${1:?version, par exemple \"3.0 RC5\"}"
RACINE="$(cd "$(dirname "$0")/.." && pwd)"
cd "$RACINE"
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct 2>/dev/null || echo 1767225600)}"

# 1. Traductions à jour (échoue s'il manque une traduction)
python3 outils/traductions.py src/casse.cpp /tmp/traductions_verif.h >/dev/null
cmp -s /tmp/traductions_verif.h src/traductions.h || { echo "src/traductions.h n'est pas à jour : python3 outils/traductions.py src/casse.cpp src/traductions.h"; exit 1; }
python3 outils/traductions_lab.py src/setuppilot /tmp/traductions_lab_verif.h >/dev/null
cmp -s /tmp/traductions_lab_verif.h src/setuppilot/traductions_lab.h || { echo "src/setuppilot/traductions_lab.h n'est pas à jour"; exit 1; }
python3 mods/rider_fatigue/outils/traductions_rider.py mods/rider_fatigue/src/rider_fatigue.cpp /tmp/traductions_rider_verif.h >/dev/null
cmp -s /tmp/traductions_rider_verif.h mods/rider_fatigue/src/traductions_rider.h || { echo "mods/rider_fatigue/src/traductions_rider.h n'est pas à jour"; exit 1; }

# 2. Tests de la logique (Linux, sans le jeu)
cmake -S . -B build-tests -DMXB_TESTS=ON -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-tests -j"$(nproc)" --target tests test_rtm test_stp test_alpha2 test_alpha3 test_equilibre test_pilote test_secours test_garage test_reperage test_traductions_rider test_coach >/dev/null
for t in tests test_rtm test_stp test_alpha2 test_alpha3 test_equilibre test_pilote test_secours test_garage test_reperage test_traductions_rider test_coach; do
  d="$(mktemp -d)"; (cd "$d" && "$RACINE/build-tests/$t" >"$d/sortie.txt" 2>&1) || { cat "$d/sortie.txt"; echo "ÉCHEC : $t"; exit 1; }
  echo "OK  $t"; rm -rf "$d"
done

if command -v node >/dev/null; then node apercu/test_analyseur.cjs >/dev/null && echo "OK  analyseur SetupPilot (HTML)"; fi

# 3. Plugins Windows (compilation reproductible)
rm -rf build-win
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake >/dev/null
cmake --build build-win -j"$(nproc)" --target mxb_casse mxb_casse_manette mxb_rider_fatigue mxb_garage_info mxb_visual_damage mxb_race_team_menu >/dev/null
x86_64-w64-mingw32-objdump -p build-win/mxb_engine_damage.dlo | grep -qi "DLL Name: ws2_32\|DLL Name: wininet\|DLL Name: winhttp\|DLL Name: urlmon" && { echo "fonction réseau importée : refusé"; exit 1; }

# 4. Zip public
python3 scripts/paquet.py build-win "$VERSION" dist
# Mod de test séparé : MXB Rider Fatigue (sa propre version)
python3 scripts/paquet_rider.py build-win "0.3 test" dist
python3 scripts/paquet_garage.py build-win "0.3 test" dist
python3 scripts/paquet_visual.py build-win "0.7 test" dist
( cd build-win && sha256sum mxb_engine_damage.dlo mxb_engine_damage.dli )
