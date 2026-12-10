/****************************************************************************
 * OgcTexFormat.h
 *
 * GX texture sizes and the RGBA8 -> RGB565 conversion, as plain functions with
 * no libogc dependency so they can be unit tested on a PC (tests/).
 *
 * GX stores RGB565 as 4x4-texel tiles of 32 bytes, tiles in row-major order,
 * texels in a tile row-major, each texel a big-endian 16-bit value.
 ***************************************************************************/
#pragma once

#include <cstddef>
#include <cstdint>

namespace OgcTexFormat
{
	static inline int pad4(int v) { return (v + 3) & ~3; }
	static inline size_t align32(size_t v) { return (v + 31) & ~(size_t)31; }

	//!Bytes of a GX_TF_RGBA8 texture (padded to whole tiles, 32 byte multiple)
	static inline size_t rgba8Bytes(int w, int h) { return align32((size_t)pad4(w) * pad4(h) * 4); }
	//!Bytes of a GX_TF_RGB565 texture
	static inline size_t rgb565Bytes(int w, int h) { return align32((size_t)pad4(w) * pad4(h) * 2); }

	//!Byte offset of texel (x,y) in an RGB565 texture whose padded width is padW
	static inline uint32_t rgb565Offset(int x, int y, int padW)
	{
		return ((((uint32_t)(y >> 2) * (uint32_t)(padW >> 2) + (uint32_t)(x >> 2)) << 4) + (((uint32_t)y & 3) << 2) + ((uint32_t)x & 3)) << 1;
	}

	static inline uint16_t packRgb565(uint8_t r, uint8_t g, uint8_t b)
	{
		return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
	}

	//!Writes a row-major RGBA8 image as a tiled RGB565 texture into dst, which must hold
	//!rgb565Bytes(w, h). Alpha is composited over black (covers are opaque); the padding
	//!that rounds the size up to whole tiles is black.
	static inline void rgbaToRgb565(uint8_t * dst, const uint8_t * rgba, int w, int h)
	{
		const int padW = pad4(w), padH = pad4(h);
		for(int y = 0; y < padH; y++)
		{
			for(int x = 0; x < padW; x++)
			{
				uint16_t v = 0;
				if(x < w && y < h)
				{
					const uint8_t * s = rgba + ((size_t)y * w + x) * 4;
					const unsigned a = s[3];
					v = packRgb565((uint8_t)((s[0] * a + 127) / 255), (uint8_t)((s[1] * a + 127) / 255), (uint8_t)((s[2] * a + 127) / 255));
				}
				const uint32_t o = rgb565Offset(x, y, padW);
				dst[o] = (uint8_t)(v >> 8);
				dst[o + 1] = (uint8_t)(v & 0xFF);
			}
		}
	}
}
