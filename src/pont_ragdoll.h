/* ============================================================================
 * mxrp_etd_link.h - link between MXRP Ragdoll and MXB Engine & Tyre Damage
 * version 1 - by cross6200 - this header is free to use (MIT licence, see the end).
 *
 * Two small blocks of shared memory, local to the PC (nothing goes on the
 * network). Each plugin WRITES its own block and only READS the other one.
 * If one plugin is missing, the other one simply works as before.
 *
 *  1. MXRP_RagdollLink  - written by MXRP Ragdoll, read by E&TD
 *     how the rider fell (impact, body parts hit) and what he does on foot.
 *  2. MXED_RiderLink    - written by E&TD, read by MXRP Ragdoll
 *     the state of the rider (fatigue, injuries) and suggested effects on foot.
 *
 * Writing (the owner of the block, once at start):
 *   HANDLE h = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
 *                                 sizeof(MXRP_RagdollLink), MXRP_LINK_NAME);
 *   MXRP_RagdollLink* b = (MXRP_RagdollLink*)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(*b));
 *   memset(b, 0, sizeof(*b)); b->magic = MXRP_LINK_MAGIC; b->version = MXRP_LINK_VERSION; b->size = sizeof(*b);
 * then each frame: mxrp_link_begin(&b->sequence); ...fill the fields...; mxrp_link_end(&b->sequence);
 *
 * Reading (the other plugin, retry every few seconds while it is not there):
 *   HANDLE h = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_RIDER_NAME);
 *   const MXED_RiderLink* r = h ? (const MXED_RiderLink*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(*r)) : NULL;
 *   MXED_RiderLink copy;
 *   if (r && mxed_rider_read(r, &copy)) { ... }
 *
 * Counters (crashCount...) only go up: compare with your previous copy.
 * Distances and times are totals since the game started (they only go up too).
 * ==========================================================================*/
#ifndef MXRP_ETD_LINK_H
#define MXRP_ETD_LINK_H

#include <stdint.h>
#include <string.h>

#if defined(_MSC_VER) && !defined(__clang__)
#  include <intrin.h>
#  define MXLINK_FENCE() do { _ReadWriteBarrier(); _mm_mfence(); } while (0)
#else
#  define MXLINK_FENCE() __sync_synchronize()
#endif

/* ---------------------------------------------------------------------------
 * 1. Written by MXRP Ragdoll
 * -------------------------------------------------------------------------*/
#define MXRP_LINK_NAME    "Local\\MXRP_Ragdoll_Link_v1"
#define MXRP_LINK_MAGIC   0x50525858u   /* "XXRP" */
#define MXRP_LINK_VERSION 1u

#define MXRP_FLAG_ACTIVE   1u   /* the ragdoll plugin is ON (game menu button) */
#define MXRP_FLAG_RAGDOLL  2u   /* the rider is falling / lying (ragdoll running) */
#define MXRP_FLAG_ON_FOOT  4u   /* the rider is up and walks (not on the bike) */
#define MXRP_FLAG_RUNNING  8u   /* on foot and running right now */

/* body parts, index of bodyHit[] */
enum { MXRP_HEAD = 0, MXRP_TORSO = 1, MXRP_ARM_LEFT = 2, MXRP_ARM_RIGHT = 3, MXRP_LEG_LEFT = 4, MXRP_LEG_RIGHT = 5, MXRP_NB_PARTS = 6 };

#pragma pack(push, 4)
typedef struct {
	uint32_t magic;            /* MXRP_LINK_MAGIC */
	uint32_t version;          /* MXRP_LINK_VERSION */
	uint32_t size;             /* sizeof(MXRP_RagdollLink) */
	volatile uint32_t sequence;/* odd while writing (mxrp_link_begin / mxrp_link_end) */
	uint32_t flags;            /* MXRP_FLAG_* */
	uint32_t heartbeat;        /* +1 each frame the plugin runs: lets the reader see it is alive */

	/* Last fall. Fill these, THEN add 1 to crashCount, once the body has
	   stopped (when the rider can get up): the values are then final. */
	uint32_t crashCount;       /* falls since the game started */
	float    impactSpeed;      /* m/s, highest speed of the body against the ground during the fall */
	float    bodyHit[MXRP_NB_PARTS]; /* 0..1 for each part: 0 = not touched, 1 = very hard hit */
	float    bikeImpactSpeed;  /* m/s, highest speed of the bike against the ground (0 = unknown) */
	float    fallDuration;     /* s, from the start of the ragdoll to the stop */

	/* On foot: totals since the game started (metres) */
	float    walkDistance;
	float    runDistance;

	char     reserved[64];     /* future fields: keep at 0 */
} MXRP_RagdollLink;

