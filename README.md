# MXB Engine & Tyre Damage (with SetupPilot MX)

A plugin for **MX Bikes**. The engine wears out, tyres wear and go flat, brakes and clutch heat up,
the chain snaps, crashes leave marks, and there is a workshop with credits.
**SetupPilot MX** (a suspension analyzer) is built in. Available in English, French, Spanish,
Italian, German and Portuguese.

- Author: **cross6200**
- Download: [MXB-Mods](https://mxb-mods.com/mxb-engine-tyre-damage-2/) or the [GitHub releases](../../releases)
- Licence: **GNU GPL v3** ([LICENSE](LICENSE)). The bridge header `pont_bridge/mxb_engine_damage_bridge.h` is MIT.

## What it does on your PC

The full statement is in [paquet/SECURITE_SECURITY.txt](paquet/SECURITE_SECURITY.txt). In short:

- **No network, no registry, no service or driver.** The plugins only use PiBoSo's official plugin interface.
- **The controller plugin `mxb_engine_damage.dli` is optional** and off by default. `INSTALL.bat` asks
  (default No). Without it, your inputs are never changed. With it, damage limits throttle, brake and
  steering offline only. Online, damage is only shown unless you turn it on yourself.
- `INSTALL.bat` shows what it will do and waits for Y/N. It deletes nothing: old versions are moved to a
  backup folder, and the game's `xinput64.dli` is renamed (only if you choose the controller plugin).
- `UNINSTALL.bat` removes the mod and offers, one question at a time, to remove everything the mod created.
- The shared-memory bridge for other plugins is off by default. When on, other programs can only read it.

## Build (reproducible)

Releases are built by GitHub Actions from a tag ([.github/workflows/release.yml](.github/workflows/release.yml))
on Ubuntu 24.04 with MinGW-w64 GCC 13, and get a build provenance attestation.
The build has no third-party library: only the compiler, whose exact package versions are pinned in the
workflow (GCC 13.2.0-6ubuntu1+26.1, binutils 2.41.90.20240122-1ubuntu1+11.4, mingw-w64 11.0.1-3build1),
and the GitHub Actions used are pinned by commit.
The same commands give byte-identical plugins on any machine:

```sh
sudo apt install cmake g++ python3 g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix
scripts/compiler.sh "3.0 RC5"
sha256sum build-win/mxb_engine_damage.dlo build-win/mxb_engine_damage.dli
```

The plugins and every file inside the release zip are byte-identical to a local build of the same
commit (`SOURCE_DATE_EPOCH` = commit time). The zip container itself can differ by a few bytes,
because the deflate output depends on the zlib version of the machine.

To check a downloaded file was built here:
`gh attestation verify mxb_engine_damage.dlo --repo anthony-dupont02/mxb-engine-tyre-damage`

## Source layout

| Folder | Content |
|---|---|
| `src/` | Output plugin (`casse.cpp`, damage model) and controller plugin (`manette.cpp`); `src/setuppilot/` = SetupPilot MX |
| `data/` | Fonts, icons and sounds loaded by the game |
| `paquet/` | Installer, uninstaller, readmes (6 languages), security note, changelog |
| `tests/`, `apercu/` | Logic tests and screen preview, run without the game |
| `outils/` | Translation tables and generators, sound generator |
| `pont_bridge/` | Header and example for plugins that read the bridge |
| `docs/` | Code guide (French) and development notes |

Third-party parts: [THIRD_PARTY.md](THIRD_PARTY.md) and `data/mxb_engine_damage_data/THIRD_PARTY_LICENCES.txt`.

---

**FR** : plugin de casse pour MX Bikes, par cross6200, sous licence GNU GPL v3. Le plugin manette
(perte de puissance) est optionnel : INSTALL.bat le propose, Non par défaut. Guide du code :
[docs/CODE_FR.md](docs/CODE_FR.md). Compilation reproductible : `scripts/compiler.sh "3.0 RC5"`.
