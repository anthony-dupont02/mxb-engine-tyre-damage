# MXB Virtual Riders — shared memory (version 1)

MX Bikes has no AI riders offline. **MXB Race Team** runs a *virtual race*: computed riders race
against the player's real lap times (offline testing, or a game the player hosts alone, starting
from the game's own gate). This folder describes how another plugin can **read** that live race
to show it, for example in a standings or timing HUD.

- Layout: [`mxb_virtual_riders.h`](mxb_virtual_riders.h) (MIT License, so any plugin can include it).
- Name: `Local\MXBRaceTeam_VirtualRiders_v1` (created by MXB Race Team, read-only for others).
- Updated about 10 times per second. `count == 0` = no virtual race right now.
- Entries are sorted by position; the player is one of them (`MXBVR_PLAYER`).
- `gap_ms` = gap to the player (negative = ahead of the player).

## Reading it

```c
#include <windows.h>
#include <string.h>
#include "mxb_virtual_riders.h"

/* Returns 1 and fills *out when a consistent copy was read. */
int lireRivaux(MxbVirtualRiders* out)
{
    static HANDLE h = NULL; static const MxbVirtualRiders* v = NULL;
    if (!v) {
        h = OpenFileMappingA(FILE_MAP_READ, FALSE, MXBVR_NAME);
        if (!h) return 0;                       /* MXB Race Team is not running */
        v = (const MxbVirtualRiders*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(*v));
        if (!v) { CloseHandle(h); h = NULL; return 0; }
    }
    for (int essai = 0; essai < 3; ++essai) {
        const unsigned avant = v->seq;
        if (avant & 1u) continue;               /* being written */
        MemoryBarrier();
        memcpy(out, (const void*)v, sizeof(*out));
        MemoryBarrier();
        if (v->seq == avant && out->magic == MXBVR_MAGIC && out->version == MXBVR_VERSION) return 1;
    }
    return 0;
}
```

Virtual riders are not in the game: please mark them as virtual (for example an italic name or a
small "V"). The writer never reads anything from other plugins.
