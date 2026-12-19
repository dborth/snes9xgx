/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxGpuHeap.cpp
 ***************************************************************************/
#include "NxGpuHeap.h"
#include <string.h>

static inline uint32_t AlignUp(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

void NxGpuHeap::init(DkDevice dev, uint32_t memFlags, uint32_t chunk)
{
	device = dev;
	flags = memFlags;
	chunkSize = AlignUp(chunk, DK_MEMBLOCK_ALIGNMENT);
}

void NxGpuHeap::shutdown()
{
	for(int i = 0; i < chunkCount; i++)
	{
		chunks[i].mem = nullptr;
		chunks[i].spanCount = 0;
	}
	chunkCount = 0;
}

bool NxGpuHeap::addChunk(uint32_t size)
{
	if(chunkCount >= kMaxChunks)
		return false;

	size = AlignUp(size, DK_MEMBLOCK_ALIGNMENT);
	dk::UniqueMemBlock mem = dk::MemBlockMaker{device, size}.setFlags(flags).create();
	if(!mem)
		return false;

	Chunk& c = chunks[chunkCount];
	c.mem = std::move(mem);
	c.size = size;
	c.spans[0] = { 0, size };
	c.spanCount = 1;
	chunkCount++;
	return true;
}

bool NxGpuHeap::alloc(uint32_t size, uint32_t align, NxHeapBlock& out)
{
	if(size == 0)
		return false;
	if(align < 16)
		align = 16;
	size = AlignUp(size, 16);

	MutexLock guard(lock);

	for(int attempt = 0; attempt < 2; attempt++)
	{
		for(int ci = 0; ci < chunkCount; ci++)
		{
			Chunk& c = chunks[ci];
			for(int si = 0; si < c.spanCount; si++)
			{
				Span& s = c.spans[si];
				const uint32_t start = AlignUp(s.offset, align);
				const uint32_t end = start + size;
				if(end > s.offset + s.size)
					continue;

				const uint32_t spanEnd = s.offset + s.size;
				const uint32_t headSize = start - s.offset;
				const uint32_t tailSize = spanEnd - end;

				// Needs one more span entry when the allocation lands in the middle
				if(headSize > 0 && tailSize > 0 && c.spanCount >= kMaxSpans)
					continue;

				if(headSize > 0 && tailSize > 0)
				{
					memmove(&c.spans[si + 2], &c.spans[si + 1], (size_t)(c.spanCount - si - 1) * sizeof(Span));
					c.spans[si] = { s.offset, headSize };
					c.spans[si + 1] = { end, tailSize };
					c.spanCount++;
				}
				else if(headSize > 0)
				{
					s.size = headSize;
				}
				else if(tailSize > 0)
				{
					s.offset = end;
					s.size = tailSize;
				}
				else
				{
					memmove(&c.spans[si], &c.spans[si + 1], (size_t)(c.spanCount - si - 1) * sizeof(Span));
					c.spanCount--;
				}

				out.chunk = ci;
				out.offset = start;
				out.size = size;
				return true;
			}
		}

		// Nothing fit: add a block big enough for this request, then try once more
		if(attempt == 0 && !addChunk(size + align > chunkSize ? size + align : chunkSize))
			return false;
	}

	return false;
}

void NxGpuHeap::free(NxHeapBlock& block)
{
	if(block.chunk < 0)
		return;

	MutexLock guard(lock);

	Chunk& c = chunks[block.chunk];

	// Find the first span after the block, then merge with its neighbours when they touch
	int at = 0;
	while(at < c.spanCount && c.spans[at].offset < block.offset)
		at++;

	const bool mergePrev = at > 0 && c.spans[at - 1].offset + c.spans[at - 1].size == block.offset;
	const bool mergeNext = at < c.spanCount && block.offset + block.size == c.spans[at].offset;

	if(mergePrev && mergeNext)
	{
		c.spans[at - 1].size += block.size + c.spans[at].size;
		memmove(&c.spans[at], &c.spans[at + 1], (size_t)(c.spanCount - at - 1) * sizeof(Span));
		c.spanCount--;
	}
	else if(mergePrev)
	{
		c.spans[at - 1].size += block.size;
	}
	else if(mergeNext)
	{
		c.spans[at].offset = block.offset;
		c.spans[at].size += block.size;
	}
	else if(c.spanCount < kMaxSpans)
	{
		memmove(&c.spans[at + 1], &c.spans[at], (size_t)(c.spanCount - at) * sizeof(Span));
		c.spans[at] = { block.offset, block.size };
		c.spanCount++;
	}
	// else: the span table is full; the space is lost until shutdown rather than corrupting it

	block = NxHeapBlock();
}

void* NxGpuHeap::cpuAddr(const NxHeapBlock& block)
{
	if(block.chunk < 0)
		return nullptr;
	return static_cast<uint8_t*>(chunks[block.chunk].mem.getCpuAddr()) + block.offset;
}

DkGpuAddr NxGpuHeap::gpuAddr(const NxHeapBlock& block)
{
	if(block.chunk < 0)
		return 0;
	return chunks[block.chunk].mem.getGpuAddr() + block.offset;
}

DkMemBlock NxGpuHeap::memBlock(const NxHeapBlock& block)
{
	if(block.chunk < 0)
		return nullptr;
	return chunks[block.chunk].mem;
}
