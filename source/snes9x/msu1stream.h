/****************************************************************************
 * msu1stream.h
 *
 * Aligned block-cache stream for uncompressed MSU-1 files (.msu data and
 * -N.pcm audio), used instead of the zlib gzFile stream.
 *
 * Why: with zlib-ng, gzread() of an uncompressed file refills a 256 KiB
 * internal buffer (gzbuffer defaults to 128 KiB and a refill reads twice that),
 * gzseek() throws that buffer away on EVERY seek, and the buffer is not
 * 32-byte aligned. libfat can only read straight from the device when the
 * destination is 32-byte aligned and the starting sector is page aligned;
 * otherwise it reads one cache page at a time. The data port seeks on every
 * write to $2000-$2003, so each seek cost a 256 KiB read.
 *
 * What: reads go through one 32 KB block cache. Blocks are fetched at file
 * offsets that are multiples of 32 KB, into a 32-byte-aligned buffer, so each
 * miss is a single aligned device read of at most one libfat page. Seeks are
 * lazy (no device access until the next read) and a seek inside the cached
 * block is free. Nothing is compressed in these files, so zlib is not needed;
 * a gzip-compressed file is detected and left to the old zlib path.
 *
 * Embedded rules (same as msu1prefetch.h): no static construction; cache
 * buffers come from a small pool allocated once on first use and never freed
 * (no per-track alloc/free churn in MEM2); no library code beyond newlib's
 * open/read/lseek/close.
 ***************************************************************************/
#ifndef _MSU1STREAM_H_
#define _MSU1STREAM_H_

#include "snes9x.h"

//! Open `path` as an aligned block-cache stream. Returns NULL if that is not
//! possible; `exists` then tells the caller whether to fall back to the zlib
//! stream: true = the file exists but is gzip-compressed or no cache buffer
//! was available, false = it does not exist (do not retry).
STREAM S9xMSU1OpenPlainStream(const char * path, bool & exists);

#endif
