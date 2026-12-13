MXB Garage Info 0.3 - TEST VERSION - by cross6200
=================================================

Separate MX Bikes plugin, to be tested before it joins MXB Engine & Tyre Damage.
It needs MXB Engine & Tyre Damage 3.0 RC7 or newer.

WHAT IT DOES
Game Garage, "Others" tab (workshop):
- "Damage and wear: ON / OFF" box: a click switches damage on or off
  (applied on your next run);
- the bike's 17 parts with their state and price: click a worn or damaged
  part to tick it [X], click again to untick. "-" = part is fine,
  [=] = already ordered;
- the total and your credits. Ticked parts are bought and fitted when you go
  on track (game button), like a pit order: credits with the economy on,
  free otherwise. The bottom line shows the result of the last order.
Game Garage, "Suspensions" tab, under the shock:
- the last SetupPilot test (score, next advised change, automatic setup
  ready);
- rider fatigue and injuries (if MXB Rider Fatigue is installed).
The first time with a bike, ride it once: E&TD then writes its part state
for the Garage.

HOW (GOOD TO KNOW)
This plugin goes beyond PiBoSo's plugin API, like MXRP Ragdoll:
- at start it makes copies of the game menus (garage.mnu, language files,
  ui.pkz) with its lines, in Documents\PiBoSo\MX Bikes\mxb_garage_info_menus;
- when the game opens those files, it gets the copies. The game's ui folder
  and ui.pkz are never modified;
- it finds its lines and boxes in the game memory (off track only), writes
  the values there and sees your clicks.
Purchases are made by MXB Engine & Tyre Damage itself
(mxb_engine_damage_garage.ini), with its prices and your credits.
A game update can stop it working: the lines then stay with dots
(~ETD01~....). Uninstall it and tell me.
No network use, no other plugin touched. SetupPilot automatic setups
(_auto files) are not affected.

IF IT DOES NOT WORK
Send me Documents\PiBoSo\MX Bikes\mxb_garage_info.log and mxb_engine_damage.log.

INSTALL
Close MX Bikes, extract the zip, double-click INSTALL.bat (shows what it will
copy, waits for Y/N, deletes nothing). Uninstall: UNINSTALL.bat.

LICENSE: GPL-3.0 (LICENCE.txt).
