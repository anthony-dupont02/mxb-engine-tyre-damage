MXB Rider Fatigue 0.2 - TEST VERSION - by cross6200
====================================================

A separate MX Bikes plugin, to test before it goes into MXB Engine & Tyre
Damage. Works with or without MXB Engine & Tyre Damage.

WHAT IT DOES
- Rider fatigue: builds up while riding (faster at full throttle, braking,
  on big landings and after a crash) and goes down when resting (stopped,
  pits, menus, game closed: about 10 min to recover fully).
- Arm pump above 65 % fatigue.
- Injuries after fast crashes: right wrist, left hand, shoulder, ribs,
  knee, ankle, concussion; minor, moderate or serious. A crash below
  22 km/h does not injure. A new injury at the same place gets worse.
- Healing in real time, even with the game closed: minor 30 min, moderate
  6 h, serious 48 h.
- Doctor (menu): heals a minor or moderate injury now; a serious one
  becomes moderate with a quarter of the time left. Prices (80, 300, 900
  credits) are SIMULATED in this version: counted in "Medical bills" but
  not taken from your MXB Engine & Tyre Damage credits.

WHAT IT DOES NOT DO (TEST VERSION)
It does NOT change your inputs. The panel shows what fatigue and injuries
would do ("throttle -15 %", "pulls left"...). The effects will be applied
when the module joins MXB Engine & Tyre Damage (with its optional
controller plugin, offline only).

IN GAME
- RIDER panel, bottom left by default, while riding.
- Ctrl+F7: menu. Up / Down to choose, Left / Right or Enter to change,
  Ctrl+F7 or Esc to close.
- Moving the panel: in the menu, go to "Panel position" and press
  Left / Right (hold for speed). The panel stays visible with an orange
  frame while you adjust it. On the "up / down" line, Left moves it up and
  Right moves it down. "Default position" puts it back bottom left. The
  position is kept for your next sessions.

INSTALL
Close MX Bikes, extract the zip, double-click INSTALL.bat (it shows what it
will copy and waits for Y/N; it deletes nothing). Uninstall: UNINSTALL.bat.

ON YOUR PC
No internet, no registry. Files: mxb_rider_fatigue.dlo and
mxb_rider_fatigue_data in MX Bikes\plugins; mxb_rider_fatigue.ini and
mxb_rider_fatigue.log in Documents\PiBoSo\MX Bikes.

Licence: GNU GPL v3 (LICENCE.txt). Code:
https://github.com/anthony-dupont02/mxb-engine-tyre-damage (folder mods/rider_fatigue)
