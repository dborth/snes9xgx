/****************************************************************************
 * msu1stream.cpp - see msu1stream.h
 ***************************************************************************/
#include "msu1stream.h"
#include "stream.h"

#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

// Allocation and I/O are macros so host tests can observe every device read.
#ifndef MSU1_PLAIN_ALLOC
#if defined(HW_RVL)
#include "memmanager.h"
#define MSU1_PLAIN_ALLOC(n)	extmem_malloc(n)	// MEM2
#else
#include <stdlib.h>
#define MSU1_PLAIN_ALLOC(n)	malloc(n)			// GameCube: extmem is ARAM, not CPU-addressable
#endif
#endif
#ifndef MSU1_PLAIN_OPEN
#define MSU1_PLAIN_OPEN(path)			::open((path), O_RDONLY)
#define MSU1_PLAIN_READ(fd, buf, n)		::read((fd), (buf), (n))
#define MSU1_PLAIN_LSEEK(fd, off, wh)	::lseek((fd), (off), (wh))
#define MSU1_PLAIN_CLOSE(fd)			::close((fd))
#endif

enum
{
	BLOCK = 32768,	// = libfat's largest cache page (64 sectors); fetch offsets are multiples of this
	SLOTS = 3		// data stream + current audio + the previous audio track while the worker closes it
};

// Cache buffers: allocated on first use, never freed. Zero-initialized statics: nothing runs before main().
// Only the emulation thread acquires a slot; a slot is released by whichever thread closes the stream (the
// prefetch worker, for audio). A slot is only ever written by its holder (release) or by the acquirer while
// it is free, so the single-byte flags need no lock; a stale "used" just makes the acquirer pick another slot.
static uint8_t * slotBuf[SLOTS];
static bool slotUsed[SLOTS];

static uint8_t * acquireSlot(int & slot)
{
	for (int i = 0; i < SLOTS; i++)
	{
		if (slotUsed[i])
			continue;
		if (!slotBuf[i])
		{
			uint8_t * raw = (uint8_t *)MSU1_PLAIN_ALLOC(BLOCK + 31);
			if (!raw)
				return NULL;
			slotBuf[i] = (uint8_t *)(((uintptr_t)raw + 31) & ~(uintptr_t)31);	// DMA-friendly destination
		}
		slotUsed[i] = true;
		slot = i;
		return slotBuf[i];
	}
	return NULL;
}

class MSU1PlainStream : public Stream
{
	public:
		MSU1PlainStream(int fd_, uint8_t * cache_, int slot_, size_t size_) :
			fd(fd_), slot(slot_), cache(cache_), fileSize(size_), position(0),
			cacheStart(0), cacheLen(0), fdPos(0), haveBlock(false) {}

		int get_char(void) override
		{
			if (position >= fileSize)
				return -1;
			if (!(haveBlock && position - cacheStart < cacheLen))
			{
				if (!load(position & ~(size_t)(BLOCK - 1)) || position - cacheStart >= cacheLen)
					return -1;
			}
			return cache[position++ - cacheStart];
		}

		char * gets(char * s, size_t n) override
		{
			if (n == 0)
				return NULL;
			size_t i = 0;
			while (i + 1 < n)
			{
				int c = get_char();
				if (c < 0)
					break;
				s[i++] = (char)c;
				if (c == '\n')
					break;
			}
			if (i == 0)
				return NULL;
			s[i] = 0;
			return s;
		}

		size_t read(void * buf, size_t len) override
		{
			uint8_t * out = (uint8_t *)buf;
			size_t done = 0;
			while (done < len && position < fileSize)
			{
				size_t bs = position & ~(size_t)(BLOCK - 1);
				if (!(haveBlock && cacheStart == bs && position - bs < cacheLen) && !load(bs))
					break;
				size_t idx = position - bs;
				if (idx >= cacheLen)
					break;
				size_t n = cacheLen - idx;
				if (n > len - done)
					n = len - done;
				memcpy(out + done, cache + idx, n);
				done += n;
				position += n;
			}
			return done;	// never more than asked, whatever the device did
		}

		size_t write(void *, size_t) override { return 0; }
		size_t pos(void) override { return position; }
		size_t size(void) override { return fileSize; }

		int revert(uint8 origin, int32 offset) override
		{
			// Lazy: no device access. A seek inside the cached block is free; otherwise the next read fetches
			// one aligned block. Returns the new position (like gzseek) or -1 for a negative/oversized target.
			size_t target = pos_from_origin_offset(origin, offset);
			if (target > 0x7FFFFFFFu)
				return -1;
			position = target;
			return (int)position;
		}

		void closeStream(void) override
		{
			MSU1_PLAIN_CLOSE(fd);
			slotUsed[slot] = false;
			delete this;
		}

		//! Make the cache hold the block starting at blockStart (a multiple of BLOCK).
		bool load(size_t blockStart)
		{
			if (haveBlock && cacheStart == blockStart)
				return cacheLen > 0;

			haveBlock = false;
			cacheLen = 0;
			if (fdPos != blockStart)
			{
				if (MSU1_PLAIN_LSEEK(fd, (off_t)blockStart, SEEK_SET) < 0)
					return false;
				fdPos = blockStart;
			}

			size_t expect = fileSize - blockStart;
			if (expect > BLOCK)
				expect = BLOCK;
			size_t got = 0;
			while (got < expect)
			{
				int n = (int)MSU1_PLAIN_READ(fd, cache + got, expect - got);
				if (n <= 0)
					break;
				got += n;
			}
			fdPos = blockStart + got;
			cacheStart = blockStart;
			cacheLen = got;
			haveBlock = (got == expect);	// a short read is an error: retry next time rather than cache a truncated block
			return got > 0;
		}

		const uint8_t * data(void) const { return cache; }
		size_t cached(void) const { return cacheLen; }

	private:
		int fd, slot;
		uint8_t * cache;
		size_t fileSize, position, cacheStart, cacheLen, fdPos;
		bool haveBlock;
};

STREAM S9xMSU1OpenPlainStream(const char * path, bool & exists)
{
	exists = false;
	int fd = MSU1_PLAIN_OPEN(path);
	if (fd < 0)
		return NULL;
	exists = true;		// from here on, returning NULL means "use the zlib stream instead"

	int slot = 0;
	uint8_t * cache = acquireSlot(slot);
	off_t end = cache ? MSU1_PLAIN_LSEEK(fd, 0, SEEK_END) : -1;
	if (end < 0 || MSU1_PLAIN_LSEEK(fd, 0, SEEK_SET) < 0)
	{
		if (cache)
			slotUsed[slot] = false;
		MSU1_PLAIN_CLOSE(fd);
		return NULL;
	}

	MSU1PlainStream * s = new MSU1PlainStream(fd, cache, slot, (size_t)end);

	// Fetch block 0 now: callers read the header next, and its first bytes tell us if this is a gzip file.
	if (s->load(0) && s->cached() >= 2 && s->data()[0] == 0x1f && s->data()[1] == 0x8b)
	{
		s->closeStream();	// compressed: leave it to the zlib path
		return NULL;
	}
	return s;
}
