/****************************************************************************
 * Snes9x GX
 *
 * CoverFlowConfig.h
 *
 * Build-time switch and memory budget for the Cover Flow / Grid game views.
 *
 *   COVERFLOW_ENABLED   1: the feature is compiled in. 0: none of it is
 *                       compiled and CoverMemory becomes no-op stubs, so the
 *                       rest of the program needs no #ifdefs.
 *                       Default: on for Wii and Wii U, off for GameCube.
 *                       Override with -DCOVERFLOW_ENABLED=0/1 in the Makefile.
 *   COVERFLOW_POOL_BYTES  Texture memory the views may use (see CoverMemory.h).
 *                       0 means "no pool" (the platform's own allocator).
 *
 * Where the memory comes from, per platform:
 *   Wii      MEM2 (extmem_malloc), one block, freed when a game starts.
 *   GameCube main RAM (memalign). Off by default: the 24 MB is shared with the
 *            running emulator. Forcing it on is allowed but experimental.
 *   Wii U    no pool; plain RGBA8 textures from the heap (memory is not a
 *            constraint there).
 ***************************************************************************/
#pragma once

#ifndef COVERFLOW_ENABLED
	#if defined(HW_DOL)
		#define COVERFLOW_ENABLED 0
	#else
		#define COVERFLOW_ENABLED 1
	#endif
#endif

//!The texture pool in the drivers is compiled exactly when the feature is
#define TEXTURE_POOL_ENABLED COVERFLOW_ENABLED

//!Largest cover texture, in design-canvas pixels. Every cover is pre-scaled to fit this box
//!while decoding, so a 640x480 source never becomes a 1.2 MB texture. Grid cells are smaller
//!and use the same slots.
#define COVERFLOW_COVER_W 160
#define COVERFLOW_COVER_H 114

#ifndef COVERFLOW_POOL_BYTES
	#if defined(HW_DOL)
		#define COVERFLOW_POOL_BYTES (512 * 1024)
	#elif defined(HW_RVL)
		#define COVERFLOW_POOL_BYTES (2 * 1024 * 1024)
	#else
		#define COVERFLOW_POOL_BYTES 0
	#endif
#endif

//!Fewest covers that make a usable view (selected + both neighbours + a little prefetch).
//!Below this the feature reports itself unavailable and the list stays in use.
#define COVERFLOW_MIN_SLOTS 9
//!More than this is never useful: the largest view (grid) keeps about 20 covers resident
#define COVERFLOW_MAX_SLOTS 40
//!Cache size on platforms with no pool (Wii U)
#define COVERFLOW_UNPOOLED_CACHE 24
