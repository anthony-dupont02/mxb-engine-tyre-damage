# MXB Engine & Tyre Damage bridge — guide for mod authors

MXB Engine & Tyre Damage can share the live mechanical state of the player's bike with other
plugins and programs: visual damage, ragdoll, stream overlays, dashboards, Discord bots on the
same PC… The header [`pont_bridge/mxb_engine_damage_bridge.h`](../pont_bridge/mxb_engine_damage_bridge.h)
is under the **MIT licence**: copy it into any project, open or closed.

- **Off by default.** The player turns it on: menu (Ctrl+F8) › EFFECTS › *Share with other plugins* = Yes.
  Tell your users to do it in your own readme.
- **Read-only for you.** The block's security descriptor only lets other programs read it.
- **Local only.** It is a named shared memory block of the current Windows session
  (`Local\MXB_Engine_Damage_Bridge_v1`). Nothing goes on the network.
- **Stable.** Version 1 keeps the same size (320 bytes) and field offsets; new fields only take
  space from `reserved`. Check `magic` and `version` (the read helper does it).

## Reading it

```c
#include <windows.h>
#include "mxb_engine_damage_bridge.h"

static HANDLE h; static const MXED_Bridge* b;

int bridge_poll(MXED_Bridge* out)          /* call it once per frame or a few times per second */
{
    if (!b) {                                /* not there yet: the plugin may start after yours */
        h = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_BRIDGE_NAME);
        if (!h) return 0;
        b = (const MXED_Bridge*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(MXED_Bridge));
        if (!b) { CloseHandle(h); h = NULL; return 0; }
    }
    return mxed_bridge_read(b, out);         /* consistent copy, 0 if the block is being written */
}
/* when your plugin stops: UnmapViewOfFile(b); CloseHandle(h); */
```

`mxed_bridge_read` uses the `sequence` counter (odd while the mod writes) so you never get half
an update. A full example that prints the state every second: [`pont_bridge/exemple_lecture.c`](../pont_bridge/exemple_lecture.c).

## Reacting to events

Counters only go up while MX Bikes runs. Keep your previous copy and compare:

```c
static MXED_Bridge prev; MXED_Bridge cur;
if (bridge_poll(&cur)) {
    if (cur.crashCount      != prev.crashCount)      on_crash(cur.lastLandingImpact);
    if (cur.flatCount       != prev.flatCount)       on_flat(cur.flat[0], cur.flat[1]);
    if (cur.engineBlowCount != prev.engineBlowCount) on_engine_blown();
    if (cur.repairCount     != prev.repairCount)     on_repaired();       /* reset your visual damage */
    prev = cur;
}
```

Use `flags & MXED_FLAG_ON_TRACK` to ignore menus and pits, and `MXED_FLAG_RUNNING` to ignore pauses.

## Ideas

| Your mod | Useful fields |
|---|---|
| Visual damage (bent bars, dented exhaust, flat tyre model) | `handlebarBend`, `exhaustDamage`, `rimBend[2]`, `flat[2]`, `radiatorLeak[2]` |
| Ragdoll / crash camera | `crashCount`, `lastLandingImpact`, `engineBlown` |
| Stream overlay / dashboard | `engineWear`, `tyreWear[2]`, `chainWear`, `coolantLevel`, `engineTempEstimated`, `fuelRangeMinutes`, `credits` |
| Smoke / sound effects | `misfiring`, `engineWear`, `exhaustDamage`, `brakeHeat`, `clutchHeat` |
| Goggles / helmet cam | `goggleMud`, `goggleCracks` |
| League or championship tools | `lastRacePlace`, `lastRaceEntrants`, `championshipPoints`, `terrain` |

## Field reference

All wear values are in % (0 = new, 100 = worn out or broken) unless written otherwise.

| Field | Meaning | Since |
|---|---|---|
| `flags` | `ACTIVE` 1, `ON_TRACK` 2, `RUNNING` 4, `ECONOMY` 8 | 2.1 |
| `gameTime` | session time of the last update, s | 2.1 |
| `engineWear`, `tyreWear[2]`, `brakeWear`, `clutchWear`, `chainWear` | wear % (tyres: 0 front, 1 rear) | 2.1 |
| `radiatorLeak[2]` | radiator damage %, 0 left, 1 right | 2.1 |
| `brakeHeat`, `clutchHeat` | 0..1 (hot above 0.5 / 0.6) | 2.1 |
| `handlebarBend` | steering offset −0.08..0.08 (stick fraction, sign = side) | 2.1 |
| `goggleMud`, `goggleCracks` | 0..1 covered, 0..3 cracks | 2.1 |
| `engineBlown`, `misfiring`, `flat[2]`, `chainBroken`, `serviceDue` | 0 / 1 | 2.1 |
| `throttleFactor`, `brakeFactor`, `steerOffset` | what the optional controller plugin applies (1 = nothing) | 2.1 |
| `ridingHours`, `lastLandingImpact` (m/s), `credits` | | 2.1 |
| `crashCount` … `repairCount` | event counters, only go up | 2.1 |
| `bikeName` | bike name, zero-terminated | 2.1 |
| `airFilterClog`, `forkSealWear` | % (seals leak from 60 %) | 3.0 β3.1 |
| `lastRacePlace`, `lastRaceEntrants` | last race result (0 = none yet) | 3.0 β3.1 |
| `rimBend[2]`, `coolantLevel`, `exhaustDamage`, `engineTempEstimated` (°C) | | 3.0 β3.2 |
| `fuelRangeMinutes` (−1 unknown), `fuelPerHour` (L/h), `engineOilLife` (100 fresh) | | 3.0 β3.4 |
| `terrain` | 0 normal, 1 sand, 2 mud, 3 hard pack, 4 supercross | 3.0 RC6 |
| `championshipPoints` | points of the running championship, −1 = none | 3.0 RC6 |
| `usedParts` | bit mask of second-hand parts fitted (0 = none) | 3.0 RC6 |

## Other languages

**C#** (`System.IO.MemoryMappedFiles`): open `MemoryMappedFile.OpenExisting("Local\\MXB_Engine_Damage_Bridge_v1",
MemoryMappedFileRights.Read)`, create a view accessor of 320 bytes, read `sequence` at offset 12,
copy the bytes, read `sequence` again and keep the copy only if both values are equal and even.
Offsets follow the C header (`#pragma pack(4)`, little-endian).

**Python** (`mmap`): `mmap.mmap(-1, 320, tagname="Local\\MXB_Engine_Damage_Bridge_v1", access=mmap.ACCESS_READ)`
then `struct.unpack_from` with the same layout.

Questions or a field you need: open an issue on this repository.
