/****************************************************************************
 * Snes9x GX
 *
 * CoverMemory.h
 *
 * Owns the memory the Cover Flow / Grid views use for cover textures, and the
 * rules for giving it back. One place, one lifecycle:
 *
 *   Acquire()   Lazily, the first time a cover view is shown. Reserves ONE block
 *               (never more than COVERFLOW_POOL_BYTES) and attaches it to the
 *               image renderer. Returns false when the feature is compiled out
 *               or there is not enough memory; the caller then stays in the
 *               list view. Calling it again is free once it has succeeded; a
 *               failed attempt is made (and logged) again on every call.
 *   Release()   When a game starts (SwitchMemoryModeGame()) and at exit. Tells
 *               every registered listener first, so the cover cache drops its
 *               textures while the memory is still valid, then detaches the
 *               pool and frees the block. Safe to call at any time.
 *
 * Contract for users of the pool: register a release listener, and in it flush
 * the cache that holds pool textures. Nothing may use a pool texture after the
 * listeners returned. Main thread only.
 *
 * Budget accounting (Wii, defaults; COVERFLOW_COVER_W/H and COVERFLOW_POOL_BYTES in CoverFlowConfig.h):
 *   slot  = one 160x114 RGB565 texture = 36.25 KiB
 *   pool  = Wii: the MEM2 budget (COVERFLOW_MEM2_BYTES, 2 MiB), GameCube: the MEM1 budget (COVERFLOW_MEM1_BYTES, 2 MiB),
 *           each capped at COVERFLOW_MAX_SLOTS = 40 slots = 1.42 MiB, at most that.
 *           Wii U: no pool and no budget (COVERFLOW_UNPOOLED_CACHE covers)
 *   other = cache staging (~2 decoded covers, 0.2 MiB, libc heap) and the
 *           cache's 512 KiB PNG read buffer, both only while a cover view is up
 ***************************************************************************/
#pragma once

#include <cstddef>

#include "CoverFlowConfig.h"

class TexturePool;

namespace CoverMemory
{
	struct Plan
	{
		int cacheCapacity = 0;			//!< covers the view may keep decoded at once (== pool slots when pooled)
		int coverWidth = 0;				//!< decode every cover to fit this box
		int coverHeight = 0;
		TexturePool * pool = nullptr;	//!< give to GuiImageAsyncCache::setTexturePool(); nullptr = plain textures
	};

	struct Stats
	{
		bool acquired = false;
		const char * backing = "none";	//!< where the block lives, eg. "MEM2"
		size_t blockBytes = 0;
		int slots = 0;
		int slotsInUse = 0;
		int highWater = 0;
	};

	typedef void (*ReleaseListener)(void * context);

	//!Pure planning step, always compiled so it can be tested on a PC: how many slots of
	//!slotBytes fit in budgetBytes, capped at maxSlots; 0 when fewer than minSlots fit
	static inline int PlanSlots(size_t budgetBytes, size_t slotBytes, int minSlots, int maxSlots)
	{
		if(slotBytes == 0)
			return 0;
		size_t n = budgetBytes / slotBytes;
		if(n > (size_t)maxSlots)
			n = (size_t)maxSlots;
		return n < (size_t)minSlots ? 0 : (int)n;
	}

#if COVERFLOW_ENABLED
	bool Acquire(Plan * plan);
	void Release();
	bool IsAcquired();
	bool AddReleaseListener(ReleaseListener listener, void * context);
	void RemoveReleaseListener(ReleaseListener listener, void * context);
	Stats GetStats();
#else
	// Compiled out: every call is a no-op, so callers carry no #ifdefs.
	static inline bool Acquire(Plan *) { return false; }
	static inline void Release() {}
	static inline bool IsAcquired() { return false; }
	static inline bool AddReleaseListener(ReleaseListener, void *) { return false; }
	static inline void RemoveReleaseListener(ReleaseListener, void *) {}
	static inline Stats GetStats() { return Stats(); }
#endif
}
