MXB Race Team 3.1 beta 2 - by cross6200
(formerly MXB Engine & Tyre Damage)
=======================================

A plugin for MX Bikes: the engine wears out, tyres wear and go flat,
brakes and clutch heat up, the chain finally snaps, crashes leave marks,
and the bike really loses power. SetupPilot MX (suspension analyzer) is
included, plus a workshop, a career with sponsors and a championship
against virtual riders. Works offline and online (on YOUR bike only), with or without
MXBMRP3. English, French, Spanish, Italian, German and Portuguese.

RC6 = release candidate: everything is in, last track feedback will be
fixed before the final 3.0.

INSTALL
1. Close MX Bikes and extract the zip.
2. Double-click INSTALL.bat: it finds your MX Bikes folder, shows what it
   will do and waits for your answer (Y/N). It deletes nothing.
   It first asks whether to add the OPTIONAL controller plugin (power
   loss on throttle, brake and steering): No by default.
   Then the OPTIONAL (test) "RACE TEAM - CHAMPIONSHIP" panel in the game's
   SINGLEPLAYER screen (mxb_race_team_menu.dlo): No by default. It goes
   beyond the official plugin interface: read SECURITE_SECURITY.txt.
Updating from 2.x: just run INSTALL.bat, your settings, bike wear and
credits are kept.
By hand: copy mxb_engine_damage.dlo and mxb_engine_damage_data into
"MX Bikes\plugins". Optional controller plugin: also copy
mxb_engine_damage.dli and rename the game's "xinput64.dli" to
"xinput64.dli.off".
Uninstall: UNINSTALL.bat (puts the game's controller plugin back, then
offers to also remove your settings, reports and _auto setups).

GETTING STARTED
- Ctrl+F8 opens the menu: 4 families at the top (BIKE, RACING, CAREER,
  SETTINGS). SETTINGS > FAVOURITES: pick a profile (Casual, Realistic, Pro);
  press F on any setting to pin it there. SETTINGS > DAMAGE: pick a
  preset (Arcade, Simulation
  or Hardcore), then change any setting you like.
- Ctrl+F12 repairs (or in the pits, depending on the "Repair" setting).
- Key 5: SetupPilot setup sheet on track (can be changed).
- Every key can be changed in SETTINGS > CONTROLS.

KEEPING WEAR FROM ONE TRACK TO THE NEXT
Wear is always saved, but the bike can be repaired automatically each
time you leave the pits (so also when you change track):
- "Race mode: Yes" always repairs in the pits;
- "Repair: Key + pits" also repairs in the pits;
- with "Economy: No", that repair is free and complete.
To keep wear, SETTINGS > DAMAGE:
- "Race mode" -> No;
- "Repair" -> "Quick key" (you only repair with your key).
Or "Economy" -> Yes: in the pits only the parts you bought are fitted
and the rest of the wear is kept.

NEW IN 3.0
- All-in-one panel: rev bar, speed, gear, temperatures, career and bike
  condition in one panel (or separate panels if you prefer). Text shadow
  keeps it readable without a background.
- When the throttle is limited, the panel tells you why ("Coolant at 0 %",
  "Front tyre flat", "Air filter clogged 90 %"...) and the SUMMARY tells
  you what to do ("Workshop: top up the coolant").
- New parts and failures:
  . air filter that clogs (sand, mud, wheelspin);
  . fork seals that leak after hard landings;
  . bent rims and damaged spokes (big hits, fast crashes), wheel bearings
    that get play;
  . dented exhaust (less power, backfires);
  . coolant: a holed radiator makes the level drop, the engine heats up,
    wears and can boil over.
- Wear depends on engine size, preventive maintenance (you are warned at
  the start when a part is near its end), reinforced parts in the
  workshop (pricier, tougher).
- Fuel: new FUEL tab. Consumption stays the game's; the mod estimates the
  range, warns you (25 / 10 / 5 %) and charges refuels (workshop stock,
  credits, or on credit). 2-stroke oil (1:40 mix) and 4-stroke oil change.
