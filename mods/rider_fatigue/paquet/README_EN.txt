MXB Rider Fatigue 0.3 - TEST VERSION - by cross6200
===================================================

Separate MX Bikes plugin, to test before it joins MXB Engine & Tyre
Damage. It works with or without MXB Engine & Tyre Damage and does not
touch any other plugin.

WHAT IT DOES
- Body fatigue: it builds up while riding (faster at full throttle, when
  braking, on big landings and after a crash) and goes down when resting
  (stopped, pits, menus, game closed: about 10 min to recover fully).
- NEW: left and right arms are separate, each pumps up above 65 %. The
  right one holds the throttle and front brake, the left one the clutch;
  both hold the bars. A tired rider pumps up faster. Arms recover in 6 min.
- NEW: legs and back. They tire mostly on landings. Tired legs absorb
  less, so the arms and back take more. Tired back: everything tires a
  bit faster.
- NEW: hydration. It drops while riding, faster when you push and when
  it is hot (air temperature from the game). Below 50 % you are
  dehydrated: everything tires faster. You only drink off track (pits,
  menus, between runs): 3 min back to 100 %. Stopped on track you recover
  but do not drink.
- Injuries after fast crashes: right wrist, left hand, shoulder, ribs,
  knee, ankle, concussion; minor, moderate or serious. A crash under
  22 km/h does not injure. An injury in the same place gets worse.
  Injured right wrist or left hand: that arm tires faster.
- NEW: 3 healing modes (real time, even with the game closed):
                 minor     moderate  serious
    Arcade       5 min     15 min    30 min
    Realistic    30 min    6 h       48 h    (default, as in 0.2)
    Hardcore     2 h       24 h      72 h
  When you change mode, the remaining injury time follows.
  These are game settings, not medical durations.
- NEW: fitness from the MXB Engine & Tyre Damage career rank. For now
  you pick it in the menu; once merged into the damage mod it will follow
  your career by itself:
                 fatigue   recovery   injury risk
    No rank      x1.00     x1.00      x1.00   (default)
    Beginner     x0.95     x1.05      x0.97
    Amateur      x0.90     x1.10      x0.94
    Experienced  x0.85     x1.15      x0.91
    Professional x0.78     x1.20      x0.88
    MX Legend    x0.70     x1.30      x0.85
- Crashes: 0.5 to 5 % fatigue depending on speed (before: 5 to 16 %).
- NEW: history of the last 10 injuries (date, speed, severity, worsened
  or not), in the menu.
- Doctor (menu): heals a minor or moderate injury at once; a serious one
  becomes moderate with a quarter of the time left. Prices (80, 300, 900
  credits) are SIMULATED in this version.
- NEW: 6 languages: French by default, English, Spanish, Italian, German,
  Portuguese, or Auto (Windows language).

WHAT IT DOES NOT DO (TEST VERSION)
It does NOT change your controls. The panel shows what fatigue and
injuries would do ("throttle -15 %", "bars -10 %"...). These effects will
be applied when the module joins MXB Engine & Tyre Damage (with its
optional controller plugin, offline only).

IN GAME
- RIDER panel bottom left by default, while riding: fatigue, arms L / R,
  legs / back, water, injuries, effects.
- Ctrl+F7: menu. Up / Down to choose, Left / Right or Enter to change,
  Ctrl+F7 or Esc to close.
- Settings: on/off, intensity (mild, normal, hard), healing, fitness,
  language,
  panel, panel position, history, doctor, reset.

INSTALL
Close MX Bikes, extract the zip, double-click INSTALL.bat (it shows what
it will copy and waits for Y/N; it deletes nothing). Your 0.2 settings,
fatigue and injuries are kept.
Uninstall: UNINSTALL.bat.

ON YOUR PC
No Internet, no registry. Files: mxb_rider_fatigue.dlo and
mxb_rider_fatigue_data in MX Bikes\plugins; mxb_rider_fatigue.ini
(settings, rider, injuries, history) and mxb_rider_fatigue.log in
Documents\PiBoSo\MX Bikes.

FEEDBACK
What is too strong, too weak, too often: say it before the integration.
Attach mxb_rider_fatigue.log if something is wrong.

Licence: GNU GPL v3 (LICENCE.txt). Code:
https://github.com/anthony-dupont02/mxb-engine-tyre-damage (folder mods/rider_fatigue)
