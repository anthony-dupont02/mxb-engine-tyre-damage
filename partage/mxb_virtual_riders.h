// mxb_virtual_riders.h  -  shared memory layout for "virtual riders" in MX Bikes plugins
// Version 1. Written by MXB Race Team (cross6200). Read by any plugin that wants to show them
// (for example a standings / timing HUD).
//
// This header is under the MIT License (see the end of this file), unlike the rest of
// MXB Race Team (GPL-3.0), so that any plugin can include it.
//
// Why: MX Bikes has no AI riders offline. MXB Race Team runs a "virtual race": computed riders
// race against the player's real lap times. This block lets another plugin display them.
//
// How to read (Windows):
//   HANDLE h = OpenFileMappingA(FILE_MAP_READ, FALSE, MXBVR_NAME);
//   const MxbVirtualRiders* v = (const MxbVirtualRiders*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(MxbVirtualRiders));
//   Copy the block, and keep the copy only if:
//     magic == MXBVR_MAGIC, version == MXBVR_VERSION, seq is even and unchanged before/after the copy.
//   If OpenFileMappingA fails, MXB Race Team is not running: show nothing.
//
// Rules:
//   - The writer only writes; readers only read. No reader may write to the block.
//   - count == 0 means there is no virtual race right now: show the game's data as usual.
//   - The player is one of the entries (flags & MXBVR_PLAYER). Entries are sorted by position.
//   - gap_ms is the gap to the player in milliseconds (negative = ahead of the player).
//   - Virtual riders do not exist in the game: a reader should mark them as virtual.
//   - Updated about 10 times per second while a virtual race runs.
#pragma once
#include <stdint.h>

#define MXBVR_NAME      "Local\\MXBRaceTeam_VirtualRiders_v1"
#define MXBVR_MAGIC     0x5256584Du   /* 'MXVR' */
#define MXBVR_VERSION   1u
#define MXBVR_MAX       32
#define MXBVR_PLAYER    1u            /* this entry is the player (real rider) */
#define MXBVR_FINISHED  2u            /* finished the race */
#define MXBVR_DNF       4u            /* stopped / did not finish */

#pragma pack(push, 4)
typedef struct MxbVirtualRiderEntry {
	int32_t  position;      /* 1 = leader */
	int32_t  race_num;      /* number on the plate */
	char     name[32];      /* rider name, 0-terminated, CP1252 */
	int32_t  laps;          /* laps completed */
	int32_t  gap_ms;        /* gap to the player, ms (negative = ahead) */
	uint32_t flags;         /* MXBVR_PLAYER, MXBVR_FINISHED, MXBVR_DNF */
} MxbVirtualRiderEntry;

typedef struct MxbVirtualRiders {
	uint32_t magic;         /* MXBVR_MAGIC */
	uint32_t version;       /* MXBVR_VERSION */
	uint32_t seq;           /* odd while the writer is writing; read again if it changed */
	int32_t  count;         /* entries in use (0 = no virtual race) */
	int32_t  total_laps;    /* race length in laps */
	int32_t  race_time_ms;  /* time since the start of the virtual race */
	int32_t  session;       /* game session (6 = race 1, 7 = race 2, 0 = offline testing) */
	int32_t  reserved[5];
	MxbVirtualRiderEntry entries[MXBVR_MAX];
} MxbVirtualRiders;
#pragma pack(pop)

/*
MIT License

Copyright (c) 2026 cross6200

Permission is hereby granted, free of charge, to any person obtaining a copy of this file (the
"Software"), to deal in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software,
and to permit persons to whom the Software is furnished to do so, subject to the following
conditions:

The above copyright notice and this permission notice shall be included in all copies or
substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT
NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES
OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/
