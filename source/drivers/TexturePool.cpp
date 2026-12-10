/****************************************************************************
 * TexturePool.cpp
 ***************************************************************************/
#include "TexturePool.h"
#include "../coverflow/CoverFlowConfig.h"

#if TEXTURE_POOL_ENABLED

#include <new>

bool TexturePool::reserve(TexturePoolMemory & mem, TextureFormat format, int maxWidth, int maxHeight, size_t slotBytesIn, int slotCount)
{
	if(base || slotBytesIn == 0 || slotCount < 1 || slotCount > MAX_SLOTS || maxWidth < 1 || maxHeight < 1)
		return false;

	const size_t slotBytesAligned = (slotBytesIn + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
	if(slotBytesAligned > (SIZE_MAX - ALIGNMENT) / (size_t)slotCount)
		return false;
	const size_t total = slotBytesAligned * (size_t)slotCount;

	void * block = mem.allocate(total + ALIGNMENT - 1);
	if(!block)
		return false;

	uint16_t * stack = new(std::nothrow) uint16_t[slotCount];
	uint8_t * flags = new(std::nothrow) uint8_t[slotCount];
	if(!stack || !flags)
	{
		delete[] stack;
		delete[] flags;
		mem.deallocate(block);
		return false;
	}

	memory = &mem;
	raw = block;
	base = (uint8_t *)(((uintptr_t)block + ALIGNMENT - 1) & ~(uintptr_t)(ALIGNMENT - 1));
	freeStack = stack;
	used = flags;
	fmt = format;
	maxW = maxWidth;
	maxH = maxHeight;
	slotSize = slotBytesAligned;
	totalBytes = total;
	slots = slotCount;
	acquired = 0;
	peak = 0;

	// slot 0 comes out first
	for(int i = 0; i < slotCount; i++)
	{
		freeStack[i] = (uint16_t)(slotCount - 1 - i);
		used[i] = 0;
	}
	freeCount = slotCount;
	return true;
}

int TexturePool::destroy()
{
	if(!base)
		return 0;

	const int leaked = acquired;
	memory->deallocate(raw);
	delete[] freeStack;
	delete[] used;

	memory = nullptr;
	raw = nullptr;
	base = nullptr;
	freeStack = nullptr;
	used = nullptr;
	slotSize = totalBytes = 0;
	slots = freeCount = acquired = peak = 0;
	return leaked;
}

void * TexturePool::acquire()
{
	if(!base || freeCount == 0)
		return nullptr;

	const int index = freeStack[--freeCount];
	used[index] = 1;
	if(++acquired > peak)
		peak = acquired;
	return base + (size_t)index * slotSize;
}

bool TexturePool::release(void * slot)
{
	if(!owns(slot))
		return false;

	const size_t offset = (size_t)((uint8_t *)slot - base);
	if(offset % slotSize != 0)
		return false;

	const int index = (int)(offset / slotSize);
	if(!used[index])
		return false;

	used[index] = 0;
	freeStack[freeCount++] = (uint16_t)index;
	acquired--;
	return true;
}

#endif // TEXTURE_POOL_ENABLED
