/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxGpuHeap.h
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include <deko3d.hpp>
#include "../Mutex.h"

//!One allocation made by NxGpuHeap. Opaque to callers: keep it and hand it back to free().
//!\ingroup grp_nx
struct NxHeapBlock
{
	int chunk = -1;          //!< index of the memory block it lives in, -1 when empty
	uint32_t offset = 0;     //!< byte offset inside that block
	uint32_t size = 0;       //!< bytes reserved, after rounding
};

//!Sub-allocator over a few large deko3d memory blocks. A memory block is a multiple of 4 KB and
//!costs a kernel object each, so small things (glyph textures, meshes) are carved out of shared
//!blocks instead of each getting their own.
//!
//!First fit over a sorted span list. Thread safe.
//!\ingroup grp_nx
class NxGpuHeap
{
	public:
		NxGpuHeap() {}
		~NxGpuHeap() { shutdown(); }

		//!\param device the deko3d device memory is created on
		//!\param flags DkMemBlockFlags for every block
		//!\param chunkSize size of each block, larger requests get a block of their own size
		void init(DkDevice device, uint32_t flags, uint32_t chunkSize);
		//!Frees every block. Everything allocated from it becomes invalid.
		void shutdown();

		//!\return true and fills out if size bytes aligned to align were found
		bool alloc(uint32_t size, uint32_t align, NxHeapBlock& out);
		//!Returns a block to the heap; an empty block is ignored
		void free(NxHeapBlock& block);

		//!\return the CPU address of a block, or nullptr
		void* cpuAddr(const NxHeapBlock& block);
		//!\return the GPU address of a block, or 0
		DkGpuAddr gpuAddr(const NxHeapBlock& block);
		//!\return the memory block a heap block lives in, with its offset in block.offset
		DkMemBlock memBlock(const NxHeapBlock& block);

	private:
		static const int kMaxChunks = 16;
		static const int kMaxSpans = 512;

		struct Span { uint32_t offset; uint32_t size; };
		struct Chunk
		{
			dk::UniqueMemBlock mem;
			uint32_t size = 0;
			Span spans[kMaxSpans];
			int spanCount = 0;
		};

		bool addChunk(uint32_t size);

		Mutex lock;
		DkDevice device = nullptr;
		uint32_t flags = 0;
		uint32_t chunkSize = 0;
		Chunk chunks[kMaxChunks];
		int chunkCount = 0;
};
