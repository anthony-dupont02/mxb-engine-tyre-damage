MXB Garage Info 0.1 - TEST VERSION - by cross6200
=================================================

Separate MX Bikes plugin, to be tested before it joins MXB Engine & Tyre Damage.

WHAT IT DOES
In the game's Garage, "Others" tab, under geometry and engine:
- a "Damage and wear: ON / OFF" box: a click switches MXB Engine & Tyre
  Damage on or off (applied on your next run with E&TD 3.0 RC7, on the next
  game start with older versions);
- the bike's saved wear: engine, clutch, brakes, tyres, chain, filter,
  seals, radiators, handlebar, riding hours;
- the last SetupPilot test: score and next advised change;
- rider fatigue and injuries (if MXB Rider Fatigue is installed).
The lines are filled a few seconds after the game starts, then every
2 seconds while you are not on track.

HOW (GOOD TO KNOW)
This plugin goes beyond PiBoSo's plugin API, like MXRP Ragdoll:
- at start it makes copies of the game menus (garage.mnu, language files,
  ui.pkz) with its lines, in Documents\PiBoSo\MX Bikes\mxb_garage_info_menus;
- when the game opens those files, it gets the copies. The game's ui folder
  and ui.pkz are never modified;
- it finds its lines in the game memory (off track only) and writes the
  values there.
A game update can stop it working: the lines then stay with dots
(~ETD01~....). Uninstall it and tell me.
No network use, no other plugin touched.

IF IT DOES NOT WORK
Send me Documents\PiBoSo\MX Bikes\mxb_garage_info.log.

INSTALL
Close MX Bikes, extract the zip, double-click INSTALL.bat (shows what it will
copy, waits for Y/N, deletes nothing). Uninstall: UNINSTALL.bat.

LICENSE: GPL-3.0 (LICENCE.txt).
