/****************************************************************************
 * TexturePool.h
 *
 * Fixed-slot pool of texture buffers carved out of ONE block of memory the
 * caller chooses (eg. Wii MEM2). Platform-agnostic: it never touches a GPU
 * type. The block is reserved once and released once, so the memory a
 * feature may use is a single number, there is no fragmentation, and giving
 * everything back (eg. when a game starts) is one call.
 *
 * Threading: acquire()/release()/destroy() belong to the main/GPU thread,
 * the same thread that creates and destroys textures. No locking inside.
 ***************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>

//!Pixel formats a texture can be stored in. Only formats the image
//!renderer reports through ImageRenderer::supportsTexturePool() may be pooled.
enum class TextureFormat : uint8_t
{
	RGBA8 = 0,	//!< 4 bytes/pixel, alpha
	RGB565 = 1	//!< 2 bytes/pixel, opaque
};

//!Where a pool's block comes from. One small implementation per platform/memory
//!area; the pool never knows which.
class TexturePoolMemory
{
	public:
		virtual ~TexturePoolMemory() = default;
		virtual void * allocate(size_t bytes) = 0;	//!< nullptr when it does not fit
		virtual void deallocate(void * block) = 0;
		virtual const char * name() const = 0;		//!< for logs, eg. "MEM2"
};

class TexturePool
{
	public:
		//!Every slot starts on this boundary (GX texture memory requirement)
		static const size_t ALIGNMENT = 32;
		static const int MAX_SLOTS = 65535;

		TexturePool() = default;
		~TexturePool() { destroy(); }
		TexturePool(const TexturePool &) = delete;
		TexturePool & operator=(const TexturePool &) = delete;

		//!Reserves the block. Fails (returns false, nothing held) when memory is short or the
		//!arguments are unusable; calling it on a pool that is already reserved also fails.
		//!\param maxWidth,maxHeight Largest texture a slot must hold; slotBytes must fit it
		//!\param slotBytes Bytes per slot (rounded up to ALIGNMENT)
		bool reserve(TexturePoolMemory & memory, TextureFormat format, int maxWidth, int maxHeight, size_t slotBytes, int slotCount);

		//!Gives the whole block back. Every texture taken from the pool is invalid afterwards,
		//!so owners must have let go first.
		//!\return the number of slots still acquired (a leak the caller should report); 0 is clean
		int destroy();

		//!\return a free slot, or nullptr when every slot is taken
		void * acquire();
		//!\return false if the pointer is not the start of an acquired slot (never a double free)
		bool release(void * slot);
		//!\return true if p points anywhere inside the block
		bool owns(const void * p) const { return base && (const uint8_t *)p >= base && (const uint8_t *)p < base + totalBytes; }

		bool isReserved() const { return base != nullptr; }
		TextureFormat format() const { return fmt; }
		int maxWidth() const { return maxW; }
		int maxHeight() const { return maxH; }
		size_t slotBytes() const { return slotSize; }
		int slotCount() const { return slots; }
		int inUse() const { return acquired; }
		int highWater() const { return peak; }
		size_t blockBytes() const { return totalBytes; }
		const char * memoryName() const { return memory ? memory->name() : "none"; }

	private:
		TexturePoolMemory * memory = nullptr;
		void * raw = nullptr;			//!< what allocate() returned
		uint8_t * base = nullptr;		//!< raw rounded up to ALIGNMENT
		uint16_t * freeStack = nullptr;
		uint8_t * used = nullptr;
		TextureFormat fmt = TextureFormat::RGB565;
		int maxW = 0, maxH = 0;
		size_t slotSize = 0, totalBytes = 0;
		int slots = 0, freeCount = 0, acquired = 0, peak = 0;
};
