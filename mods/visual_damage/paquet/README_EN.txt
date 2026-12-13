MXB Visual Damage 0.5 - TEST VERSION (step 1: part finder) - by cross6200
=========================================================================

Goal: VISIBLE damage on the bike (plastics that crack or fall off, bent bar,
scratches, mud, radiator, exhaust, rims), driven by the damage simulated by
MXB Engine & Tyre Damage.

This step 1 does not break anything yet: it FINDS the parts of each bike so
the next steps know what to bend, hide or dirty. Without Ctrl+F9 it does not
change the picture.

ON TRACK
- Ctrl+F9: part finder (panel at the top). Camera behind the bike, bike
  stopped.
- Page Up / Page Down: choose a piece of the bike. Only that piece stays on
  screen (the rest of the bike and the rider disappear), so you see at once
  which part it is. Ins: the opposite (only that piece hidden).
- Keys 1 to 0 (top row or numpad): direct category (then Page Down for the next piece) (1 front fender,
  2 rear fender, 3 shrouds, 4 number plate, 5 handlebar, 6 levers,
  7 radiator, 8 exhaust, 9 front rim, 0 rear rim). Del: clear.
  Easier while paused (Esc).
- Home / End: change its category (front fender, rear fender, shrouds,
  number plate, handlebar, levers, radiator, exhaust, rims, seat, tank,
  frame, rider, other). Saved at once.
- Ctrl+F10: write the list of pieces to the log.
- Ctrl+F9: leave the part finder.
Profiles: Documents\PiBoSo\MX Bikes\mxb_visual_damage\profils (one file per
bike). Send me that folder and mxb_visual_damage.log after a try.

GOOD TO KNOW
- This plugin goes beyond PiBoSo's plugin API, like MXRP Ragdoll or MXB
  Damage: it follows what the game sends to the graphics card (OpenGL
  functions of mxbikes.exe). No game file is modified. No network.
- MXB Damage (FroxyMXB) also follows the display: INSTALL.bat offers to
  disable it during the tests (renamed, put back by UNINSTALL.bat). Its
  automatic updater may put it back: check plugins before riding.
- A game update can stop it working: the panel then says "No bike piece
  seen". Send me the log.

INSTALL
Close MX Bikes, extract the zip, double-click INSTALL.bat (Y/N).
Uninstall: UNINSTALL.bat.

LICENSE: GPL-3.0 (LICENCE.txt). RobotoMono fonts: SIL OFL 1.1.
