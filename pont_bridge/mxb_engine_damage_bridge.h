/* ============================================================================
 * mxb_engine_damage_bridge.h - MXB Engine & Tyre Damage bridge (version 1)
 * by cross6200 - this header is free to use (MIT licence, see the end).
 *
 * MXB Engine & Tyre Damage (2.1 and later) publishes the mechanical state of
 * YOUR bike in a small read-only shared memory block, so other plugins
 * (visual damage, ragdoll, stream overlay...) can react to it.
 * Nothing leaves the PC: it is local memory of the current Windows session.
 *
 * How to read it (C or C++, Windows):
 *
 *   HANDLE h = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_BRIDGE_NAME);
 *   const MXED_Bridge* b = h ? (const MXED_Bridge*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(MXED_Bridge)) : NULL;
 *   MXED_Bridge copy;
 *   if (b && mxed_bridge_read(b, &copy)) { ... use copy ... }
 *   // at the end: UnmapViewOfFile(b); CloseHandle(h);
 *
 * The block exists while MX Bikes runs with the plugin. Open it again if it is
 * not there yet (the plugin starts after yours, for example).
 * Event counters only go up: compare them with your previous copy to see that
 * something just happened (a crash, a flat, a repair...).
 * ==========================================================================*/
#ifndef MXB_ENGINE_DAMAGE_BRIDGE_H
#define MXB_ENGINE_DAMAGE_BRIDGE_H

#include <stdint.h>
#include <string.h>

#define MXED_BRIDGE_NAME    "Local\\MXB_Engine_Damage_Bridge_v1"
#define MXED_BRIDGE_MAGIC   0x4445584Du   /* "MXED" */
#define MXED_BRIDGE_VERSION 1u

/* flags */
#define MXED_FLAG_ACTIVE    1u   /* damage is on */
#define MXED_FLAG_ON_TRACK  2u   /* the rider is on track (not in the pits / menus) */
#define MXED_FLAG_RUNNING   4u   /* the simulation runs (not paused) */
#define MXED_FLAG_ECONOMY   8u   /* paid parts (workshop) */

#pragma pack(push, 4)
typedef struct {
	uint32_t magic;            /* MXED_BRIDGE_MAGIC */
	uint32_t version;          /* MXED_BRIDGE_VERSION */
	uint32_t size;             /* sizeof(MXED_Bridge) written by the plugin */
	volatile uint32_t sequence;/* odd while the plugin is writing: use mxed_bridge_read */
	uint32_t flags;            /* MXED_FLAG_* */
	float    gameTime;         /* session time of the last update, s */

	/* Wear in % (0 = new, 100 = worn out / broken) */
	float    engineWear;
	float    tyreWear[2];      /* 0 = front, 1 = rear */
	float    brakeWear;
	float    clutchWear;
	float    chainWear;
	float    radiatorLeak[2];  /* 2.1: radiator damage, 0 = left, 1 = right */
	float    brakeHeat;        /* 0..1 (hot above 0.5) */
	float    clutchHeat;       /* 0..1 (hot above 0.6) */
	float    handlebarBend;    /* 2.1: steering offset, -0.08..0.08 (stick fraction, sign = side) */
	float    goggleMud;        /* 2.1: 0..1, part of the goggles covered */

	int32_t  engineBlown;
	int32_t  misfiring;        /* a misfire (power cut) right now */
	int32_t  flat[2];
	int32_t  chainBroken;
	int32_t  goggleCracks;     /* 0..3 */
	int32_t  serviceDue;

	/* Effect on the controls (what the plugin does to the pad) */
	float    throttleFactor;   /* 0..1 */
	float    brakeFactor;      /* 0..1 */
	float    steerOffset;      /* flat tyre + bent bar */

	float    ridingHours;
	float    lastLandingImpact;/* m/s, suspension speed of the last landing */
	int32_t  credits;          /* workshop credits (economy) */

	/* Event counters (only go up while MX Bikes runs) */
	uint32_t crashCount;
	uint32_t landingCount;
	uint32_t flatCount;
	uint32_t engineBlowCount;
	uint32_t chainBreakCount;
	uint32_t radiatorHitCount;
	uint32_t handlebarBendCount;
	uint32_t repairCount;      /* any repair (key, pits, workshop) */

	char     bikeName[100];
	/* Added in 3.0 beta 3.1 (taken from the reserved area: size and version unchanged) */
	float    airFilterClog;    /* 0..100 % */
	float    forkSealWear;     /* 0..100 %, the seals leak from 60 % */
	int32_t  lastRacePlace;    /* finishing position of the last race (0 = none yet) */
	int32_t  lastRaceEntrants; /* riders classified in that race */
	/* Added in 3.0 beta 3.2 (reserved area, size and version unchanged) */
	float    rimBend[2];       /* 0..100 %, 0 = front, 1 = rear */
	float    coolantLevel;     /* 0..100 % */
	float    exhaustDamage;    /* 0..100 % */
	float    engineTempEstimated; /* deg C: game temperature + coolant loss (estimate) */
	/* Added in 3.0 beta 3.4 (reserved area, size and version unchanged).
	   The game's own fuel level is in its telemetry; these are the mod's estimates. */
	float    fuelRangeMinutes; /* estimated range at the current consumption, -1 = unknown */
	float    fuelPerHour;      /* liters per hour of riding (measured from the game's fuel level) */
	float    engineOilLife;    /* 4-stroke oil, 100 = fresh, 0 = change due */
	/* Added in 3.0 RC6 (reserved area, size and version unchanged) */
	int32_t  terrain;          /* 0 normal, 1 sand, 2 mud, 3 hard pack, 4 supercross (guessed from the track name or chosen) */
	int32_t  championshipPoints; /* points of the running championship, -1 = no championship */
	int32_t  usedParts;        /* bit mask of parts fitted second-hand (mod internal part bits), 0 = none */
	char     reserved[4];
} MXED_Bridge;
#pragma pack(pop)

#if defined(_MSC_VER) && !defined(__clang__)
#  include <intrin.h>
#  define MXED_FENCE() do { _ReadWriteBarrier(); _mm_mfence(); } while (0)
#else
#  define MXED_FENCE() __sync_synchronize()
#endif

/* Consistent copy of the block. Returns 1 if valid, 0 otherwise. */
static inline int mxed_bridge_read(const MXED_Bridge* src, MXED_Bridge* dst)
{
	int essai;
	if (!src || !dst) return 0;
	for (essai = 0; essai < 8; ++essai) {
		const uint32_t s1 = src->sequence;
		if (s1 & 1u) continue;
		MXED_FENCE();
		memcpy(dst, (const void*)src, sizeof(*dst));
		MXED_FENCE();
		if (src->sequence == s1)
			return dst->magic == MXED_BRIDGE_MAGIC && dst->version == MXED_BRIDGE_VERSION;
	}
	return 0;
}

/* MIT License - Copyright (c) 2026 cross6200
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this header file,
 * to deal in it without restriction, including the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies, subject to keeping this notice.
 * THE FILE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND. */
#endif