- SEASON tab: budget, spending, crashes, workshop visits, per-bike
  stats and service book.
- "Per part" repair time: every part has its own time.
- Racing: prize money by finishing position.
- SetupPilot MX in 6 languages. It warns you when the bike's condition
  (leaking fork, bent rim, limited throttle or brake) may have skewed a
  setup comparison ("(!) Unreliable comparison", lap marked *).
- Sounds: damaged exhaust, holed silencer, danger beep.

WHAT THE MOD DOES (REMINDER)
- Engine: wear on the rev limiter, high revs under load, over-revs,
  overheating and crashes; 2- or 4-stroke guessed by itself; progressive
  power loss, misfires, smoke, blow-up; service due.
- Tyres: wear (more when sliding), punctures on big hits and crashes.
- Brakes and clutch: heat up, wear, slip.
- Chain: wears, jumps at 80 %, snaps at 100 %.
- Crashes: holed radiators, bent handlebar, mud on goggles (Ctrl+F5 or a
  controller button = tear-off).
- Rider: fatigue, left and right arm pump, legs and back, hydration (heat;
  you drink in the pits), crash injuries with history; Arcade / Realistic
  / Hardcore healing; fitness that improves with your career rank; key 6
  = quick doctor (treats the worst injury, paid with credits when the
  economy is on).
- Chain (3.1): watch oil and slack; WORKSHOP > Chain care to oil and adjust
  (5 cr with the economy).
- Workshop ("Economy" option): credits earned by riding, paid parts, race
  mode (pit repairs only).
- Ride summary, career, trophies, goals.
- Controller rumble, sounds, smoke.

GOOD TO KNOW
- The power loss is OPTIONAL (asked by INSTALL.bat, No by default) and
  works with Xbox-type controllers (XInput): the optional plugin
  mxb_engine_damage.dli takes the place of the game's xinput64.dli and
  works the same, plus the damage. Without it (or with a keyboard or
  another controller), damage, panel, workshop and summary all work, but
  your inputs are never changed.
- Set "Controller brake" (CONTROLS) to the inputs you brake with.
  Default: LT rear + RB front.
- Another mod that also replaces xinput64.dli cannot run at the same time.
- Online (on a server, even alone, or with other riders): damage is only
  SHOWN; throttle, brake and steering are left alone and the tear-off
  button is not hidden from the game. To make it act online too, on your
  bike only: EFFECTS > "Online: damage on controls" = Yes, if the server
  allows it.
- SetupPilot MX: "_auto" setups are off by default (SUSPENSION tab to
  turn them on).
- Files in Documents\PiBoSo\MX Bikes: mxb_engine_damage.ini (settings),
  mxb_engine_damage_motos.ini (wear, credits, season),
  mxb_engine_damage.log (log, attach it to bug reports), suspension_lab\
  (SetupPilot MX).
- "SetupPilot MX - Analyseur.html" is copied to the Desktop (offline page
  to read your reports).

CREDITS
Panel and menu styled after MXBMRP3 by thomas4f (MIT licence).
Fonts: Roboto Mono (SIL OFL 1.1), Enter Sansman (freeware, Digital
Graphics Labs). Icons: Font Awesome (CC BY 4.0).
Sounds and smoke texture: original creations for this mod.
Built with MinGW-w64 / GCC (runtime libraries libgcc, libstdc++ and
winpthreads, linked into the plugins).
See plugins\mxb_engine_damage_data\THIRD_PARTY_LICENCES.txt

SECURITY: SECURITE_SECURITY.txt states exactly what the mod does on your
PC (no internet, no registry, files written...). SHA256SUMS.txt lists the
hash of every file. History: CHANGELOG.txt.

LICENCE: GNU GPL v3 (LICENCE.txt). Free software: you may use, study,
share and modify it; modified versions must stay under the GPL v3 and keep
the credit to cross6200. Full source code and automatic builds:
https://github.com/anthony-dupont02/mxb-engine-tyre-damage
