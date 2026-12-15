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
 *                       Default: on, for GameCube, Wii and Wii U.
 *                       Override with -DCOVERFLOW_ENABLED=0 in the Makefile.
 *   COVERFLOW_POOL_BYTES  Texture memory the views may use (see CoverMemory.h).
 *                       0 means "no pool" (the platform's own allocator).
 *
 * Where the memory comes from, and how much, per platform:
 *   Wii      MEM2 (extmem_malloc): COVERFLOW_MEM2_BYTES, one block, freed
 *            when a game starts.
 *   GameCube MEM1, the main RAM (memalign): COVERFLOW_MEM1_BYTES, one block,
 *            freed when a game starts. (extmem is ARAM there, which the GX
 *            cannot read.)
 *   Wii U    no budget: no pool, plain RGBA8 textures from the heap, and a
 *            cache of COVERFLOW_UNPOOLED_CACHE covers.
 ***************************************************************************/
#pragma once

#ifndef COVERFLOW_ENABLED
	#define COVERFLOW_ENABLED 1
#endif

//!The texture pool in the drivers is compiled exactly when the feature is
#define TEXTURE_POOL_ENABLED COVERFLOW_ENABLED

//!Largest cover texture, in design-canvas pixels. Every cover is pre-scaled to fit this box
//!while decoding, so a 640x480 source never becomes a 1.2 MB texture. Grid cells are smaller
//!and use the same slots.
#define COVERFLOW_COVER_W 160
#define COVERFLOW_COVER_H 114

#ifndef COVERFLOW_MEM2_BYTES
	#define COVERFLOW_MEM2_BYTES (2 * 1024 * 1024)
#endif
#ifndef COVERFLOW_MEM1_BYTES
	#define COVERFLOW_MEM1_BYTES (2 * 1024 * 1024)
#endif

#ifndef COVERFLOW_POOL_BYTES
	#if defined(HW_RVL)
		#define COVERFLOW_POOL_BYTES COVERFLOW_MEM2_BYTES
	#elif defined(HW_DOL)
		#define COVERFLOW_POOL_BYTES COVERFLOW_MEM1_BYTES
	#else
		#define COVERFLOW_POOL_BYTES 0	// Wii U: no budget
	#endif
#endif

//!Fewest covers that make a usable view (selected + both neighbours + a little prefetch).
//!Below this the feature reports itself unavailable and the list stays in use.
#define COVERFLOW_MIN_SLOTS 9
//!More than this is never useful: the largest view (grid) keeps about 20 covers resident
#define COVERFLOW_MAX_SLOTS 40
//!Covers kept decoded on platforms with no pool (Wii U). Nothing limits the memory there, so this is
//!simply far more than a view shows: scrolling back over covers already seen never decodes them again.
//!(512 covers of 160x114 RGBA8 are 36 MiB, and only as many as were actually seen.)
#define COVERFLOW_UNPOOLED_CACHE 512