/* ---------------------------------------------------------------------------
 * 2. Written by MXB Engine & Tyre Damage
 * -------------------------------------------------------------------------*/
#define MXED_RIDER_NAME    "Local\\MXB_Engine_Damage_Rider_v1"
#define MXED_RIDER_MAGIC   0x52444558u   /* "XEDR" */
#define MXED_RIDER_VERSION 1u

#define MXED_RIDER_ACTIVE  1u   /* rider fatigue and injuries are on in E&TD */

/* injury types, index of injury[] (gravity 0 = none, 1 light, 2 medium, 3 serious) */
enum { MXED_WRIST_RIGHT = 0, MXED_HAND_LEFT, MXED_SHOULDER, MXED_RIBS, MXED_KNEE, MXED_ANKLE, MXED_CONCUSSION, MXED_NB_INJURIES };

typedef struct {
	uint32_t magic;            /* MXED_RIDER_MAGIC */
	uint32_t version;          /* MXED_RIDER_VERSION */
	uint32_t size;             /* sizeof(MXED_RiderLink) */
	volatile uint32_t sequence;
	uint32_t flags;            /* MXED_RIDER_* */
	uint32_t heartbeat;

	/* 0..100 % */
	float    fatigue;
	float    armPump[2];       /* 0 = left, 1 = right */
	float    legs;
	float    back;
	float    hydration;        /* 100 = fine */
	int32_t  injury[MXED_NB_INJURIES];

	/* What E&TD suggests on foot (the ragdoll plugin decides what it uses) */
	float    walkSpeedFactor;  /* 0.5..1: 1 = normal speed */
	int32_t  runAllowed;       /* 0 = a leg is badly hurt or the rider is exhausted */
	float    getUpTimeFactor;  /* 1..2: getting up takes longer (concussion, serious injury) */

	/* Echo: the last MXRP crashCount E&TD used for an injury */
	uint32_t crashUsed;

	char     reserved[64];
} MXED_RiderLink;
#pragma pack(pop)

/* Writing helpers */
static inline void mxrp_link_begin(volatile uint32_t* seq) { *seq = *seq + 1u; MXLINK_FENCE(); }
static inline void mxrp_link_end(volatile uint32_t* seq)   { MXLINK_FENCE(); *seq = *seq + 1u; }

/* Consistent copies. Return 1 if valid, 0 otherwise. */
static inline int mxlink_copy(const void* src, void* dst, size_t n, const volatile uint32_t* seq)
{
	int essai;
	for (essai = 0; essai < 8; ++essai) {
		const uint32_t s1 = *seq;
		if (s1 & 1u) continue;
		MXLINK_FENCE();
		memcpy(dst, src, n);
		MXLINK_FENCE();
		if (*seq == s1) return 1;
	}
	return 0;
}
static inline int mxrp_link_read(const MXRP_RagdollLink* src, MXRP_RagdollLink* dst)
{
	if (!src || !dst || !mxlink_copy(src, dst, sizeof(*dst), &src->sequence)) return 0;
	return dst->magic == MXRP_LINK_MAGIC && dst->version == MXRP_LINK_VERSION;
}
static inline int mxed_rider_read(const MXED_RiderLink* src, MXED_RiderLink* dst)
{
	if (!src || !dst || !mxlink_copy(src, dst, sizeof(*dst), &src->sequence)) return 0;
	return dst->magic == MXED_RIDER_MAGIC && dst->version == MXED_RIDER_VERSION;
}

/* MIT License - Copyright (c) 2026 cross6200
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this header file,
 * to deal in it without restriction, including the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies, subject to keeping this notice.
 * THE FILE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND. */
#endif
