/****************************************************************************
 * libgui
 * Daryl Borth 2026
 * GuiImageAsyncCache.h
 *
 * Generic background PNG loader + small LRU texture cache. Fully platform-
 * and app-agnostic: just "load the PNG at this path, keyed by this
 * integer id, off the main thread, and remember a few of them."
 *
 * ---- Threading model ----
 * A single background thread does the slow part: reading the file and
 * decoding the PNG into plain RGBA8 via GuiImageData::decodeToRgba() -
 * CPU-only, no GPU calls. update(), called once per frame from the main
 * thread, does the fast, bounded part: uploading any newly-decoded image
 * to a texture via GuiImageData::uploadDecoded().
 ***************************************************************************/
#pragma once

#include "libgui/Gui.h"

#include <memory>

#include "libgui/GuiImageData.h"
#include "../drivers/ThreadDriver.h"

//! Max length (including nul) of a path passed to request()/prefetch().
#define GUI_IMAGE_CACHE_MAX_PATH 1024

class GuiImageAsyncCache
{
	public:
		//!\param capacity Number of decoded images kept cached at once
		//!(LRU-evicted beyond that). Must be >= 1.
		//!\param prefetchRadius How many neighboring indices on each side
		//!of the current selection prefetch() calls will actually be
		//!honored for; 0 disables prefetching outright (prefetch() calls
		//!become no-ops). Meaningless (and harmless) alongside capacity 1.
		//!\param maxImageWidth,maxImageHeight Decoded images are resized
		//!to fit within these bounds (0 = no limit on that axis), same as
		//!GuiImageData::decodeToRgba().
		//!\param rawFileBufferSize Size, in bytes, of the persistent
		//!buffer the background thread reads a source PNG file into
		//!before decoding.
		GuiImageAsyncCache(int capacity, int prefetchRadius, int maxImageWidth = 0, int maxImageHeight = 0, unsigned int rawFileBufferSize = 512 * 1024);
		~GuiImageAsyncCache();

		GuiImageAsyncCache(const GuiImageAsyncCache &) = delete;
		GuiImageAsyncCache & operator=(const GuiImageAsyncCache &) = delete;

		//!Stops the background thread and frees every cached texture and
		//!the raw read buffer. Safe to call more than once. The
		//!destructor calls this too, but exit paths that need the GPU
		//!torn down deterministically (rather than whenever this object's
		//!destructor happens to run) should call it explicitly.
		void shutdown();

		//!Like shutdown(), but never waits longer than timeoutMs for the background thread to stop. That
		//!thread reads and decodes image files from storage, and a read can get stuck inside the OS (a USB
		//!drive that has stopped answering) - leaving a screen must not wait on it forever.
		//!\return true if the thread stopped and everything was released - destroy the object as usual.
		//!false if the thread is stuck: nothing was released, and the object MUST NOT be destroyed, because
		//!the thread is still using it. Leak it (eg. unique_ptr::release()); the thread has been told to stop
		//!and exits by itself whenever its read returns.
		bool tryShutdown(unsigned timeoutMs);

		//!Drops every cached and in-flight entry (see class comment).
		void flush();

		//!Makes every cached image keep its texture in pool (nullptr: plain textures; see
		//!GuiImageData::setTexturePool()). Call before the first request(); it flushes the cache.
		//!The pool needs at least getCapacity() slots. flush() or shutdown() this cache before
		//!the pool is destroyed.
		void setTexturePool(TexturePool * pool);

		//!Call once per frame, before get(). Cheap; does nothing most frames.
		//!Must be called from the main/GPU thread.
		//!\return true if a decoded image was uploaded this call (which can overwrite a slot's texture)
		bool update();

		//!Requests the image for index, loaded from path. Cheap and non-blocking
		void request(int index, const char * path);

		//!Speculatively requests the image for index, loaded from path, at lower priority
		//! than request(). A no-op if this cache was constructed with prefetchRadius 0.
		void prefetch(int index, const char * path);

		//!\return the ready-to-display image for index, or nullptr if
		//!it isn't loaded yet (still decoding, not yet requested, or
		//!confirmed to have no image at that path). Never blocks. Main
		//!thread only.
		GuiImageData * get(int index);

		//!\return true once index has finished loading, successfully or not (so a nullptr
		//!from get() then means "no image", rather than "still loading"). Main thread only.
		bool isResolved(int index);

		//!Marks the image currently on screen so the cache never evicts, overwrites or
		//!clears it while it's being displayed (GuiImage only borrows its texture).
		//!Pass nullptr when the displayed image isn't one of this cache's. With capacity 1
		//!the one slot can't be spared, so it's overwritten when the next image lands.
		void pin(GuiImageData * img) { pinned = img; }

		int getCapacity() const { return capacity; }
		int getPrefetchRadius() const { return prefetchRadius; }

	private:
		struct CacheSlot
		{
			int index = -1;        //!< -1 = empty
			bool resolved = false; //!< true once decode/upload has been attempted
			bool hasImage = false; //!< only meaningful if resolved
			uint32_t lastUsed = 0;
			GuiImageData image;
		};

		struct PrefetchSlot
		{
			bool used = false;
			int index = -1;
			uint32_t generation = 0;
			char path[GUI_IMAGE_CACHE_MAX_PATH];
		};

		CacheSlot * findSlot(int index);
		CacheSlot * acquireSlotFor(int index);

		static void * threadTrampoline(void * arg);
		void threadLoop();
		void wake();

		const int capacity;
		const int prefetchRadius;
		const int maxImageWidth;
		const int maxImageHeight;
		const unsigned int rawFileBufferSize;

		std::unique_ptr<CacheSlot[]> cache;
		std::unique_ptr<PrefetchSlot[]> prefetchSlots; // size: max(1, prefetchRadius*2)
		int prefetchSlotCount;
		uint32_t lruClock = 0;
		GuiImageData * pinned = nullptr;

		// ---- everything below is guarded by sync.mutex ----
		Mutex mutex;
		Cond workCond;

		bool primaryPending = false;
		int primaryIndex = -1;
		uint32_t primaryGeneration = 0;
		char primaryPath[GUI_IMAGE_CACHE_MAX_PATH];

		int processingIndex = -1;
		uint32_t generation = 0;

		bool completedReady = false;
		int completedIndex = -1;
		GuiImageData::DecodedImage completedImage;
		// ---- end guarded members ----

		Thread thread;
		bool threadRunning = false;
		volatile bool threadExited = false; //!< set by the thread as its very last act; accessed with __atomic_*
		uint8_t * rawFileBuffer = nullptr;
};
